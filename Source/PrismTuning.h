// PrismTuning.h — the "voicing" of Prism Spiral: every internal constant that shapes the sound
// and how the knobs respond. Pure C++ (no JUCE), shared by the engine, the tests and the UI.
//
// The defaults below ARE the factory sound. The Advanced panel edits these values live and can
// copy or save them as JSON; to make a tuned voicing the new factory sound, copy the exported
// "changed" values into the defaults here.
//
// Values are stored in the units shown in the panel (ms, Hz, cents, dB, ...); the engine converts.

#pragma once
#include <algorithm>
#include <cmath>
#include <string_view>

namespace prism {

inline float clamp01 (float x) { return std::min (1.0f, std::max (0.0f, x)); }

struct Tuning
{
    // ---- Pitch ----
    float pitchDown     = 5.0f;     // semitones at Pitch fully left
    float pitchUp       = 4.0f;     // semitones at Pitch fully right
    float pitchCurve    = 1.6f;     // >1 = flatter around noon (more room for detune)
    float glideTight    = 15.0f;    // ms, pitch glide with Tracking fully clockwise
    float glideLoose    = 615.0f;   // ms, pitch glide with Tracking fully down

    // ---- Voices ----
    float dryLevel      = 1.0f;     // gain of the always-on dry signal
    float primaryMax    = 1.5f;     // harmony gain at full Primary
    float secondaryMax  = 2.0f;     // octave-voice gain at either end of Secondary

    // ---- Tracking (grain window of the pitch shifters) ----
    float windowTight   = 22.0f;    // ms, Tracking fully clockwise
    float windowLoose   = 150.0f;   // ms, Tracking fully down

    // ---- Wobble (always-on chorus LFO + random drift) ----
    float lfoRateTight  = 0.55f;    // Hz
    float lfoRateLoose  = 0.25f;    // Hz
    float lfoDepthTight = 4.0f;     // cents
    float lfoDepthLoose = 26.0f;    // cents
    float driftTight    = 1.0f;     // cents
    float driftLoose    = 36.0f;    // cents
    float stereoPhase   = 90.0f;    // degrees between the left and right LFO

    // ---- Magic loop ----
    float magicMax      = 1.35f;    // loop gain at full Magic (above 1 = self-oscillation)
    float magicCurve    = 0.75f;    // Magic knob taper (<1 = more happens early)
    float loopTight     = 90.0f;    // ms, echo time with Tracking fully clockwise
    float loopLoose     = 340.0f;   // ms, echo time with Tracking fully down
    float loopHighpass  = 90.0f;    // Hz, removes mud on every pass
    float loopDarken    = 0.75f;    // loop low-pass = Tone cutoff x this
    float loopCeiling   = 0.35f;    // gain, level the loop's limiter holds the swirl at
    float loopRelease   = 300.0f;   // ms, loop limiter release
    float loopNoise     = -93.979f; // dB, noise that lets the swirl bloom on its own
    float magicFade     = 250.0f;   // ms, fade when the MAGIC switch turns on/off

    // ---- Tone ----
    float toneMin       = 700.0f;   // Hz, Tone fully down
    float toneMax       = 18000.0f; // Hz, Tone fully up

    // ---- Lo-fi (bottom of the Tracking knob) ----
    float lofiRange     = 0.4f;     // starts below this Tracking position (0 = never)
    float lofiDownsample= 6.0f;     // sample-rate division at Tracking fully down
    float lofiBits      = 9.0f;     // bit depth at Tracking fully down

    // ---- Output ----
    float outCeiling    = 0.89f;    // gain, safety limiter ceiling (-1 dBFS)
    float outRelease    = 150.0f;   // ms, safety limiter release

    // ---- knob -> sound mappings (the engine and the UI both use these) ----
    // Pitch knob (0..1, 0.5 = unison) -> semitones. Flat around the centre, so small moves give
    // detune/chorus and larger moves give harmonies (and every atonal pitch in between).
    float semitones (float knob) const
    {
        const float x = 2.0f * clamp01 (knob) - 1.0f;
        const float mag = std::pow (std::abs (x), pitchCurve);
        return (x < 0.0f ? -pitchDown : pitchUp) * mag;
    }
    float primaryGain (float knob) const   { return primaryMax * clamp01 (knob); }
    // Secondary is bipolar: off at noon, full at either end.
    float secondaryGain (float knob) const { return secondaryMax * std::abs (2.0f * clamp01 (knob) - 1.0f); }
    float feedbackGain (float magic) const { return magicMax * std::pow (clamp01 (magic), magicCurve); }
    float toneHz (float tone) const        { return toneMin * std::pow (toneMax / toneMin, clamp01 (tone)); }

    // "lag" = 1 - Tracking: 0 = tight, 1 = laggy/dreamy/lo-fi
    float windowMs (float lag) const   { return windowTight * std::pow (windowLoose / windowTight, clamp01 (lag)); }
    float loopMs (float lag) const     { return loopTight + (loopLoose - loopTight) * clamp01 (lag); }
    float glideMs (float lag) const    { return glideTight + (glideLoose - glideTight) * lag * lag; }
    float lfoRateHz (float lag) const  { return lfoRateTight + (lfoRateLoose - lfoRateTight) * lag; }
    float lfoCents (float lag) const   { return lfoDepthTight + (lfoDepthLoose - lfoDepthTight) * lag * lag; }
    float driftCents (float lag) const { return driftTight + (driftLoose - driftTight) * lag * lag * lag; }
    float lofiAmount (float lag) const
    {
        return lofiRange <= 0.001f ? 0.0f : clamp01 ((lag - (1.0f - lofiRange)) / lofiRange);
    }
};

// ---- metadata for the Advanced panel, saved state and exports ----
enum class Unit { semitones, ms, hz, cents, gain, db, degrees, ratio, knob, bits };

struct TuningInfo
{
    float Tuning::* field;
    const char* id;          // stable key in saved state and exports: never rename
    const char* group;
    const char* name;
    Unit unit;
    float min, max;
    float centre;            // value at the middle of the slider (0 = linear slider)
    const char* help;
};

inline constexpr TuningInfo tuningInfo[] = {
    { &Tuning::pitchDown,     "pitch.down",       "Pitch",      "Range down",        Unit::semitones, 0.0f, 12.0f, 0.0f,
      "Semitones down at Pitch fully left (factory: a 4th)." },
    { &Tuning::pitchUp,       "pitch.up",         "Pitch",      "Range up",          Unit::semitones, 0.0f, 12.0f, 0.0f,
      "Semitones up at Pitch fully right (factory: a major 3rd)." },
    { &Tuning::pitchCurve,    "pitch.curve",      "Pitch",      "Centre flatness",   Unit::ratio,     1.0f, 3.0f, 0.0f,
      "Taper of the Pitch knob. Higher = more room for detune and chorus around noon." },
    { &Tuning::glideTight,    "glide.tight",      "Pitch",      "Glide, tight",      Unit::ms,        0.0f, 200.0f, 30.0f,
      "Pitch glide time with Tracking fully clockwise." },
    { &Tuning::glideLoose,    "glide.loose",      "Pitch",      "Glide, loose",      Unit::ms,        0.0f, 3000.0f, 600.0f,
      "Pitch glide time with Tracking fully down (portamento)." },

    { &Tuning::dryLevel,      "voice.dry",        "Voices",     "Dry level",         Unit::gain,      0.0f, 1.5f, 0.0f,
      "Level of the always-on dry signal." },
    { &Tuning::primaryMax,    "voice.primaryMax", "Voices",     "Primary max",       Unit::gain,      0.0f, 3.0f, 0.0f,
      "Harmony level at full Primary. Unity lands where Primary = 1 / this." },
    { &Tuning::secondaryMax,  "voice.secondaryMax","Voices",    "Secondary max",     Unit::gain,      0.0f, 4.0f, 0.0f,
      "Octave-voice level at either end of Secondary." },

    { &Tuning::windowTight,   "window.tight",     "Tracking",   "Grain, tight",      Unit::ms,        5.0f, 100.0f, 25.0f,
      "Pitch-shifter grain length with Tracking fully clockwise. Shorter = faster, buzzier." },
    { &Tuning::windowLoose,   "window.loose",     "Tracking",   "Grain, loose",      Unit::ms,        20.0f, 300.0f, 120.0f,
      "Grain length with Tracking fully down. Longer = smoother, smearier, more lag." },

    { &Tuning::lfoRateTight,  "wobble.rateTight", "Wobble",     "LFO rate, tight",   Unit::hz,        0.05f, 5.0f, 0.6f,
      "Chorus LFO speed with Tracking fully clockwise." },
    { &Tuning::lfoRateLoose,  "wobble.rateLoose", "Wobble",     "LFO rate, loose",   Unit::hz,        0.05f, 5.0f, 0.6f,
      "Chorus LFO speed with Tracking fully down." },
    { &Tuning::lfoDepthTight, "wobble.depthTight","Wobble",     "LFO depth, tight",  Unit::cents,     0.0f, 50.0f, 10.0f,
      "Chorus depth with Tracking fully clockwise (always a touch of chorus)." },
    { &Tuning::lfoDepthLoose, "wobble.depthLoose","Wobble",     "LFO depth, loose",  Unit::cents,     0.0f, 100.0f, 30.0f,
      "Chorus depth with Tracking fully down." },
    { &Tuning::driftTight,    "drift.tight",      "Wobble",     "Drift, tight",      Unit::cents,     0.0f, 50.0f, 10.0f,
      "Random tape-like wow with Tracking fully clockwise." },
    { &Tuning::driftLoose,    "drift.loose",      "Wobble",     "Drift, loose",      Unit::cents,     0.0f, 100.0f, 35.0f,
      "Random wow with Tracking fully down." },
    { &Tuning::stereoPhase,   "wobble.stereo",    "Wobble",     "Stereo LFO offset", Unit::degrees,   0.0f, 180.0f, 0.0f,
      "LFO phase difference between left and right. 0 = mono wobble, 90-180 = wide." },

    { &Tuning::magicMax,      "magic.max",        "Magic loop", "Feedback at max",   Unit::ratio,     0.5f, 2.0f, 0.0f,
      "Loop gain at full Magic. Above about 1 the loop self-oscillates." },
    { &Tuning::magicCurve,    "magic.curve",      "Magic loop", "Knob taper",        Unit::ratio,     0.25f, 2.0f, 0.75f,
      "Magic knob taper. Below 1 = more happens early in the knob's travel." },
    { &Tuning::loopTight,     "loop.tight",       "Magic loop", "Echo time, tight",  Unit::ms,        20.0f, 500.0f, 120.0f,
      "Time between Magic repeats with Tracking fully clockwise." },
    { &Tuning::loopLoose,     "loop.loose",       "Magic loop", "Echo time, loose",  Unit::ms,        50.0f, 1000.0f, 340.0f,
      "Time between Magic repeats with Tracking fully down." },
    { &Tuning::loopHighpass,  "loop.highpass",    "Magic loop", "Low cut",           Unit::hz,        20.0f, 500.0f, 100.0f,
      "High-pass on every pass around the loop: removes mud and rumble." },
    { &Tuning::loopDarken,    "loop.darken",      "Magic loop", "Darkening",         Unit::ratio,     0.25f, 1.5f, 0.0f,
      "Loop low-pass = Tone cutoff x this. Lower = each repeat gets darker." },
    { &Tuning::loopCeiling,   "loop.ceiling",     "Magic loop", "Swirl level",       Unit::gain,      0.05f, 1.0f, 0.35f,
      "Level the loop's limiter holds self-oscillation at." },
    { &Tuning::loopRelease,   "loop.release",     "Magic loop", "Limiter release",   Unit::ms,        20.0f, 2000.0f, 300.0f,
      "How fast the loop's limiter lets go. Short = pumping, long = steady." },
    { &Tuning::loopNoise,     "loop.noise",       "Magic loop", "Seed noise",        Unit::db,        -140.0f, -40.0f, 0.0f,
      "Noise injected into the loop so the swirl can bloom without input." },
    { &Tuning::magicFade,     "magic.fade",       "Magic loop", "Switch fade",       Unit::ms,        5.0f, 2000.0f, 250.0f,
      "Fade time when the MAGIC switch turns on or off." },

    { &Tuning::toneMin,       "tone.min",         "Tone",       "Cutoff at min",     Unit::hz,        100.0f, 3000.0f, 700.0f,
      "Low-pass cutoff of the wet signal with Tone fully down." },
    { &Tuning::toneMax,       "tone.max",         "Tone",       "Cutoff at max",     Unit::hz,        3000.0f, 22000.0f, 10000.0f,
      "Low-pass cutoff with Tone fully up." },

    { &Tuning::lofiRange,     "lofi.range",       "Lo-fi",      "Starts below",      Unit::knob,      0.0f, 1.0f, 0.0f,
      "Tracking position below which the lo-fi crunch fades in. 0 = no lo-fi." },
    { &Tuning::lofiDownsample,"lofi.downsample",  "Lo-fi",      "Downsample at min", Unit::ratio,     1.0f, 16.0f, 5.0f,
      "Sample-rate division with Tracking fully down." },
    { &Tuning::lofiBits,      "lofi.bits",        "Lo-fi",      "Bit depth at min",  Unit::bits,      2.0f, 16.0f, 0.0f,
      "Bit depth with Tracking fully down." },

    { &Tuning::outCeiling,    "out.ceiling",      "Output",     "Limiter ceiling",   Unit::gain,      0.25f, 1.0f, 0.0f,
      "Ceiling of the output safety limiter." },
    { &Tuning::outRelease,    "out.release",      "Output",     "Limiter release",   Unit::ms,        10.0f, 1000.0f, 150.0f,
      "Release of the output safety limiter." },
};
inline constexpr int numTuning = (int) (sizeof (tuningInfo) / sizeof (tuningInfo[0]));

inline int tuningIndex (const char* id)
{
    for (int i = 0; i < numTuning; ++i)
        if (std::string_view (tuningInfo[i].id) == id) return i;
    return -1;
}

inline float factoryValue (int i) { return Tuning{}.*tuningInfo[i].field; }

} // namespace prism
