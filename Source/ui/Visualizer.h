// MUSCINAE — the "microscope": grains as living particles, memory filament, stereo field
#pragma once
#include "Look.h"
#include "../PluginProcessor.h"

namespace mus::ui
{
class Visualizer : public juce::Component, private juce::Timer
{
public:
    explicit Visualizer (Processor& p) : proc (p) { startTimerHz (40); setOpaque (false); setInterceptsMouseClicks (false, false); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        const int eng = proc.engineNow.load();
        const auto accent = engineColour (eng);
        const bool frozen = proc.frozenNow.load();

        // dish
        g.setColour (juce::Colour (0xff0e0f11).withAlpha (0.75f));
        g.fillRoundedRectangle (b, 10.0f);
        g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.06f), b.getCentreX(), b.getCentreY(), juce::Colours::transparentBlack, b.getRight(), b.getBottom(), true));
        g.fillRoundedRectangle (b, 10.0f);

        auto field = b.reduced (14.0f, 12.0f);
        const float memH = 54.0f;
        auto mem = field.removeFromBottom (memH);
        field.removeFromBottom (6.0f);

        // pitch grid (octaves)
        for (int s = -24; s <= 24; s += 12)
        {
            const float y = pitchY (field, (float) s);
            g.setColour (s == 0 ? col::line.brighter (0.15f) : col::line.withAlpha (0.55f));
            g.drawHorizontalLine ((int) y, field.getX() + 26, field.getRight());
            g.setColour (col::faint.brighter (0.2f)); g.setFont (font (9.5f));
            g.drawText ((s > 0 ? "+" : "") + juce::String (s), juce::Rectangle<float> (field.getX(), y - 7, 24, 14), juce::Justification::centredLeft);
        }
        for (int t = 1; t <= 3; ++t)
        {
            const float x = field.getRight() - field.getWidth() * (float) t / 3.0f + 26.0f * (float) t / 3.0f;
            g.setColour (col::line.withAlpha (0.35f));
            g.drawVerticalLine ((int) x, field.getY(), field.getBottom());
        }
        g.setColour (col::faint.brighter (0.3f)); g.setFont (font (9.5f, false, 0.1f));
        g.drawText ("NOW", juce::Rectangle<float> (field.getRight() - 40, field.getBottom() - 13, 40, 12), juce::Justification::centredRight);
        g.drawText ("-3 s", juce::Rectangle<float> (field.getX() + 26, field.getBottom() - 13, 40, 12), juce::Justification::centredLeft);

        // engine watermark
        g.setColour (accent.withAlpha (0.85f)); g.setFont (font (12.0f, true, 0.35f));
        g.drawText (engineNames()[eng], juce::Rectangle<float> (field.getX() + 30, field.getY() - 2, 200, 16), juce::Justification::centredLeft);
        g.setColour (col::dim); g.setFont (font (10.5f, false, 0.05f));
        g.drawText (engineBlurbs()[eng], juce::Rectangle<float> (field.getX() + 30, field.getY() + 13, 220, 14), juce::Justification::centredLeft);

        // clock steps
        const int step = proc.stepNow.load();
        for (int i = 0; i < 16; ++i)
        {
            const float x = field.getRight() - 16 * 9.0f + i * 9.0f, y = field.getY() + 4;
            g.setColour (i == step ? accent : (i % 4 == 0 ? col::faint.brighter (0.2f) : col::line));
            g.fillEllipse (x, y, i == step ? 5.0f : 4.0f, i == step ? 5.0f : 4.0f);
        }

        // threads (mycelium) between consecutive particles
        for (auto& p : parts)
        {
            if (p.link < 0 || p.life <= 0.0f) continue;
            const auto& q = parts[(size_t) p.link];
            if (q.life <= 0.0f) continue;
            const auto a = toScreen (field, p), c = toScreen (field, q);
            if (a.getDistanceFrom (c) > field.getWidth() * 0.22f) continue;
            g.setColour (p.colour.withAlpha (0.10f * std::min (p.alpha(), q.alpha())));
            g.drawLine ({ a, c }, 0.8f);
        }
        // particles
        for (auto& p : parts)
        {
            if (p.life <= 0.0f) continue;
            const auto pt = toScreen (field, p);
            const float al = p.alpha();
            const float rad = 1.5f + p.size * 9.0f * (0.6f + 0.4f * al);
            g.setColour (p.colour.withAlpha (0.10f * al * p.amp));
            g.fillEllipse (pt.x - rad * 2.2f, pt.y - rad * 2.2f, rad * 4.4f, rad * 4.4f);
            g.setColour (p.colour.withAlpha (0.75f * al * (0.4f + 0.6f * p.amp)));
            g.fillEllipse (pt.x - rad * 0.5f, pt.y - rad * 0.5f, rad, rad);
        }

        // memory filament
        g.setColour (juce::Colour (0xff0b0c0e).withAlpha (0.6f)); g.fillRoundedRectangle (mem, 6.0f);
        const auto memCol = frozen ? col::frost : accent;
        const float breathe = frozen ? 0.75f + 0.25f * std::sin (phase * 1.3f) : 1.0f;
        const int w0 = proc.overviewPos.load (std::memory_order_acquire);
        juce::Path wave;
        const int N = Processor::kOverview;
        for (int i = 0; i < N; ++i)
        {
            const float v = std::min (1.0f, std::sqrt (proc.overview[(size_t) ((w0 + i) % N)].load (std::memory_order_relaxed)) * breathe);
            const float x = mem.getX() + 6 + (mem.getWidth() - 12) * (float) i / (float) (N - 1);
            const float y = mem.getCentreY() - v * (mem.getHeight() * 0.42f);
            if (i == 0) wave.startNewSubPath (x, y); else wave.lineTo (x, y);
        }
        for (int i = N - 1; i >= 0; --i)
        {
            const float v = std::min (1.0f, std::sqrt (proc.overview[(size_t) ((w0 + i) % N)].load (std::memory_order_relaxed)) * breathe);
            const float x = mem.getX() + 6 + (mem.getWidth() - 12) * (float) i / (float) (N - 1);
            wave.lineTo (x, mem.getCentreY() + v * (mem.getHeight() * 0.42f));
        }
        wave.closeSubPath();
        g.setGradientFill (juce::ColourGradient (memCol.withAlpha (0.05f), mem.getX(), 0, memCol.withAlpha (0.55f), mem.getRight(), 0, false));
        g.fillPath (wave);
        g.setColour (col::dim); g.setFont (font (9.5f, true, 0.25f));
        g.drawText (frozen ? "MEMORY  /  FROZEN" : "MEMORY", mem.reduced (8, 4).toNearestInt(), juce::Justification::topLeft);
        if (frozen) { g.setColour (col::frost.withAlpha (0.6f)); g.drawRoundedRectangle (mem, 6.0f, 1.0f); }

        // stereo field
        const float sd = 92.0f;
        auto sc = juce::Rectangle<float> (field.getRight() - sd - 4, field.getBottom() - sd - 18, sd, sd);
        g.setColour (col::line.withAlpha (0.5f)); g.drawEllipse (sc, 1.0f);
        g.drawLine (sc.getCentreX(), sc.getY() + 6, sc.getCentreX(), sc.getBottom() - 6, 0.5f);
        const int sp = proc.scopePos.load (std::memory_order_acquire);
        for (int i = 0; i < Processor::kScope; i += 2)
        {
            const float l = proc.scopeL[(size_t) ((sp + i) % Processor::kScope)].load (std::memory_order_relaxed);
            const float r = proc.scopeR[(size_t) ((sp + i) % Processor::kScope)].load (std::memory_order_relaxed);
            const float m = (l + r) * 0.7071f, s = (l - r) * 0.7071f;
            float px = s, py = m;
            const float mag = std::sqrt (px * px + py * py);
            if (mag > 1.0f) { px /= mag; py /= mag; }
            const float x = sc.getCentreX() + px * sd * 0.46f, y = sc.getCentreY() - py * sd * 0.46f;
            g.setColour (accent.withAlpha (0.08f + 0.3f * (float) i / Processor::kScope));
            g.fillRect (x, y, 1.6f, 1.6f);
        }
        g.setColour (col::faint.brighter (0.3f)); g.setFont (font (8.5f, true, 0.2f));
        g.drawText ("STEREO", sc.withY (sc.getBottom() + 2).withHeight (11).toNearestInt(), juce::Justification::centred);
    }

private:
    struct Particle
    {
        float x = 0, y = 0, vx = 0, vy = 0, life = 0, maxLife = 1, size = 0, amp = 0;
        juce::Colour colour; int link = -1;
        float alpha() const { const float t = life / maxLife; return std::min (1.0f, t * 3.0f) * std::min (1.0f, (1.0f - t) * 12.0f + 0.2f); }
    };

    static float pitchY (juce::Rectangle<float> f, float semis) { return f.getCentreY() - juce::jlimit (-30.0f, 30.0f, semis) / 30.0f * f.getHeight() * 0.44f; }
    juce::Point<float> toScreen (juce::Rectangle<float> f, const Particle& p) const
    {
        return { f.getX() + 26.0f + (f.getWidth() - 26.0f) * p.x, pitchY (f, p.y) };
    }

    void timerCallback() override
    {
        const float dt = 1.0f / 40.0f;
        phase += dt * 2.0f;
        VisEvent e;
        int budget = 120;
        const int eng = proc.engineNow.load();
        while (budget-- > 0 && proc.vis.pop (e))
        {
            auto& p = parts[(size_t) next];
            p.x = 1.0f - juce::jlimit (0.0f, 1.0f, e.age) + rng.nextFloat() * 0.01f;
            p.y = e.pitch + (rng.nextFloat() - 0.5f) * 1.2f + e.pan * 2.5f;
            p.vx = -1.0f / 3.0f * (0.25f + 0.2f * rng.nextFloat());   // drift into the past
            p.vy = (rng.nextFloat() - 0.5f) * 1.6f + e.pan * 1.2f;
            p.size = juce::jlimit (0.05f, 1.0f, e.size);
            p.amp = juce::jlimit (0.15f, 1.0f, e.amp * 1.4f);
            p.maxLife = p.life = 0.7f + 2.2f * p.size;
            const auto base = engineColour (e.kind < 8 ? eng : eng);
            p.colour = base.interpolatedWith (e.pan < 0 ? col::frost : col::spore, std::abs (e.pan) * 0.35f);
            p.link = lastIdx;
            lastIdx = next;
            next = (next + 1) % (int) parts.size();
        }
        for (auto& p : parts)
        {
            if (p.life <= 0.0f) continue;
            p.life -= dt;
            p.x += p.vx * dt * 0.33f;
            p.y += p.vy * dt;
            p.vy *= 0.985f;
        }
        repaint();
    }

    Processor& proc;
    std::array<Particle, 420> parts {};
    int next = 0, lastIdx = -1; float phase = 0.0f;
    juce::Random rng { 3 };
};
} // namespace mus::ui
