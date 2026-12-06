// MUSCINAE — looping slice player used by FRAGMENTS and CHAOS
#pragma once
#include "Buffers.h"

namespace mus
{
struct SliceSpec
{
    double segStart = 0;      // absolute capture position of the slice start
    double loopLen = 4800;    // slice length (source samples)
    float rate = 1.0f;        // pitch/speed (>0)
    bool reverse = false;
    bool firstPassLive = false; // first pass plays at 1x as the audio arrives (for "capture now" loops)
    double duration = 48000;  // output samples before auto-release
    float gate = 1.0f;        // fraction of duration that sounds
    float pan = 0.0f, gain = 1.0f;
    bool silent = false;
};

class LoopVoice
{
public:
    void prepare (float sampleRate) { sr = sampleRate; edge = std::max (16.0f, 0.0025f * sr); fade = std::max (32.0f, 0.004f * sr); }

    void start (const SliceSpec& s)
    {
        spec = s; phase = 0.0; pass = 0; age = 0; active = true; releasing = false;
        env = 0.0f; envInc = 1.0f / fade;
        stopAt = (int64_t) std::max (1.0, s.duration * clampf (s.gate, 0.02f, 1.0f));
        float l, r; panGains (s.pan, l, r); gl = l * s.gain; gr = r * s.gain;
        level = MipBuffer::levelForRate (s.rate);
    }
    void release() { if (active) releasing = true; }
    bool isActive() const { return active; }

    inline void process (const MipBuffer& src, float& outL, float& outR)
    {
        if (! active) return;
        if (releasing || age >= stopAt) { env -= 1.0f / fade; if (env <= 0.0f) { active = false; return; } }
        else if (env < 1.0f) env = std::min (1.0f, env + envInc);
        ++age;
        if (spec.silent) return;

        const double L = std::max (8.0, spec.loopLen);
        const double rel = spec.reverse ? (L - 1.0 - phase) : phase;
        float l, r; src.read (pass == 0 && spec.firstPassLive ? 0 : level, spec.segStart + rel, l, r);
        // per-pass edge window -> no clicks at loop boundaries
        const float e = (float) std::min (phase, L - phase);
        const float ew = e < edge ? 0.5f - 0.5f * std::cos (kPi * e / edge) : 1.0f;
        const float g = env * ew;
        outL += l * g * gl; outR += r * g * gr;

        phase += (pass == 0 && spec.firstPassLive) ? 1.0 : (double) spec.rate;
        if (phase >= L) { phase -= L; ++pass; }
    }

    double position() const { return spec.segStart + phase; }

private:
    SliceSpec spec;
    float sr = 48000.0f, edge = 120.0f, fade = 200.0f;
    double phase = 0.0; int pass = 0; int64_t age = 0, stopAt = 0;
    bool active = false, releasing = false;
    float env = 0.0f, envInc = 0.01f, gl = 1, gr = 1; int level = 0;
};

// Two voices: each new slice crossfades with the previous one
class SlicePlayer
{
public:
    void prepare (float sr) { for (auto& v : v_) v.prepare (sr); }
    void reset() { for (auto& v : v_) v.release(); }
    void trigger (const SliceSpec& s) { v_[cur].release(); cur ^= 1; v_[cur].start (s); }
    void stop() { v_[0].release(); v_[1].release(); }
    inline void process (const MipBuffer& src, float& l, float& r) { v_[0].process (src, l, r); v_[1].process (src, l, r); }
private:
    LoopVoice v_[2]; int cur = 0;
};
} // namespace mus
