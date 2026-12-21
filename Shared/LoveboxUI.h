#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <vector>

// Shared look of the Lovebox plugins. All layout numbers are in "frame artwork pixels"
// (the oak frame image is 1468 x 811) and get scaled to the real window size.
namespace lovebox
{
    constexpr float frameW = 1468.0f, frameH = 811.0f;
    constexpr float panelX = 84.0f, panelY = 93.0f, panelW = 1300.0f, panelH = 621.0f;
    constexpr int windowW = 880;
    inline int windowH() { return (int) std::lround ((double) windowW * frameH / frameW); }
    inline juce::Colour ink() { return juce::Colour (0xff3b1f0e); }

    inline juce::Image loadImage (const void* data, int size) { return juce::ImageCache::getFromMemory (data, size); }

    // hold each state, then crossfade quickly around the middle (less ghosting between states)
    inline float crossfade (float raw)
    {
        const float u = juce::jlimit (0.0f, 1.0f, (raw - 0.35f) / 0.30f);
        return u * u * (3.0f - 2.0f * u);
    }

    // All state images share one canvas size. pos runs from 0 to images.size() - 1.
    inline void drawStates (juce::Graphics& g, const std::vector<juce::Image>& imgs, float pos, juce::Rectangle<float> dest)
    {
        const int last = (int) imgs.size() - 1;
        pos = juce::jlimit (0.0f, (float) last, pos);
        const int i = juce::jmin (last - 1, (int) std::floor (pos));
        const float t = crossfade (pos - (float) i);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.setOpacity (1.0f);
        g.drawImage (imgs[(size_t) i], dest);
        if (t > 0.001f) { g.setOpacity (t); g.drawImage (imgs[(size_t) i + 1], dest); }
        g.setOpacity (1.0f);
    }

    // imgScale converts image pixels to artwork pixels, sc converts artwork pixels to window pixels
    inline juce::Rectangle<float> artRect (const juce::Image& img, float xArt, float yArt, float imgScale, float sc)
    {
        return { xArt * sc, yArt * sc, (float) img.getWidth() * imgScale * sc, (float) img.getHeight() * imgScale * sc };
    }
    inline void drawArt (juce::Graphics& g, const juce::Image& img, float xArt, float yArt, float imgScale, float sc)
    {
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.setOpacity (1.0f);
        g.drawImage (img, artRect (img, xArt, yArt, imgScale, sc));
    }
    inline void drawArtCentred (juce::Graphics& g, const juce::Image& img, float cxArt, float cyArt, float imgScale, float sc)
    {
        const float w = (float) img.getWidth() * imgScale, h = (float) img.getHeight() * imgScale;
        drawArt (g, img, cxArt - w * 0.5f, cyArt - h * 0.5f, imgScale, sc);
    }

    // Dial drawn from an image that points straight up. Static soft shadow, rotating dial.
    class ImageDialLookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        juce::Image dial;

        void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                               float startAngle, float endAngle, juce::Slider&) override
        {
            if (! dial.isValid()) return;
            const float side = (float) juce::jmin (w, h);
            const float cx = (float) x + (float) w * 0.5f, cy = (float) y + (float) h * 0.5f;
            const float angle = startAngle + pos * (endAngle - startAngle);

            g.setColour (juce::Colour (0x55200c02));
            g.fillEllipse (cx - side * 0.46f + side * 0.025f, cy - side * 0.46f + side * 0.05f, side * 0.92f, side * 0.92f);

            g.setColour (juce::Colours::black);            // image drawing uses the current colour's alpha
            g.setOpacity (1.0f);
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            g.drawImageTransformed (dial,
                juce::AffineTransform::scale (side / (float) dial.getWidth())
                    .translated (cx - side * 0.5f, cy - side * 0.5f)
                    .followedBy (juce::AffineTransform::rotation (angle, cx, cy)), false);
        }
    };

    constexpr float dialStartDeg = 225.0f, dialEndDeg = 495.0f;

    inline void drawDialTicks (juce::Graphics& g, float cxArt, float cyArt, float radiusArt, float sc, int count)
    {
        g.setColour (ink());
        for (int k = 0; k < count; ++k)
        {
            const float t = (float) k / (float) (count - 1);
            const float a = juce::degreesToRadians (dialStartDeg + t * (dialEndDeg - dialStartDeg));
            const float x = (cxArt + radiusArt * std::sin (a)) * sc, y = (cyArt - radiusArt * std::cos (a)) * sc;
            const float r = ((k == 0 || k == count - 1) ? 7.0f : 4.5f) * sc;
            g.fillEllipse (x - r, y - r, r * 2.0f, r * 2.0f);
        }
    }
}
