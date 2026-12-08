#include "PluginEditor.h"

//==============================================================================
void PedalLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                         float startAngle, float endAngle, juce::Slider& s)
{
    using namespace juce;
    // A knob overridden by the expression pedal shows the pedal's value instead of its own.
    if (const auto* ov = s.getProperties().getVarPointer ("overrideValue"))
        pos = (float) *ov;
    const float d = (float) jmin (w, h) - 6.0f;
    const auto r = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).withSizeKeepingCentre (d, d);
    const float cx = r.getCentreX(), cy = r.getCentreY(), radius = d * 0.5f;
    const float arcR = radius - 5.0f;
    const float angle = startAngle + pos * (endAngle - startAngle);
    const bool bipolar = s.getProperties().getWithDefault ("bipolar", false);
    const float from = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;
    const auto arcCol = s.findColour (Slider::rotarySliderFillColourId);

    Path track;
    track.addCentredArc (cx, cy, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (theme.arcTrack);
    g.strokePath (track, PathStrokeType (5.0f, PathStrokeType::curved, PathStrokeType::rounded));

    if (std::abs (angle - from) > 0.01f)
    {
        Path val;
        val.addCentredArc (cx, cy, arcR, arcR, 0.0f, jmin (from, angle), jmax (from, angle), true);
        if (theme.glow)
        {
            g.setColour (arcCol.withAlpha (0.22f));
            g.strokePath (val, PathStrokeType (13.0f, PathStrokeType::curved, PathStrokeType::rounded));
        }
        g.setColour (arcCol);
        g.strokePath (val, PathStrokeType (5.0f, PathStrokeType::curved, PathStrokeType::rounded));
    }

    // cap
    const float capR = radius * 0.68f;
    auto cap = Rectangle<float> (capR * 2, capR * 2).withCentre ({ cx, cy });
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillEllipse (cap.translated (0, 3));
    g.setGradientFill (ColourGradient (theme.capTop, cx, cap.getY(), theme.capBottom, cx, cap.getBottom(), false));
    g.fillEllipse (cap);
    g.setColour (theme.capRing);
    g.drawEllipse (cap.reduced (0.75f), 1.5f);

    // pointer
    const Point<float> dir (std::sin (angle), -std::cos (angle));
    g.setColour (theme.pointer);
    g.drawLine ({ Point<float> (cx, cy) + dir * (capR * 0.25f), Point<float> (cx, cy) + dir * (capR * 0.85f) }, 3.0f);

    if (s.getProperties().contains ("overrideValue"))
    {
        // in the gap at the bottom of the ring, where the pointer never goes
        g.setColour (arcCol);
        g.setFont (FontOptions (11.0f, Font::bold));
        g.drawText ("EXP", Rectangle<float> (cx - 20.0f, cy + arcR - 8.0f, 40.0f, 14.0f), Justification::centred);
    }
}

//==============================================================================
Footswitch::Footswitch (juce::RangedAudioParameter& p, juce::String l, bool mom, bool ledWhenOff, bool ledOnRight)
    : param (p), label (std::move (l)), momentary (mom), invertLed (ledWhenOff), ledRight (ledOnRight)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    startTimerHz (20); // follow host automation
}

void Footswitch::set (bool on)
{
    param.beginChangeGesture();
    param.setValueNotifyingHost (on ? 1.0f : 0.0f);
    param.endChangeGesture();
}

void Footswitch::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) { if (onContextMenu) onContextMenu(); return; }
    wasOnAtPress = isOn();
    pressTime = juce::Time::getMillisecondCounter();
    set (! wasOnAtPress);
}

void Footswitch::mouseUp (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) return;
    const bool held = juce::Time::getMillisecondCounter() - pressTime > 300;
    if (momentary && held) // held = momentary: go back to how it was before the press
        set (wasOnAtPress);
}

void Footswitch::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    const bool ledLit = isOn() != invertLed;

    auto labelArea = b.removeFromBottom (20);
    // LED sits beside the switch, on the inner side (towards the other footswitch)
    auto ledColumn = ledRight ? b.removeFromRight (34) : b.removeFromLeft (34);
    auto ledArea = ledColumn.withSizeKeepingCentre (14, 14);
    auto sw = b;

    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillEllipse (ledArea.expanded (2));
    g.setColour (ledLit ? ledColour : ledColour.darker (2.0f).withMultipliedSaturation (0.5f));
    g.fillEllipse (ledArea);
    if (ledLit)
    {
        g.setColour (ledColour.withAlpha (0.25f));
        g.fillEllipse (ledArea.expanded (6));
    }

    g.setColour (labelCol);
    g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    g.drawText (label, labelArea.withX (sw.getX()).withWidth (sw.getWidth()), juce::Justification::centred);

    const float d = juce::jmin (sw.getWidth(), sw.getHeight()) - 6.0f;
    auto knob = sw.withSizeKeepingCentre (d, d);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillEllipse (knob.translated (0, 3));
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe8e8e8), knob.getTopLeft(),
                                             juce::Colour (0xff6d6d6d), knob.getBottomRight(), false));
    g.fillEllipse (knob);
    g.setColour (juce::Colour (0xff3a3a3a));
    g.drawEllipse (knob.reduced (d * 0.18f), 2.0f);
}

//==============================================================================
namespace
{
const juce::Colour boardColour (0xff1e1f24);
const juce::Colour boardText (0xffd9d6cf);

const juce::Rectangle<int> pedalBounds   { 160, 10, 480, 560 };
const juce::Rectangle<int> expBounds     { 12, 150, 126, 350 };
const juce::Rectangle<int> midiBounds    { 12, 512, 126, 26 };
const juce::Rectangle<int> learnBounds   { 0, 540, 150, 36 };
const juce::Rectangle<int> advancedBounds { 12, 12, 126, 26 };
const juce::Rectangle<int> presetBounds  { 12, 44, 126, 26 };
const juce::Rectangle<int> jackHitBounds { 70, 60, 100, 85 };
const juce::Point<float> socketCentre { 160.0f, 104.0f }; // EXP jack on the left side, like the hardware
}

//==============================================================================
ExpressionPedal::ExpressionPedal (juce::RangedAudioParameter& e, juce::RangedAudioParameter& p, const prism::Theme& t)
    : expr (e), plugged (p), theme (t)
{
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    startTimerHz (30);
}

juce::Rectangle<float> ExpressionPedal::treadleBounds() const
{
    return { 6.0f, (float) treadleTop, 86.0f, 262.0f };
}

void ExpressionPedal::timerCallback()
{
    const float v = expr.getValue();
    const bool p = plugged.getValue() > 0.5f;
    const float st = semitonesFor ? semitonesFor (v) : 0.0f;
    if (! juce::exactlyEqual (v, lastValue) || p != lastPlugged || ! juce::exactlyEqual (st, lastSemitones))
    {
        lastValue = v;
        lastPlugged = p;
        lastSemitones = st;
        repaint();
    }
}

void ExpressionPedal::setValue (float v)
{
    expr.setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, v));
}

void ExpressionPedal::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) { if (onContextMenu) onContextMenu(); return; }
    if (plugged.getValue() < 0.5f) // using the pedal plugs it in
    {
        plugged.beginChangeGesture();
        plugged.setValueNotifyingHost (1.0f);
        plugged.endChangeGesture();
    }
    dragging = true;
    dragStartValue = expr.getValue();
    expr.beginChangeGesture();
}

void ExpressionPedal::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging) return;
    const float speed = e.mods.isShiftDown() ? 0.2f : 1.0f; // shift = fine control
    setValue (dragStartValue - speed * (float) e.getDistanceFromDragStartY() / treadleBounds().getHeight());
}

void ExpressionPedal::mouseUp (const juce::MouseEvent&)
{
    if (dragging) expr.endChangeGesture();
    dragging = false;
}

void ExpressionPedal::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) return;
    expr.beginChangeGesture();
    setValue (expr.getDefaultValue());
    expr.endChangeGesture();
}

void ExpressionPedal::paint (juce::Graphics& g)
{
    using namespace juce;
    const float v = expr.getValue();
    const bool isPlugged = plugged.getValue() > 0.5f;
    const auto t = treadleBounds();

    {
        // unplugged: draw the pedal faded
        if (! isPlugged) g.beginTransparencyLayer (0.5f);

        // housing
        auto housing = t.expanded (3.0f);
        g.setColour (Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (housing.translated (0, 4), 10.0f);
        g.setGradientFill (ColourGradient (Colour (0xff3a3b41), housing.getX(), 0, Colour (0xff24252a), housing.getRight(), 0, false));
        g.fillRoundedRectangle (housing, 10.0f);

        // treadle plate, foreshortened: toe down = toe end further away (narrower), heel nearer
        const float toeInset = 3.0f + 9.0f * v, heelInset = 3.0f + 9.0f * (1.0f - v);
        const float top = t.getY() + 3.0f + 6.0f * v, bottom = t.getBottom() - 3.0f - 6.0f * (1.0f - v);
        Path plate;
        plate.startNewSubPath (t.getX() + toeInset, top);
        plate.lineTo (t.getRight() - toeInset, top);
        plate.lineTo (t.getRight() - heelInset, bottom);
        plate.lineTo (t.getX() + heelInset, bottom);
        plate.closeSubPath();
        const auto plateShape = plate.createPathWithRoundedCorners (7.0f);
        g.setGradientFill (ColourGradient (Colour (0xff4a4b52).withMultipliedBrightness (1.25f - 0.4f * v), 0, top,
                                           Colour (0xff2c2d33).withMultipliedBrightness (0.85f + 0.4f * v), 0, bottom, false));
        g.fillPath (plateShape);
        g.setColour (Colours::black.withAlpha (0.5f));
        g.strokePath (plateShape, PathStrokeType (1.2f));

        // rubber grip lines
        g.setColour (Colours::black.withAlpha (0.35f));
        for (int i = 1; i < 16; ++i)
        {
            const float f = (float) i / 16.0f;
            const float y = top + f * (bottom - top);
            const float inset = toeInset + f * (heelInset - toeInset) + 8.0f;
            g.drawLine (t.getX() + inset, y, t.getRight() - inset, y, 1.5f);
        }

        // position bar: rainbow segments from heel (bottom) to toe (top)
        const auto bar = Rectangle<float> (t.getRight() + 10.0f, t.getY(), 10.0f, t.getHeight());
        g.setColour (Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (bar.expanded (2.0f), 4.0f);
        constexpr int segs = 16;
        const float segH = bar.getHeight() / (float) segs;
        for (int i = 0; i < segs; ++i)
        {
            const float f = ((float) i + 0.5f) / (float) segs;
            auto seg = Rectangle<float> (bar.getX(), bar.getBottom() - (float) (i + 1) * segH, bar.getWidth(), segH).reduced (0.5f, 1.0f);
            const auto c = theme.knobColours[(size_t) jmin (5, i * 6 / segs)];
            g.setColour (f <= v ? c : c.withAlpha (0.15f));
            g.fillRoundedRectangle (seg, 1.5f);
        }
        // unison mark
        g.setColour (boardText.withAlpha (0.7f));
        g.drawLine (bar.getX() - 4.0f, bar.getCentreY(), bar.getX() - 1.0f, bar.getCentreY(), 1.5f);
        if (! isPlugged) g.endTransparencyLayer();
    }

    // labels
    auto text = getLocalBounds().toFloat().withTop (t.getBottom() + 8.0f);
    g.setColour (boardText);
    g.setFont (FontOptions (15.0f, Font::bold));
    const float st = semitonesFor ? semitonesFor (v) : 0.0f;
    g.drawText (isPlugged ? (st >= 0 ? "+" : "") + String (st, 1) + " st" : String ("--"),
                text.removeFromTop (22), Justification::centred);
    g.setFont (FontOptions (13.0f, Font::bold));
    g.drawText ("EXPRESSION", text.removeFromTop (20), Justification::centred);
    g.setColour (boardText.withAlpha (0.55f));
    g.setFont (FontOptions (13.0f));
    g.drawText (isPlugged ? "controls PITCH" : "click the jack to plug in", text.removeFromTop (20), Justification::centred);
}

//==============================================================================
PrismSpiralEditor::PrismSpiralEditor (PrismSpiralProcessor& p, int themeIndex)
    : AudioProcessorEditor (&p), proc (p),
      themes (prism::makeThemes()),
      theme (themes[(size_t) juce::jlimit (0, (int) themes.size() - 1, themeIndex)]),
      expPluggedParam (*p.apvts.getParameter ("expPlugged")),
      magicSwitch (*p.apvts.getParameter ("magicOn"), "MAGIC", true, false, true),
      bypassSwitch (*p.apvts.getParameter ("bypass"), "ACTIVATE", true, true, false),
      expPedal (*p.apvts.getParameter ("expression"), *p.apvts.getParameter ("expPlugged"), theme),
      presetBar (p, boardText, juce::Colour (0xff7ed492))
{
    addAndMakeVisible (stage);
    stage.onPaint = [this] (juce::Graphics& g) { paintStage (g); };
    stage.onMouseDown = [this] (const juce::MouseEvent& e) { stageClicked (e); };

    stage.addAndMakeVisible (pedal);
    pedal.setBounds (pedalBounds);
    pedal.onPaint = [this] (juce::Graphics& g)
    {
        juce::Path shape;
        shape.addRoundedRectangle (pedal.getLocalBounds().toFloat(), 14.0f);
        g.reduceClipRegion (shape);
        theme.paintBackground (g, pedal.getLocalBounds().toFloat(), titleArea.toFloat());
    };

    // Pedal layout: top row Secondary / Pitch / Primary, bottom row Magic / Tone / Tracking
    const char* ids[]   = { "secondary", "pitch", "primary", "magic", "tone", "tracking" };
    const char* names[] = { "SECONDARY", "PITCH", "PRIMARY", "MAGIC", "TONE", "TRACKING" };

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& k = knobs[i];
        k.slider.setLookAndFeel (&lnf);
        k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 140, 18);
        k.slider.setColour (juce::Slider::rotarySliderFillColourId, theme.knobColours[i]);
        k.slider.setColour (juce::Slider::textBoxTextColourId, theme.valueText);
        k.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        k.slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        if (juce::String (ids[i]) == "pitch" || juce::String (ids[i]) == "secondary")
            k.slider.getProperties().set ("bipolar", true); // noon = unison / off
        if (juce::String (ids[i]) == "pitch")
            pitchKnob = &k;
        pedal.addAndMakeVisible (k.slider);
        k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, ids[i], k.slider);
        auto* param = p.apvts.getParameter (ids[i]);
        k.slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
        const int target = prism::midiTargetIndex (ids[i]);
        k.slider.onContextMenu = [this, target, &k] { showControlMenu (target, &k.slider); };

        k.label.setText (names[i], juce::dontSendNotification);
        k.label.setJustificationType (juce::Justification::centred);
        k.label.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        k.label.setColour (juce::Label::textColourId, theme.labelText);
        k.label.setInterceptsMouseClicks (false, false);
        pedal.addAndMakeVisible (k.label);
    }

    // Shown in place of the Pitch knob's own value while the expression pedal overrides it.
    pitchOverrideText.setJustificationType (juce::Justification::centred);
    pitchOverrideText.setColour (juce::Label::textColourId, theme.valueText);
    pitchOverrideText.setInterceptsMouseClicks (false, false);
    pedal.addChildComponent (pitchOverrideText);

    magicSwitch.setColours (theme.magicLed, theme.switchLabel);
    bypassSwitch.setColours (theme.activeLed, theme.switchLabel);
    magicSwitch.onContextMenu  = [this] { showControlMenu (prism::midiTargetIndex ("magicOn"), &magicSwitch); };
    bypassSwitch.onContextMenu = [this] { showControlMenu (prism::midiTargetIndex ("bypass"), &bypassSwitch); };
    pedal.addAndMakeVisible (magicSwitch);
    pedal.addAndMakeVisible (bypassSwitch);

    stage.addAndMakeVisible (expPedal);
    expPedal.setBounds (expBounds);
    expPedal.onContextMenu = [this] { showControlMenu (prism::midiTargetIndex ("expression"), &expPedal); };
    expPedal.semitonesFor = [this] (float v) { return proc.voicing().semitones (v); };

    stage.addAndMakeVisible (midiButton);
    midiButton.setBounds (midiBounds);
    midiButton.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    midiButton.onMouseDown = [this] (const juce::MouseEvent&) { showMidiMenu(); };
    midiButton.onPaint = [this] (juce::Graphics& g)
    {
        auto b = midiButton.getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (boardText.withAlpha (0.08f));
        g.fillRoundedRectangle (b, 6.0f);
        g.setColour (boardText.withAlpha (0.3f));
        g.drawRoundedRectangle (b, 6.0f, 1.0f);
        auto led = b.removeFromLeft (26).withSizeKeepingCentre (8, 8);
        const bool lit = juce::Time::getMillisecondCounter() < midiLedUntil;
        g.setColour (lit ? theme.activeLed : juce::Colours::black.withAlpha (0.5f));
        g.fillEllipse (led);
        g.setColour (boardText);
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText (juce::CharPointer_UTF8 ("MIDI  \xe2\x96\xbe"), b.withTrimmedRight (26), juce::Justification::centred);
    };

    // ADVANCED: opens the Advanced panel. Its LED is lit while those settings differ from factory.
    stage.addAndMakeVisible (advancedButton);
    advancedButton.setBounds (advancedBounds);
    advancedButton.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    advancedButton.setTitle ("Advanced settings");
    advancedButton.onMouseDown = [this] (const juce::MouseEvent& e)
    {
        if (! e.mods.isPopupMenu()) setAdvancedOpen (advancedPanel == nullptr);
    };
    advancedButton.onPaint = [this] (juce::Graphics& g) { paintAdvancedButton (g); };

    stage.addAndMakeVisible (presetBar);
    presetBar.setBounds (presetBounds);

    layoutPedal();

    // read the saved size first: setting the limits below already triggers resized()
    const double scale = juce::jlimit (0.75, 2.0, (double) proc.apvts.state.getProperty ("uiScale", 1.0));
    // Resize only with the corner grip, which keeps the pedal's proportions. (Window edges dragged by
    // the window manager can't be held to an aspect ratio on every system.)
    setResizable (false, true);
    if ((bool) proc.apvts.state.getProperty ("advancedOpen", false))
    {
        scaleBeforePanel = scale;
        setAdvancedOpen (true); // sizes the window too
    }
    else
        applySize (scale);

    timerCallback();
    startTimerHz (30);
}

PrismSpiralEditor::~PrismSpiralEditor()
{
    for (auto& k : knobs) k.slider.setLookAndFeel (nullptr);
}

void PrismSpiralEditor::layoutPedal()
{
    auto area = pedal.getLocalBounds().reduced (14);

    auto layoutRow = [this] (juce::Rectangle<int> row, size_t first)
    {
        const int w = row.getWidth() / 3;
        for (size_t i = first; i < first + 3; ++i)
        {
            auto cell = row.removeFromLeft (w).reduced (6);
            knobs[i].label.setBounds (cell.removeFromBottom (20)); // name under the knob, like the pedal
            knobs[i].slider.setBounds (cell);
        }
    };

    layoutRow (area.removeFromTop (150), 0);   // Secondary, Pitch, Primary
    area.removeFromTop (6);
    layoutRow (area.removeFromTop (150), 3);   // Magic, Tone, Tracking

    titleArea = area.removeFromTop (64);

    // footswitches in the bottom corners, LEDs between them
    auto switches = area.reduced (8, 0);
    magicSwitch.setBounds (switches.removeFromLeft (150));
    bypassSwitch.setBounds (switches.removeFromRight (150));

    pitchOverrideText.setBounds (pitchKnob->slider.getBounds().removeFromBottom (18));
}

void PrismSpiralEditor::paint (juce::Graphics& g)
{
    g.fillAll (boardColour); // also fills any letterbox margin when the window's aspect differs
}

void PrismSpiralEditor::resized()
{
    const int w = logicalWidth();
    const float s = juce::jmin ((float) getWidth() / (float) w, (float) getHeight() / stageH);
    if (s <= 0.0f) return;
    const auto t = juce::AffineTransform::scale (s).translated ((getWidth() - w * s) * 0.5f, (getHeight() - stageH * s) * 0.5f);
    stage.setBounds (0, 0, stageW, stageH);
    stage.setTransform (t);
    if (advancedPanel != nullptr)
    {
        advancedPanel->setBounds (stageW, 0, AdvancedPanel::panelWidth, stageH);
        advancedPanel->setTransform (t);
    }
    proc.apvts.state.setProperty ("uiScale", s, nullptr); // remembered with the session
}

double PrismSpiralEditor::currentScale() const
{
    return getHeight() > 0 ? juce::jlimit (0.75, 2.0, (double) getHeight() / stageH)
                           : juce::jlimit (0.75, 2.0, (double) proc.apvts.state.getProperty ("uiScale", 1.0));
}

// The window keeps the board's proportions: the stage, plus the Advanced panel while it's open.
// It also stays on the screen: the panel makes it much wider.
void PrismSpiralEditor::applySize (double scale)
{
    const int w = logicalWidth();
    // not on screen yet (just opened): the host will most likely show it on the main display
    const auto& displays = juce::Desktop::getInstance().getDisplays();
    const auto onScreen = getScreenBounds();
    if (const auto* display = onScreen.isEmpty() ? displays.getPrimaryDisplay() : displays.getDisplayForRect (onScreen))
        scale = juce::jmin (scale, display->userBounds.getWidth() * 0.96 / w, display->userBounds.getHeight() * 0.92 / stageH);
    scale = juce::jlimit (0.75, 2.0, scale);
    setResizeLimits (w * 3 / 4, stageH * 3 / 4, w * 2, stageH * 2);
    getConstrainer()->setFixedAspectRatio ((double) w / stageH);
    setSize (juce::roundToInt (w * scale), juce::roundToInt (stageH * scale));
}

void PrismSpiralEditor::setAdvancedOpen (bool open)
{
    if (open == (advancedPanel != nullptr)) return;
    // keep the current scale: the window grows or shrinks by the panel's width
    double scale = currentScale();
    if (open)
    {
        if (scaleBeforePanel <= 0.0) scaleBeforePanel = scale;
        advancedPanel = std::make_unique<AdvancedPanel> (proc, theme);
        juce::Component::SafePointer<PrismSpiralEditor> safe (this);
        // deferred: this comes from the panel's own button, so don't delete it under it
        advancedPanel->onClose = [safe] { juce::MessageManager::callAsync ([safe] { if (safe) safe->setAdvancedOpen (false); }); };
        addAndMakeVisible (*advancedPanel);
    }
    else
    {
        advancedPanel.reset();
        // shrunk to fit the screen when it opened, and not resized since: the pedal's own size again
        if (scaleBeforePanel > 0.0 && std::abs (scale - scaleWithPanel) < 0.01)
            scale = scaleBeforePanel;
        scaleBeforePanel = 0.0;
    }
    proc.apvts.state.setProperty ("advancedOpen", open, nullptr);
    applySize (scale);
    if (open) scaleWithPanel = currentScale();
    advancedButton.repaint();
}

void PrismSpiralEditor::paintAdvancedButton (juce::Graphics& g)
{
    using namespace juce;
    const bool open = advancedPanel != nullptr;
    const bool modified = proc.voicingValues().numModified() > 0;
    const bool hearFactory = proc.voicingValues().hearFactory.load();

    auto b = advancedButton.getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (boardText.withAlpha (open ? 0.2f : 0.08f));
    g.fillRoundedRectangle (b, 6.0f);
    g.setColour (boardText.withAlpha (open ? 0.6f : 0.3f));
    g.drawRoundedRectangle (b, 6.0f, 1.0f);

    // LED: lit while the advanced settings differ from factory
    auto led = b.removeFromLeft (22).withTrimmedLeft (6).withSizeKeepingCentre (8, 8);
    g.setColour (modified ? Colour (0xffffc94a) : Colours::black.withAlpha (0.5f));
    g.fillEllipse (led);

    g.setColour (boardText);
    g.setFont (FontOptions (12.5f, Font::bold));
    const String text = hearFactory ? String ("A/B: FACTORY")
                                    : "ADVANCED " + String (CharPointer_UTF8 (open ? "\xe2\x97\x82" : "\xe2\x96\xb8"));
    g.drawFittedText (text, b.toNearestInt().withTrimmedRight (6), Justification::centred, 1, 0.9f);
}

void PrismSpiralEditor::paintStage (juce::Graphics& g)
{
    using namespace juce;
    g.fillAll (boardColour);

    // pedal drop shadow
    g.setColour (Colours::black.withAlpha (0.4f));
    g.fillRoundedRectangle (pedalBounds.toFloat().translated (0, 5).expanded (2), 16.0f);

    // input jack on the pedal's side
    const auto sc = socketCentre;
    g.setGradientFill (ColourGradient (Colour (0xffd0d0d0), sc.x, sc.y - 15, Colour (0xff6a6a6a), sc.x, sc.y + 15, false));
    g.fillEllipse (Rectangle<float> (30, 30).withCentre (sc));
    g.setColour (Colours::black);
    g.fillEllipse (Rectangle<float> (13, 13).withCentre (sc));
    g.setColour (boardText.withAlpha (0.8f));
    g.setFont (FontOptions (16.0f, Font::bold));
    g.drawText ("EXP", Rectangle<float> (sc.x - 66, sc.y - 35, 58, 20), Justification::centredRight);

    // cable + plug
    const Point<float> pedalEnd ((float) expBounds.getX() + expPedal.treadleBounds().getCentreX(),
                                 (float) expBounds.getY() + ExpressionPedal::treadleTop);
    Path cable;
    auto drawPlug = [&g] (Rectangle<float> sleeve, Rectangle<float> body)
    {
        g.setGradientFill (ColourGradient (Colour (0xffe6e6e6), sleeve.getX(), sleeve.getY(), Colour (0xff7a7a7a), sleeve.getX(), sleeve.getBottom(), false));
        g.fillRect (sleeve);
        g.setGradientFill (ColourGradient (Colour (0xff3b3b3e), body.getX(), body.getY(), Colour (0xff111113), body.getX(), body.getBottom(), false));
        g.fillRoundedRectangle (body, 4.0f);
    };

    if (isPlugged())
    {
        cable.startNewSubPath (sc.x - 40, sc.y);
        cable.cubicTo ({ sc.x - 70, sc.y }, { pedalEnd.x, sc.y - 6 }, pedalEnd);
    }
    else
    {
        cable.startNewSubPath (pedalEnd);
        cable.cubicTo ({ pedalEnd.x, pedalEnd.y - 10 }, { sc.x - 96, sc.y + 24 }, { sc.x - 78, sc.y + 24 });
    }
    g.setColour (Colour (0xff0c0c0e));
    g.strokePath (cable, PathStrokeType (9.0f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (Colours::white.withAlpha (0.12f));
    g.strokePath (cable, PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::rounded),
                  AffineTransform::translation (-1.5f, -2.0f));

    if (isPlugged())
        drawPlug ({ sc.x - 15, sc.y - 6, 15, 12 }, { sc.x - 42, sc.y - 11, 30, 22 });
    else
    {
        // plug lying loose just below the jack, pointing at it
        g.setColour (Colours::black.withAlpha (0.3f));
        g.fillRoundedRectangle (Rectangle<float> (sc.x - 80, sc.y + 13, 30, 22).translated (2, 3), 4.0f);
        drawPlug ({ sc.x - 51, sc.y + 18, 15, 12 }, { sc.x - 80, sc.y + 13, 30, 22 });
    }

    // MIDI learn status
    if (const int learn = proc.learnTarget.load(); learn >= 0)
    {
        const bool blink = (Time::getMillisecondCounter() / 400) % 2 == 0;
        g.setColour (theme.activeLed.withAlpha (blink ? 1.0f : 0.5f));
        g.setFont (FontOptions (11.0f, Font::bold));
        g.drawFittedText ("LEARN: " + String (prism::midiTargets[learn].displayName).toUpperCase()
                              + "\nmove a MIDI control",
                          learnBounds, Justification::centred, 2);
    }
}

void PrismSpiralEditor::stageClicked (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu() && jackHitBounds.contains (e.getPosition()))
        togglePlugged();
}

void PrismSpiralEditor::togglePlugged()
{
    expPluggedParam.beginChangeGesture();
    expPluggedParam.setValueNotifyingHost (isPlugged() ? 0.0f : 1.0f);
    expPluggedParam.endChangeGesture();
}

void PrismSpiralEditor::timerCallback()
{
    // expression jack: defeat the Pitch knob while plugged, and show the pedal's value on it
    const bool plugged = isPlugged();
    auto& pitch = pitchKnob->slider;
    if (plugged)
    {
        auto* expr = proc.apvts.getParameter ("expression");
        const float v = expr->getValue();
        if (! pitch.getProperties().contains ("overrideValue") || ! juce::exactlyEqual ((float) pitch.getProperties()["overrideValue"], v))
        {
            pitch.getProperties().set ("overrideValue", v);
            pitchOverrideText.setText (expr->getCurrentValueAsText(), juce::dontSendNotification);
            pitch.repaint();
        }
    }
    if (plugged != lastPluggedUi || pitch.isEnabled() == plugged)
    {
        lastPluggedUi = plugged;
        pitch.setEnabled (! plugged);
        if (! plugged) pitch.getProperties().remove ("overrideValue");
        pitch.setColour (juce::Slider::textBoxTextColourId, plugged ? juce::Colours::transparentBlack : theme.valueText);
        pitchOverrideText.setVisible (plugged);
        pitch.repaint();
        stage.repaint(); // cable
    }


    const auto activity = proc.midiActivity.load();
    const auto now = juce::Time::getMillisecondCounter();
    if (activity != lastMidiActivity)
    {
        lastMidiActivity = activity;
        midiLedUntil = now + 150;
        midiButton.repaint();
    }
    else if (midiLedUntil != 0 && now >= midiLedUntil)
    {
        midiLedUntil = 0;
        midiButton.repaint();
    }

    const int learn = proc.learnTarget.load();
    if (learn >= 0 || learn != lastLearn)
        stage.repaint (learnBounds);
    lastLearn = learn;

    // advanced settings: the button's LED, and knob texts that depend on the pitch range
    const int modified = proc.voicingValues().numModified();
    const bool hearFactory = proc.voicingValues().hearFactory.load();
    if (modified != lastVoicingModified || hearFactory != lastHearFactory)
    {
        lastVoicingModified = modified;
        lastHearFactory = hearFactory;
        advancedButton.repaint();
    }
    const auto t = proc.voicing();
    const float pitchRange = t.pitchDown * 1000.0f + t.pitchUp + t.pitchCurve * 0.001f;
    if (! juce::exactlyEqual (pitchRange, lastPitchRange))
    {
        lastPitchRange = pitchRange;
        pitch.updateText();
        if (plugged)
            pitchOverrideText.setText (proc.apvts.getParameter ("expression")->getCurrentValueAsText(), juce::dontSendNotification);
    }
}

void PrismSpiralEditor::showControlMenu (int target, juce::Component* near)
{
    if (target < 0) return;
    const int cc = proc.midiMap.ccFor (target);
    const bool learning = proc.learnTarget.load() == target;

    juce::PopupMenu m;
    m.addSectionHeader (juce::String (prism::midiTargets[target].displayName)
                        + (cc >= 0 ? "  -  CC " + juce::String (cc) : "  -  no MIDI CC"));
    m.addItem (1, learning ? "Cancel MIDI Learn" : "MIDI Learn...");
    m.addItem (2, "Clear MIDI CC", cc >= 0);

    juce::Component::SafePointer<PrismSpiralEditor> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (near),
                     [safe, target, learning] (int r)
                     {
                         if (safe == nullptr) return;
                         if (r == 1) safe->proc.learnTarget = learning ? -1 : target;
                         if (r == 2) safe->proc.midiMap.clearTarget (target);
                     });
}

void PrismSpiralEditor::showMidiMenu()
{
    auto& map = proc.midiMap;
    juce::PopupMenu channels;
    channels.addItem (100, "Omni (all channels)", true, map.channel.load() == 0);
    for (int ch = 1; ch <= 16; ++ch)
        channels.addItem (100 + ch, "Channel " + juce::String (ch), true, map.channel.load() == ch);

    juce::PopupMenu m;
    m.addSectionHeader ("MIDI CC mapping (right-click a control to learn)");
    for (int t = 0; t < prism::numMidiTargets; ++t)
    {
        const int cc = map.ccFor (t);
        m.addItem (1000 + t, juce::String (prism::midiTargets[t].displayName) + ":  "
                                 + (cc >= 0 ? "CC " + juce::String (cc) : juce::String ("-")),
                   false);
    }
    m.addSeparator();
    m.addSubMenu ("MIDI channel", channels);
    m.addItem (1, "Reset to factory CCs");
    m.addItem (2, "Save this mapping as default for new instances");
    if (proc.learnTarget.load() >= 0)
        m.addItem (3, "Cancel MIDI Learn");

    juce::Component::SafePointer<PrismSpiralEditor> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&midiButton),
                     [safe] (int r)
                     {
                         if (safe == nullptr) return;
                         auto& p = safe->proc;
                         if (r >= 100 && r <= 116) p.midiMap.channel = r - 100;
                         else if (r == 1) p.midiMap.setDefaults();
                         else if (r == 2) p.saveMidiMapAsDefault();
                         else if (r == 3) p.learnTarget = -1;
                     });
}
