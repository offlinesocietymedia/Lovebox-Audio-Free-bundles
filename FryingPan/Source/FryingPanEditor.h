#pragma once
#include "FryingPanProcessor.h"
#include "LoveboxUI.h"

// Small retro push-button with a lamp.
class LampButton : public juce::Button
{
public:
    LampButton() : juce::Button ("listen") { setClickingTogglesState (true); }
    juce::Image label;
    void paintButton (juce::Graphics& g, bool, bool) override
    {
        auto b = getLocalBounds().toFloat().reduced (3.0f);
        const bool on = getToggleState();
        const float rad = b.getHeight() * 0.5f;
        g.setColour (lovebox::ink());
        g.fillRoundedRectangle (b.translated (0.0f, 3.0f), rad);
        g.setColour (on ? juce::Colour (0xfff7c948) : juce::Colour (0xfffdeec9));
        g.fillRoundedRectangle (b, rad);
        g.setColour (lovebox::ink());
        g.drawRoundedRectangle (b, rad, 3.0f);
        const float d = b.getHeight() * 0.46f;
        juce::Rectangle<float> lamp (b.getX() + b.getHeight() * 0.30f, b.getCentreY() - d * 0.5f, d, d);
        g.setColour (on ? juce::Colour (0xffe5392b) : juce::Colour (0xffb89b78));
        g.fillEllipse (lamp);
        g.setColour (lovebox::ink());
        g.drawEllipse (lamp, 2.0f);
        if (label.isValid())
            g.drawImage (label, b.withTrimmedLeft (b.getHeight() * 0.85f).reduced (4.0f, b.getHeight() * 0.24f),
                         juce::RectanglePlacement::centred);
    }
};

class FryingPanEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit FryingPanEditor (FryingPanProcessor&);
    ~FryingPanEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;            // public so the offline snapshot tool can step it

private:
    FryingPanProcessor& proc;
    lovebox::ImageDialLookAndFeel lnf;
    juce::Slider sizzleKnob;
    LampButton listenButton;
    juce::AudioProcessorValueTreeState::SliderAttachment sizzleAttach;
    juce::AudioProcessorValueTreeState::ButtonAttachment listenAttach;

    juce::Image frame, title, labelSizzle;
    std::vector<juce::Image> pan;
    float shown = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FryingPanEditor)
};
