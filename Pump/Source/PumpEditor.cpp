#include "PumpEditor.h"
#include <PumpData.h>

using namespace lovebox;

namespace
{
    // layout in frame-artwork pixels (the frame image is 1868 x 900)
    constexpr float pPanelY = 93.0f;
    constexpr float dispX = 640.0f, dispY = 185.0f, dispW = 790.0f, dispH = 400.0f;
    constexpr float tileS = 120.0f, tileGap = 14.0f, tileY = 612.0f;
    constexpr float knobCx = 1620.0f, knobCy = 330.0f, knobD = 255.0f;
    constexpr float pillW = 125.0f, pillH = 50.0f, pillGap = 10.0f, pillY = 645.0f;
    constexpr float mascotCx = 352.0f, mascotBottom = 790.0f, mascotScale = 0.9f;

    const juce::Colour screenC (0xff2b170b), creamC (0xfffdeec9), redC (0xfff33a2e), yellowC (0xfff7c948), tileC (0xff4a2c18);

    juce::Path curvePath (int curve, juce::Rectangle<float> r, float amount)
    {
        juce::Path p; const int N = 160;
        for (int k = 0; k <= N; ++k)
        {
            const float x = (float) k / (float) N;
            const float f = pumpcurves::value (curve, x);
            const float y = 1.0f - amount * (1.0f - f);
            const float px = r.getX() + x * r.getWidth(), py = r.getBottom() - y * r.getHeight();
            if (k == 0) p.startNewSubPath (px, py); else p.lineTo (px, py);
        }
        return p;
    }
}

PumpEditor::PumpEditor (PumpProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      pumpAttach (p.apvts, "pump", pumpKnob),
      curveAttach (*p.apvts.getParameter ("curve"), [this] (float v) { curveIdx = juce::roundToInt (v); repaint(); }, nullptr),
      modeAttach  (*p.apvts.getParameter ("mode"),  [this] (float v) { modeIdx  = juce::roundToInt (v); repaint(); }, nullptr)
{
    frame     = loadImage (PumpData::frame_png, PumpData::frame_pngSize);
    title     = loadImage (PumpData::title_png, PumpData::title_pngSize);
    labelPump = loadImage (PumpData::label_pump_png, PumpData::label_pump_pngSize);
    labelSync = loadImage (PumpData::label_sync_png, PumpData::label_sync_pngSize);
    labelAudio= loadImage (PumpData::label_audio_png, PumpData::label_audio_pngSize);
    lnf.dial  = loadImage (PumpData::dial_png, PumpData::dial_pngSize);
    pump = { loadImage (PumpData::pump_0_png, PumpData::pump_0_pngSize),
             loadImage (PumpData::pump_1_png, PumpData::pump_1_pngSize),
             loadImage (PumpData::pump_2_png, PumpData::pump_2_pngSize) };

    pumpKnob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    pumpKnob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    pumpKnob.setRotaryParameters (juce::degreesToRadians (dialStartDeg), juce::degreesToRadians (dialEndDeg), true);
    pumpKnob.setLookAndFeel (&lnf);
    pumpKnob.setDoubleClickReturnValue (true, 100.0);
    pumpKnob.setPopupDisplayEnabled (true, true, this);
    pumpKnob.onValueChange = [this] { repaint(); };
    addAndMakeVisible (pumpKnob);

    curveAttach.sendInitialUpdate();
    modeAttach.sendInitialUpdate();
    setSize (1000, juce::roundToInt (1000.0f * artH / artW));
    startTimerHz (30);
}

PumpEditor::~PumpEditor() { stopTimer(); pumpKnob.setLookAndFeel (nullptr); }

void PumpEditor::resized()
{
    const float sc = (float) getWidth() / artW;
    pumpKnob.setBounds (juce::Rectangle<float> (knobD * sc, knobD * sc).withCentre ({ knobCx * sc, knobCy * sc }).toNearestInt());
}

juce::Rectangle<float> PumpEditor::tileRect (int i, float sc) const
{
    return { (dispX + (float) i * (tileS + tileGap)) * sc, tileY * sc, tileS * sc, tileS * sc };
}
juce::Rectangle<float> PumpEditor::pillRect (int i, float sc) const
{
    const float total = 2.0f * pillW + pillGap, x0 = knobCx - total * 0.5f;
    return { (x0 + (float) i * (pillW + pillGap)) * sc, pillY * sc, pillW * sc, pillH * sc };
}
juce::Rectangle<float> PumpEditor::displayRect (float sc) const { return { dispX * sc, dispY * sc, dispW * sc, dispH * sc }; }

int PumpEditor::tileAt (juce::Point<float> p) const
{
    const float sc = (float) getWidth() / artW;
    for (int i = 0; i < pumpcurves::numCurves; ++i) if (tileRect (i, sc).contains (p)) return i;
    return -1;
}
int PumpEditor::modeAt (juce::Point<float> p) const
{
    const float sc = (float) getWidth() / artW;
    for (int i = 0; i < 2; ++i) if (pillRect (i, sc).contains (p)) return i;
    return -1;
}

void PumpEditor::mouseDown (const juce::MouseEvent& e)
{
    const auto p = e.position;
    if (const int t = tileAt (p); t >= 0) { curveAttach.setValueAsCompleteGesture ((float) t); return; }
    if (const int m = modeAt (p); m >= 0) { modeAttach.setValueAsCompleteGesture ((float) m); return; }
}
void PumpEditor::mouseMove (const juce::MouseEvent& e)
{
    const int h = tileAt (e.position);
    if (h != hover) { hover = h; repaint(); }
    setMouseCursor ((h >= 0 || modeAt (e.position) >= 0) ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}
void PumpEditor::mouseExit (const juce::MouseEvent&) { if (hover != -1) { hover = -1; repaint(); } }

void PumpEditor::timerCallback()
{
    const float duck = juce::jlimit (0.0f, 1.0f, 1.0f - proc.uiGain.load());
    shownDuck += (duck - shownDuck) * (duck > shownDuck ? 0.65f : 0.30f);
    repaint();
}

void PumpEditor::drawTile (juce::Graphics& g, int i, float sc)
{
    const auto r = tileRect (i, sc);
    const bool sel = i == curveIdx, hot = i == hover;
    g.setColour (ink());
    g.fillRoundedRectangle (r.translated (0.0f, 4.0f * sc), 16.0f * sc);                   // little shadow
    g.setColour (sel ? yellowC : (hot ? tileC.brighter (0.25f) : tileC));
    g.fillRoundedRectangle (r, 16.0f * sc);
    g.setColour (ink());
    g.drawRoundedRectangle (r, 16.0f * sc, 3.5f * sc);
    const auto inner = r.reduced (24.0f * sc, 28.0f * sc);
    g.setColour (sel ? ink() : creamC);
    g.strokePath (curvePath (i, inner, 1.0f), juce::PathStrokeType (5.0f * sc, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void PumpEditor::drawDisplay (juce::Graphics& g, float sc)
{
    const auto r = displayRect (sc);
    g.setColour (ink());
    g.fillRoundedRectangle (r.expanded (6.0f * sc), 26.0f * sc);
    g.setColour (screenC);
    g.fillRoundedRectangle (r, 22.0f * sc);

    auto plot = r.reduced (34.0f * sc, 34.0f * sc);
    // beat grid: 4 sixteenth notes, plus the middle line
    g.setColour (creamC.withAlpha (0.10f));
    for (int k = 1; k < 4; ++k) g.drawLine (plot.getX() + plot.getWidth() * (float) k / 4.0f, plot.getY(), plot.getX() + plot.getWidth() * (float) k / 4.0f, plot.getBottom(), 2.0f * sc);
    g.drawLine (plot.getX(), plot.getCentreY(), plot.getRight(), plot.getCentreY(), 2.0f * sc);
    g.setColour (creamC.withAlpha (0.22f));
    g.drawLine (plot.getX(), plot.getBottom(), plot.getRight(), plot.getBottom(), 2.5f * sc);

    const float amount = (float) pumpKnob.getValue() * 0.01f;
    auto path = curvePath (curveIdx, plot, amount);
    juce::Path fill (path);
    fill.lineTo (plot.getRight(), plot.getBottom()); fill.lineTo (plot.getX(), plot.getBottom()); fill.closeSubPath();
    g.setColour (redC.withAlpha (0.22f));
    g.fillPath (fill);
    g.setColour (creamC.withAlpha (0.25f));
    g.strokePath (path, juce::PathStrokeType (12.0f * sc, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (creamC);
    g.strokePath (path, juce::PathStrokeType (5.5f * sc, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float ph = proc.uiPhase.load();
    if (ph >= 0.0f)
    {
        const float x = plot.getX() + ph * plot.getWidth();
        const float y = plot.getBottom() - (1.0f - amount * (1.0f - pumpcurves::value (curveIdx, ph))) * plot.getHeight();
        g.setColour (yellowC.withAlpha (0.55f));
        g.drawLine (x, plot.getY(), x, plot.getBottom(), 3.0f * sc);
        g.setColour (ink());      g.fillEllipse (x - 15.0f * sc, y - 15.0f * sc, 30.0f * sc, 30.0f * sc);
        g.setColour (yellowC);    g.fillEllipse (x - 11.0f * sc, y - 11.0f * sc, 22.0f * sc, 22.0f * sc);
    }
}

void PumpEditor::paint (juce::Graphics& g)
{
    const float sc = (float) getWidth() / artW;
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (frame, getLocalBounds().toFloat());
    drawArtCentred (g, title, artW * 0.5f, pPanelY + 44.0f, 0.5f, sc);

    // the pump mascot: the handle goes down as the sound ducks
    const float w = (float) pump[0].getWidth() * mascotScale, h = (float) pump[0].getHeight() * mascotScale;
    drawStates (g, pump, shownDuck * 2.0f, { (mascotCx - w * 0.5f) * sc, (mascotBottom - h) * sc, w * sc, h * sc });

    drawDisplay (g, sc);
    for (int i = 0; i < pumpcurves::numCurves; ++i) drawTile (g, i, sc);

    drawDialTicks (g, knobCx, knobCy, knobD * 0.5f + 30.0f, sc, 11);
    drawArtCentred (g, labelPump, knobCx, knobCy + knobD * 0.5f + 40.0f, 0.5f, sc);

    for (int i = 0; i < 2; ++i)
    {
        const auto r = pillRect (i, sc); const bool on = i == modeIdx;
        g.setColour (ink());       g.fillRoundedRectangle (r.translated (0.0f, 3.0f * sc), r.getHeight() * 0.5f);
        g.setColour (on ? yellowC : creamC);  g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        g.setColour (ink());       g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 3.0f * sc);
        const auto& lab = i == 0 ? labelSync : labelAudio;
        g.setOpacity (1.0f);
        g.drawImage (lab, r.reduced (r.getHeight() * 0.4f, r.getHeight() * 0.27f), juce::RectanglePlacement::centred);
    }
}
