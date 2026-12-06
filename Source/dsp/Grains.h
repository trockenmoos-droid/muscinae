// MUSCINAE — grain voices
#pragma once
#include "Buffers.h"

namespace mus
{
// Five envelope families, morphable: Gauss -> Hann -> Tukey -> Percussive -> Swell
class WindowTables
{
public:
    static constexpr int N = 1024, kShapes = 5;
    static const WindowTables& get() { static WindowTables w; return w; }

    // shape in [0,1], phase in [0,1]
    inline float eval (float shape, float phase) const
    {
        const float f = clamp01 (shape) * (kShapes - 1);
        const int s0 = std::min ((int) f, kShapes - 2);
        const float st = f - (float) s0;
        const float p = clamp01 (phase) * (N - 1);
        const int i = std::min ((int) p, N - 2);
        const float t = p - (float) i;
        const float a = t0[(size_t) s0][(size_t) i] + (t0[(size_t) s0][(size_t) i + 1] - t0[(size_t) s0][(size_t) i]) * t;
        const float b = t0[(size_t) s0 + 1][(size_t) i] + (t0[(size_t) s0 + 1][(size_t) i + 1] - t0[(size_t) s0 + 1][(size_t) i]) * t;
        return a + (b - a) * st;
    }

private:
    WindowTables()
    {
        for (int i = 0; i < N; ++i)
        {
            const float x = (float) i / (float) (N - 1);
            const float g = std::exp (-0.5f * std::pow ((x - 0.5f) / 0.16f, 2.0f));
            const float g0 = std::exp (-0.5f * std::pow (0.5f / 0.16f, 2.0f));
            t0[0][(size_t) i] = std::max (0.0f, (g - g0) / (1.0f - g0));
            t0[1][(size_t) i] = 0.5f - 0.5f * std::cos (kTwoPi * x);
            const float a = 0.22f;
            t0[2][(size_t) i] = x < a ? 0.5f - 0.5f * std::cos (kPi * x / a)
                              : (x > 1.0f - a ? 0.5f - 0.5f * std::cos (kPi * (1.0f - x) / a) : 1.0f);
            const float att = 0.025f;
            const float perc = x < att ? std::sin (0.5f * kPi * x / att) : std::exp (-5.0f * (x - att) / (1.0f - att));
            const float tail = x > 0.94f ? 0.5f + 0.5f * std::cos (kPi * (x - 0.94f) / 0.06f) : 1.0f;
            t0[3][(size_t) i] = perc * tail;
        }
        for (int i = 0; i < N; ++i) t0[4][(size_t) i] = t0[3][(size_t) (N - 1 - i)];
    }
    std::array<std::array<float, N>, kShapes> t0 {};
};

struct GrainSpec
{
    double start = 0;     // absolute buffer position where reading begins
    float rate = 1.0f;    // signed playback rate (negative = reverse)
    int length = 1000;    // output samples
    int delay = 0;        // start offset inside the current block
    float pan = 0.0f, amp = 1.0f, shape = 0.25f;
    float tiltHz = 0.0f;  // optional per-grain low-pass (0 = off)
};

struct Grain
{
    bool active = false;
    double pos = 0; float rate = 1; int len = 1, age = 0, delay = 0, level = 0;
    float gl = 1, gr = 1, shape = 0.25f, invLen = 1;
    float lpA = 0, lpL = 0, lpR = 0;
};

template <int MaxGrains>
class GrainPool
{
public:
    bool spawn (const GrainSpec& s, float sampleRate)
    {
        for (auto& g : grains)
        {
            if (g.active) continue;
            g.active = true; g.pos = s.start; g.rate = s.rate; g.len = std::max (16, s.length);
            g.invLen = 1.0f / (float) g.len; g.age = 0; g.delay = std::max (0, s.delay);
            g.level = MipBuffer::levelForRate (std::abs (s.rate)); g.shape = s.shape;
            float l, r; panGains (s.pan, l, r); g.gl = l * s.amp; g.gr = r * s.amp;
            g.lpA = s.tiltHz > 0.0f ? std::exp (-kTwoPi * s.tiltHz / sampleRate) : 0.0f;
            g.lpL = g.lpR = 0.0f;
            ++count;
            return true;
        }
        return false;
    }

    void render (const MipBuffer& src, float* outL, float* outR, int n)
    {
        const auto& w = WindowTables::get();
        for (auto& g : grains)
        {
            if (! g.active) continue;
            int i = 0;
            if (g.delay > 0) { const int skip = std::min (g.delay, n); g.delay -= skip; i = skip; }
            for (; i < n; ++i)
            {
                const float env = w.eval (g.shape, (float) g.age * g.invLen);
                float l, r; src.read (g.level, g.pos, l, r);
                if (g.lpA > 0.0f) { g.lpL = l + g.lpA * (g.lpL - l); g.lpR = r + g.lpA * (g.lpR - r); l = g.lpL; r = g.lpR; }
                outL[i] += l * env * g.gl;
                outR[i] += r * env * g.gr;
                g.pos += g.rate;
                if (++g.age >= g.len) { g.active = false; --count; break; }
            }
        }
    }

    void clear() { for (auto& g : grains) g.active = false; count = 0; }
    int active() const { return count; }
    static constexpr int capacity() { return MaxGrains; }

private:
    std::array<Grain, (size_t) MaxGrains> grains {};
    int count = 0;
};

// Given grain span (in source samples) and rate, compute a safe delay behind the head
// so a forward/reverse grain never overtakes the write head.
inline double minSafeDelay (float rate, int length)
{
    // reverse grains read backwards from their start, so they only need a small margin
    return rate >= 0.0f ? std::max (0.0, (double) (rate - 1.0f) * length) + 48.0 : 48.0;
}
} // namespace mus
