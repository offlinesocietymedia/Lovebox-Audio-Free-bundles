#include "PluginProcessor.h"
#include "PluginEditor.h"

juce::AudioProcessorValueTreeState::ParameterLayout RadiatorProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "heat", 1 }, "Heat",
        juce::NormalisableRange<float> (0.0f, 10.0f, 0.01f), 3.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (
            [] (float v, int) { return juce::String (v, 1); })));
    return layout;
}

RadiatorProcessor::RadiatorProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    heatParam = apvts.getRawParameterValue ("heat");
}

bool RadiatorProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto& in = l.getMainInputChannelSet();
    const auto& out = l.getMainOutputChannelSet();
    return in == out && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

void RadiatorProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) juce::jmax (samplesPerBlock, kChunk), 2 };

    oversampler.reset();
    oversampler.initProcessing ((size_t) kChunk);
    setLatencySamples (juce::roundToInt (oversampler.getLatencyInSamples()));

    for (auto& f : lowShelf)  { f.reset(); f.prepare (spec); }
    for (auto& f : highShelf) { f.reset(); f.prepare (spec); }
    for (auto& f : dcBlock)
    {
        f.reset(); f.prepare (spec);
        *f.coefficients = *juce::dsp::IIR::Coefficients<float>::makeHighPass (sampleRate, 8.0f, 0.707f);
    }

    heatSmoothed.reset (sampleRate, 0.05);
    heatSmoothed.setCurrentAndTargetValue (heatParam->load());
}

void RadiatorProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh = juce::jmin (buffer.getNumChannels(), 2);
    const int numSamples = buffer.getNumSamples();

    for (int i = getTotalNumInputChannels(); i < getTotalNumOutputChannels(); ++i)
        buffer.clear (i, 0, numSamples);

    heatSmoothed.setTargetValue (heatParam->load());

    for (int start = 0; start < numSamples; start += kChunk)
    {
        const int n = juce::jmin (kChunk, numSamples - start);
        heatSmoothed.skip (n);
        const float heat = heatSmoothed.getCurrentValue();   // 0..10
        const float amt  = heat / 10.0f;                      // 0..1
        const float e    = std::pow (amt, 0.7f);              // front-loaded curve: low settings are audible

        // Tone: more low-mid body, softer top end as it heats up.
        const auto lo = juce::dsp::IIR::Coefficients<float>::makeLowShelf (
            sr, 180.0f, 0.7f, juce::Decibels::decibelsToGain (4.8f * e));
        const auto hi = juce::dsp::IIR::Coefficients<float>::makeHighShelf (
            sr, 5000.0f, 0.7f, juce::Decibels::decibelsToGain (-5.5f * e));
        for (int c = 0; c < numCh; ++c)
        {
            *lowShelf[(size_t) c].coefficients  = *lo;
            *highShelf[(size_t) c].coefficients = *hi;
        }

        // Saturation (2x oversampled): asymmetric tanh gives warm even harmonics.
        const float drive = 1.0f + 4.2f * e * e + 1.6f * e;
        const float bias  = 0.16f * e;
        const float tb    = std::tanh (bias);
        const float norm  = 1.0f / (drive * (1.0f - tb * tb));
        // Level match (measured on pink noise and drum material): up to ~+1.3 dB at Heat 10.
        const float makeup = juce::Decibels::decibelsToGain (0.0127f * heat * heat);

        float* chans[2] = { buffer.getWritePointer (0, start),
                            numCh > 1 ? buffer.getWritePointer (1, start) : nullptr };
        juce::dsp::AudioBlock<float> block (chans, (size_t) numCh, (size_t) n);

        if (amt > 0.0005f)
        {
            auto up = oversampler.processSamplesUp (block);
            for (size_t c = 0; c < up.getNumChannels(); ++c)
            {
                auto* d = up.getChannelPointer (c);
                for (size_t i = 0; i < up.getNumSamples(); ++i)
                    d[i] = (std::tanh (d[i] * drive + bias) - tb) * norm;
            }
            oversampler.processSamplesDown (block);
        }
        else
        {
            // keep latency constant when fully off
            oversampler.processSamplesUp (block);
            oversampler.processSamplesDown (block);
        }

        const float outGain = makeup;
        for (int c = 0; c < numCh; ++c)
        {
            auto* d = chans[c];
            for (int i = 0; i < n; ++i)
            {
                float s = d[i];
                s = dcBlock[(size_t) c].processSample (s);
                s = lowShelf[(size_t) c].processSample (s);
                s = highShelf[(size_t) c].processSample (s);
                d[i] = s * outGain;
            }
        }
    }
}

juce::AudioProcessorEditor* RadiatorProcessor::createEditor() { return new RadiatorEditor (*this); }

void RadiatorProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void RadiatorProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RadiatorProcessor(); }
