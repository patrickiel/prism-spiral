// AdvancedPanel.h — Advanced settings: everything that shapes how Prism Spiral sounds and
// responds beyond its six knobs (the voicing, PrismTuning.h). Opens to the right of the pedal.
//
// The values sit in cards grouped by what you hear, each coloured like the knob it shapes, all on
// one screen. Drag a value to change it, double-click to type one, right-click for factory or
// your default. Changes are saved with the session; "Save as my default" makes new instances
// start with them, and Copy / Save as... hand them over as JSON.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "Themes.h"

class AdvancedPanel : public juce::Component, private juce::Timer
{
public:
    static constexpr int panelWidth = 920; // logical width; the height is the pedalboard's

    AdvancedPanel (PrismSpiralProcessor&, const prism::Theme&);
    ~AdvancedPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    std::function<void()> onClose;

    void undo();
    void redo();
    bool canUndo() const { return ! undoStack.empty(); }
    bool canRedo() const { return ! redoStack.empty(); }

    // What the knobs give right now, through the values you hear (factory while A/B is on).
    struct Live
    {
        prism::Tuning t;
        float pitch = 0.5f, primary = 0.5f, secondary = 0.5f, tracking = 0.7f, tone = 0.6f, magic = 0.0f;
        bool magicOn = false;
        float outDb = -120.0f, limiterDb = 0.0f, loopDb = -120.0f;
        float lag() const { return 1.0f - tracking; }
    };

private:
    class IconButton;
    class ValueBar;
    class Card;
    struct Look;

    void timerCallback() override;
    void beginChange (const void* source); // before an edit: keep the values for Undo
    void valuesChanged();                  // after any edit: bars, status and buttons follow
    void setValues (const VoicingStore::Values&);
    void reloadUserDefault();
    void updateButtons();
    void readLive();
    void setHover (Card*, int row);
    void flash (const juce::String&, bool isError = false);
    void copyText();
    void saveFile();
    void openFile();
    void importText (const juce::String& json, const juce::String& source);
    void saveDefault();
    void showOpenMenu();
    void showResetMenu();
    void showMenu (juce::PopupMenu&, juce::Component& target, std::function<void (int)>);
    void paintHelp (juce::Graphics&, juce::Rectangle<int>);
    juce::String statusText() const;

    PrismSpiralProcessor& proc;
    VoicingStore& store;
    std::unique_ptr<Look> look;
    Live live;
    VoicingStore::Values userDefault {};
    bool hasUserDefault = false;

    juce::OwnedArray<Card> cards;
    std::unique_ptr<IconButton> closeButton, undoButton, redoButton;
    juce::TextButton abButton { "A/B: hear factory" }, resetButton, copyButton { "Copy" },
                     saveButton { "Save as..." }, openButton, defaultButton;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Random random;

    juce::Rectangle<int> titleArea, statusArea, helpArea;
    std::vector<VoicingStore::Values> undoStack, redoStack;
    const void* lastChangeSource = nullptr;
    juce::uint32 lastChangeTime = 0;
    VoicingStore::Values lastSeen {};      // notices changes made elsewhere (session reload)
    Card* hoverCard = nullptr;
    int hoverRow = -1;
    juce::String flashText;
    bool flashIsError = false, lastHearFactory = false;
    juce::uint32 flashUntil = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AdvancedPanel)
};
