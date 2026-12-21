#include "AccordionProcessor.h"
#include "AccordionEditor.h"

juce::AudioProcessorValueTreeState::ParameterLayout AccordionProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "width", 1 }, "Width",
        juce::NormalisableRange<float> (0.0f, 200.0f, 0.1f), 100.0f,
        juce::AudioParameterFloatAttributes()
            .withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; })
            .withLabel ("%")));
    return layout;
}

AccordionProcessor::AccordionProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    widthParam = apvts.getRawParameterValue ("width");
}

bool AccordionProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
        && l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void AccordionProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    const float k = (float) (sampleRate / 48000.0);
    ap[0].init (juce::roundToInt (149.0f * k), 0.5f);
    ap[1].init (juce::roundToInt (241.0f * k), 0.5f);
    ap[2].init (juce::roundToInt (389.0f * k), 0.5f);
    injHp.reset(); injLp.reset();
    injHp.setHighpass (sr, 300.0, 0.7071);
    injLp.setLowpass  (sr, 12000.0, 0.7071);
    envS = envM = 0.0f;
    envCoef = 1.0f - std::exp (-1.0f / (0.06f * (float) sampleRate));
    widthSm.reset (sampleRate, 0.03);
    widthSm.setCurrentAndTargetValue (widthParam->load());
}

void AccordionProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2) return;

    float* L = buffer.getWritePointer (0);
    float* R = buffer.getWritePointer (1);
    widthSm.setTargetValue (widthParam->load());

    for (int i = 0; i < numSamples; ++i)
    {
        const float v = widthSm.getNextValue();             // 0..200 (%)
        const float l = L[i], r = R[i];
        const float M = 0.5f * (l + r), S = 0.5f * (l - r);

        // always run the decorrelator and the envelopes, so nothing clicks when the slider moves
        float d = M;
        d = injLp.process (0, injHp.process (0, d));
        d = ap[2].process (ap[1].process (ap[0].process (d)));
        envS += (S * S - envS) * envCoef;
        envM += (M * M - envM) * envCoef;

        if (v == 100.0f) continue;                           // exactly transparent at the default

        float gS, inj = 0.0f;
        if (v < 100.0f)
        {
            gS = v * 0.01f;
        }
        else
        {
            const float u = (v - 100.0f) * 0.01f;            // 0..1
            gS = 1.0f + 0.6f * u;
            const float ratio = std::sqrt (envS / (envM + 1.0e-9f));
            const float monoish = 1.0f - lovebox::smoothstep (0.15f, 0.7f, ratio);
            inj = 0.55f * u * monoish * d;
        }
        const float s2 = gS * S + inj;
        L[i] = M + s2;
        R[i] = M - s2;
    }
}

juce::AudioProcessorEditor* AccordionProcessor::createEditor() { return new AccordionEditor (*this); }

void AccordionProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void AccordionProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

#ifndef LOVEBOX_DSP_TEST
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AccordionProcessor(); }
#endif
