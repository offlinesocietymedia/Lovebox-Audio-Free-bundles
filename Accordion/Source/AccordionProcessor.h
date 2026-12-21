#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <vector>
#include "LoveboxDsp.h"

// Stereo width. Width is mid/side based, so the mono sum (L + R) never changes:
//   below 100 %  the side signal is turned down, 0 % is exactly mono
//   100 %        untouched (bit-transparent)
//   above 100 %  the side signal is raised, and mono-ish sources get a little decorrelated width,
//                injected into the side channel only (so it still folds down to the same mono sum)
class AccordionProcessor : public juce::AudioProcessor
{
public:
    AccordionProcessor();
    ~AccordionProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Lovebox Accordion"; }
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

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    struct Allpass
    {
        std::vector<float> buf; int idx = 0; float g = 0.5f;
        void init (int len, float gain) { buf.assign ((size_t) juce::jmax (1, len), 0.0f); idx = 0; g = gain; }
        inline float process (float x) noexcept
        {
            const float d = buf[(size_t) idx];
            const float v = x + g * d;
            buf[(size_t) idx] = v;
            if (++idx >= (int) buf.size()) idx = 0;
            return d - g * v;
        }
    };

    std::atomic<float>* widthParam = nullptr;
    juce::SmoothedValue<float> widthSm;
    Allpass ap[3];
    lovebox::Biquad injHp, injLp;
    float envS = 0.0f, envM = 0.0f, envCoef = 0.001f;
    double sr = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AccordionProcessor)
};
