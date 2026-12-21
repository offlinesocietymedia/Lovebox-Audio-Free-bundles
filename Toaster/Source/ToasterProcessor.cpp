#include "ToasterProcessor.h"
#include "ToasterEditor.h"

namespace
{
    struct Sat { float bias, tb, gain2, clipT; };

    // Two-stage crunch: asymmetric tanh (warm even harmonics) pushed into an asymmetric clip (bite).
    inline float crunch (float x, const Sat& s) noexcept
    {
        float a = (std::tanh (x + s.bias) - s.tb) * s.gain2;
        const float pos = s.clipT, neg = -s.clipT * 0.82f;
        if (a > pos)      a = pos + (a - pos) * 0.04f;
        else if (a < neg) a = neg + (a - neg) * 0.04f;
        return a;
    }

    inline float softLimit (float x) noexcept
    {
        const float ax = std::fabs (x);
        if (ax < 0.8f) return x;
        return (x < 0.0f ? -1.0f : 1.0f) * (0.8f + 0.2f * std::tanh ((ax - 0.8f) / 0.2f));
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout ToasterProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "heat", 1 }, "Heat",
        juce::NormalisableRange<float> (0.0f, 10.0f, 0.01f), 4.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (
            [] (float v, int) { return juce::String (v, 1); })));
    return layout;
}

ToasterProcessor::ToasterProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    heatParam = apvts.getRawParameterValue ("heat");
}

bool ToasterProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto& in = l.getMainInputChannelSet();
    const auto& out = l.getMainOutputChannelSet();
    return in == out && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

float ToasterProcessor::makeupAt (float heat) const noexcept
{
    const float h = juce::jlimit (0.0f, 10.0f, heat);
    const int i = juce::jmin (9, (int) h);
    const float t = h - (float) i;
    return makeupDb[(size_t) i] * (1.0f - t) + makeupDb[(size_t) i + 1] * t;
}

void ToasterProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) kChunk, 2 };

    os.reset();
    os.initProcessing ((size_t) kChunk);
    latency = os.getLatencyInSamples();
    setLatencySamples (juce::roundToInt (latency));

    dryDelay.prepare (spec); hiDelay.prepare (spec);
    dryDelay.reset();        hiDelay.reset();
    // whole-sample delay: the dry path stays perfectly clean (a half-sample delay would dull the highs)
    dryDelay.setDelay ((float) juce::roundToInt (latency)); hiDelay.setDelay ((float) juce::roundToInt (latency));

    for (auto* f : { &lp1, &lp2, &preMid, &postLp, &postMid, &dcBlock }) f->reset();
    lp1.setLowpass (sr, 140.0, 0.70710678);
    lp2 = lp1;
    dcBlock.setHighpass (sr, 12.0, 0.7071);

    hiBuf.setSize (2, kChunk); dryBuf.setSize (2, kChunk); hdBuf.setSize (2, kChunk);
    heatSm.reset (sampleRate, 0.05);
    heatSm.setCurrentAndTargetValue (heatParam->load());
}

void ToasterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh = juce::jmin (buffer.getNumChannels(), 2);
    const int numSamples = buffer.getNumSamples();

    for (int i = getTotalNumInputChannels(); i < getTotalNumOutputChannels(); ++i)
        buffer.clear (i, 0, numSamples);

    heatSm.setTargetValue (heatParam->load());

    for (int start = 0; start < numSamples; start += kChunk)
    {
        const int n = juce::jmin (kChunk, numSamples - start);
        heatSm.skip (n);
        const float heat = heatSm.getCurrentValue();             // 0..10
        const float amt  = heat * 0.1f;
        const float e    = std::pow (amt, 0.75f);                // front-loaded: low settings already bite

        const float driveDb = 6.0f * juce::jmin (1.0f, heat) + 34.0f * e;     // up to +40 dB
        const float drive   = lovebox::dbToGain (driveDb);
        Sat sat;
        sat.bias  = 0.22f * e;
        sat.tb    = std::tanh (sat.bias);
        sat.gain2 = 1.0f + 1.2f * e;
        sat.clipT = 0.9f - 0.3f * e;
        const float mix = lovebox::smoothstep (0.0f, 0.15f, amt);

        // keep the crunched high band at the loudness of the original high band (reference peak 0.1)
        const float aRef = 0.1f;
        const float yRef = 0.5f * (std::fabs (crunch (aRef * drive, sat)) + std::fabs (crunch (-aRef * drive, sat)));
        const float satGain = aRef / juce::jmax (yRef, 1.0e-3f);

        preMid.setPeaking (sr, 1200.0, 0.9, 6.0 * e);
        postLp.setLowpass (sr, 20000.0 - 14500.0 * e, 0.7071);
        postMid.setPeaking (sr, 1800.0, 0.8, 3.0 * e);
        const float outGain = lovebox::dbToGain (makeupAt (heat));

        float* x[2] = { buffer.getWritePointer (0, start), numCh > 1 ? buffer.getWritePointer (1, start) : nullptr };

        for (int c = 0; c < numCh; ++c)
            for (int i = 0; i < n; ++i)
            {
                const float in   = x[c][i];
                const float low  = lp2.process (c, lp1.process (c, in));
                const float high = in - low;
                dryDelay.pushSample (c, in);
                hiDelay.pushSample (c, high);
                dryBuf.setSample (c, i, dryDelay.popSample (c));
                hdBuf.setSample  (c, i, hiDelay.popSample (c));
                hiBuf.setSample  (c, i, preMid.process (c, high) * drive);
            }

        juce::dsp::AudioBlock<float> full (hiBuf);
        auto sub = full.getSubsetChannelBlock (0, (size_t) numCh).getSubBlock (0, (size_t) n);
        {
            auto up = os.processSamplesUp (sub);
            for (size_t c = 0; c < up.getNumChannels(); ++c)
            {
                auto* d = up.getChannelPointer (c);
                for (size_t i = 0; i < up.getNumSamples(); ++i)
                    d[i] = crunch (d[i], sat);
            }
            os.processSamplesDown (sub);
        }

        for (int c = 0; c < numCh; ++c)
            for (int i = 0; i < n; ++i)
            {
                const float xd = dryBuf.getSample (c, i);
                const float wet = xd - hdBuf.getSample (c, i) + hiBuf.getSample (c, i) * satGain;
                float s = postLp.process (c, wet);
                s = postMid.process (c, s);
                s = dcBlock.process (c, s) * outGain;
                s = softLimit (s);
                x[c][i] = xd + mix * (s - xd);
            }
    }
}

juce::AudioProcessorEditor* ToasterProcessor::createEditor() { return new ToasterEditor (*this); }

void ToasterProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void ToasterProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

#ifndef LOVEBOX_DSP_TEST
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ToasterProcessor(); }
#endif
