#include "AccordionEditor.h"
#include <AccordionData.h>

using namespace lovebox;

namespace
{
    // layout in frame artwork pixels
    constexpr float bodyScale = 0.85f;
    constexpr float bodyX = panelX + 62.0f, bodyCy = panelY + 290.0f;
    constexpr float bodyContentRight = 440.0f, bodyContentTop = 4.0f, bodyContentH = 356.0f;   // inside the body image
    constexpr float capContentLeft = 4.0f, capContentTop = 6.0f, capContentH = 384.0f;         // inside the cap image
    constexpr float bellowsMin = 70.0f, bellowsMax = 560.0f;
    constexpr float trackY = panelY + 560.0f, trackX0 = panelX + 250.0f, trackX1 = panelX + panelW - 250.0f;
    constexpr float maxWidth = 200.0f;

    const juce::Colour redC (0xfff33a2e), creamC (0xfffdeec9);
}

AccordionEditor::AccordionEditor (AccordionProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      widthAttach (*p.apvts.getParameter ("width"), [this] (float v) { widthValue = v; repaint(); }, nullptr)
{
    frame      = loadImage (AccordionData::frame_png, AccordionData::frame_pngSize);
    title      = loadImage (AccordionData::title_png, AccordionData::title_pngSize);
    labelWidth = loadImage (AccordionData::label_width_png, AccordionData::label_width_pngSize);
    labelMono  = loadImage (AccordionData::label_mono_png, AccordionData::label_mono_pngSize);
    labelWide  = loadImage (AccordionData::label_wide_png, AccordionData::label_wide_pngSize);
    cap          = loadImage (AccordionData::acc_cap_png, AccordionData::acc_cap_pngSize);
    bodySqueezed = loadImage (AccordionData::acc_body_squeezed_png, AccordionData::acc_body_squeezed_pngSize);
    bodyNormal   = loadImage (AccordionData::acc_body_normal_png, AccordionData::acc_body_normal_pngSize);
    bodyWide     = loadImage (AccordionData::acc_body_wide_png, AccordionData::acc_body_wide_pngSize);

    addAndMakeVisible (drag);
    addAndMakeVisible (track);
    widthAttach.sendInitialUpdate();
    setSize (windowW, windowH());
}

void AccordionEditor::resized()
{
    const float sc = (float) getWidth() / frameW;
    const float total = bodyContentRight * bodyScale + bellowsMax + 260.0f;
    drag.setBounds (juce::Rectangle<float> (bodyX * sc, (bodyCy - 200.0f) * sc, total * sc, 400.0f * sc).toNearestInt());
    track.setBounds (juce::Rectangle<float> ((trackX0 - 40.0f) * sc, (trackY - 45.0f) * sc, (trackX1 - trackX0 + 80.0f) * sc, 90.0f * sc).toNearestInt());
}

// ---- the dot on the track: absolute position, so the dot follows the mouse ----
float AccordionEditor::TrackArea::valueAt (const juce::MouseEvent& e) const
{
    const float sc = (float) owner.getWidth() / frameW;
    const float xArt = (float) e.getEventRelativeTo (&owner).x / sc;
    return juce::jlimit (0.0f, maxWidth, (xArt - trackX0) / (trackX1 - trackX0) * maxWidth);
}

void AccordionEditor::TrackArea::mouseDown (const juce::MouseEvent& e)
{
    owner.widthAttach.beginGesture();
    owner.widthAttach.setValueAsPartOfGesture (valueAt (e));
}

void AccordionEditor::TrackArea::mouseDrag (const juce::MouseEvent& e)   { owner.widthAttach.setValueAsPartOfGesture (valueAt (e)); }
void AccordionEditor::TrackArea::mouseUp (const juce::MouseEvent&)       { owner.widthAttach.endGesture(); }
void AccordionEditor::TrackArea::mouseDoubleClick (const juce::MouseEvent&) { owner.widthAttach.setValueAsCompleteGesture (100.0f); }

void AccordionEditor::TrackArea::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    owner.widthAttach.setValueAsCompleteGesture (juce::jlimit (0.0f, maxWidth, owner.widthValue + w.deltaY * 40.0f));
}

void AccordionEditor::DragArea::mouseDown (const juce::MouseEvent&)
{
    startValue = owner.widthValue;
    owner.widthAttach.beginGesture();
}

void AccordionEditor::DragArea::mouseDrag (const juce::MouseEvent& e)
{
    const float sc = (float) owner.getWidth() / frameW;
    const float dxArt = (float) e.getDistanceFromDragStartX() / sc;
    const float v = juce::jlimit (0.0f, maxWidth, startValue + dxArt * (maxWidth / (bellowsMax - bellowsMin)));
    owner.widthAttach.setValueAsPartOfGesture (v);
}

void AccordionEditor::DragArea::mouseUp (const juce::MouseEvent&) { owner.widthAttach.endGesture(); }
void AccordionEditor::DragArea::mouseDoubleClick (const juce::MouseEvent&) { owner.widthAttach.setValueAsCompleteGesture (100.0f); }

void AccordionEditor::DragArea::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    owner.widthAttach.setValueAsCompleteGesture (juce::jlimit (0.0f, maxWidth, owner.widthValue + w.deltaY * 40.0f));
}

// Folded bellows: red and cream pleats. Compressed pleats bulge out, stretched pleats flatten.
void AccordionEditor::drawBellows (juce::Graphics& g, float x, float y, float w, float h, float sc, float stretch01)
{
    const int N = 18;
    const float pw = w / (float) N;
    const float amp = h * 0.075f * (1.0f - 0.85f * stretch01);
    auto topAt = [&] (int i) { return y + ((i & 1) ? amp : 0.0f); };
    auto botAt = [&] (int i) { return y + h - ((i & 1) ? amp : 0.0f); };

    for (int i = 0; i < N; ++i)
    {
        const float x0 = x + (float) i * pw, x1 = x0 + pw;
        juce::Path p;
        p.startNewSubPath (x0, topAt (i)); p.lineTo (x1, topAt (i + 1));
        p.lineTo (x1, botAt (i + 1));      p.lineTo (x0, botAt (i));
        p.closeSubPath();
        g.setColour ((i & 1) ? creamC : redC);
        g.fillPath (p);

        // shade the half of each pleat that folds away from the light
        juce::Path s;
        const float xm = (i & 1) ? x0 : x0 + pw * 0.5f, xn = (i & 1) ? x0 + pw * 0.5f : x1;
        s.startNewSubPath (xm, topAt (i)); s.lineTo (xn, topAt (i + 1)); s.lineTo (xn, botAt (i + 1)); s.lineTo (xm, botAt (i)); s.closeSubPath();
        g.setColour (juce::Colour (0x1a3b1f0e));
        g.fillPath (s);

        g.setColour (ink());
        g.drawLine (x1, topAt (i + 1), x1, botAt (i + 1), 2.4f * sc);
    }
    juce::Path outline;
    outline.startNewSubPath (x, topAt (0));
    for (int i = 1; i <= N; ++i) outline.lineTo (x + (float) i * pw, topAt (i));
    outline.startNewSubPath (x, botAt (0));
    for (int i = 1; i <= N; ++i) outline.lineTo (x + (float) i * pw, botAt (i));
    g.setColour (ink());
    g.strokePath (outline, juce::PathStrokeType (3.0f * sc, juce::PathStrokeType::mitered, juce::PathStrokeType::butt));
}

void AccordionEditor::paint (juce::Graphics& g)
{
    const float sc = (float) getWidth() / frameW;
    const float v = widthValue;
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (frame, getLocalBounds().toFloat());
    drawArtCentred (g, title, panelX + panelW * 0.5f, panelY + 44.0f, 0.5f, sc);

    // geometry
    const float s = bodyScale;
    const float bodyH = (float) bodyNormal.getHeight() * s;
    const float bodyY = bodyCy - bodyH * 0.5f;
    const float contentTop = bodyY + bodyContentTop * s, contentH = bodyContentH * s;
    const float bodyRight = bodyX + bodyContentRight * s;
    const float L = bellowsMin + (bellowsMax - bellowsMin) * v / maxWidth;
    const float cs = contentH / capContentH;
    const float bellowsRight = bodyRight + L;

    // bellows go behind the body and the end cap
    drawBellows (g, (bodyRight - 14.0f) * sc, (contentTop + contentH * 0.035f) * sc,
                 (L + 14.0f + capContentLeft * cs + 10.0f) * sc, contentH * 0.93f * sc, sc, (v) / maxWidth);

    drawArt (g, cap, bellowsRight - capContentLeft * cs + 8.0f, contentTop - capContentTop * cs, cs, sc);

    // body face: squeezed below default, wide above
    const float wS = 1.0f - lovebox::smoothstep (38.0f, 56.0f, v);     // quick swaps, so two faces are never blended for long
    const float wW = lovebox::smoothstep (146.0f, 164.0f, v);
    drawArt (g, bodyNormal, bodyX, bodyY, s, sc);
    if (wS > 0.001f) { g.setOpacity (wS); g.drawImage (bodySqueezed, artRect (bodySqueezed, bodyX, bodyY, s, sc)); }
    if (wW > 0.001f) { g.setOpacity (wW); g.drawImage (bodyWide,     artRect (bodyWide,     bodyX, bodyY, s, sc)); }
    g.setOpacity (1.0f);

    // position marker: MONO --- o --- WIDE
    drawArtCentred (g, labelWidth, panelX + panelW * 0.5f, trackY - 52.0f, 0.5f, sc);
    drawArtCentred (g, labelMono, trackX0 - 110.0f, trackY, 0.5f, sc);
    drawArtCentred (g, labelWide, trackX1 + 100.0f, trackY, 0.5f, sc);
    g.setColour (ink());
    g.drawLine (trackX0 * sc, trackY * sc, trackX1 * sc, trackY * sc, 6.0f * sc);
    for (int k = 0; k < 3; ++k)
    {
        const float tx = (trackX0 + (trackX1 - trackX0) * (float) k * 0.5f) * sc;
        g.drawLine (tx, (trackY - 12.0f) * sc, tx, (trackY + 12.0f) * sc, 4.0f * sc);
    }
    const float mx = (trackX0 + (trackX1 - trackX0) * v / maxWidth) * sc, r = 17.0f * sc;
    g.setColour (redC);   g.fillEllipse (mx - r, trackY * sc - r, 2.0f * r, 2.0f * r);
    g.setColour (ink());  g.drawEllipse (mx - r, trackY * sc - r, 2.0f * r, 2.0f * r, 4.0f * sc);
}
