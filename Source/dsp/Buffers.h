// MUSCINAE — circular audio memories
#pragma once
#include "Util.h"

namespace mus
{
// Stereo circular buffer addressed by absolute (monotonic) sample positions.
// Keeps three "mip" levels: raw, low-passed at ~0.21 sr and ~0.105 sr, so that
// heads reading faster than 1x can pick a band-limited copy -> far less aliasing.
class MipBuffer
{
public:
    static constexpr int kLevels = 3;

    void prepare (double sampleRate, double seconds)
    {
        sr = (float) sampleRate;
        size = nextPow2 ((int) (sampleRate * seconds) + 8);
        mask = size - 1;
        for (auto& lv : data) for (auto& ch : lv) ch.assign ((size_t) size, 0.0f);
        for (int c = 0; c < 2; ++c)
        {
            for (int s = 0; s < 2; ++s)
            {
                const float q = s == 0 ? 0.5412f : 1.3066f; // 4th-order Butterworth
                lp1[c][s].lowpass (0.21f * sr, q, sr);
                lp2[c][s].lowpass (0.105f * sr, q, sr);
            }
        }
        clear();
    }

    void clear()
    {
        for (auto& lv : data) for (auto& ch : lv) std::fill (ch.begin(), ch.end(), 0.0f);
        for (auto& c : lp1) for (auto& b : c) b.reset();
        for (auto& c : lp2) for (auto& b : c) b.reset();
        written = 0;
    }

    inline void write (float l, float r)
    {
        const int i = (int) (written & (int64_t) mask);
        data[0][0][(size_t) i] = l; data[0][1][(size_t) i] = r;
        data[1][0][(size_t) i] = lp1[0][1].process (lp1[0][0].process (l));
        data[1][1][(size_t) i] = lp1[1][1].process (lp1[1][0].process (r));
        data[2][0][(size_t) i] = lp2[0][1].process (lp2[0][0].process (l));
        data[2][1][(size_t) i] = lp2[1][1].process (lp2[1][0].process (r));
        ++written;
    }

    static inline int levelForRate (float absRate) { return absRate <= 1.15f ? 0 : (absRate <= 2.2f ? 1 : 2); }

    inline void read (int level, double pos, float& l, float& r) const
    {
        const double fl = std::floor (pos);
        const float t = (float) (pos - fl);
        const int64_t i = (int64_t) fl;
        const auto& L = data[(size_t) level][0];
        const auto& R = data[(size_t) level][1];
        const int i0 = (int) ((i - 1) & mask), i1 = (int) (i & mask), i2 = (int) ((i + 1) & mask), i3 = (int) ((i + 2) & mask);
        l = hermite (L[(size_t) i0], L[(size_t) i1], L[(size_t) i2], L[(size_t) i3], t);
        r = hermite (R[(size_t) i0], R[(size_t) i1], R[(size_t) i2], R[(size_t) i3], t);
    }

    int64_t head() const { return written; }               // next position to be written
    int capacity() const { return size; }
    double available() const { return (double) std::min<int64_t> (written, (int64_t) size - 16); }

    // peak of the most recent n samples at level 0 (for visual overview)
    float sampleAbs (int64_t pos) const
    {
        const int i = (int) (pos & (int64_t) mask);
        return std::max (std::abs (data[0][0][(size_t) i]), std::abs (data[0][1][(size_t) i]));
    }

private:
    float sr = 48000.0f;
    int size = 1, mask = 0;
    int64_t written = 0;
    std::array<std::array<std::vector<float>, 2>, kLevels> data;
    Biquad lp1[2][2], lp2[2][2];
};

// The shared "memory" of incoming audio. Handles FREEZE: writing fades out over
// ~20 ms and stops, so the frozen material ends in silence (no clicks when the
// stream resumes). While frozen the head stays at the anchor and engines roam
// inside the frozen window instead of looping a static buffer.
class CaptureBuffer
{
public:
    void prepare (double sampleRate, double seconds)
    {
        sr = (float) sampleRate;
        buf.prepare (sampleRate, seconds);
        rampInc = 1.0f / (0.02f * sr);
        gain = 1.0f; frozen = false; wantFrozen = false;
    }
    void clear() { buf.clear(); gain = 1.0f; frozen = false; }

    void setFreeze (bool f) { wantFrozen = f; }

    inline void write (float l, float r)
    {
        if (wantFrozen)
        {
            if (frozen) return;
            gain -= rampInc;
            if (gain <= 0.0f) { gain = 0.0f; buf.write (0.0f, 0.0f); frozen = true; return; }
        }
        else
        {
            frozen = false;
            if (gain < 1.0f) gain = std::min (1.0f, gain + rampInc);
        }
        buf.write (l * gain, r * gain);
    }

    bool isFrozen() const { return frozen; }
    bool freezeRequested() const { return wantFrozen; }
    double head() const { return (double) buf.head(); }
    double available() const { return buf.available(); }
    // length (samples) of material engines may roam over when frozen
    double frozenWindow (double maxSeconds) const { return std::max (256.0, std::min (available() - 64.0, (double) (maxSeconds * sr))); }
    const MipBuffer& mip() const { return buf; }
    float sampleRate() const { return sr; }

private:
    MipBuffer buf;
    float sr = 48000.0f, gain = 1.0f, rampInc = 0.001f;
    bool frozen = false, wantFrozen = false;
};

// Simple stereo delay line with fractional read (linear) — for reverbs & shifters
struct DelayLine
{
    std::vector<float> d; int mask = 0; int w = 0;
    void prepare (int maxSamples) { const int n = nextPow2 (maxSamples + 4); d.assign ((size_t) n, 0.0f); mask = n - 1; w = 0; }
    void reset() { std::fill (d.begin(), d.end(), 0.0f); w = 0; }
    inline void push (float x) { d[(size_t) w] = x; w = (w + 1) & mask; }
    inline float tap (int delay) const { return d[(size_t) ((w - 1 - delay) & mask)]; }
    inline float tapf (float delay) const
    {
        const int di = (int) delay; const float t = delay - (float) di;
        const float a = d[(size_t) ((w - 1 - di) & mask)], b = d[(size_t) ((w - 2 - di) & mask)];
        return a + (b - a) * t;
    }
    inline float taph (float delay) const
    {
        const int di = (int) delay; const float t = delay - (float) di;
        return hermite (d[(size_t) ((w - di) & mask)], d[(size_t) ((w - 1 - di) & mask)],
                        d[(size_t) ((w - 2 - di) & mask)], d[(size_t) ((w - 3 - di) & mask)], t);
    }
};
} // namespace mus
