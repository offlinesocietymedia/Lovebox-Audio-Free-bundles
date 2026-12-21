#pragma once
#include "PumpProcessor.h"
#include "LoveboxUI.h"

class PumpEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit PumpEditor (PumpProcessor&);
    ~PumpEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    static constexpr float artW = 1868.0f, artH = 900.0f;

private:
    int tileAt (juce::Point<float> p) const;          // p in window pixels
    int modeAt (juce::Point<float> p) const;
    juce::Rectangle<float> tileRect (int i, float sc) const;
    juce::Rectangle<float> pillRect (int i, float sc) const;
    juce::Rectangle<float> displayRect (float sc) const;
    void drawDisplay (juce::Graphics&, float sc);
    void drawTile (juce::Graphics&, int i, float sc);

    PumpProcessor& proc;
    lovebox::ImageDialLookAndFeel lnf;
    juce::Slider pumpKnob;
    juce::AudioProcessorValueTreeState::SliderAttachment pumpAttach;
    juce::ParameterAttachment curveAttach, modeAttach;
    int curveIdx = 0, modeIdx = 0, hover = -1;
    float shownDuck = 0.0f;

    juce::Image frame, title, labelPump, labelSync, labelAudio;
    std::vector<juce::Image> pump;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PumpEditor)
};
