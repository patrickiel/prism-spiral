// Presets.h — named sounds: the knobs, the MAGIC switch and the Advanced settings (the voicing).
//
// Factory presets are built in; the user's own are .prismpreset files (JSON) in one folder next
// to the settings file, so they can be copied, shared or backed up as files. A preset keeps only
// the voicing values that differ from factory, like a session does. Bypass and plugging in the
// expression pedal are playing controls: presets leave them alone. While the pedal is plugged in it
// is the Pitch, so a preset sets (and saves) the pedal's position as its Pitch.
//
// Message thread, except writeState / readState, which the host may call from another thread.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PrismTuning.h"

class PrismSpiralProcessor;

class PresetManager
{
public:
    static constexpr const char* fileExtension = ".prismpreset";
    static constexpr int numControls = 7;
    static const char* const controlIds[numControls]; // the parameters a preset sets

    struct Entry
    {
        juce::String name;
        bool factory = false;
        juce::File file; // user presets
        bool operator== (const Entry& o) const { return name == o.name && factory == o.factory; }
    };

    explicit PresetManager (PrismSpiralProcessor&);

    // factory presets first, then the user's in alphabetical order
    std::vector<Entry> list() const;
    static juce::File folder();

    bool load (const Entry&);
    void step (int delta); // the next / previous preset in the list, wrapping round

    // Saves the current sound as a user preset and makes it the current one; replaces a user
    // preset of the same name.
    bool save (const juce::String& name, juce::String& error);
    bool rename (const juce::String& newName, juce::String& error); // the current user preset
    bool removeCurrent();                                            // the current user preset
    bool userPresetExists (const juce::String& name) const;
    static juce::String cleanName (const juce::String&);

    bool hasCurrent() const;
    Entry current() const;
    bool isModified() const; // the sound differs from the current preset as loaded or saved

    // the current preset's name, in the session
    void writeState (juce::ValueTree& state) const;
    void readState (const juce::ValueTree& state);

    // the preset file's text; false if it isn't a Prism Spiral preset
    juce::String toJson() const;
    bool applyJson (const juce::String& json, juce::String& error);

private:
    struct Sound
    {
        std::array<float, numControls> controls {};
        std::array<float, (size_t) prism::numTuning> voicing {};
    };
    bool pedalIsPitch() const;
    Sound capture() const;
    void apply (const Sound&);
    bool parse (const juce::String& json, Sound&, juce::String& error) const;
    static juce::String soundToJson (const Sound&);
    static bool same (const Sound&, const Sound&);
    std::vector<std::pair<juce::String, Sound>> factoryPresets() const;
    bool read (const Entry&, Sound&) const;
    void setCurrent (const Entry&, const Sound&);

    PrismSpiralProcessor& proc;
    juce::CriticalSection lock;
    std::optional<Entry> currentEntry;
    Sound baseline; // the current preset as loaded or saved

    JUCE_DECLARE_NON_COPYABLE (PresetManager)
};
