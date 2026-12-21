#pragma once
#include "ToasterProcessor.h"
#include "LoveboxUI.h"

class ToasterEditor : public juce::AudioProcessorEditor
{
public:
    explicit ToasterEditor (ToasterProcessor&);
    ~ToasterEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    ToasterProcessor& proc;
    lovebox::ImageDialLookAndFeel lnf;
    juce::Slider heatKnob;
    juce::AudioProcessorValueTreeState::SliderAttachment attach;

    juce::Image frame, title, labelHeat;
    std::vector<juce::Image> toast;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ToasterEditor)
};
