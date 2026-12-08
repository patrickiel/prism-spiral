#include "Presets.h"
#include "PluginProcessor.h"

const char* const PresetManager::controlIds[PresetManager::numControls] = {
    "pitch", "primary", "secondary", "tracking", "tone", "magic", "magicOn"
};

namespace
{
juce::String jsonNumber (double v)
{
    auto s = juce::String (v, 4);
    if (s.containsChar ('.'))
        s = s.trimCharactersAtEnd ("0").trimCharactersAtEnd (".");
    return s == "-0" ? juce::String ("0") : s;
}

bool isNumber (const juce::var& v) { return v.isDouble() || v.isInt() || v.isInt64(); }
}

PresetManager::PresetManager (PrismSpiralProcessor& p) : proc (p) {}

//==============================================================================
std::vector<std::pair<juce::String, PresetManager::Sound>> PresetManager::factoryPresets() const
{
    // pitch, primary, secondary, tracking, tone, magic, magicOn; all with the factory voicing
    struct Spec { const char* name; std::array<float, numControls> c; };
    static const Spec specs[] = {
        { "Init",                   { 0.5f,  0.5f,  0.5f,  0.7f,  0.6f,  0.0f, 0.0f } },
        { "Lush Chorus",            { 0.53f, 0.6f,  0.5f,  0.65f, 0.65f, 0.0f, 0.0f } },
        { "Third Up Harmony",       { 1.0f,  0.67f, 0.5f,  0.8f,  0.7f,  0.0f, 0.0f } },
        { "Fourth Down, Octave Below", { 0.0f, 0.6f, 0.2f, 0.5f,  0.45f, 0.0f, 0.0f } },
        { "Dreamy Lo-Fi",           { 0.55f, 0.6f,  0.65f, 0.05f, 0.4f,  0.2f, 1.0f } },
        { "Spiral Up",              { 0.68f, 0.6f,  0.5f,  0.6f,  0.75f, 0.6f, 1.0f } },
        { "Spiral Down",            { 0.3f,  0.6f,  0.5f,  0.5f,  0.55f, 0.6f, 1.0f } },
        { "Self-Oscillation",       { 0.62f, 0.6f,  0.7f,  0.5f,  0.6f,  0.9f, 1.0f } },
    };
    std::vector<std::pair<juce::String, Sound>> out;
    for (const auto& s : specs)
    {
        Sound sound;
        sound.controls = s.c;
        for (int i = 0; i < prism::numTuning; ++i) sound.voicing[(size_t) i] = prism::factoryValue (i);
        out.emplace_back (s.name, sound);
    }
    return out;
}

juce::File PresetManager::folder()
{
    return PrismSpiralProcessor::settingsOptions().getDefaultFile().getSiblingFile ("Prism Spiral Presets");
}

std::vector<PresetManager::Entry> PresetManager::list() const
{
    std::vector<Entry> out;
    for (const auto& [name, sound] : factoryPresets())
        out.push_back ({ name, true, {} });

    auto files = folder().findChildFiles (juce::File::findFiles, false, juce::String ("*") + fileExtension);
    std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b)
               { return a.getFileNameWithoutExtension().compareNatural (b.getFileNameWithoutExtension()) < 0; });
    for (const auto& f : files)
        out.push_back ({ f.getFileNameWithoutExtension(), false, f });
    return out;
}

bool PresetManager::read (const Entry& e, Sound& sound) const
{
    if (e.factory)
    {
        for (auto& [name, s] : factoryPresets())
            if (name == e.name) { sound = s; return true; }
        return false;
    }
    juce::String error;
    return e.file.existsAsFile() && parse (e.file.loadFileAsString(), sound, error);
}

//==============================================================================
// With the expression pedal plugged in, the pedal is the Pitch you hear (the knob is ignored, like
// the hardware's EXP jack): a preset stores and sets the pedal's position then. Otherwise a preset
// loaded with the pedal in would play at wherever the pedal sits, e.g. Spiral Down going up.
bool PresetManager::pedalIsPitch() const { return proc.apvts.getParameter ("expPlugged")->getValue() > 0.5f; }

PresetManager::Sound PresetManager::capture() const
{
    Sound s;
    for (int i = 0; i < numControls; ++i)
        s.controls[(size_t) i] = proc.apvts.getParameter (controlIds[i])->getValue();
    if (pedalIsPitch())
        s.controls[0] = proc.apvts.getParameter ("expression")->getValue();
    s.voicing = proc.voicingValues().snapshot();
    return s;
}

void PresetManager::apply (const Sound& s)
{
    auto setParam = [] (juce::RangedAudioParameter* p, float v)
    {
        if (juce::approximatelyEqual (p->getValue(), v)) return;
        p->beginChangeGesture();
        p->setValueNotifyingHost (v);
        p->endChangeGesture();
    };
    for (int i = 0; i < numControls; ++i)
        setParam (proc.apvts.getParameter (controlIds[i]), s.controls[(size_t) i]);
    if (pedalIsPitch()) // the knob too, so unplugging keeps the preset's pitch
        setParam (proc.apvts.getParameter ("expression"), s.controls[0]);
    proc.voicingValues().restore (s.voicing);
}

bool PresetManager::same (const Sound& a, const Sound& b)
{
    for (int i = 0; i < numControls; ++i)
        if (std::abs (a.controls[(size_t) i] - b.controls[(size_t) i]) > 1.0e-4f) return false;
    return VoicingStore::same (a.voicing, b.voicing);
}

//==============================================================================
// The file: the controls by parameter id (0-1, as the host sees them; switches as true / false)
// and the voicing values that differ from factory, in their units.
juce::String PresetManager::soundToJson (const Sound& s)
{
    juce::StringArray controls, voicing;
    for (int i = 0; i < numControls; ++i)
    {
        const float v = s.controls[(size_t) i];
        controls.add ("    \"" + juce::String (controlIds[i]) + "\": "
                      + (juce::String (controlIds[i]) == "magicOn" ? juce::String (v > 0.5f ? "true" : "false") : jsonNumber (v)));
    }
    for (int i = 0; i < prism::numTuning; ++i)
        if (std::abs (s.voicing[(size_t) i] - prism::factoryValue (i)) > 1.0e-4f * (prism::tuningInfo[i].max - prism::tuningInfo[i].min))
            voicing.add ("    \"" + juce::String (prism::tuningInfo[i].id) + "\": " + jsonNumber (s.voicing[(size_t) i]));

    juce::String j;
    j << "{\n"
      << "  \"format\": \"prism-spiral-preset\",\n"
      << "  \"formatVersion\": 1,\n"
      << "  \"plugin\": \"" << JucePlugin_Name << " " << JucePlugin_VersionString << "\",\n"
      << "  \"controls\": {\n" << controls.joinIntoString (",\n") << "\n  },\n"
      << "  \"voicing\": {" << (voicing.isEmpty() ? juce::String() : "\n" + voicing.joinIntoString (",\n") + "\n  ") << "}\n"
      << "}\n";
    return j;
}

bool PresetManager::parse (const juce::String& json, Sound& s, juce::String& error) const
{
    juce::var parsed;
    if (juce::JSON::parse (json, parsed).failed() || parsed.getProperty ("format", {}).toString() != "prism-spiral-preset")
    {
        error = "That isn't a Prism Spiral preset.";
        return false;
    }
    // anything missing (a preset from an older version) gets its default
    const auto controls = parsed.getProperty ("controls", {});
    for (int i = 0; i < numControls; ++i)
    {
        const auto v = controls.getProperty (controlIds[i], {});
        float value = 0.0f;
        if (v.isBool())        value = (bool) v ? 1.0f : 0.0f;
        else if (isNumber (v)) value = juce::jlimit (0.0f, 1.0f, (float) v);
        else                   value = proc.apvts.getParameter (controlIds[i])->getDefaultValue();
        s.controls[(size_t) i] = value;
    }
    const auto voicing = parsed.getProperty ("voicing", {});
    for (int i = 0; i < prism::numTuning; ++i)
    {
        const auto& info = prism::tuningInfo[i];
        const auto v = voicing.getProperty (info.id, {});
        s.voicing[(size_t) i] = isNumber (v) ? juce::jlimit (info.min, info.max, (float) v) : prism::factoryValue (i);
    }
    return true;
}

juce::String PresetManager::toJson() const
{
    return soundToJson (capture());
}

bool PresetManager::applyJson (const juce::String& json, juce::String& error)
{
    Sound s;
    if (! parse (json, s, error)) return false;
    apply (s);
    return true;
}

//==============================================================================
// The lock guards only the current preset: parameters are never set while holding it (the host
// may call back into getStateInformation from another thread).
void PresetManager::setCurrent (const Entry& e, const Sound& s)
{
    const juce::ScopedLock sl (lock);
    currentEntry = e;
    baseline = s;
}

bool PresetManager::load (const Entry& e)
{
    Sound s;
    if (! read (e, s)) return false;
    apply (s);
    setCurrent (e, capture()); // as it landed (values clamped to their ranges)
    return true;
}

void PresetManager::step (int delta)
{
    const auto all = list();
    if (all.empty()) return;
    const auto cur = current();
    int index = -1;
    for (int i = 0; i < (int) all.size(); ++i)
        if (hasCurrent() && all[(size_t) i] == cur) index = i;
    const int n = (int) all.size();
    const int next = index < 0 ? (delta > 0 ? 0 : n - 1) : ((index + delta) % n + n) % n;
    load (all[(size_t) next]);
}

juce::String PresetManager::cleanName (const juce::String& name)
{
    // a name is also a file name: keep it legal on every system
    return juce::File::createLegalFileName (name.trim()).trim().substring (0, 64);
}

bool PresetManager::userPresetExists (const juce::String& name) const
{
    return folder().getChildFile (cleanName (name) + fileExtension).existsAsFile();
}

bool PresetManager::save (const juce::String& rawName, juce::String& error)
{
    const auto name = cleanName (rawName);
    if (name.isEmpty()) { error = "Give the preset a name."; return false; }
    const auto dir = folder();
    const auto file = dir.getChildFile (name + fileExtension);
    const auto sound = capture();
    if (! dir.createDirectory() || ! file.replaceWithText (soundToJson (sound)))
    {
        error = "Couldn't write " + file.getFullPathName();
        return false;
    }
    setCurrent ({ name, false, file }, sound);
    return true;
}

bool PresetManager::rename (const juce::String& rawName, juce::String& error)
{
    const juce::ScopedLock sl (lock);
    if (! currentEntry || currentEntry->factory) { error = "Only your own presets can be renamed."; return false; }
    const auto name = cleanName (rawName);
    if (name.isEmpty()) { error = "Give the preset a name."; return false; }
    const auto target = folder().getChildFile (name + fileExtension);
    // (File compares without case where the file system does: a change of case is no clash there)
    if (target.existsAsFile() && target != currentEntry->file)
    {
        error = "There is already a preset called " + name + ".";
        return false;
    }
    // a change of case only: through a temporary name, or a case-insensitive system sees no move
    auto from = currentEntry->file;
    if (from == target && from.getFileName() != target.getFileName())
    {
        const auto temp = from.getNonexistentSibling (false).withFileExtension (".renaming");
        if (from.moveFileTo (temp)) from = temp;
    }
    if (! from.moveFileTo (target))
    {
        error = "Couldn't rename " + currentEntry->file.getFullPathName();
        return false;
    }
    currentEntry->name = name;
    currentEntry->file = target;
    return true;
}

bool PresetManager::removeCurrent()
{
    const juce::ScopedLock sl (lock);
    if (! currentEntry || currentEntry->factory) return false;
    if (! currentEntry->file.deleteFile()) return false;
    currentEntry.reset(); // the sound stays as it is
    return true;
}

bool PresetManager::hasCurrent() const
{
    const juce::ScopedLock sl (lock);
    return currentEntry.has_value();
}

PresetManager::Entry PresetManager::current() const
{
    const juce::ScopedLock sl (lock);
    return currentEntry.value_or (Entry {});
}

bool PresetManager::isModified() const
{
    const auto now = capture();
    const juce::ScopedLock sl (lock);
    return currentEntry && ! same (now, baseline);
}

//==============================================================================
// The session keeps the preset's name and the sound it was loaded or saved with, so after a reload
// it shows the same name and knows whether the sound has changed since.
void PresetManager::writeState (juce::ValueTree& state) const
{
    const juce::ScopedLock sl (lock);
    state.removeChild (state.getChildWithName ("PRESET"), nullptr);
    if (! currentEntry) return;
    juce::ValueTree p ("PRESET");
    p.setProperty ("name", currentEntry->name, nullptr);
    p.setProperty ("factory", currentEntry->factory, nullptr);
    p.setProperty ("sound", soundToJson (baseline), nullptr);
    state.appendChild (p, nullptr);
}

void PresetManager::readState (const juce::ValueTree& state)
{
    Sound s;
    juce::String error;
    const auto p = state.getChildWithName ("PRESET");
    if (! p.isValid() || ! parse (p.getProperty ("sound").toString(), s, error))
    {
        const juce::ScopedLock sl (lock);
        currentEntry.reset();
        return;
    }
    const juce::String name = p.getProperty ("name");
    const bool factory = p.getProperty ("factory");
    setCurrent ({ name, factory, factory ? juce::File() : folder().getChildFile (name + fileExtension) }, s);
}
