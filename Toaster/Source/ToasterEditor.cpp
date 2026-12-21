#include "ToasterEditor.h"
#include <ToasterData.h>

using namespace lovebox;

namespace
{
    constexpr float dialCx = panelX + panelW * 0.745f, dialCy = panelY + 305.0f, dialD = 300.0f;
    constexpr float toastCx = panelX + panelW * 0.30f, toastBottom = panelY + panelH - 18.0f;
}

ToasterEditor::ToasterEditor (ToasterProcessor& p)
    : AudioProcessorEditor (&p), proc (p), attach (p.apvts, "heat", heatKnob)
{
    frame     = loadImage (ToasterData::frame_png, ToasterData::frame_pngSize);
    title     = loadImage (ToasterData::title_png, ToasterData::title_pngSize);
    labelHeat = loadImage (ToasterData::label_heat_png, ToasterData::label_heat_pngSize);
    lnf.dial  = loadImage (ToasterData::dial_png, ToasterData::dial_pngSize);
    toast = { loadImage (ToasterData::toast_0_png, ToasterData::toast_0_pngSize),
              loadImage (ToasterData::toast_1_png, ToasterData::toast_1_pngSize),
              loadImage (ToasterData::toast_2_png, ToasterData::toast_2_pngSize),
              loadImage (ToasterData::toast_3_png, ToasterData::toast_3_pngSize),
              loadImage (ToasterData::toast_4_png, ToasterData::toast_4_pngSize) };

    heatKnob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    heatKnob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    heatKnob.setRotaryParameters (juce::degreesToRadians (dialStartDeg), juce::degreesToRadians (dialEndDeg), true);
    heatKnob.setLookAndFeel (&lnf);
    heatKnob.setDoubleClickReturnValue (true, 4.0);
    heatKnob.setPopupDisplayEnabled (true, true, this);
    heatKnob.onValueChange = [this] { repaint(); };
    addAndMakeVisible (heatKnob);

    setSize (windowW, windowH());
}

ToasterEditor::~ToasterEditor() { heatKnob.setLookAndFeel (nullptr); }

void ToasterEditor::resized()
{
    const float sc = (float) getWidth() / frameW;
    heatKnob.setBounds (juce::Rectangle<float> (dialD * sc, dialD * sc)
                            .withCentre ({ dialCx * sc, dialCy * sc }).toNearestInt());
}

void ToasterEditor::paint (juce::Graphics& g)
{
    const float sc = (float) getWidth() / frameW;
    const float heat = (float) heatKnob.getValue();
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (frame, getLocalBounds().toFloat());
    drawArtCentred (g, title, panelX + panelW * 0.5f, panelY + 44.0f, 0.5f, sc);

    // the toaster: the bread goes from raw to burnt as Heat goes up
    const float w = (float) toast[0].getWidth(), h = (float) toast[0].getHeight();
    drawStates (g, toast, heat * 0.4f, juce::Rectangle<float> ((toastCx - w * 0.5f) * sc, (toastBottom - h) * sc, w * sc, h * sc));

    drawDialTicks (g, dialCx, dialCy, dialD * 0.5f + 30.0f, sc, 11);
    drawArtCentred (g, labelHeat, dialCx, dialCy + dialD * 0.5f + 38.0f, 0.5f, sc);
}
