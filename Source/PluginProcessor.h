#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <array>
#include "Wavetable.h"

namespace ID
{
    constexpr auto mode = "mode", classicAmt = "classicAmt", inGain = "inGain", outGain = "outGain",
                   envSrc = "envSrc", envAmt = "envAmt", denoise = "denoise", lfoRate = "lfoRate",
                   envAtk = "envAtk", envRel = "envRel",
                   wtOn = "wtOn", wtIdx = "wtIdx", posLo = "posLo", posHi = "posHi",
                   filtOn = "filtOn", filtType = "filtType", filtSlope = "filtSlope", cutLo = "cutLo", cutHi = "cutHi",
                   res = "res", fDrive = "fDrive", fMix = "fMix",
                   note = "note", midiOn = "midiOn", octave = "octave", pitch = "pitch", oscLevel = "oscLevel",
                   vcaAtk = "vcaAtk", vcaRel = "vcaRel",
                   subOn = "subOn", subLevel = "subLevel", subShape = "subShape", subDrive = "subDrive",
                   noise = "noise", width = "width", reverb = "reverb", eqLo = "eqLo", eqMid = "eqMid", eqHi = "eqHi",
                   finOn = "finOn", finAmt = "finAmt", finTime = "finTime", mix = "mix", preset = "preset";
}

class BassMorphProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    BassMorphProcessor();
    ~BassMorphProcessor() override { stopTimer(); }

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "BassMorph"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 1.5; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;

    // Presets
    static int numPresets();
    static juce::String presetName (int i);
    void applyPreset (int i);

    // Wavetable
    std::shared_ptr<Wavetable> getDisplayWavetable() const;
    juce::String loadCustomWavetable (const juce::File& f); // leer = OK
    bool isCustomWavetable() const { return customActive.load(); }
    juce::String getWavetableName() const;

    // Anzeige (vom Audio-Thread geschrieben)
    std::atomic<float> dispMod { 0.f }, dispIn { 0.f }, dispOut { 0.f }, dispCut { 0.f };
    std::atomic<bool> dispClip { false };
    std::atomic<int> midiNote { -1 };
    int effectiveNote() const;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    void timerCallback() override;
    void setPending (std::shared_ptr<Wavetable> w);
    std::shared_ptr<Wavetable> cachedBuiltin (int idx);

    struct Svf
    {
        float ic1 = 0, ic2 = 0;
        void reset() { ic1 = ic2 = 0; }
        inline void tick (float v0, float g, float k, float& lp, float& bp, float& hp)
        {
            const float a1 = 1.f / (1.f + g * (g + k)), a2 = g * a1, a3 = g * a2;
            const float v3 = v0 - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.f * v1 - ic1; ic2 = 2.f * v2 - ic2;
            lp = v2; bp = v1; hp = v0 - k * v1 - v2;
        }
    };

    double sr = 44100.0;
    // Audio-Thread-Zustand
    std::shared_ptr<Wavetable> wtAudio;
    float oscPhase = 0, subPhase = 0, lfoPhase = 0;
    float envF = 0, peakTrack = 0.05f, ampS = 0, subAmpS = 0, modSmooth = 0;
    Svf svfA, svfB;
    uint32_t rng = 12345;
    float noiseLp = 0;
    // Width
    std::vector<float> delayBuf; int delayPos = 0; float widthHp = 0;
    // EQ
    using IIR = juce::dsp::IIR::Filter<float>;
    IIR eqLoL, eqLoR, eqMidL, eqMidR, eqHiL, eqHiR;
    float lastEq[3] { 1e9f, 1e9f, 1e9f };
    juce::Reverb reverb;
    float duckS = 0;
    float compEnv = 0, compGain = 1;
    std::vector<float> dryL, dryR, wetL, wetR, rvL, rvR;
    float clipHold = 0;

    // Wavetable-Verwaltung
    mutable juce::SpinLock wtLock;
    std::shared_ptr<Wavetable> pendingWt, currentWt;
    bool hasPending = false;
    std::array<std::shared_ptr<Wavetable>, 16> builtinCache;
    int lastIdx = -1;
    std::atomic<bool> customActive { false };
    juce::String customPath;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BassMorphProcessor)
};
