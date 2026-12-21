#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "LoveboxDsp.h"
#include "PumpCurves.h"

// Rhythmic volume ducking. One ducking curve per quarter note.
//   SYNC  - restarts the curve on every beat of the host (only while the host is playing)
//   AUDIO - restarts the curve whenever a kick (low-frequency hit) arrives on the sidechain input
// PUMP sets how much of the curve is applied (0 % = bypass, 100 % = the full curve).
class PumpProcessor : public juce::AudioProcessor
{
public:
    PumpProcessor();
    ~PumpProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Lovebox Pump"; }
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

    // for the editor
    std::atomic<float> uiPhase { -1.0f };     // position in the curve (0..1), or -1 when nothing is running
    std::atomic<float> uiGain  { 1.0f };      // current gain, 0..1

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    std::atomic<float>* pumpParam = nullptr;
    std::atomic<float>* curveParam = nullptr;
    std::atomic<float>* modeParam = nullptr;
    juce::SmoothedValue<float> amountSm;

    double sr = 44100.0;
    float gSm = 1.0f, gCoef = 0.01f;
    // audio trigger
    lovebox::Biquad scLp;
    float envFast = 0.0f, fastAtt = 0.0f, fastRel = 0.0f;
    bool armed = true;
    int refractory = 0;
    double audioPhase = 1.0;          // >= 1 means idle
    float lastPhase = -1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PumpProcessor)
};
