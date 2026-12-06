// MUSCINAE — visual language: palette, typography, organic texture, LookAndFeel
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace mus::ui
{
namespace col
{
    const juce::Colour bg       { 0xff131417 };
    const juce::Colour panel    { 0xff1a1c20 };
    const juce::Colour panelHi  { 0xff22252a };
    const juce::Colour line     { 0xff2c2f35 };
    const juce::Colour text     { 0xffdcd9d0 };
    const juce::Colour dim      { 0xff7b7e84 };
    const juce::Colour faint    { 0xff45484e };
    const juce::Colour lichen   { 0xffbdd47c };   // primary accent
    const juce::Colour spore    { 0xffe2a85e };   // secondary accent
    const juce::Colour frost    { 0xffa9d8ea };   // freeze
    const juce::Colour warn     { 0xffe8674a };
}

inline juce::Colour engineColour (int e)
{
    static const juce::uint32 c[] = { 0xffbdd47c, 0xffe2a85e, 0xffa9d8ea, 0xffd38f63, 0xff72c6b3, 0xffb7a2e0, 0xffdca3b9, 0xffe8674a };
    return juce::Colour (c[juce::jlimit (0, 7, e)]);
}

inline juce::Font font (float h, bool bold = false, float tracking = 0.0f)
{
    return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain).withKerningFactor (tracking));
}

// charcoal with grain, faint lichen blooms and fibres — generated once, deterministic
inline juce::Image makeTexture (int w, int h)
{
    juce::Image img (juce::Image::ARGB, w, h, true);
    juce::Random r (7);
    {
        juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                const int n = r.nextInt (7) - 3;
                const float vig = 1.0f - 0.35f * std::pow (std::hypot ((x - w * 0.5f) / (w * 0.6f), (y - h * 0.45f) / (h * 0.7f)), 2.0f);
                const auto base = col::bg;
                bd.setPixelColour (x, y, juce::Colour::fromRGB ((juce::uint8) juce::jlimit (0, 255, (int) (base.getRed() * vig) + n),
                                                               (juce::uint8) juce::jlimit (0, 255, (int) (base.getGreen() * vig) + n),
                                                               (juce::uint8) juce::jlimit (0, 255, (int) (base.getBlue() * vig) + n)));
            }
    }
    juce::Graphics g (img);
    for (int i = 0; i < 46; ++i)
    {
        const float cx = r.nextFloat() * w, cy = r.nextFloat() * h, rad = 20.0f + r.nextFloat() * 140.0f;
        const auto c = (r.nextBool() ? col::lichen : juce::Colour (0xff8a9a88)).withAlpha (0.018f + 0.02f * r.nextFloat());
        g.setGradientFill (juce::ColourGradient (c, cx, cy, c.withAlpha (0.0f), cx + rad, cy, true));
        g.fillEllipse (cx - rad, cy - rad, rad * 2, rad * 2);
    }
    for (int i = 0; i < 160; ++i)
    {
        juce::Path p;
        float x = r.nextFloat() * w, y = r.nextFloat() * h;
        p.startNewSubPath (x, y);
        for (int k = 0; k < 3; ++k)
        {
            const float nx = x + (r.nextFloat() - 0.5f) * 90.0f, ny = y + (r.nextFloat() - 0.5f) * 90.0f;
            p.quadraticTo ((x + nx) * 0.5f + (r.nextFloat() - 0.5f) * 30.0f, (y + ny) * 0.5f + (r.nextFloat() - 0.5f) * 30.0f, nx, ny);
            x = nx; y = ny;
        }
        g.setColour (juce::Colour (0xffcfd6c0).withAlpha (0.012f + 0.016f * r.nextFloat()));
        g.strokePath (p, juce::PathStrokeType (0.6f + r.nextFloat() * 0.8f));
    }
    return img;
}

class Look : public juce::LookAndFeel_V4
{
public:
    Look()
    {
        setColour (juce::PopupMenu::backgroundColourId, col::panel);
        setColour (juce::PopupMenu::textColourId, col::text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, col::panelHi);
        setColour (juce::PopupMenu::highlightedTextColourId, col::lichen);
        setColour (juce::ComboBox::backgroundColourId, col::panel);
        setColour (juce::ComboBox::textColourId, col::text);
        setColour (juce::ComboBox::outlineColourId, col::line);
        setColour (juce::ComboBox::arrowColourId, col::dim);
        setColour (juce::Label::textColourId, col::text);
        setColour (juce::TextEditor::backgroundColourId, col::panel);
        setColour (juce::TextEditor::textColourId, col::text);
        setColour (juce::TextEditor::outlineColourId, col::line);
        setColour (juce::AlertWindow::backgroundColourId, col::panel);
        setColour (juce::AlertWindow::textColourId, col::text);
        setColour (juce::AlertWindow::outlineColourId, col::line);
        setColour (juce::TextButton::buttonColourId, col::panelHi);
        setColour (juce::TextButton::textColourOffId, col::text);
        setColour (juce::Slider::textBoxTextColourId, col::text);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::TooltipWindow::backgroundColourId, col::panelHi);
        setColour (juce::TooltipWindow::textColourId, col::text);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s) override
    {
        const auto accent = juce::Colour ((juce::uint32) (juce::int64) s.getProperties().getWithDefault ("accent", (juce::int64) col::lichen.getARGB()));
        const bool macro = s.getProperties().getWithDefault ("macro", false);
        const bool bip = s.getProperties().getWithDefault ("bipolar", false);
        const double modV = s.getProperties().getWithDefault ("mod", -1.0);
        const auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (macro ? 10.0f : 4.0f);
        const float r = std::min (b.getWidth(), b.getHeight()) * 0.5f;
        const auto c = b.getCentre();
        const float ang = a0 + pos * (a1 - a0);

        // spores around macro knobs light up to the value
        if (macro)
        {
            const int n = 31;
            for (int i = 0; i < n; ++i)
            {
                const float t = (float) i / (n - 1);
                const float a = a0 + t * (a1 - a0);
                const bool lit = t <= pos + 1e-4f;
                const float rr = r + 6.5f;
                const float dot = lit ? 1.9f : 1.3f;
                g.setColour (lit ? accent.withAlpha (0.35f + 0.65f * (1.0f - std::abs (t - pos) * 1.5f)) : col::faint);
                g.fillEllipse (c.x + rr * std::sin (a) - dot, c.y - rr * std::cos (a) - dot, dot * 2, dot * 2);
            }
        }

        // track + value arc
        const float tr = macro ? r - 2.0f : r - 1.0f;
        juce::Path track; track.addCentredArc (c.x, c.y, tr, tr, 0.0f, a0, a1, true);
        g.setColour (col::line); g.strokePath (track, juce::PathStrokeType (macro ? 3.0f : 2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        juce::Path val;
        const float from = bip ? (a0 + a1) * 0.5f : a0;
        val.addCentredArc (c.x, c.y, tr, tr, 0.0f, std::min (from, ang), std::max (from, ang), true);
        g.setColour (accent.withAlpha (s.isEnabled() ? 0.95f : 0.3f));
        g.strokePath (val, juce::PathStrokeType (macro ? 3.5f : 2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // modulation: arc between base and effective value + bright dot
        if (modV >= 0.0)
        {
            const float ma = a0 + (float) modV * (a1 - a0);
            if (std::abs (ma - ang) > 0.01f)
            {
                juce::Path m; const float mr = tr + (macro ? 5.0f : 3.5f);
                m.addCentredArc (c.x, c.y, mr, mr, 0.0f, std::min (ma, ang), std::max (ma, ang), true);
                g.setColour (accent.withAlpha (0.35f));
                g.strokePath (m, juce::PathStrokeType (1.5f));
            }
            const float mr = tr + (macro ? 5.0f : 3.5f);
            g.setColour (col::text);
            g.fillEllipse (c.x + mr * std::sin (ma) - 2.2f, c.y - mr * std::cos (ma) - 2.2f, 4.4f, 4.4f);
        }

        // body
        const float br = tr * (macro ? 0.72f : 0.66f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2b2e34), c.x - br * 0.4f, c.y - br * 0.6f, juce::Colour (0xff17191c), c.x + br * 0.5f, c.y + br, true));
        g.fillEllipse (c.x - br, c.y - br, br * 2, br * 2);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.drawEllipse (c.x - br + 0.5f, c.y - br + 0.5f, br * 2 - 1, br * 2 - 1, 1.0f);
        // pointer
        juce::Path ptr;
        ptr.addRoundedRectangle (-1.3f, -br * 0.92f, 2.6f, br * 0.42f, 1.3f);
        g.setColour (col::text.withAlpha (s.isEnabled() ? 0.95f : 0.4f));
        g.fillPath (ptr, juce::AffineTransform::rotation (ang).translated (c.x, c.y));
    }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider& s) override
    {
        const auto accent = juce::Colour ((juce::uint32) (juce::int64) s.getProperties().getWithDefault ("accent", (juce::int64) col::lichen.getARGB()));
        const float cy = (float) y + (float) h * 0.5f;
        g.setColour (col::line); g.fillRoundedRectangle ((float) x, cy - 1.5f, (float) w, 3.0f, 1.5f);
        const float mid = (float) x + (float) w * 0.5f;
        const bool bip = s.getProperties().getWithDefault ("bipolar", false);
        const float from = bip ? mid : (float) x;
        g.setColour (accent);
        g.fillRoundedRectangle (std::min (from, pos), cy - 1.5f, std::abs (pos - from), 3.0f, 1.5f);
        g.setColour (col::text); g.fillEllipse (pos - 4.5f, cy - 4.5f, 9.0f, 9.0f);
    }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        const auto b = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
        g.setColour (col::panel); g.fillRoundedRectangle (b, 4.0f);
        g.setColour (box.hasKeyboardFocus (false) ? col::dim : col::line); g.drawRoundedRectangle (b, 4.0f, 1.0f);
        juce::Path arr; const float ax = (float) w - 12.0f, ay = (float) h * 0.5f;
        arr.addTriangle (ax - 3.5f, ay - 1.5f, ax + 3.5f, ay - 1.5f, ax, ay + 2.5f);
        g.setColour (col::dim); g.fillPath (arr);
    }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return font (12.5f); }
    juce::Font getPopupMenuFont() override { return font (13.5f); }
    void positionComboBoxText (juce::ComboBox& box, juce::Label& l) override { l.setBounds (6, 0, box.getWidth() - 22, box.getHeight()); l.setFont (getComboBoxFont (box)); }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        const auto accent = juce::Colour ((juce::uint32) (juce::int64) b.getProperties().getWithDefault ("accent", (juce::int64) col::lichen.getARGB()));
        const bool on = b.getToggleState();
        g.setColour (on ? accent.withAlpha (0.18f) : (over ? col::panelHi : col::panel));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (on ? accent.withAlpha (0.8f) : (down ? col::dim : col::line));
        g.drawRoundedRectangle (r, 5.0f, 1.0f);
    }
    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) override
    {
        const auto accent = juce::Colour ((juce::uint32) (juce::int64) b.getProperties().getWithDefault ("accent", (juce::int64) col::lichen.getARGB()));
        float h = std::min (12.5f, (float) b.getHeight() * 0.5f), tr = 0.12f;
        auto f = font (h, true, tr);
        while (h > 7.5f && juce::GlyphArrangement::getStringWidth (f, b.getButtonText()) > (float) b.getWidth() - 8.0f)
        { h -= 0.5f; tr = std::max (0.0f, tr - 0.03f); f = font (h, true, tr); }
        g.setFont (f);
        g.setColour (b.getToggleState() ? accent : col::text.withAlpha (b.isEnabled() ? 0.9f : 0.4f));
        g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
    }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool) override
    {
        const auto accent = juce::Colour ((juce::uint32) (juce::int64) b.getProperties().getWithDefault ("accent", (juce::int64) col::lichen.getARGB()));
        auto r = b.getLocalBounds().toFloat();
        const auto box = r.removeFromLeft (r.getHeight()).reduced (r.getHeight() * 0.22f);
        g.setColour (b.getToggleState() ? accent : (over ? col::dim : col::faint));
        if (b.getToggleState()) g.fillRoundedRectangle (box, 3.0f);
        else g.drawRoundedRectangle (box, 3.0f, 1.2f);
        g.setColour (col::text.withAlpha (0.9f));
        g.setFont (font (12.0f));
        g.drawText (b.getButtonText(), r.withTrimmedLeft (4), juce::Justification::centredLeft);
    }

    void drawPopupMenuBackground (juce::Graphics& g, int w, int h) override
    {
        g.fillAll (col::panel);
        g.setColour (col::line); g.drawRect (0, 0, w, h);
    }

    void drawTooltip (juce::Graphics& g, const juce::String& text, int w, int h) override
    {
        g.fillAll (col::panelHi); g.setColour (col::line); g.drawRect (0, 0, w, h);
        g.setColour (col::text); g.setFont (font (12.5f));
        g.drawFittedText (text, 8, 4, w - 16, h - 8, juce::Justification::centredLeft, 6);
    }
};
} // namespace mus::ui
