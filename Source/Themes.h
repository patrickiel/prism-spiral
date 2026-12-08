// Themes.h — visual themes for the Prism Spiral editor.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <functional>

namespace prism
{

struct Theme
{
    juce::String name;
    // paints the enclosure background + title. `title` is where the name goes.
    std::function<void (juce::Graphics&, juce::Rectangle<float> bounds, juce::Rectangle<float> title)> paintBackground;
    std::array<juce::Colour, 6> knobColours;   // value arc per knob, in layout order
    juce::Colour arcTrack, capTop, capBottom, capRing, pointer;
    juce::Colour labelText, valueText, switchLabel;
    juce::Colour magicLed, activeLed;
    bool glow = false;
};

namespace themecolours
{
    // ROYGBV
    inline const std::array<juce::Colour, 6> spectrum {
        juce::Colour (0xffff4b4b), juce::Colour (0xffff9a3c), juce::Colour (0xffffd93c),
        juce::Colour (0xff4cd964), juce::Colour (0xff3ca8ff), juce::Colour (0xff9b5cff) };
}

inline void drawTitle (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, float size = 30.0f,
                       juce::Colour shadow = juce::Colours::transparentBlack)
{
    g.setFont (juce::FontOptions (size, juce::Font::bold));
    if (! shadow.isTransparent())
    {
        g.setColour (shadow);
        g.drawText ("PRISM SPIRAL", r.translated (0, 2), juce::Justification::centred);
    }
    g.setColour (c);
    g.drawText ("PRISM SPIRAL", r, juce::Justification::centred);
}

inline std::vector<Theme> makeThemes()
{
    using namespace juce;
    const auto& spec = themecolours::spectrum;
    std::vector<Theme> t;

    // 1 ─ Spectrum Arc: dark night sky, a glowing spectral rainbow arcing over the title
    {
        Theme th;
        th.name = "Spectrum Arc";
        th.paintBackground = [spec] (Graphics& g, Rectangle<float> b, Rectangle<float> title)
        {
            g.setGradientFill (ColourGradient (Colour (0xff1c1838), b.getCentreX(), b.getY(),
                                               Colour (0xff0b0a16), b.getCentreX(), b.getBottom(), false));
            g.fillAll();
            // tiny stars
            Random rng (11);
            for (int i = 0; i < 70; ++i)
            {
                g.setColour (Colours::white.withAlpha (0.15f + 0.4f * rng.nextFloat()));
                const float s = 1.0f + rng.nextFloat() * 1.5f;
                g.fillEllipse (rng.nextFloat() * b.getWidth(), rng.nextFloat() * b.getHeight(), s, s);
            }
            // a small rainbow rising between the footswitches, under the title
            const float cx = b.getCentreX(), cy = b.getBottom() - 22.0f;
            for (int i = 0; i < 6; ++i)
            {
                const float r = 74.0f - (float) i * 7.0f;
                Path arc;
                arc.addCentredArc (cx, cy, r, r, 0.0f, -MathConstants<float>::halfPi, MathConstants<float>::halfPi, true);
                g.setColour (spec[(size_t) i].withAlpha (0.2f));
                g.strokePath (arc, PathStrokeType (12.0f));
                g.setColour (spec[(size_t) i]);
                g.strokePath (arc, PathStrokeType (5.5f));
            }
            drawTitle (g, title, Colours::white, 30.0f, Colours::black.withAlpha (0.6f));
        };
        th.knobColours = spec;
        th.arcTrack = Colour (0xff2c2a45);
        th.capTop = Colour (0xff3a3756); th.capBottom = Colour (0xff1a1830); th.capRing = Colour (0xff5a5680);
        th.pointer = Colours::white;
        th.labelText = Colours::white; th.valueText = Colours::white.withAlpha (0.7f); th.switchLabel = Colours::white;
        th.magicLed = Colour (0xffff4fd8); th.activeLed = Colour (0xff3ca8ff);
        th.glow = true;
        t.push_back (th);
    }

    // 2 ─ Retro Stripes: cream enclosure with a 70s diagonal rainbow swoosh
    {
        Theme th;
        th.name = "Retro Stripes";
        const std::array<Colour, 5> stripes { Colour (0xffd8452f), Colour (0xffeb7f2a), Colour (0xfff2b632),
                                              Colour (0xff6fa64a), Colour (0xff2f7fa8) };
        th.paintBackground = [stripes] (Graphics& g, Rectangle<float> b, Rectangle<float> title)
        {
            g.fillAll (Colour (0xfff3ead7));
            // swoosh stays below the title: rises from bottom-left, exits right under the title
            const float w = 15.0f;
            for (size_t i = 0; i < stripes.size(); ++i)
            {
                const float off = (float) i * w;
                Path p;
                p.startNewSubPath (b.getX() - 20, b.getBottom() - 50 - off);
                p.cubicTo (b.getWidth() * 0.4f, b.getBottom() - 50 - off,
                           b.getWidth() * 0.6f, title.getBottom() + 70 - off,
                           b.getRight() + 20, title.getBottom() + 70 - off);
                g.setColour (stripes[i]);
                g.strokePath (p, PathStrokeType (w + 0.5f));
            }
            drawTitle (g, title, Colour (0xff3b2a20), 30.0f);
        };
        th.knobColours = { stripes[0], stripes[1], stripes[2], stripes[3], stripes[4], Colour (0xff7b4fa0) };
        th.arcTrack = Colour (0xffded3bc);
        th.capTop = Colour (0xff4a3a30); th.capBottom = Colour (0xff1f1712); th.capRing = Colour (0xff120d0a);
        th.pointer = Colour (0xfff3ead7);
        th.labelText = Colour (0xff3b2a20); th.valueText = Colour (0xff6b5a4c); th.switchLabel = Colour (0xff3b2a20);
        th.magicLed = Colour (0xffeb7f2a); th.activeLed = Colour (0xffd8452f);
        t.push_back (th);
    }

    // 3 ─ Holographic: iridescent pastel foil, chrome knobs
    {
        Theme th;
        th.name = "Holographic";
        th.paintBackground = [] (Graphics& g, Rectangle<float> b, Rectangle<float> title)
        {
            ColourGradient grad (Colour (0xffffc2e0), b.getX(), b.getY(), Colour (0xffc9b8ff), b.getRight(), b.getBottom(), false);
            grad.addColour (0.2, Colour (0xffffdcc0));
            grad.addColour (0.4, Colour (0xfffff4b8));
            grad.addColour (0.6, Colour (0xffc4f5d8));
            grad.addColour (0.8, Colour (0xffbfe3ff));
            g.setGradientFill (grad);
            g.fillAll();
            // diagonal sheen bands
            for (int i = 0; i < 4; ++i)
            {
                Path p;
                const float x = -200.0f + (float) i * 210.0f;
                p.addQuadrilateral (x, b.getBottom(), x + 60, b.getBottom(), x + 420, b.getY(), x + 360, b.getY());
                g.setColour (Colours::white.withAlpha (0.18f));
                g.fillPath (p);
            }
            drawTitle (g, title, Colour (0xff2a2340), 30.0f, Colours::white.withAlpha (0.7f));
        };
        th.knobColours = { Colour (0xffff3d8b), Colour (0xffff8a00), Colour (0xffd9b300),
                           Colour (0xff00b37a), Colour (0xff1f7aff), Colour (0xff8a3dff) };
        th.arcTrack = Colours::white.withAlpha (0.55f);
        th.capTop = Colour (0xfffafafa); th.capBottom = Colour (0xffa9a9b8); th.capRing = Colour (0xff8c8ca0);
        th.pointer = Colour (0xff2a2340);
        th.labelText = Colour (0xff2a2340); th.valueText = Colour (0xff4a4466); th.switchLabel = Colour (0xff2a2340);
        th.magicLed = Colour (0xffff3d8b); th.activeLed = Colour (0xff1f7aff);
        t.push_back (th);
    }

    // 4 ─ Rainbow Spiral: deep violet with a rainbow dot-spiral unwinding from the title
    {
        Theme th;
        th.name = "Rainbow Spiral";
        th.paintBackground = [] (Graphics& g, Rectangle<float> b, Rectangle<float> title)
        {
            g.setGradientFill (ColourGradient (Colour (0xff2a1050), b.getCentreX(), title.getCentreY(),
                                               Colour (0xff0e0420), b.getX(), b.getY(), true));
            g.fillAll();
            const float cx = b.getCentreX(), cy = title.getCentreY();
            for (int i = 0; i < 520; ++i)
            {
                const float tt = (float) i / 520.0f;
                const float ang = tt * 6.0f * MathConstants<float>::twoPi;
                const float r = 8.0f + tt * 330.0f;
                const float x = cx + r * std::cos (ang), y = cy + r * std::sin (ang) * 0.85f;
                const float s = 2.0f + tt * 7.0f;
                g.setColour (Colour::fromHSV (std::fmod (tt * 2.0f, 1.0f), 0.75f, 1.0f, 0.10f + 0.25f * (1.0f - tt)));
                g.fillEllipse (x - s / 2, y - s / 2, s, s);
            }
            drawTitle (g, title, Colours::white, 30.0f, Colour (0xff0e0420));
        };
        th.knobColours = spec;
        th.arcTrack = Colour (0xff3a2260);
        th.capTop = Colour (0xff4b2d78); th.capBottom = Colour (0xff1f0f3a); th.capRing = Colour (0xff7a54b0);
        th.pointer = Colour (0xffffd93c);
        th.labelText = Colours::white; th.valueText = Colour (0xffd6c6ff); th.switchLabel = Colours::white;
        th.magicLed = Colour (0xffff4fd8); th.activeLed = Colour (0xff4cd964);
        th.glow = true;
        t.push_back (th);
    }

    // 5 ─ Neon: black enclosure, rainbow neon border, each knob its own neon colour
    {
        Theme th;
        th.name = "Neon";
        th.paintBackground = [spec] (Graphics& g, Rectangle<float> b, Rectangle<float> title)
        {
            g.fillAll (Colour (0xff08080c));
            ColourGradient border (spec[0], b.getX(), b.getY(), spec[5], b.getRight(), b.getBottom(), false);
            for (size_t i = 1; i < 5; ++i) border.addColour ((double) i / 5.0, spec[i]);
            auto frame = b.reduced (6.0f);
            for (auto [w, a] : { std::pair { 12.0f, 0.15f }, std::pair { 6.0f, 0.3f }, std::pair { 2.5f, 1.0f } })
            {
                g.setGradientFill (border);
                g.setOpacity (a);
                g.drawRoundedRectangle (frame, 18.0f, w);
            }
            g.setOpacity (1.0f);
            // neon title: glow passes then core
            g.setFont (FontOptions (30.0f, Font::bold));
            ColourGradient tg (spec[0], title.getX() + 90, 0, spec[5], title.getRight() - 90, 0, false);
            for (size_t i = 1; i < 5; ++i) tg.addColour ((double) i / 5.0, spec[i]);
            for (int dx = -2; dx <= 2; dx += 2)
                for (int dy = -2; dy <= 2; dy += 2)
                {
                    g.setGradientFill (tg);
                    g.setOpacity (0.12f);
                    g.drawText ("PRISM SPIRAL", title.translated ((float) dx, (float) dy), Justification::centred);
                }
            g.setOpacity (1.0f);
            g.setGradientFill (tg);
            g.drawText ("PRISM SPIRAL", title, Justification::centred);
        };
        th.knobColours = spec;
        th.arcTrack = Colour (0xff1c1c26);
        th.capTop = Colour (0xff22222c); th.capBottom = Colour (0xff0c0c12); th.capRing = Colour (0xff33333f);
        th.pointer = Colours::white;
        th.labelText = Colours::white; th.valueText = Colours::white.withAlpha (0.6f); th.switchLabel = Colours::white;
        th.magicLed = Colour (0xffff4fd8); th.activeLed = Colour (0xff4cd964);
        th.glow = true;
        t.push_back (th);
    }

    return t;
}

} // namespace prism
