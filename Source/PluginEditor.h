#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "Themes.h"
#include "AdvancedPanel.h"
#include "PresetBar.h"

// Pedal-style knob: coloured value arc, round cap, pointer line.
class PedalLookAndFeel : public juce::LookAndFeel_V4
{
public:
    explicit PedalLookAndFeel (const prism::Theme& t) : theme (t) {}
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
private:
    const prism::Theme& theme;
};

// Rotary knob whose right-click opens a menu (MIDI learn) instead of dragging.
class PedalSlider : public juce::Slider
{
public:
    std::function<void()> onContextMenu;
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { if (onContextMenu) onContextMenu(); return; }
        Slider::mouseDown (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) Slider::mouseDrag (e); }
    void mouseUp (const juce::MouseEvent& e) override   { if (! e.mods.isPopupMenu()) Slider::mouseUp (e); }
};

// A footswitch bound to a bool parameter.
// Tap = latch on/off. If `momentaryOnHold`, holding it longer than 300 ms makes it
// momentary: it flips back when released (like the pedal's Magic and Activate switches).
class Footswitch : public juce::Component, private juce::Timer
{
public:
    Footswitch (juce::RangedAudioParameter& p, juce::String label, bool momentaryOnHold,
                bool ledWhenOff, bool ledOnRight);
    void setColours (juce::Colour led, juce::Colour labelColour) { ledColour = led; labelCol = labelColour; repaint(); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    std::function<void()> onContextMenu; // right-click (MIDI learn)

private:
    void timerCallback() override { repaint(); }
    bool isOn() const { return param.getValue() > 0.5f; }
    void set (bool on);

    juce::RangedAudioParameter& param;
    juce::String label;
    juce::Colour ledColour { juce::Colours::red }, labelCol { juce::Colours::white };
    bool momentary, invertLed, ledRight, wasOnAtPress = false;
    juce::uint32 pressTime = 0;
};

// Expression pedal, seen from above. Drag up = toe down = higher pitch. Mirrors the
// `expression` parameter, so MIDI CC / host automation move it too.
class ExpressionPedal : public juce::Component, private juce::Timer
{
public:
    ExpressionPedal (juce::RangedAudioParameter& expression, juce::RangedAudioParameter& plugged, const prism::Theme&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    std::function<void()> onContextMenu;
    std::function<float (float)> semitonesFor; // pedal position -> semitones, through the current voicing

    juce::Rectangle<float> treadleBounds() const;
    static constexpr int treadleTop = 8; // where the cable plugs in, in local coords

private:
    void timerCallback() override;
    void setValue (float v);

    juce::RangedAudioParameter& expr;
    juce::RangedAudioParameter& plugged;
    const prism::Theme& theme;
    float dragStartValue = 0.0f, lastValue = -1.0f, lastSemitones = 0.0f;
    bool lastPlugged = false, dragging = false;
};

// Component that delegates painting / clicks to the editor.
struct PaintBox : public juce::Component
{
    std::function<void (juce::Graphics&)> onPaint;
    std::function<void (const juce::MouseEvent&)> onMouseDown;
    void paint (juce::Graphics& g) override { if (onPaint) onPaint (g); }
    void mouseDown (const juce::MouseEvent& e) override { if (onMouseDown) onMouseDown (e); }
};

// The editor is a "pedalboard": the pedal, a cable, and an expression pedal. Everything is laid
// out at a fixed logical size inside `stage`, which is scaled to fit the window (75%-200%).
// The ADVANCED button opens the Advanced panel to the right of the stage, scaled the same; the
// preset selector (PresetBar.h) sits under it.
class PrismSpiralEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    static constexpr int defaultTheme = 1; // Retro Stripes
    static constexpr int stageW = 650, stageH = 580;

    explicit PrismSpiralEditor (PrismSpiralProcessor&, int themeIndex = defaultTheme);
    ~PrismSpiralEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

    // The Advanced panel (AdvancedPanel.h); the ADVANCED button top-left opens and closes it.
    void setAdvancedOpen (bool open);
    bool isAdvancedOpen() const { return advancedPanel != nullptr; }

private:
    struct Knob
    {
        PedalSlider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    void timerCallback() override;
    void layoutPedal();
    void paintStage (juce::Graphics&);
    void stageClicked (const juce::MouseEvent&);
    void showControlMenu (int midiTarget, juce::Component* near);
    void showMidiMenu();
    void togglePlugged();
    bool isPlugged() const { return expPluggedParam.getValue() > 0.5f; }
    void paintAdvancedButton (juce::Graphics&);
    int logicalWidth() const { return stageW + (advancedPanel != nullptr ? AdvancedPanel::panelWidth : 0); }
    double currentScale() const;
    void applySize (double scale);

    PrismSpiralProcessor& proc;
    std::vector<prism::Theme> themes;
    prism::Theme theme;
    PedalLookAndFeel lnf { theme };
    juce::RangedAudioParameter& expPluggedParam;

    PaintBox stage, pedal, midiButton, advancedButton;
    std::array<Knob, 6> knobs;
    Knob* pitchKnob = nullptr;
    juce::Label pitchOverrideText;
    Footswitch magicSwitch, bypassSwitch;
    ExpressionPedal expPedal;
    juce::Rectangle<int> titleArea;
    std::unique_ptr<AdvancedPanel> advancedPanel;
    PresetBar presetBar;

    // UI state polled by the timer
    juce::uint32 lastMidiActivity = 0, midiLedUntil = 0;
    int lastLearn = -1;
    bool lastPluggedUi = false;
    bool lastHearFactory = false;
    int lastVoicingModified = -1;
    float lastPitchRange = 0.0f;
    double scaleBeforePanel = 0.0, scaleWithPanel = 0.0; // to give the pedal its size back on close

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PrismSpiralEditor)
};
