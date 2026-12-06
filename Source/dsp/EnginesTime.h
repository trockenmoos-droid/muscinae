// MUSCINAE — FRAGMENTS, HALO, MEMORY, CHAOS
#pragma once
#include "Context.h"
#include "Effects.h"
#include "LoopVoice.h"

namespace mus
{
//==============================================================================
// FRAGMENTS: a 16-step probabilistic slice sequencer over the live stream
class FragmentsEngine : public Engine
{
public:
    enum Action { Live, Repeat, Skip, Shuffle, Reverse, Ratchet };

    void prepare (float s) override { sr = s; rng.seed (0xF4A6); player.prepare (s); reset(); }
    void reset() override { player.reset(); seed = -1; lastAction = -1; holdStart = 0; streaming = false; wasFrozen = false; lastStep = 0; }

    void process (const float*, const float*, float* outL, float* outR, int n, EngineContext& x) override
    {
        if (seed != x.c.patternSeed) regenerate (x.c.patternSeed);
        const bool fr = x.cap.isFrozen();
        if (fr && ! wasFrozen && streaming) { streaming = false; onStep (lastStep + 1, x); } // never stream past the freeze anchor
        wasFrozen = fr;
        for (int i = 0; i < n; ++i)
        {
            const auto st = tickAt (x.clk, i);
            if (st >= 0) { lastStep = st; onStep (st, x); }
            float l = 0, r = 0; player.process (x.cap.mip(), l, r);
            outL[i] += l; outR[i] += r;
        }
    }

private:
    void regenerate (int s)
    {
        seed = s; Rng r; r.seed ((uint64_t) s * 104729u + 17u);
        for (auto& st : pat) for (auto& v : st) v = r.uni();
    }

    void onStep (int64_t step, EngineContext& x)
    {
        const auto& c = x.c;
        const int k = (int) (step & 15);
        if (k == 0 && rng.chance (c.chaos * 0.6f))            // the pattern slowly mutates
            for (auto& v : pat[(size_t) rng.range (16)]) v = rng.uni();
        const auto& p = pat[(size_t) k];

        const double stepLen = x.clk.samplesPerStep;
        const double head = x.cap.head();
        const bool frozen = x.cap.isFrozen();
        const double avail = frozen ? x.cap.frozenWindow (8.0) : x.cap.available();
        static const float mul[] = { 0.125f, 0.25f, 0.3333f, 0.5f, 0.6667f, 1.0f };
        const double sliceLen = std::max (256.0, stepLen * mul[std::clamp ((int) (c.size * 6.0f), 0, 5)]);
        const float ratio = clampf (semisToRatio (c.pitchSemis), 0.25f, 4.0f);

        SliceSpec s;
        s.duration = stepLen; s.gate = c.d[F_GATE]; s.rate = ratio;
        s.pan = rng.bi() * c.space * 0.8f;

        int action = Live;
        const float act = clamp01 (c.density * 1.15f) * c.probability;
        if (p[0] < act)
        {
            const float w[5] = { c.d[F_REPEAT], c.d[F_SKIP], clamp01 (c.d[F_SHUFFLE] + c.chaos * 0.3f),
                                 clamp01 (c.d[F_REVERSE] + c.chaos * 0.15f), c.d[F_RATCHET] };
            float sum = 0; for (float v : w) sum += v;
            if (sum < 0.001f) action = Repeat;
            else
            {
                float pick = p[1] * sum; action = Repeat;
                for (int a = 0; a < 5; ++a) { if (pick < w[a]) { action = a + 1; break; } pick -= w[a]; }
            }
        }

        const double jit = (double) (rng.bi() * c.motion * 0.2f) * stepLen;
        const double oldest = head - avail + 16.0;
        switch (action)
        {
            case Repeat:
                if (! (lastAction == Repeat && p[2] < 0.55f))
                    holdStart = frozen ? oldest + (double) rng.uni() * std::max (0.0, avail - sliceLen - 32.0) : head - sliceLen - 32.0;
                s.segStart = holdStart; s.loopLen = sliceLen;
                break;
            case Skip: s.silent = true; s.segStart = head; s.loopLen = sliceLen; break;
            case Shuffle:
            {
                const int back = 1 + (int) (p[2] * (1.0f + c.chaos * 15.0f));
                s.segStart = head - back * stepLen - sliceLen + jit; s.loopLen = sliceLen;
                if (frozen) s.segStart = oldest + std::fmod ((double) back * stepLen, std::max (1.0, avail - sliceLen - 32.0));
                break;
            }
            case Reverse: s.segStart = head - sliceLen - 32.0; s.loopLen = sliceLen; s.reverse = true;
                if (frozen) s.segStart = oldest + (double) rng.uni() * std::max (0.0, avail - sliceLen - 32.0);
                break;
            case Ratchet:
            {
                static const float divs[] = { 2, 3, 4, 6 };
                const float dv = divs[std::clamp ((int) (p[3] * 4.0f), 0, 3)];
                s.loopLen = std::max (256.0, stepLen / dv); s.segStart = head - s.loopLen * ratio - 32.0;
                if (frozen) s.segStart = oldest + (double) rng.uni() * std::max (0.0, avail - s.loopLen - 32.0);
                break;
            }
            default: // Live
                if (streaming && ! frozen) return;   // keep streaming, no needless crossfade
                s.rate = 1.0f; s.gate = 1.0f; s.pan = 0.0f;
                if (frozen) { s.segStart = oldest + std::fmod ((double) step * stepLen, std::max (1.0, avail - stepLen - 32.0)); s.loopLen = stepLen; }
                else { s.segStart = head - 64.0; s.loopLen = 1.0e12; s.duration = 1.0e12; }
                break;
        }
        if (action != Live && action != Skip && s.segStart < oldest) { s.segStart = oldest; }
        player.trigger (s);
        streaming = (action == Live && ! frozen);
        lastAction = action;
        x.vis.push ({ (float) ((head - s.segStart) / x.visSpan), action == Live ? 0.0f : c.pitchSemis, s.pan,
                      (float) (s.loopLen > 1.0e9 ? 0.3 : s.loopLen / std::max (1.0, stepLen)), action == Skip ? 0.0f : 0.8f, 1 });
    }

    SlicePlayer player; Rng rng;
    float sr = 48000.0f;
    std::array<std::array<float, 4>, 16> pat {};
    int seed = -1, lastAction = -1; double holdStart = 0;
    bool streaming = false, wasFrozen = false; int64_t lastStep = 0;
};

//==============================================================================
// HALO: diffuse, pitch-shifted repetitions in a feedback loop
class HaloEngine : public Engine
{
public:
    void prepare (float s) override
    {
        sr = s; rng.seed (0x4A10);
        for (auto& d : dl) d.prepare ((int) (2.8f * s));
        for (auto& sh : shifters) sh.prepare (s);
        diff.prepare (s); loopDiff.prepare (s);
        for (auto& d : dc) d.setSR (s);
        reset();
    }
    void reset() override
    {
        for (auto& d : dl) d.reset();
        for (auto& sh : shifters) sh.reset();
        diff.reset(); loopDiff.reset();
        for (auto& f : damp) f.reset();
        for (auto& d : dc) d.reset();
        delayS.snap (0.3f * sr); frz = 0.0f; modPh = 0.0f; fbL = fbR = 0.0f;
        for (auto& d : detune) d = 0.0f;
        for (auto& d : detuneT) d = 0.0f;
        visCount = 0;
    }

    void process (const float* inL, const float* inR, float* outL, float* outR, int n, EngineContext& x) override
    {
        const auto& c = x.c;
        static const float sets[8][4] = {
            { 12, 0, 0, 0 }, { -12, 0, 0, 0 }, { 12, -12, 0, 0 }, { 7, 0, 0, 0 },
            { 5, 0, 0, 0 }, { 7, 12, 0, 0 }, { 5, 7, -5, 0 }, { 12, 7, 19, -12 } };
        static const int counts[8] = { 1, 1, 2, 1, 1, 2, 3, 4 };
        const int vs = std::clamp ((int) c.d[H_VOICES], 0, 7);
        const int nv = counts[vs];

        static const float divQ[] = { 0.25f, 0.3333f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f, 3.0f, 4.0f };
        const float q = divQ[std::clamp ((int) (c.size * 9.0f), 0, 8)];
        delayS.target = clampf ((float) (q * x.clk.samplesPerBeat), 0.02f * sr, 2.5f * sr);
        delayS.setTime (280.0f, sr);

        const float fbAmt = c.d[H_FEEDBACK];
        const float shimmer = c.d[H_SHIMMER];
        const float diffAmt = clamp01 (c.d[H_DIFFUSION] + c.density * 0.25f);
        const float cutoff = expMap (1.0f - c.d[H_DAMPING], 1200.0f, 18000.0f);
        damp[0].set (cutoff, 0.6f, sr); damp[1].set (cutoff, 0.6f, sr);
        modPh += (float) n * (0.07f + 0.6f * c.motion) / sr; if (modPh > 1.0f) modPh -= 1.0f;
        const float win = expMap (c.d[H_WINDOW], 20.0f, 160.0f) * 0.001f * sr * (1.0f + 0.3f * c.motion * std::sin (kTwoPi * modPh));
        if (rng.chance ((float) n / sr * (0.5f + 3.0f * c.chaos)))
            detuneT[rng.range (4)] = rng.bi() * c.chaos * 0.45f;
        float ratio[4];
        for (int v = 0; v < 4; ++v)
        {
            detune[v] += (detuneT[v] - detune[v]) * 0.02f;
            ratio[v] = clampf (semisToRatio (sets[vs][v] + c.pitchSemis + detune[v]), 0.125f, 4.0f);
        }
        const float vnorm = 1.0f / std::sqrt ((float) nv);
        const float frzTarget = c.freeze ? 1.0f : 0.0f;
        const float extraTap = c.density * 0.45f;

        for (int i = 0; i < n; ++i)
        {
            frz += (frzTarget - frz) * (12.0f / sr);
            const float d = delayS.next();
            float tl = dl[0].taph (d), tr = dl[1].taph (d);
            if (extraTap > 0.001f) { tl += dl[0].tapf (d * 0.75f) * extraTap; tr += dl[1].tapf (d * 0.75f) * extraTap; }

            float sl = 0, sr_ = 0;
            for (int v = 0; v < nv; ++v)
            {
                float a, b; shifters[v].process (tl, tr, ratio[v], win, a, b);
                const float bal = ((v & 1) ? -1.0f : 1.0f) * c.space * 0.7f;
                sl += a * (1.0f - std::max (0.0f, bal)); sr_ += b * (1.0f + std::min (0.0f, bal));
            }
            sl *= vnorm; sr_ *= vnorm;
            float yl = tl * (1.0f - shimmer) + sl * shimmer;
            float yr = tr * (1.0f - shimmer) + sr_ * shimmer;
            diff.process (yl, yr, diffAmt);
            yl = damp[0].lp (yl); yr = damp[1].lp (yr);

            // loop: normal = saturated feedback of the halo; frozen = lossless diffused hold
            float hl = tl, hr = tr; loopDiff.process (hl, hr, 0.45f);
            const float ll = lerpf (softClip (yl * fbAmt), hl * 0.9995f, frz);
            const float lr = lerpf (softClip (yr * fbAmt), hr * 0.9995f, frz);
            const float inG = 1.0f - frz;
            dl[0].push (dc[0].process (inL[i] * inG + ll));
            dl[1].push (dc[1].process (inR[i] * inG + lr));
            outL[i] += yl; outR[i] += yr;

            if (++visCount >= (int) (0.045f * sr))
            {
                visCount = 0;
                x.vis.push ({ (float) (d / x.visSpan), sets[vs][rng.range (nv)] + c.pitchSemis, rng.bi() * c.space, win / (0.16f * sr), std::min (1.0f, std::abs (yl) + std::abs (yr)), 2 });
            }
        }
    }

private:
    DelayLine dl[2]; PitchShifter shifters[4]; Diffuser diff, loopDiff; SVF damp[2]; DCBlock dc[2];
    Smoothed delayS; Rng rng;
    float sr = 48000.0f, frz = 0.0f, modPh = 0.0f, fbL = 0, fbR = 0;
    float detune[4] {}, detuneT[4] {}; int visCount = 0;
};

//==============================================================================
// MEMORY: tape-like heads wandering through the recent past
class MemoryEngine : public Engine
{
public:
    void prepare (float s) override
    {
        sr = s; rng.seed (0x3E30);
        for (auto& h : heads) { h.xfInc = 1.0f / (0.025f * sr); }
        reset();
    }
    void reset() override
    {
        for (int h = 0; h < 4; ++h)
        {
            auto& hd = heads[h];
            hd.d[0] = hd.d[1] = (0.25 + 0.2 * h) * sr; hd.cur = 0; hd.xf = 1.0f; hd.rev = false;
        }
        for (auto& t : tone) t.reset();
        wowPh = flutPh = 0.0f; dropGain = 1.0f; dropTarget = 1.0f; dropLeft = 0; outEnv = 0.0f;
    }

    void process (const float*, const float*, float* outL, float* outR, int n, EngineContext& x) override
    {
        const auto& c = x.c;
        const bool frozen = x.cap.isFrozen();
        const double avail = frozen ? x.cap.frozenWindow (12.0) : x.cap.available();
        double L = (double) expMap (c.size, 0.12f, 10.0f) * sr;
        L = std::min (L, avail - 0.05 * sr);
        if (L < 0.05 * sr) return;                              // not enough history yet
        const int nh = std::clamp ((int) c.d[M_HEADS], 1, 4);
        const float base = clampf (semisToRatio (c.pitchSemis) * std::exp2 (c.d[M_SPEED]), 0.125f, 4.0f);
        static const float mult[4] = { 1.0f, 0.5f, 2.0f, 0.75f };
        static const float pans[4] = { 0.0f, -0.85f, 0.85f, -0.35f };
        const float deg = c.d[M_DEGRADE];
        tone[0].set (lerpf (19000.0f, 2200.0f, deg), 0.6f, sr); tone[1].set (lerpf (19000.0f, 2200.0f, deg), 0.6f, sr);
        const float jumpP = clamp01 ((c.d[M_JUMP] + c.chaos * 0.25f) * (0.3f + c.density)) * c.probability;
        const float revP = clamp01 (c.d[M_REVERSE] + c.chaos * 0.2f);
        const float norm = 1.0f / std::sqrt ((float) nh);
        const double head = x.cap.head();
        const double adv = frozen ? 0.0 : 1.0;
        const double minD = 96.0;

        for (int i = 0; i < n; ++i)
        {
            const bool tick = tickAt (x.clk, i) >= 0;
            wowPh += 0.55f / sr; if (wowPh > 1.0f) wowPh -= 1.0f;
            flutPh += 8.7f / sr; if (flutPh > 1.0f) flutPh -= 1.0f;
            const float wf = 1.0f + deg * (0.5f + c.motion) * (0.006f * (std::sin (kTwoPi * wowPh) * 0.7f + c.drift * 0.3f)
                                                               + 0.0012f * std::sin (kTwoPi * flutPh));
            float sl = 0, sr_ = 0;
            for (int h = 0; h < nh; ++h)
            {
                auto& hd = heads[h];
                const float s = base * std::pow (mult[h], c.d[M_SPREAD]) * wf * (hd.rev ? -1.0f : 1.0f);
                for (int r = 0; r < 2; ++r) hd.d[r] += adv - (double) s;
                double& d = hd.d[hd.cur];
                const bool out = d < minD + std::abs (s) * 8.0 || d > L;
                if (tick && rng.chance (jumpP / (float) nh))
                {
                    if (rng.chance (revP)) hd.rev = ! hd.rev;
                    jump (hd, minD + (double) rng.uni() * (L - minD - 1.0));
                }
                else if (out)
                    jump (hd, (adv - s) < 0.0 ? L - 16.0 : minD + 64.0 + std::abs (s) * 8.0);

                if (hd.xf < 1.0f) hd.xf = std::min (1.0f, hd.xf + hd.xfInc);
                const float gNew = std::sin (0.5f * kPi * hd.xf), gOld = std::cos (0.5f * kPi * hd.xf);
                const int lvl = MipBuffer::levelForRate (std::abs (s));
                float l, r, a = 0, b = 0;
                x.cap.mip().read (lvl, head - hd.d[hd.cur] + (frozen ? 0.0 : (double) i - n), l, r); a += l * gNew; b += r * gNew;
                if (gOld > 0.001f) { x.cap.mip().read (lvl, head - hd.d[hd.cur ^ 1] + (frozen ? 0.0 : (double) i - n), l, r); a += l * gOld; b += r * gOld; }
                float gl, gr; panGains (pans[h] * c.space * (nh > 1 ? 1.0f : 0.0f), gl, gr);
                sl += a * gl * 1.4142f; sr_ += b * gr * 1.4142f;
            }
            sl *= norm; sr_ *= norm;
            // tape degradation: saturation, HF loss, dropouts, faint hiss under signal
            if (deg > 0.001f)
            {
                const float drive = 1.0f + deg * 2.5f;
                sl = softClip (sl * drive) / (1.0f + deg * 0.9f); sr_ = softClip (sr_ * drive) / (1.0f + deg * 0.9f);
                sl = tone[0].lp (sl); sr_ = tone[1].lp (sr_);
                if (dropLeft > 0) { if (--dropLeft == 0) dropTarget = 1.0f; }
                else if (rng.chance (deg * deg * 1.2f / sr)) { dropTarget = lerpf (0.05f, 0.6f, rng.uni()); dropLeft = (int) ((0.03f + 0.2f * rng.uni()) * sr); }
                dropGain += (dropTarget - dropGain) * (200.0f / sr);
                outEnv = std::max (std::abs (sl), outEnv * 0.9995f);
                const float hiss = deg * 0.0012f * std::min (1.0f, outEnv * 10.0f);
                sl = sl * dropGain + rng.bi() * hiss; sr_ = sr_ * dropGain + rng.bi() * hiss;
            }
            outL[i] += sl; outR[i] += sr_;
        }
        if ((visTimer += n) > (int) (0.05f * sr))
        {
            visTimer = 0;
            for (int h = 0; h < nh; ++h)
                x.vis.push ({ (float) (heads[h].d[heads[h].cur] / x.visSpan), c.pitchSemis + 12.0f * std::log2 (std::pow (mult[h], c.d[M_SPREAD])),
                              pans[h] * c.space, 0.25f, 0.7f, 3 });
        }
    }

private:
    struct Head { double d[2] { 0, 0 }; int cur = 0; float xf = 1.0f, xfInc = 0.001f; bool rev = false; };
    void jump (Head& h, double newD) { h.cur ^= 1; h.d[h.cur] = newD; h.xf = 0.0f; }

    Head heads[4]; SVF tone[2]; Rng rng;
    float sr = 48000.0f, wowPh = 0, flutPh = 0, dropGain = 1, dropTarget = 1, outEnv = 0;
    int dropLeft = 0, visTimer = 0;
};

//==============================================================================
// CHAOS: probability-driven glitch processor
class ChaosEngine : public Engine
{
public:
    void prepare (float s) override
    {
        sr = s; rng.seed (0xC4A05); player.prepare (s);
        fastA = std::exp (-1.0f / (0.0005f * s)); fastR = std::exp (-1.0f / (0.012f * s));
        slowA = std::exp (-1.0f / (0.03f * s));   slowR = std::exp (-1.0f / (0.35f * s));
        reset();
    }
    void reset() override
    {
        player.reset(); envF = envS = 0.0f; cooldown = 0; sinceTick = 0.0; sub = 0;
        holdL = holdR = 0.0f; holdPh = 0.0f; burst = 0.0f; started = false; wasFrozen = false; forceLoop = false; live = false;
        bitsS.snap (16.0f); rateS.snap (1.0f);
    }

    void process (const float* inL, const float* inR, float* outL, float* outR, int n, EngineContext& x) override
    {
        const auto& c = x.c;
        const bool fr = x.cap.isFrozen();
        if (! started) { started = true; if (! fr) startLive (x); }
        if (fr && ! wasFrozen) { live = false; forceLoop = true; event (x, x.clk.samplesPerStep); } // hold the moment
        wasFrozen = fr;
        const int div = 1 + (int) (c.density * 3.99f);
        const double subLen = x.clk.samplesPerStep / div;
        const float thr = lerpf (5.0f, 1.35f, c.d[X_SLICE]);
        bitsS.setTime (30.0f, sr); rateS.setTime (30.0f, sr);
        const float wander = c.drift * c.motion * 0.25f;
        const float crushAmt = clamp01 (c.d[X_BITS] * (0.7f + 0.3f * c.chaos) + wander);

        for (int i = 0; i < n; ++i)
        {
            const auto st = tickAt (x.clk, i);
            if (st >= 0) { sinceTick = 0.0; sub = 0; event (x, subLen); }
            else if ((sinceTick += 1.0) >= subLen * (sub + 1) && sub + 1 < div) { ++sub; event (x, subLen); }

            // transient slicing
            if (c.d[X_SLICE] > 0.001f && ! fr)
            {
                const float a = std::abs (inL[i]) + std::abs (inR[i]);
                envF = a > envF ? a + fastA * (envF - a) : a + fastR * (envF - a);
                envS = a > envS ? a + slowA * (envS - a) : a + slowR * (envS - a);
                if (cooldown > 0) --cooldown;
                else if (envF > 0.01f && envF > envS * thr)
                {
                    cooldown = (int) (0.09f * sr);
                    if (rng.chance (0.4f + 0.6f * c.d[X_SLICE])) sliceAtTransient (x, subLen);
                }
            }

            float l = 0, r = 0; player.process (x.cap.mip(), l, r);

            bitsS.target = lerpf (16.0f, 2.5f, clamp01 (crushAmt + burst * 0.6f));
            const float b = bitsS.next();
            if (b < 15.5f) { const float q = std::exp2 (b - 1.0f); l = std::round (l * q) / q; r = std::round (r * q) / q; }
            rateS.target = 1.0f + (c.d[X_RATE] * c.d[X_RATE] + burst * 0.5f) * 40.0f;
            const float f = rateS.next();
            if (f > 1.05f)
            {
                holdPh += 1.0f;
                if (holdPh >= f) { holdPh -= f; holdL = l; holdR = r; }
                l = holdL; r = holdR;
            }
            else { holdL = l; holdR = r; holdPh = 0.0f; }
            outL[i] += l; outR[i] += r;
        }
    }

private:
    void startLive (EngineContext& x)
    {
        SliceSpec s; s.segStart = x.cap.head() - 48.0; s.loopLen = 1.0e12; s.duration = 1.0e12;
        player.trigger (s); live = true;
    }

    void sliceAtTransient (EngineContext& x, double subLen)
    {
        const auto& c = x.c;
        SliceSpec s;
        s.loopLen = (double) expMap (c.size, 0.005f, 0.25f) * sr;
        s.segStart = x.cap.head() - 48.0; s.firstPassLive = true;
        s.rate = clampf (semisToRatio (c.pitchSemis), 0.25f, 4.0f);
        s.duration = subLen * (1 + rng.range (3)); s.pan = rng.bi() * c.space;
        player.trigger (s); live = false; burst = 0.0f;
        x.vis.push ({ 0.0f, c.pitchSemis, s.pan, 0.6f, 1.0f, 7 });
    }

    void event (EngineContext& x, double subLen)
    {
        const auto& c = x.c;
        burst = 0.0f;
        const bool forced = forceLoop; forceLoop = false;
        if (! forced && x.cap.isFrozen() == false && ! rng.chance (clamp01 (0.12f + 0.88f * c.chaos) * c.probability))
        {
            if (! live && rng.chance (0.6f)) startLive (x);
            return;
        }
        const float w[5] = { c.d[X_LOOPS], c.d[X_JUMPS], c.d[X_DROP], 0.15f + c.d[X_BITS] * 0.5f, (1.0f - c.chaos) * 0.4f };
        float sum = 0; for (float v : w) sum += v;
        float pick = rng.uni() * sum; int a = 4;
        for (int k = 0; k < 5; ++k) { if (pick < w[k]) { a = k; break; } pick -= w[k]; }

        const double head = x.cap.head();
        const bool frozen = x.cap.isFrozen();
        const double avail = frozen ? x.cap.frozenWindow (6.0) : x.cap.available();
        const float ratio = clampf (semisToRatio (c.pitchSemis), 0.25f, 4.0f);
        SliceSpec s; s.pan = rng.bi() * c.space; s.duration = subLen * (1 + (rng.chance (c.chaos * 0.5f) ? rng.range (3) : 0));
        float visPitch = c.pitchSemis;

        if (forced) a = 0;
        if (frozen && (a == 4 || a == 3)) { if (a == 3) burst = 0.5f + 0.5f * rng.uni(); a = 0; } // nothing "live" while frozen
        switch (a)
        {
            case 0: // micro-loop
            {
                s.loopLen = (double) expMap (c.size * (0.6f + 0.4f * rng.uni()), 0.005f, 0.25f) * sr;
                s.rate = ratio; s.reverse = rng.chance (c.chaos * 0.3f);
                if (frozen) s.segStart = head - avail + 16.0 + (double) rng.uni() * std::max (0.0, avail - s.loopLen - 64.0);
                else { s.segStart = head - 48.0; s.firstPassLive = ! s.reverse; if (s.reverse) s.segStart = head - s.loopLen - 48.0; }
                break;
            }
            case 1: // unexpected pitch jump
            {
                static const float jumps[] = { 2.0f, 0.5f, 1.5f, 0.75f, 1.3348f, 0.6674f, 3.0f, 0.25f };
                const float jr = clampf (jumps[rng.range (4 + (int) (c.chaos * 4.0f))] * ratio, 0.125f, 4.0f);
                s.rate = jr; s.reverse = rng.chance (0.25f + 0.3f * c.chaos);
                s.loopLen = jr * s.duration + 64.0;
                s.segStart = head - s.loopLen - 96.0;
                visPitch = 12.0f * std::log2 (jr);
                if (s.loopLen > avail - 128.0) { s.loopLen = std::max (512.0, avail * 0.5); s.segStart = head - avail + 64.0; }
                break;
            }
            case 2: // dropout
                s.silent = true; s.loopLen = 1000.0; s.segStart = head; s.duration = subLen * (0.3 + 0.7 * rng.uni());
                break;
            case 3: // crush burst on live material
                burst = 0.5f + 0.5f * rng.uni();
                if (! live) startLive (x);
                x.vis.push ({ 0.0f, c.pitchSemis, 0.0f, 0.2f, 0.9f, 7 });
                return;
            default:
                if (! live) startLive (x);
                return;
        }
        player.trigger (s); live = false;
        x.vis.push ({ (float) ((head - s.segStart) / x.visSpan), visPitch, s.pan, (float) (s.loopLen / (0.25 * sr)), s.silent ? 0.1f : 0.9f, 7 });
    }

    SlicePlayer player; Rng rng; Smoothed bitsS, rateS;
    float sr = 48000.0f, envF = 0, envS = 0, fastA = 0, fastR = 0, slowA = 0, slowR = 0;
    float holdL = 0, holdR = 0, holdPh = 0, burst = 0;
    int cooldown = 0, sub = 0; double sinceTick = 0.0; bool live = false, started = false, wasFrozen = false, forceLoop = false;
};
} // namespace mus
