// Checks presets: the factory list, loading, the modified marker, saving / renaming / deleting
// user presets as files, the session remembering the current preset, and the preset bar's
// naming. Not built by default:
//   cmake --build build --target prism_preset_test && build/prism_preset_test
// On Linux it runs with HOME in a temporary folder, so it never touches your real presets.
#include "../Source/PluginProcessor.h"
#include "../Source/PresetBar.h"
#include <cstdio>
#include <cstdlib>

static int fails = 0;
#define CHECK(c, m) do { if (! (c)) { std::printf ("FAIL: %s\n", m); ++fails; } } while (0)

static float get (PrismSpiralProcessor& p, const char* id) { return p.apvts.getParameter (id)->getValue(); }
static void set (PrismSpiralProcessor& p, const char* id, float v) { p.apvts.getParameter (id)->setValueNotifyingHost (v); }
static PresetManager::Entry find (PresetManager& pm, const juce::String& name)
{
    for (auto& e : pm.list()) if (e.name == name) return e;
    return {};
}

int main()
{
#if ! JUCE_LINUX
    std::printf ("Runs on Linux only (it needs a temporary HOME).\n");
    return 0;
#else
    const auto home = juce::File::createTempFile ("prism_home");
    home.createDirectory();
    setenv ("HOME", home.getFullPathName().toRawUTF8(), 1);
    juce::ScopedJuceInitialiser_GUI gui;
    {
        PrismSpiralProcessor a;
        auto& pm = a.presets;
        const int tw = prism::tuningIndex ("window.tight");
        juce::String err;

        // ---- factory presets ----
        auto all = pm.list();
        CHECK (all.size() == 8 && all[0].name == "Init" && all[0].factory, "eight factory presets, Init first");
        CHECK (! pm.hasCurrent() && ! pm.isModified(), "a new instance has no preset");

        a.voicingValues().set (tw, 40.0f);
        CHECK (pm.load (find (pm, "Lush Chorus")), "load a factory preset");
        CHECK (std::abs (get (a, "pitch") - 0.53f) < 1e-4f && std::abs (get (a, "tracking") - 0.65f) < 1e-4f, "knobs set");
        CHECK (a.voicingValues().numModified() == 0, "factory preset brings the factory voicing");
        CHECK (pm.current().name == "Lush Chorus" && ! pm.isModified(), "current, unmodified");
        set (a, "tone", 0.2f);
        CHECK (pm.isModified(), "a knob moved: modified");
        set (a, "tone", 0.65f);
        CHECK (! pm.isModified(), "moved back: not modified");
        a.voicingValues().set (tw, 40.0f);
        CHECK (pm.isModified(), "a voicing change: modified");
        set (a, "bypass", 1.0f);
        set (a, "expression", 0.9f);
        a.voicingValues().set (tw, prism::factoryValue (tw));
        CHECK (! pm.isModified(), "bypass and the unplugged expression pedal aren't part of a preset");
        set (a, "bypass", 0.0f);

        // with the pedal plugged in, the pedal is the Pitch: a preset moves it (Spiral Down goes down
        // wherever the pedal was), and saving stores where the pedal is
        set (a, "expPlugged", 1.0f);
        set (a, "expression", 0.9f);
        CHECK (pm.isModified(), "plugged pedal away from the preset's pitch: modified");
        pm.load (find (pm, "Spiral Down"));
        CHECK (std::abs (get (a, "expression") - 0.3f) < 1e-4f && std::abs (get (a, "pitch") - 0.3f) < 1e-4f,
               "plugged pedal: the preset sets the pedal and the knob");
        CHECK (a.voicingValues().tuning().semitones (get (a, "expression")) < 0.0f, "Spiral Down plays down");
        set (a, "expression", 0.8f);
        CHECK (pm.isModified(), "rocking the plugged pedal changes the sound");
        CHECK (pm.save ("Pedal", err), "save with the pedal");
        set (a, "expPlugged", 0.0f);
        pm.load (find (pm, "Init"));
        pm.load (find (pm, "Pedal"));
        CHECK (std::abs (get (a, "pitch") - 0.8f) < 1e-4f, "saved the pedal's position as the Pitch");
        CHECK (get (a, "expPlugged") < 0.5f, "presets don't plug or unplug the pedal");
        pm.removeCurrent();
        pm.load (find (pm, "Lush Chorus"));

        // ---- user presets ----
        set (a, "magicOn", 1.0f);
        set (a, "magic", 0.4f);
        a.voicingValues().set (tw, 40.0f);
        CHECK (pm.save ("My Sound", err), err.toRawUTF8());
        const auto file = PresetManager::folder().getChildFile ("My Sound.prismpreset");
        CHECK (file.existsAsFile(), "saved as a file");
        CHECK (pm.current().name == "My Sound" && ! pm.current().factory && ! pm.isModified(), "the saved preset is current");
        {
            juce::var parsed = juce::JSON::parse (file.loadFileAsString());
            CHECK (parsed["format"].toString() == "prism-spiral-preset", "file format");
            CHECK (parsed["voicing"].getDynamicObject()->getProperties().size() == 1, "only changed voicing values in the file");
            CHECK ((bool) parsed["controls"]["magicOn"] && std::abs ((float) parsed["controls"]["magic"] - 0.4f) < 1e-4f, "controls in the file");
        }
        all = pm.list();
        CHECK (all.size() == 9 && all.back().name == "My Sound", "listed after the factory presets");

        pm.load (all[0]);
        CHECK (get (a, "magicOn") < 0.5f && a.voicingValues().numModified() == 0, "Init resets");
        pm.load (find (pm, "My Sound"));
        CHECK (get (a, "magicOn") > 0.5f && std::abs (a.voicingValues().get (tw) - 40.0f) < 1e-3f, "user preset reloads");

        // stepping wraps round
        pm.step (1);
        CHECK (pm.current().name == "Init", "next after the last is the first");
        pm.step (-1);
        CHECK (pm.current().name == "My Sound", "previous of the first is the last");

        // ---- the session remembers the preset and whether it changed ----
        set (a, "primary", 0.9f);
        juce::MemoryBlock st;
        a.getStateInformation (st);
        {
            PrismSpiralProcessor b;
            b.setStateInformation (st.getData(), (int) st.getSize());
            CHECK (b.presets.hasCurrent() && b.presets.current().name == "My Sound", "session restores the preset name");
            CHECK (b.presets.isModified(), "session restores the modified state");
            set (b, "primary", 0.6f); // as saved (from Lush Chorus)
            CHECK (! b.presets.isModified(), "back to the preset: not modified");
            CHECK (! b.apvts.state.getChildWithName ("PRESET").isValid(), "PRESET isn't left in the parameter state");

            // a session from before presets
            auto xml = juce::AudioProcessor::getXmlFromBinary (st.getData(), (int) st.getSize());
            xml->deleteAllChildElementsWithTagName ("PRESET");
            juce::MemoryBlock old;
            juce::AudioProcessor::copyXmlToBinary (*xml, old);
            b.setStateInformation (old.getData(), (int) old.getSize());
            CHECK (! b.presets.hasCurrent(), "old session: no preset");
        }

        // ---- rename and delete ----
        CHECK (pm.save ("Other", err), "second preset");
        CHECK (! pm.rename ("My Sound", err), "rename onto another preset refused");
        CHECK (pm.rename ("Renamed", err), err.toRawUTF8());
        CHECK (! PresetManager::folder().getChildFile ("Other.prismpreset").exists()
               && PresetManager::folder().getChildFile ("Renamed.prismpreset").existsAsFile(), "file renamed");
        CHECK (pm.current().name == "Renamed", "current follows the rename");
        CHECK (pm.rename ("renamed", err) && PresetManager::folder().getChildFile ("renamed.prismpreset").existsAsFile()
               && pm.current().name == "renamed", "change of case only");
        CHECK (pm.rename ("Renamed", err), "and back");
        CHECK (pm.removeCurrent() && ! pm.hasCurrent(), "delete");
        CHECK (! PresetManager::folder().getChildFile ("Renamed.prismpreset").exists(), "file deleted");
        pm.load (find (pm, "Init"));
        CHECK (! pm.rename ("x", err) && ! pm.removeCurrent(), "factory presets can't be renamed or deleted");
        CHECK (PresetManager::cleanName (" a/b:c ") == "a_b_c" || PresetManager::cleanName (" a/b:c ") == "abc", "names are legal file names");
        CHECK (PresetManager::cleanName ("   ").isEmpty(), "blank name");
        CHECK (! pm.save ("  ", err), "blank name refused");
        CHECK (! pm.applyJson ("{\"voicing\": {}}", err), "not a preset: refused");

        // a preset from an older version: what it lacks gets its default
        CHECK (pm.applyJson ("{\"format\": \"prism-spiral-preset\", \"controls\": {\"pitch\": 1}}", err), "older preset");
        CHECK (std::abs (get (a, "pitch") - 1.0f) < 1e-4f && std::abs (get (a, "tracking") - 0.7f) < 1e-4f, "missing control -> default");

        // ---- the bar ----
        {
            PrismSpiralProcessor c;
            PresetBar bar (c, juce::Colours::white, juce::Colours::green);
            bar.setBounds (0, 0, 126, 26);
            CHECK (bar.displayText().startsWith ("PRESETS"), "bar: no preset");
            c.presets.load (find (c.presets, "Spiral Up"));
            CHECK (bar.displayText() == "Spiral Up", "bar: name");
            set (c, "tone", 0.1f);
            CHECK (bar.displayText() == "Spiral Up *", "bar: modified");

            // Save on a factory preset asks for a name, typed in the bar
            bar.saveCurrent();
            CHECK (bar.isEditingName(), "bar: asks for a name");
            juce::TextEditor* ed = nullptr;
            for (auto* ch : bar.getChildren()) if (auto* t = dynamic_cast<juce::TextEditor*> (ch)) ed = t;
            CHECK (ed != nullptr && ed->getText().isEmpty(), "bar: name field, empty for a factory preset");
            if (ed != nullptr)
            {
                ed->setText ("Dark Spiral");
                ed->onReturnKey();
            }
            CHECK (! bar.isEditingName(), "bar: Enter closes the field");
            CHECK (c.presets.current().name == "Dark Spiral" && ! c.presets.isModified(), "bar: saved under the typed name");
            CHECK (bar.displayText() == "Dark Spiral", "bar: shows the new name");

            // Save on a user preset saves over it, no questions
            set (c, "tone", 0.3f);
            bar.saveCurrent();
            CHECK (! bar.isEditingName() && ! c.presets.isModified(), "bar: Save overwrites the user preset");

            // Escape cancels
            bar.askName (true);
            for (auto* ch : bar.getChildren()) if (auto* t = dynamic_cast<juce::TextEditor*> (ch)) ed = t;
            ed->setText ("Nope");
            ed->onEscapeKey();
            CHECK (c.presets.current().name == "Dark Spiral", "bar: Escape cancels");
        }
    }
    std::printf (fails == 0 ? "ALL OK\n" : "%d FAILURES\n", fails);
    home.deleteRecursively();
    return fails;
#endif
}
