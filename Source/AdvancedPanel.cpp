#include "AdvancedPanel.h"

namespace
{
using juce::Colour;
const Colour panelBg (0xff141519), cardBg (0xff1d1f25), cardLine (0xff2a2d34), barBg (0xff2a2d35),
             barHot (0xff343843), textCol (0xffe8e4dc), textDim (0xff9a968e), textFaint (0xff6c6964),
             cream (0xfff3ead7), okCol (0xff7ed492), errorCol (0xffff6b5b);

const juce::String dot (juce::CharPointer_UTF8 (" \xc2\xb7 "));
const juce::String plusMinus (juce::CharPointer_UTF8 ("\xc2\xb1"));
const juce::String menuArrow (juce::CharPointer_UTF8 ("  \xe2\x96\xbe"));

constexpr int rowHeight = 26, barHeight = 20;

//==============================================================================
// The cards: the voicing grouped by what you hear. Every value in PrismTuning.h appears once
// (the tests check). A pair row shows the value at Tracking fully clockwise (tight) and fully
// down (loose).
enum class CardKind { pitch, mix, tone, tracking, lofi, magic, output };

struct RowSpec
{
    const char* label;
    const char* a;
    const char* b; // second value of a tight / loose pair, or nullptr
    const char* help;
};

struct CardSpec
{
    CardKind kind;
    const char* title;
    const char* subtitle;
    int knob;       // colour: theme.knobColours index (secondary, pitch, primary, magic, tone, tracking), -1 = grey
    int column;
    int labelWidth;
    std::vector<RowSpec> rows;
};

const std::vector<CardSpec>& cardSpecs()
{
    static const std::vector<CardSpec> specs {
        { CardKind::pitch, "PITCH", "The Pitch knob and the expression pedal", 1, 0, 94, {
            { "Down to",       "pitch.down",  nullptr, "How far Pitch goes down with the knob fully left (or the pedal's heel)." },
            { "Up to",         "pitch.up",    nullptr, "How far Pitch goes up with the knob fully right (or the pedal's toe)." },
            { "Detune zone",   "pitch.curve", nullptr, "How flat the knob is around noon. Higher leaves more room for subtle detune and chorus before it becomes a harmony." },
        } },
        { CardKind::mix, "MIX", "How loud each voice can get", 2, 0, 94, {
            { "Dry",           "voice.dry",          nullptr, "Level of your dry signal, which always passes." },
            { "Primary max",   "voice.primaryMax",   nullptr, "Harmony level with Primary fully up." },
            { "Secondary max", "voice.secondaryMax", nullptr, "Octave voice level with Secondary fully left or right." },
        } },
        { CardKind::tone, "TONE", "The range of the Tone knob", 4, 0, 94, {
            { "Darkest",       "tone.min", nullptr, "Cutoff of the effect's low-pass filter with Tone fully down." },
            { "Brightest",     "tone.max", nullptr, "Cutoff with Tone fully up." },
        } },
        { CardKind::tracking, "TRACKING", "Tight = Tracking clockwise, loose = turned down", 5, 1, 96, {
            { "Glide",         "glide.tight",      "glide.loose",      "How long the harmony takes to slide to a new note. Long gives portamento." },
            { "Grain",         "window.tight",     "window.loose",     "Grain length of the pitch shifter. Short is fast and buzzy; long is smooth, smeared and late." },
            { "Wobble speed",  "wobble.rateTight", "wobble.rateLoose", "Speed of the built-in chorus wobble." },
            { "Wobble depth",  "wobble.depthTight","wobble.depthLoose","Depth of the chorus wobble." },
            { "Drift",         "drift.tight",      "drift.loose",      "Random, tape-like pitch wander." },
            { "Stereo width",  "wobble.stereo",    nullptr,            "How far apart the left and right wobble run. 0 = mono, 90 to 180 = wide." },
        } },
        { CardKind::lofi, "LO-FI", "The crunch at the bottom of Tracking", 5, 1, 96, {
            { "Starts below",  "lofi.range",      nullptr, "Tracking position below which the crunch fades in. 0% = never." },
            { "Downsample",    "lofi.downsample", nullptr, "Sample-rate reduction with Tracking fully down." },
            { "Bit depth",     "lofi.bits",       nullptr, "Bit depth with Tracking fully down. Fewer bits = grittier." },
        } },
        { CardKind::magic, "MAGIC", "The feedback loop behind the MAGIC switch", 3, 2, 106, {
            { "Echo time",     "loop.tight", "loop.loose", "Time between the repeats. Follows Tracking." },
            { "Feedback at max","magic.max",     nullptr, "How hard the loop feeds back with Magic fully up. Above 1.00x it sings on its own." },
            { "Knob taper",    "magic.curve",   nullptr, "Below 1, more happens early in the Magic knob's travel; above 1, later." },
            { "Low cut",       "loop.highpass", nullptr, "Removes mud and rumble on every repeat." },
            { "Darkening",     "loop.darken",   nullptr, "Repeats are filtered at the Tone cutoff times this. Lower = each repeat gets darker." },
            { "Swirl level",   "loop.ceiling",  nullptr, "Level the loop's limiter holds the self-oscillation at." },
            { "Swirl release", "loop.release",  nullptr, "How fast the loop's limiter lets go. Short pumps; long stays steady." },
            { "Seed noise",    "loop.noise",    nullptr, "A whisper of noise that lets the swirl bloom with no input." },
            { "Switch fade",   "magic.fade",    nullptr, "Fade time when the MAGIC switch turns on or off." },
        } },
        { CardKind::output, "OUTPUT", "The safety limiter that keeps it from clipping", -1, 2, 106, {
            { "Ceiling",       "out.ceiling", nullptr, "Highest level the safety limiter lets out." },
            { "Release",       "out.release", nullptr, "How fast the safety limiter recovers." },
        } },
    };
    return specs;
}

Colour readable (Colour c)
{
    for (int i = 0; i < 8 && c.getPerceivedBrightness() < 0.62f; ++i)
        c = c.brighter (0.2f);
    return c;
}

//==============================================================================
// Value text, short enough for a bar
juce::String intervalName (double st)
{
    static const char* names[] = { "unison", "min 2nd", "maj 2nd", "min 3rd", "maj 3rd", "4th", "tritone", "5th",
                                   "min 6th", "maj 6th", "min 7th", "maj 7th", "octave" };
    const int n = juce::roundToInt (std::abs (st));
    return n <= 12 && std::abs (std::abs (st) - n) < 0.05 ? juce::String (names[n]) : juce::String();
}

juce::String hzText (double v)
{
    if (v >= 1000.0) return juce::String (v / 1000.0, v >= 10000.0 ? 1 : 2) + " kHz";
    return v < 10.0 ? juce::String (v, 2) + " Hz" : juce::String (juce::roundToInt (v)) + " Hz";
}

// (juce::String (v, 0) would print every decimal: whole numbers go through roundToInt)
juce::String number (double v, int decimals) { return decimals > 0 ? juce::String (v, decimals) : juce::String (juce::roundToInt (v)); }
juce::String msText (double v)   { return number (v, v < 10.0 ? 1 : 0) + " ms"; }
juce::String gainText (double g) { return juce::String (g, 2) + "x"; }
juce::String pct (double v)      { return juce::String (juce::roundToInt (v * 100.0)) + "%"; }
juce::String dbText (double db)  { return db <= -99.0 ? juce::String ("-inf dB") : number (db, std::abs (db) < 10.0 ? 1 : 0) + " dB"; }
juce::String signedSt (double st) { return (st >= 0.0 ? "+" : "") + juce::String (st, 2) + " st"; }

juce::String formatValue (int index, double v)
{
    using prism::Unit;
    const auto& info = prism::tuningInfo[index];
    switch (info.unit)
    {
        case Unit::semitones:
        {
            const auto name = intervalName (v);
            return juce::String (v, 2) + " st" + (name.isEmpty() ? juce::String() : dot + name);
        }
        case Unit::ms:      return msText (v);
        case Unit::hz:      return hzText (v);
        case Unit::cents:   return number (v, v < 10.0 ? 1 : 0) + " ct";
        case Unit::gain:
        {
            const double db = v > 1.0e-6 ? 20.0 * std::log10 (v) : -120.0;
            return gainText (v) + dot + (db >= 0.05 ? "+" : "") + dbText (db);
        }
        case Unit::db:      return dbText (v);
        case Unit::degrees: return juce::String (juce::roundToInt (v)) + juce::String (juce::CharPointer_UTF8 ("\xc2\xb0"));
        case Unit::ratio:   return juce::String (info.id).endsWith (".curve") ? juce::String (v, 2) : gainText (v);
        case Unit::knob:    return v <= 0.001 ? juce::String ("off") : pct (v);
        case Unit::bits:    return juce::String (v, 1) + " bit";
    }
    return juce::String (v);
}

// Typed values: a number in the unit shown. Gains also take dB, Hz takes kHz, ms takes s.
double parseValue (int index, const juce::String& text)
{
    using prism::Unit;
    const auto t = text.trim().toLowerCase();
    const double n = t.substring (juce::jmax (0, t.indexOfAnyOf ("+-.0123456789")))
                         .initialSectionContainingOnly ("+-.0123456789").getDoubleValue();
    const auto unit = prism::tuningInfo[index].unit;
    if (unit == Unit::gain) return t.contains ("db") && ! t.containsChar ('x') ? std::pow (10.0, n / 20.0) : n;
    if (unit == Unit::knob) return t.contains ("off") ? 0.0 : (t.containsChar ('%') || n > 1.0 ? n / 100.0 : n);
    if (unit == Unit::hz)   return t.containsChar ('k') ? n * 1000.0 : n;
    if (unit == Unit::ms)   return t.endsWith ("s") && ! t.endsWith ("ms") ? n * 1000.0 : n;
    return n;
}

float toDb (float gain) { return gain > 1.0e-6f ? 20.0f * std::log10 (gain) : -120.0f; }

//==============================================================================
// "Now": what the value gives at the current knob settings
juce::String rowNow (const juce::String& id, const AdvancedPanel::Live& l)
{
    const auto& t = l.t;
    const float lag = l.lag();
    const auto atTracking = " at Tracking " + pct (l.tracking);
    if (id.startsWith ("pitch."))        return "Pitch now plays " + signedSt (t.semitones (l.pitch));
    if (id.startsWith ("glide."))        return "Now " + msText (t.glideMs (lag)) + atTracking;
    if (id.startsWith ("window."))       return "Now " + msText (t.windowMs (lag)) + atTracking;
    if (id.startsWith ("wobble.rate"))   return "Now " + hzText (t.lfoRateHz (lag)) + atTracking;
    if (id.startsWith ("wobble.depth"))  return "Now " + plusMinus + juce::String (t.lfoCents (lag), 1) + " ct" + atTracking;
    if (id.startsWith ("drift."))        return "Now " + plusMinus + juce::String (t.driftCents (lag), 1) + " ct" + atTracking;
    if (id == "voice.primaryMax")        return "Now " + gainText (t.primaryGain (l.primary)) + " at Primary " + pct (l.primary);
    if (id == "voice.secondaryMax")      return "Now " + gainText (t.secondaryGain (l.secondary)) + " at the current Secondary";
    if (id.startsWith ("tone."))         return "Now " + hzText (t.toneHz (l.tone)) + " at Tone " + pct (l.tone);
    if (id.startsWith ("lofi."))         return "Now " + pct (t.lofiAmount (lag)) + " crunch" + atTracking;
    if (id == "magic.max" || id == "magic.curve")
        return l.magicOn ? "Now " + gainText (t.feedbackGain (l.magic)) + " feedback at Magic " + pct (l.magic)
                         : juce::String ("The MAGIC switch is off");
    if (id.startsWith ("loop.tight") || id.startsWith ("loop.loose"))
        return "Now " + msText (t.loopMs (lag)) + atTracking;
    if (id == "loop.darken")             return "Repeats now filtered at " + hzText (t.toneHz (l.tone) * t.loopDarken);
    if (id == "loop.ceiling")            return l.magicOn ? "The loop is now at " + dbText (l.loopDb) : juce::String();
    if (id.startsWith ("out."))
        return "Output peak now " + dbText (l.outDb) + (l.limiterDb < -0.1f ? ", limiting " + dbText (l.limiterDb) : juce::String());
    return {};
}

juce::String cardNow (CardKind kind, const AdvancedPanel::Live& l)
{
    const auto& t = l.t;
    switch (kind)
    {
        case CardKind::pitch:    return "now " + signedSt (t.semitones (l.pitch));
        case CardKind::mix:      return "now " + gainText (t.primaryGain (l.primary)) + " harmony" + dot + gainText (t.secondaryGain (l.secondary)) + " octave";
        case CardKind::tone:     return "now " + hzText (t.toneHz (l.tone));
        case CardKind::tracking: return "Tracking at " + pct (l.tracking);
        case CardKind::lofi:     return t.lofiAmount (l.lag()) > 0.0f ? "now " + pct (t.lofiAmount (l.lag())) + " crunch" : juce::String ("now clean");
        case CardKind::magic:    return l.magicOn ? "now " + gainText (t.feedbackGain (l.magic)) + dot + msText (t.loopMs (l.lag()))
                                                  : juce::String ("switch off");
        case CardKind::output:   return "peak " + dbText (l.outDb) + (l.limiterDb < -0.1f ? dot + "limiting" : juce::String());
    }
    return {};
}
} // namespace

//==============================================================================
struct AdvancedPanel::Look : public juce::LookAndFeel_V4
{
    Look()
    {
        using namespace juce;
        setColour (TextButton::buttonColourId, Colour (0xff272a31));
        setColour (TextButton::buttonOnColourId, cream);
        setColour (TextButton::textColourOffId, textCol);
        setColour (TextButton::textColourOnId, panelBg);
        setColour (PopupMenu::backgroundColourId, Colour (0xff23252b));
        setColour (PopupMenu::textColourId, textCol);
        setColour (PopupMenu::headerTextColourId, textDim);
        setColour (PopupMenu::highlightedBackgroundColourId, Colour (0xff3a3e48));
        setColour (PopupMenu::highlightedTextColourId, Colours::white);
        setColour (TooltipWindow::backgroundColourId, Colour (0xff2a2d34));
        setColour (TooltipWindow::textColourId, textCol);
        setColour (TooltipWindow::outlineColourId, cardLine);
    }

    juce::Font getTextButtonFont (juce::TextButton&, int) override { return juce::FontOptions (13.0f, juce::Font::bold); }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& bg, bool over, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        auto c = bg;
        if (! b.isEnabled())  c = c.withMultipliedAlpha (0.45f);
        else if (down)        c = c.brighter (0.15f);
        else if (over)        c = c.brighter (0.08f);
        g.setColour (c);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (juce::Colours::white.withAlpha (b.isEnabled() ? 0.1f : 0.04f));
        g.drawRoundedRectangle (r, 6.0f, 1.0f);
    }
};

//==============================================================================
// Small drawn icon button (no font glyphs, so it looks the same on every system).
class AdvancedPanel::IconButton : public juce::Button
{
public:
    enum class Icon { close, reset, undo, redo, dice };
    explicit IconButton (Icon i) : juce::Button ({}), icon (i) {}

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        using namespace juce;
        const auto b = getLocalBounds().toFloat();
        const float s = jmin (b.getWidth(), b.getHeight());
        const auto c = b.getCentre();
        if (isEnabled() && (over || down))
        {
            g.setColour (textCol.withAlpha (down ? 0.2f : 0.1f));
            g.fillRoundedRectangle (Rectangle<float> (s, s).withCentre (c), 5.0f);
        }
        g.setColour (textCol.withAlpha (! isEnabled() ? 0.22f : (over ? 1.0f : 0.72f)));
        const float r = s * 0.24f;
        const PathStrokeType stroke (1.6f, PathStrokeType::curved, PathStrokeType::rounded);
        switch (icon)
        {
            case Icon::close:
                g.drawLine (c.x - r, c.y - r, c.x + r, c.y + r, 1.8f);
                g.drawLine (c.x - r, c.y + r, c.x + r, c.y - r, 1.8f);
                break;
            case Icon::reset:
            {
                Path arc;
                arc.addCentredArc (c.x, c.y, r * 1.2f, r * 1.2f, 0.0f, -2.3f, 2.0f, true);
                g.strokePath (arc, stroke);
                const auto tip = arc.getCurrentPosition();
                Path head;
                head.addTriangle (tip.x - 3.5f, tip.y - 2.0f, tip.x + 1.5f, tip.y - 4.0f, tip.x + 0.5f, tip.y + 1.5f);
                g.fillPath (head);
                break;
            }
            case Icon::undo:
            case Icon::redo:
            {
                const float dir = icon == Icon::undo ? 1.0f : -1.0f, R = r * 1.25f, cy = c.y + r * 0.35f;
                Path arc;
                arc.addCentredArc (c.x, cy, R, R, 0.0f, dir * 2.1f, -dir * MathConstants<float>::halfPi, true);
                g.strokePath (arc, stroke);
                const float x = c.x - dir * R;
                Path head;
                head.addTriangle (x - 3.6f, cy - 0.5f, x + 3.6f, cy - 0.5f, x, cy + 4.0f);
                g.fillPath (head);
                break;
            }
            case Icon::dice:
            {
                const auto sq = Rectangle<float> (r * 2.7f, r * 2.7f).withCentre (c);
                g.drawRoundedRectangle (sq, 2.5f, 1.4f);
                const float d = r * 0.75f;
                for (auto p : { Point<float> (-d, -d), Point<float> (0.0f, 0.0f), Point<float> (d, d) })
                    g.fillEllipse (Rectangle<float> (2.6f, 2.6f).withCentre (c + p));
                break;
            }
        }
    }

private:
    Icon icon;
};

//==============================================================================
// One value: a bar that fills from its factory value (the notch) to where it is now.
// Drag sideways or up/down (Shift = fine), scroll, double-click to type, right-click for a menu,
// Alt- or Ctrl/Cmd-click for factory.
class AdvancedPanel::ValueBar : public juce::Slider
{
public:
    ValueBar (AdvancedPanel& o, int i, juce::Colour a) : index (i), owner (o), accent (a)
    {
        const auto& info = prism::tuningInfo[i];
        juce::NormalisableRange<double> range (info.min, info.max);
        if (info.centre > info.min && info.centre < info.max)
            range.setSkewForCentre (info.centre);
        setNormalisableRange (range);
        setSliderStyle (juce::Slider::LinearBar);
        setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        setComponentID (info.id);
        setTitle (info.name);
        textFromValueFunction = [i] (double v) { return formatValue (i, v); };
        valueFromTextFunction = [i] (const juce::String& t) { return parseValue (i, t); };
        setValue (owner.store.get (i), juce::dontSendNotification);
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
        modified = owner.store.isModified (i);
        onValueChange = [this]
        {
            owner.store.set (index, (float) getValue());
            owner.valuesChanged();
        };
    }

    ~ValueBar() override
    {
        if (editor != nullptr) editor->onFocusLost = nullptr;
    }

    const int index;
    std::function<void (bool)> onHover;

    void refresh()
    {
        const float v = owner.store.get (index);
        if (! juce::approximatelyEqual ((float) getValue(), v))
            setValue (v, juce::dontSendNotification);
        if (const bool m = owner.store.isModified (index); m != modified)
        {
            modified = m;
            repaint();
        }
    }

    bool isModified() const { return modified; }
    void setTo (double v) { setValue (v, juce::sendNotificationSync); }

    // a random step of up to `amount` of the bar's travel
    void nudge (juce::Random& r, double amount)
    {
        const double p = valueToProportionOfLength (getValue()) + (r.nextDouble() * 2.0 - 1.0) * amount;
        setTo (proportionOfLengthToValue (juce::jlimit (0.0, 1.0, p)));
    }

    void showEditor()
    {
        editor = std::make_unique<juce::TextEditor>();
        auto& ed = *editor;
        ed.setFont (juce::FontOptions (12.5f));
        ed.setJustification (juce::Justification::centred);
        ed.setColour (juce::TextEditor::backgroundColourId, panelBg);
        ed.setColour (juce::TextEditor::textColourId, textCol);
        ed.setColour (juce::TextEditor::outlineColourId, accent);
        ed.setColour (juce::TextEditor::focusedOutlineColourId, accent);
        ed.setColour (juce::TextEditor::highlightColourId, accent.withAlpha (0.4f));
        ed.setColour (juce::CaretComponent::caretColourId, accent);
        ed.setText (getTextFromValue (getValue()).upToFirstOccurrenceOf (dot, false, false), false);
        ed.onReturnKey = [this] { closeEditor (true); };
        ed.onEscapeKey = [this] { closeEditor (false); };
        ed.onFocusLost = [this] { closeEditor (true); };
        addAndMakeVisible (ed);
        ed.setBounds (getLocalBounds());
        ed.selectAll();
        ed.grabKeyboardFocus();
    }

    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        const auto b = getLocalBounds().toFloat();
        const bool hot = isMouseOverOrDragging() || dragging;
        {
            Graphics::ScopedSaveState s (g);
            Path shape;
            shape.addRoundedRectangle (b, 4.0f);
            g.reduceClipRegion (shape);
            g.setColour (hot ? barHot : barBg);
            g.fillRect (b);

            const float x0 = b.getX() + 1.0f, w = b.getWidth() - 2.0f;
            const float pos = x0 + w * (float) valueToProportionOfLength (getValue());
            const float origin = x0 + w * (float) valueToProportionOfLength (prism::factoryValue (index));
            // where it sits in its range
            g.setColour (accent.withAlpha (0.2f));
            g.fillRect (Rectangle<float>::leftTopRightBottom (b.getX(), b.getY(), pos, b.getBottom()));
            // how far it is from factory
            if (modified)
            {
                g.setColour (accent.withAlpha (0.5f));
                g.fillRect (Rectangle<float>::leftTopRightBottom (jmin (origin, pos), b.getY(), jmax (origin, pos), b.getBottom()));
            }
            // factory notch and the value's marker, top and bottom only, clear of the text
            g.setColour (textCol.withAlpha (0.6f));
            g.fillRect (origin - 0.75f, b.getY(), 1.5f, 4.0f);
            g.fillRect (origin - 0.75f, b.getBottom() - 4.0f, 1.5f, 4.0f);
            g.setColour (accent);
            g.fillRect (pos - 1.25f, b.getY(), 2.5f, 5.0f);
            g.fillRect (pos - 1.25f, b.getBottom() - 5.0f, 2.5f, 5.0f);
        }
        g.setColour (modified ? Colours::white : textCol.withAlpha (0.85f));
        g.setFont (FontOptions (12.0f, modified ? Font::bold : Font::plain));
        g.drawFittedText (getTextFromValue (getValue()), getLocalBounds().reduced (5, 0), Justification::centred, 1, 0.8f);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragging = false;
        ignoreDrag = true;
        if (e.mods.isPopupMenu())
        {
            showMenu();
            return;
        }
        if (e.mods.isAltDown() || e.mods.isCommandDown())
        {
            owner.beginChange (nullptr);
            setTo (prism::factoryValue (index));
            return;
        }
        ignoreDrag = false;
        dragPos = valueToProportionOfLength (getValue());
        lastDrag = e.position;
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (ignoreDrag) return;
        if (! dragging)
        {
            if (e.getDistanceFromDragStart() < 3) return;
            dragging = true;
            owner.beginChange (this);
            lastDrag = e.position;
        }
        const auto d = e.position - lastDrag;
        lastDrag = e.position;
        const double travel = juce::jmax (150.0, (double) getWidth() * 1.6); // pixels for the whole range
        const double speed = e.mods.isShiftDown() ? 0.1 : 1.0;
        dragPos = juce::jlimit (0.0, 1.0, dragPos + speed * (double) (d.x - d.y) / travel);
        setTo (proportionOfLengthToValue (dragPos));
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (dragging)
        {
            dragging = false;
            repaint();
        }
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (! (e.mods.isPopupMenu() || e.mods.isAltDown() || e.mods.isCommandDown()))
            showEditor();
    }

    void mouseEnter (const juce::MouseEvent& e) override
    {
        Slider::mouseEnter (e);
        repaint();
        if (onHover) onHover (true);
    }

    void mouseExit (const juce::MouseEvent& e) override
    {
        Slider::mouseExit (e);
        repaint();
        if (onHover) onHover (false);
    }

    void startedDragging() override { owner.beginChange (this); } // the mouse wheel

private:
    void closeEditor (bool apply)
    {
        if (editor == nullptr || ! editor->isVisible()) return;
        const auto text = editor->getText();
        editor->setVisible (false);
        if (apply && (text.containsAnyOf ("0123456789") || text.containsIgnoreCase ("off")))
        {
            owner.beginChange (nullptr);
            setTo (getValueFromText (text));
        }
        // we're inside one of the editor's callbacks: delete it afterwards
        juce::Component::SafePointer<ValueBar> safe (this);
        juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->editor.reset(); });
    }

    void showMenu()
    {
        const auto& info = prism::tuningInfo[index];
        const double factory = prism::factoryValue (index);
        const double mine = owner.userDefault[(size_t) index];
        juce::PopupMenu m;
        m.addSectionHeader (info.name);
        m.addItem (1, "Back to factory: " + getTextFromValue (factory), modified);
        if (owner.hasUserDefault && ! juce::approximatelyEqual ((float) mine, (float) factory))
            m.addItem (2, "Back to my default: " + getTextFromValue (mine),
                       ! juce::approximatelyEqual ((float) getValue(), (float) mine));
        m.addItem (3, "Type a value...");
        juce::Component::SafePointer<ValueBar> safe (this);
        owner.showMenu (m, *this, [safe, factory, mine] (int r)
        {
            if (safe == nullptr) return;
            if (r == 1 || r == 2)
            {
                safe->owner.beginChange (nullptr);
                safe->setTo (r == 1 ? factory : mine);
            }
            else if (r == 3)
                safe->showEditor();
        });
    }

    AdvancedPanel& owner;
    juce::Colour accent;
    std::unique_ptr<juce::TextEditor> editor;
    bool modified = false, dragging = false, ignoreDrag = true;
    double dragPos = 0.0;
    juce::Point<float> lastDrag;
};

//==============================================================================
class AdvancedPanel::Card : public juce::Component
{
public:
    Card (AdvancedPanel& o, const CardSpec& s, juce::Colour a) : spec (s), accent (a), owner (o)
    {
        for (int r = 0; r < (int) spec.rows.size(); ++r)
        {
            const auto& row = spec.rows[(size_t) r];
            Row rw;
            rw.a = addBar (row.a, r);
            if (row.b != nullptr)
            {
                rw.b = addBar (row.b, r);
                hasPairs = true;
            }
            rows.push_back (rw);
        }

        const auto name = juce::String (spec.title).toLowerCase();
        resetButton.setTooltip ("Back to factory for " + name);
        resetButton.onClick = [this]
        {
            owner.beginChange (nullptr);
            for (auto* b : bars) b->setTo (prism::factoryValue (b->index));
        };
        addChildComponent (resetButton);

        if (spec.kind != CardKind::output)
        {
            diceButton.setTooltip ("Try a variation: nudges the " + name + " values at random. Undo takes it back.");
            diceButton.onClick = [this]
            {
                owner.beginChange (nullptr);
                for (auto* b : bars) b->nudge (owner.random, 0.18);
                owner.flash ("A new " + juce::String (spec.title).toLowerCase() + " variation. Undo takes it back.");
            };
            addAndMakeVisible (diceButton);
        }
        refresh();
    }

    const CardSpec& spec;
    const juce::Colour accent;
    juce::Rectangle<int> liveArea;

    int preferredHeight() const
    {
        return 8 + 20 + 15 + 5 + (hasPairs ? 15 : 0) + (int) rows.size() * rowHeight + 8;
    }

    void refresh()
    {
        bool any = false, changed = false;
        for (auto* b : bars)
        {
            const bool was = b->isModified();
            b->refresh();
            changed = changed || was != b->isModified();
            any = any || b->isModified();
        }
        resetButton.setVisible (any);
        if (changed) repaint();
    }

    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        const auto b = getLocalBounds().toFloat();
        {
            Graphics::ScopedSaveState s (g);
            Path shape;
            shape.addRoundedRectangle (b, 8.0f);
            g.reduceClipRegion (shape);
            g.fillAll (cardBg);
            g.setColour (accent.withAlpha (0.85f)); // coloured like its knob
            g.fillRect (b.withHeight (3.0f));
        }
        g.setColour (cardLine);
        g.drawRoundedRectangle (b.reduced (0.5f), 8.0f, 1.0f);

        g.setColour (accent);
        g.setFont (FontOptions (13.5f, Font::bold));
        g.drawText (spec.title, titleArea, Justification::centredLeft);
        g.setColour (textDim);
        g.setFont (FontOptions (11.5f));
        g.drawText (spec.subtitle, subtitleArea, Justification::centredLeft, true);
        paintLive (g);

        if (hasPairs)
        {
            g.setColour (textFaint);
            g.setFont (FontOptions (10.0f, Font::bold));
            g.drawText ("TIGHT", headingA, Justification::centred);
            g.drawText ("LOOSE", headingB, Justification::centred);
        }

        for (int r = 0; r < (int) rows.size(); ++r)
        {
            const auto& row = rows[(size_t) r];
            const bool m = row.a->isModified() || (row.b != nullptr && row.b->isModified());
            if (r == owner.hoverRow && this == owner.hoverCard)
            {
                g.setColour (Colours::white.withAlpha (0.04f));
                g.fillRoundedRectangle (row.area.toFloat().expanded (6.0f, 0.0f), 4.0f);
            }
            if (m)
            {
                g.setColour (accent);
                g.fillEllipse (Rectangle<float> (5.0f, 5.0f).withCentre ({ (float) row.area.getX() - 4.5f, (float) row.area.getCentreY() }));
            }
            g.setColour (m ? Colours::white : textCol.withAlpha (0.82f));
            g.setFont (FontOptions (12.5f, m ? Font::bold : Font::plain));
            g.drawFittedText (spec.rows[(size_t) r].label, row.area.withWidth (spec.labelWidth - 6),
                              Justification::centredLeft, 1, 0.85f);
        }
    }

    void paintLive (juce::Graphics& g)
    {
        g.setColour (accent.withAlpha (0.9f));
        g.setFont (juce::FontOptions (11.5f));
        g.drawFittedText (cardNow (spec.kind, owner.live), liveArea, juce::Justification::centredRight, 1, 0.8f);
    }

    void resized() override
    {
        auto b = getLocalBounds().reduced (12, 0);
        b.removeFromTop (8);
        auto title = b.removeFromTop (20);
        auto icons = title.removeFromRight (46);
        diceButton.setBounds (icons.removeFromRight (23).withSizeKeepingCentre (22, 22));
        resetButton.setBounds (icons.removeFromRight (23).withSizeKeepingCentre (22, 22));
        titleArea = title;
        liveArea = title.withTrimmedLeft (juce::roundToInt (juce::GlyphArrangement::getStringWidth (
                                              juce::FontOptions (13.5f, juce::Font::bold), spec.title)) + 10)
                        .withTrimmedRight (4);
        subtitleArea = b.removeFromTop (15);
        b.removeFromTop (5);

        bool headingDone = false;
        for (auto& row : rows)
        {
            if (row.b != nullptr && ! headingDone)
            {
                headingDone = true;
                auto heading = b.removeFromTop (15).withTrimmedLeft (spec.labelWidth);
                const int w = (heading.getWidth() - 6) / 2;
                headingA = heading.removeFromLeft (w);
                headingB = heading.withTrimmedLeft (6);
            }
            row.area = b.removeFromTop (rowHeight);
            auto rest = row.area.withTrimmedLeft (spec.labelWidth);
            if (row.b == nullptr)
                row.a->setBounds (rest.withSizeKeepingCentre (rest.getWidth(), barHeight));
            else
            {
                const int w = (rest.getWidth() - 6) / 2;
                row.a->setBounds (rest.removeFromLeft (w).withSizeKeepingCentre (w, barHeight));
                rest.removeFromLeft (6);
                row.b->setBounds (rest.withSizeKeepingCentre (rest.getWidth(), barHeight));
            }
        }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        for (int r = 0; r < (int) rows.size(); ++r)
            if (rows[(size_t) r].area.contains (e.getPosition()))
            {
                owner.setHover (this, r);
                return;
            }
        owner.setHover (nullptr, -1);
    }

    void mouseExit (const juce::MouseEvent&) override { owner.setHover (nullptr, -1); }

private:
    struct Row
    {
        ValueBar* a = nullptr;
        ValueBar* b = nullptr;
        juce::Rectangle<int> area;
    };

    ValueBar* addBar (const char* id, int row)
    {
        const int index = prism::tuningIndex (id);
        jassert (index >= 0);
        auto* bar = new ValueBar (owner, index, accent);
        ownedBars.add (bar);
        bars.add (bar);
        bar->onHover = [this, row] (bool in)
        {
            if (in) owner.setHover (this, row);
            else    owner.setHover (nullptr, -1);
        };
        addAndMakeVisible (bar);
        return bar;
    }

    AdvancedPanel& owner;
    juce::OwnedArray<ValueBar> ownedBars;
    juce::Array<ValueBar*> bars;
    std::vector<Row> rows;
    bool hasPairs = false;
    juce::Rectangle<int> titleArea, subtitleArea, headingA, headingB;
    IconButton resetButton { IconButton::Icon::reset }, diceButton { IconButton::Icon::dice };
};

//==============================================================================
AdvancedPanel::AdvancedPanel (PrismSpiralProcessor& p, const prism::Theme& theme)
    : proc (p), store (p.voicingValues()), look (std::make_unique<Look>())
{
    setLookAndFeel (look.get());
    setWantsKeyboardFocus (true);
    reloadUserDefault();
    readLive();

    for (const auto& spec : cardSpecs())
    {
        const auto base = spec.knob >= 0 ? theme.knobColours[(size_t) spec.knob] : Colour (0xffb9b5ad);
        addAndMakeVisible (cards.add (new Card (*this, spec, readable (base))));
    }

#if JUCE_MAC
    const juce::String mod ("Cmd");
#else
    const juce::String mod ("Ctrl");
#endif
    closeButton = std::make_unique<IconButton> (IconButton::Icon::close);
    undoButton  = std::make_unique<IconButton> (IconButton::Icon::undo);
    redoButton  = std::make_unique<IconButton> (IconButton::Icon::redo);
    closeButton->setTooltip ("Close (your settings stay as they are)");
    undoButton->setTooltip ("Undo (" + mod + "+Z)");
    redoButton->setTooltip ("Redo (" + mod + "+Shift+Z)");
    closeButton->onClick = [this] { if (onClose) onClose(); };
    undoButton->onClick  = [this] { undo(); };
    redoButton->onClick  = [this] { redo(); };
    for (auto* b : { closeButton.get(), undoButton.get(), redoButton.get() })
        addAndMakeVisible (b);

    abButton.setClickingTogglesState (true);
    abButton.setToggleState (store.hearFactory.load(), juce::dontSendNotification);
    abButton.setTooltip ("While lit, you hear the factory settings, to compare. Your settings are kept.");
    abButton.onClick = [this]
    {
        store.hearFactory = abButton.getToggleState();
        repaint (statusArea);
    };

    resetButton.setButtonText ("Reset" + menuArrow);
    resetButton.setTooltip ("Go back to your default or to the factory settings");
    resetButton.onClick = [this] { showResetMenu(); };
    copyButton.setTooltip ("Copy these settings as text, to paste into a message or a note");
    copyButton.onClick = [this] { copyText(); };
    saveButton.setTooltip ("Save these settings to a file");
    saveButton.onClick = [this] { saveFile(); };
    openButton.setButtonText ("Open" + menuArrow);
    openButton.setTooltip ("Load settings from a file or from the clipboard");
    openButton.onClick = [this] { showOpenMenu(); };
    defaultButton.setTooltip ("New instances of Prism Spiral start with these settings. Sessions keep their own.");
    defaultButton.setColour (juce::TextButton::buttonColourId, cream);
    defaultButton.setColour (juce::TextButton::textColourOffId, panelBg);
    defaultButton.onClick = [this] { saveDefault(); };
    for (auto* b : { &abButton, &resetButton, &copyButton, &saveButton, &openButton, &defaultButton })
        addAndMakeVisible (b);

    lastSeen = store.snapshot();
    updateButtons();
    startTimerHz (15);
}

AdvancedPanel::~AdvancedPanel()
{
    setLookAndFeel (nullptr);
}

void AdvancedPanel::resized()
{
    auto b = getLocalBounds();

    auto top = b.removeFromTop (56).reduced (18, 0);
    closeButton->setBounds (top.removeFromRight (28).withSizeKeepingCentre (28, 28));
    top.removeFromRight (12);
    redoButton->setBounds (top.removeFromRight (30).withSizeKeepingCentre (28, 28));
    undoButton->setBounds (top.removeFromRight (30).withSizeKeepingCentre (28, 28));
    top.removeFromRight (12);
    abButton.setBounds (top.removeFromRight (150).withSizeKeepingCentre (150, 28));
    titleArea = top.withTrimmedTop (9).withHeight (24);
    statusArea = top.withTrimmedTop (33).withHeight (16);

    auto bottom = b.removeFromBottom (50).reduced (18, 10);
    resetButton.setBounds (bottom.removeFromLeft (96));
    bottom.removeFromLeft (20);
    copyButton.setBounds (bottom.removeFromLeft (72));
    bottom.removeFromLeft (8);
    saveButton.setBounds (bottom.removeFromLeft (92));
    bottom.removeFromLeft (8);
    openButton.setBounds (bottom.removeFromLeft (86));
    defaultButton.setBounds (bottom.removeFromRight (190));
    helpArea = b.removeFromBottom (40).reduced (20, 2);

    // three columns of cards
    auto content = b.reduced (14, 2);
    const int gap = 12;
    const float weights[] = { 270.0f, 316.0f, 282.0f };
    const float total = weights[0] + weights[1] + weights[2];
    int x = content.getX();
    for (int col = 0; col < 3; ++col)
    {
        const int w = col == 2 ? content.getRight() - x
                               : juce::roundToInt ((float) (content.getWidth() - 2 * gap) * weights[col] / total);
        int y = content.getY();
        for (auto* card : cards)
            if (card->spec.column == col)
            {
                const int h = card->preferredHeight();
                card->setBounds (x, y, w, h);
                y += h + 10;
            }
        x += w + gap;
    }
}

void AdvancedPanel::paint (juce::Graphics& g)
{
    using namespace juce;
    g.fillAll (panelBg);
    g.setColour (cardLine); // seam towards the pedalboard
    g.fillRect (0, 0, 1, getHeight());

    g.setColour (textCol);
    g.setFont (FontOptions (20.0f, Font::bold));
    g.drawText ("ADVANCED", titleArea, Justification::centredLeft);

    const bool ab = store.hearFactory.load();
    g.setColour (ab ? cream.withAlpha ((Time::getMillisecondCounter() / 500) % 2 == 0 ? 1.0f : 0.5f)
                    : (store.numModified() > 0 ? textCol : textDim));
    g.setFont (FontOptions (12.0f, ab ? Font::bold : Font::plain));
    g.drawText (statusText(), statusArea, Justification::centredLeft, true);

    paintHelp (g, helpArea);
}

juce::String AdvancedPanel::statusText() const
{
    if (store.hearFactory.load())
        return "A/B: you're hearing the factory settings";
    const int n = store.numModified();
    auto s = n == 0 ? juce::String ("Factory settings")
                    : juce::String (n) + (n == 1 ? " change" : " changes") + " from factory";
    if (hasUserDefault)
        s << dot << (VoicingStore::same (store.snapshot(), userDefault) ? "your default" : "not your default");
    return s;
}

void AdvancedPanel::paintHelp (juce::Graphics& g, juce::Rectangle<int> area)
{
    using namespace juce;
    auto r = area.toFloat();
    if (Time::getMillisecondCounter() < flashUntil)
    {
        g.setColour (flashIsError ? errorCol : okCol);
        g.setFont (FontOptions (12.5f, Font::bold));
        g.drawFittedText (flashText, area, Justification::centredLeft, 2, 0.9f);
        return;
    }

    auto line1 = r.removeFromTop (r.getHeight() * 0.5f), line2 = r;
    if (hoverCard != nullptr && hoverRow >= 0 && hoverRow < (int) hoverCard->spec.rows.size())
    {
        const auto& row = hoverCard->spec.rows[(size_t) hoverRow];
        const int a = prism::tuningIndex (row.a), b = row.b != nullptr ? prism::tuningIndex (row.b) : -1;

        const Font bold (FontOptions (12.5f, Font::bold));
        g.setColour (hoverCard->accent);
        g.setFont (bold);
        g.drawText (row.label, line1, Justification::centredLeft);
        g.setColour (textCol);
        g.setFont (FontOptions (12.5f));
        g.drawFittedText (row.help, line1.withTrimmedLeft (GlyphArrangement::getStringWidth (bold, row.label) + 10.0f).toNearestInt(),
                          Justification::centredLeft, 1, 0.85f);

        auto values = [a, b] (const VoicingStore::Values& v)
        {
            return b < 0 ? formatValue (a, v[(size_t) a])
                         : "tight " + formatValue (a, v[(size_t) a]) + ", loose " + formatValue (b, v[(size_t) b]);
        };
        const auto factory = VoicingStore::factory();
        StringArray parts;
        parts.add ("Factory: " + values (factory));
        if (hasUserDefault && values (userDefault) != values (factory))
            parts.add ("my default: " + values (userDefault));
        if (const auto now = rowNow (row.a, live); now.isNotEmpty())
            parts.add (now);
        g.setColour (textDim);
        g.setFont (FontOptions (12.0f));
        g.drawFittedText (parts.joinIntoString (dot), line2.toNearestInt(), Justification::centredLeft, 1, 0.85f);
        return;
    }

    g.setColour (textDim);
    g.setFont (FontOptions (12.0f));
    g.drawFittedText ("Drag a value to change it (Shift for fine steps), double-click to type one, "
                      "right-click for factory or your default.",
                      line1.toNearestInt(), Justification::centredLeft, 1, 0.85f);
    g.setColour (textFaint);
    g.drawFittedText ("Each card is coloured like the knob it shapes. The dice tries a variation; Undo takes it back.",
                      line2.toNearestInt(), Justification::centredLeft, 1, 0.85f);
}

void AdvancedPanel::setHover (Card* card, int row)
{
    if (card == hoverCard && row == hoverRow) return;
    auto* old = hoverCard;
    hoverCard = card;
    hoverRow = row;
    if (old != nullptr) old->repaint();
    if (card != nullptr && card != old) card->repaint();
    repaint (helpArea);
}

//==============================================================================
void AdvancedPanel::beginChange (const void* source)
{
    // one undo step per gesture: a drag, or wheel turns close together on the same value
    const auto now = juce::Time::getMillisecondCounter();
    const bool sameGesture = source != nullptr && source == lastChangeSource && now - lastChangeTime < 800;
    lastChangeSource = source;
    lastChangeTime = now;
    if (sameGesture) return;

    const auto current = store.snapshot();
    if (undoStack.empty() || ! VoicingStore::same (undoStack.back(), current))
        undoStack.push_back (current);
    if (undoStack.size() > 200)
        undoStack.erase (undoStack.begin());
    redoStack.clear();
    updateButtons();
}

void AdvancedPanel::undo()
{
    const auto current = store.snapshot();
    while (! undoStack.empty() && VoicingStore::same (undoStack.back(), current))
        undoStack.pop_back();
    if (undoStack.empty())
    {
        updateButtons();
        return;
    }
    redoStack.push_back (current);
    const auto previous = undoStack.back();
    undoStack.pop_back();
    lastChangeSource = nullptr;
    setValues (previous);
}

void AdvancedPanel::redo()
{
    if (redoStack.empty()) return;
    undoStack.push_back (store.snapshot());
    const auto next = redoStack.back();
    redoStack.pop_back();
    lastChangeSource = nullptr;
    setValues (next);
}

void AdvancedPanel::setValues (const VoicingStore::Values& values)
{
    store.restore (values);
    valuesChanged();
}

void AdvancedPanel::valuesChanged()
{
    for (auto* card : cards)
        card->refresh();
    lastSeen = store.snapshot();
    updateButtons();
    repaint (statusArea);
    repaint (helpArea);
}

void AdvancedPanel::updateButtons()
{
    undoButton->setEnabled (canUndo());
    redoButton->setEnabled (canRedo());
    const bool isDefault = VoicingStore::same (store.snapshot(), hasUserDefault ? userDefault : VoicingStore::factory());
    defaultButton.setEnabled (! isDefault);
    defaultButton.setButtonText (isDefault && hasUserDefault ? "Saved as my default" : "Save as my default");
}

void AdvancedPanel::reloadUserDefault()
{
    hasUserDefault = PrismSpiralProcessor::hasUserDefaultVoicing();
    userDefault = hasUserDefault ? PrismSpiralProcessor::loadUserDefaultVoicing() : VoicingStore::factory();
}

void AdvancedPanel::readLive()
{
    auto raw = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };
    live.t = proc.voicing();
    live.pitch = raw ("expPlugged") > 0.5f ? raw ("expression") : raw ("pitch");
    live.primary = raw ("primary");
    live.secondary = raw ("secondary");
    live.tracking = raw ("tracking");
    live.tone = raw ("tone");
    live.magic = raw ("magic");
    live.magicOn = raw ("magicOn") > 0.5f;
    // peaks with a falling display
    live.outDb = juce::jmax (toDb (proc.meterOut.exchange (0.0f)), live.outDb - 1.5f);
    live.loopDb = juce::jmax (toDb (proc.meterLoop.exchange (0.0f)), live.loopDb - 1.5f);
    live.limiterDb = juce::jmin (toDb (proc.meterLimiter.exchange (1.0f)), juce::jmin (0.0f, live.limiterDb + 0.5f));
}

void AdvancedPanel::timerCallback()
{
    readLive();
    for (auto* card : cards)
        card->repaint (card->liveArea);
    if (hoverCard != nullptr)
        repaint (helpArea); // its "now" values move with the knobs

    // changed elsewhere: a session reload, the host's undo of a preset...
    const auto current = store.snapshot();
    if (current != lastSeen)
        valuesChanged();

    const bool ab = store.hearFactory.load();
    if (abButton.getToggleState() != ab)
        abButton.setToggleState (ab, juce::dontSendNotification);
    if (ab || ab != lastHearFactory)
        repaint (statusArea);
    lastHearFactory = ab;

    if (flashUntil != 0 && juce::Time::getMillisecondCounter() >= flashUntil)
    {
        flashUntil = 0;
        repaint (helpArea);
    }
}

bool AdvancedPanel::keyPressed (const juce::KeyPress& k)
{
    const auto cmd = juce::ModifierKeys::commandModifier, shift = juce::ModifierKeys::shiftModifier;
    if (k == juce::KeyPress ('z', cmd, 0))                                      { undo(); return true; }
    if (k == juce::KeyPress ('z', cmd | shift, 0) || k == juce::KeyPress ('y', cmd, 0)) { redo(); return true; }
    return false;
}

void AdvancedPanel::flash (const juce::String& message, bool isError)
{
    flashText = message;
    flashIsError = isError;
    flashUntil = juce::Time::getMillisecondCounter() + (isError ? 7000u : 4000u);
    repaint (helpArea);
}

void AdvancedPanel::showMenu (juce::PopupMenu& m, juce::Component& target, std::function<void (int)> then)
{
    m.setLookAndFeel (look.get());
    juce::Component::SafePointer<AdvancedPanel> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&target),
                     [safe, then = std::move (then)] (int result)
                     {
                         if (safe != nullptr && result != 0) then (result);
                     });
}

//==============================================================================
void AdvancedPanel::copyText()
{
    juce::SystemClipboard::copyTextToClipboard (proc.exportVoicingJson());
    flash ("Copied the settings to the clipboard as text. Paste them anywhere to share them.");
}

void AdvancedPanel::saveFile()
{
    const auto file = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                          .getChildFile ("Prism Spiral settings " + juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H%M") + ".json");
    chooser = std::make_unique<juce::FileChooser> ("Save the Prism Spiral settings", file, "*.json");
    juce::Component::SafePointer<AdvancedPanel> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [safe] (const juce::FileChooser& fc)
                          {
                              auto f = fc.getResult();
                              if (safe == nullptr || f == juce::File()) return;
                              if (! f.hasFileExtension ("json")) f = f.withFileExtension ("json");
                              if (f.replaceWithText (safe->proc.exportVoicingJson()))
                                  safe->flash ("Saved " + f.getFullPathName());
                              else
                                  safe->flash ("Couldn't write " + f.getFullPathName(), true);
                          });
}

void AdvancedPanel::openFile()
{
    chooser = std::make_unique<juce::FileChooser> ("Open Prism Spiral settings",
                                                   juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.json");
    juce::Component::SafePointer<AdvancedPanel> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe] (const juce::FileChooser& fc)
                          {
                              const auto f = fc.getResult();
                              if (safe == nullptr || ! f.existsAsFile()) return;
                              safe->importText (f.loadFileAsString(), f.getFileName());
                          });
}

void AdvancedPanel::importText (const juce::String& json, const juce::String& source)
{
    VoicingStore::Values values {};
    juce::String error;
    if (! PrismSpiralProcessor::parseVoicingJson (json, values, error))
    {
        flash (error, true);
        return;
    }
    beginChange (nullptr);
    setValues (values);
    flash ("Loaded the settings from " + source + ". Undo takes them back.");
}

void AdvancedPanel::saveDefault()
{
    proc.saveVoicingAsUserDefault();
    reloadUserDefault();
    updateButtons();
    repaint (statusArea);
    flash (hasUserDefault ? "Saved. New instances of Prism Spiral start with these settings."
                          : "Saved. New instances start with the factory settings.");
}

void AdvancedPanel::showOpenMenu()
{
    juce::PopupMenu m;
    m.addItem (1, "Open a settings file...");
    m.addItem (2, "Paste from the clipboard");
    showMenu (m, openButton, [this] (int r)
    {
        if (r == 1) openFile();
        if (r == 2) importText (juce::SystemClipboard::getTextFromClipboard(), "the clipboard");
    });
}

void AdvancedPanel::showResetMenu()
{
    const auto current = store.snapshot();
    juce::PopupMenu m;
    m.addItem (1, "Back to my default", hasUserDefault && ! VoicingStore::same (current, userDefault));
    m.addItem (2, "Back to the factory settings", store.numModified() > 0);
    m.addSeparator();
    m.addItem (3, "Forget my default (new instances start with factory)", hasUserDefault);
    showMenu (m, resetButton, [this] (int r)
    {
        if (r == 1 || r == 2)
        {
            beginChange (nullptr);
            setValues (r == 1 ? userDefault : VoicingStore::factory());
            flash (r == 1 ? "Back to your default. Undo takes it back." : "Back to the factory settings. Undo takes it back.");
        }
        else if (r == 3)
        {
            PrismSpiralProcessor::clearUserDefaultVoicing();
            reloadUserDefault();
            updateButtons();
            repaint (statusArea);
            flash ("Forgot your default: new instances start with the factory settings.");
        }
    });
}
