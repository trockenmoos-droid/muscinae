#include "Params.h"

namespace mus
{
using APF = juce::AudioParameterFloat;
using APC = juce::AudioParameterChoice;
using API = juce::AudioParameterInt;
using Range = juce::NormalisableRange<float>;

static juce::ParameterID pid (const juce::String& s) { return { s, 1 }; }

// on/off switches are 2-step choices: they snap to 0/1, so state restore is exact in every host
static std::unique_ptr<APC> onOff (const juce::String& id, const juce::String& name, bool def)
{
    return std::make_unique<APC> (pid (id), name, juce::StringArray { "Off", "On" }, def ? 1 : 0);
}
static std::unique_ptr<APF> pct (const juce::String& id, const juce::String& name, float def)
{
    return std::make_unique<APF> (pid (id), name, Range (0.0f, 1.0f), def,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; })
                                             .withValueFromStringFunction ([] (const juce::String& t) { return t.getFloatValue() / 100.0f; }));
}
static std::unique_ptr<APF> bip (const juce::String& id, const juce::String& name, float def)
{
    return std::make_unique<APF> (pid (id), name, Range (-1.0f, 1.0f), def,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)); }));
}
static std::unique_ptr<APF> hz (const juce::String& id, const juce::String& name, float lo, float hi, float def)
{
    Range r (lo, hi); r.setSkewForCentre (std::sqrt (lo * hi));
    return std::make_unique<APF> (pid (id), name, r, def,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return v < 1.0f ? juce::String (v, 3) + " Hz" : juce::String (v, 2) + " Hz"; }));
}
static std::unique_ptr<APF> ms (const juce::String& id, const juce::String& name, float lo, float hi, float def)
{
    Range r (lo, hi); r.setSkewForCentre (std::sqrt (lo * hi));
    return std::make_unique<APF> (pid (id), name, r, def,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " ms"; }));
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout L;

    L.add (std::make_unique<APC> (pid (id::engine), "Engine", engineNames(), 0));
    L.add (pct (id::size, "Size", 0.45f));
    L.add (pct (id::density, "Density", 0.5f));
    L.add (pct (id::motion, "Motion", 0.3f));
    L.add (pct (id::space, "Space", 0.4f));
    L.add (std::make_unique<APF> (pid (id::pitch), "Pitch", Range (0.0f, 1.0f), 0.5f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; })));
    L.add (pct (id::chaos, "Chaos", 0.15f));
    L.add (pct (id::mix, "Mix", 0.5f));
    L.add (std::make_unique<APF> (pid (id::output), "Output", Range (-24.0f, 12.0f, 0.01f), 0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " dB"; })));
    L.add (onOff (id::freeze, "Freeze", false));
    L.add (bip (id::tone, "Tone", 0.0f));
    L.add (std::make_unique<APC> (pid (id::pitchMode), "Pitch Mode", pitchModeNames(), 1));

    L.add (onOff (id::sync, "Host Sync", true));
    L.add (std::make_unique<APF> (pid (id::bpm), "Internal BPM", Range (40.0f, 240.0f, 0.1f), 120.0f));
    L.add (std::make_unique<APC> (pid (id::division), "Division", divisionNames(), 7));
    L.add (pct (id::swing, "Swing", 0.0f));
    L.add (pct (id::humanize, "Humanize", 0.0f));
    L.add (pct (id::probability, "Probability", 1.0f));
    L.add (std::make_unique<API> (pid (id::pattern), "Pattern", 1, 128, 1));

    L.add (pct (id::fbAmount, "Feedback", 0.0f));
    L.add (std::make_unique<APC> (pid (id::fbRoute), "Feedback Route", fbRouteNames(), 0));
    L.add (bip (id::fbTone, "Feedback Tone", -0.2f));
    L.add (pct (id::fbDrive, "Feedback Drive", 0.2f));
    L.add (pct (id::fbDiffuse, "Feedback Diffusion", 0.3f));

    for (int l = 0; l < 2; ++l)
    {
        const juce::String n = "LFO " + juce::String (l + 1) + " ";
        L.add (hz (l == 0 ? id::lfo1Rate : id::lfo2Rate, n + "Rate", 0.01f, 20.0f, l == 0 ? 0.25f : 0.07f));
        L.add (onOff (l == 0 ? id::lfo1Sync : id::lfo2Sync, n + "Sync", false));
        L.add (std::make_unique<APC> (pid (l == 0 ? id::lfo1Div : id::lfo2Div), n + "Division", divisionNames(), l == 0 ? 14 : 15));
        L.add (std::make_unique<APC> (pid (l == 0 ? id::lfo1Shape : id::lfo2Shape), n + "Shape", lfoShapeNames(), l == 0 ? 0 : 5));
    }
    L.add (hz (id::driftRate, "Drift Rate", 0.005f, 2.0f, 0.08f));
    L.add (std::make_unique<APC> (pid (id::shDiv), "S&H Division", divisionNames(), 10));
    L.add (pct (id::shSlew, "S&H Slew", 0.2f));
    L.add (ms (id::envAttack, "Env Attack", 1.0f, 200.0f, 10.0f));
    L.add (ms (id::envRelease, "Env Release", 20.0f, 2000.0f, 250.0f));
    L.add (pct (id::envSens, "Env Sensitivity", 0.5f));

    // default matrix: gentle drift on position and space, everything else off
    const int defSrc[kNumSlots] = { 3, 1, 0, 0, 0, 0 };
    const int defDst[kNumSlots] = { DPosition, DSpace, DSize, DDensity, DPitch, DChaos };
    const float defAmt[kNumSlots] = { 0.25f, 0.15f, 0.0f, 0.0f, 0.0f, 0.0f };
    for (int i = 0; i < kNumSlots; ++i)
    {
        const juce::String n = "Mod " + juce::String (i + 1) + " ";
        L.add (std::make_unique<APC> (pid (id::modSrc (i)), n + "Source", modSourceNames(), defSrc[i]));
        L.add (std::make_unique<APC> (pid (id::modDst (i)), n + "Destination", modDestNames(), defDst[i]));
        L.add (bip (id::modAmt (i), n + "Amount", defAmt[i]));
    }

    // ---- engine detail parameters
    auto grp = [&L] (int d, const juce::String& name, float def) { L.add (pct (detailId (d), name, def)); };
    grp (P_POSITION, "Particle Position", 0.12f);
    grp (P_POSRAND, "Particle Position Random", 0.25f);
    grp (P_PITCHRAND, "Particle Pitch Random", 0.1f);
    grp (P_REVERSE, "Particle Reverse", 0.15f);
    grp (P_DISPERSE, "Particle Dispersion", 0.5f);
    grp (P_ENVELOPE, "Particle Envelope", 0.25f);
    L.add (std::make_unique<APF> (pid (detailId (P_CLOCKED)), "Particle Clocked", Range (0.0f, 1.0f, 1.0f), 0.0f));

    grp (F_REPEAT, "Fragments Repeat", 0.5f);
    grp (F_SKIP, "Fragments Skip", 0.15f);
    grp (F_SHUFFLE, "Fragments Shuffle", 0.35f);
    grp (F_REVERSE, "Fragments Reverse", 0.2f);
    grp (F_RATCHET, "Fragments Ratchet", 0.3f);
    grp (F_GATE, "Fragments Gate", 0.9f);

    L.add (std::make_unique<APF> (pid (detailId (H_VOICES)), "Halo Voices", Range (0.0f, 7.0f, 1.0f), 0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return haloVoiceNames()[juce::jlimit (0, 7, (int) v)]; })));
    L.add (std::make_unique<APF> (pid (detailId (H_FEEDBACK)), "Halo Feedback", Range (0.0f, 0.97f), 0.6f));
    grp (H_DIFFUSION, "Halo Diffusion", 0.55f);
    grp (H_DAMPING, "Halo Damping", 0.35f);
    grp (H_WINDOW, "Halo Window", 0.5f);
    grp (H_SHIMMER, "Halo Shimmer", 0.6f);

    L.add (std::make_unique<APF> (pid (detailId (M_HEADS)), "Memory Heads", Range (1.0f, 4.0f, 1.0f), 2.0f));
    L.add (bip (detailId (M_SPEED), "Memory Speed", 0.0f));
    grp (M_REVERSE, "Memory Reverse", 0.25f);
    grp (M_DEGRADE, "Memory Degrade", 0.35f);
    grp (M_JUMP, "Memory Jumps", 0.25f);
    grp (M_SPREAD, "Memory Head Spread", 0.3f);

    L.add (std::make_unique<APF> (pid (detailId (C_TAPS)), "Cascade Taps", Range (1.0f, 16.0f, 1.0f), 6.0f));
    L.add (std::make_unique<APF> (pid (detailId (C_SPACING)), "Cascade Spacing", Range (0.0f, 5.0f, 1.0f), 0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return spacingNames()[juce::jlimit (0, 5, (int) v)]; })));
    L.add (std::make_unique<APF> (pid (detailId (C_TAPPITCH)), "Cascade Tap Pitch", Range (0.0f, 5.0f, 1.0f), 0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return tapPitchNames()[juce::jlimit (0, 5, (int) v)]; })));
    L.add (std::make_unique<APF> (pid (detailId (C_FEEDBACK)), "Cascade Feedback", Range (0.0f, 0.95f), 0.35f));
    grp (C_PINGPONG, "Cascade Ping-Pong", 0.6f);
    grp (C_JITTER, "Cascade Jitter", 0.1f);

    grp (S_SMEAR, "Spectral Smear", 0.3f);
    L.add (std::make_unique<APF> (pid (detailId (S_SHIFT)), "Spectral Shift", Range (-12.0f, 12.0f, 0.01f), 0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 2) + " st"; })));
    grp (S_SCRAMBLE, "Spectral Scramble", 0.15f);
    grp (S_DECAY, "Spectral Decay", 0.3f);
    grp (S_MORPH, "Spectral Morph", 0.2f);
    grp (S_BLUR, "Spectral Blur", 0.1f);

    grp (B_TAIL, "Bloom Tail", 0.55f);
    grp (B_EVOLVE, "Bloom Evolve", 0.5f);
    grp (B_DIFFUSE, "Bloom Pitch Diffusion", 0.3f);
    grp (B_TONE, "Bloom Darkness", 0.35f);
    grp (B_DEPTH, "Bloom Depth", 0.4f);
    L.add (std::make_unique<APF> (pid (detailId (B_HARMONY)), "Bloom Harmony", Range (0.0f, 6.0f, 1.0f), 1.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return harmonyNames()[juce::jlimit (0, 6, (int) v)]; })));

    grp (X_LOOPS, "Chaos Micro-Loops", 0.5f);
    grp (X_BITS, "Chaos Bit Crush", 0.0f);
    grp (X_RATE, "Chaos Downsample", 0.0f);
    grp (X_SLICE, "Chaos Transient Slice", 0.3f);
    grp (X_JUMPS, "Chaos Pitch Jumps", 0.35f);
    grp (X_DROP, "Chaos Dropouts", 0.15f);
    return L;
}
} // namespace mus
