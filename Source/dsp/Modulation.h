// MUSCINAE — clock, modulation sources, feedback path
#pragma once
#include "Context.h"
#include "Effects.h"

namespace mus
{
//==============================================================================
// Musical clock: follows the host (or runs freely at the internal BPM), produces
// sample-accurate step ticks with swing and humanisation.
class Clock
{
public:
    void prepare (double sampleRate) { sr = sampleRate; reset(); rng.seed (0xC10C); }
    void reset() { ppq = 0.0; lastStep = INT64_MIN; np = 0; }

    void advance (int n, double bpm, bool hostPlaying, double hostPpqAtStart, double divQuarters,
                  float swing, float humanize, ClockBlock& out)
    {
        bpm = std::clamp (bpm, 20.0, 400.0);
        const double qPerSample = bpm / 60.0 / sr;
        if (hostPlaying) ppq = hostPpqAtStart;
        out.bpm = bpm;
        out.samplesPerBeat = sr * 60.0 / bpm;
        out.samplesPerStep = out.samplesPerBeat * divQuarters;
        out.ppq = ppq;
        out.stepPhase = ppq / divQuarters - std::floor (ppq / divQuarters);
        out.hostPlaying = hostPlaying;
        out.numTicks = 0;

        for (int i = 0; i < n; ++i)
        {
            const double p = ppq + qPerSample * i;
            const int64_t s = (int64_t) std::floor (p / divQuarters + 1.0e-9);
            if (s != lastStep)
            {
                const bool contiguous = (s == lastStep + 1);
                lastStep = s;
                if (contiguous || hostPlaying)
                {
                    double delay = ((s & 1) ? (double) swing * 0.5 * out.samplesPerStep : 0.0);
                    delay += (double) humanize * rng.uni() * 0.018 * sr;
                    if (delay < 1.0) addTick (out, i, s);
                    else if (np < 16) pend[np++] = { delay, s, i };
                }
            }
            for (int k = 0; k < np;)
            {
                if (pend[k].born != i && (pend[k].countdown -= 1.0) <= 0.0)
                {
                    addTick (out, i, pend[k].step);
                    pend[k] = pend[--np];
                }
                else { if (pend[k].born == i) pend[k].born = -1; ++k; }
            }
        }
        ppq += qPerSample * n;
    }

    double position() const { return ppq; }

private:
    static void addTick (ClockBlock& out, int i, int64_t s)
    {
        if (out.numTicks < 8) out.ticks[out.numTicks++] = { i, s };
    }
    struct Pending { double countdown; int64_t step; int born; };
    double sr = 48000.0, ppq = 0.0;
    int64_t lastStep = INT64_MIN;
    Pending pend[16] {}; int np = 0;
    Rng rng;
};

//==============================================================================
class LFO
{
public:
    enum Shape { Sine, Triangle, Saw, Square, Stepped, SmoothRandom };
    void reset (uint64_t seed) { rng.seed (seed); phase = 0.0; a = rng.bi(); b = rng.bi(); value = 0.0f; }

    // advance and return -1..1 ; when synced the phase is derived from the musical position
    float tick (int n, float sr, float rateHz, bool synced, double ppq, double divQ, int shape)
    {
        double newPhase;
        if (synced) newPhase = ppq / divQ - std::floor (ppq / divQ);
        else { newPhase = phase + (double) rateHz * n / sr; newPhase -= std::floor (newPhase); }
        if (newPhase < phase - 0.5 || (! synced && newPhase < phase)) { a = b; b = rng.bi(); } // wrapped -> new random target
        phase = newPhase;
        const float p = (float) phase;
        switch (shape)
        {
            case Sine:     value = std::sin (kTwoPi * p); break;
            case Triangle: value = 1.0f - 4.0f * std::abs (p - 0.5f); break;
            case Saw:      value = 2.0f * p - 1.0f; break;
            case Square:   value += ((p < 0.5f ? 1.0f : -1.0f) - value) * 0.35f; break; // softened edges
            case Stepped:  value = a; break;
            default:       { const float t = 0.5f - 0.5f * std::cos (kPi * p); value = a + (b - a) * t; break; }
        }
        return value;
    }
    float current() const { return value; }

private:
    double phase = 0.0; float a = 0, b = 0, value = 0; Rng rng;
};

// Never-repeating slow movement: three random walks at golden-ratio related rates
class Drift
{
public:
    void reset (uint64_t seed) { rng.seed (seed); for (int i = 0; i < 3; ++i) { v[i] = 0; t[i] = rng.bi(); ph[i] = rng.uni(); } }
    float tick (int n, float sr, float rateHz)
    {
        static const float mul[3] = { 1.0f, 1.618034f, 2.718282f };
        float sum = 0;
        for (int i = 0; i < 3; ++i)
        {
            ph[i] += rateHz * mul[i] * (float) n / sr;
            if (ph[i] >= 1.0f) { ph[i] -= 1.0f; t[i] = rng.bi(); }
            v[i] += (t[i] - v[i]) * std::min (1.0f, rateHz * mul[i] * 3.0f * (float) n / sr);
            sum += v[i] / mul[i];
        }
        value = std::tanh (sum * 1.2f);
        return value;
    }
    float current() const { return value; }
private:
    float v[3] {}, t[3] {}, ph[3] {}, value = 0; Rng rng;
};

class SampleHold
{
public:
    void reset (uint64_t seed) { rng.seed (seed); held = out = 0; lastStep = INT64_MIN; }
    float tick (int n, float sr, double ppq, double divQ, float slew)
    {
        const int64_t s = (int64_t) std::floor (ppq / divQ);
        if (s != lastStep) { lastStep = s; held = rng.bi(); }
        const float tc = 0.001f + 0.6f * slew * slew;
        out += (held - out) * std::min (1.0f, (float) n / (sr * tc));
        return out;
    }
    float current() const { return out; }
private:
    float held = 0, out = 0; int64_t lastStep = INT64_MIN; Rng rng;
};

class EnvFollower
{
public:
    void set (float attackMs, float releaseMs, float sr, int n)
    {
        att = std::exp (-(float) n / (0.001f * attackMs * sr));
        rel = std::exp (-(float) n / (0.001f * releaseMs * sr));
    }
    float tick (float peak, float sens)
    {
        const float x = clamp01 (peak * (1.0f + 15.0f * sens * sens));
        env = x > env ? x + att * (env - x) : x + rel * (env - x);
        return env;
    }
    float current() const { return env; }
    void reset() { env = 0.0f; }
private:
    float att = 0.5f, rel = 0.99f, env = 0.0f;
};

//==============================================================================
// Global feedback path: DC block -> tone -> drive -> route -> diffusion -> governor
class FeedbackPath
{
public:
    enum Route { Direct, Diffuse, ShimmerUp, SubDown, Cross, Reverse };

    void prepare (float s)
    {
        sr = s;
        for (auto& d : dc) d.setSR (s);
        shifter.prepare (s); rev.prepare (s); diff.prepare (s);
        for (auto& h : hp) h.set (40.0f, 0.6f, s);
        reset();
    }
    void reset()
    {
        for (auto& d : dc) d.reset();
        for (auto& t : tone) t.reset();
        for (auto& h : hp) h.reset();
        shifter.reset(); rev.reset(); diff.reset();
        govEnv = 0.0f; govGain = 1.0f;
    }

    void setParams (float amount, int route, float toneV, float drive, float diffuse)
    {
        amt = amount; rt = route; drv = drive; dif = diffuse;
        tone[0].set (toneV, sr); tone[1].set (toneV, sr);
    }

    inline void process (float& l, float& r)
    {
        if (amt <= 0.0005f) { l = r = 0.0f; return; }
        l = hp[0].hp (tone[0].process (dc[0].process (l)));
        r = hp[1].hp (tone[1].process (dc[1].process (r)));
        if (drv > 0.001f)
        {
            const float g = 1.0f + drv * 6.0f, comp = 1.0f / (1.0f + drv * 1.5f);
            l = softClip (l * g) * comp; r = softClip (r * g) * comp;
        }
        switch (rt)
        {
            case ShimmerUp: shifter.process (l, r, 2.0f, 0.06f * sr, l, r); break;
            case SubDown:   shifter.process (l, r, 0.5f, 0.08f * sr, l, r); break;
            case Cross:     std::swap (l, r); break;
            case Reverse:   rev.process (l, r, 0.32f * sr, l, r); break;
            default: break;
        }
        diff.process (l, r, rt == Diffuse ? std::max (0.6f, dif) : dif);

        // stability governor: holds the loop below ~ -8 dBFS RMS no matter the gain
        const float pk = 0.5f * (l * l + r * r);
        govEnv += (pk - govEnv) * (pk > govEnv ? 0.02f : 0.0004f);
        const float rms = std::sqrt (govEnv);
        const float target = rms > 0.4f ? 0.4f / rms : 1.0f;
        govGain += (target - govGain) * (target < govGain ? 0.05f : 0.0005f);
        const float g = amt * 1.05f * govGain;
        l = softClip (l * g); r = softClip (r * g);
    }

    float governor() const { return govGain; }

private:
    float sr = 48000.0f, amt = 0, drv = 0, dif = 0; int rt = 0;
    DCBlock dc[2]; ToneTilt tone[2]; SVF hp[2];
    PitchShifter shifter; ReverseChunker rev; Diffuser diff;
    float govEnv = 0.0f, govGain = 1.0f;
};
} // namespace mus
