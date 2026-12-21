#include "FryingPanEditor.h"
#include <FryingPanData.h>

using namespace lovebox;

namespace
{
    constexpr float dialCx = panelX + panelW * 0.775f, dialCy = panelY + 285.0f, dialD = 270.0f;
    constexpr float panCx = panelX + panelW * 0.325f, panBottom = panelY + panelH - 36.0f, panScale = 1.24f;
    constexpr float btnCx = dialCx, btnCy = panelY + 520.0f, btnW = 190.0f, btnH = 54.0f;
}

FryingPanEditor::FryingPanEditor (FryingPanProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      sizzleAttach (p.apvts, "sizzle", sizzleKnob), listenAttach (p.apvts, "listen", listenButton)
{
    frame       = loadImage (FryingPanData::frame_png, FryingPanData::frame_pngSize);
    title       = loadImage (FryingPanData::title_png, FryingPanData::title_pngSize);
    labelSizzle = loadImage (FryingPanData::label_sizzle_png, FryingPanData::label_sizzle_pngSize);
    listenButton.label = loadImage (FryingPanData::label_listen_png, FryingPanData::label_listen_pngSize);
    lnf.dial    = loadImage (FryingPanData::dial_png, FryingPanData::dial_pngSize);
    pan = { loadImage (FryingPanData::pan_0_png, FryingPanData::pan_0_pngSize),
            loadImage (FryingPanData::pan_1_png, FryingPanData::pan_1_pngSize),
            loadImage (FryingPanData::pan_2_png, FryingPanData::pan_2_pngSize),
            loadImage (FryingPanData::pan_3_png, FryingPanData::pan_3_pngSize),
            loadImage (FryingPanData::pan_4_png, FryingPanData::pan_4_pngSize) };

    sizzleKnob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    sizzleKnob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    sizzleKnob.setRotaryParameters (juce::degreesToRadians (dialStartDeg), juce::degreesToRadians (dialEndDeg), true);
    sizzleKnob.setLookAndFeel (&lnf);
    sizzleKnob.setDoubleClickReturnValue (true, 5.0);
    sizzleKnob.setPopupDisplayEnabled (true, true, this);
    shown = juce::jlimit (0.0f, 1.0f, (float) (sizzleKnob.getValue() / 10.0));
    addAndMakeVisible (sizzleKnob);
    listenButton.setTooltip ("Hear the part of the sound that is being taken out");
    addAndMakeVisible (listenButton);

    setSize (windowW, windowH());
    startTimerHz (30);
}

FryingPanEditor::~FryingPanEditor() { stopTimer(); sizzleKnob.setLookAndFeel (nullptr); }

void FryingPanEditor::resized()
{
    const float sc = (float) getWidth() / frameW;
    sizzleKnob.setBounds (juce::Rectangle<float> (dialD * sc, dialD * sc).withCentre ({ dialCx * sc, dialCy * sc }).toNearestInt());
    listenButton.setBounds (juce::Rectangle<float> (btnW * sc, btnH * sc).withCentre ({ btnCx * sc, btnCy * sc }).toNearestInt());
}

void FryingPanEditor::timerCallback()
{
    // The egg follows the Sizzle knob only (not the audio): the further the knob is turned, the more fried it gets.
    const float target = juce::jlimit (0.0f, 1.0f, (float) (sizzleKnob.getValue() / 10.0));
    if (std::abs (target - shown) > 0.0005f)
    {
        shown += (target - shown) * 0.35f;
        repaint();
    }
}

void FryingPanEditor::paint (juce::Graphics& g)
{
    const float sc = (float) getWidth() / frameW;
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (frame, getLocalBounds().toFloat());
    drawArtCentred (g, title, panelX + panelW * 0.5f, panelY + 44.0f, 0.5f, sc);

    // the egg gets more fried the further the Sizzle knob is turned
    const float w = (float) pan[0].getWidth() * panScale, h = (float) pan[0].getHeight() * panScale;
    drawStates (g, pan, shown * 4.0f, juce::Rectangle<float> ((panCx - w * 0.5f) * sc, (panBottom - h) * sc, w * sc, h * sc));

    drawDialTicks (g, dialCx, dialCy, dialD * 0.5f + 30.0f, sc, 11);
    drawArtCentred (g, labelSizzle, dialCx, dialCy + dialD * 0.5f + 34.0f, 0.5f, sc);
}
