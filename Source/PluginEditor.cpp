#include "PluginEditor.h"
#include <BinaryData.h>

// All layout numbers are in "frame artwork pixels" (the frame image is 1468 x 811)
// and get scaled to the real window size.
namespace layout
{
    constexpr float frameW = 1468.0f, frameH = 811.0f;
    constexpr float panelX = 84.0f, panelY = 93.0f, panelW = 1300.0f, panelH = 621.0f;
    constexpr float objScale = 0.76f;        // mascot + radiator size
    constexpr float mascotCx = panelX + panelW * 0.19f;
    constexpr float radiatorCx = panelX + panelW * 0.505f;
    constexpr float baselineY = panelY + 492.0f;
    constexpr float mascotBase = 469.0f, radiatorBase = 444.0f;   // baseline row inside each image
    constexpr float knobCx = panelX + panelW * 0.835f, knobCy = panelY + 315.0f, knobD = 300.0f;
    constexpr float knobImageFraction = 0.952f;                    // knob diameter / image width
}

static juce::Image loadImage (const void* data, int size)
{
    return juce::ImageCache::getFromMemory (data, size);
}

void ImageKnobLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                             float startAngle, float endAngle, juce::Slider&)
{
    if (! knobImage.isValid()) return;
    const float angle = startAngle + pos * (endAngle - startAngle);
    const float cx = (float) x + (float) w * 0.5f, cy = (float) y + (float) h * 0.5f;
    const float side = (float) juce::jmin (w, h) / layout::knobImageFraction;
    const float s = side / (float) knobImage.getWidth();

    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImageTransformed (knobImage,
        juce::AffineTransform::scale (s)
            .translated (cx - side * 0.5f, cy - side * 0.5f)
            .followedBy (juce::AffineTransform::rotation (angle, cx, cy)), false);
}

RadiatorEditor::RadiatorEditor (RadiatorProcessor& p)
    : AudioProcessorEditor (&p), proc (p), attach (p.apvts, "heat", heatKnob)
{
    frame = loadImage (BinaryData::frame_png, BinaryData::frame_pngSize);
    lnf.knobImage = loadImage (BinaryData::knob_png, BinaryData::knob_pngSize);

    radiators = { loadImage (BinaryData::radiator_0_png, BinaryData::radiator_0_pngSize),
                  loadImage (BinaryData::radiator_1_png, BinaryData::radiator_1_pngSize),
                  loadImage (BinaryData::radiator_2_png, BinaryData::radiator_2_pngSize),
                  loadImage (BinaryData::radiator_3_png, BinaryData::radiator_3_pngSize),
                  loadImage (BinaryData::radiator_4_png, BinaryData::radiator_4_pngSize) };
    mascots   = { loadImage (BinaryData::mascot_0_png, BinaryData::mascot_0_pngSize),
                  loadImage (BinaryData::mascot_1_png, BinaryData::mascot_1_pngSize),
                  loadImage (BinaryData::mascot_2_png, BinaryData::mascot_2_pngSize),
                  loadImage (BinaryData::mascot_3_png, BinaryData::mascot_3_pngSize),
                  loadImage (BinaryData::mascot_4_png, BinaryData::mascot_4_pngSize) };

    heatKnob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    heatKnob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    heatKnob.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
    heatKnob.setLookAndFeel (&lnf);
    heatKnob.setDoubleClickReturnValue (true, 3.0);
    heatKnob.onValueChange = [this] { repaint(); };
    addAndMakeVisible (heatKnob);

    setSize (880, (int) std::round (880.0f * layout::frameH / layout::frameW));
}

RadiatorEditor::~RadiatorEditor() { heatKnob.setLookAndFeel (nullptr); }

void RadiatorEditor::resized()
{
    const float sc = (float) getWidth() / layout::frameW;
    const float d = layout::knobD * sc;
    heatKnob.setBounds (juce::Rectangle<float> (d, d)
                            .withCentre ({ layout::knobCx * sc, layout::knobCy * sc }).toNearestInt());
}

void RadiatorEditor::drawBlended (juce::Graphics& g, const std::array<juce::Image, 5>& imgs, float pos,
                                  float cx, float baselineY, float baselineInImage, float scale)
{
    const int i = juce::jlimit (0, 3, (int) std::floor (pos));
    const float raw = juce::jlimit (0.0f, 1.0f, pos - (float) i);
    // hold each state, then crossfade quickly in the middle (less ghosting)
    const float u = juce::jlimit (0.0f, 1.0f, (raw - 0.35f) / 0.30f);
    const float t = u * u * (3.0f - 2.0f * u);

    auto draw = [&] (const juce::Image& im, float alpha)
    {
        const float w = (float) im.getWidth() * scale, h = (float) im.getHeight() * scale;
        g.setOpacity (alpha);
        g.drawImage (im, juce::Rectangle<float> (cx - w * 0.5f, baselineY - baselineInImage * scale, w, h));
    };
    draw (imgs[(size_t) i], 1.0f);
    if (t > 0.001f) draw (imgs[(size_t) i + 1], t);
    g.setOpacity (1.0f);
}

void RadiatorEditor::paint (juce::Graphics& g)
{
    using namespace layout;
    const float sc = (float) getWidth() / frameW;
    const float pos = juce::jlimit (0.0f, 1.0f, (float) heatKnob.valueToProportionOfLength (heatKnob.getValue())) * 4.0f;

    g.fillAll (juce::Colour (0xff2a1608));
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (frame, getLocalBounds().toFloat());

    drawBlended (g, mascots,   pos, mascotCx * sc,   baselineY * sc, mascotBase,   objScale * sc);
    drawBlended (g, radiators, pos, radiatorCx * sc, baselineY * sc, radiatorBase, objScale * sc);

    const auto ink = juce::Colour (0xff3b1f0e);
    g.setColour (ink);
    g.setFont (juce::FontOptions (46.0f * sc, juce::Font::bold));
    g.drawText ("T H E   R A D I A T O R", juce::Rectangle<float> (panelX * sc, (panelY + 14.0f) * sc, panelW * sc, 70.0f * sc),
                juce::Justification::centred);
    g.setFont (juce::FontOptions (40.0f * sc, juce::Font::bold));
    g.drawText ("H E A T", juce::Rectangle<float> ((knobCx - 150.0f) * sc, (knobCy + 160.0f) * sc, 300.0f * sc, 50.0f * sc),
                juce::Justification::centred);
}
