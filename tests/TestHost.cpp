// MUSCINAE offline test host: loads the built VST3 and torture-tests it.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <iostream>
#include <map>
#include <cmath>

using namespace juce;

static int failures = 0;
#define CHECK(cond, msg) do { if (! (cond)) { ++failures; std::cout << "  FAIL: " << msg << "\n"; } } while (0)

//==============================================================================
// deterministic test material
struct Source
{
    double sr; Random rng { 1234 }; bool sines = false;
    explicit Source (double s) : sr (s) {}

    void drums (AudioBuffer<float>& b, int start)
    {
        const double spb = sr * 0.5; // 120 bpm
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const double t = start + i;
            const double beatPos = std::fmod (t, spb) / sr;
            const int beat = (int) (t / spb) % 4;
            const double eighth = std::fmod (t, spb * 0.5) / sr;
            float s = 0;
            s += (float) (std::sin (2 * MathConstants<double>::pi * (50 + 90 * std::exp (-beatPos * 30)) * beatPos) * std::exp (-beatPos * 9)) * 0.8f;
            if (beat == 1 || beat == 3) s += (rng.nextFloat() * 2 - 1) * (float) std::exp (-beatPos * 22) * 0.45f;
            s += (rng.nextFloat() * 2 - 1) * (float) std::exp (-eighth * 90) * 0.18f;
            b.setSample (0, i, s); b.setSample (1, i, s * 0.95f);
        }
    }
    void chords (AudioBuffer<float>& b, int start)
    {
        static const double notes[4][3] = { { 220, 261.6, 329.6 }, { 196, 246.9, 293.7 }, { 174.6, 220, 261.6 }, { 196, 246.9, 311.1 } };
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const double t = (start + i) / sr;
            const int c = (int) (t / 2.0) % 4;
            float l = 0, r = 0;
            for (int k = 0; k < 3; ++k)
            {
                const double f = notes[c][k];
                const double ph = std::fmod (t * f, 1.0), ph2 = std::fmod (t * f * 1.003, 1.0);
                const double cpos = std::fmod (t, 2.0); const float xf = (float) std::min ({ 1.0, cpos / 0.02, (2.0 - cpos) / 0.02 });
                if (sines) { l += (float) std::sin (2 * MathConstants<double>::pi * ph) * 0.12f * xf; r += (float) std::sin (2 * MathConstants<double>::pi * ph2) * 0.12f * xf; }
                else { l += (float) (2 * ph - 1) * 0.08f; r += (float) (2 * ph2 - 1) * 0.08f; }
            }
            const double pl = std::fmod (t, 0.25);
            const float pluck = (float) std::sin (2 * MathConstants<double>::pi * notes[c][(int) (t * 4) % 3] * 2 * t) * (float) std::exp (-pl * 18) * (float) std::min (1.0, pl / 0.006) * 0.25f;
            b.setSample (0, i, l + pluck); b.setSample (1, i, r + pluck);
        }
    }
    void mix (AudioBuffer<float>& b, int start)
    {
        AudioBuffer<float> t (2, b.getNumSamples());
        drums (b, start); chords (t, start);
        for (int ch = 0; ch < 2; ++ch) b.addFrom (ch, 0, t, ch, 0, b.getNumSamples(), 0.8f);
    }
};

struct Stats { float peak = 0; double rms = 0; bool bad = false; double maxStep = 0; };

static Stats analyse (const AudioBuffer<float>& b, int from = 0, int to = -1)
{
    Stats s; if (to < 0) to = b.getNumSamples();
    double acc = 0;
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
    {
        float prev = b.getSample (ch, from);
        for (int i = from; i < to; ++i)
        {
            const float v = b.getSample (ch, i);
            if (! std::isfinite (v)) { s.bad = true; continue; }
            s.peak = std::max (s.peak, std::abs (v));
            acc += (double) v * v;
            s.maxStep = std::max (s.maxStep, (double) std::abs (v - prev)); prev = v;
        }
    }
    s.rms = std::sqrt (acc / std::max (1, (to - from) * b.getNumChannels()));
    return s;
}

//==============================================================================
struct Host
{
    std::unique_ptr<AudioPluginInstance> plug;
    std::map<String, AudioProcessorParameter*> params;
    double sr; int block;

    Host (AudioPluginFormat& fmt, const PluginDescription& desc, double s, int bs) : sr (s), block (bs)
    {
        String err;
        plug = fmt.createInstanceFromDescription (desc, sr, block, err);
        if (! plug) { std::cout << "Could not instantiate: " << err << "\n"; std::exit (2); }
        plug->setPlayConfigDetails (2, 2, sr, block);
        plug->prepareToPlay (sr, block);
        for (auto* p : plug->getParameters()) params[p->getName (100)] = p;
    }
    ~Host() { plug->releaseResources(); }

    // hosted VST3 parameters are normalised: pass the real range for non 0..1 parameters
    void set (const String& name, float real, float lo = 0.0f, float hi = 1.0f)
    {
        auto it = params.find (name);
        if (it == params.end()) { std::cout << "  (no param " << name << ")\n"; ++failures; return; }
        it->second->setValueNotifyingHost (jlimit (0.0f, 1.0f, (real - lo) / (hi - lo)));
    }
    void setNorm (const String& name, float v) { auto it = params.find (name); if (it != params.end()) it->second->setValueNotifyingHost (v); else { std::cout << "  (no param " << name << ")\n"; ++failures; } }

    // render `seconds` of audio; generator fills input; returns output and cpu ratio
    double render (AudioBuffer<float>& out, double seconds, std::function<void (AudioBuffer<float>&, int)> gen, int startSample = 0,
                   std::function<void (int)> perBlock = nullptr)
    {
        const int total = (int) (seconds * sr);
        out.setSize (2, total);
        AudioBuffer<float> io (2, block);
        MidiBuffer midi;
        const auto t0 = Time::getHighResolutionTicks();
        for (int pos = 0; pos < total; pos += block)
        {
            const int n = std::min (block, total - pos);
            AudioBuffer<float> view (io.getArrayOfWritePointers(), 2, n);
            if (gen) gen (view, startSample + pos); else view.clear();
            if (perBlock) perBlock (pos);
            plug->processBlock (view, midi);
            for (int ch = 0; ch < 2; ++ch) out.copyFrom (ch, pos, view, ch, 0, n);
        }
        const double secs = Time::highResolutionTicksToSeconds (Time::getHighResolutionTicks() - t0);
        return secs / seconds;
    }
};

static void writeWav (const AudioBuffer<float>& b, double sr, const File& f)
{
    f.deleteFile();
    WavAudioFormat wav;
    std::unique_ptr<OutputStream> os (f.createOutputStream());
    if (os == nullptr) return;
    if (auto w = wav.createWriterFor (os, AudioFormatWriterOptions().withSampleRate (sr).withNumChannels (2).withBitsPerSample (24)))
        w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

static float spectralFlux (const AudioBuffer<float>& b, int a0, int b0, int len)
{   // crude difference measure between two windows (normalised RMS of difference)
    double d = 0, e = 0;
    for (int i = 0; i < len; ++i) { const float x = b.getSample (0, a0 + i), y = b.getSample (0, b0 + i); d += (x - y) * (x - y); e += x * x + y * y; }
    return (float) std::sqrt (d / std::max (1e-12, e));
}

//==============================================================================
int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    if (argc < 2) { std::cout << "usage: MuscinaeTestHost <path/to/MUSCINAE.vst3> [renderDir]\n"; return 1; }
    const File plugFile (File::getCurrentWorkingDirectory().getChildFile (argv[1]));
    const File renderDir (argc > 2 ? File::getCurrentWorkingDirectory().getChildFile (argv[2]) : File());
    const bool chordsOnly = argc > 3 && String (argv[3]) == "chords";
    const bool rendersOnly = argc > 3;
    if (renderDir != File()) renderDir.createDirectory();

    VST3PluginFormat fmt;
    OwnedArray<PluginDescription> types;
    fmt.findAllTypesForFile (types, plugFile.getFullPathName());
    if (types.isEmpty()) { std::cout << "No plugin found in " << plugFile.getFullPathName() << "\n"; return 2; }
    const auto desc = *types[0];
    std::cout << "Loaded: " << desc.name << " by " << desc.manufacturerName << " (" << desc.pluginFormatName << ")\n";

    // render mode: MuscinaeTestHost plugin.vst3 outDir render input.wav "1,2f,13"  (f = engage FREEZE at 60 % of the input)
    if (argc > 4 && String (argv[3]) == "render")
    {
        AudioFormatManager fm; fm.registerBasicFormats();
        std::unique_ptr<AudioFormatReader> rd (fm.createReaderFor (File::getCurrentWorkingDirectory().getChildFile (argv[4])));
        if (! rd) { std::cout << "cannot read input\n"; return 3; }
        AudioBuffer<float> in (2, (int) rd->lengthInSamples);
        rd->read (&in, 0, in.getNumSamples(), 0, true, true);
        const double sr = rd->sampleRate;
        for (auto tok : StringArray::fromTokens (argc > 5 ? argv[5] : "0", ",", ""))
        {
            const bool frz = tok.endsWithChar ('f');
            const int idx = tok.getIntValue();
            Host h (fmt, desc, sr, 512);
            h.plug->setCurrentProgram (idx);
            if (argc > 6) { h.setNorm ("Host Sync", 0.0f); h.set ("Internal BPM", String (argv[6]).getFloatValue(), 40.0f, 240.0f); }
            h.plug->reset();
            const int freezeAt = (int) (in.getNumSamples() * 0.6);
            AudioBuffer<float> out;
            h.render (out, in.getNumSamples() / sr + 7.0,
                      [&] (AudioBuffer<float>& b, int st) { b.clear(); for (int ch = 0; ch < 2; ++ch) { const int n = jmin (b.getNumSamples(), in.getNumSamples() - st); if (n > 0) b.copyFrom (ch, 0, in, ch, st, n); } },
                      0, [&] (int pos) { if (frz && pos >= freezeAt && pos < freezeAt + 512) h.setNorm ("Freeze", 1.0f); });
            auto st = analyse (out);
            std::cout << idx << " " << h.plug->getProgramName (idx) << (frz ? " +freeze" : "") << " peak " << st.peak << (st.bad ? " BAD" : "") << "\n";
            writeWav (out, sr, renderDir.getChildFile (tok + ".wav"));
        }
        return 0;
    }

    const char* engineNames[] = { "PARTICLE", "FRAGMENTS", "HALO", "MEMORY", "CASCADE", "SPECTRAL", "BLOOM", "CHAOS" };

    // ---------------------------------------------------------------- 1. presets at 48k
    {
        Host h (fmt, desc, 48000.0, 512);
        Source src (48000.0); src.sines = chordsOnly;
        const int np = h.plug->getNumPrograms();
        std::cout << "\n[1] " << np << " factory presets, 10 s music + 8 s silence @48k/512\n";
        CHECK (np >= 30, "need >= 30 presets");
        for (int p = 0; p < np; ++p)
        {
            h.plug->setCurrentProgram (p);
            if (chordsOnly) h.set ("Mix", 1.0f);
            h.plug->reset();
            AudioBuffer<float> out, tail;
            const double cpu = h.render (out, 10.0, [&] (AudioBuffer<float>& b, int s) { if (chordsOnly) src.chords (b, s); else src.mix (b, s); });
            const double cpu2 = h.render (tail, 8.0, nullptr);
            auto s = analyse (out);
            auto t = analyse (tail, (int) (6.0 * 48000), tail.getNumSamples());
            std::cout << "  " << String (h.plug->getProgramName (p)).paddedRight (' ', 20) << " peak " << String (s.peak, 3)
                      << "  rms " << String (Decibels::gainToDecibels ((float) s.rms), 1) << " dB"
                      << "  tail(6-8s) " << String (Decibels::gainToDecibels ((float) t.rms, -150.0f), 1) << " dB"
                      << "  cpu " << String (cpu * 100.0, 2) << "% / silent " << String (cpu2 * 100.0, 2) << "%\n";
            CHECK (! s.bad && ! t.bad, "non-finite output");
            CHECK (s.peak < 1.5f, "excessive peak");
            CHECK (s.rms > 1e-4, "silent output");
            CHECK (cpu < 0.25, "cpu too high");
            if (renderDir != File())
            {
                AudioBuffer<float> all (2, out.getNumSamples() + tail.getNumSamples());
                for (int ch = 0; ch < 2; ++ch) { all.copyFrom (ch, 0, out, ch, 0, out.getNumSamples()); all.copyFrom (ch, out.getNumSamples(), tail, ch, 0, tail.getNumSamples()); }
                writeWav (all, 48000.0, renderDir.getChildFile (String (p + 1).paddedLeft ('0', 2) + "_" + File::createLegalFileName (h.plug->getProgramName (p)).replaceCharacter (' ', '_') + ".wav"));
            }
        }
    }

    if (rendersOnly) return 0;
    // ---------------------------------------------------------------- 2. sample rates & odd blocks
    {
        std::cout << "\n[2] every engine at 44.1/96/192 kHz with odd block sizes\n";
        const double rates[] = { 44100.0, 96000.0, 192000.0 };
        const int blocks[] = { 37, 1024, 1 };
        for (int ri = 0; ri < 3; ++ri)
        {
            Host h (fmt, desc, rates[ri], blocks[ri]);
            Source src (rates[ri]);
            h.set ("Mix", 1.0f);
            for (int e = 0; e < 8; ++e)
            {
                h.setNorm ("Engine", e / 7.0f);
                h.plug->reset();
                AudioBuffer<float> out;
                const double secs = ri == 2 && blocks[ri] == 1 ? 1.5 : 4.0;
                const double cpu = h.render (out, secs, [&] (AudioBuffer<float>& b, int s) { src.mix (b, s); });
                auto s = analyse (out);
                std::cout << "  " << (int) rates[ri] << " Hz blk " << blocks[ri] << "  " << String (engineNames[e]).paddedRight (' ', 10)
                          << " peak " << String (s.peak, 3) << " rms " << String (Decibels::gainToDecibels ((float) s.rms), 1)
                          << " dB  cpu " << String (cpu * 100.0, 2) << "%\n";
                CHECK (! s.bad, "non-finite");
                CHECK (s.rms > 1e-4, "silent");
                CHECK (s.peak < 1.5f, "peak");
            }
        }
    }

    // ---------------------------------------------------------------- 3. freeze stays alive
    {
        std::cout << "\n[3] FREEZE: 3 s input, freeze, 8 s silence in; output must live and evolve; unfreeze cleanly\n";
        Host h (fmt, desc, 48000.0, 256);
        Source src (48000.0);
        for (int e = 0; e < 8; ++e)
        {
            h.plug->setCurrentProgram (0); // reset to a known state then pick engine
            h.setNorm ("Engine", e / 7.0f);
            h.set ("Mix", 1.0f); h.setNorm ("Freeze", 0.0f);
            h.plug->reset();
            AudioBuffer<float> a, b, c;
            h.render (a, 3.0, [&] (AudioBuffer<float>& x, int s) { src.mix (x, s); });
            h.setNorm ("Freeze", 1.0f);
            h.render (b, 8.0, nullptr);
            h.setNorm ("Freeze", 0.0f);
            h.render (c, 2.0, [&] (AudioBuffer<float>& x, int s) { src.mix (x, s + 11 * 48000); });
            auto late = analyse (b, 6 * 48000, 8 * 48000);
            const float flux = spectralFlux (b, 2 * 48000, 5 * 48000, 48000);
            auto cs = analyse (c, 0, 4800);
            std::cout << "  " << String (engineNames[e]).paddedRight (' ', 10) << " frozen rms(6-8s) " << String (Decibels::gainToDecibels ((float) late.rms, -150.0f), 1)
                      << " dB  change(2s vs 5s) " << String (flux, 2) << "  unfreeze maxStep " << String (cs.maxStep, 3) << "\n";
            CHECK (! late.bad, "non-finite in freeze");
            CHECK (late.rms > 3e-4, String (engineNames[e]) + " freeze went silent");
            CHECK (flux > 0.2f, String (engineNames[e]) + " frozen sound looks static");
        }
    }

    // ---------------------------------------------------------------- 4. feedback torture
    {
        std::cout << "\n[4] feedback 100% + drive, every route, 15 s loud input — governor must hold\n";
        Host h (fmt, desc, 48000.0, 512);
        Source src (48000.0);
        for (int route = 0; route < 6; ++route)
        {
            h.plug->setCurrentProgram (0);
            h.setNorm ("Engine", (route % 8) / 7.0f);
            h.set ("Feedback", 1.0f); h.set ("Feedback Drive", 1.0f); h.setNorm ("Feedback Route", route / 5.0f);
            h.set ("Feedback Tone", 0.0f, -1.0f, 1.0f); h.set ("Mix", 1.0f); h.set ("Halo Feedback", 1.0f); h.set ("Cascade Feedback", 1.0f);
            h.plug->reset();
            AudioBuffer<float> out;
            h.render (out, 15.0, [&] (AudioBuffer<float>& b, int s) { src.mix (b, s); for (int ch = 0; ch < 2; ++ch) b.applyGain (ch, 0, b.getNumSamples(), 2.0f); });
            auto s = analyse (out, 10 * 48000, 15 * 48000);
            std::cout << "  route " << route << "  peak " << String (s.peak, 3) << "  rms " << String (Decibels::gainToDecibels ((float) s.rms), 1) << " dB\n";
            CHECK (! s.bad, "non-finite under feedback");
            CHECK (s.peak <= 2.01f, "runaway");
        }
    }

    // ---------------------------------------------------------------- 5. fuzz: random full parameter sets + automation
    {
        std::cout << "\n[5] fuzz: 60 random parameter sets with per-block random automation\n";
        Host h (fmt, desc, 48000.0, 128);
        Source src (48000.0);
        Random r (99);
        int worst = 0; float worstPeak = 0;
        std::vector<AudioProcessorParameter*> all;
        for (auto& kv : h.params) if (kv.first != "Output" && kv.first != "Bypass") all.push_back (kv.second);
        for (int k = 0; k < 60; ++k)
        {
            for (auto* p : all) p->setValueNotifyingHost (r.nextFloat());
            AudioBuffer<float> out;
            h.render (out, 3.0, [&] (AudioBuffer<float>& b, int s) { src.mix (b, s); }, 0,
                      [&] (int) { for (int j = 0; j < 3; ++j) all[(size_t) r.nextInt ((int) all.size())]->setValueNotifyingHost (r.nextFloat()); });
            auto s = analyse (out);
            CHECK (! s.bad, "non-finite in fuzz set " + String (k));
            if (s.peak > worstPeak) { worstPeak = s.peak; worst = k; }
        }
        std::cout << "  worst peak " << worstPeak << " (set " << worst << ")\n";
        CHECK (worstPeak < 2.5f, "fuzz peak too high");
    }

    // ---------------------------------------------------------------- 6. dry null & spectral identity & mono
    {
        std::cout << "\n[6] mix 0 must null against input; spectral engine neutral ~ unity gain\n";
        Host h (fmt, desc, 48000.0, 512);
        Source src (48000.0);
        h.plug->setCurrentProgram (0);
        h.set ("Mix", 0.0f); h.set ("Freeze", 0.0f);
        h.plug->reset();
        AudioBuffer<float> out, in (2, 48000 * 3);
        h.render (out, 3.0, [&] (AudioBuffer<float>& b, int s) { src.chords (b, s); });
        src.chords (in, 0);
        double err = 0; for (int i = 4800; i < in.getNumSamples(); ++i) err = std::max (err, (double) std::abs (in.getSample (0, i) - out.getSample (0, i)));
        std::cout << "  dry null max error " << err << "\n";
        CHECK (err < 1e-4, "dry path not transparent");

        h.setNorm ("Engine", 5 / 7.0f);
        h.set ("Mix", 1.0f); h.set ("Spectral Smear", 0); h.set ("Spectral Decay", 0); h.set ("Spectral Scramble", 0);
        h.set ("Spectral Blur", 0); h.set ("Density", 1.0f); h.set ("Chaos", 0); h.set ("Space", 0.0f); h.set ("Pitch", 0.5f);
        h.set ("Spectral Shift", 0.0f, -12.0f, 12.0f); h.set ("Tone", 0.0f, -1.0f, 1.0f);
        for (int i = 1; i <= 6; ++i) h.set ("Mod " + String (i) + " Amount", 0.0f, -1.0f, 1.0f);
        h.plug->reset();
        h.render (out, 3.0, [&] (AudioBuffer<float>& b, int s) { src.chords (b, s); });
        AudioBuffer<float> ref (2, 48000 * 3); src.chords (ref, 0);
        auto so = analyse (out, 48000, 3 * 48000), si = analyse (ref, 48000, 3 * 48000);
        const double ratio = so.rms / si.rms;
        std::cout << "  spectral neutral gain " << String (Decibels::gainToDecibels ((float) ratio), 2) << " dB (space width 0.7 + verb off)\n";
        CHECK (std::abs (Decibels::gainToDecibels ((float) ratio)) < 2.5f, "spectral path gain off");
    }

    // ---------------------------------------------------------------- 7. engine switching while playing
    {
        std::cout << "\n[7] rapid engine switching (every 150 ms) — no discontinuity bursts\n";
        Host h (fmt, desc, 48000.0, 256);
        Source src (48000.0);
        h.plug->setCurrentProgram (0); h.set ("Mix", 1.0f);
        int e = 0;
        AudioBuffer<float> out;
        h.render (out, 10.0, [&] (AudioBuffer<float>& b, int s) { src.chords (b, s); }, 0,
                  [&] (int pos) { if (pos % 7168 == 0) { e = (e + 3) % 8; h.setNorm ("Engine", e / 7.0f); } });
        auto s = analyse (out);
        std::cout << "  peak " << s.peak << "  max sample step " << s.maxStep << "\n";
        CHECK (! s.bad, "non-finite");
        CHECK (s.maxStep < 0.6, "click on engine switch");
    }

    // ---------------------------------------------------------------- 8. state round trip
    {
        std::cout << "\n[8] state save/restore round trip\n";
        Host h (fmt, desc, 48000.0, 512);
        h.plug->setCurrentProgram (12);
        MemoryBlock mb; h.plug->getStateInformation (mb);
        Host h2 (fmt, desc, 48000.0, 512);
        h2.plug->setStateInformation (mb.getData(), (int) mb.getSize());
        int diffs = 0;
        for (auto& kv : h.params) if (std::abs (kv.second->getValue() - h2.params[kv.first]->getValue()) > 1e-5f) ++diffs;
        std::cout << "  " << h.params.size() << " params, " << diffs << " differ\n";
        CHECK (diffs == 0, "state not restored");
    }

    std::cout << "\n" << (failures == 0 ? "ALL TESTS PASSED" : String (failures) + " FAILURE(S)") << "\n";
    return failures == 0 ? 0 : 1;
}
