#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PrismDSP.h"
#include "MidiMap.h"
#include "Presets.h"

// The voicing (PrismTuning.h, edited in the Advanced panel) as the audio thread reads it:
// one atomic per value.
struct VoicingStore
{
    using Values = std::array<float, (size_t) prism::numTuning>;

    VoicingStore() { reset(); }
    void reset() { restore (factory()); }
    float get (int i) const { return values[(size_t) i].load(); }
    void set (int i, float v)
    {
        const auto& info = prism::tuningInfo[i];
        values[(size_t) i].store (juce::jlimit (info.min, info.max, v));
    }
    bool isModified (int i) const { return ! juce::approximatelyEqual (get (i), prism::factoryValue (i)); }
    int numModified() const
    {
        int n = 0;
        for (int i = 0; i < prism::numTuning; ++i) n += isModified (i) ? 1 : 0;
        return n;
    }
    prism::Tuning tuning() const
    {
        prism::Tuning t;
        for (int i = 0; i < prism::numTuning; ++i) t.*prism::tuningInfo[i].field = get (i);
        return t;
    }
    // what the engine plays: the factory voicing while A/B is on
    prism::Tuning active() const { return hearFactory.load() ? prism::Tuning {} : tuning(); }

    Values snapshot() const
    {
        Values v {};
        for (int i = 0; i < prism::numTuning; ++i) v[(size_t) i] = get (i);
        return v;
    }
    void restore (const Values& v) { for (int i = 0; i < prism::numTuning; ++i) set (i, v[(size_t) i]); }
    static Values factory()
    {
        Values v {};
        for (int i = 0; i < prism::numTuning; ++i) v[(size_t) i] = prism::factoryValue (i);
        return v;
    }
    // equal as far as saved text can tell (4 decimals)
    static bool same (const Values& a, const Values& b)
    {
        for (int i = 0; i < prism::numTuning; ++i)
        {
            const auto& info = prism::tuningInfo[i];
            if (std::abs (a[(size_t) i] - b[(size_t) i]) > 1.0e-4f * (info.max - info.min)) return false;
        }
        return true;
    }

    std::atomic<bool> hearFactory { false }; // A/B: play the factory voicing instead

private:
    std::array<std::atomic<float>, (size_t) prism::numTuning> values;
};

class PrismSpiralProcessor : public juce::AudioProcessor
{
    // before apvts: the parameters' text functions read the voicing (Pitch shows semitones)
    VoicingStore voicingStore;

public:
    PrismSpiralProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Host bypass button drives our own smooth, click-free bypass.
    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParam; }

    juce::AudioProcessorValueTreeState apvts;

    // ---- MIDI control (see MidiMap.h) ----
    prism::MidiMap midiMap;
    std::atomic<int> learnTarget { -1 };        // control waiting for MIDI learn, -1 = none
    std::atomic<juce::uint32> midiActivity { 0 }; // bumps on every CC received (drives the UI's MIDI LED)
    juce::RangedAudioParameter* midiParam (int target) const { return midiParams[(size_t) target]; }
    void saveMidiMapAsDefault();                // new instances start with this mapping
    void loadDefaultMidiMap();

    // ---- Advanced settings: the voicing of the engine (see PrismTuning.h, AdvancedPanel.h) ----
    // Not host parameters. Saved with the session (changed values only); a new instance starts
    // from the user's default, or the factory voicing if they never saved one.
    VoicingStore& voicingValues() { return voicingStore; }
    const VoicingStore& voicingValues() const { return voicingStore; }
    prism::Tuning voicing() const { return voicingStore.active(); }
    juce::String exportVoicingJson() const;                                  // the shareable text
    bool importVoicingJson (const juce::String& json, juce::String& error); // message thread
    // a full export, or just an object of id: value; ids it lacks get their factory value
    static bool parseVoicingJson (const juce::String& json, VoicingStore::Values&, juce::String& error);

    // The user's default, kept in this computer's settings file
    static VoicingStore::Values loadUserDefaultVoicing(); // factory when none is saved
    static bool hasUserDefaultVoicing();
    void saveVoicingAsUserDefault();                       // saving the factory values clears it
    static void clearUserDefaultVoicing();

    // ---- Presets (Presets.h): the knobs, the MAGIC switch and the voicing, by name ----
    PresetManager presets { *this };

    // where this computer's Prism Spiral settings live (default MIDI map, default voicing)
    static juce::PropertiesFile::Options settingsOptions();

    // Levels since the UI last looked (audio thread writes, UI takes with exchange)
    std::atomic<float> meterOut { 0 }, meterLimiter { 1 }, meterLoop { 0 };

private:
    juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    std::array<prism::Engine, 2> engines;
    juce::AudioBuffer<float> monoScratch;

    std::atomic<float>* pPitch = nullptr;
    std::atomic<float>* pPrimary = nullptr;
    std::atomic<float>* pSecondary = nullptr;
    std::atomic<float>* pTracking = nullptr;
    std::atomic<float>* pTone = nullptr;
    std::atomic<float>* pMagic = nullptr;
    std::atomic<float>* pMagicOn = nullptr;
    std::atomic<float>* pBypass = nullptr;
    std::atomic<float>* pExpression = nullptr;
    std::atomic<float>* pExpPlugged = nullptr;
    juce::AudioParameterBool* bypassParam = nullptr;
    juce::RangedAudioParameter* expPluggedParam = nullptr;
    std::array<juce::RangedAudioParameter*, (size_t) prism::numMidiTargets> midiParams {};

    void handleMidi (const juce::MidiBuffer&);
    const int bypassTarget = prism::midiTargetIndex ("bypass");
    const int expressionTarget = prism::midiTargetIndex ("expression");

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PrismSpiralProcessor)
};
