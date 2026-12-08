// PresetBar.h — the preset selector on the board, under the ADVANCED button:
//   [◂]  Preset name *  [▸]
// The arrows step through the presets; the name opens the menu (pick a preset, Save, Save as,
// Rename, Delete, Show folder). A * after the name: the sound has changed since it was loaded or
// saved. Names are typed in place, in the bar itself.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

class PresetBar : public juce::Component, private juce::Timer
{
public:
    PresetBar (PrismSpiralProcessor&, juce::Colour text, juce::Colour accent);
    ~PresetBar() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;

    void showMenu();
    void step (int delta);
    void saveCurrent();                  // over the current user preset, or ask for a name
    void askName (bool forRename);       // type a name in the bar
    bool isEditingName() const { return nameEditor != nullptr; }
    juce::String displayText() const;    // what the bar shows (for the tests)

private:
    enum class Zone { none, prev, name, next };
    Zone zoneAt (juce::Point<int>) const;
    void timerCallback() override;
    void finishName (bool commit);
    void commitName (const juce::String& name, bool forRename);
    void flash (const juce::String&);
    void showError (const juce::String&);

    PresetManager& presets;
    juce::Colour textCol, accentCol;
    Zone hover = Zone::none;
    std::unique_ptr<juce::TextEditor> nameEditor, closedEditor;
    bool renaming = false;
    juce::String lastText, flashText;
    juce::uint32 flashUntil = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PresetBar)
};
