// MUSCINAE — advanced screen: engine detail, modulation, rhythm, feedback, randomisation
#pragma once
#include "Widgets.h"

namespace mus::ui
{
class Section : public juce::Component
{
public:
    explicit Section (const juce::String& t) : title (t) {}
    void paint (juce::Graphics& g) override
    {
        g.setColour (col::panel.withAlpha (0.55f));
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.0f);
        g.setColour (col::dim); g.setFont (font (10.5f, true, 0.3f));
        g.drawText (title, getLocalBounds().reduced (12, 6).removeFromTop (14), juce::Justification::topLeft);
    }
    juce::String title;
};

class Combo : public juce::Component
{
public:
    Combo (juce::AudioProcessorValueTreeState& st, const juce::String& pid, const juce::String& t) : title (t)
    {
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (st.getParameter (pid))) box.addItemList (c->choices, 1);
        addAndMakeVisible (box);
        att = std::make_unique<CA> (st, pid, box);
    }
    void resized() override { auto b = getLocalBounds(); b.removeFromTop (title.isEmpty() ? 0 : 15); box.setBounds (b.removeFromTop (24)); }
    void paint (juce::Graphics& g) override
    {
        if (title.isEmpty()) return;
        g.setColour (col::text.withAlpha (0.85f)); g.setFont (font (10.5f, false, 0.06f));
        g.drawText (title.toUpperCase(), getLocalBounds().removeFromTop (14), juce::Justification::centredLeft);
    }
    juce::ComboBox box; std::unique_ptr<CA> att; juce::String title;
};

class Toggle : public juce::Component
{
public:
    Toggle (juce::AudioProcessorValueTreeState& st, const juce::String& pid, const juce::String& t) : btn (t)
    {
        addAndMakeVisible (btn); att = std::make_unique<BA> (st, pid, btn);
    }
    void resized() override { btn.setBounds (getLocalBounds()); }
    juce::ToggleButton btn; std::unique_ptr<BA> att;
};

//==============================================================================
class AdvancedPanel : public juce::Component, private juce::Timer
{
public:
    explicit AdvancedPanel (Processor& p) : proc (p), st (p.apvts)
    {
        static const char* tabs[] = { "ENGINE", "MODULATION", "RHYTHM", "FEEDBACK", "RANDOM" };
        for (int i = 0; i < 5; ++i)
        {
            auto* b = tabButtons.add (new juce::TextButton (tabs[i]));
            b->setClickingTogglesState (true);
            b->setRadioGroupId (77);
            b->onClick = [this, i] { showTab (i); };
            addAndMakeVisible (b);
        }

        // ---- ENGINE tab: one page per engine
        struct Def { int d; const char* name; bool bip; };
        static const std::vector<std::vector<Def>> defs = {
            { { P_POSITION, "Position", false }, { P_POSRAND, "Pos Random", false }, { P_PITCHRAND, "Pitch Random", false }, { P_REVERSE, "Reverse", false },
              { P_DISPERSE, "Dispersion", false }, { P_ENVELOPE, "Envelope", false }, { P_CLOCKED, "Clocked", false } },
            { { F_REPEAT, "Repeat", false }, { F_SKIP, "Skip", false }, { F_SHUFFLE, "Shuffle", false }, { F_REVERSE, "Reverse", false },
              { F_RATCHET, "Ratchet", false }, { F_GATE, "Gate", false } },
            { { H_VOICES, "Voices", false }, { H_FEEDBACK, "Feedback", false }, { H_DIFFUSION, "Diffusion", false }, { H_DAMPING, "Damping", false },
              { H_WINDOW, "Window", false }, { H_SHIMMER, "Shimmer", false } },
            { { M_HEADS, "Heads", false }, { M_SPEED, "Speed", true }, { M_REVERSE, "Reverse", false }, { M_DEGRADE, "Degrade", false },
              { M_JUMP, "Jumps", false }, { M_SPREAD, "Head Spread", false } },
            { { C_TAPS, "Taps", false }, { C_SPACING, "Spacing", false }, { C_TAPPITCH, "Tap Pitch", false }, { C_FEEDBACK, "Feedback", false },
              { C_PINGPONG, "Ping-Pong", false }, { C_JITTER, "Jitter", false } },
            { { S_SMEAR, "Smear", false }, { S_SHIFT, "Shift", true }, { S_SCRAMBLE, "Scramble", false }, { S_DECAY, "Decay", false },
              { S_MORPH, "Freeze Morph", false }, { S_BLUR, "Blur", false } },
            { { B_TAIL, "Tail", false }, { B_EVOLVE, "Evolve", false }, { B_DIFFUSE, "Pitch Diffuse", false }, { B_TONE, "Darkness", false },
              { B_DEPTH, "Depth", false }, { B_HARMONY, "Harmony", false } },
            { { X_LOOPS, "Micro-Loops", false }, { X_BITS, "Bit Crush", false }, { X_RATE, "Downsample", false }, { X_SLICE, "Transient", false },
              { X_JUMPS, "Pitch Jumps", false }, { X_DROP, "Dropouts", false } } };
        static const char* notes[] = {
            "Grains are drawn from the last seconds of audio. SIZE = grain length (5-500 ms), DENSITY = grains per second (or bursts per step when Clocked). "
            "MOTION scans the position, CHAOS adds pitch, position and timing randomness, SPACE spreads grains across the stereo field.",
            "A 16-step probabilistic slice sequencer on the global DIVISION grid. DENSITY = chance a step is transformed, SIZE = slice length, "
            "CHAOS mutates the pattern each bar. Pattern seed lives on the RHYTHM tab.",
            "Echoes travel through pitch shifters inside a diffused feedback loop. SIZE picks the echo time (1/16 .. 1 bar), DENSITY adds an extra tap and diffusion, "
            "CHAOS detunes the voices. FREEZE turns the loop into a lossless, slowly diffusing hold.",
            "Tape heads wander through up to 10 s of memory. PITCH and Speed set tape speed, SIZE the memory length, DENSITY how often heads jump "
            "(on clock steps), MOTION adds wow & flutter.",
            "Up to 16 rhythmic granular taps over a feedback memory. Tap times follow the global DIVISION, SIZE = grain length, DENSITY = grain overlap "
            "(sparse = granular echoes, dense = smooth pitched repeats).",
            "Phase-vocoder spectra. DENSITY gates weak partials, SIZE stretches smear time, MOTION speeds up bin modulation, SPACE decorrelates the channels. "
            "With FREEZE held, Freeze Morph blends the frozen spectrum with live input.",
            "Long, soft grains from deep memory feed a modulated reverb network. Evolve makes density and grain length wander; Harmony sets the pitch set grains choose from.",
            "Events fire on the clock (DENSITY = subdivisions per step) with probability set by CHAOS. Transient slicing captures and loops attacks. "
            "Bit Crush and Downsample are continuous; crush bursts appear randomly." };
        static const char* maps[kNumEngines][6] = {
            { "grain length 5-500 ms", "grains / second", "position scan, micro-detune", "stereo dispersion", "grain transposition", "pitch, position & timing randomness" },
            { "slice length (1/8 .. 1 step)", "chance a step is transformed", "slice start jitter", "slice panning", "slice transposition", "pattern mutation, shuffle depth" },
            { "echo time (1/16 .. 1 bar)", "extra tap + diffusion", "shifter window wobble", "voice spread", "transposes every voice", "voice detune drift" },
            { "memory length 0.1-10 s", "jump rate", "wow & flutter depth", "head panning", "tape speed", "jump & reverse probability" },
            { "grain length 20-400 ms", "grain overlap (sparse - smooth)", "per-grain detune", "random tap panning", "base transposition", "reverse grains, envelope variety" },
            { "smear time scale", "partial gate (sparse - full)", "bin-modulation speed, frozen wobble", "L/R bin decorrelation", "spectral shift", "scramble amount, phase jitter" },
            { "grain length 80-1500 ms", "cloud density", "evolution & reverb modulation", "width + reverb size", "base transposition", "pitch diffusion, reversals" },
            { "micro-loop length 5-250 ms", "events per step (1-4)", "crush wander", "event panning", "loop transposition", "event probability & intensity" } };
        for (int e = 0; e < kNumEngines; ++e)
        {
            juce::String m;
            static const char* mn[6] = { "SIZE", "DENSITY", "MOTION", "SPACE", "PITCH", "CHAOS" };
            for (int k = 0; k < 6; ++k) m << mn[k] << "\t" << maps[e][k] << "\n";
            macroMaps.add (m);
        }
        for (int e = 0; e < kNumEngines; ++e)
        {
            auto* page = enginePages.add (new Section (engineNames()[e] + "  /  " + engineBlurbs()[e]));
            addChildComponent (page);
            auto& list = engineKnobs.emplace_back();
            for (auto& d : defs[(size_t) e])
            {
                list.push_back (std::make_unique<Knob> (st, detailId (d.d), d.name, false, engineColour (e), d.bip));
                page->addAndMakeVisible (*list.back());
            }
            auto* lab = engineNotes.add (new juce::Label ({}, notes[e]));
            lab->setFont (font (11.5f)); lab->setColour (juce::Label::textColourId, col::dim);
            lab->setJustificationType (juce::Justification::topLeft);
            page->addAndMakeVisible (lab);
        }

        // ---- MODULATION tab
        modSources = std::make_unique<Section> ("SOURCES");
        modMatrix = std::make_unique<Section> ("MATRIX");
        addChildComponent (*modSources); addChildComponent (*modMatrix);
        auto addK = [this] (juce::Component& parent, const juce::String& pid, const juce::String& n, juce::Colour c, bool bip = false)
        {
            owned.push_back (std::make_unique<Knob> (st, pid, n, false, c, bip));
            parent.addAndMakeVisible (*owned.back()); return owned.back().get();
        };
        auto addC = [this] (juce::Component& parent, const juce::String& pid, const juce::String& n)
        {
            combos.push_back (std::make_unique<Combo> (st, pid, n)); parent.addAndMakeVisible (*combos.back()); return combos.back().get();
        };
        auto addT = [this] (juce::Component& parent, const juce::String& pid, const juce::String& n)
        {
            toggles.push_back (std::make_unique<Toggle> (st, pid, n)); parent.addAndMakeVisible (*toggles.back()); return toggles.back().get();
        };
        l1Rate = addK (*modSources, id::lfo1Rate, "LFO 1 Rate", col::lichen);
        l1Shape = addC (*modSources, id::lfo1Shape, "");
        l1Sync = addT (*modSources, id::lfo1Sync, "Sync");
        l1Div = addC (*modSources, id::lfo1Div, "");
        l2Rate = addK (*modSources, id::lfo2Rate, "LFO 2 Rate", col::lichen);
        l2Shape = addC (*modSources, id::lfo2Shape, "");
        l2Sync = addT (*modSources, id::lfo2Sync, "Sync");
        l2Div = addC (*modSources, id::lfo2Div, "");
        driftK = addK (*modSources, id::driftRate, "Drift Rate", col::spore);
        shDivC = addC (*modSources, id::shDiv, "S&H Clock");
        shSlewK = addK (*modSources, id::shSlew, "S&H Slew", col::spore);
        envA = addK (*modSources, id::envAttack, "Env Attack", col::frost);
        envR = addK (*modSources, id::envRelease, "Env Release", col::frost);
        envS = addK (*modSources, id::envSens, "Env Sens", col::frost);
        for (int i = 0; i < kNumSlots; ++i)
        {
            slotSrc[i] = addC (*modMatrix, id::modSrc (i), "");
            slotDst[i] = addC (*modMatrix, id::modDst (i), "");
            auto& s = slotAmt[i];
            s.setSliderStyle (juce::Slider::LinearHorizontal);
            s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            s.getProperties().set ("bipolar", true);
            s.getProperties().set ("accent", (juce::int64) col::spore.getARGB());
            s.setDoubleClickReturnValue (true, 0.0);
            modMatrix->addAndMakeVisible (s);
            slotAtt[i] = std::make_unique<SA> (st, id::modAmt (i), s);
        }

        // ---- RHYTHM tab
        rhythm = std::make_unique<Section> ("CLOCK & PATTERN");
        addChildComponent (*rhythm);
        syncT = addT (*rhythm, id::sync, "Follow host tempo");
        bpmK = addK (*rhythm, id::bpm, "Internal BPM", col::spore);
        divC = addC (*rhythm, id::division, "Division");
        swingK = addK (*rhythm, id::swing, "Swing", col::spore);
        humK = addK (*rhythm, id::humanize, "Humanize", col::spore);
        probK = addK (*rhythm, id::probability, "Probability", col::spore);
        patK = addK (*rhythm, id::pattern, "Pattern", col::spore);
        pmC = addC (*rhythm, id::pitchMode, "Pitch Quantise");
        toneK = addK (*rhythm, id::tone, "Wet Tone", col::lichen, true);
        newPattern.setButtonText ("NEW PATTERN");
        newPattern.onClick = [this]
        {
            auto* prm = st.getParameter (id::pattern);
            prm->beginChangeGesture(); prm->setValueNotifyingHost (juce::Random::getSystemRandom().nextFloat()); prm->endChangeGesture();
        };
        rhythm->addAndMakeVisible (newPattern);

        // ---- FEEDBACK tab
        feedback = std::make_unique<Section> ("FEEDBACK LOOP");
        addChildComponent (*feedback);
        fbAmt = addK (*feedback, id::fbAmount, "Amount", col::warn);
        fbRoute = addC (*feedback, id::fbRoute, "Route");
        fbTone = addK (*feedback, id::fbTone, "Tone", col::warn, true);
        fbDrive = addK (*feedback, id::fbDrive, "Saturation", col::warn);
        fbDiff = addK (*feedback, id::fbDiffuse, "Diffusion", col::warn);
        fbInfo.setText ("Processed sound is fed back into the active engine's input (and its memory) through a tone filter, "
                        "saturation, the chosen route and a diffuser. A stability governor keeps the loop below about -8 dBFS RMS, "
                        "so even 100% feedback blooms instead of running away.", juce::dontSendNotification);
        fbInfo.setFont (font (11.5f)); fbInfo.setColour (juce::Label::textColourId, col::dim); fbInfo.setJustificationType (juce::Justification::topLeft);
        feedback->addAndMakeVisible (fbInfo);

        // ---- RANDOM tab
        random = std::make_unique<Section> ("INSPIRATION");
        addChildComponent (*random);
        for (int i = 0; i < kNumLocks; ++i)
        {
            auto* t = lockButtons.add (new juce::ToggleButton (lockNames()[i]));
            t->getProperties().set ("accent", (juce::int64) col::spore.getARGB());
            t->setToggleState (proc.locks[i].load(), juce::dontSendNotification);
            t->onClick = [this, i, t] { proc.locks[i].store (t->getToggleState()); };
            random->addAndMakeVisible (t);
        }
        randInfo.setText ("Locked groups are never touched by INSPIRATION. SUBTLE nudges the current sound; EXPERIMENTAL may switch engines, "
                          "re-routes two modulation slots and re-rolls the rhythm; EXTREME goes anywhere, but feedback, crush and "
                          "level stay inside musical, stable bounds. Output level is never randomised.", juce::dontSendNotification);
        randInfo.setFont (font (11.5f)); randInfo.setColour (juce::Label::textColourId, col::dim); randInfo.setJustificationType (juce::Justification::topLeft);
        random->addAndMakeVisible (randInfo);

        tabButtons[0]->setToggleState (true, juce::dontSendNotification);
        showTab (0);
        startTimerHz (20);
    }

    void setEngine (int e) { if (e != engine) { engine = e; if (tab == 0) showTab (0); } }

    void paint (juce::Graphics& g) override
    {
        g.setColour (juce::Colour (0xff0e0f11).withAlpha (0.7f));
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 10.0f);
    }

    void resized() override
    {
        auto b = getLocalBounds().reduced (10);
        auto tabsR = b.removeFromTop (26);
        const int tw = tabsR.getWidth() / 5;
        for (auto* t : tabButtons) t->setBounds (tabsR.removeFromLeft (tw).reduced (2, 0));
        b.removeFromTop (8);
        content = b;

        // engine pages: 7 knobs max in a row + notes
        for (int e = 0; e < kNumEngines; ++e)
        {
            enginePages[e]->setBounds (b);
            auto r = enginePages[e]->getLocalBounds().reduced (10, 10);
            r.removeFromTop (22);
            auto row = r.removeFromTop (100);
            auto& list = engineKnobs[(size_t) e];
            const int kw = row.getWidth() / std::max (1, (int) list.size());
            for (auto& k : list) k->setBounds (row.removeFromLeft (kw).withSizeKeepingCentre (std::min (kw, 84), 100));
            r.removeFromTop (10);
            engineNotes[e]->setBounds (r.removeFromTop (64).reduced (6, 0));
        }

        // modulation
        {
            auto left = b; auto right = left.removeFromRight (b.getWidth() / 2 + 20); left.removeFromRight (8);
            modSources->setBounds (left); modMatrix->setBounds (right);
            auto r = modSources->getLocalBounds().reduced (10, 8); r.removeFromTop (20);
            auto lfoRow = [&] (Knob* k, Combo* shape, Toggle* sync, Combo* div)
            {
                auto row = r.removeFromTop (78);
                k->setBounds (row.removeFromLeft (70));
                row.removeFromLeft (6);
                auto col2 = row.reduced (0, 8);
                shape->setBounds (col2.removeFromTop (26).withWidth (110));
                col2.removeFromTop (6);
                auto bottom = col2.removeFromTop (26);
                sync->setBounds (bottom.removeFromLeft (60));
                div->setBounds (bottom.withWidth (78));
            };
            lfoRow (l1Rate, l1Shape, l1Sync, l1Div);
            lfoRow (l2Rate, l2Shape, l2Sync, l2Div);
            auto row = r.removeFromTop (78);
            const int w = row.getWidth() / 3;
            driftK->setBounds (row.removeFromLeft (w));
            shDivC->setBounds (row.removeFromLeft (w).reduced (4, 14));
            shSlewK->setBounds (row);
            row = r.removeFromTop (78);
            envA->setBounds (row.removeFromLeft (w)); envR->setBounds (row.removeFromLeft (w)); envS->setBounds (row);

            auto m = modMatrix->getLocalBounds().reduced (10, 8); m.removeFromTop (24);
            meterArea = {};
            const int rh = std::min (46, m.getHeight() / kNumSlots);
            for (int i = 0; i < kNumSlots; ++i)
            {
                auto rr = m.removeFromTop (rh).reduced (0, 6);
                slotSrc[i]->setBounds (rr.removeFromLeft (80)); rr.removeFromLeft (4);
                slotDst[i]->setBounds (rr.removeFromLeft (80)); rr.removeFromLeft (8);
                slotAmt[i].setBounds (rr);
            }
        }

        // rhythm
        {
            rhythm->setBounds (b);
            auto r = rhythm->getLocalBounds().reduced (12, 8); r.removeFromTop (24);
            auto top = r.removeFromTop (30);
            syncT->setBounds (top.removeFromLeft (170));
            divC->setBounds (top.removeFromLeft (110).withTrimmedTop (-15).withHeight (40));
            top.removeFromLeft (16);
            pmC->setBounds (top.removeFromLeft (110).withTrimmedTop (-15).withHeight (40));
            top.removeFromLeft (16);
            newPattern.setBounds (top.removeFromLeft (120).reduced (0, 2));
            r.removeFromTop (22);
            auto row = r.removeFromTop (100);
            const int w = row.getWidth() / 6;
            for (auto* k : { bpmK, swingK, humK, probK, patK, toneK }) k->setBounds (row.removeFromLeft (w).withSizeKeepingCentre (std::min (w, 86), 100));
        }
        // feedback
        {
            feedback->setBounds (b);
            auto r = feedback->getLocalBounds().reduced (12, 8); r.removeFromTop (24);
            auto row = r.removeFromTop (100);
            const int w = row.getWidth() / 5;
            fbAmt->setBounds (row.removeFromLeft (w).withSizeKeepingCentre (std::min (w, 86), 100));
            fbRoute->setBounds (row.removeFromLeft (w).reduced (6, 28));
            for (auto* k : { fbTone, fbDrive, fbDiff }) k->setBounds (row.removeFromLeft (w).withSizeKeepingCentre (std::min (w, 86), 100));
            r.removeFromTop (12);
            governorArea = r.removeFromTop (26).reduced (8, 4).translated (feedback->getX(), feedback->getY());
            r.removeFromTop (6);
            fbInfo.setBounds (r.removeFromTop (80).reduced (6, 0));
        }
        // random
        {
            random->setBounds (b);
            auto r = random->getLocalBounds().reduced (14, 8); r.removeFromTop (26);
            auto grid = r.removeFromTop (130);
            const int cw = grid.getWidth() / 3, chh = 30;
            for (int i = 0; i < kNumLocks; ++i)
                lockButtons[i]->setBounds (grid.getX() + (i % 3) * cw, grid.getY() + (i / 3) * chh, cw - 8, chh - 6);
            r.removeFromTop (10);
            randInfo.setBounds (r.removeFromTop (90));
        }
    }

    void paintOverChildren (juce::Graphics& g) override
    {
        if (tab == 0)
        {
            auto pb = enginePages[engine]->getBounds();
            auto r = juce::Rectangle<int> (pb.getX() + 16, pb.getY() + 212, pb.getWidth() - 32, pb.getBottom() - pb.getY() - 222);
            g.setColour (col::dim); g.setFont (font (9.5f, true, 0.3f));
            g.drawText ("WHAT THE MACROS DO HERE", r.removeFromTop (16), juce::Justification::centredLeft);
            const auto lines = juce::StringArray::fromLines (macroMaps[engine]);
            const int colW = r.getWidth() / 2;
            for (int k = 0; k < 6; ++k)
            {
                auto cell = juce::Rectangle<int> (r.getX() + (k / 3) * colW, r.getY() + 4 + (k % 3) * 24, colW - 10, 22);
                const auto parts = juce::StringArray::fromTokens (lines[k], "\t", "");
                g.setColour (col::panelHi.withAlpha (0.7f)); g.fillRoundedRectangle (cell.toFloat(), 4.0f);
                g.setColour (engineColour (engine)); g.setFont (font (10.0f, true, 0.2f));
                g.drawText (parts[0], cell.withWidth (70).withTrimmedLeft (8), juce::Justification::centredLeft);
                g.setColour (col::text.withAlpha (0.85f)); g.setFont (font (11.0f));
                g.drawText (parts[1], cell.withTrimmedLeft (78), juce::Justification::centredLeft);
            }
        }
        // live source meters next to the modulation matrix rows
        if (tab == 1)
        {
            auto src = modSources->getBounds();
            const juce::String names[] = { "L1", "L2", "DR", "SH", "EN" };
            auto strip = juce::Rectangle<int> (src.getRight() - 112, src.getY() + 8, 100, 12);
            for (int i = 0; i < 5; ++i)
            {
                const float v = proc.modValue[i + 1].load();
                auto cell = strip.removeFromLeft (20).toFloat().reduced (2, 0);
                g.setColour (col::line); g.fillRect (cell);
                g.setColour (col::spore.withAlpha (0.85f));
                const float mid = cell.getCentreX();
                const float px = cell.getX() + (i == 4 ? v : 0.5f + 0.5f * v) * cell.getWidth();
                g.fillRect (juce::Rectangle<float>::leftTopRightBottom (std::min (i == 4 ? cell.getX() : mid, px), cell.getY(), std::max (i == 4 ? cell.getX() : mid, px), cell.getBottom()));
                g.setColour (col::dim); g.setFont (font (8.0f, true));
                g.drawText (names[i], cell.translated (0, 11).toNearestInt(), juce::Justification::centred);
            }
        }
        if (tab == 3)
        {
            const float gv = proc.fbGovernor.load();
            auto r = governorArea.toFloat();
            g.setColour (col::dim); g.setFont (font (10.0f, true, 0.2f));
            g.drawText ("STABILITY GOVERNOR", r.removeFromLeft (150), juce::Justification::centredLeft);
            g.setColour (col::line); g.fillRoundedRectangle (r.withHeight (6).withCentre (r.getCentre()), 3.0f);
            g.setColour (gv < 0.7f ? col::warn : col::lichen);
            g.fillRoundedRectangle (r.withHeight (6).withCentre (r.getCentre()).withWidth (r.getWidth() * juce::jlimit (0.0f, 1.0f, gv)), 3.0f);
        }
    }

private:
    void showTab (int t)
    {
        tab = t;
        for (int e = 0; e < kNumEngines; ++e) enginePages[e]->setVisible (t == 0 && e == engine);
        modSources->setVisible (t == 1); modMatrix->setVisible (t == 1);
        rhythm->setVisible (t == 2); feedback->setVisible (t == 3); random->setVisible (t == 4);
        for (int i = 0; i < kNumLocks; ++i) lockButtons[i]->setToggleState (proc.locks[i].load(), juce::dontSendNotification);
        repaint();
    }
    void timerCallback() override
    {
        if (tab == 1 || tab == 3) repaint();
        if (tab == 4) for (int i = 0; i < kNumLocks; ++i) lockButtons[i]->setToggleState (proc.locks[i].load(), juce::dontSendNotification);
    }

    Processor& proc; juce::AudioProcessorValueTreeState& st;
    juce::OwnedArray<juce::TextButton> tabButtons;
    juce::OwnedArray<Section> enginePages; std::vector<std::vector<std::unique_ptr<Knob>>> engineKnobs; juce::OwnedArray<juce::Label> engineNotes;
    std::unique_ptr<Section> modSources, modMatrix, rhythm, feedback, random;
    std::vector<std::unique_ptr<Knob>> owned; std::vector<std::unique_ptr<Combo>> combos; std::vector<std::unique_ptr<Toggle>> toggles;
    Knob *l1Rate {}, *l2Rate {}, *driftK {}, *shSlewK {}, *envA {}, *envR {}, *envS {}, *bpmK {}, *swingK {}, *humK {}, *probK {}, *patK {}, *toneK {};
    Knob *fbAmt {}, *fbTone {}, *fbDrive {}, *fbDiff {};
    Combo *l1Shape {}, *l1Div {}, *l2Shape {}, *l2Div {}, *shDivC {}, *divC {}, *pmC {}, *fbRoute {};
    Toggle *l1Sync {}, *l2Sync {}, *syncT {};
    Combo* slotSrc[kNumSlots] {}; Combo* slotDst[kNumSlots] {};
    juce::Slider slotAmt[kNumSlots]; std::unique_ptr<SA> slotAtt[kNumSlots];
    juce::TextButton newPattern; juce::Label fbInfo, randInfo;
    juce::OwnedArray<juce::ToggleButton> lockButtons;
    juce::Rectangle<int> content, meterArea, governorArea;
    juce::StringArray macroMaps;
    int tab = 0, engine = 0;
};
} // namespace mus::ui
