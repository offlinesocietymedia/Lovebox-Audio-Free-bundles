#pragma once
#include "AccordionProcessor.h"
#include "LoveboxUI.h"

class AccordionEditor : public juce::AudioProcessorEditor
{
public:
    explicit AccordionEditor (AccordionProcessor&);
    ~AccordionEditor() override = default;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    // Transparent area over the accordion: drag it out or in. Relative drag, double-click resets.
    struct DragArea : public juce::Component
    {
        AccordionEditor& owner;
        float startValue = 100.0f;
        explicit DragArea (AccordionEditor& o) : owner (o) { setMouseCursor (juce::MouseCursor::LeftRightResizeCursor); }
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent& e) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override;
    };

    // Transparent area over the MONO --- o --- WIDE track: grab the dot (or click anywhere on the track) and drag.
    struct TrackArea : public juce::Component
    {
        AccordionEditor& owner;
        explicit TrackArea (AccordionEditor& o) : owner (o) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void mouseDown (const juce::MouseEvent& e) override;
        void mouseDrag (const juce::MouseEvent& e) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override;
        float valueAt (const juce::MouseEvent& e) const;
    };

    void drawBellows (juce::Graphics& g, float x, float y, float w, float h, float sc, float stretch01);

    AccordionProcessor& proc;
    float widthValue = 100.0f;
    juce::ParameterAttachment widthAttach;
    DragArea drag { *this };
    TrackArea track { *this };

    juce::Image frame, title, labelWidth, labelMono, labelWide, cap;
    juce::Image bodySqueezed, bodyNormal, bodyWide;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AccordionEditor)
};
