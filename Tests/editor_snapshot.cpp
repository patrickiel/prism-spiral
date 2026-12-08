// Renders the plugin editor in every theme to PNGs, plus a side-by-side contact sheet and the
// Advanced panel.
//   prism_editor_snapshot <output_dir>
#include "../Source/PluginEditor.h"
#include <cstdio>

static void savePng (const juce::Image& img, const juce::File& f)
{
    f.deleteFile();
    juce::FileOutputStream os (f);
    juce::PNGImageFormat().writeImageToStream (img, os);
    std::printf ("Saved %s\n", f.getFullPathName().toRawUTF8());
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File dir = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : ".");
    dir.createDirectory();

    PrismSpiralProcessor proc;
    // a "played-with" knob setting so arcs and LEDs show
    const std::pair<const char*, float> settings[] = { { "secondary", 0.35f }, { "pitch", 0.72f }, { "primary", 0.6f },
                                                       { "magic", 0.55f }, { "tone", 0.65f }, { "tracking", 0.4f },
                                                       { "magicOn", 1.0f }, { "expPlugged", 1.0f }, { "expression", 0.8f } };
    for (auto& [id, v] : settings) proc.apvts.getParameter (id)->setValueNotifyingHost (v);

    const auto themes = prism::makeThemes();
    const float scale = 1.0f;
    juce::Image sheet;
    for (int i = 0; i < (int) themes.size(); ++i)
    {
        PrismSpiralEditor ed (proc, i);
        auto img = ed.createComponentSnapshot (ed.getLocalBounds(), true, 2.0f);
        savePng (img, dir.getChildFile ("theme_" + juce::String (i + 1) + "_" + themes[(size_t) i].name.replace (" ", "_") + ".png"));

        auto small = ed.createComponentSnapshot (ed.getLocalBounds(), true, scale);
        const int w = small.getWidth(), h = small.getHeight(), gap = 20, cap = 44;
        if (sheet.isNull())
        {
            sheet = juce::Image (juce::Image::RGB, gap + (int) themes.size() * (w + gap), h + cap + gap, true);
            juce::Graphics (sheet).fillAll (juce::Colour (0xff202020));
        }
        juce::Graphics g (sheet);
        const int x = gap + i * (w + gap);
        g.drawImageAt (small, x, gap);
        g.setColour (juce::Colours::white);
        g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
        g.drawText (juce::String (i + 1) + ". " + themes[(size_t) i].name, x, gap + h, w, cap, juce::Justification::centred);
    }
    savePng (sheet, dir.getChildFile ("themes_all.png"));

    // default theme: expression pedal unplugged, and the window resized to 150% / to an odd aspect
    {
        PrismSpiralEditor ed (proc);
        ed.setSize (ed.getWidth() * 3 / 2, ed.getHeight() * 3 / 2);
        savePng (ed.createComponentSnapshot (ed.getLocalBounds(), true, 1.0f), dir.getChildFile ("scaled_150_plugged.png"));
        proc.apvts.getParameter ("expPlugged")->setValueNotifyingHost (0.0f);
        ed.setBounds (0, 0, 1300, 700); // e.g. a maximised standalone window ignoring the aspect ratio
        ed.resized();
        auto img = ed.createComponentSnapshot (ed.getLocalBounds(), true, 1.0f);
        savePng (img, dir.getChildFile ("letterbox_unplugged.png"));
    }

    // a factory preset loaded, then a knob moved: the bar shows "name *"
    {
        const auto all = proc.presets.list();
        proc.presets.load (all[1]);
        proc.apvts.getParameter ("tone")->setValueNotifyingHost (0.3f);
        PrismSpiralEditor ed (proc);
        savePng (ed.createComponentSnapshot (ed.getLocalBounds(), true, 2.0f), dir.getChildFile ("preset_modified.png"));
        std::function<PresetBar* (juce::Component&)> findBar = [&] (juce::Component& c) -> PresetBar*
        {
            if (auto* b = dynamic_cast<PresetBar*> (&c)) return b;
            for (auto* ch : c.getChildren()) if (auto* b = findBar (*ch)) return b;
            return nullptr;
        };
        if (auto* bar = findBar (ed)) // typing a name for Save as...
        {
            bar->askName (false);
            savePng (ed.createComponentSnapshot (ed.getLocalBounds(), true, 2.0f), dir.getChildFile ("preset_naming.png"));
        }
        proc.presets.load (all[0]);
        proc.apvts.getParameter ("expPlugged")->setValueNotifyingHost (1.0f);
        for (auto& [id, v] : settings) proc.apvts.getParameter (id)->setValueNotifyingHost (v);
    }

    // Advanced panel open, with a few values changed from the factory
    {
        auto& v = proc.voicingValues();
        v.set (prism::tuningIndex ("window.tight"), 30.0f);
        v.set (prism::tuningIndex ("loop.darken"), 0.6f);
        v.set (prism::tuningIndex ("pitch.up"), 7.0f);
        for (int i = 0; i < (int) themes.size(); ++i)
        {
            PrismSpiralEditor ed (proc, i);
            ed.setAdvancedOpen (true);
            savePng (ed.createComponentSnapshot (ed.getLocalBounds(), true, 2.0f),
                     dir.getChildFile ("advanced_panel_" + juce::String (i + 1) + ".png"));
            if (i == PrismSpiralEditor::defaultTheme)
            {
                std::printf ("Advanced panel open: %d x %d\n", ed.getWidth(), ed.getHeight());
                for (auto* c : ed.getChildren()) // the panel alone, sharp
                    if (auto* panel = dynamic_cast<AdvancedPanel*> (c))
                        savePng (panel->createComponentSnapshot (panel->getLocalBounds(), true, 2.0f),
                                 dir.getChildFile ("advanced_panel_detail.png"));
            }
        }
        PrismSpiralEditor ed (proc);
        ed.setAdvancedOpen (true);
        ed.setAdvancedOpen (false);
        std::printf ("Advanced panel closed: %d x %d\n", ed.getWidth(), ed.getHeight());
        v.reset();
    }
    return 0;
}
