// MUSCINAE — controls
#pragma once
#include "Look.h"
#include "../PluginProcessor.h"

namespace mus::ui
{
using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;

//==============================================================================
// knob with name + live value readout
class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState& st, const juce::String& pid, const juce::String& title, bool macro = false,
          juce::Colour accentColour = col::lichen, bool bipolar = false)
        : name (title), isMacro (macro)
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slider.setRotaryParameters (juce::MathConstants<float>::pi * -0.75f, juce::MathConstants<float>::pi * 0.75f, true);
        slider.setMouseDragSensitivity (macro ? 260 : 200);
        slider.setVelocityBasedMode (false);
        slider.getProperties().set ("macro", macro);
        slider.getProperties().set ("bipolar", bipolar);
        setAccent (accentColour);
        slider.setPopupDisplayEnabled (false, false, nullptr);
        addAndMakeVisible (slider);
        att = std::make_unique<SA> (st, pid, slider);
        param = st.getParameter (pid);
        slider.onValueChange = [this] { repaint(); };
        slider.setDoubleClickReturnValue (true, (double) param->convertFrom0to1 (param->getDefaultValue()));
    }

    void setAccent (juce::Colour c) { accent = c; slider.getProperties().set ("accent", (juce::int64) c.getARGB()); slider.repaint(); repaint(); }
    void setMod (double v01) { if (std::abs (v01 - lastMod) > 0.002) { lastMod = v01; slider.getProperties().set ("mod", v01); slider.repaint(); } }
    void setTooltip (const juce::String& t) { slider.setTooltip (t); }
    juce::Slider& getSlider() { return slider; }

    void resized() override
    {
        auto b = getLocalBounds();
        const int labelH = isMacro ? 34 : 28;
        slider.setBounds (b.removeFromTop (b.getHeight() - labelH));
    }
    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds();
        auto lab = b.removeFromBottom (isMacro ? 34 : 28);
        g.setColour (isMacro ? col::text : col::text.withAlpha (0.85f));
        g.setFont (font (isMacro ? 13.0f : 10.5f, isMacro, isMacro ? 0.22f : 0.06f));
        g.drawText (name.toUpperCase(), lab.removeFromTop (isMacro ? 17 : 14), juce::Justification::centred);
        g.setColour (slider.isMouseOverOrDragging() ? accent : col::dim);
        g.setFont (font (isMacro ? 11.5f : 10.0f));
        g.drawText (param->getCurrentValueAsText(), lab, juce::Justification::centredTop);
    }

private:
    juce::Slider slider; std::unique_ptr<SA> att; juce::RangedAudioParameter* param = nullptr;
    juce::String name; bool isMacro; juce::Colour accent; double lastMod = -2.0;
};

//==============================================================================
class LockToggle : public juce::Component, public juce::SettableTooltipClient
{
public:
    LockToggle (std::atomic<bool>& f, const juce::String& what) : flag (f) { setTooltip ("Lock " + what + " during INSPIRATION"); }
    void paint (juce::Graphics& g) override
    {
        const bool on = flag.load();
        auto b = getLocalBounds().toFloat().withSizeKeepingCentre (11, 12);
        const auto c = on ? col::spore : (isMouseOver() ? col::dim : col::faint);
        g.setColour (c);
        juce::Path shackle;
        shackle.addCentredArc (b.getCentreX(), b.getY() + 4.0f, 3.2f, 3.2f, 0.0f, -juce::MathConstants<float>::halfPi, on ? juce::MathConstants<float>::halfPi : 0.6f, true);
        g.strokePath (shackle, juce::PathStrokeType (1.4f));
        g.fillRoundedRectangle (b.withTrimmedTop (5.0f), 1.5f);
    }
    void mouseUp (const juce::MouseEvent&) override { flag.store (! flag.load()); repaint(); }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
private:
    std::atomic<bool>& flag;
};

//==============================================================================
class FreezeButton : public juce::Button
{
public:
    FreezeButton() : juce::Button ("FREEZE") { setClickingTogglesState (true); setTooltip ("Capture the current memory and keep it alive (grains, pitch, spectra keep moving)"); }
    float phase = 0.0f;
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        auto b = getLocalBounds().toFloat().reduced (6.0f);
        const float d = std::min (b.getWidth(), b.getHeight());
        auto c = b.withSizeKeepingCentre (d, d);
        const bool on = getToggleState();
        if (on)
        {
            const float pulse = 0.5f + 0.5f * std::sin (phase);
            g.setGradientFill (juce::ColourGradient (col::frost.withAlpha (0.35f + 0.15f * pulse), c.getCentreX(), c.getCentreY(),
                                                     col::frost.withAlpha (0.0f), c.getRight() + 8, c.getCentreY(), true));
            g.fillEllipse (c.expanded (8.0f));
        }
        g.setColour (on ? juce::Colour (0xff1d2a30) : (over ? col::panelHi : col::panel));
        g.fillEllipse (c);
        g.setColour (on ? col::frost : (down ? col::dim : col::line));
        g.drawEllipse (c.reduced (0.75f), on ? 2.0f : 1.2f);
        // six-fold crystal glyph
        const auto ctr = c.getCentre();
        const float rr = d * 0.2f;
        g.setColour (on ? col::frost : col::dim);
        for (int i = 0; i < 6; ++i)
        {
            const float a = juce::MathConstants<float>::twoPi * (float) i / 6.0f + (on ? phase * 0.05f : 0.0f);
            const juce::Point<float> tip (ctr.x + rr * std::sin (a), ctr.y - 6.0f - rr * std::cos (a));
            g.drawLine ({ { ctr.x, ctr.y - 6.0f }, tip }, 1.4f);
            const juce::Point<float> mid (ctr.x + rr * 0.6f * std::sin (a), ctr.y - 6.0f - rr * 0.6f * std::cos (a));
            g.drawLine ({ mid, { mid.x + 4.0f * std::sin (a + 0.9f), mid.y - 4.0f * std::cos (a + 0.9f) } }, 1.0f);
        }
        g.setFont (font (12.0f, true, 0.3f));
        g.drawText ("FREEZE", c.withTrimmedTop (d * 0.58f).toNearestInt(), juce::Justification::centredTop);
    }
};

//==============================================================================
class PresetButton : public juce::Button
{
public:
    PresetButton() : juce::Button ("preset") { setTooltip ("Browse factory and user presets"); }
    void set (const juce::String& cat, const juce::String& nm) { if (cat != category || nm != name) { category = cat; name = nm; repaint(); } }
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (over ? col::panelHi : col::panel); g.fillRoundedRectangle (r, 5.0f);
        g.setColour (down ? col::dim : col::line); g.drawRoundedRectangle (r, 5.0f, 1.0f);
        auto t = getLocalBounds().reduced (12, 0);
        juce::Path arr; const float ax = (float) t.getRight() - 4.0f, ay = (float) getHeight() * 0.5f;
        arr.addTriangle (ax - 3.5f, ay - 1.5f, ax + 3.5f, ay - 1.5f, ax, ay + 2.5f);
        g.setColour (col::dim); g.fillPath (arr);
        t.removeFromRight (14);
        if (category.isNotEmpty())
        {
            g.setFont (font (9.0f, true, 0.2f)); g.setColour (col::dim);
            const int cw = juce::roundToInt (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), category)) + 10;
            g.drawText (category, t.removeFromLeft (std::min (cw, t.getWidth() / 2)), juce::Justification::centredLeft);
        }
        g.setFont (font (13.5f, true, 0.05f)); g.setColour (col::text);
        g.drawFittedText (name, t, category.isNotEmpty() ? juce::Justification::centredLeft : juce::Justification::centred, 1, 0.8f);
    }
private:
    juce::String category, name;
};

//==============================================================================
class EngineSelector : public juce::Component
{
public:
    std::function<void (int)> onSelect;
    void setSelected (int e) { if (e != sel) { sel = e; repaint(); } }
    void paint (juce::Graphics& g) override
    {
        const float rowH = (float) getHeight() / 8.0f;
        for (int e = 0; e < 8; ++e)
        {
            auto r = juce::Rectangle<float> (0, rowH * e, (float) getWidth(), rowH).reduced (0, 2.0f);
            const auto c = engineColour (e);
            const bool s = e == sel, h = e == hover;
            if (s || h)
            {
                g.setColour (s ? c.withAlpha (0.10f) : col::panelHi.withAlpha (0.6f));
                g.fillRoundedRectangle (r, 6.0f);
            }
            if (s) { g.setColour (c); g.fillRoundedRectangle (r.getX(), r.getY() + 8, 3.0f, r.getHeight() - 16, 1.5f); }
            g.setColour (s ? c : col::dim);
            g.setFont (font (11.0f, true, 0.1f));
            g.drawText (juce::String (e + 1).paddedLeft ('0', 2), r.withTrimmedLeft (12).withWidth (24).toNearestInt(), juce::Justification::centredLeft);
            g.setColour (s ? col::text : col::text.withAlpha (0.7f));
            g.setFont (font (13.5f, true, 0.18f));
            g.drawText (engineNames()[e], r.withTrimmedLeft (40).withTrimmedBottom (r.getHeight() * 0.42f).toNearestInt(), juce::Justification::bottomLeft);
            g.setColour (s ? col::dim.brighter (0.2f) : col::faint.brighter (0.25f));
            g.setFont (font (10.5f));
            g.drawText (engineBlurbs()[e], r.withTrimmedLeft (40).withTrimmedTop (r.getHeight() * 0.58f).toNearestInt(), juce::Justification::topLeft);
        }
    }
    void mouseMove (const juce::MouseEvent& e) override { const int h = juce::jlimit (0, 7, (int) (e.y * 8 / std::max (1, getHeight()))); if (h != hover) { hover = h; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override { if (onSelect) onSelect (juce::jlimit (0, 7, (int) (e.y * 8 / std::max (1, getHeight())))); }
private:
    int sel = 0, hover = -1;
};

//==============================================================================
class Meter : public juce::Component
{
public:
    explicit Meter (const juce::String& t) : title (t) {}
    void setLevel (float l, float r) { lv = l; rv = r; repaint(); }
    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        auto lab = b.removeFromBottom (14);
        g.setColour (col::dim); g.setFont (font (9.5f, true, 0.15f));
        g.drawText (title, lab, juce::Justification::centred);
        const float w = (b.getWidth() - 3.0f) * 0.5f;
        for (int ch = 0; ch < 2; ++ch)
        {
            auto bar = juce::Rectangle<float> (b.getX() + ch * (w + 3.0f), b.getY(), w, b.getHeight());
            g.setColour (col::panel); g.fillRoundedRectangle (bar, 2.0f);
            const float db = juce::Decibels::gainToDecibels (ch == 0 ? lv : rv, -60.0f);
            const float f = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 63.0f);
            auto fill = bar.withTrimmedTop (bar.getHeight() * (1.0f - f));
            g.setColour (db > -1.0f ? col::warn : (db > -9.0f ? col::spore : col::lichen.withAlpha (0.85f)));
            g.fillRoundedRectangle (fill, 2.0f);
        }
    }
private:
    juce::String title; float lv = 0, rv = 0;
};
} // namespace mus::ui
