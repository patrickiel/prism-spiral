// Loads the built VST3 like a DAW would and exercises it:
// several sample rates / block sizes / layouts, parameter sweeps, state save+restore, editor creation.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <cstdio>

static int failures = 0;
#define CHECK(cond, msg) do { if (! (cond)) { std::printf ("FAIL: %s\n", msg); ++failures; } } while (0)

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc < 2) { std::printf ("usage: host_test <path to .vst3>\n"); return 2; }

    juce::AudioPluginFormatManager fm;
    juce::addDefaultFormatsToManager (fm);
    juce::OwnedArray<juce::PluginDescription> descs;
    juce::VST3PluginFormat vst3;
    // accept relative paths (CI passes paths relative to the repo)
    const auto pluginPath = juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]).getFullPathName();
    vst3.findAllTypesForFile (descs, pluginPath);
    CHECK (descs.size() == 1, "found exactly one plugin in bundle");
    if (descs.isEmpty()) return 1;
    std::printf ("Loaded: %s by %s (%s)\n", descs[0]->name.toRawUTF8(), descs[0]->manufacturerName.toRawUTF8(),
                 descs[0]->category.toRawUTF8());

    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (int block : { 1, 32, 512, 2048 })
            for (int chans : { 1, 2 })
            {
                juce::String err;
                auto inst = fm.createPluginInstance (*descs[0], sr, block, err);
                CHECK (inst != nullptr, ("instantiate: " + err).toRawUTF8());
                if (! inst) continue;

                auto layout = inst->getBusesLayout();
                layout.inputBuses.getReference (0) = chans == 1 ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo();
                layout.outputBuses.getReference (0) = juce::AudioChannelSet::stereo();
                CHECK (inst->setBusesLayout (layout), "set layout");
                inst->prepareToPlay (sr, block);

                // our own parameters only: VST3 also exposes hidden "MIDI CC n|m" helper parameters,
                // which JUCE uses to deliver CCs and which are not part of the saved state
                juce::Array<juce::AudioProcessorParameter*> params;
                for (auto* p : inst->getParameters())
                    if (! p->getName (64).startsWith ("MIDI CC")) params.add (p);
                CHECK (params.size() == 10, "has 10 parameters");

                juce::AudioBuffer<float> buf (2, block);
                juce::MidiBuffer midi;
                juce::Random rng (42);
                float peak = 0.0f;
                bool finite = true;
                const int totalBlocks = (int) (sr * 3.0) / block;
                for (int b = 0; b < totalBlocks; ++b)
                {
                    if (b % 50 == 0)
                        for (auto* p : params) p->setValueNotifyingHost (rng.nextFloat());
                    for (int c = 0; c < 2; ++c)
                        for (int i = 0; i < block; ++i)
                            buf.setSample (c, i, (rng.nextFloat() * 2.0f - 1.0f) * 0.8f);
                    inst->processBlock (buf, midi);
                    for (int c = 0; c < 2; ++c)
                        for (int i = 0; i < block; ++i)
                        {
                            const float s = buf.getSample (c, i);
                            finite &= std::isfinite (s);
                            peak = juce::jmax (peak, std::abs (s));
                        }
                }
                CHECK (finite, "output finite");
                CHECK (peak <= 1.0f, "output peak <= 0 dBFS");

                // state round-trip
                juce::MemoryBlock state;
                inst->getStateInformation (state);
                std::vector<float> before;
                for (auto* p : params) before.push_back ((p->isBoolean() || p->getNumSteps() == 2) ? (p->getValue() > 0.5f ? 1.0f : 0.0f) : p->getValue());
                for (auto* p : params) p->setValueNotifyingHost (0.0f);
                inst->setStateInformation (state.getData(), (int) state.getSize());
                for (size_t i = 0; i < before.size(); ++i)
                    CHECK (std::abs (params[(int) i]->getValue() - before[i]) < 1e-4f, ("state restores " + params[(int) i]->getName (40) + " want " + juce::String (before[i]) + " got " + juce::String (params[(int) i]->getValue())).toRawUTF8());

                inst->releaseResources();
                std::printf ("  sr %6.0f  block %4d  in %d ch  peak %.3f %s\n", sr, block, chans, peak, finite ? "ok" : "NaN!");
            }

    // MIDI: CC11 moves the expression pedal and plugs it in; CC14 moves Pitch; CC21 = Activate
    juce::String err;
    auto inst = fm.createPluginInstance (*descs[0], 48000.0, 512, err);
    {
        CHECK (inst->acceptsMidi(), "accepts MIDI");
        auto find = [&] (const juce::String& name) -> juce::AudioProcessorParameter*
        {
            for (auto* p : inst->getParameters())
                if (p->getName (64) == name) return p;
            return nullptr;
        };
        auto* expression = find ("Expression");
        auto* plugged = find ("Expression Plugged");
        auto* pitch = find ("Pitch");
        auto* bypass = find ("Bypass");
        CHECK (expression && plugged && pitch && bypass, "expression/plugged/pitch/bypass parameters exist");
        if (expression && plugged && pitch && bypass)
        {
            inst->prepareToPlay (48000.0, 512);
            juce::AudioBuffer<float> buf (2, 512);
            auto send = [&] (int cc, int value)
            {
                juce::MidiBuffer m;
                m.addEvent (juce::MidiMessage::controllerEvent (1, cc, value), 0);
                buf.clear();
                inst->processBlock (buf, m);
            };
            plugged->setValueNotifyingHost (0.0f);
            send (11, 127);
            CHECK (std::abs (expression->getValue() - 1.0f) < 1e-3f, "CC11 127 -> expression toe down");
            CHECK (plugged->getValue() > 0.5f, "CC11 plugs the expression pedal in");
            send (11, 0);
            CHECK (expression->getValue() < 1e-3f, "CC11 0 -> expression heel down");
            send (14, 127);
            CHECK (pitch->getValue() > 0.999f, "CC14 -> pitch");
            send (21, 0);
            CHECK (bypass->getValue() > 0.5f, "CC21 0 -> bypassed");
            send (21, 127);
            CHECK (bypass->getValue() < 0.5f, "CC21 127 -> active");

            // the MIDI map survives a state round-trip
            juce::MemoryBlock st;
            inst->getStateInformation (st);
            CHECK (st.getSize() > 0, "state saved");
            inst->setStateInformation (st.getData(), (int) st.getSize());
            send (11, 64);
            CHECK (std::abs (expression->getValue() - 64.0f / 127.0f) < 1e-3f, "CC11 still mapped after state reload");
            inst->releaseResources();
            std::printf ("MIDI: ok\n");
        }
    }

    // editor
    std::unique_ptr<juce::AudioProcessorEditor> ed (inst->createEditorIfNeeded());
    CHECK (ed != nullptr, "editor created");
    if (ed)
    {
        std::printf ("Editor: %d x %d, resizable %d\n", ed->getWidth(), ed->getHeight(), (int) ed->isResizable());
        CHECK (ed->getConstrainer() != nullptr, "editor has a size constrainer");
        const int w0 = ed->getWidth(), h0 = ed->getHeight();
        ed->setSize (w0 * 2, h0 * 2);
        CHECK (ed->getWidth() == w0 * 2, "editor scales up to 200%");
        ed->setSize (w0 * 3 / 4, h0 * 3 / 4);
        CHECK (ed->getWidth() >= w0 * 3 / 4 - 1, "editor scales down to 75%");
        ed->setSize (w0, h0);
    }
    if (ed && argc > 2) // optional: save a screenshot of the editor
    {
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]));
        out.deleteFile();
        juce::FileOutputStream os (out);
        juce::PNGImageFormat().writeImageToStream (img, os);
        std::printf ("Saved editor snapshot: %s\n", out.getFullPathName().toRawUTF8());
    }
    ed.reset();
    inst.reset();

    std::printf (failures == 0 ? "ALL OK\n" : "%d FAILURES\n", failures);
    return failures == 0 ? 0 : 1;
}
