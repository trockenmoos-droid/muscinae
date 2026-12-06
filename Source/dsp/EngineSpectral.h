// MUSCINAE — SPECTRAL: phase-vocoder freeze / smear / shift / scramble / decay
#pragma once
#include "Context.h"
#include <juce_dsp/juce_dsp.h>

namespace mus
{
class SpectralEngine : public Engine
{
public:
    void prepare (float s) override
    {
        sr = s;
        order = s <= 50000.0f ? 11 : (s <= 100000.0f ? 12 : 13);
        N = 1 << order; hop = N / 4; bins = N / 2 + 1;
        fft = std::make_unique<juce::dsp::FFT> (order);
        win.resize ((size_t) N);
        for (int i = 0; i < N; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos (kTwoPi * (float) i / (float) N);
        work.assign ((size_t) (2 * N), 0.0f);
        mag.assign ((size_t) bins, 0.0f); freq.assign ((size_t) bins, 0.0f); phs.assign ((size_t) bins, 0.0f);
        nmag.assign ((size_t) bins, 0.0f); nfreq.assign ((size_t) bins, 0.0f); tmp.assign ((size_t) bins, 0.0f);
        for (auto& ch : chans)
        {
            ch.in.assign ((size_t) N, 0.0f); ch.out.assign ((size_t) N, 0.0f);
            for (auto* v : { &ch.prevPhase, &ch.synthPhase, &ch.sm, &ch.peak, &ch.frozenMag, &ch.frozenFreq, &ch.gain, &ch.gainT, &ch.wob })
                v->assign ((size_t) bins, 0.0f);
            std::fill (ch.gain.begin(), ch.gain.end(), 1.0f); std::fill (ch.gainT.begin(), ch.gainT.end(), 1.0f);
        }
        rng.seed (0x5BEC);
        reset();
    }

    void reset() override
    {
        for (auto& ch : chans)
        {
            std::fill (ch.in.begin(), ch.in.end(), 0.0f); std::fill (ch.out.begin(), ch.out.end(), 0.0f);
            for (auto* v : { &ch.prevPhase, &ch.synthPhase, &ch.sm, &ch.peak, &ch.frozenMag, &ch.frozenFreq, &ch.wob })
                std::fill (v->begin(), v->end(), 0.0f);
            std::fill (ch.gain.begin(), ch.gain.end(), 1.0f); std::fill (ch.gainT.begin(), ch.gainT.end(), 1.0f);
        }
        pos = 0; hopCount = 0; frzAmt = 0.0f; wasFrozen = false;
    }

    void process (const float* inL, const float* inR, float* outL, float* outR, int n, EngineContext& x) override
    {
        for (int i = 0; i < n; ++i)
        {
            chans[0].in[(size_t) pos] = inL[i]; chans[1].in[(size_t) pos] = inR[i];
            outL[i] += chans[0].out[(size_t) pos]; outR[i] += chans[1].out[(size_t) pos];
            chans[0].out[(size_t) pos] = 0.0f; chans[1].out[(size_t) pos] = 0.0f;
            pos = (pos + 1) & (N - 1);
            if (++hopCount >= hop) { hopCount = 0; frame (x); }
        }
    }

private:
    struct Chan
    {
        std::vector<float> in, out, prevPhase, synthPhase, sm, peak, frozenMag, frozenFreq, gain, gainT, wob;
    };

    static float princarg (float p) { return p - kTwoPi * std::floor ((p + kPi) / kTwoPi); }

    void frame (EngineContext& x)
    {
        const auto& c = x.c;
        const float hopSec = (float) hop / sr;
        const bool freezeNow = c.freeze;
        const bool latch = freezeNow && ! wasFrozen;
        wasFrozen = freezeNow;
        frzAmt += ((freezeNow ? 1.0f : 0.0f) - frzAmt) * 0.25f;

        const float smearT = c.d[S_SMEAR] > 0.001f ? expMap (c.d[S_SMEAR] * (0.4f + 0.6f * c.size), 0.02f, 6.0f) : 0.0f;
        const float smearCoef = smearT > 0.0f ? std::exp (-hopSec / smearT) : 0.0f;
        const float decT = expMap (c.d[S_DECAY], 0.03f, 14.0f);
        const float decCoef = c.d[S_DECAY] > 0.001f ? std::exp (-hopSec / decT) : 0.0f;
        const float ratio = clampf (semisToRatio (c.pitchSemis + c.d[S_SHIFT]), 0.25f, 4.0f);
        const bool identityShift = std::abs (ratio - 1.0f) < 1.0e-3f;
        const float scramble = clamp01 (c.d[S_SCRAMBLE] + c.chaos * 0.25f);
        const float gate = std::pow (1.0f - c.density, 4.0f) * 0.3f;
        const int blurR = (int) (c.d[S_BLUR] * 12.0f);
        const float morph = c.d[S_MORPH];
        const float gainRate = (0.5f + 12.0f * c.motion) * hopSec;     // how often bin gains move
        const float omegaScale = kTwoPi * (float) hop / (float) N;

        for (int chI = 0; chI < 2; ++chI)
        {
            auto& ch = chans[(size_t) chI];
            // analysis
            for (int i = 0; i < N; ++i) work[(size_t) i] = ch.in[(size_t) ((pos + i) & (N - 1))] * win[(size_t) i];
            std::fill (work.begin() + N, work.end(), 0.0f);
            fft->performRealOnlyForwardTransform (work.data(), true);
            float maxMag = 1.0e-9f;
            for (int k = 0; k < bins; ++k)
            {
                const float re = work[(size_t) (2 * k)], im = work[(size_t) (2 * k + 1)];
                const float m = std::sqrt (re * re + im * im);
                const float p = std::atan2 (im, re);
                const float omega = omegaScale * (float) k;
                const float dev = princarg (p - ch.prevPhase[(size_t) k] - omega);
                ch.prevPhase[(size_t) k] = p;
                phs[(size_t) k] = p; freq[(size_t) k] = omega + dev;
                // temporal smear + spectral decay
                ch.sm[(size_t) k] = smearCoef > 0.0f ? ch.sm[(size_t) k] * smearCoef + m * (1.0f - smearCoef) : m;
                float mm = ch.sm[(size_t) k];
                if (decCoef > 0.0f) { ch.peak[(size_t) k] = std::max (mm, ch.peak[(size_t) k] * decCoef); mm = std::max (mm, ch.peak[(size_t) k] * (0.4f + 0.6f * c.d[S_DECAY])); }
                else ch.peak[(size_t) k] = mm;
                mag[(size_t) k] = mm;
                maxMag = std::max (maxMag, mm);
            }
            if (latch) { ch.frozenMag = mag; ch.frozenFreq = freq; }

            // frozen spectrum stays alive: slow per-bin wobble + morph toward the live input
            if (frzAmt > 0.001f)
            {
                for (int k = 0; k < bins; ++k)
                {
                    if (rng.chance (gainRate * 0.5f)) ch.wob[(size_t) k] = rng.bi();
                    const float fm = ch.frozenMag[(size_t) k] * (1.0f + (0.15f + 0.6f * c.motion) * ch.wob[(size_t) k] * 0.5f);
                    const float target = lerpf (fm, mag[(size_t) k], morph);
                    mag[(size_t) k] = lerpf (mag[(size_t) k], target, frzAmt);
                    const float ff = ch.frozenFreq[(size_t) k] + rng.bi() * c.chaos * 0.3f;
                    freq[(size_t) k] = lerpf (freq[(size_t) k], morph > 0.5f ? freq[(size_t) k] : ff, frzAmt);
                }
                maxMag = 1.0e-9f; for (int k = 0; k < bins; ++k) maxMag = std::max (maxMag, mag[(size_t) k]);
            }

            // frequency blur (box filter across bins)
            if (blurR > 0)
            {
                float acc = 0; int cnt = 0;
                for (int k = 0; k < bins + blurR; ++k)
                {
                    if (k < bins) { acc += mag[(size_t) k]; ++cnt; }
                    const int o = k - 2 * blurR - 1;
                    if (o >= 0) { acc -= mag[(size_t) o]; --cnt; }
                    const int ctr = k - blurR;
                    if (ctr >= 0 && ctr < bins) tmp[(size_t) ctr] = acc / (float) std::max (1, cnt);
                }
                for (int k = 0; k < bins; ++k) mag[(size_t) k] = lerpf (mag[(size_t) k], tmp[(size_t) k], c.d[S_BLUR]);
            }

            // sparsity gate (DENSITY) and randomized bin modulation (SCRAMBLE)
            const float thr = maxMag * gate;
            for (int k = 0; k < bins; ++k)
            {
                float m = mag[(size_t) k];
                if (thr > 0.0f) { const float r = m / thr; m *= (r * r) / (1.0f + r * r); }
                if (scramble > 0.001f)
                {
                    if (rng.chance (gainRate)) ch.gainT[(size_t) k] = std::pow (rng.uni(), 1.5f) * 2.2f;
                    ch.gain[(size_t) k] += (ch.gainT[(size_t) k] - ch.gain[(size_t) k]) * 0.3f;
                    m *= lerpf (1.0f, ch.gain[(size_t) k], scramble);
                }
                mag[(size_t) k] = m;
            }
            if (scramble > 0.3f) // occasional neighbour swaps -> glassy shimmer
            {
                const int swaps = (int) ((scramble - 0.3f) * (float) bins * 0.02f);
                for (int s = 0; s < swaps; ++s)
                {
                    const int a = 2 + rng.range (bins - 12), b = std::clamp (a + rng.range (17) - 8, 1, bins - 2);
                    std::swap (mag[(size_t) a], mag[(size_t) b]);
                }
            }

            // spectral shift
            const bool lockPhase = identityShift && frzAmt < 0.001f;
            if (! identityShift)
            {
                std::fill (nmag.begin(), nmag.end(), 0.0f); std::fill (nfreq.begin(), nfreq.end(), 0.0f);
                for (int k = 0; k < bins; ++k)
                {
                    const int j = (int) std::lround ((float) k * ratio);
                    if (j <= 0 || j >= bins) continue;
                    if (mag[(size_t) k] > nmag[(size_t) j]) nfreq[(size_t) j] = freq[(size_t) k] * ratio;
                    nmag[(size_t) j] += mag[(size_t) k];
                }
            }
            const auto& M = identityShift ? mag : nmag;
            const auto& F = identityShift ? freq : nfreq;

            // synthesis
            for (int k = 0; k < bins; ++k)
            {
                float& sp = ch.synthPhase[(size_t) k];
                sp = lockPhase ? phs[(size_t) k] : princarg (sp + F[(size_t) k]);
                const float m = M[(size_t) k];
                work[(size_t) (2 * k)] = m * std::cos (sp);
                work[(size_t) (2 * k + 1)] = m * std::sin (sp);
            }
            for (int i = 2 * bins; i < 2 * N; ++i) work[(size_t) i] = 0.0f;
            fft->performRealOnlyInverseTransform (work.data());
            const float g = 1.0f / 1.5f;   // Hann^2 at 75% overlap sums to 1.5
            for (int i = 0; i < N; ++i)
                ch.out[(size_t) ((pos + i) & (N - 1))] += work[(size_t) i] * win[(size_t) i] * g;

            // visual: strongest partials
            if (chI == 0 && ++visDiv >= 2)
            {
                visDiv = 0;
                int best[3] = { 1, 1, 1 };
                for (int k = 2; k < bins / 2; ++k)
                {
                    const float m = M[(size_t) k];
                    if (m > M[(size_t) best[0]]) { best[2] = best[1]; best[1] = best[0]; best[0] = k; }
                    else if (m > M[(size_t) best[1]]) { best[2] = best[1]; best[1] = k; }
                    else if (m > M[(size_t) best[2]]) best[2] = k;
                }
                for (int b : best)
                {
                    const float hz = (float) b * sr / (float) N;
                    const float a = std::min (1.0f, M[(size_t) b] / (maxMag + 1.0e-9f));
                    x.vis.push ({ 0.02f + 0.3f * rng.uni(), 12.0f * std::log2 (std::max (20.0f, hz) / 523.25f), rng.bi() * c.space, 0.15f, a, 5 });
                }
            }
        }
        // stereo decorrelation of bin gains is driven by SPACE: copy L gains toward R when narrow
        const float sp = c.space;
        for (int k = 0; k < bins; ++k) chans[1].gainT[(size_t) k] = lerpf (chans[0].gainT[(size_t) k], chans[1].gainT[(size_t) k], sp);
    }

    float sr = 48000.0f;
    int order = 11, N = 2048, hop = 512, bins = 1025;
    std::unique_ptr<juce::dsp::FFT> fft;
    std::vector<float> win, work, mag, freq, phs, nmag, nfreq, tmp;
    std::array<Chan, 2> chans;
    int pos = 0, hopCount = 0, visDiv = 0;
    float frzAmt = 0.0f; bool wasFrozen = false;
    Rng rng;
};
} // namespace mus
