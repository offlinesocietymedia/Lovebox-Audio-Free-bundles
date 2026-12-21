#pragma once
#include "PluginProcessor.h"

// Draws the knob artwork rotated to the current value.
class ImageKnobLookAndFeel : public juce::LookAndFeel_V4
{
public:
    juce::Image knobImage;
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
};

class RadiatorEditor : public juce::AudioProcessorEditor
{
public:
    explicit RadiatorEditor (RadiatorProcessor&);
    ~RadiatorEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void drawBlended (juce::Graphics&, const std::array<juce::Image, 5>&, float pos,
                      float centreX, float baselineY, float baselineInImage, float scale);

    RadiatorProcessor& proc;
    ImageKnobLookAndFeel lnf;
    juce::Slider heatKnob;
    juce::AudioProcessorValueTreeState::SliderAttachment attach;

    juce::Image frame;
    std::array<juce::Image, 5> radiators, mascots;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RadiatorEditor)
};
