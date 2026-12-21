#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "LoveboxDsp.h"

// Smart de-esser.
//  * finds the sibilant band by itself (follows the voice between ~4.5 and 10 kHz)
//  * compares the sibilant band with the body of the voice, so it does not care how loud the track is
//  * learns what "normal" sibilance is for this take and only reduces what sticks out
//  * reduces just that band (the rest of the voice is left alone), both channels together
// Controls: Sizzle (how much), Listen (hear the band that is being taken out).
class FryingPanProcessor : public juce::AudioProcessor
{
public:
    FryingPanProcessor();
    ~FryingPanProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Lovebox Frying Pan"; }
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

    // read by the editor / tests
    std::atomic<float> reductionDb { 0.0f };      // current reduction in dB (>= 0)
    std::atomic<float> centreHz { 7000.0f };      // tracked sibilant centre frequency

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void updateBand (double hz);

    static constexpr int kChunk = 16;
    static constexpr int kBank = 5;

    std::atomic<float>* sizzleParam = nullptr;
    std::atomic<float>* listenParam = nullptr;
    juce::SmoothedValue<float> amountSm;

    lovebox::Biquad bodyHp, bodyLp, bodyLp2, band, cut, bank[kBank];
    double sr = 44100.0, fc = 7000.0, fcApplied = 0.0;
    float bankHz[kBank] = { 4800.0f, 5900.0f, 7200.0f, 8600.0f, 10200.0f };
    bool bankOn[kBank] = { true, true, true, true, true };

    float es = 0.0f, eb = 0.0f, ek[kBank] = { 0, 0, 0, 0, 0 };
    float aAtt = 0.0f, aRel = 0.0f, aBody = 0.0f, aBank = 0.0f, gAtk = 0.0f, gRel = 0.0f;   // gAtk/gRel are per 16-sample chunk
    float rref = -14.0f;       // learned "typical high" sibilance ratio, dB
    double gCur = 1.0;
    float grSmooth = 0.0f;
public:
    // debug numbers for the test program
    float dbgR = 0.0f, dbgThr = 0.0f, dbgGr = 0.0f, dbgEs = 0.0f, dbgEb = 0.0f;
private:

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FryingPanProcessor)
};
