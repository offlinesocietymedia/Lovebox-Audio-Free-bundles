#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include "LoveboxDsp.h"

class ToasterProcessor : public juce::AudioProcessor
{
public:
    ToasterProcessor();
    ~ToasterProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Lovebox Toaster"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;

    // Level match: output gain in dB for Heat = 0, 1, ... 10 (measured on noise and drum material).
    std::array<float, 11> makeupDb { { 0.0f, 1.40f, 2.40f, 1.91f, 1.54f, 1.33f, 1.19f, 1.08f, 1.00f, 0.94f, 0.90f } };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    float makeupAt (float heat) const noexcept;

    static constexpr int kChunk = 32;

    std::atomic<float>* heatParam = nullptr;
    juce::SmoothedValue<float> heatSm;

    juce::dsp::Oversampling<float> os { 2, 2, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, false };
    juce::dsp::DelayLine<float> dryDelay { 2048 }, hiDelay { 2048 };
    juce::AudioBuffer<float> hiBuf, dryBuf, hdBuf;

    lovebox::Biquad lp1, lp2;                    // 4th-order low band (clean bass passes through)
    lovebox::Biquad preMid, postLp, postMid, dcBlock;
    double sr = 44100.0;
    float latency = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ToasterProcessor)
};
