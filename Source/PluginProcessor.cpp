#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
juce::String semitoneText (float st)
{
    static const char* names[] = { "unison", "min 2nd", "maj 2nd", "min 3rd", "maj 3rd", "4th",
                                   "tritone", "5th", "min 6th", "maj 6th", "min 7th", "maj 7th", "octave" };
    const int nearest = juce::roundToInt (std::abs (st));
    juce::String s = (st >= 0 ? "+" : "") + juce::String (st, 2) + " st";
    if (std::abs (std::abs (st) - (float) nearest) < 0.15f)
        s << "  (" << names[nearest] << (nearest > 0 ? (st > 0 ? " up" : " down") : "") << ")";
    else if (std::abs (st) < 0.5f)
        s << "  (detune)";
    return s;
}

juce::String percentText (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; }

juce::String secondaryText (float v, int)
{
    const int amount = juce::roundToInt (std::abs (2.0f * v - 1.0f) * 100.0f);
    if (amount == 0) return "off";
    return juce::String (v < 0.5f ? "oct down " : "oct up ") + juce::String (amount) + "%";
}
}

juce::PropertiesFile::Options PrismSpiralProcessor::settingsOptions()
{
    juce::PropertiesFile::Options o;
    o.applicationName = "PrismSpiral";
    o.folderName = "PrismAudio";
    o.filenameSuffix = ".settings";
    o.osxLibrarySubFolder = "Application Support";
    return o;
}

juce::AudioProcessorValueTreeState::ParameterLayout PrismSpiralProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    auto knob = [&] (const char* id, const char* name, float def,
                     std::function<String (float, int)> toText = percentText)
    {
        layout.add (std::make_unique<AudioParameterFloat> (
            ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 1.0f), def,
            AudioParameterFloatAttributes().withStringFromValueFunction (std::move (toText))));
    };

    // Pitch and the expression pedal show semitones through the current voicing's pitch range
    auto pitchText = [this] (float v, int) { return semitoneText (voicing().semitones (v)); };
    knob ("pitch",     "Pitch",     0.5f, pitchText);
    knob ("primary",   "Primary",   0.5f);
    knob ("secondary", "Secondary", 0.5f, secondaryText); // bipolar: noon = off
    knob ("tracking",  "Tracking",  0.7f);                // clockwise = tight
    knob ("tone",      "Tone",      0.6f);
    knob ("magic",     "Magic",     0.0f);
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "magicOn", 1 }, "Magic Switch", false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    // Expression jack, like the hardware: with a pedal plugged in, the pedal sets Pitch
    // (heel = Pitch fully left, toe = fully right) and the Pitch knob is ignored.
    knob ("expression", "Expression", 0.5f, pitchText);
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "expPlugged", 1 }, "Expression Plugged", false));
    return layout;
}

PrismSpiralProcessor::PrismSpiralProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PrismSpiral", createLayout())
{
    pPitch     = apvts.getRawParameterValue ("pitch");
    pPrimary   = apvts.getRawParameterValue ("primary");
    pSecondary = apvts.getRawParameterValue ("secondary");
    pTracking  = apvts.getRawParameterValue ("tracking");
    pTone      = apvts.getRawParameterValue ("tone");
    pMagic     = apvts.getRawParameterValue ("magic");
    pMagicOn   = apvts.getRawParameterValue ("magicOn");
    pBypass    = apvts.getRawParameterValue ("bypass");
    pExpression = apvts.getRawParameterValue ("expression");
    pExpPlugged = apvts.getRawParameterValue ("expPlugged");
    bypassParam = dynamic_cast<juce::AudioParameterBool*> (apvts.getParameter ("bypass"));
    expPluggedParam = apvts.getParameter ("expPlugged");
    for (int i = 0; i < prism::numMidiTargets; ++i)
        midiParams[(size_t) i] = apvts.getParameter (prism::midiTargets[i].paramId);
    loadDefaultMidiMap();
    voicingStore.restore (loadUserDefaultVoicing()); // a session, if the host loads one, replaces it
}

void PrismSpiralProcessor::loadDefaultMidiMap()
{
    juce::PropertiesFile settings (settingsOptions());
    if (settings.containsKey ("midiMap"))
    {
        midiMap.fromString (settings.getValue ("midiMap"));
        midiMap.channel = juce::jlimit (0, 16, settings.getIntValue ("midiChannel", 0));
    }
    else
        midiMap.setDefaults();
}

void PrismSpiralProcessor::saveMidiMapAsDefault()
{
    juce::PropertiesFile settings (settingsOptions());
    settings.setValue ("midiMap", midiMap.toString());
    settings.setValue ("midiChannel", midiMap.channel.load());
    settings.saveIfNeeded();
}

// Runs on the audio thread. CCs move the parameters themselves, so the UI, the host's
// automation lanes and saved state all see MIDI changes like any other edit.
void PrismSpiralProcessor::handleMidi (const juce::MidiBuffer& midi)
{
    const int channel = midiMap.channel.load();
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (! m.isController() || (channel != 0 && m.getChannel() != channel))
            continue;

        const int cc = m.getControllerNumber(), value = m.getControllerValue();
        midiActivity.fetch_add (1);

        if (const int learn = learnTarget.exchange (-1); learn >= 0)
            midiMap.assign (cc, learn);

        const int target = midiMap.targetFor (cc);
        if (target < 0) continue;

        auto* param = midiParams[(size_t) target];
        float v;
        if (target == bypassTarget)     v = value >= 64 ? 0.0f : 1.0f; // footswitch "Activate": on = not bypassed
        else if (param->isBoolean()) v = value >= 64 ? 1.0f : 0.0f;
        else                      v = (float) value / 127.0f;

        if (! juce::exactlyEqual (param->getValue(), v))
            param->setValueNotifyingHost (v);

        // a pedal sending expression = a pedal plugged into the jack
        if (target == expressionTarget && expPluggedParam->getValue() < 0.5f)
            expPluggedParam->setValueNotifyingHost (1.0f);
    }
}

bool PrismSpiralProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo()) return false;
    return in.size() <= out.size(); // mono->mono, mono->stereo, stereo->stereo
}

void PrismSpiralProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    // Different seeds / LFO phases per side: a mono guitar comes out wide.
    const auto t = voicing();
    engines[0].setTuning (t);
    engines[1].setTuning (t);
    engines[0].prepare (sampleRate, 0xA5A5u, 0);
    engines[1].prepare (sampleRate, 0x5A5A1u, 1);
    monoScratch.setSize (1, samplesPerBlock);
}

void PrismSpiralProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    if (! midi.isEmpty())
    {
        handleMidi (midi);
        midi.clear(); // nothing passes through
    }

    prism::Params p;
    p.pitch     = pExpPlugged->load() > 0.5f ? pExpression->load() : pPitch->load();
    p.primary   = pPrimary->load();
    p.secondary = pSecondary->load();
    p.tracking  = pTracking->load();
    p.tone      = pTone->load();
    p.magic     = pMagic->load();
    p.magicOn   = pMagicOn->load() > 0.5f;
    p.bypass    = pBypass->load() > 0.5f;

    const int numIn = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    const int n = buffer.getNumSamples();

    if (numIn == 0) { buffer.clear(); return; }

    const auto tuning = voicing();

    // mono in -> stereo out: feed the same input to both engines
    if (numIn == 1 && numOut == 2)
    {
        if (monoScratch.getNumSamples() < n) monoScratch.setSize (1, n, false, false, true);
        monoScratch.copyFrom (0, 0, buffer, 0, 0, n);
        buffer.copyFrom (1, 0, monoScratch, 0, 0, n);
    }

    for (int ch = 0; ch < juce::jmin (numOut, 2); ++ch)
    {
        auto& e = engines[(size_t) ch];
        e.setParams (p);
        e.setTuning (tuning);
        auto* data = buffer.getWritePointer (ch);
        e.process (data, data, n);

        const auto m = e.takeMeters();
        meterOut.store (juce::jmax (meterOut.load(), m.outPeak));
        meterLimiter.store (juce::jmin (meterLimiter.load(), m.limiterGain));
        meterLoop.store (juce::jmax (meterLoop.load(), m.loopLevel));
    }
}

void PrismSpiralProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.removeChild (state.getChildWithName ("MIDI"), nullptr);
    state.appendChild (midiMap.toTree(), nullptr);
    // voicing: only the values that differ from the factory, so a future factory change still
    // reaches sessions that never touched that value. Always written (even empty), so a session
    // reloads with exactly its own sound, never the user's default.
    state.removeChild (state.getChildWithName ("VOICING"), nullptr);
    juce::ValueTree v ("VOICING");
    for (int i = 0; i < prism::numTuning; ++i)
        if (voicingStore.isModified (i))
            v.setProperty (prism::tuningInfo[i].id, voicingStore.get (i), nullptr);
    state.appendChild (v, nullptr);
    presets.writeState (state);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void PrismSpiralProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);
            if (auto midiTree = state.getChildWithName ("MIDI"); midiTree.isValid())
            {
                midiMap.fromTree (midiTree);
                state.removeChild (midiTree, nullptr);
            }
            // a session from before the advanced settings has no VOICING child: it keeps the
            // factory sound it was made with
            voicingStore.reset();
            if (auto v = state.getChildWithName ("VOICING"); v.isValid())
            {
                for (int i = 0; i < prism::numTuning; ++i)
                    if (v.hasProperty (prism::tuningInfo[i].id))
                        voicingStore.set (i, (float) v.getProperty (prism::tuningInfo[i].id));
                state.removeChild (v, nullptr);
            }
            presets.readState (state); // a session from before presets has none
            state.removeChild (state.getChildWithName ("PRESET"), nullptr);
            apvts.replaceState (state);
        }
}

namespace
{
juce::String jsonNumber (double v)
{
    auto s = juce::String (v, 4);
    if (s.containsChar ('.'))
        s = s.trimCharactersAtEnd ("0").trimCharactersAtEnd (".");
    return s == "-0" ? juce::String ("0") : s;
}

const char* unitName (prism::Unit u)
{
    using prism::Unit;
    switch (u)
    {
        case Unit::semitones: return "semitones";
        case Unit::ms:        return "ms";
        case Unit::hz:        return "Hz";
        case Unit::cents:     return "cents";
        case Unit::gain:      return "gain (linear)";
        case Unit::db:        return "dB";
        case Unit::degrees:   return "degrees";
        case Unit::ratio:     return "ratio";
        case Unit::knob:      return "knob position 0-1";
        case Unit::bits:      return "bits";
    }
    return "";
}
}

// Hand-written so it reads well when pasted into a chat or a diff: grouped, one value per line.
juce::String PrismSpiralProcessor::exportVoicingJson() const
{
    juce::String j;
    j << "{\n"
      << "  \"format\": \"prism-spiral-voicing\",\n"
      << "  \"formatVersion\": 1,\n"
      << "  \"plugin\": \"" << JucePlugin_Name << " " << JucePlugin_VersionString << "\",\n"
      << "  \"exported\": \"" << juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H:%M") << "\",\n";

    // what to change in PrismTuning.h to make this the factory sound
    j << "  \"changed\": {";
    juce::StringArray changed;
    for (int i = 0; i < prism::numTuning; ++i)
        if (voicingStore.isModified (i))
            changed.add ("    \"" + juce::String (prism::tuningInfo[i].id) + "\": { \"value\": " + jsonNumber (voicingStore.get (i))
                         + ", \"factory\": " + jsonNumber (prism::factoryValue (i))
                         + ", \"unit\": \"" + unitName (prism::tuningInfo[i].unit) + "\" }");
    j << (changed.isEmpty() ? juce::String() : "\n" + changed.joinIntoString (",\n") + "\n  ") << "},\n";

    j << "  \"voicing\": {\n";
    const char* group = "";
    for (int i = 0; i < prism::numTuning; ++i)
    {
        const auto& info = prism::tuningInfo[i];
        if (std::string_view (group) != info.group)
        {
            group = info.group;
            j << "    \"// " << group << "\": \"\",\n";
        }
        j << "    \"" << info.id << "\": " << jsonNumber (voicingStore.get (i)) << (i + 1 < prism::numTuning ? ",\n" : "\n");
    }
    j << "  },\n";

    // the knob settings it was tuned at
    j << "  \"controls\": {\n";
    const auto& params = getParameters();
    for (int i = 0; i < params.size(); ++i)
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (params[i]))
        {
            const auto value = p->isBoolean() ? juce::String (p->getValue() > 0.5f ? "true" : "false")
                                              : jsonNumber (p->getValue());
            j << "    \"" << p->getParameterID() << "\": { \"value\": " << value << ", \"shows\": "
              << juce::JSON::toString (p->getCurrentValueAsText(), true) << " }" << (i + 1 < params.size() ? ",\n" : "\n");
        }
    j << "  }\n}\n";
    return j;
}

bool PrismSpiralProcessor::parseVoicingJson (const juce::String& json, VoicingStore::Values& out, juce::String& error)
{
    juce::var parsed;
    if (const auto result = juce::JSON::parse (json, parsed); result.failed())
    {
        error = "That isn't Prism Spiral settings text (" + result.getErrorMessage() + ").";
        return false;
    }
    // accept a full export, or just its "voicing" object
    auto voicingVar = parsed.getProperty ("voicing", parsed);
    auto* obj = voicingVar.getDynamicObject();
    int found = 0;
    if (obj != nullptr)
        for (const auto& info : prism::tuningInfo)
            found += obj->hasProperty (info.id) ? 1 : 0;
    if (found == 0)
    {
        error = "No Prism Spiral settings found in that text.";
        return false;
    }
    // values it doesn't have (an older version) get their factory value
    for (int i = 0; i < prism::numTuning; ++i)
    {
        const auto& info = prism::tuningInfo[i];
        const auto v = obj->getProperty (info.id);
        out[(size_t) i] = v.isDouble() || v.isInt() || v.isInt64() ? juce::jlimit (info.min, info.max, (float) v)
                                                                   : prism::factoryValue (i);
    }
    return true;
}

bool PrismSpiralProcessor::importVoicingJson (const juce::String& json, juce::String& error)
{
    VoicingStore::Values values {};
    if (! parseVoicingJson (json, values, error))
        return false;
    voicingStore.restore (values);
    return true;
}

//==============================================================================
// The user's default: the values that differ from factory, as a JSON object in the settings
// file. Like a session, it follows future factory changes to the values it doesn't set.
VoicingStore::Values PrismSpiralProcessor::loadUserDefaultVoicing()
{
    juce::PropertiesFile settings (settingsOptions());
    VoicingStore::Values values = VoicingStore::factory();
    juce::String error;
    if (settings.containsKey ("voicingDefault")
         && ! parseVoicingJson (settings.getValue ("voicingDefault"), values, error))
        values = VoicingStore::factory();
    return values;
}

bool PrismSpiralProcessor::hasUserDefaultVoicing()
{
    juce::PropertiesFile settings (settingsOptions());
    return settings.containsKey ("voicingDefault");
}

void PrismSpiralProcessor::saveVoicingAsUserDefault()
{
    if (voicingStore.numModified() == 0)
    {
        clearUserDefaultVoicing();
        return;
    }
    juce::StringArray changed;
    for (int i = 0; i < prism::numTuning; ++i)
        if (voicingStore.isModified (i))
            changed.add ("\"" + juce::String (prism::tuningInfo[i].id) + "\": " + jsonNumber (voicingStore.get (i)));
    juce::PropertiesFile settings (settingsOptions());
    settings.setValue ("voicingDefault", "{ " + changed.joinIntoString (", ") + " }");
    settings.saveIfNeeded();
}

void PrismSpiralProcessor::clearUserDefaultVoicing()
{
    juce::PropertiesFile settings (settingsOptions());
    settings.removeValue ("voicingDefault");
    settings.saveIfNeeded();
}

juce::AudioProcessorEditor* PrismSpiralProcessor::createEditor()
{
    return new PrismSpiralEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PrismSpiralProcessor();
}
