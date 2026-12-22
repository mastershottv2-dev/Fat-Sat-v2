#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Params.h"
#include <array>

// FAT//SAT DSP. The processing code is ported verbatim from the VST3/VSTGUI
// version (Source/PluginProcessor.cpp of fat-sat-vst3-windows): ADAA
// asymmetric soft saturation, headroom dynamics, upward compression with
// program-dependent release, residual blend, DC blocker and post-isolation EQ.
// Parameter ranges and defaults match the VST3 build.
class FatSatProcessor final : public juce::AudioProcessor
{
public:
    FatSatProcessor();

    const juce::String getName() const override               { return JucePlugin_Name; }
    bool acceptsMidi() const override                         { return false; }
    bool producesMidi() const override                        { return false; }
    bool isMidiEffect() const override                        { return false; }
    double getTailLengthSeconds() const override              { return 0.0; }
    int getNumPrograms() override                             { return 1; }
    int getCurrentProgram() override                          { return 0; }
    void setCurrentProgram (int) override                     {}
    const juce::String getProgramName (int) override          { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}
    bool hasEditor() const override                           { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override                          {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

private:
    struct Biquad
    {
        double b0 {1}, b1 {0}, b2 {0}, a1 {0}, a2 {0}, z1 {0}, z2 {0};
        float process (float x) noexcept;
        void set (double nb0, double nb1, double nb2, double na0, double na1, double na2) noexcept;
        void highpass (double hz, double sr, double q = 0.70710678) noexcept;
        void peak (double hz, double db, double q, double sr) noexcept;
        void lowShelf (double hz, double db, double sr) noexcept;
        void highShelf (double hz, double db, double sr) noexcept;
        void clear() noexcept { z1 = z2 = 0; }
    };

    void resetDsp() noexcept;
    static float transfer (float x, float drive, float asym) noexcept;
    static double primitive (double x, double drive, double asym) noexcept;
    static float inputCeiling (float drive, float asym) noexcept;

    // Legacy shaper: the html prototype's WaveShaper-4x fallback path --
    // pointwise knee transfer over a 4x oversampler (32-tap windowed-sinc
    // polyphase up / decimating down), no headroom dynamics and no residual
    // blend (those live inside the ADAA worklet in the prototype).
    struct ShaperOs4x
    {
        std::array<float, 8> upHist {};
        std::array<float, 32> downHist {};
        int upIdx { 0 }, downIdx { 0 };
        void reset() noexcept { upHist.fill (0); downHist.fill (0); upIdx = downIdx = 0; }
    };
    ShaperOs4x os4x[2];
    float shapeLegacy (int ch, float x, float drive, float asym) noexcept;

    double sampleRate { 44100.0 };
    int channels { 2 };
    float fatness { 0.24f }, color { 0.5f }, upward { 0.5f }, bypass { 0.0f }, legacy { 0.0f };
    bool legacyMode { false };
    float envFast { 0 }, envSlow { 0 }, programTime { 0 }, lift { 0 }, amountSmoothed { 0 };
    float peakEnv { 0 }, bassSq { 0 }, headroomDb { 0 };
    bool adaaReady[2] { false, false };
    float prevX[2] { 0, 0 }, residualLP[2] { 0, 0 }, bassLP[2] { 0, 0 };
    float dcX[2] { 0, 0 }, dcY[2] { 0, 0 }, bypassMix { 0 };
    std::array<Biquad, 2> lowCut35, colorEq, sidechainHp, dcBlock, isoLow, isoPresence, isoHigh;

    std::atomic<float>* pFatness { nullptr };
    std::atomic<float>* pColor { nullptr };
    std::atomic<float>* pUpward { nullptr };
    std::atomic<float>* pBypass { nullptr };
    std::atomic<float>* pLegacy { nullptr };
};
