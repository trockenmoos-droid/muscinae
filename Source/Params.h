// MUSCINAE — parameter definitions
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "dsp/Context.h"

namespace mus
{
namespace id
{
    inline const juce::String engine = "engine", size = "size", density = "density", motion = "motion", space = "space",
        pitch = "pitch", chaos = "chaos", mix = "mix", output = "output", freeze = "freeze", tone = "tone",
        pitchMode = "pitchMode", sync = "sync", bpm = "bpm", division = "division", swing = "swing",
        humanize = "humanize", probability = "probability", pattern = "pattern",
        fbAmount = "fbAmount", fbRoute = "fbRoute", fbTone = "fbTone", fbDrive = "fbDrive", fbDiffuse = "fbDiffuse",
        lfo1Rate = "lfo1Rate", lfo1Sync = "lfo1Sync", lfo1Div = "lfo1Div", lfo1Shape = "lfo1Shape",
        lfo2Rate = "lfo2Rate", lfo2Sync = "lfo2Sync", lfo2Div = "lfo2Div", lfo2Shape = "lfo2Shape",
        driftRate = "driftRate", shDiv = "shDiv", shSlew = "shSlew",
        envAttack = "envAttack", envRelease = "envRelease", envSens = "envSens";
    inline juce::String modSrc (int i) { return "mod" + juce::String (i + 1) + "Src"; }
    inline juce::String modDst (int i) { return "mod" + juce::String (i + 1) + "Dst"; }
    inline juce::String modAmt (int i) { return "mod" + juce::String (i + 1) + "Amt"; }
}

constexpr int kNumEngines = 8, kNumSlots = 6;
enum ModDest { DSize, DDensity, DMotion, DSpace, DPitch, DChaos, DPosition, DFeedback, DTone, DMix, kNumDests };

inline const juce::StringArray& engineNames()  { static juce::StringArray s { "PARTICLE", "FRAGMENTS", "HALO", "MEMORY", "CASCADE", "SPECTRAL", "BLOOM", "CHAOS" }; return s; }
inline const juce::StringArray& engineBlurbs()
{
    static juce::StringArray s { "micro-granular cloud", "rhythmic slice sequencer", "shimmering pitched echoes", "tape heads in the past",
                                 "multitap granular delay", "phase-vocoder spectra", "evolving ambient textures", "probability glitch lab" };
    return s;
}
inline const juce::StringArray& divisionNames()
{
    static juce::StringArray s { "1/64", "1/32T", "1/32", "1/16T", "1/16", "1/16D", "1/8T", "1/8", "1/8D", "1/4T", "1/4", "1/4D", "1/2", "1/2D", "1 Bar", "2 Bars", "4 Bars" };
    return s;
}
inline double divisionQuarters (int i)
{
    static const double q[] = { 1.0 / 16, 1.0 / 12, 1.0 / 8, 1.0 / 6, 1.0 / 4, 3.0 / 8, 1.0 / 3, 1.0 / 2, 3.0 / 4, 2.0 / 3, 1.0, 1.5, 2.0, 3.0, 4.0, 8.0, 16.0 };
    return q[std::clamp (i, 0, 16)];
}
inline const juce::StringArray& lfoShapeNames()   { static juce::StringArray s { "Sine", "Triangle", "Saw", "Square", "Stepped", "Smooth Rnd" }; return s; }
inline const juce::StringArray& modSourceNames()  { static juce::StringArray s { "None", "LFO 1", "LFO 2", "Drift", "S&H", "Envelope" }; return s; }
inline const juce::StringArray& modDestNames()    { static juce::StringArray s { "Size", "Density", "Motion", "Space", "Pitch", "Chaos", "Position", "Feedback", "Tone", "Mix" }; return s; }
inline const juce::StringArray& fbRouteNames()    { static juce::StringArray s { "Direct", "Diffuse", "Shimmer +12", "Sub -12", "Cross L/R", "Reverse" }; return s; }
inline const juce::StringArray& pitchModeNames()  { static juce::StringArray s { "Free", "Musical", "Octaves" }; return s; }
inline const juce::StringArray& haloVoiceNames()  { static juce::StringArray s { "Octave Up", "Octave Down", "Octaves +/-", "Fifth", "Fourth", "Fifth + Octave", "Fourths & Fifths", "Choir" }; return s; }
inline const juce::StringArray& spacingNames()    { static juce::StringArray s { "Even", "Dotted", "Accelerate", "Decelerate", "Euclidean", "Scattered" }; return s; }
inline const juce::StringArray& tapPitchNames()   { static juce::StringArray s { "Unison", "Rising", "Falling", "Octaves", "Fifths", "Random Scale" }; return s; }
inline const juce::StringArray& harmonyNames()    { static juce::StringArray s { "Unison", "Octaves", "Fifths", "Suspended", "Minor", "Major", "Cluster" }; return s; }

// quantised PITCH transposition (semitones) from a 0..1 macro value
inline float pitchFromMacro (float v, int mode)
{
    v = clamp01 (v);
    if (mode == 0) { const float x = (v - 0.5f) * 2.0f; return 24.0f * x * std::abs (x) * 0.5f + 12.0f * x; } // free, finer near centre
    if (mode == 2) { static const float o[] = { -24, -12, 0, 12, 24 }; return o[std::clamp ((int) std::lround (v * 4.0f), 0, 4)]; }
    static const float m[] = { -24, -19, -12, -7, -5, 0, 0, 5, 7, 12, 19, 24 };
    // centre zone is twice as wide so "no transposition" is easy to hit
    return m[std::clamp ((int) (v * 12.0f), 0, 11)];
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
} // namespace mus
