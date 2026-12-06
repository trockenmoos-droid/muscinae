// MUSCINAE — shared engine context: control frame, clock block, visual feed
#pragma once
#include "Buffers.h"

namespace mus
{
#define MUS_DETAILS(X) \
    X (P_POSITION, "p_position") X (P_POSRAND, "p_posRand") X (P_PITCHRAND, "p_pitchRand") X (P_REVERSE, "p_reverse") \
    X (P_DISPERSE, "p_disperse") X (P_ENVELOPE, "p_envelope") X (P_CLOCKED, "p_clocked") \
    X (F_REPEAT, "f_repeat") X (F_SKIP, "f_skip") X (F_SHUFFLE, "f_shuffle") X (F_REVERSE, "f_reverse") \
    X (F_RATCHET, "f_ratchet") X (F_GATE, "f_gate") \
    X (H_VOICES, "h_voices") X (H_FEEDBACK, "h_feedback") X (H_DIFFUSION, "h_diffusion") X (H_DAMPING, "h_damping") \
    X (H_WINDOW, "h_window") X (H_SHIMMER, "h_shimmer") \
    X (M_HEADS, "m_heads") X (M_SPEED, "m_speed") X (M_REVERSE, "m_reverse") X (M_DEGRADE, "m_degrade") \
    X (M_JUMP, "m_jump") X (M_SPREAD, "m_spread") \
    X (C_TAPS, "c_taps") X (C_SPACING, "c_spacing") X (C_TAPPITCH, "c_tapPitch") X (C_FEEDBACK, "c_feedback") \
    X (C_PINGPONG, "c_pingpong") X (C_JITTER, "c_jitter") \
    X (S_SMEAR, "s_smear") X (S_SHIFT, "s_shift") X (S_SCRAMBLE, "s_scramble") X (S_DECAY, "s_decay") \
    X (S_MORPH, "s_morph") X (S_BLUR, "s_blur") \
    X (B_TAIL, "b_tail") X (B_EVOLVE, "b_evolve") X (B_DIFFUSE, "b_diffuse") X (B_TONE, "b_tone") \
    X (B_DEPTH, "b_depth") X (B_HARMONY, "b_harmony") \
    X (X_LOOPS, "x_loops") X (X_BITS, "x_bits") X (X_RATE, "x_rate") X (X_SLICE, "x_slice") \
    X (X_JUMPS, "x_jumps") X (X_DROP, "x_drop")

enum Detail
{
#define MUS_X(e, s) e,
    MUS_DETAILS (MUS_X)
#undef MUS_X
    kNumDetails
};

inline const char* detailId (int d)
{
    static const char* ids[] = {
#define MUS_X(e, s) s,
        MUS_DETAILS (MUS_X)
#undef MUS_X
    };
    return ids[d];
}

// The effective (post-modulation) state handed to engines every control block (32 samples)
struct Controls
{
    float size = 0.5f, density = 0.5f, motion = 0.3f, space = 0.4f, pitch = 0.5f, chaos = 0.2f;
    float position = 0.0f, feedback = 0.0f, tone = 0.0f, mix = 0.5f;
    float pitchSemis = 0.0f;  // quantised transposition from PITCH
    int pitchMode = 1;        // 0 free, 1 musical, 2 octaves
    float probability = 1.0f; // global event probability
    int patternSeed = 1;
    float drift = 0.0f;       // internal slow evolving random (-1..1), always running
    float drift2 = 0.0f;
    float envelope = 0.0f;    // input envelope 0..1
    bool freeze = false;
    float d[kNumDetails] {};
};

struct Tick { int offset = 0; int64_t step = 0; };

struct ClockBlock
{
    Tick ticks[8]; int numTicks = 0;
    double bpm = 120.0;
    double samplesPerBeat = 24000.0;
    double samplesPerStep = 12000.0; // global division
    double stepPhase = 0.0;          // phase within current step at block start (0..1)
    double ppq = 0.0;                // position in quarters at block start
    bool hostPlaying = false;
};

// Lock-free single-producer/single-consumer feed of visual events (audio -> UI)
struct VisEvent { float age = 0, pitch = 0, pan = 0, size = 0, amp = 0; int kind = 0; };

class VisFeed
{
public:
    static constexpr int N = 1024;
    void push (const VisEvent& e)
    {
        const int w = wr.load (std::memory_order_relaxed);
        const int nw = (w + 1) & (N - 1);
        if (nw == rd.load (std::memory_order_acquire)) return; // full -> drop
        buf[(size_t) w] = e;
        wr.store (nw, std::memory_order_release);
    }
    bool pop (VisEvent& e)
    {
        const int r = rd.load (std::memory_order_relaxed);
        if (r == wr.load (std::memory_order_acquire)) return false;
        e = buf[(size_t) r];
        rd.store ((r + 1) & (N - 1), std::memory_order_release);
        return true;
    }
private:
    std::array<VisEvent, N> buf {};
    std::atomic<int> wr { 0 }, rd { 0 };
};

struct EngineContext
{
    const Controls& c;
    const ClockBlock& clk;
    CaptureBuffer& cap;
    VisFeed& vis;
    float sr;
    double visSpan; // samples represented by the visualiser width
};

class Engine
{
public:
    virtual ~Engine() = default;
    virtual void prepare (float sampleRate) = 0;
    virtual void reset() = 0;
    // in = dry + feedback return (already written to capture); out is zeroed before the call
    virtual void process (const float* inL, const float* inR, float* outL, float* outR, int n, EngineContext& ctx) = 0;

protected:
    // helper: is a clock tick at sample i? returns step index or -1
    static int64_t tickAt (const ClockBlock& clk, int i)
    {
        for (int t = 0; t < clk.numTicks; ++t) if (clk.ticks[t].offset == i) return clk.ticks[t].step;
        return -1;
    }
};
} // namespace mus
