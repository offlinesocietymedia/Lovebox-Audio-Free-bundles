#include "FryingPanProcessor.h"
#include "FryingPanEditor.h"

namespace
{
    inline float onePole (double sr, double seconds) { return (float) (1.0 - std::exp (-1.0 / (seconds * sr))); }
}

juce::AudioProcessorValueTreeState::ParameterLayout FryingPanProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "sizzle", 1 }, "Sizzle",
        juce::NormalisableRange<float> (0.0f, 10.0f, 0.01f), 5.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (
            [] (float v, int) { return juce::String (v, 1); })));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "listen", 1 }, "Listen", false));
    return layout;
}

FryingPanProcessor::FryingPanProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    sizzleParam = apvts.getRawParameterValue ("sizzle");
    listenParam = apvts.getRawParameterValue ("listen");
}

bool FryingPanProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto& in = l.getMainInputChannelSet();
    const auto& out = l.getMainOutputChannelSet();
    return in == out && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

void FryingPanProcessor::updateBand (double hz)
{
    band.setBandpass (sr, hz, 1.0);
    fcApplied = hz;
}

void FryingPanProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    bodyHp.setHighpass (sr, 250.0, 0.7071);
    bodyLp.setLowpass  (sr, 2000.0, 0.7071);
    bodyLp2.setLowpass (sr, 2000.0, 0.7071);
    bodyHp.reset(); bodyLp.reset(); bodyLp2.reset(); band.reset(); cut.reset();
    for (int k = 0; k < kBank; ++k)
    {
        bankOn[k] = bankHz[k] < 0.42f * (float) sr;
        bank[k].reset();
        if (bankOn[k]) bank[k].setBandpass (sr, bankHz[k], 2.2);
        ek[k] = 0.0f;
    }
    fc = juce::jmin (7000.0, 0.4 * sr);
    updateBand (fc);

    aAtt  = onePole (sr, 0.0005);
    aRel  = onePole (sr, 0.015);
    aBody = onePole (sr, 0.008);
    aBank = onePole (sr, 0.006);
    gAtk  = (float) (1.0 - std::exp (-(double) kChunk / (0.0008 * sr)));
    gRel  = (float) (1.0 - std::exp (-(double) kChunk / (0.030 * sr)));

    es = eb = 0.0f; rref = -14.0f; gCur = 1.0; grSmooth = 0.0f;
    amountSm.reset (sampleRate, 0.05);
    amountSm.setCurrentAndTargetValue (sizzleParam->load() * 0.1f);
}

void FryingPanProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh = juce::jmin (buffer.getNumChannels(), 2);
    const int numSamples = buffer.getNumSamples();
    for (int i = getTotalNumInputChannels(); i < getTotalNumOutputChannels(); ++i)
        buffer.clear (i, 0, numSamples);

    amountSm.setTargetValue (sizzleParam->load() * 0.1f);
    const bool listen = listenParam->load() > 0.5f;
    float* ch0 = buffer.getWritePointer (0);
    float* ch1 = numCh > 1 ? buffer.getWritePointer (1) : nullptr;

    for (int start = 0; start < numSamples; start += kChunk)
    {
        const int n = juce::jmin (kChunk, numSamples - start);
        amountSm.skip (n);
        const float a = amountSm.getCurrentValue();             // 0..1

        // ---- decide the reduction for this chunk from the detector state ----
        const float ebDb = 10.0f * std::log10 (eb + 1.0e-12f);
        const float esDb = 10.0f * std::log10 (es + 1.0e-12f);
        const float R = esDb - ebDb;                             // sibilant band vs body of the voice, dB
        const bool active = ebDb > -66.0f && R > -45.0f;         // there is a voice (not silence)

        float grTarget = 0.0f;
        if (active)
        {
            // learn the typical high ratio (85th percentile tracker)
            if (R > rref) rref += 0.0034f; else rref -= 0.0006f;
            rref = juce::jlimit (-40.0f, 6.0f, rref);

            // follow the voice: centre of gravity of the band energies while it is sibilant
            if (R > -22.0f)
            {
                float sw = 0.0f, sl = 0.0f;
                for (int k = 0; k < kBank; ++k)
                    if (bankOn[k]) { sw += ek[k]; sl += ek[k] * std::log (bankHz[k]); }
                if (sw > 1.0e-12f)
                {
                    const double target = juce::jlimit (4500.0, 10000.0, (double) std::exp (sl / sw));
                    fc += (target - fc) * 0.01;
                    fc = juce::jmin (fc, 0.42 * sr);
                }
            }
            if (a > 0.003f)
            {
                const float thr = juce::jmax (-22.0f, rref + (4.0f - 8.0f * a));
                const float slope = 0.5f + 0.5f * a;
                grTarget = juce::jlimit (0.0f, 20.0f * a, (R - thr) * slope);
            }
        }
        if (std::fabs (fc - fcApplied) > 0.004 * fcApplied) updateBand (fc);
        const double gTarget = std::pow (10.0, -(double) grTarget * 0.05);
        dbgR = R; dbgGr = grTarget; dbgEs = esDb; dbgEb = ebDb;

        gCur += (gTarget - gCur) * (double) (gTarget < gCur ? gAtk : gRel);
        if (1.0 - gCur < 1.0e-6) { gCur = 1.0; cut.setCoeffs (1, 0, 0, 1, 0, 0); cut.reset(); }
        else                      cut.setPeaking (sr, fcApplied, 0.8, 20.0 * std::log10 (gCur));

        // ---- audio ----
        for (int i = 0; i < n; ++i)
        {
            const int idx = start + i;
            const float l = ch0[idx];
            const float r = ch1 ? ch1[idx] : l;
            const float bl = band.process (0, l);
            const float br = ch1 ? band.process (1, r) : bl;
            const float bm = 0.5f * (bl + br);
            const float m  = 0.5f * (l + r);

            const float body = bodyLp2.process (0, bodyLp.process (0, bodyHp.process (0, m)));
            const float bm2 = bm * bm;
            es += (bm2 - es) * (bm2 > es ? aAtt : aRel);
            eb += (body * body - eb) * aBody;
            for (int k = 0; k < kBank; ++k)
                if (bankOn[k]) { const float y = bank[k].process (0, m); ek[k] += (y * y - ek[k]) * aBank; }

            if (listen) { ch0[idx] = bl; if (ch1) ch1[idx] = br; }
            else        { ch0[idx] = cut.process (0, l); if (ch1) ch1[idx] = cut.process (1, r); }
        }

        // ---- gain reduction meter value ----
        const float grNow = (float) (-20.0 * std::log10 (juce::jmax (gCur, 1.0e-4)));
        grSmooth = grNow;
    }
    reductionDb.store (grSmooth);
    centreHz.store ((float) fc);
}

juce::AudioProcessorEditor* FryingPanProcessor::createEditor() { return new FryingPanEditor (*this); }

void FryingPanProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void FryingPanProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

#ifndef LOVEBOX_DSP_TEST
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new FryingPanProcessor(); }
#endif
