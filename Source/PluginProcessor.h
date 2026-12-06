// MUSCINAE — audio processor
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Params.h"
#include "dsp/Modulation.h"
#include "dsp/Effects.h"

namespace mus
{
enum LockGroup { LockEngine, LockSize, LockDensity, LockMotion, LockSpace, LockPitch, LockChaos,
                 LockMixOut, LockRhythm, LockMod, LockFeedback, LockDetails, kNumLocks };
inline const juce::StringArray& lockNames()
{
    static juce::StringArray s { "Engine", "Size", "Density", "Motion", "Space", "Pitch", "Chaos",
                                 "Mix & Output", "Rhythm", "Modulation", "Feedback", "Engine Detail" };
    return s;
}
enum InspireMode { Subtle, Experimental, Extreme };

struct FactoryPreset
{
    juce::String name, category;
    std::vector<std::pair<juce::String, float>> values; // real (denormalised) values
};
const std::vector<FactoryPreset>& factoryPresets();
const juce::StringArray& presetCategories();

class Processor : public juce::AudioProcessor
{
public:
    Processor();
    ~Processor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "MUSCINAE"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 30.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return juce::jmax (0, currentFactory); }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- message-thread API used by the editor
    void loadFactoryPreset (int index);
    bool loadUserPreset (const juce::File&);
    bool saveUserPreset (const juce::String& name);
    juce::File userPresetDir() const;
    juce::Array<juce::File> userPresets() const;
    void inspire (int mode);
    void initPatch();
    juce::String getPresetName() const { return presetName; }
    void setPresetName (const juce::String& n) { presetName = n; }
    int currentFactoryIndex() const { return currentFactory; }

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<bool> locks[kNumLocks];
    std::atomic<int> inspireMode { Experimental };

    // ---- audio -> UI telemetry
    VisFeed vis;
    std::atomic<float> effMacro[6] {}, effMix { 0.5f };
    std::atomic<float> meterIn { 0 }, meterOut { 0 }, meterWetL { 0 }, meterWetR { 0 };
    std::atomic<float> bpmShown { 120.0f }; std::atomic<bool> hostTempo { false }, hostRunning { false };
    std::atomic<float> fbGovernor { 1.0f }, modValue[6] {};
    std::atomic<float> pitchShown { 0.0f };
    std::atomic<bool> frozenNow { false };
    std::atomic<int> engineNow { 0 };
    static constexpr int kOverview = 256, kScope = 512;
    std::array<std::atomic<float>, kOverview> overview {};
    std::atomic<int> overviewPos { 0 };
    std::array<std::atomic<float>, kScope> scopeL {}, scopeR {};
    std::atomic<int> scopePos { 0 };
    std::atomic<int> stepNow { 0 };

private:
    void updateControls (int n, double ppq, double divQ, float blockPeak);
    void applyValues (const std::vector<std::pair<juce::String, float>>& values, bool resetFirst);
    void setParamReal (const juce::String& pid, float realValue);
    float rnd (float lo, float hi);

    std::array<std::unique_ptr<Engine>, kNumEngines> engines;
    CaptureBuffer cap;
    Clock clock; ClockBlock clk;
    LFO lfo1, lfo2; Drift drift, drift2; SampleHold sh; EnvFollower env;
    FeedbackPath fbPath;
    ToneTilt wetTone[2]; FDNReverb spaceVerb; SafetyLimiter limiter;
    Controls ctl;
    Smoothed sm[10];
    float sr = 48000.0f;
    int curEngine = 0, prevEngine = -1; float xfade = 1.0f;
    float fbRing[2][64] {}; int fbW = 0;
    float mixS = 0.5f, outS = 1.0f, widthS = 1.0f, spaceSendS = 0.0f;
    float ovPeak = 0.0f; int ovCount = 0, ovStep = 512, scopeDiv = 0;
    bool firstBlock = true;
    std::vector<float> scratch; // engine buffers (allocated in prepare)

    // raw parameter pointers
    std::atomic<float>* p[128] {};
    std::atomic<float>* det[kNumDetails] {};
    enum P { pEngine, pSize, pDensity, pMotion, pSpace, pPitch, pChaos, pMix, pOutput, pFreeze, pTone, pPitchMode,
             pSync, pBpm, pDivision, pSwing, pHumanize, pProb, pPattern, pFbAmt, pFbRoute, pFbTone, pFbDrive, pFbDiff,
             pL1Rate, pL1Sync, pL1Div, pL1Shape, pL2Rate, pL2Sync, pL2Div, pL2Shape, pDriftRate, pShDiv, pShSlew,
             pEnvA, pEnvR, pEnvS, pModBase };

    juce::String presetName { "Init" };
    int currentFactory = -1;
    juce::Random uiRandom;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Processor)
};
} // namespace mus
