// MidiMap.h — MIDI CC → parameter table. Read on the audio thread, edited from the UI: all atomics.
#pragma once

#include <juce_core/juce_core.h>
#include <juce_data_structures/juce_data_structures.h>
#include <array>
#include <atomic>

namespace prism
{

// Every control that can be driven over MIDI, by parameter ID. Indices are stable within a session only;
// saved mappings use the IDs.
struct MidiTarget { const char* paramId; const char* displayName; };
inline constexpr MidiTarget midiTargets[] = {
    { "pitch",      "Pitch" },
    { "primary",    "Primary" },
    { "secondary",  "Secondary" },
    { "tracking",   "Tracking" },
    { "tone",       "Tone" },
    { "magic",      "Magic" },
    { "magicOn",    "Magic switch" },
    { "bypass",     "Activate switch" },
    { "expression", "Expression pedal" },
};
inline constexpr int numMidiTargets = (int) (sizeof (midiTargets) / sizeof (midiTargets[0]));

inline int midiTargetIndex (const juce::String& paramId)
{
    for (int i = 0; i < numMidiTargets; ++i)
        if (paramId == midiTargets[i].paramId) return i;
    return -1;
}

class MidiMap
{
public:
    MidiMap() { setDefaults(); }

    // CC 11 (expression) → pedal, CC 14-19 → knobs, CC 20/21 → footswitches.
    void setDefaults()
    {
        clear();
        assign (11, midiTargetIndex ("expression"));
        const char* knobs[] = { "pitch", "primary", "secondary", "tracking", "tone", "magic" };
        for (int i = 0; i < 6; ++i) assign (14 + i, midiTargetIndex (knobs[i]));
        assign (20, midiTargetIndex ("magicOn"));
        assign (21, midiTargetIndex ("bypass"));
        channel = 0;
    }

    void clear() { for (auto& t : ccTarget) t.store (-1); }

    int targetFor (int cc) const { return juce::isPositiveAndBelow (cc, 128) ? ccTarget[(size_t) cc].load() : -1; }

    int ccFor (int target) const
    {
        for (int cc = 0; cc < 128; ++cc)
            if (ccTarget[(size_t) cc].load() == target) return cc;
        return -1;
    }

    // One CC per control: assigning a control to a new CC frees its old one.
    void assign (int cc, int target)
    {
        if (! juce::isPositiveAndBelow (cc, 128) || ! juce::isPositiveAndBelow (target, numMidiTargets)) return;
        clearTarget (target);
        ccTarget[(size_t) cc].store (target);
    }

    void clearTarget (int target)
    {
        for (auto& t : ccTarget)
            if (t.load() == target) t.store (-1);
    }

    // "11:expression 14:pitch ..." — readable, and survives reordering of midiTargets.
    juce::String toString() const
    {
        juce::StringArray parts;
        for (int cc = 0; cc < 128; ++cc)
            if (const int t = ccTarget[(size_t) cc].load(); t >= 0)
                parts.add (juce::String (cc) + ":" + midiTargets[t].paramId);
        return parts.joinIntoString (" ");
    }

    void fromString (const juce::String& s)
    {
        clear();
        for (auto& part : juce::StringArray::fromTokens (s, " ", ""))
            assign (part.upToFirstOccurrenceOf (":", false, false).getIntValue(),
                    midiTargetIndex (part.fromFirstOccurrenceOf (":", false, false)));
    }

    juce::ValueTree toTree() const
    {
        juce::ValueTree t ("MIDI");
        t.setProperty ("map", toString(), nullptr);
        t.setProperty ("channel", channel.load(), nullptr);
        return t;
    }

    void fromTree (const juce::ValueTree& t)
    {
        fromString (t.getProperty ("map").toString());
        channel = juce::jlimit (0, 16, (int) t.getProperty ("channel", 0));
    }

    std::atomic<int> channel { 0 }; // 0 = omni, 1-16

private:
    std::array<std::atomic<int>, 128> ccTarget;
};

} // namespace prism
