// PrismDSP.h — the sound engine for Prism Spiral.
// Pure C++ (no JUCE), so it can be rendered/tested offline and reused anywhere.
//
// Signal flow (per channel):
//
//   in ──┬─────────────────────────────────────────────(dry)──────────────┐
//        │                                                                 │
//        └─► (+) ─► [Primary shifter  (pitch knob)]──┬─► primary level ──► (+)─► Tone ─► Lo-fi ─► out
//             ▲  └► [Secondary shifter (±1 octave)]──┼─► secondary level ─┘
//             │                                      │
//             └── AGC ◄─ softclip ◄─ Tone ◄─ HP ◄─ [loop delay] ◄─ (primary + secondary)   ← MAGIC (switch on)
//
// Each pass around the Magic loop is pitch-shifted again, so echoes spiral up or down.
// The loop has its own automatic gain control + soft clipper, so even with gain > 1
// (self-oscillation) it settles into a bounded swirl instead of blowing up.

#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
#include "PrismTuning.h"

namespace prism {

constexpr float kPi = 3.14159265358979f;

// Knob -> sound mappings (pitch range, voice levels, ...) live in Tuning (PrismTuning.h).

// Bipolar Secondary knob: noon = off, left = octave below the harmony, right = octave above.
inline float secondaryOctave (float knob) { return knob < 0.5f ? -12.0f : 12.0f; }

// Fast tanh-ish soft clipper (exact enough, never exceeds ±1).
inline float softClip (float x)
{
    x = std::max (-3.0f, std::min (3.0f, x));
    return x * (27.0f + x * x) / (27.0f + 9.0f * x * x);
}

struct Params
{
    float pitch     = 0.5f;  // 0..1  (0.5 = unison)
    float primary   = 0.5f;  // 0..1  harmony level (dry always passes at unity)
    float secondary = 0.5f;  // 0..1  noon = off, left = octave down, right = octave up
    float tracking  = 0.7f;  // 0..1  laggy/dreamy/lo-fi <- -> tight (clockwise = tight)
    float tone      = 0.6f;  // 0..1  dark -> bright
    float magic     = 0.0f;  // 0..1  regeneration amount; only while magicOn
    bool  magicOn   = false; // Magic switch: enables the regeneration loop
    bool  bypass    = false;
};

// One-pole smoother.
struct Smoother
{
    float y = 0.0f, a = 0.0f;
    void setTime (float seconds, double sr) { a = seconds <= 0.0f ? 0.0f : (float) std::exp (-1.0 / (seconds * sr)); }
    float process (float x) { y = x + a * (y - x); return y; }
    void snap (float v) { y = v; }
};

// Power-of-two circular buffer with 4-point Hermite interpolation.
class DelayLine
{
public:
    void prepare (int maxSamples)
    {
        size = 1;
        while (size < maxSamples + 8) size <<= 1;
        mask = size - 1;
        buf.assign ((size_t) size, 0.0f);
        w = 0;
    }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); }
    void push (float x) { buf[(size_t) w] = x; w = (w + 1) & mask; }

    // delay in samples, must be >= 3
    float read (float delay) const
    {
        const float pos = (float) w - delay;
        const float fl = std::floor (pos);
        const int i = (int) fl;
        const float f = pos - fl;
        const float xm1 = buf[(size_t) ((i - 1) & mask)];
        const float x0  = buf[(size_t) (i & mask)];
        const float x1  = buf[(size_t) ((i + 1) & mask)];
        const float x2  = buf[(size_t) ((i + 2) & mask)];
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * f + c2) * f + c1) * f + x0;
    }

private:
    std::vector<float> buf;
    int size = 1, mask = 0, w = 0;
};

// Classic two-tap granular ("delay-line") pitch shifter.
// Two read heads sweep through a short window at a speed set by the pitch ratio,
// crossfading with sin^2/cos^2 windows (which sum to exactly 1).
// Short window = tight & a bit buzzy; long window = smooth, laggy, chorusy.
class GrainShifter
{
public:
    void prepare (double sr, float maxWindowSeconds) { line.prepare ((int) (maxWindowSeconds * sr) + 16); phase = 0.0; }
    void reset() { line.clear(); phase = 0.0; }

    float process (float x, float ratio, float windowSamples)
    {
        line.push (x);
        phase += (1.0 - (double) ratio) / (double) windowSamples;
        phase -= std::floor (phase);
        double p2 = phase + 0.5;
        if (p2 >= 1.0) p2 -= 1.0;

        const float s1 = std::sin (kPi * (float) phase);
        const float s2 = std::sin (kPi * (float) p2);
        return line.read (3.0f + (float) phase * windowSamples) * s1 * s1
             + line.read (3.0f + (float) p2    * windowSamples) * s2 * s2;
    }

private:
    DelayLine line;
    double phase = 0.0;
};

// TPT state-variable filter (Zavalishin) — stable under fast modulation.
struct SVF
{
    float ic1 = 0, ic2 = 0, a1 = 1, a2 = 0, a3 = 0, k = 1.414f;
    void set (float fc, double sr, float q = 0.707f)
    {
        fc = std::min (fc, (float) (0.45 * sr));
        const float g = std::tan (kPi * fc / (float) sr);
        k = 1.0f / q;
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    void reset() { ic1 = ic2 = 0; }
    // returns lowpass; writes highpass to hpOut if non-null
    float process (float v0, float* hpOut = nullptr)
    {
        const float v3 = v0 - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        if (hpOut) *hpOut = v0 - k * v1 - v2;
        return v2;
    }
};

// Smoothed random drift (tape-ish wow) in -1..1.
struct Drift
{
    uint32_t state = 0x1234567u;
    float target = 0, value = 0;
    int counter = 0;
    float next()
    {
        state ^= state << 13; state ^= state >> 17; state ^= state << 5;
        return (float) (state & 0xFFFFFF) / (float) 0x7FFFFF - 1.0f;
    }
    float process (int holdSamples, float coeff)
    {
        if (--counter <= 0) { target = next(); counter = holdSamples; }
        value = target + coeff * (value - target);
        return value;
    }
};

class Engine
{
public:
    // channel 1 (right) runs its LFO Tuning::stereoPhase ahead, so a mono guitar comes out wide
    void prepare (double sampleRate, uint32_t seed, int channel)
    {
        sr = sampleRate;
        primaryShifter.prepare (sr, kMaxWindowSec);
        secondaryShifter.prepare (sr, kMaxWindowSec);
        loopLine.prepare ((int) (kMaxLoopSec * sr) + 16);
        drift.state = seed ? seed : 1u;
        noiseState = seed * 2654435761u + 1u;
        isRight = channel == 1;
        lfoOffset = isRight ? tuning.stereoPhase / 360.0f : 0.0f;
        lfoPhase = lfoOffset;

        for (auto* s : { &primS, &secS, &magicS, &bypassS })
            s->setTime (0.03f, sr);
        // these three tick once per control block, so scale their time constant
        for (auto* s : { &pitchS, &trackS, &toneS })
            s->setTime (0.03f / (float) kControlRate, sr);
        magicRampS.setTime (tuning.magicFade * 0.001f, sr);
        loopDelayS.setTime (0.25f, sr);
        windowS.setTime (0.08f, sr);
        reset();
    }

    void reset()
    {
        primaryShifter.reset();
        secondaryShifter.reset();
        loopLine.clear();
        toneLP.reset(); loopLP.reset(); loopHP.reset();
        loopEnv = 0; outEnv = 0; held = 0; holdAcc = 0;
        pitchS.snap (target.pitch);   primS.snap (target.primary);
        secS.snap (target.secondary); trackS.snap (target.tracking);
        toneS.snap (target.tone);     magicS.snap (target.magic);
        bypassS.snap (target.bypass ? 1.0f : 0.0f);
        magicRampS.snap (target.magicOn ? 1.0f : 0.0f);
        semisS.snap (tuning.semitones (target.pitch));
        windowS.snap (windowSamplesFor (1.0f - target.tracking));
        loopDelayS.snap (loopSamplesFor (1.0f - target.tracking));
        controlCounter = 0;
    }

    void setParams (const Params& p) { target = p; }
    // The voicing. Takes effect within one control tick (16 samples).
    void setTuning (const Tuning& t) { tuning = t; }

    // Levels seen since the last call, for the developer panel's meters.
    struct Meters { float outPeak = 0, limiterGain = 1, loopLevel = 0; };
    Meters takeMeters() { auto m = meters; meters = {}; return m; }

    // in and out may be the same buffer
    void process (const float* in, float* out, int numSamples)
    {
        for (int i = 0; i < numSamples; ++i)
        {
            if (--controlCounter <= 0) updateControl();

            const float dry = in[i];

            // ---- smoothed controls ----
            const float prim  = primS.process (target.primary);
            const float sec   = secS.process (target.secondary);
            const float ramp  = magicRampS.process (target.magicOn ? 1.0f : 0.0f);
            const float magic = magicS.process (target.magic);
            const float byp   = bypassS.process (target.bypass ? 1.0f : 0.0f);
            const float semis = semisS.process (semisTarget);
            const float win   = windowS.process (windowTarget);
            const float loopD = loopDelayS.process (loopDelayTarget);

            // ---- modulation: slow LFO + random drift (in cents) ----
            lfoPhase += lfoInc;
            if (lfoPhase >= 1.0f) lfoPhase -= 1.0f;
            if (lfoPhase < 0.0f) lfoPhase += 1.0f;
            const float lfo = std::sin (2.0f * kPi * lfoPhase);
            const float dr  = drift.process (driftHold, driftCoeff);
            const float centsP = lfo * lfoCents + dr * driftCents;
            const float centsS = -lfo * lfoCents * 0.7f + dr * driftCents;

            const float ratioP = std::exp2 ((semis + centsP * 0.01f) / 12.0f);
            // Secondary: an octave below or above the harmony, by which side of noon its knob is on.
            // The level is ~0 at noon, so the octave flip there is silent.
            const float ratioS = std::exp2 ((semis + secondaryOctave (sec) + centsS * 0.01f) / 12.0f);

            // ---- MAGIC feedback loop (only while the Magic switch is on) ----
            // low: a few extra repeats -> long cascades -> edge of oscillation around 2 o'clock
            // -> controllable self-oscillation near max (the AGC keeps it bounded)
            const float fbGain = ramp * tuning.feedbackGain (magic);

            float hp = 0.0f;
            float fb = loopLine.read (loopD);
            loopHP.process (fb, &hp);            // remove mud/DC each pass
            fb = loopLP.process (hp) * fbGain;    // darken each pass (Tone)

            const float absFb = std::abs (fb);    // loop AGC keeps it bounded
            loopEnv = absFb > loopEnv ? absFb + agcAtk * (loopEnv - absFb)
                                      : absFb + agcRel * (loopEnv - absFb);
            if (loopEnv > loopCeiling) fb *= loopCeiling / loopEnv;
            meters.loopLevel = std::max (meters.loopLevel, loopEnv);
            fb = softClip (fb * 1.2f) * (1.0f / 1.2f);

            // a whisper of "analog" noise so the swirl can bloom on its own
            fb += ramp * noiseLevel * nextNoise();

            const float shifterIn = dry + fb;
            const float p = primaryShifter.process (shifterIn, ratioP, win);
            const float s = secondaryShifter.process (shifterIn, ratioS, win);
            // ---- wet path: dry always at unity, Primary and Secondary are voice levels ----
            const float primGain = tuning.primaryGain (prim);
            const float secGain  = tuning.secondaryGain (sec);
            float wet = p * primGain + s * secGain;
            // Magic regenerates whatever voices are in use (nothing to feed back if both are off)
            loopLine.push (wet);

            // lo-fi (only at the dreamy end of Tracking): sample-rate + bit reduction
            if (lofiAmt > 0.0f)
            {
                holdAcc += holdInc;
                if (holdAcc >= 1.0f) { holdAcc -= 1.0f; held = wet; }
                wet = std::round (held * lofiSteps) / lofiSteps;
            }
            wet = toneLP.process (wet);

            float y = dry * dryLevel + wet;

            // ---- bypass crossfade ----
            y = y + byp * (dry - y);

            // ---- output safety limiter (−1 dBFS) ----
            const float ay = std::abs (y);
            outEnv = ay > outEnv ? ay : ay + limRel * (outEnv - ay);
            if (outEnv > outCeiling)
            {
                y *= outCeiling / outEnv;
                meters.limiterGain = std::min (meters.limiterGain, outCeiling / outEnv);
            }
            y = std::max (-1.0f, std::min (1.0f, y));

            if (! std::isfinite (y)) { reset(); y = 0.0f; }
            meters.outPeak = std::max (meters.outPeak, std::abs (y));
            out[i] = y;
        }
    }

private:
    // buffer sizes: the longest grain and echo the Tuning ranges allow
    static constexpr float kMaxWindowSec = 0.3f;
    static constexpr float kMaxLoopSec   = 1.0f;
    static constexpr int   kControlRate  = 16;

    // Tracking lag -> grain window / Magic loop echo time, in samples, kept inside the buffers
    float windowSamplesFor (float lag) const
    {
        return std::min (std::max (tuning.windowMs (lag), 1.0f), kMaxWindowSec * 1000.0f) * 0.001f * (float) sr;
    }
    float loopSamplesFor (float lag) const
    {
        return std::min (std::max (tuning.loopMs (lag), 1.0f), kMaxLoopSec * 1000.0f) * 0.001f * (float) sr;
    }

    void updateControl()
    {
        controlCounter = kControlRate;
        // "lag": 0 = tight (Tracking fully clockwise) .. 1 = laggy/dreamy/lo-fi
        const float tr   = 1.0f - trackS.process (target.tracking);
        const float tone = toneS.process (target.tone);

        const Tuning& t = tuning;
        semisTarget = t.semitones (pitchS.process (target.pitch));
        // Tracking also slows pitch glides: snappy when tight, slow portamento when dreamy
        semisS.setTime (std::max (0.0f, t.glideMs (tr)) * 0.001f, sr);

        windowTarget    = windowSamplesFor (tr);
        loopDelayTarget = loopSamplesFor (tr);

        lfoInc     = t.lfoRateHz (tr) / (float) sr;       // slower wobble when dreamy
        lfoCents   = t.lfoCents (tr);                     // always a touch of chorus
        driftCents = t.driftCents (tr);                   // unpredictable wow
        driftHold  = (int) ((0.25f + 0.5f * tr) * (float) sr);
        driftCoeff = (float) std::exp (-1.0 / (0.15 * sr));

        // a new stereo offset shifts the right LFO's phase by the difference
        if (isRight && ! (std::abs (t.stereoPhase / 360.0f - lfoOffset) < 1.0e-6f))
        {
            lfoPhase += t.stereoPhase / 360.0f - lfoOffset;
            lfoOffset = t.stereoPhase / 360.0f;
        }

        const float cutoff = t.toneHz (tone);
        toneLP.set (cutoff, sr);
        loopLP.set (cutoff * t.loopDarken, sr);
        loopHP.set (t.loopHighpass, sr);

        lofiAmt   = t.lofiAmount (tr);
        holdInc   = 1.0f / (1.0f + (std::max (1.0f, t.lofiDownsample) - 1.0f) * lofiAmt * lofiAmt);
        lofiSteps = std::exp2 (15.0f - (16.0f - t.lofiBits) * lofiAmt); // steps per unit = 2^(bits - 1)

        magicRampS.setTime (t.magicFade * 0.001f, sr);
        loopCeiling = t.loopCeiling;
        noiseLevel  = std::pow (10.0f, t.loopNoise / 20.0f);
        dryLevel    = t.dryLevel;
        outCeiling  = t.outCeiling;

        agcAtk = (float) std::exp (-1.0 / (0.005 * sr));
        agcRel = (float) std::exp (-1.0 / (std::max (1.0f, t.loopRelease) * 0.001 * sr));
        limRel = (float) std::exp (-1.0 / (std::max (1.0f, t.outRelease) * 0.001 * sr));
    }

    float nextNoise()
    {
        noiseState = noiseState * 1664525u + 1013904223u;
        return (float) (noiseState >> 8) / (float) 0x7FFFFF - 1.0f;
    }

    double sr = 48000.0;
    Params target;
    Tuning tuning;
    Meters meters;

    GrainShifter primaryShifter, secondaryShifter;
    DelayLine loopLine;
    SVF toneLP, loopLP, loopHP;
    Drift drift;

    Smoother pitchS, primS, secS, trackS, toneS, magicS, bypassS, magicRampS;
    Smoother semisS, windowS, loopDelayS;

    float semisTarget = 0, windowTarget = 1000, loopDelayTarget = 4000;
    float lfoPhase = 0, lfoInc = 0, lfoCents = 0, driftCents = 0, driftCoeff = 0;
    int   driftHold = 1000, controlCounter = 0;
    float lofiAmt = 0, holdInc = 1, holdAcc = 0, held = 0, lofiSteps = 32768;
    float loopEnv = 0, outEnv = 0, agcAtk = 0, agcRel = 0, limRel = 0;
    float loopCeiling = 0.35f, noiseLevel = 2.0e-5f, dryLevel = 1.0f, outCeiling = 0.89f;
    float lfoOffset = 0;
    bool isRight = false;
    uint32_t noiseState = 1;
};

} // namespace prism
