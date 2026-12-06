// MUSCINAE — factory presets, user presets, INSPIRATION randomiser
#include "PluginProcessor.h"

namespace mus
{
const juce::StringArray& presetCategories()
{
    static juce::StringArray s { "Ambient Landscapes", "Rhythmic Glitches", "Granular Percussion", "Cinematic Textures",
                                 "Experimental Drones", "Melodic Fragments", "Tape & Memory", "Unpredictable Chaos" };
    return s;
}

// engine indices
enum { PARTICLE, FRAGMENTS, HALO, MEMORY, CASCADE, SPECTRAL, BLOOM, CHAOS };
// division indices: 1/64=0 1/32T=1 1/32=2 1/16T=3 1/16=4 1/16D=5 1/8T=6 1/8=7 1/8D=8 1/4T=9 1/4=10 1/4D=11 1/2=12 1/2D=13 1Bar=14 2Bars=15 4Bars=16

const std::vector<FactoryPreset>& factoryPresets()
{
    static const std::vector<FactoryPreset> list = {
        // ---------------- Ambient Landscapes
        { "Lichen Fog", "Ambient Landscapes", { { "engine", BLOOM }, { "size", 0.6f }, { "density", 0.45f }, { "motion", 0.35f }, { "space", 0.75f },
            { "chaos", 0.15f }, { "mix", 0.55f }, { "b_tail", 0.7f }, { "b_evolve", 0.6f }, { "b_harmony", 1 }, { "b_tone", 0.4f }, { "b_depth", 0.5f } } },
        { "Moss Cathedral", "Ambient Landscapes", { { "engine", HALO }, { "size", 0.65f }, { "density", 0.4f }, { "space", 0.8f }, { "mix", 0.5f },
            { "h_voices", 7 }, { "h_feedback", 0.78f }, { "h_diffusion", 0.8f }, { "h_damping", 0.45f }, { "h_shimmer", 0.7f },
            { "fbAmount", 0.15f }, { "fbRoute", 1 } } },
        { "Morning Dew", "Ambient Landscapes", { { "engine", PARTICLE }, { "size", 0.62f }, { "density", 0.62f }, { "motion", 0.45f }, { "space", 0.7f },
            { "mix", 0.5f }, { "p_posRand", 0.45f }, { "p_pitchRand", 0.25f }, { "p_reverse", 0.3f }, { "p_envelope", 0.1f },
            { "mod3Src", 2 }, { "mod3Dst", 0 }, { "mod3Amt", 0.2f } } },
        { "Slow Spores", "Ambient Landscapes", { { "engine", SPECTRAL }, { "size", 0.6f }, { "density", 0.7f }, { "motion", 0.3f }, { "space", 0.7f },
            { "mix", 0.6f }, { "s_smear", 0.7f }, { "s_decay", 0.6f }, { "s_blur", 0.35f }, { "s_scramble", 0.2f } } },

        // ---------------- Rhythmic Glitches
        { "Broken Lattice", "Rhythmic Glitches", { { "engine", FRAGMENTS }, { "division", 4 }, { "size", 0.55f }, { "density", 0.7f }, { "chaos", 0.35f },
            { "mix", 0.8f }, { "space", 0.35f }, { "f_repeat", 0.5f }, { "f_skip", 0.25f }, { "f_shuffle", 0.4f }, { "f_reverse", 0.2f },
            { "f_ratchet", 0.45f }, { "f_gate", 0.85f } } },
        { "Stutter Garden", "Rhythmic Glitches", { { "engine", FRAGMENTS }, { "division", 7 }, { "size", 0.35f }, { "density", 0.6f }, { "mix", 0.7f },
            { "f_repeat", 0.8f }, { "f_ratchet", 0.6f }, { "f_skip", 0.05f }, { "f_shuffle", 0.1f }, { "f_reverse", 0.1f },
            { "mod3Src", 4 }, { "mod3Dst", 4 }, { "mod3Amt", 0.3f }, { "shDiv", 12 } } },
        { "Data Moss", "Rhythmic Glitches", { { "engine", CHAOS }, { "division", 4 }, { "size", 0.35f }, { "density", 0.6f }, { "chaos", 0.55f },
            { "mix", 0.75f }, { "x_loops", 0.6f }, { "x_jumps", 0.5f }, { "x_drop", 0.25f }, { "x_bits", 0.25f }, { "x_rate", 0.15f }, { "x_slice", 0.4f } } },
        { "Skip Signal", "Rhythmic Glitches", { { "engine", FRAGMENTS }, { "division", 4 }, { "swing", 0.4f }, { "humanize", 0.3f }, { "density", 0.75f },
            { "size", 0.45f }, { "mix", 0.85f }, { "f_skip", 0.55f }, { "f_repeat", 0.3f }, { "f_shuffle", 0.2f }, { "f_ratchet", 0.15f }, { "f_gate", 0.5f } } },

        // ---------------- Granular Percussion
        { "Seed Rattle", "Granular Percussion", { { "engine", PARTICLE }, { "p_clocked", 1 }, { "division", 4 }, { "size", 0.3f }, { "density", 0.5f },
            { "p_envelope", 0.75f }, { "p_pitchRand", 0.5f }, { "p_disperse", 0.8f }, { "p_position", 0.05f }, { "mix", 0.7f } } },
        { "Pebble Swarm", "Granular Percussion", { { "engine", PARTICLE }, { "size", 0.22f }, { "density", 0.8f }, { "chaos", 0.3f }, { "space", 0.6f },
            { "p_envelope", 0.7f }, { "p_posRand", 0.7f }, { "p_pitchRand", 0.3f }, { "p_reverse", 0.1f }, { "mix", 0.6f } } },
        { "Woodpecker Taps", "Granular Percussion", { { "engine", CASCADE }, { "division", 7 }, { "size", 0.15f }, { "density", 0.2f }, { "mix", 0.6f },
            { "c_taps", 8 }, { "c_spacing", 2 }, { "c_tapPitch", 1 }, { "c_feedback", 0.2f }, { "c_pingpong", 0.9f } } },
        { "Transient Cutter", "Granular Percussion", { { "engine", CHAOS }, { "size", 0.3f }, { "density", 0.3f }, { "chaos", 0.3f }, { "mix", 0.8f },
            { "x_slice", 0.8f }, { "x_loops", 0.7f }, { "x_jumps", 0.2f }, { "x_drop", 0.1f } } },

        // ---------------- Cinematic Textures
        { "Glacier Halo", "Cinematic Textures", { { "engine", HALO }, { "size", 0.85f }, { "space", 0.85f }, { "mix", 0.55f }, { "tone", -0.2f },
            { "h_voices", 2 }, { "h_feedback", 0.85f }, { "h_damping", 0.6f }, { "h_diffusion", 0.9f }, { "h_window", 0.7f }, { "h_shimmer", 0.5f } } },
        { "Distant Machines", "Cinematic Textures", { { "engine", MEMORY }, { "size", 0.7f }, { "motion", 0.5f }, { "space", 0.6f }, { "mix", 0.6f },
            { "m_heads", 3 }, { "m_speed", -0.4f }, { "m_degrade", 0.55f }, { "m_jump", 0.15f }, { "m_spread", 0.5f },
            { "fbAmount", 0.2f }, { "fbRoute", 3 } } },
        { "Ember Rise", "Cinematic Textures", { { "engine", CASCADE }, { "size", 0.55f }, { "density", 0.75f }, { "space", 0.7f }, { "mix", 0.55f },
            { "c_taps", 12 }, { "c_spacing", 3 }, { "c_tapPitch", 4 }, { "c_feedback", 0.55f }, { "c_pingpong", 0.7f }, { "c_jitter", 0.2f } } },
        { "Sub Bloom", "Cinematic Textures", { { "engine", BLOOM }, { "pitch", 0.2f }, { "size", 0.7f }, { "density", 0.5f }, { "mix", 0.6f },
            { "b_harmony", 1 }, { "b_tail", 0.85f }, { "b_tone", 0.6f }, { "b_depth", 0.6f } } },

        // ---------------- Experimental Drones
        { "Infinite Lichen", "Experimental Drones", { { "engine", SPECTRAL }, { "density", 0.85f }, { "motion", 0.2f }, { "mix", 0.8f }, { "space", 0.6f },
            { "s_decay", 0.85f }, { "s_smear", 0.85f }, { "s_morph", 0.25f }, { "s_blur", 0.5f }, { "s_scramble", 0.1f } } },
        { "Choir of Pipes", "Experimental Drones", { { "engine", HALO }, { "size", 0.9f }, { "chaos", 0.2f }, { "mix", 0.7f }, { "space", 0.75f },
            { "h_voices", 7 }, { "h_feedback", 0.93f }, { "h_shimmer", 0.85f }, { "h_diffusion", 1.0f }, { "h_damping", 0.3f },
            { "fbAmount", 0.3f }, { "fbRoute", 2 } } },
        { "Drone Mycelium", "Experimental Drones", { { "engine", BLOOM }, { "size", 0.95f }, { "density", 0.7f }, { "motion", 0.6f }, { "mix", 0.75f },
            { "b_harmony", 3 }, { "b_tail", 1.0f }, { "b_evolve", 0.8f }, { "b_diffuse", 0.5f } } },
        { "Feedback Spiral", "Experimental Drones", { { "engine", PARTICLE }, { "size", 0.5f }, { "density", 0.5f }, { "mix", 0.6f },
            { "p_posRand", 0.5f }, { "fbAmount", 0.7f }, { "fbRoute", 2 }, { "fbTone", -0.3f }, { "fbDrive", 0.3f }, { "fbDiffuse", 0.5f } } },

        // ---------------- Melodic Fragments
        { "Fifth Bloom Echo", "Melodic Fragments", { { "engine", CASCADE }, { "division", 8 }, { "size", 0.4f }, { "density", 0.8f }, { "mix", 0.5f },
            { "c_taps", 6 }, { "c_tapPitch", 4 }, { "c_feedback", 0.3f } } },
        { "Octave Sprinkles", "Melodic Fragments", { { "engine", PARTICLE }, { "size", 0.35f }, { "density", 0.45f }, { "mix", 0.5f },
            { "p_pitchRand", 0.6f }, { "p_envelope", 0.45f }, { "p_reverse", 0.1f } } },
        { "Arp Fragments", "Melodic Fragments", { { "engine", FRAGMENTS }, { "division", 4 }, { "size", 0.4f }, { "density", 0.8f }, { "mix", 0.7f },
            { "f_repeat", 0.6f }, { "f_ratchet", 0.5f }, { "f_skip", 0.05f }, { "f_shuffle", 0.15f },
            { "mod2Src", 1 }, { "mod2Dst", 4 }, { "mod2Amt", 0.35f }, { "lfo1Sync", 1 }, { "lfo1Div", 14 }, { "lfo1Shape", 2 } } },
        { "Lullaby Tape", "Melodic Fragments", { { "engine", MEMORY }, { "pitch", 0.62f }, { "size", 0.45f }, { "mix", 0.55f },
            { "m_heads", 2 }, { "m_degrade", 0.4f }, { "m_jump", 0.3f }, { "m_spread", 0.2f } } },

        // ---------------- Tape & Memory
        { "Worn Cassette", "Tape & Memory", { { "engine", MEMORY }, { "size", 0.4f }, { "motion", 0.7f }, { "mix", 0.6f }, { "tone", -0.3f },
            { "m_heads", 1 }, { "m_degrade", 0.8f }, { "m_jump", 0.1f } } },
        { "Reverse Diary", "Tape & Memory", { { "engine", MEMORY }, { "size", 0.55f }, { "mix", 0.6f },
            { "m_heads", 2 }, { "m_reverse", 0.9f }, { "m_spread", 0.3f }, { "m_jump", 0.4f } } },
        { "Half-Speed Dreams", "Tape & Memory", { { "engine", MEMORY }, { "size", 0.8f }, { "space", 0.6f }, { "mix", 0.55f },
            { "m_heads", 3 }, { "m_speed", -1.0f }, { "m_spread", 0.4f }, { "m_degrade", 0.3f } } },
        { "Loop Archive", "Tape & Memory", { { "engine", MEMORY }, { "size", 0.6f }, { "density", 0.8f }, { "chaos", 0.3f }, { "probability", 0.8f }, { "mix", 0.65f },
            { "m_heads", 4 }, { "m_jump", 0.8f }, { "m_spread", 0.6f } } },

        // ---------------- Unpredictable Chaos
        { "Static Swarm", "Unpredictable Chaos", { { "engine", CHAOS }, { "division", 2 }, { "density", 0.9f }, { "chaos", 0.8f }, { "mix", 0.7f },
            { "x_bits", 0.55f }, { "x_rate", 0.45f }, { "x_loops", 0.5f }, { "x_jumps", 0.6f }, { "x_drop", 0.3f } } },
        { "Mutant Pollen", "Unpredictable Chaos", { { "engine", PARTICLE }, { "pitchMode", 0 }, { "size", 0.3f }, { "density", 0.7f }, { "chaos", 0.85f }, { "mix", 0.6f },
            { "p_pitchRand", 0.9f }, { "p_reverse", 0.5f }, { "p_posRand", 0.9f }, { "mod3Src", 4 }, { "mod3Dst", 0 }, { "mod3Amt", 0.4f }, { "shDiv", 7 } } },
        { "Spectral Shatter", "Unpredictable Chaos", { { "engine", SPECTRAL }, { "density", 0.4f }, { "motion", 0.8f }, { "chaos", 0.6f }, { "mix", 0.7f },
            { "s_scramble", 0.9f }, { "s_blur", 0.2f }, { "s_smear", 0.2f }, { "s_decay", 0.2f } } },
        { "Rogue Cascade", "Unpredictable Chaos", { { "engine", CASCADE }, { "chaos", 0.6f }, { "mix", 0.6f }, { "density", 0.6f },
            { "c_taps", 16 }, { "c_spacing", 5 }, { "c_tapPitch", 5 }, { "c_jitter", 0.6f }, { "c_feedback", 0.7f }, { "fbAmount", 0.3f }, { "fbRoute", 5 } } },
    };
    return list;
}

//==============================================================================
void Processor::setParamReal (const juce::String& pidStr, float v)
{
    if (auto* prm = apvts.getParameter (pidStr))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 (v));
        prm->endChangeGesture();
    }
}

void Processor::applyValues (const std::vector<std::pair<juce::String, float>>& values, bool resetFirst)
{
    if (resetFirst)
        for (auto* prm : getParameters())
            if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (prm))
            {
                if (r->getParameterID() == id::output || r->getParameterID() == id::sync || r->getParameterID() == id::bpm) continue;
                r->beginChangeGesture(); r->setValueNotifyingHost (r->getDefaultValue()); r->endChangeGesture();
            }
    for (auto& kv : values) setParamReal (kv.first, kv.second);
}

void Processor::loadFactoryPreset (int index)
{
    const auto& f = factoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) f.size())) return;
    applyValues (f[(size_t) index].values, true);
    presetName = f[(size_t) index].name;
    currentFactory = index;
}

void Processor::initPatch()
{
    applyValues ({}, true);
    presetName = "Init"; currentFactory = -1;
}

juce::File Processor::userPresetDir() const
{
    auto d = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                 .getChildFile ("trockenmoos").getChildFile ("MUSCINAE").getChildFile ("Presets");
    d.createDirectory();
    return d;
}

juce::Array<juce::File> Processor::userPresets() const
{
    auto files = userPresetDir().findChildFiles (juce::File::findFiles, false, "*.muscinae");
    files.sort();
    return files;
}

bool Processor::saveUserPreset (const juce::String& name)
{
    const auto clean = juce::File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return false;
    auto state = apvts.copyState();
    state.setProperty ("presetName", clean, nullptr);
    if (auto xml = state.createXml())
    {
        presetName = clean; currentFactory = -1;
        return xml->writeTo (userPresetDir().getChildFile (clean + ".muscinae"));
    }
    return false;
}

bool Processor::loadUserPreset (const juce::File& f)
{
    if (auto xml = juce::XmlDocument::parse (f))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto vt = juce::ValueTree::fromXml (*xml);
            // apply through the parameters so the host sees the changes
            for (int i = 0; i < vt.getNumChildren(); ++i)
            {
                auto c = vt.getChild (i);
                const auto pidStr = c.getProperty ("id").toString();
                if (pidStr == id::output) continue;
                if (auto* prm = apvts.getParameter (pidStr))
                {
                    prm->beginChangeGesture();
                    prm->setValueNotifyingHost (prm->convertTo0to1 ((float) c.getProperty ("value")));
                    prm->endChangeGesture();
                }
            }
            presetName = f.getFileNameWithoutExtension(); currentFactory = -1;
            return true;
        }
    return false;
}

//==============================================================================
float Processor::rnd (float lo, float hi) { return lo + (hi - lo) * uiRandom.nextFloat(); }

void Processor::inspire (int mode)
{
    mode = juce::jlimit (0, 2, mode);
    auto get = [this] (const juce::String& s) { auto* prm = apvts.getParameter (s); return prm->convertFrom0to1 (prm->getValue()); };
    auto norm = [this] (const juce::String& s) { return apvts.getParameter (s)->getValue(); };
    auto setN = [this] (const juce::String& s, float v01)
    {
        auto* prm = apvts.getParameter (s);
        prm->beginChangeGesture(); prm->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, v01)); prm->endChangeGesture();
    };
    // move a parameter: subtle = small gaussian nudge, experimental = halfway to a random point, extreme = anywhere
    auto vary = [&] (const juce::String& s, float lo = 0.0f, float hi = 1.0f)
    {
        const float cur = norm (s);
        float v;
        if (mode == Subtle) v = cur + (uiRandom.nextFloat() + uiRandom.nextFloat() + uiRandom.nextFloat() - 1.5f) * 0.1f;
        else if (mode == Experimental) v = juce::jmap (0.55f, cur, rnd (lo, hi));
        else v = rnd (lo, hi);
        setN (s, juce::jlimit (lo, hi, v));
    };
    auto unlocked = [this] (int g) { return ! locks[g].load(); };

    // engine
    int engine = (int) get (id::engine);
    if (unlocked (LockEngine))
    {
        const float pChange = mode == Subtle ? 0.0f : (mode == Experimental ? 0.5f : 0.9f);
        if (uiRandom.nextFloat() < pChange) { engine = uiRandom.nextInt (kNumEngines); setParamReal (id::engine, (float) engine); }
    }

    // macros
    const juce::String macros[6] = { id::size, id::density, id::motion, id::space, id::pitch, id::chaos };
    for (int m = 0; m < 6; ++m)
    {
        if (! unlocked (LockSize + m)) continue;
        if (m == 4) // PITCH: favour unison and musical intervals
        {
            if (mode == Subtle) continue;
            const float r = uiRandom.nextFloat();
            const float target = r < (mode == Experimental ? 0.6f : 0.35f) ? 0.5f : rnd (0.1f, 0.9f);
            setN (id::pitch, target);
            continue;
        }
        if (m == 5) vary (macros[m], 0.0f, mode == Extreme ? 1.0f : 0.6f);
        else vary (macros[m], 0.05f, 0.95f);
    }

    // mix & tone (output is never touched)
    if (unlocked (LockMixOut))
    {
        vary (id::mix, 0.35f, 0.9f);
        if (mode != Subtle) setParamReal (id::tone, rnd (-0.4f, 0.25f));
    }

    // rhythm
    if (unlocked (LockRhythm) && mode != Subtle)
    {
        static const int musical[] = { 4, 6, 7, 8, 10 };
        const int div = mode == Extreme ? uiRandom.nextInt ({ 2, 15 }) : musical[uiRandom.nextInt (5)];
        setParamReal (id::division, (float) div);
        setParamReal (id::swing, uiRandom.nextFloat() < 0.4f ? rnd (0.1f, mode == Extreme ? 0.7f : 0.35f) : 0.0f);
        setParamReal (id::humanize, rnd (0.0f, mode == Extreme ? 0.6f : 0.25f));
        setParamReal (id::probability, rnd (mode == Extreme ? 0.5f : 0.75f, 1.0f));
        setParamReal (id::pattern, (float) uiRandom.nextInt ({ 1, 129 }));
    }

    // engine detail
    if (unlocked (LockDetails))
    {
        static const int firstOf[kNumEngines + 1] = { P_POSITION, F_REPEAT, H_VOICES, M_HEADS, C_TAPS, S_SMEAR, B_TAIL, X_LOOPS, kNumDetails };
        for (int d = firstOf[engine]; d < firstOf[engine + 1]; ++d)
            vary (detailId (d));
        // keep things musical
        if (engine == HALO && mode != Extreme && get ("h_feedback") > 0.9f) setParamReal ("h_feedback", 0.85f);
        if (engine == CASCADE && mode != Extreme && get ("c_feedback") > 0.8f) setParamReal ("c_feedback", 0.7f);
        if (engine == PARTICLE && get ("p_clocked") > 0.5f) setParamReal ("p_envelope", rnd (0.55f, 0.85f));
        if (engine == CHAOS && mode != Extreme) { setParamReal ("x_bits", std::min (get ("x_bits"), 0.4f)); setParamReal ("x_rate", std::min (get ("x_rate"), 0.3f)); }
    }

    // modulation assignments
    if (unlocked (LockMod) && mode != Subtle)
    {
        const int slots = mode == Experimental ? 2 : 4;
        for (int k = 0; k < slots; ++k)
        {
            const int s = uiRandom.nextInt (kNumSlots);
            setParamReal (id::modSrc (s), (float) uiRandom.nextInt ({ 1, 6 }));
            setParamReal (id::modDst (s), (float) uiRandom.nextInt (kNumDests - 1)); // never Mix
            setParamReal (id::modAmt (s), rnd (-1.0f, 1.0f) * (mode == Extreme ? 0.7f : 0.3f));
        }
        setParamReal (id::lfo1Rate, std::exp (rnd (std::log (0.03f), std::log (mode == Extreme ? 8.0f : 1.5f))));
        setParamReal (id::lfo2Rate, std::exp (rnd (std::log (0.01f), std::log (0.5f))));
        setParamReal (id::lfo1Shape, (float) uiRandom.nextInt (6));
        setParamReal (id::lfo2Shape, (float) uiRandom.nextInt (6));
        setParamReal (id::driftRate, std::exp (rnd (std::log (0.01f), std::log (0.6f))));
    }
    else if (unlocked (LockMod))
        for (int s = 0; s < kNumSlots; ++s) vary (id::modAmt (s), 0.0f, 1.0f);

    // feedback
    if (unlocked (LockFeedback))
    {
        const float maxFb = mode == Subtle ? 0.35f : (mode == Experimental ? 0.5f : 0.85f);
        if (mode == Subtle) vary (id::fbAmount, 0.0f, maxFb);
        else
        {
            const float amt = uiRandom.nextFloat() < 0.45f ? 0.0f : rnd (0.1f, maxFb);
            setParamReal (id::fbAmount, amt);
            setParamReal (id::fbRoute, (float) uiRandom.nextInt (6));
            setParamReal (id::fbTone, amt > 0.5f ? rnd (-0.6f, -0.1f) : rnd (-0.5f, 0.3f));
            setParamReal (id::fbDrive, rnd (0.0f, amt > 0.5f ? 0.4f : 0.6f));
            setParamReal (id::fbDiffuse, rnd (0.0f, 0.8f));
        }
    }

    static const char* moods[] = { "Spore", "Drift", "Mycel", "Frost", "Ember", "Lichen", "Silt", "Pollen", "Moor", "Fern", "Rime", "Hollow" };
    static const char* forms[] = { "Field", "Echo", "Swarm", "Bloom", "Haze", "Pulse", "Veil", "Thread", "Grain", "Murmur", "Shard", "Tide" };
    presetName = juce::String (moods[uiRandom.nextInt (12)]) + " " + forms[uiRandom.nextInt (12)] + " *";
    currentFactory = -1;
}
} // namespace mus
