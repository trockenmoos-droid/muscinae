// MUSCINAE — PARTICLE, BLOOM, CASCADE (grain-based engines)
#pragma once
#include "Context.h"
#include "Grains.h"
#include "Effects.h"

namespace mus
{
// clamp a wanted delay into the region a grain can safely read
inline double safeDelay (const CaptureBuffer& cap, double want, float rate, int len, double windowLimit)
{
    const double span = (double) std::abs (rate) * len;
    const bool fr = cap.isFrozen();
    const double lo = fr ? (rate >= 0.0f ? span + 48.0 : 48.0) : minSafeDelay (rate, len);
    double avail = cap.available();
    if (windowLimit > 0.0) avail = std::min (avail, windowLimit);
    const double hi = rate >= 0.0f ? avail - 8.0 : avail - span - 8.0;
    if (hi < lo) return -1.0;
    return std::clamp (want, lo, hi);
}

inline float randomInterval (Rng& rng, int pitchMode, float amount)
{
    if (pitchMode == 0) return rng.bi() * 12.0f * amount;
    if (pitchMode == 2) { static const float o[] = { 12.0f, -12.0f, 12.0f, 24.0f, -12.0f }; return o[rng.range (amount > 0.6f ? 5 : 3)]; }
    // musical: weighted toward octaves & fifths, wider leaps appear as amount grows
    static const float iv[] = { 12.0f, -12.0f, 7.0f, -5.0f, 5.0f, 19.0f, -7.0f, 24.0f, 3.0f, 10.0f };
    const int n = 4 + (int) (amount * 6.0f);
    return iv[rng.range (std::min (n, 10))];
}

//==============================================================================
class ParticleEngine : public Engine
{
public:
    void prepare (float s) override { sr = s; rng.seed (0xA11CE); reset(); }
    void reset() override { pool.clear(); countdown = 0.0; subLeft = 0; subCountdown = 0.0; }

    void process (const float*, const float*, float* outL, float* outR, int n, EngineContext& x) override
    {
        const auto& c = x.c;
        const float sizeMs = expMap (c.size, 5.0f, 500.0f);
        const int len = std::max (32, (int) (sizeMs * 0.001f * sr));
        const bool clocked = c.d[P_CLOCKED] > 0.5f;
        float dens = expMap (c.density, 1.5f, 160.0f);
        dens = std::min (dens, 56.0f / (sizeMs * 0.001f));
        const float overlap = std::max (1.0f, dens * sizeMs * 0.001f);
        norm = 0.95f / std::sqrt (overlap);

        // slow scanning of the position — MOTION speeds it up
        scan += (float) n * (0.015f + 0.45f * c.motion * c.motion) / sr;
        if (scan > 1.0f) scan -= 1.0f;

        for (int i = 0; i < n; ++i)
        {
            if (clocked)
            {
                const auto st = tickAt (x.clk, i);
                if (st >= 0 && rng.chance (c.probability))
                {
                    subLeft = 1 + (int) (c.density * 5.0f + c.chaos * 2.0f * rng.uni());
                    subInterval = x.clk.samplesPerStep / subLeft;
                    subCountdown = 0.0;
                }
                if (subLeft > 0 && (subCountdown -= 1.0) <= 0.0)
                {
                    spawn (x, i, len, sizeMs);
                    --subLeft;
                    subCountdown += subInterval * (1.0 + 0.25 * c.chaos * rng.bi());
                }
            }
            else if ((countdown -= 1.0) <= 0.0)
            {
                if (rng.chance (0.35f + 0.65f * c.probability)) spawn (x, i, len, sizeMs);
                const float jitter = 0.15f + 0.8f * c.chaos;
                countdown += (double) (sr / dens) * std::max (0.05, 1.0 + jitter * rng.bi());
            }
        }
        pool.render (x.cap.mip(), outL, outR, n);
    }

private:
    void spawn (EngineContext& x, int offset, int len, float sizeMs)
    {
        const auto& c = x.c;
        float semis = c.pitchSemis;
        const float pr = clamp01 (c.d[P_PITCHRAND] + c.chaos * 0.35f);
        if (rng.chance (pr)) semis += randomInterval (rng, c.pitchMode, pr);
        semis += rng.bi() * (0.04f + 0.18f * c.motion);          // micro-detune keeps it organic
        const float ratio = clampf (semisToRatio (semis), 0.125f, 4.0f);
        const bool rev = rng.chance (clamp01 (c.d[P_REVERSE] + c.chaos * 0.12f));
        const float rate = rev ? -ratio : ratio;

        const float pos01 = clamp01 (c.d[P_POSITION] + c.position);
        const float spread = clamp01 (c.d[P_POSRAND] + c.chaos * 0.4f);
        double want; double windowLimit = 0.0;
        if (x.cap.isFrozen())
        {
            const double W = x.cap.frozenWindow (8.0);
            windowLimit = W;
            const float p = fracf (pos01 * 0.8f + scan * (0.2f + c.motion) + rng.bi() * spread * 0.5f);
            want = (double) p * W;
        }
        else
        {
            const float scanOff = c.motion * 0.35f * (0.5f + 0.5f * std::sin (kTwoPi * scan));
            want = ((double) pos01 * 2.5 + (double) (rng.uni() * spread) * 1.6 + scanOff) * sr;
        }
        const double d = safeDelay (x.cap, want, rate, len, windowLimit);
        if (d < 0.0) return;

        GrainSpec g;
        g.start = x.cap.head() - d;
        g.rate = rate; g.length = len; g.delay = offset;
        g.pan = rng.bi() * clamp01 (c.d[P_DISPERSE] + c.space * 0.45f);
        g.amp = norm * (0.8f + 0.2f * rng.uni());
        g.shape = c.d[P_ENVELOPE];
        if (pool.spawn (g, sr))
            x.vis.push ({ (float) (d / x.visSpan), semis, g.pan, sizeMs / 500.0f, g.amp, 0 });
    }

    GrainPool<128> pool; Rng rng;
    float sr = 48000.0f, norm = 1.0f, scan = 0.0f;
    double countdown = 0.0, subCountdown = 0.0, subInterval = 1000.0; int subLeft = 0;
};

//==============================================================================
class BloomEngine : public Engine
{
public:
    void prepare (float s) override { sr = s; rng.seed (0xB1005); fdn.prepare (s); reset(); }
    void reset() override { pool.clear(); fdn.reset(); countdown = 0.0; evolve = 0.0f; evolveTarget = 0.0f; }

    void process (const float*, const float*, float* outL, float* outR, int n, EngineContext& x) override
    {
        const auto& c = x.c;
        // density evolution: a wandering random walk, rate set by EVOLVE + MOTION
        const float evoRate = c.d[B_EVOLVE] * 0.6f + c.motion * 0.4f;
        if (rng.chance ((float) n / sr * (0.2f + 2.0f * evoRate))) evolveTarget = rng.bi();
        evolve += (evolveTarget - evolve) * std::min (1.0f, (float) n / sr * (0.15f + evoRate));

        const float lenMs = expMap (c.size, 80.0f, 1500.0f) * (1.0f + 0.25f * evolve * c.d[B_EVOLVE]);
        const int len = std::max (64, (int) (lenMs * 0.001f * sr));
        float dens = expMap (c.density, 0.8f, 40.0f) * std::exp (1.1f * evolve * c.d[B_EVOLVE]);
        dens = std::min (dens, 44.0f / (lenMs * 0.001f));
        const float overlap = std::max (1.0f, dens * lenMs * 0.001f);
        norm = 1.5f / std::sqrt (overlap);

        fdn.setParams (expMap (c.d[B_TAIL], 1.5f, 30.0f), 0.55f + 0.45f * c.space, c.d[B_TONE], 0.25f + 0.75f * c.motion);
        scan += (float) n * (0.01f + 0.12f * c.motion) / sr; if (scan > 1.0f) scan -= 1.0f;

        for (int i = 0; i < n; ++i)
            if ((countdown -= 1.0) <= 0.0)
            {
                spawn (x, i, len, lenMs);
                countdown += (double) (sr / dens) * std::max (0.1, 1.0 + 0.6 * rng.bi());
            }

        std::fill (cloudL, cloudL + n, 0.0f); std::fill (cloudR, cloudR + n, 0.0f);
        pool.render (x.cap.mip(), cloudL, cloudR, n);
        const float send = 0.6f, direct = 0.55f - 0.2f * c.space;
        for (int i = 0; i < n; ++i)
        {
            float rl, rr; fdn.process (cloudL[i] * send, cloudR[i] * send, rl, rr);
            outL[i] += cloudL[i] * direct + rl * 1.1f;
            outR[i] += cloudR[i] * direct + rr * 1.1f;
        }
    }

private:
    void spawn (EngineContext& x, int offset, int len, float lenMs)
    {
        const auto& c = x.c;
        static const float sets[7][5] = {
            { 0, 0, 0, 0, 0 }, { 0, 12, -12, 0, 12 }, { 0, 7, 12, 19, 0 }, { 0, 5, 7, 12, 0 },
            { 0, 3, 7, 10, 12 }, { 0, 4, 7, 11, 12 }, { 0, 2, -1, 5, 0.5f } };
        const int h = std::clamp ((int) c.d[B_HARMONY], 0, 6);
        float semis = c.pitchSemis + sets[h][rng.range (5)];
        semis += rng.gauss() * (c.d[B_DIFFUSE] * 0.3f + c.chaos * 0.25f);
        const float ratio = clampf (semisToRatio (semis), 0.125f, 4.0f);
        const bool rev = rng.chance (0.15f + 0.3f * c.chaos);
        const float rate = rev ? -ratio : ratio;

        const float depth = clamp01 (c.d[B_DEPTH] + c.position);
        double want, windowLimit = 0.0;
        if (x.cap.isFrozen())
        {
            const double W = x.cap.frozenWindow (10.0); windowLimit = W;
            want = (double) fracf (scan + rng.bi() * (0.1f + 0.4f * depth)) * W;
        }
        else
            want = (0.05 + std::pow ((double) rng.uni(), 0.7) * (0.1 + depth * 7.5)) * sr;
        const double d = safeDelay (x.cap, want, rate, len, windowLimit);
        if (d < 0.0) return;

        GrainSpec g;
        g.start = x.cap.head() - d; g.rate = rate; g.length = len; g.delay = offset;
        g.pan = rng.bi() * (0.25f + 0.75f * c.space);
        g.amp = norm * (0.6f + 0.4f * rng.uni());
        g.shape = 0.1f + 0.15f * rng.uni();
        g.tiltHz = expMap (1.0f - c.d[B_TONE], 1400.0f, 19000.0f);
        if (pool.spawn (g, sr))
            x.vis.push ({ (float) (d / x.visSpan), semis, g.pan, lenMs / 1500.0f, g.amp, 6 });
    }

    GrainPool<128> pool; FDNReverb fdn; Rng rng;
    float sr = 48000.0f, norm = 1.0f, evolve = 0.0f, evolveTarget = 0.0f, scan = 0.0f;
    double countdown = 0.0;
    float cloudL[64] {}, cloudR[64] {};
};

//==============================================================================
// CASCADE: up to 16 rhythmic granular taps over its own feedback memory
class CascadeEngine : public Engine
{
public:
    void prepare (float s) override
    {
        sr = s; rng.seed (0xCA5CADE);
        buf.prepare (s, 12.0);
        for (int ch = 0; ch < 2; ++ch) { fbLP[ch].set (9000.0f, 0.6f, s); fbHP[ch].set (60.0f, 0.6f, s); dc[ch].setSR (s); }
        reset();
    }
    void reset() override
    {
        pool.clear(); buf.clear();
        for (auto& r : fbRing) for (auto& v : r) v = 0.0f;
        fbW = 0; for (auto& c : cd) c = 0.0f; seed = -1; freezeGain = 1.0f; frozen = false;
        for (auto& f : fbLP) f.reset();
        for (auto& f : fbHP) f.reset();
    }

    void process (const float* inL, const float* inR, float* outL, float* outR, int n, EngineContext& x) override
    {
        const auto& c = x.c;
        if (seed != c.patternSeed) regenerate (c.patternSeed);
        const int taps = std::clamp ((int) c.d[C_TAPS], 1, 16);
        const int spacing = std::clamp ((int) c.d[C_SPACING], 0, 5);
        const double step = x.clk.samplesPerStep;
        const float grainMs = expMap (c.size, 20.0f, 400.0f);
        const int len = std::max (64, (int) (grainMs * 0.001f * sr));
        const float overlap = lerpf (0.55f, 3.0f, c.density);
        const double interval = len / overlap;
        const float fb = c.d[C_FEEDBACK], pp = c.d[C_PINGPONG];
        const float jitter = clamp01 (c.d[C_JITTER] + c.chaos * 0.3f);

        // tap offsets (in steps)
        float acc = 0.0f;
        for (int t = 0; t < 16; ++t)
        {
            switch (spacing)
            {
                case 0: off[t] = (float) (t + 1); break;
                case 1: off[t] = 1.5f * (float) (t + 1); break;
                case 2: acc += 1.7f * std::pow (0.84f, (float) t); off[t] = acc; break;           // accelerating
                case 3: acc += 0.45f * std::pow (1.17f, (float) t); off[t] = acc; break;          // decelerating
                case 4: off[t] = 0.5f * (float) euclidPos[t]; break;                              // euclidean
                default: off[t] = (float) (t + 1) + randOff[t]; break;                            // random
            }
        }
        float gsum = 0.0f;
        for (int t = 0; t < taps; ++t) { tapGain[t] = std::pow (0.84f, (float) t); gsum += tapGain[t] * tapGain[t]; }
        const float norm = 0.85f / std::sqrt (std::max (1.0f, gsum * overlap * 0.5f));

        // write input + feedback into the cascade memory (freeze stops writing)
        const float rampInc = 1.0f / (0.02f * sr);
        for (int i = 0; i < n; ++i)
        {
            const int r = (fbW - 32 + i) & 63;
            const float fl = fbRing[0][(size_t) r], fr = fbRing[1][(size_t) r];
            const float wl = inL[i] + fb * (fl * (1.0f - pp) + fr * pp);
            const float wr = inR[i] + fb * (fr * (1.0f - pp) + fl * pp);
            if (c.freeze)
            {
                if (! frozen) { freezeGain -= rampInc; if (freezeGain <= 0.0f) { freezeGain = 0.0f; frozen = true; buf.write (0, 0); } else buf.write (wl * freezeGain, wr * freezeGain); }
            }
            else
            {
                frozen = false; freezeGain = std::min (1.0f, freezeGain + rampInc);
                buf.write (wl * freezeGain, wr * freezeGain);
            }
        }
        const double headAtEnd = (double) buf.head();

        // schedule grains for every tap
        for (int i = 0; i < n; ++i)
            for (int t = 0; t < taps; ++t)
                if ((cd[t] -= 1.0f) <= 0.0f)
                {
                    cd[t] += (float) interval * (1.0f + 0.3f * jitter * rng.bi());
                    spawn (x, t, i, len, step, headAtEnd - (frozen ? 0 : (n - i)), norm, jitter, pp);
                }

        pool.render (buf, outL, outR, n);

        // feedback path: band-limit + saturate, stored for the next block
        for (int i = 0; i < n; ++i)
        {
            const int w = (fbW + i) & 63;
            fbRing[0][(size_t) w] = softClip (fbLP[0].lp (fbHP[0].hp (dc[0].process (outL[i]))));
            fbRing[1][(size_t) w] = softClip (fbLP[1].lp (fbHP[1].hp (dc[1].process (outR[i]))));
        }
        fbW = (fbW + n) & 63;
    }

private:
    void regenerate (int s)
    {
        seed = s; Rng r; r.seed ((uint64_t) s * 7717u + 3u);
        for (int t = 0; t < 16; ++t) randOff[t] = r.bi() * 0.5f;
        for (int t = 0; t < 16; ++t) randPitch[t] = t; // filled below
        static const float scale[] = { 0, 2, 3, 5, 7, 10, 12, 14, 15, 17, 19, 22, 24, -5, -12, 7 };
        for (int t = 0; t < 16; ++t) randPitch[t] = scale[r.range (16)];
        int k = 0;
        for (int i = 0; i < 64 && k < 16; ++i) if (euclid (i, 5, 8)) euclidPos[k++] = i + 1;
    }

    float tapPitch (int t, int mode) const
    {
        static const float rising[] = { 0, 2, 4, 7, 9, 12, 14, 16, 19, 21, 24, 24, 24, 24, 24, 24 };
        switch (mode)
        {
            case 1: return rising[t];
            case 2: { static const float falling[] = { 0, -2, -5, -7, -9, -12, -14, -17, -19, -21, -24, -24, -24, -24, -24, -24 }; return falling[t]; }
            case 3: return (t % 4 == 1) ? 12.0f : (t % 4 == 3 ? -12.0f : 0.0f);
            case 4: { static const float fifths[] = { 0, 7, 12, 19, -5, 7, 0, 19, 12, -5, 24, 7, 0, 19, 12, 7 }; return fifths[t]; }
            case 5: return randPitch[t];
            default: return 0.0f;
        }
    }

    void spawn (EngineContext& x, int t, int offset, int len, double step, double headNow, float norm, float jitter, float pp)
    {
        const auto& c = x.c;
        const float semis = c.pitchSemis + tapPitch (t, std::clamp ((int) c.d[C_TAPPITCH], 0, 5)) + rng.bi() * 0.06f * (1.0f + c.motion);
        const float ratio = clampf (semisToRatio (semis), 0.125f, 4.0f);
        const bool rev = rng.chance (c.chaos * 0.2f);
        const float rate = rev ? -ratio : ratio;
        double d = off[t] * step + (double) (jitter * rng.bi() * 0.25f) * step;
        const double span = std::abs (rate) * len;
        const double avail = buf.available();
        if (frozen)
        {
            // keep the frozen cascade alive: grains wander around their tap positions
            d += (double) (rng.bi() * (0.2f + c.motion) * 0.5f) * step + c.position * avail * 0.5;
            const double lo = rate >= 0 ? span + 48.0 : 48.0;
            d = std::clamp (d, lo, std::max (lo, avail - span - 8.0));
        }
        else
        {
            d += (double) c.position * step * 2.0;
            const double lo = minSafeDelay (rate, len);
            if (d < lo) d = lo;
            if (d + (rate < 0 ? span : 0.0) > avail - 8.0) return;
        }
        GrainSpec g;
        g.start = headNow - d; g.rate = rate; g.length = len; g.delay = offset;
        g.pan = clampf (((t & 1) ? 1.0f : -1.0f) * pp * 0.9f + rng.bi() * c.space * 0.4f, -1.0f, 1.0f);
        g.amp = norm * tapGain[t];
        g.shape = 0.15f + 0.6f * c.chaos * rng.uni();
        if (pool.spawn (g, sr))
            x.vis.push ({ (float) (d / x.visSpan), semis, g.pan, (float) len / (0.4f * sr), g.amp, 4 });
    }

    MipBuffer buf; GrainPool<192> pool; Rng rng;
    float sr = 48000.0f;
    float fbRing[2][64] {}; int fbW = 0;
    float cd[16] {}, off[16] {}, tapGain[16] {}, randOff[16] {}, randPitch[16] {};
    int euclidPos[16] {}; int seed = -1;
    SVF fbLP[2], fbHP[2]; DCBlock dc[2];
    float freezeGain = 1.0f; bool frozen = false;
};
} // namespace mus
