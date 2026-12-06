#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "dsp/EnginesGranular.h"
#include "dsp/EnginesTime.h"
#include "dsp/EngineSpectral.h"

namespace mus
{
static constexpr int kSub = 32; // control block

Processor::Processor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "MUSCINAE", createParameterLayout())
{
    for (auto& l : locks) l.store (false);
    locks[LockMixOut].store (true);

    const juce::String ids[] = { id::engine, id::size, id::density, id::motion, id::space, id::pitch, id::chaos, id::mix, id::output,
        id::freeze, id::tone, id::pitchMode, id::sync, id::bpm, id::division, id::swing, id::humanize, id::probability, id::pattern,
        id::fbAmount, id::fbRoute, id::fbTone, id::fbDrive, id::fbDiffuse, id::lfo1Rate, id::lfo1Sync, id::lfo1Div, id::lfo1Shape,
        id::lfo2Rate, id::lfo2Sync, id::lfo2Div, id::lfo2Shape, id::driftRate, id::shDiv, id::shSlew, id::envAttack, id::envRelease, id::envSens };
    int k = 0;
    for (auto& s : ids) { p[k] = apvts.getRawParameterValue (s); jassert (p[k] != nullptr); ++k; }
    jassert (k == pModBase);
    for (int i = 0; i < kNumSlots; ++i)
    {
        p[pModBase + i * 3 + 0] = apvts.getRawParameterValue (id::modSrc (i));
        p[pModBase + i * 3 + 1] = apvts.getRawParameterValue (id::modDst (i));
        p[pModBase + i * 3 + 2] = apvts.getRawParameterValue (id::modAmt (i));
    }
    for (int d = 0; d < kNumDetails; ++d) { det[d] = apvts.getRawParameterValue (detailId (d)); jassert (det[d] != nullptr); }

    engines[0] = std::make_unique<ParticleEngine>();
    engines[1] = std::make_unique<FragmentsEngine>();
    engines[2] = std::make_unique<HaloEngine>();
    engines[3] = std::make_unique<MemoryEngine>();
    engines[4] = std::make_unique<CascadeEngine>();
    engines[5] = std::make_unique<SpectralEngine>();
    engines[6] = std::make_unique<BloomEngine>();
    engines[7] = std::make_unique<ChaosEngine>();
}

Processor::~Processor() = default;

bool Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono()) return false;
    if (in != juce::AudioChannelSet::stereo() && in != juce::AudioChannelSet::mono()) return false;
    return ! (in == juce::AudioChannelSet::stereo() && out == juce::AudioChannelSet::mono());
}

void Processor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    juce::ignoreUnused (samplesPerBlock);
    sr = (float) sampleRate;
    cap.prepare (sampleRate, 14.0);
    clock.prepare (sampleRate);
    for (auto& e : engines) e->prepare (sr);
    lfo1.reset (11); lfo2.reset (23); drift.reset (37); drift2.reset (41); sh.reset (53); env.reset();
    fbPath.prepare (sr);
    for (auto& t : wetTone) t.reset();
    spaceVerb.prepare (sr);
    limiter.prepare (sr);
    scratch.assign ((size_t) (kSub * 8), 0.0f);
    for (auto& r : fbRing) for (auto& v : r) v = 0.0f;
    fbW = 0;
    curEngine = juce::jlimit (0, kNumEngines - 1, (int) p[pEngine]->load());
    prevEngine = -1; xfade = 1.0f;
    engines[(size_t) curEngine]->reset();
    firstBlock = true;
    ovStep = juce::jmax (64, (int) (sampleRate * 3.0 / kOverview));
    ovCount = 0; ovPeak = 0.0f;
    setLatencySamples (0);
}

void Processor::updateControls (int n, double ppq, double, float blockPeak)
{
    const float rateBlocks = sr / (float) n;
    // modulation sources
    float src[6];
    src[0] = 0.0f;
    src[1] = lfo1.tick (n, sr, p[pL1Rate]->load(), p[pL1Sync]->load() > 0.5f, ppq, divisionQuarters ((int) p[pL1Div]->load()), (int) p[pL1Shape]->load());
    src[2] = lfo2.tick (n, sr, p[pL2Rate]->load(), p[pL2Sync]->load() > 0.5f, ppq, divisionQuarters ((int) p[pL2Div]->load()), (int) p[pL2Shape]->load());
    src[3] = drift.tick (n, sr, p[pDriftRate]->load());
    src[4] = sh.tick (n, sr, ppq, divisionQuarters ((int) p[pShDiv]->load()), p[pShSlew]->load());
    env.set (p[pEnvA]->load(), p[pEnvR]->load(), sr, n);
    src[5] = env.tick (blockPeak, p[pEnvS]->load());
    for (int i = 0; i < 6; ++i) modValue[i].store (src[i], std::memory_order_relaxed);

    float acc[kNumDests] {};
    for (int s = 0; s < kNumSlots; ++s)
    {
        const int si = (int) p[pModBase + s * 3]->load();
        if (si <= 0 || si > 5) continue;
        const int di = juce::jlimit (0, kNumDests - 1, (int) p[pModBase + s * 3 + 1]->load());
        acc[di] += src[si] * p[pModBase + s * 3 + 2]->load();
    }

    const float raw[10] = {
        clamp01 (p[pSize]->load() + acc[DSize]), clamp01 (p[pDensity]->load() + acc[DDensity]),
        clamp01 (p[pMotion]->load() + acc[DMotion]), clamp01 (p[pSpace]->load() + acc[DSpace]),
        clamp01 (p[pPitch]->load() + acc[DPitch]), clamp01 (p[pChaos]->load() + acc[DChaos]),
        clampf (acc[DPosition], -1.0f, 1.0f), clamp01 (p[pFbAmt]->load() + acc[DFeedback]),
        clampf (p[pTone]->load() + acc[DTone], -1.0f, 1.0f), clamp01 (p[pMix]->load() + acc[DMix]) };
    const float coef = std::exp (-1.0f / (0.035f * rateBlocks));
    for (int i = 0; i < 10; ++i)
    {
        if (firstBlock) sm[i].snap (raw[i]);
        sm[i].coef = coef; sm[i].target = raw[i]; sm[i].next();
    }
    ctl.size = sm[0].cur; ctl.density = sm[1].cur; ctl.motion = sm[2].cur; ctl.space = sm[3].cur;
    // pitch is quantised from the *unsmoothed* value in musical modes (clean jumps), smoothed in free mode
    ctl.pitchMode = (int) p[pPitchMode]->load();
    ctl.pitch = ctl.pitchMode == 0 ? sm[4].cur : raw[4];
    ctl.pitchSemis = pitchFromMacro (ctl.pitch, ctl.pitchMode);
    ctl.chaos = sm[5].cur; ctl.position = sm[6].cur; ctl.feedback = sm[7].cur; ctl.tone = sm[8].cur; ctl.mix = sm[9].cur;
    ctl.probability = p[pProb]->load();
    ctl.patternSeed = (int) p[pPattern]->load();
    ctl.drift = drift.current();
    ctl.drift2 = drift2.tick (n, sr, 0.03f);
    ctl.envelope = env.current();
    ctl.freeze = p[pFreeze]->load() > 0.5f;
    for (int d = 0; d < kNumDetails; ++d) ctl.d[d] = det[d]->load();

    effMacro[0].store (ctl.size); effMacro[1].store (ctl.density); effMacro[2].store (ctl.motion);
    effMacro[3].store (ctl.space); effMacro[4].store (ctl.pitch); effMacro[5].store (ctl.chaos);
    effMix.store (ctl.mix);
    pitchShown.store (ctl.pitchSemis);
    firstBlock = false;
}

void Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numIn = getTotalNumInputChannels(), numOut = getTotalNumOutputChannels();
    const int N = buffer.getNumSamples();
    for (int ch = numIn; ch < numOut; ++ch) buffer.clear (ch, 0, N);
    if (N == 0) return;

    // ---- tempo / transport
    double hostBpm = 0.0, hostPpq = 0.0; bool playing = false, havePpq = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) hostBpm = *b;
            if (auto q = pos->getPpqPosition()) { hostPpq = *q; havePpq = true; }
            playing = pos->getIsPlaying();
        }
    const bool useHost = p[pSync]->load() > 0.5f && hostBpm > 1.0;
    const double bpm = useHost ? hostBpm : (double) p[pBpm]->load();
    const bool hostPlaying = useHost && playing && havePpq;
    bpmShown.store ((float) bpm); hostTempo.store (useHost); hostRunning.store (hostPlaying);
    const double divQ = divisionQuarters ((int) p[pDivision]->load());
    const double qps = bpm / 60.0 / sr;

    const float* inL = buffer.getReadPointer (0);
    const float* inR = numIn > 1 ? buffer.getReadPointer (1) : inL;
    float* outL = buffer.getWritePointer (0);
    float* outR = numOut > 1 ? buffer.getWritePointer (1) : nullptr;

    float* eInL = scratch.data();          float* eInR = eInL + kSub;
    float* wetL = eInR + kSub;              float* wetR = wetL + kSub;
    float* auxL = wetR + kSub;              float* auxR = auxL + kSub;
    float* dryL = auxR + kSub;              float* dryR = dryL + kSub;

    const bool freezeParam = p[pFreeze]->load() > 0.5f;
    cap.setFreeze (freezeParam);
    frozenNow.store (cap.isFrozen() || freezeParam);
    const int target = juce::jlimit (0, kNumEngines - 1, (int) p[pEngine]->load());
    const float outGainTarget = dbToGain (p[pOutput]->load());

    float peakIn = 0, peakOut = 0, peakWL = 0, peakWR = 0;

    for (int off = 0; off < N; off += kSub)
    {
        const int n = std::min (kSub, N - off);
        float bp = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            dryL[i] = inL[off + i]; dryR[i] = inR[off + i];
            bp = std::max (bp, std::max (std::abs (dryL[i]), std::abs (dryR[i])));
        }
        peakIn = std::max (peakIn, bp);

        clock.advance (n, bpm, hostPlaying, hostPpq + qps * off, divQ, p[pSwing]->load(), p[pHumanize]->load(), clk);
        if (clk.numTicks > 0) stepNow.store ((int) (clk.ticks[0].step & 15));
        updateControls (n, clk.ppq, divQ, bp);

        // engine switching with an equal-power crossfade
        if (target != curEngine)
        {
            prevEngine = curEngine; curEngine = target; xfade = 0.0f;
            engines[(size_t) curEngine]->reset();
        }
        engineNow.store (curEngine);

        // input to the engines: dry + feedback return (fixed 32-sample loop delay)
        fbPath.setParams (ctl.feedback, (int) p[pFbRoute]->load(), p[pFbTone]->load(), p[pFbDrive]->load(), p[pFbDiff]->load());
        for (int i = 0; i < n; ++i)
        {
            const int r = (fbW - 32 + i) & 63;
            eInL[i] = dryL[i] + fbRing[0][(size_t) r];
            eInR[i] = dryR[i] + fbRing[1][(size_t) r];
            cap.write (eInL[i], eInR[i]);
            if (! cap.isFrozen())
            {
                ovPeak = std::max (ovPeak, std::max (std::abs (eInL[i]), std::abs (eInR[i])));
                if (++ovCount >= ovStep)
                {
                    const int w = overviewPos.load (std::memory_order_relaxed);
                    overview[(size_t) w].store (ovPeak, std::memory_order_relaxed);
                    overviewPos.store ((w + 1) % kOverview, std::memory_order_release);
                    ovCount = 0; ovPeak = 0.0f;
                }
            }
        }

        EngineContext ctx { ctl, clk, cap, vis, sr, 3.0 * sr };
        std::fill (wetL, wetL + n, 0.0f); std::fill (wetR, wetR + n, 0.0f);
        engines[(size_t) curEngine]->process (eInL, eInR, wetL, wetR, n, ctx);
        if (xfade < 1.0f && prevEngine >= 0)
        {
            std::fill (auxL, auxL + n, 0.0f); std::fill (auxR, auxR + n, 0.0f);
            engines[(size_t) prevEngine]->process (eInL, eInR, auxL, auxR, n, ctx);
            const float inc = 1.0f / (0.08f * sr);
            for (int i = 0; i < n; ++i)
            {
                const float a = std::min (1.0f, xfade + inc * (float) i);
                const float gi = std::sin (0.5f * kPi * a), go = std::cos (0.5f * kPi * a);
                wetL[i] = wetL[i] * gi + auxL[i] * go; wetR[i] = wetR[i] * gi + auxR[i] * go;
            }
            xfade = std::min (1.0f, xfade + inc * (float) n);
        }

        // ---- wet post: tone, feedback tap, width, space, safety
        wetTone[0].set (ctl.tone, sr); wetTone[1].set (ctl.tone, sr);
        const float widthT = 0.7f + 0.9f * ctl.space;
        const float sendT = ctl.space * ctl.space * 0.45f;
        spaceVerb.setParams (1.2f + 5.0f * ctl.space, 0.3f + 0.7f * ctl.space, 0.45f, 0.3f + 0.5f * ctl.motion);
        const float mixT = ctl.mix;
        for (int i = 0; i < n; ++i)
        {
            float l = wetTone[0].process (wetL[i]), r = wetTone[1].process (wetR[i]);

            float fl = l, fr = r; fbPath.process (fl, fr);
            const int w = (fbW + i) & 63;
            fbRing[0][(size_t) w] = fl; fbRing[1][(size_t) w] = fr;

            widthS += (widthT - widthS) * 0.002f; spaceSendS += (sendT - spaceSendS) * 0.002f;
            const float m = 0.5f * (l + r), s = 0.5f * (l - r) * widthS;
            l = m + s; r = m - s;
            if (spaceSendS > 0.0005f)
            {
                float vl, vr; spaceVerb.process (l * spaceSendS, r * spaceSendS, vl, vr);
                l += vl; r += vr;
            }
            limiter.process (l, r);
            peakWL = std::max (peakWL, std::abs (l)); peakWR = std::max (peakWR, std::abs (r));

            mixS += (mixT - mixS) * 0.004f; outS += (outGainTarget - outS) * 0.004f;
            const float dg = std::cos (0.5f * kPi * mixS), wg = std::sin (0.5f * kPi * mixS);
            const float oL = (dryL[i] * dg + l * wg) * outS, oR = (dryR[i] * dg + r * wg) * outS;
            if (outR != nullptr) { outL[off + i] = oL; outR[off + i] = oR; }
            else outL[off + i] = 0.5f * (oL + oR);
            peakOut = std::max (peakOut, std::max (std::abs (oL), std::abs (oR)));

            if (++scopeDiv >= 3)
            {
                scopeDiv = 0;
                const int sp = scopePos.load (std::memory_order_relaxed);
                scopeL[(size_t) sp].store (l, std::memory_order_relaxed); scopeR[(size_t) sp].store (r, std::memory_order_relaxed);
                scopePos.store ((sp + 1) % kScope, std::memory_order_release);
            }
        }
        fbW = (fbW + n) & 63;
    }

    // denormal / runaway safety on recursive state is handled inside the blocks; report telemetry
    fbGovernor.store (fbPath.governor());
    auto decay = [] (std::atomic<float>& a, float v) { a.store (std::max (v, a.load (std::memory_order_relaxed) * 0.85f), std::memory_order_relaxed); };
    decay (meterIn, peakIn); decay (meterOut, peakOut); decay (meterWetL, peakWL); decay (meterWetR, peakWR);
}

//==============================================================================
int Processor::getNumPrograms() { return (int) factoryPresets().size(); }
void Processor::setCurrentProgram (int i) { if (juce::isPositiveAndBelow (i, getNumPrograms())) loadFactoryPreset (i); }
const juce::String Processor::getProgramName (int i)
{
    const auto& f = factoryPresets();
    return juce::isPositiveAndBelow (i, (int) f.size()) ? f[(size_t) i].name : juce::String();
}

void Processor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("presetName", presetName, nullptr);
    state.setProperty ("factoryIndex", currentFactory, nullptr);
    juce::String lockBits;
    for (auto& l : locks) lockBits << (l.load() ? "1" : "0");
    state.setProperty ("locks", lockBits, nullptr);
    state.setProperty ("inspireMode", inspireMode.load(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void Processor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto vt = juce::ValueTree::fromXml (*xml);
            presetName = vt.getProperty ("presetName", "Init").toString();
            currentFactory = (int) vt.getProperty ("factoryIndex", -1);
            const auto lb = vt.getProperty ("locks", "").toString();
            for (int i = 0; i < kNumLocks && i < lb.length(); ++i) locks[i].store (lb[i] == '1');
            inspireMode.store ((int) vt.getProperty ("inspireMode", (int) Experimental));
            apvts.replaceState (vt);
        }
}

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor (*this); }
} // namespace mus

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new mus::Processor(); }
