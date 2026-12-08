// Checks the advanced settings (the voicing): JSON export/import (the hand-over format), session
// state, the user's default for new instances, the Pitch text following the voicing, A/B, and the
// Advanced panel (one bar per value, typing values, undo). Not built by default:
//   cmake --build build --target prism_voicing_test && build/prism_voicing_test [--print]
// On Linux it runs with HOME in a temporary folder, so it never touches your real settings.
#include "../Source/PluginProcessor.h"
#include "../Source/AdvancedPanel.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

static int fails = 0;
static bool factoryInRange (const prism::TuningInfo& info)
{
    const float f = prism::Tuning {}.*info.field;
    return f >= info.min && f <= info.max && info.min < info.max;
}
#define CHECK(c, m) do { if (! (c)) { std::printf ("FAIL: %s\n", m); ++fails; } } while (0)

static std::vector<juce::Component*> findAll (juce::Component& root, std::function<bool (juce::Component&)> match)
{
    std::vector<juce::Component*> found;
    std::function<void (juce::Component&)> walk = [&] (juce::Component& comp)
    {
        if (match (comp)) found.push_back (&comp);
        for (auto* ch : comp.getChildren()) walk (*ch);
    };
    walk (root);
    return found;
}

int main (int argc, char** argv)
{
#if JUCE_LINUX
    const auto home = juce::File::createTempFile ("prism_home");
    home.createDirectory();
    setenv ("HOME", home.getFullPathName().toRawUTF8(), 1);
#endif
    juce::ScopedJuceInitialiser_GUI gui;
    PrismSpiralProcessor a;
    auto& v = a.voicingValues();
    CHECK (v.numModified() == 0, "starts at factory");
    for (const auto& info : prism::tuningInfo)
        CHECK (factoryInRange (info), (juce::String ("factory value inside its range: ") + info.id).toRawUTF8());
    v.set (prism::tuningIndex ("window.tight"), 30.0f);
    v.set (prism::tuningIndex ("loop.darken"), 0.6f);
    v.set (prism::tuningIndex ("pitch.up"), 7.0f);
    v.set (prism::tuningIndex ("tone.max"), 99999.0f); // clamps to 22000
    a.apvts.getParameter ("pitch")->setValueNotifyingHost (1.0f);
    CHECK (a.apvts.getParameter ("pitch")->getCurrentValueAsText().startsWith ("+7.00 st"), "pitch text follows voicing");
    v.hearFactory = true;
    CHECK (a.apvts.getParameter ("pitch")->getCurrentValueAsText().startsWith ("+4.00 st"), "A/B shows factory");
    v.hearFactory = false;

    const auto json = a.exportVoicingJson();
    if (argc > 1 && std::strcmp (argv[1], "--print") == 0)
        std::printf ("%s\n", json.toRawUTF8());

    PrismSpiralProcessor b;
    juce::String err;
    CHECK (b.importVoicingJson (json, err), err.toRawUTF8());
    for (int i = 0; i < prism::numTuning; ++i)
        CHECK (std::abs (b.voicingValues().get (i) - v.get (i)) < 1e-3f, prism::tuningInfo[i].id);
    CHECK (std::abs (v.get (prism::tuningIndex ("tone.max")) - 22000.0f) < 1e-3f, "clamped to range");

    // just the voicing object is fine too; missing ids go back to factory
    PrismSpiralProcessor c;
    c.voicingValues().set (prism::tuningIndex ("out.release"), 500.0f);
    CHECK (c.importVoicingJson ("{ \"pitch.up\": 6 }", err), "bare object");
    CHECK (std::abs (c.voicingValues().get (prism::tuningIndex ("pitch.up")) - 6.0f) < 1e-4f, "bare value");
    CHECK (c.voicingValues().numModified() == 1, "others back to factory");
    CHECK (! c.importVoicingJson ("hello", err), "garbage rejected");
    CHECK (! c.importVoicingJson ("{\"x\": 1}", err), "unrelated JSON rejected");

    // session state: changed values only, restored exactly
    juce::MemoryBlock st;
    a.getStateInformation (st);
    PrismSpiralProcessor d;
    d.voicingValues().set (prism::tuningIndex ("drift.loose"), 80.0f);
    d.setStateInformation (st.getData(), (int) st.getSize());
    for (int i = 0; i < prism::numTuning; ++i)
        CHECK (std::abs (d.voicingValues().get (i) - v.get (i)) < 1e-3f, ("state " + juce::String (prism::tuningInfo[i].id)).toRawUTF8());
    auto xml = juce::AudioProcessor::getXmlFromBinary (st.getData(), (int) st.getSize());
    CHECK (xml->getChildByName ("VOICING")->getNumAttributes() == 4, "state keeps only the changed values");

    // ---- the user's default ----
#if JUCE_LINUX
    CHECK (! PrismSpiralProcessor::hasUserDefaultVoicing(), "no default to start with");
    a.saveVoicingAsUserDefault();
    CHECK (PrismSpiralProcessor::hasUserDefaultVoicing(), "default saved");
    CHECK (VoicingStore::same (PrismSpiralProcessor::loadUserDefaultVoicing(), v.snapshot()), "default reads back");
    {
        PrismSpiralProcessor fresh;
        CHECK (VoicingStore::same (fresh.voicingValues().snapshot(), v.snapshot()), "new instance starts with the default");

        // a session made at factory stays factory, even with a different default
        PrismSpiralProcessor atFactory;
        atFactory.voicingValues().reset();
        juce::MemoryBlock factoryState;
        atFactory.getStateInformation (factoryState);
        auto fx = juce::AudioProcessor::getXmlFromBinary (factoryState.getData(), (int) factoryState.getSize());
        CHECK (fx->getChildByName ("VOICING") != nullptr && fx->getChildByName ("VOICING")->getNumAttributes() == 0,
               "factory session writes an empty VOICING");
        fresh.setStateInformation (factoryState.getData(), (int) factoryState.getSize());
        CHECK (fresh.voicingValues().numModified() == 0, "factory session reloads as factory, not the default");

        // a session from before the advanced settings (no VOICING) reloads as factory too
        fx->deleteAllChildElementsWithTagName ("VOICING");
        juce::MemoryBlock oldState;
        juce::AudioProcessor::copyXmlToBinary (*fx, oldState);
        PrismSpiralProcessor older;
        older.setStateInformation (oldState.getData(), (int) oldState.getSize());
        CHECK (older.voicingValues().numModified() == 0, "old session -> factory");
    }
    // saving the factory values as default clears it
    PrismSpiralProcessor plain;
    plain.voicingValues().reset();
    plain.saveVoicingAsUserDefault();
    CHECK (! PrismSpiralProcessor::hasUserDefaultVoicing(), "factory as default clears it");
    a.saveVoicingAsUserDefault();
    PrismSpiralProcessor::clearUserDefaultVoicing();
    CHECK (! PrismSpiralProcessor::hasUserDefaultVoicing(), "default cleared");
    {
        PrismSpiralProcessor fresh;
        CHECK (fresh.voicingValues().numModified() == 0, "no default -> factory");
    }
#endif

    // ---- the Advanced panel ----
    {
        AdvancedPanel panel (a, prism::makeThemes()[1]);
        panel.setSize (AdvancedPanel::panelWidth, 580);
        for (const auto& info : prism::tuningInfo)
        {
            const auto bars = findAll (panel, [&] (juce::Component& comp)
                                       { return comp.getComponentID() == info.id && dynamic_cast<juce::Slider*> (&comp) != nullptr; });
            CHECK (bars.size() == 1, ("exactly one bar for " + juce::String (info.id)).toRawUTF8());
            if (bars.size() == 1)
            {
                const auto r = bars[0]->getBounds();
                CHECK (r.getWidth() >= 60 && r.getHeight() >= 15, ("bar has room: " + juce::String (info.id)).toRawUTF8());
                const auto inPanel = panel.getLocalArea (bars[0], bars[0]->getLocalBounds());
                CHECK (panel.getLocalBounds().contains (inPanel), ("bar fits without scrolling: " + juce::String (info.id)).toRawUTF8());
            }
        }
        // no card overlaps another
        const auto cards = findAll (panel, [&] (juce::Component& comp)
                                    { return comp.getParentComponent() == &panel && comp.getNumChildComponents() > 2; });
        CHECK (cards.size() == 7, "seven cards");
        for (size_t i = 0; i < cards.size(); ++i)
            for (size_t j = i + 1; j < cards.size(); ++j)
                CHECK (! cards[i]->getBounds().intersects (cards[j]->getBounds()), "cards don't overlap");

        auto bar = [&] (const char* id) { return dynamic_cast<juce::Slider*> (findAll (panel, [id] (juce::Component& comp)
                                                 { return comp.getComponentID() == id; })[0]); };
        auto near = [] (double x, double y) { return std::abs (x - y) < 1e-3; };
        CHECK (near (bar ("voice.dry")->getValueFromText ("-6 dB"), std::pow (10.0, -6.0 / 20.0)), "gain typed in dB");
        CHECK (near (bar ("voice.dry")->getValueFromText ("0.5x"), 0.5), "gain typed as x");
        CHECK (near (bar ("tone.max")->getValueFromText ("12k"), 12000.0), "kHz typed");
        CHECK (near (bar ("tone.max")->getValueFromText ("12.5 kHz"), 12500.0), "kHz typed with unit");
        CHECK (near (bar ("glide.loose")->getValueFromText ("1.2 s"), 1200.0), "seconds typed");
        CHECK (near (bar ("glide.loose")->getValueFromText ("300 ms"), 300.0), "ms typed");
        CHECK (near (bar ("lofi.range")->getValueFromText ("25%"), 0.25), "percent typed");
        CHECK (near (bar ("lofi.range")->getValueFromText ("off"), 0.0), "off typed");
        CHECK (bar ("pitch.down")->getTextFromValue (5.0).contains ("4th"), "pitch range names the interval");
        CHECK (bar ("pitch.up")->getTextFromValue (7.0).contains ("5th"), "pitch range names the interval");

        // edits go to the store; the dice makes a variation that undo / redo walk back and forth
        CHECK (! panel.canUndo(), "nothing to undo yet");
        bar ("glide.loose")->setValue (1000.0, juce::sendNotificationSync);
        CHECK (std::abs (v.get (prism::tuningIndex ("glide.loose")) - 1000.0f) < 1e-3f, "bar writes the store");
        const auto dice = findAll (panel, [] (juce::Component& comp)
        {
            auto* button = dynamic_cast<juce::Button*> (&comp);
            return button != nullptr && button->getTooltip().startsWith ("Try a variation: nudges the tracking");
        });
        CHECK (dice.size() == 1, "a dice on the Tracking card");
        if (dice.size() == 1)
        {
            const auto before = v.snapshot();
            dynamic_cast<juce::Button*> (dice[0])->onClick();
            const auto varied = v.snapshot();
            CHECK (! VoicingStore::same (before, varied), "the dice changes the values");
            CHECK (std::abs (varied[(size_t) prism::tuningIndex ("pitch.up")] - before[(size_t) prism::tuningIndex ("pitch.up")]) < 1e-6f,
                   "the dice only touches its own card");
            CHECK (panel.canUndo(), "the dice can be undone");
            panel.undo();
            CHECK (VoicingStore::same (v.snapshot(), before), "undo restores");
            panel.redo();
            CHECK (VoicingStore::same (v.snapshot(), varied), "redo reapplies");
            panel.undo();
        }
    }

    std::printf (fails == 0 ? "ALL OK\n" : "%d FAILURES\n", fails);
#if JUCE_LINUX
    home.deleteRecursively();
#endif
    return fails;
}
