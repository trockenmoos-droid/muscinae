// MUSCINAE — small, allocation-free DSP utilities
#pragma once
#include <cmath>
#include <cstdint>
#include <algorithm>
#include <array>
#include <vector>
#include <atomic>

namespace mus
{
constexpr float kPi    = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;

// xorshift64* — fast, deterministic per instance, real-time safe
struct Rng
{
    uint64_t s = 0x9E3779B97F4A7C15ull;
    void seed (uint64_t v) { s = v ? v * 0x2545F4914F6CDD1Dull : 0x9E3779B97F4A7C15ull; next(); next(); }
    uint64_t next() { s ^= s >> 12; s ^= s << 25; s ^= s >> 27; return s * 0x2545F4914F6CDD1Dull; }
    float uni()  { return (float) (next() >> 40) * (1.0f / 16777216.0f); } // [0,1)
    float bi()   { return uni() * 2.0f - 1.0f; }                            // [-1,1)
    bool chance (float p) { return uni() < p; }
    int  range (int n) { return n <= 1 ? 0 : (int) (uni() * (float) n) % n; }
    float gauss() { float a = 0; for (int i = 0; i < 4; ++i) a += uni(); return (a - 2.0f) * 1.732f; }
};

inline float clamp01 (float x)                 { return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x); }
inline float clampf (float x, float a, float b) { return x < a ? a : (x > b ? b : x); }
inline float lerpf (float a, float b, float t)  { return a + (b - a) * t; }
inline float semisToRatio (float s)            { return std::exp2 (s / 12.0f); }
inline float dbToGain (float db)               { return std::pow (10.0f, db / 20.0f); }
inline float expMap (float x, float lo, float hi) { return lo * std::pow (hi / lo, clamp01 (x)); }
inline float fracf (float x)                   { return x - std::floor (x); }

inline float hermite (float xm1, float x0, float x1, float x2, float t)
{
    const float c1 = 0.5f * (x1 - xm1);
    const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
    const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
    return ((c3 * t + c2) * t + c1) * t + x0;
}

// smooth saturator, unity slope at 0, bounded to +-1
inline float softClip (float x)
{
    if (x > 3.0f)  return 1.0f;
    if (x < -3.0f) return -1.0f;
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

inline void panGains (float pan, float& gl, float& gr) // pan -1..1, equal power
{
    const float a = (clampf (pan, -1.0f, 1.0f) + 1.0f) * 0.25f * kPi;
    gl = std::cos (a) * 1.41421356f * 0.7071f;
    gr = std::sin (a) * 1.41421356f * 0.7071f;
}

struct OnePole
{
    float z = 0.0f, a = 0.0f;
    void setHz (float hz, float sr) { a = std::exp (-kTwoPi * clampf (hz, 1.0f, sr * 0.45f) / sr); }
    float lp (float x) { z = x + a * (z - x); return z; }
    float hp (float x) { return x - lp (x); }
    void reset() { z = 0.0f; }
};

struct DCBlock
{
    float x1 = 0, y1 = 0, R = 0.995f;
    void setSR (float sr) { R = 1.0f - (kTwoPi * 15.0f / sr); }
    float process (float x) { const float y = x - x1 + R * y1; x1 = x; y1 = y; return y; }
    void reset() { x1 = y1 = 0.0f; }
};

// Topology-preserving-transform state variable filter (Zavalishin) — modulation safe
struct SVF
{
    float g = 0, k = 1.414f, a1 = 0, a2 = 0, a3 = 0, ic1 = 0, ic2 = 0;
    void set (float hz, float q, float sr)
    {
        hz = clampf (hz, 8.0f, sr * 0.48f);
        g = std::tan (kPi * hz / sr); k = 1.0f / q;
        a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    inline void process (float v0, float& lp, float& bp, float& hp)
    {
        const float v3 = v0 - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1; ic2 = 2.0f * v2 - ic2;
        lp = v2; bp = v1; hp = v0 - k * v1 - v2;
    }
    float lp (float x) { float l, b, h; process (x, l, b, h); return l; }
    float hp (float x) { float l, b, h; process (x, l, b, h); return h; }
    void reset() { ic1 = ic2 = 0.0f; }
};

// RBJ biquad (used for the anti-alias mip levels)
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void lowpass (float hz, float q, float sr)
    {
        const float w = kTwoPi * hz / sr, cw = std::cos (w), al = std::sin (w) / (2.0f * q);
        const float a0 = 1.0f + al;
        b0 = (1.0f - cw) * 0.5f / a0; b1 = (1.0f - cw) / a0; b2 = b0;
        a1 = -2.0f * cw / a0; a2 = (1.0f - al) / a0;
    }
    inline float process (float x) { const float y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    void reset() { z1 = z2 = 0.0f; }
};

// tilt: tone < 0 darkens (LP), tone > 0 thins (HP); 0 = transparent
struct ToneTilt
{
    SVF lp, hp; float t = 0;
    void set (float tone, float sr)
    {
        t = tone;
        lp.set (tone < 0.0f ? 20000.0f * std::exp2 (tone * 5.0f) : 22000.0f, 0.707f, sr);
        hp.set (tone > 0.0f ? 20.0f * std::exp2 (tone * 6.5f) : 12.0f, 0.707f, sr);
    }
    inline float process (float x) { return hp.hp (lp.lp (x)); }
    void reset() { lp.reset(); hp.reset(); }
};

struct Smoothed // one-pole parameter smoother
{
    float cur = 0, target = 0, coef = 0.99f;
    void setTime (float ms, float rate) { coef = std::exp (-1.0f / std::max (1.0f, 0.001f * ms * rate)); }
    void snap (float v) { cur = target = v; }
    float next() { cur = target + coef * (cur - target); return cur; }
};

inline int nextPow2 (int v) { int p = 1; while (p < v) p <<= 1; return p; }

// Euclidean rhythm helper
inline bool euclid (int step, int pulses, int steps)
{
    if (steps <= 0 || pulses <= 0) return false;
    step %= steps;
    return ((step * pulses) % steps) < pulses;
}
} // namespace mus
