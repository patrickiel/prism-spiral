#include "PresetBar.h"

namespace
{
constexpr int arrowWidth = 22;
const juce::String quoteOpen (juce::CharPointer_UTF8 ("\xe2\x80\x9c")), quoteClose (juce::CharPointer_UTF8 ("\xe2\x80\x9d"));
juce::String quoted (const juce::String& s) { return quoteOpen + s + quoteClose; }

enum MenuIds { saveId = 10000, saveAsId, renameId, deleteId, folderId };
}

PresetBar::PresetBar (PrismSpiralProcessor& p, juce::Colour text, juce::Colour accent)
    : presets (p.presets), textCol (text), accentCol (accent)
{
    setTitle ("Presets");
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    lastText = displayText();
    startTimerHz (10);
}

PresetBar::~PresetBar()
{
    if (nameEditor != nullptr) nameEditor->onFocusLost = nullptr;
}

juce::String PresetBar::displayText() const
{
    if (! presets.hasCurrent())
        return juce::String (juce::CharPointer_UTF8 ("PRESETS  \xe2\x96\xbe"));
    return presets.current().name + (presets.isModified() ? " *" : "");
}

PresetBar::Zone PresetBar::zoneAt (juce::Point<int> p) const
{
    if (! getLocalBounds().contains (p)) return Zone::none;
    if (p.x < arrowWidth) return Zone::prev;
    if (p.x >= getWidth() - arrowWidth) return Zone::next;
    return Zone::name;
}

void PresetBar::paint (juce::Graphics& g)
{
    using namespace juce;
    auto b = getLocalBounds().toFloat().reduced (1.0f);
    Path shape;
    shape.addRoundedRectangle (b, 6.0f);
    g.setColour (textCol.withAlpha (0.08f));
    g.fillPath (shape);

    auto prev = b.removeFromLeft ((float) arrowWidth - 1.0f), next = b.removeFromRight ((float) arrowWidth - 1.0f);
    if (hover != Zone::none && nameEditor == nullptr)
    {
        Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (shape);
        g.setColour (textCol.withAlpha (0.1f));
        g.fillRect (hover == Zone::prev ? prev : hover == Zone::next ? next : b);
    }
    g.setColour (textCol.withAlpha (0.3f));
    g.strokePath (shape, PathStrokeType (1.0f));
    g.setColour (textCol.withAlpha (0.15f));
    g.fillRect (prev.getRight(), b.getY() + 5.0f, 1.0f, b.getHeight() - 10.0f);
    g.fillRect (next.getX() - 1.0f, b.getY() + 5.0f, 1.0f, b.getHeight() - 10.0f);

    auto arrow = [&] (Rectangle<float> r, float dir, bool hot)
    {
        const auto c = r.getCentre();
        Path t;
        t.addTriangle (c.x - dir * 3.0f, c.y - 4.5f, c.x - dir * 3.0f, c.y + 4.5f, c.x + dir * 3.5f, c.y);
        g.setColour (textCol.withAlpha (hot ? 1.0f : 0.7f));
        g.fillPath (t);
    };
    arrow (prev, -1.0f, hover == Zone::prev);
    arrow (next, 1.0f, hover == Zone::next);

    if (nameEditor != nullptr) return;
    const bool flashing = Time::getMillisecondCounter() < flashUntil;
    g.setColour (flashing ? accentCol : textCol);
    g.setFont (FontOptions (12.5f, Font::bold));
    g.drawFittedText (flashing ? flashText : displayText(), b.toNearestInt().reduced (3, 0), Justification::centred, 1, 0.8f);
}

void PresetBar::resized()
{
    if (nameEditor != nullptr)
        nameEditor->setBounds (getLocalBounds().reduced (arrowWidth, 2));
}

void PresetBar::mouseMove (const juce::MouseEvent& e)
{
    if (const auto z = zoneAt (e.getPosition()); z != hover) { hover = z; repaint(); }
}

void PresetBar::mouseExit (const juce::MouseEvent&)
{
    hover = Zone::none;
    repaint();
}

void PresetBar::mouseDown (const juce::MouseEvent& e)
{
    if (nameEditor != nullptr) return;
    const auto z = zoneAt (e.getPosition());
    if (e.mods.isPopupMenu() || z == Zone::name) showMenu();
    else if (z == Zone::prev) step (-1);
    else if (z == Zone::next) step (1);
}

void PresetBar::timerCallback()
{
    const auto text = displayText();
    const bool flashOver = flashUntil != 0 && juce::Time::getMillisecondCounter() >= flashUntil;
    if (flashOver) flashUntil = 0;
    if (text != lastText || flashOver)
    {
        lastText = text;
        repaint();
    }
}

void PresetBar::flash (const juce::String& text)
{
    flashText = text;
    flashUntil = juce::Time::getMillisecondCounter() + 1200;
    repaint();
}

void PresetBar::showError (const juce::String& message)
{
    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Presets", message, {}, this);
}

//==============================================================================
void PresetBar::step (int delta)
{
    presets.step (delta);
    repaint();
}

void PresetBar::showMenu()
{
    const auto all = presets.list();
    const bool has = presets.hasCurrent();
    const auto cur = presets.current();
    const bool isUser = has && ! cur.factory;

    juce::PopupMenu m;
    m.addSectionHeader ("Factory");
    bool userHeader = false;
    for (int i = 0; i < (int) all.size(); ++i)
    {
        const auto& e = all[(size_t) i];
        if (! e.factory && ! userHeader)
        {
            m.addSectionHeader ("My presets");
            userHeader = true;
        }
        m.addItem (i + 1, e.name, true, has && e == cur);
    }
    if (! userHeader)
    {
        m.addSectionHeader ("My presets");
        m.addItem (-1, "None yet: Save as... adds one", false);
    }

    m.addSeparator();
    m.addItem (saveId, isUser ? "Save " + quoted (cur.name) : juce::String ("Save..."), ! isUser || presets.isModified());
    m.addItem (saveAsId, "Save as...");
    m.addItem (renameId, "Rename...", isUser);
    juce::PopupMenu confirm;
    confirm.addItem (deleteId, "Delete " + quoted (cur.name) + " for good");
    m.addSubMenu ("Delete", confirm, isUser);
    m.addSeparator();
    m.addItem (folderId, "Show presets folder");

    juce::Component::SafePointer<PresetBar> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                     [safe, all] (int r)
                     {
                         if (safe == nullptr || r == 0) return;
                         auto& self = *safe;
                         if (r >= 1 && r <= (int) all.size())
                         {
                             if (! self.presets.load (all[(size_t) r - 1]))
                                 self.showError ("Couldn't read the preset " + quoted (all[(size_t) r - 1].name) + ".");
                         }
                         else if (r == saveId)   self.saveCurrent();
                         else if (r == saveAsId) self.askName (false);
                         else if (r == renameId) self.askName (true);
                         else if (r == deleteId)
                         {
                             if (! self.presets.removeCurrent()) self.showError ("Couldn't delete that preset.");
                             else self.flash ("Deleted");
                         }
                         else if (r == folderId)
                         {
                             const auto dir = PresetManager::folder();
                             dir.createDirectory();
                             dir.startAsProcess();
                         }
                         self.repaint();
                     });
}

void PresetBar::saveCurrent()
{
    if (! presets.hasCurrent() || presets.current().factory)
    {
        askName (false);
        return;
    }
    juce::String error;
    if (presets.save (presets.current().name, error)) flash ("Saved");
    else showError (error);
}

//==============================================================================
// Names are typed in the bar: Enter keeps, Escape or clicking away cancels.
void PresetBar::askName (bool forRename)
{
    if (nameEditor != nullptr) return;
    renaming = forRename;
    const auto cur = presets.current();
    nameEditor = std::make_unique<juce::TextEditor>();
    auto& ed = *nameEditor;
    ed.setFont (juce::FontOptions (12.5f, juce::Font::bold));
    ed.setJustification (juce::Justification::centred);
    ed.setColour (juce::TextEditor::backgroundColourId, juce::Colours::black.withAlpha (0.35f));
    ed.setColour (juce::TextEditor::textColourId, textCol);
    ed.setColour (juce::TextEditor::outlineColourId, accentCol);
    ed.setColour (juce::TextEditor::focusedOutlineColourId, accentCol);
    ed.setColour (juce::TextEditor::highlightColourId, accentCol.withAlpha (0.4f));
    ed.setColour (juce::CaretComponent::caretColourId, accentCol);
    ed.setTextToShowWhenEmpty ("name + Enter", textCol.withAlpha (0.45f));
    ed.setInputRestrictions (64);
    ed.setIndents (2, 0);
    ed.setBorder (juce::BorderSize<int> (1));
    ed.setText (presets.hasCurrent() && (forRename || ! cur.factory) ? cur.name : juce::String(), false);
    ed.setTitle (forRename ? "Rename the preset" : "Name the new preset");
    ed.onReturnKey = [this] { finishName (true); };
    ed.onEscapeKey = [this] { finishName (false); };
    ed.onFocusLost = [this] { finishName (false); };
    addAndMakeVisible (ed);
    resized();
    ed.selectAll();
    ed.grabKeyboardFocus();
    repaint();
}

void PresetBar::finishName (bool commit)
{
    if (nameEditor == nullptr) return;
    const auto text = nameEditor->getText();
    nameEditor->onFocusLost = nullptr;
    nameEditor->onReturnKey = nullptr;
    nameEditor->onEscapeKey = nullptr;
    nameEditor->setVisible (false);
    // kept until the next one: this is called from inside the editor's own callbacks
    removeChildComponent (nameEditor.get());
    closedEditor = std::move (nameEditor);
    repaint();
    if (commit) commitName (text, renaming);
}

void PresetBar::commitName (const juce::String& rawName, bool forRename)
{
    const auto name = PresetManager::cleanName (rawName);
    if (name.isEmpty()) return;
    juce::String error;
    const auto cur = presets.current();

    if (forRename)
    {
        if (name == cur.name) return;
        if (presets.rename (name, error)) flash ("Renamed");
        else showError (error);
        return;
    }

    auto doSave = [this, name]
    {
        juce::String err;
        if (presets.save (name, err)) flash ("Saved");
        else showError (err);
    };
    const bool overwritingItself = presets.hasCurrent() && ! cur.factory && cur.name.equalsIgnoreCase (name);
    if (! presets.userPresetExists (name) || overwritingItself)
    {
        doSave();
        return;
    }
    // a different preset of that name: ask first
    juce::PopupMenu confirm;
    confirm.addSectionHeader ("There is already a preset called " + quoted (name));
    confirm.addItem (1, "Replace it");
    confirm.addItem (2, "Cancel");
    juce::Component::SafePointer<PresetBar> safe (this);
    confirm.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                           [safe, doSave] (int r) { if (safe != nullptr && r == 1) doSave(); });
}
