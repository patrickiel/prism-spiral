// Offline renderer + stress test for the Prism Spiral engine (no JUCE needed).
//   build: g++ -O2 -std=c++17 -I../Source render_test.cpp -o render_test
//   run:   ./render_test <output_dir>
#include "PrismDSP.h"
#include <cstdio>
#include <cstring>
#include <string>
#include <random>

static const double SR = 48000.0;

// Karplus-Strong plucked string: a cheap, guitar-like test signal.
static std::vector<float> makeRiff (double seconds)
{
    std::vector<float> out ((size_t) (seconds * SR), 0.0f);
    const float notes[] = { 40, 47, 52, 55, 59, 64, 59, 55, 52, 47, 45, 52, 57, 60, 64 }; // MIDI
    std::mt19937 rng (7);
    std::uniform_real_distribution<float> uni (-1.0f, 1.0f);
    const double step = 0.42;
    int n = 0;
    for (double t = 0.1; t < seconds - 3.0; t += step, ++n)
    {
        const float f = 440.0f * std::exp2 ((notes[n % 15] - 69.0f) / 12.0f);
        const int len = (int) (SR / f);
        std::vector<float> ring ((size_t) len);
        for (auto& r : ring) r = uni (rng);
        const size_t start = (size_t) (t * SR);
        const size_t dur = (size_t) (2.5 * SR);
        float prev = 0.0f;
        for (size_t i = 0; i < dur && start + i < out.size(); ++i)
        {
            const size_t k = i % (size_t) len;
            const float v = ring[k];
            ring[k] = 0.996f * 0.5f * (v + prev);
            prev = v;
            out[start + i] += 0.35f * v;
        }
    }
    return out;
}

static void writeWav (const std::string& path, const std::vector<float>& l, const std::vector<float>& r)
{
    FILE* f = std::fopen (path.c_str(), "wb");
    if (! f) { std::perror (path.c_str()); return; }
    const uint32_t n = (uint32_t) l.size(), dataBytes = n * 2 * 2, sr = (uint32_t) SR, byteRate = sr * 4;
    const uint16_t fmt = 1, ch = 2, align = 4, bits = 16;
    const uint32_t riffSize = 36 + dataBytes, fmtSize = 16;
    std::fwrite ("RIFF", 1, 4, f); std::fwrite (&riffSize, 4, 1, f); std::fwrite ("WAVEfmt ", 1, 8, f);
    std::fwrite (&fmtSize, 4, 1, f); std::fwrite (&fmt, 2, 1, f); std::fwrite (&ch, 2, 1, f);
    std::fwrite (&sr, 4, 1, f); std::fwrite (&byteRate, 4, 1, f); std::fwrite (&align, 2, 1, f);
    std::fwrite (&bits, 2, 1, f); std::fwrite ("data", 1, 4, f); std::fwrite (&dataBytes, 4, 1, f);
    for (uint32_t i = 0; i < n; ++i)
        for (float s : { l[i], r[i] })
        {
            const int16_t v = (int16_t) std::lround (std::max (-1.0f, std::min (1.0f, s)) * 32767.0f);
            std::fwrite (&v, 2, 1, f);
        }
    std::fclose (f);
}

struct Stats { float peak = 0; double rms = 0; bool finite = true; };

// A random voicing anywhere inside the ranges the Voicing panel allows.
static prism::Tuning randomTuning (std::mt19937& rng)
{
    std::uniform_real_distribution<float> uni (0.0f, 1.0f);
    prism::Tuning t;
    for (const auto& info : prism::tuningInfo)
    {
        const float r = uni (rng);
        // half the time an extreme of the range, where things break if they're going to
        const float pos = r < 0.25f ? 0.0f : r < 0.5f ? 1.0f : uni (rng);
        t.*info.field = info.min + pos * (info.max - info.min);
    }
    return t;
}

static Stats render (const std::vector<float>& in, prism::Params p, std::vector<float>& L, std::vector<float>& R,
                     bool fuzz = false, bool expSweep = false, bool fuzzTuning = false)
{
    prism::Engine eL, eR;
    eL.setParams (p); eR.setParams (p);
    eL.prepare (SR, 0xA5A5u, 0);
    eR.prepare (SR, 0x5A5A1u, 1);
    L.assign (in.size(), 0); R.assign (in.size(), 0);
    std::mt19937 rng (99);
    std::uniform_real_distribution<float> uni (0.0f, 1.0f);
    const int block = 256;
    Stats st;
    double sum = 0;
    for (size_t pos = 0; pos < in.size(); pos += block)
    {
        const int n = (int) std::min ((size_t) block, in.size() - pos);
        if (fuzz && (pos / block) % 20 == 0)
        {
            p.pitch = uni (rng); p.primary = uni (rng); p.secondary = uni (rng);
            p.tracking = uni (rng); p.tone = uni (rng); p.magic = uni (rng);
            p.magicOn = uni (rng) > 0.5f; p.bypass = uni (rng) > 0.9f;
        }
        if (fuzzTuning && (pos / block) % 40 == 0)
        {
            const auto t = randomTuning (rng);
            eL.setTuning (t); eR.setTuning (t);
        }
        if (expSweep)
        {
            // expression pedal rocked heel -> toe -> heel every 6 s, quantised like a 7-bit MIDI CC
            const double ph = std::fmod ((double) pos / SR / 6.0, 1.0);
            const double tri = ph < 0.5 ? ph * 2.0 : 2.0 - ph * 2.0;
            p.pitch = (float) std::round (tri * 127.0) / 127.0f;
        }
        eL.setParams (p); eR.setParams (p);
        eL.process (in.data() + pos, L.data() + pos, n);
        eR.process (in.data() + pos, R.data() + pos, n);
    }
    for (size_t i = 0; i < in.size(); ++i)
        for (float s : { L[i], R[i] })
        {
            if (! std::isfinite (s)) st.finite = false;
            st.peak = std::max (st.peak, std::abs (s));
            sum += (double) s * s;
        }
    st.rms = std::sqrt (sum / (2.0 * in.size()));
    return st;
}

int main (int argc, char** argv)
{
    const std::string dir = argc > 1 ? argv[1] : ".";
    const auto riff = makeRiff (14.0);

    struct Preset { const char* name; prism::Params p; };
    auto P = [] (float pitch, float prim, float sec, float tr, float tone, float magic, bool mOn)
    { prism::Params p; p.pitch = pitch; p.primary = prim; p.secondary = sec; p.tracking = tr;
      p.tone = tone; p.magic = magic; p.magicOn = mOn; return p; };

    const Preset presets[] = {
        { "00_dry_input",               P (0.5f,  0.0f,  0.5f,  0.7f,  0.6f,  0.0f,  false) },
        { "01_lush_chorus",             P (0.53f, 0.6f,  0.5f,  0.65f, 0.65f, 0.0f,  false) },
        { "02_third_up_harmony",        P (1.0f,  0.67f, 0.5f,  0.8f,  0.7f,  0.0f,  false) },
        { "03_fourth_down_octave_below",P (0.0f,  0.6f,  0.2f,  0.5f,  0.45f, 0.0f,  false) },
        { "04_dreamy_lofi",             P (0.55f, 0.6f,  0.65f, 0.05f, 0.4f,  0.2f,  true) },
        { "05_spiral_up_magic",         P (0.68f, 0.6f,  0.5f,  0.6f,  0.75f, 0.6f,  true) },
        { "06_spiral_down_magic",       P (0.3f,  0.6f,  0.5f,  0.5f,  0.55f, 0.6f,  true) },
        { "07_magic_self_oscillation",  P (0.62f, 0.6f,  0.7f,  0.5f,  0.6f,  0.9f,  true) },
    };

    bool ok = true;
    std::vector<float> L, R;
    for (const auto& pr : presets)
    {
        auto st = render (riff, pr.p, L, R);
        writeWav (dir + "/" + pr.name + ".wav", L, R);
        std::printf ("%-24s peak %.3f  rms %.4f  %s\n", pr.name, st.peak, st.rms, st.finite ? "ok" : "NON-FINITE!");
        ok &= st.finite && st.peak <= 1.0f;
    }

    // Stress: full-scale noise into max Magic for 30 s, then random knob-twiddling for 60 s.
    std::vector<float> noise ((size_t) (30 * SR));
    std::mt19937 rng (3);
    std::uniform_real_distribution<float> uni (-1.0f, 1.0f);
    for (auto& s : noise) s = uni (rng);
    auto st = render (noise, P (1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, true), L, R);
    std::printf ("%-24s peak %.3f  rms %.4f  %s\n", "stress_fullscale_noise", st.peak, st.rms, st.finite ? "ok" : "NON-FINITE!");
    ok &= st.finite && st.peak <= 1.0f;

    std::vector<float> longRiff;
    for (int k = 0; k < 5; ++k) longRiff.insert (longRiff.end(), riff.begin(), riff.end());
    st = render (longRiff, P (0.5f, 0.5f, 0.5f, 0.7f, 0.6f, 0, false), L, R, true);
    writeWav (dir + "/99_random_knob_fuzz.wav", L, R);
    std::printf ("%-24s peak %.3f  rms %.4f  %s\n", "stress_random_fuzz", st.peak, st.rms, st.finite ? "ok" : "NON-FINITE!");
    ok &= st.finite && st.peak <= 1.0f;

    // random voicings (as the developer panel could set them) with random knobs, incl. max Magic
    st = render (longRiff, P (0.5f, 0.5f, 0.5f, 0.7f, 0.6f, 0, false), L, R, true, false, true);
    std::printf ("%-24s peak %.3f  rms %.4f  %s\n", "stress_random_voicing", st.peak, st.rms, st.finite ? "ok" : "NON-FINITE!");
    ok &= st.finite && st.peak <= 1.0f;
    st = render (noise, P (1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f, true), L, R, false, false, true);
    std::printf ("%-24s peak %.3f  rms %.4f  %s\n", "stress_voicing_noise", st.peak, st.rms, st.finite ? "ok" : "NON-FINITE!");
    ok &= st.finite && st.peak <= 1.0f;

    st = render (riff, P (0.0f, 0.6f, 0.5f, 0.7f, 0.65f, 0.3f, false), L, R, false, true);
    writeWav (dir + "/08_expression_sweep.wav", L, R);
    std::printf ("%-24s peak %.3f  rms %.4f  %s\n", "08_expression_sweep", st.peak, st.rms, st.finite ? "ok" : "NON-FINITE!");
    ok &= st.finite && st.peak <= 1.0f;

    std::printf (ok ? "ALL OK\n" : "FAILURES\n");
    return ok ? 0 : 1;
}
