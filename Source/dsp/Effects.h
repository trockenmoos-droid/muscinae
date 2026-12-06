// MUSCINAE — building blocks: shifter, diffuser, reverb, reverse chunker, limiter
#pragma once
#include "Buffers.h"

namespace mus
{
// Stereo two-head delay-line pitch shifter with Hann crossfade.
class PitchShifter
{
public:
    void prepare (float sampleRate)
    {
        sr = sampleRate;
        for (auto& d : dl) d.prepare ((int) (0.4f * sr));
        reset();
    }
    void reset() { for (auto& d : dl) d.reset(); ph = 0.0f; pre[0].reset(); pre[1].reset(); lastRatio = -1.0f; }

    // windowSamples: grain/window length; ratio: pitch ratio
    inline void process (float inL, float inR, float ratio, float windowSamples, float& outL, float& outR)
    {
        if (std::abs (ratio - lastRatio) > 1.0e-6f)
        {
            const float fc = ratio > 1.0f ? 0.45f * sr / ratio : 0.47f * sr;
            pre[0].set (fc, 0.707f, sr); pre[1].set (fc, 0.707f, sr); lastRatio = ratio;
        }
        dl[0].push (ratio > 1.0f ? pre[0].lp (inL) : inL);
        dl[1].push (ratio > 1.0f ? pre[1].lp (inR) : inR);
        const float W = clampf (windowSamples, 64.0f, 0.35f * sr);
        ph += (1.0f - ratio) / W;
        ph -= std::floor (ph);
        const float p2 = fracf (ph + 0.5f);
        const float d1 = 4.0f + ph * W, d2 = 4.0f + p2 * W;
        const float g1 = 0.5f - 0.5f * std::cos (kTwoPi * ph);
        const float g2 = 1.0f - g1;
        outL = dl[0].taph (d1) * g1 + dl[0].taph (d2) * g2;
        outR = dl[1].taph (d1) * g1 + dl[1].taph (d2) * g2;
    }

private:
    float sr = 48000.0f, ph = 0.0f, lastRatio = -1.0f;
    DelayLine dl[2];
    SVF pre[2];
};

// Schroeder allpass chain per channel, coefficient = amount — smears transients
class Diffuser
{
public:
    void prepare (float sampleRate)
    {
        sr = sampleRate;
        static const float msL[kStages] = { 4.77f, 3.59f, 12.73f, 9.31f, 7.13f, 17.9f };
        static const float msR[kStages] = { 5.21f, 3.11f, 11.87f, 8.63f, 7.91f, 19.3f };
        for (int i = 0; i < kStages; ++i)
        {
            len[0][i] = std::max (1, (int) (msL[i] * 0.001f * sr));
            len[1][i] = std::max (1, (int) (msR[i] * 0.001f * sr));
            for (int c = 0; c < 2; ++c) ap[c][i].prepare (len[c][i] + 2);
        }
    }
    void reset() { for (auto& c : ap) for (auto& d : c) d.reset(); }

    inline float processChannel (int c, float x, float g)
    {
        for (int i = 0; i < kStages; ++i)
        {
            const float z = ap[c][i].tap (len[c][i] - 1);
            const float v = x + g * z;
            ap[c][i].push (v);
            x = z - g * v;
        }
        return x;
    }
    // amount 0..1 -> wet blend and coefficient
    inline void process (float& l, float& r, float amount)
    {
        if (amount <= 0.0005f) return;
        const float g = 0.35f + 0.35f * amount;
        const float dl = processChannel (0, l, g), dr = processChannel (1, r, g);
        l = l + (dl - l) * amount; r = r + (dr - r) * amount;
    }

private:
    static constexpr int kStages = 6;
    float sr = 48000.0f;
    int len[2][kStages] {};
    DelayLine ap[2][kStages];
};

// 8-line feedback delay network with modulated lines and damping.
class FDNReverb
{
public:
    void prepare (float sampleRate)
    {
        sr = sampleRate;
        for (int i = 0; i < 8; ++i) lines[i].prepare ((int) (0.25f * sr * 1.6f) + 64);
        inDiff.prepare (sampleRate);
        reset();
        setParams (3.0f, 0.7f, 0.5f, 0.3f);
    }
    void reset()
    {
        for (auto& l : lines) l.reset();
        for (auto& d : damp) d.reset();
        inDiff.reset();
        for (auto& p : modPh) p = 0.0f;
        for (int i = 0; i < 8; ++i) modPh[i] = 0.13f * (float) i;
    }
    // decay seconds, size 0..1, damping 0..1 (1 = dark), modulation 0..1
    void setParams (float decaySec, float size, float damping, float mod)
    {
        static const float base[8] = { 0.0297f, 0.0371f, 0.0411f, 0.0437f, 0.0533f, 0.0599f, 0.0671f, 0.0773f };
        const float scale = 0.6f + 1.6f * clamp01 (size);
        for (int i = 0; i < 8; ++i)
        {
            len[i] = std::min ((float) (lines[i].mask - 40), base[i] * scale * sr);
            const float t = len[i] / sr;
            gain[i] = std::pow (10.0f, -3.0f * t / std::max (0.1f, decaySec));
            damp[i].setHz (lerpf (16000.0f, 1800.0f, clamp01 (damping)), sr);
        }
        modDepth = (2.0f + 18.0f * clamp01 (mod)) * sr / 48000.0f;
        modInc = kTwoPi * (0.11f + 0.4f * mod) / sr;
    }

    inline void process (float inL, float inR, float& outL, float& outR)
    {
        float l = inL, r = inR;
        inDiff.process (l, r, 0.8f);
        float y[8];
        for (int i = 0; i < 8; ++i)
        {
            float d = len[i];
            if (i < 4) { modPh[i] += modInc * (1.0f + 0.17f * (float) i); if (modPh[i] > kTwoPi) modPh[i] -= kTwoPi; d += modDepth * std::sin (modPh[i]); }
            y[i] = damp[i].lp (lines[i].tapf (d));
        }
        // Householder reflection: x - (2/N) * sum
        float s = 0; for (float v : y) s += v; s *= 0.25f;
        for (int i = 0; i < 8; ++i)
        {
            const float inj = (i & 1) ? r : l;
            float v = (y[i] - s) * gain[i] + inj * 0.35f;
            v = softClip (v * 0.5f) * 2.0f; // gentle safety inside the loop
            lines[i].push (v);
        }
        outL = (y[0] - y[2] + y[4] - y[6] + 0.5f * (y[1] - y[5])) * 0.5f;
        outR = (y[1] - y[3] + y[5] - y[7] + 0.5f * (y[2] - y[6])) * 0.5f;
    }

private:
    float sr = 48000.0f;
    DelayLine lines[8];
    OnePole damp[8];
    float len[8] {}, gain[8] {}, modPh[8] {};
    float modDepth = 4.0f, modInc = 0.0001f;
    Diffuser inDiff;
};

// Plays the incoming signal backwards in overlapping chunks (two heads, Hann xfade)
class ReverseChunker
{
public:
    void prepare (float sampleRate) { sr = sampleRate; for (auto& d : dl) d.prepare ((int) (1.2f * sr)); reset(); }
    void reset() { for (auto& d : dl) d.reset(); ph = 0.0f; }
    inline void process (float inL, float inR, float chunkSamples, float& outL, float& outR)
    {
        dl[0].push (inL); dl[1].push (inR);
        const float W = clampf (chunkSamples, 256.0f, 0.5f * sr);
        ph += 1.0f / W; if (ph >= 1.0f) ph -= 1.0f;
        const float p2 = fracf (ph + 0.5f);
        // delay grows 2x faster than time -> reverse playback at unit speed
        const float d1 = 2.0f * ph * W + 2.0f, d2 = 2.0f * p2 * W + 2.0f;
        const float g1 = 0.5f - 0.5f * std::cos (kTwoPi * ph), g2 = 1.0f - g1;
        outL = dl[0].tapf (d1) * g1 + dl[0].tapf (d2) * g2;
        outR = dl[1].tapf (d1) * g1 + dl[1].tapf (d2) * g2;
    }
private:
    float sr = 48000.0f, ph = 0.0f;
    DelayLine dl[2];
};

// Fast-attack peak limiter (no look-ahead) used as transparent safety on the wet path
class SafetyLimiter
{
public:
    void prepare (float sampleRate) { att = std::exp (-1.0f / (0.0008f * sampleRate)); rel = std::exp (-1.0f / (0.15f * sampleRate)); env = 0.0f; }
    void reset() { env = 0.0f; }
    inline void process (float& l, float& r, float ceiling = 0.97f)
    {
        const float pk = std::max (std::abs (l), std::abs (r));
        env = pk > env ? pk + att * (env - pk) : pk + rel * (env - pk);
        if (env > ceiling) { const float g = ceiling / env; l *= g; r *= g; }
        l = clampf (l, -1.0f, 1.0f); r = clampf (r, -1.0f, 1.0f);
    }
    float reduction() const { return env > 0.97f ? 0.97f / env : 1.0f; }
private:
    float att = 0.9f, rel = 0.999f, env = 0.0f;
};
} // namespace mus
