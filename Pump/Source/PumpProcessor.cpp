#include "PumpProcessor.h"
#include "PumpEditor.h"

juce::AudioProcessorValueTreeState::ParameterLayout PumpProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "pump", 1 }, "Pump",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
        juce::AudioParameterFloatAttributes()
            .withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; })
            .withLabel ("%")));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "curve", 1 }, "Curve",
        juce::StringArray { "Punch", "Soft", "Late", "Snap", "Gate", "Long" }, 0));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "mode", 1 }, "Trigger",
        juce::StringArray { "Sync", "Audio" }, 0));
    return layout;
}

PumpProcessor::PumpProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",     juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output",    juce::AudioChannelSet::stereo(), true)
                          .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    pumpParam  = apvts.getRawParameterValue ("pump");
    curveParam = apvts.getRawParameterValue ("curve");
    modeParam  = apvts.getRawParameterValue ("mode");
    pumpcurves::tables();     // build the curve tables now, not on the audio thread
}

bool PumpProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto& in = l.getMainInputChannelSet();
    const auto& out = l.getMainOutputChannelSet();
    if (in != out || (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo())) return false;
    if (l.inputBuses.size() > 1)
    {
        const auto& sc = l.inputBuses.getReference (1);
        if (! sc.isDisabled() && sc != juce::AudioChannelSet::mono() && sc != juce::AudioChannelSet::stereo()) return false;
    }
    return true;
}

void PumpProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    gSm = 1.0f;
    gCoef = 1.0f - std::exp (-1.0f / (0.0004f * (float) sr));
    scLp.reset(); scLp.setLowpass (sr, 250.0, 0.7071);
    fastAtt = 1.0f - std::exp (-1.0f / (0.001f * (float) sr));
    fastRel = 1.0f - std::exp (-1.0f / (0.030f * (float) sr));
    envFast = 0.0f; armed = true; refractory = 0; audioPhase = 1.0;
    amountSm.reset (sampleRate, 0.02);
    amountSm.setCurrentAndTargetValue (pumpParam->load() * 0.01f);
}

void PumpProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();

    auto mainBuf = getBusBuffer (buffer, true, 0);
    const int numCh = mainBuf.getNumChannels();
    const float* scL = nullptr; const float* scR = nullptr;
    if (getBusCount (true) > 1 && getBus (true, 1) != nullptr && getBus (true, 1)->isEnabled())
    {
        auto sc = getBusBuffer (buffer, true, 1);
        if (sc.getNumChannels() > 0) { scL = sc.getReadPointer (0); scR = sc.getNumChannels() > 1 ? sc.getReadPointer (1) : scL; }
    }

    const int curve = juce::jlimit (0, pumpcurves::numCurves - 1, juce::roundToInt (curveParam->load()));
    const bool audioMode = modeParam->load() > 0.5f;
    amountSm.setTargetValue (pumpParam->load() * 0.01f);

    // host information
    double bpm = 120.0, ppq = 0.0; bool playing = false, havePpq = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = juce::jlimit (20.0, 400.0, *b);
            playing = pos->getIsPlaying();
            if (auto p = pos->getPpqPosition()) { ppq = *p; havePpq = true; }
        }
    const double beatsPerSample = bpm / (60.0 * sr);

    float* chans[2] = { mainBuf.getWritePointer (0), numCh > 1 ? mainBuf.getWritePointer (1) : nullptr };

    float phaseOut = -1.0f;
    for (int i = 0; i < n; ++i)
    {
        float f = 1.0f; float phase = -1.0f;
        if (! audioMode)
        {
            if (playing && havePpq)
            {
                double ph = ppq + (double) i * beatsPerSample; ph -= std::floor (ph);
                phase = (float) ph; f = pumpcurves::value (curve, phase);
            }
        }
        else
        {
            if (scL != nullptr)
            {
                const float s = scLp.process (0, 0.5f * (scL[i] + scR[i]));
                const float a = std::fabs (s);
                envFast += (a - envFast) * (a > envFast ? fastAtt : fastRel);
                if (refractory > 0) --refractory;
                const float thr = 0.02f;                      // about -34 dBFS in the (low-passed) sidechain
                if (armed && envFast > thr && refractory == 0) { audioPhase = 0.0; armed = false; refractory = (int) (0.08 * sr); }
                if (! armed && envFast < thr * 0.4f) armed = true;
            }
            if (audioPhase < 1.0)
            {
                phase = (float) audioPhase; f = pumpcurves::value (curve, phase);
                audioPhase += beatsPerSample;
            }
        }
        phaseOut = phase;
        const float amt = amountSm.getNextValue();
        const float target = 1.0f - amt * (1.0f - f);
        gSm += (target - gSm) * gCoef;
        for (int c = 0; c < numCh; ++c) chans[c][i] *= gSm;
    }
    uiPhase.store (phaseOut);
    uiGain.store (gSm);
}

juce::AudioProcessorEditor* PumpProcessor::createEditor() { return new PumpEditor (*this); }

void PumpProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void PumpProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

#ifndef LOVEBOX_DSP_TEST
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PumpProcessor(); }
#endif
