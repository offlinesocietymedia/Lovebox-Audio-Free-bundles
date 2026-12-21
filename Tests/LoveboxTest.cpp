// Offline checks for the Lovebox plugins: levels, width maths, de-esser behaviour, NaN safety, UI snapshots.
#include <juce_audio_utils/juce_audio_utils.h>
#include "ToasterProcessor.h"
#include "AccordionProcessor.h"
#include "FryingPanProcessor.h"
#include "PumpProcessor.h"
#include "PumpEditor.h"
#include "ToasterEditor.h"
#include "AccordionEditor.h"
#include "FryingPanEditor.h"
#include <random>
#include <cstdio>

using Buf = juce::AudioBuffer<float>;
static const double SR = 48000.0;

static void setParam (juce::AudioProcessorValueTreeState& a, const char* id, float v)
{
    auto* p = a.getParameter (id);
    p->setValueNotifyingHost (p->convertTo0to1 (v));
}

static void run (juce::AudioProcessor& p, Buf& b)
{
    juce::MidiBuffer m;
    for (int s = 0; s < b.getNumSamples(); s += 512)
    {
        const int n = juce::jmin (512, b.getNumSamples() - s);
        Buf v (b.getArrayOfWritePointers(), b.getNumChannels(), s, n);
        p.processBlock (v, m);
    }
}

static double rmsDb (const Buf& b, int from = 0, int to = -1)
{
    if (to < 0) to = b.getNumSamples();
    double s = 0; long n = 0;
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = from; i < to; ++i) { s += (double) b.getSample (c, i) * b.getSample (c, i); ++n; }
    return 10.0 * std::log10 (s / (double) n + 1e-20);
}

// pink-ish noise (Voss-McCartney style via filtering white noise)
static Buf pinkNoise (int n, float rmsDbTarget, unsigned seed)
{
    std::mt19937 g (seed); std::normal_distribution<float> d;
    Buf b (2, n);
    for (int c = 0; c < 2; ++c)
    {
        float b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
        for (int i = 0; i < n; ++i)
        {
            const float w = d (g);
            b0 = 0.99886f * b0 + w * 0.0555179f; b1 = 0.99332f * b1 + w * 0.0750759f;
            b2 = 0.96900f * b2 + w * 0.1538520f; b3 = 0.86650f * b3 + w * 0.3104856f;
            b4 = 0.55000f * b4 + w * 0.5329522f; b5 = -0.7616f * b5 - w * 0.0168980f;
            b.setSample (c, i, b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362f); b6 = w * 0.115926f;
        }
    }
    const float k = std::pow (10.0f, (rmsDbTarget - (float) rmsDb (b)) / 20.0f);
    b.applyGain (k);
    return b;
}

// drum-ish: decaying noise bursts + low sine thumps
static Buf drums (int n, float peak)
{
    std::mt19937 g (7); std::normal_distribution<float> d;
    Buf b (2, n); b.clear();
    const int step = (int) (SR * 0.25);
    for (int t = 0; t * step < n; ++t)
        for (int i = 0; i < step && t * step + i < n; ++i)
        {
            const float env = std::exp (-(float) i / (float) (SR * ((t % 2) ? 0.04 : 0.12)));
            const float x = ((t % 2) ? d (g) * 0.5f : std::sin (2.0f * 3.14159f * 60.0f * (float) i / (float) SR) * 0.9f + d (g) * 0.1f) * env;
            b.addSample (0, t * step + i, x); b.addSample (1, t * step + i, x);
        }
    b.applyGain (peak / b.getMagnitude (0, n));
    return b;
}

static bool anyBad (const Buf& b)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < b.getNumSamples(); ++i)
            if (! std::isfinite (b.getSample (c, i))) return true;
    return false;
}

static int fails = 0;
static void check (bool ok, const juce::String& what) { std::printf ("  [%s] %s\n", ok ? "ok" : "FAIL", what.toRawUTF8()); if (! ok) ++fails; }

// ---------------------------------------------------------------- Toaster
static void testToaster (bool fit)
{
    std::printf ("TOASTER\n");
    ToasterProcessor p; p.setRateAndBufferSizeDetails (SR, 512); p.prepareToPlay (SR, 512);
    std::printf ("  latency %d samples\n", p.getLatencySamples());
    auto noise = pinkNoise ((int) SR * 4, -18.0f, 1);
    auto drm = drums ((int) SR * 4, 0.5f);

    std::array<float, 11> table {};
    for (int h = 0; h <= 10; ++h)
    {
        double acc[2] = {};
        for (int k = 0; k < 2; ++k)
        {
            Buf b (k ? drm : noise);
            const float in = (float) rmsDb (b, (int) SR, b.getNumSamples());
            p.prepareToPlay (SR, 512);
            setParam (p.apvts, "heat", (float) h);
            for (int w = 0; w < 4; ++w) { Buf z (2, 4800); z.clear(); run (p, z); }   // let smoothing settle
            run (p, b);
            acc[k] = rmsDb (b, (int) SR, b.getNumSamples()) - in;
            if (anyBad (b)) check (false, "NaN/Inf at heat " + juce::String (h));
        }
        table[(size_t) h] = (float) (-0.5 * (acc[0] + acc[1]));
        std::printf ("  heat %2d: noise %+5.2f dB  drums %+5.2f dB  (fit makeup %+5.2f)\n", h, acc[0], acc[1], table[(size_t) h]);
    }
    if (fit)
    {
        std::printf ("  TABLE:");
        for (auto v : table) std::printf (" %.2ff,", v);
        std::printf ("\n");
    }
    // transparency at heat 0
    {
        Buf b (noise); const Buf ref (noise);
        p.prepareToPlay (SR, 512); setParam (p.apvts, "heat", 0.0f);
        for (int w = 0; w < 4; ++w) { Buf z (2, 4800); z.clear(); run (p, z); }
        run (p, b);
        const int lat = p.getLatencySamples();
        double err = 0, sig = 0;
        for (int i = (int) SR; i < b.getNumSamples() - lat; ++i)
        { const double e = b.getSample (0, i + lat) - ref.getSample (0, i); err += e * e; sig += (double) ref.getSample (0, i) * ref.getSample (0, i); }
        std::printf ("  heat 0 residual vs input: %.1f dB (latency %d)\n", 10 * std::log10 (err / sig + 1e-20), lat);
        { int best = 0; double bc = -1e9;
          for (int L = 0; L < 200; ++L) { double c = 0; for (int i = 48000; i < 60000; ++i) c += ref.getSample (0, i) * b.getSample (0, i + L); if (c > bc) { bc = c; best = L; } }
          std::printf ("    best lag %d\n", best); }
        for (int i = 100000; i < 100006; ++i) std::printf ("    in %+.5f  out(lat) %+.5f  out(lat-1) %+.5f\n", ref.getSample (0, i), b.getSample (0, i + lat), b.getSample (0, i + lat - 1));
    }
    // extreme input
    {
        Buf b = drums ((int) SR, 4.0f); p.prepareToPlay (SR, 512); setParam (p.apvts, "heat", 10.0f); run (p, b);
        const float pk = b.getMagnitude (0, (int) (SR * 0.3), b.getNumSamples() - (int) (SR * 0.3));
        check (! anyBad (b) && pk < 1.05f, "huge input stays finite and limited, peak " + juce::String (pk, 2));
    }
}

// ---------------------------------------------------------------- Accordion
static void testAccordion()
{
    std::printf ("ACCORDION\n");
    AccordionProcessor p; p.setRateAndBufferSizeDetails (SR, 512); p.prepareToPlay (SR, 512);
    auto stereo = pinkNoise ((int) SR * 3, -18.0f, 3);       // independent L/R pink = very wide
    Buf mono (2, stereo.getNumSamples());                     // dual mono
    for (int i = 0; i < mono.getNumSamples(); ++i) { mono.setSample (0, i, stereo.getSample (0, i)); mono.setSample (1, i, stereo.getSample (0, i)); }

    auto settle = [&] (float w) { setParam (p.apvts, "width", w); for (int k = 0; k < 3; ++k) { Buf z (2, 4800); z.clear(); run (p, z); } };

    { Buf b (stereo); p.prepareToPlay (SR, 512); settle (100.0f); run (p, b);
      bool same = true; for (int i = 0; i < b.getNumSamples(); ++i) if (b.getSample (0, i) != stereo.getSample (0, i) || b.getSample (1, i) != stereo.getSample (1, i)) { same = false; break; }
      check (same, "100 % is bit-identical"); }
    { Buf b (stereo); p.prepareToPlay (SR, 512); settle (0.0f); run (p, b);
      float mx = 0; for (int i = (int) SR; i < b.getNumSamples(); ++i) mx = juce::jmax (mx, std::fabs (b.getSample (0, i) - b.getSample (1, i)));
      check (mx < 1e-6f, "0 % is exact mono (max L-R " + juce::String (mx, 8) + ")"); }

    for (float w : { 30.0f, 150.0f, 200.0f })
        for (int src = 0; src < 2; ++src)
        {
            const Buf& in = src ? mono : stereo; Buf b (in); p.prepareToPlay (SR, 512); settle (w); run (p, b);
            double dm = 0; double sOut = 0, mOut = 0;
            for (int i = (int) SR; i < b.getNumSamples(); ++i)
            {
                const double mi = 0.5 * (in.getSample (0, i) + in.getSample (1, i)), mo = 0.5 * (b.getSample (0, i) + b.getSample (1, i));
                dm = juce::jmax (dm, std::fabs (mi - mo));
                const double so = 0.5 * (b.getSample (0, i) - b.getSample (1, i)); sOut += so * so; mOut += mo * mo;
            }
            std::printf ("  width %3.0f %s: max mono-sum change %.2e, side/mid %+5.1f dB\n", w, src ? "dual-mono" : "wide pink ", dm, 10 * std::log10 (sOut / (mOut + 1e-20) + 1e-20));
            check (dm < 1e-5, "mono sum unchanged");
        }
    { Buf b = drums ((int) SR, 2.0f); settle (200.0f); run (p, b); check (! anyBad (b), "no NaN at 200 %"); }
}

// ---------------------------------------------------------------- Frying pan: synthetic voice
// vowel = buzzy harmonic series (f0 with formant-ish tilt); "s" = high-passed noise 5-9 kHz; "sh" = 2.5-6 kHz
static Buf voice (int n, double f0, double sFc, float vowelDb, float sDb, std::vector<std::pair<int,int>>* sibRegions, unsigned seed)
{
    std::mt19937 g (seed); std::normal_distribution<float> d;
    Buf b (1, n); b.clear();
    juce::dsp::IIR::Filter<float> hp, lp; lp.coefficients = juce::dsp::IIR::Coefficients<float>::makeBandPass (SR, sFc, 1.1f);
    const int syl = (int) (SR * 0.5);
    double ph = 0;
    for (int t = 0; t * syl < n; ++t)
    {
        const int s0 = t * syl, vEnd = s0 + (int) (SR * 0.30), sEnd = s0 + (int) (SR * 0.45);
        for (int i = s0; i < juce::jmin (n, sEnd); ++i)
        {
            float x = 0;
            if (i < vEnd)
            {
                const float env = std::sin (3.14159f * (float) (i - s0) / (float) (vEnd - s0));
                ph += 2 * 3.14159265 * f0 * (1.0 + 0.02 * std::sin (i * 1e-4)) / SR;
                for (int h = 1; h < 30 && f0 * h < 5000; ++h) x += std::sin ((float) (ph * h)) / (float) (h * h * 0.15 + 0.5) * (float) std::exp (-std::pow ((f0 * h - 700.0) / 900.0, 2) * 0.0 );
                x *= env * std::pow (10.0f, vowelDb / 20.0f) * 0.12f;
            }
            else
            {
                const float env = std::sin (3.14159f * (float) (i - vEnd) / (float) (sEnd - vEnd));
                x = lp.processSample (d (g)) * env * std::pow (10.0f, sDb / 20.0f) * 0.12f * 1.0f;
            }
            b.setSample (0, i, x);
        }
        if (sibRegions) sibRegions->push_back ({ vEnd + 2000, sEnd - 2000 });
    }
    return b;
}

static void testFryingPan()
{
    std::printf ("FRYING PAN\n");
    FryingPanProcessor p; p.setRateAndBufferSizeDetails (SR, 512);
    const int n = (int) SR * 12;

    for (double fc : { 6500.0, 8500.0 })
        for (float level : { -30.0f, -6.0f })
        {
            std::vector<std::pair<int,int>> sib;
            auto v = voice (n, 120.0, fc, 0.0f, 0.0f, &sib, 11);
            // scale so the vowel RMS equals "level" dBFS and duplicate to stereo
            const float k = std::pow (10.0f, (level - (float) rmsDb (v)) / 20.0f);
            v.applyGain (k);
            Buf in (2, n); in.copyFrom (0, 0, v, 0, 0, n); in.copyFrom (1, 0, v, 0, 0, n);
            Buf out (in);
            p.prepareToPlay (SR, 512); setParam (p.apvts, "sizzle", 6.0f); setParam (p.apvts, "listen", 0.0f);
            run (p, out);
            // compare the later half (after the detector has learned)
            double vIn = 0, vOut = 0, sIn = 0, sOut = 0; long vn = 0, sn = 0;
            for (int t = 12; t < n / (int) (SR * 0.5); ++t)
            {
                const int s0 = t * (int) (SR * 0.5);
                for (int i = s0 + 2000; i < s0 + (int) (SR * 0.28); ++i) { vIn += in.getSample (0, i) * in.getSample (0, i); vOut += out.getSample (0, i) * out.getSample (0, i); ++vn; }
                for (int i = s0 + (int) (SR * 0.31); i < s0 + (int) (SR * 0.44); ++i) { sIn += in.getSample (0, i) * in.getSample (0, i); sOut += out.getSample (0, i) * out.getSample (0, i); ++sn; }
            }
            const double dv = 10 * std::log10 (vOut / vIn), ds = 10 * std::log10 (sOut / sIn);
            std::printf ("  s-centre %5.0f Hz, level %+4.0f dB: vowel %+5.2f dB, sibilant %+5.2f dB, tracked fc %5.0f Hz\n", fc, level, dv, ds, p.centreHz.load());
            check (dv > -0.6, "vowels untouched");
            check (ds < -2.0, "sibilants reduced");
            check (! anyBad (out), "finite");
        }

    // harsh vs normal sibilants: the harsh ones (+7 dB) should be reduced more, at several Sizzle settings
    for (float sz : { 3.0f, 6.0f, 10.0f })
    {
        const int nn = (int) SR * 16;
        Buf v (1, nn); v.clear();
        std::vector<int> harsh;
        for (int t = 0; t * (int) (SR * 0.5) + (int) (SR * 0.5) < nn; ++t)
        {
            const bool h = (t % 4) == 3;
            auto syl = voice ((int) (SR * 0.5), 120.0, 7500.0, 0.0f, h ? 3.0f : -4.0f, nullptr, 100 + (unsigned) t);
            for (int i = 0; i < syl.getNumSamples(); ++i) v.setSample (0, t * (int) (SR * 0.5) + i, syl.getSample (0, i));
            if (h) harsh.push_back (t);
        }
        v.applyGain (std::pow (10.0f, (-18.0f - (float) rmsDb (v)) / 20.0f));
        Buf in (2, nn); in.copyFrom (0, 0, v, 0, 0, nn); in.copyFrom (1, 0, v, 0, 0, nn);
        Buf out (in); p.prepareToPlay (SR, 512); setParam (p.apvts, "sizzle", sz);
        double rs[2] = {}, gs[2] = {}, as[2] = {}, fcs = 0, es_[2] = {}, eb_[2] = {}; int cnt[2] = {};
        { juce::MidiBuffer mb; for (int s = 0; s < nn; s += 256) { Buf vw (out.getArrayOfWritePointers(), 2, s, 256); p.processBlock (vw, mb);
            const int t = s / (int) (SR * 0.5), off = s % (int) (SR * 0.5); if (t >= 8 && off > (int) (SR * 0.33) && off < (int) (SR * 0.42)) { const int k = (t % 4) == 3; rs[k] += p.dbgR; es_[k] += p.dbgEs; eb_[k] += p.dbgEb; gs[k] += p.dbgGr; as[k] += p.reductionDb.load(); fcs += p.centreHz.load(); ++cnt[k]; } } }
        std::printf ("  [dbg sizzle %.0f] normal: R %.1f target GR %.1f actual %.1f | harsh: R %.1f target GR %.1f actual %.1f | fc %.0f\n", sz, rs[0] / cnt[0], gs[0] / cnt[0], as[0] / cnt[0], rs[1] / cnt[1], gs[1] / cnt[1], as[1] / cnt[1], fcs / (cnt[0] + cnt[1]));
        std::printf ("      es %.1f / eb %.1f (normal)   es %.1f / eb %.1f (harsh)\n", es_[0] / cnt[0], eb_[0] / cnt[0], es_[1] / cnt[1], eb_[1] / cnt[1]);
        double a[2] = {}, b[2] = {}; 
        for (int t = 8; t * (int) (SR * 0.5) + (int) (SR * 0.5) < nn; ++t)
        {
            const int k = ((t % 4) == 3) ? 1 : 0, s0 = t * (int) (SR * 0.5);
            for (int i = s0 + (int) (SR * 0.31); i < s0 + (int) (SR * 0.44); ++i) { a[k] += in.getSample (0, i) * in.getSample (0, i); b[k] += out.getSample (0, i) * out.getSample (0, i); }
        }
        std::printf ("      input sib energy normal %.1f dB, harsh %.1f dB\n", 10 * std::log10 (a[0] / 1e5), 10 * std::log10 (a[1] / 1e5));
        std::printf ("  Sizzle %4.1f: normal s %+5.2f dB, harsh s %+5.2f dB\n", sz, 10 * std::log10 (b[0] / a[0]), 10 * std::log10 (b[1] / a[1]));
    }

    // Sizzle = 0 is transparent
    {
        auto v = voice (n / 2, 120.0, 7000.0, 0.0f, 8.0f, nullptr, 5); v.applyGain (0.3f);
        Buf in (2, v.getNumSamples()); in.copyFrom (0, 0, v, 0, 0, v.getNumSamples()); in.copyFrom (1, 0, v, 0, 0, v.getNumSamples());
        Buf out (in); p.prepareToPlay (SR, 512); setParam (p.apvts, "sizzle", 0.0f); run (p, out);
        float mx = 0; for (int i = (int) (SR * 0.5); i < in.getNumSamples(); ++i) mx = juce::jmax (mx, std::fabs (in.getSample (0, i) - out.getSample (0, i)));
        check (mx < 1e-6f, "Sizzle 0 is bit-transparent (max diff " + juce::String (mx, 8) + ")");
    }
    // Pure low-frequency material with no sibilance should not be touched
    {
        auto nz = pinkNoise (n / 2, -20.0f, 9); Buf out (nz);
        p.prepareToPlay (SR, 512); setParam (p.apvts, "sizzle", 10.0f); run (p, out);
        std::printf ("  pink noise at Sizzle 10: change %+5.2f dB\n", rmsDb (out, (int) SR) - rmsDb (nz, (int) SR));
    }
    // silence, then DC and clicks
    { Buf z (2, 48000); z.clear(); z.setSample (0, 100, 1.0f); run (p, z); check (! anyBad (z), "silence/click finite"); }
}

static void testOsLatency()
{
    juce::dsp::Oversampling<float> os { 2, 2, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, false };
    os.initProcessing (32); os.reset();
    std::vector<float> out;
    for (int blk = 0; blk < 10; ++blk)
    {
        juce::AudioBuffer<float> b (2, 32); b.clear(); if (blk == 0) { b.setSample (0, 0, 1.0f); }
        juce::dsp::AudioBlock<float> ab (b);
        os.processSamplesUp (ab); os.processSamplesDown (ab);
        for (int i = 0; i < 32; ++i) out.push_back (b.getSample (0, i));
    }
    int pk = 0; for (int i = 0; i < (int) out.size(); ++i) if (std::fabs (out[(size_t) i]) > std::fabs (out[(size_t) pk])) pk = i;
    std::printf ("OVERSAMPLER: reported latency %.2f, impulse peak at %d (value %.3f)\n", os.getLatencyInSamples(), pk, out[(size_t) pk]);
}

static void testPanDebug()
{
    FryingPanProcessor p; p.setRateAndBufferSizeDetails (SR, 512);
    for (float sd : { 8.0f, 15.0f })
    {
        auto v = voice ((int) SR, 120.0, 7500.0, 0.0f, sd, nullptr, 3);
        v.applyGain (0.5f);
        Buf in (2, v.getNumSamples()); in.copyFrom (0, 0, v, 0, 0, v.getNumSamples()); in.copyFrom (1, 0, v, 0, 0, v.getNumSamples());
        p.prepareToPlay (SR, 512); setParam (p.apvts, "sizzle", 6.0f);
        juce::MidiBuffer mb;
        std::printf ("DBG sib %.0f dB:\n", sd);
        for (int s = 0; s + 256 <= in.getNumSamples() / 2; s += 256)
        {
            Buf vw (in.getArrayOfWritePointers(), 2, s, 256);
            const double rin = rmsDb (vw);
            p.processBlock (vw, mb);
            if (s % 2560 == 0) std::printf ("  t=%.2f in %.1f dB  es %.1f eb %.1f R %.1f GR %.1f\n", s / SR, rin, p.dbgEs, p.dbgEb, p.dbgR, p.dbgGr);
        }
    }
}

// ---------------------------------------------------------------- Pump
struct FakeHead : juce::AudioPlayHead
{
    double ppq = 0.0, bpm = 120.0; bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setPpqPosition (ppq); i.setBpm (bpm); i.setIsPlaying (playing); return i; }
};

static void testPump()
{
    std::printf ("PUMP\n");
    PumpProcessor p;
    juce::AudioProcessor::BusesLayout lay; lay.inputBuses.add (juce::AudioChannelSet::stereo()); lay.inputBuses.add (juce::AudioChannelSet::stereo()); lay.outputBuses.add (juce::AudioChannelSet::stereo());
    check (p.setBusesLayout (lay), "stereo + sidechain layout accepted");
    p.setRateAndBufferSizeDetails (SR, 512);
    // the Punch curve against the points read from the Kickstart screenshot
    std::printf ("  Punch curve: ");
    for (float x : { 0.0f, 0.08f, 0.227f, 0.294f, 0.40f, 0.5f, 0.9f, 0.9999f }) std::printf ("%.3f->%.2f ", x, pumpcurves::value (0, x));
    std::printf ("\n");
    check (pumpcurves::value (0, 0.08f) < 0.03f && std::fabs (pumpcurves::value (0, 0.227f) - 0.49f) < 0.05f && pumpcurves::value (0, 0.6f) > 0.99f, "Punch: dip, midpoint and plateau match the screenshot");
    for (int c = 0; c < 6; ++c) { float mn = 9, mx = -9; for (int k = 0; k <= 1000; ++k) { const float v = pumpcurves::value (c, k / 1000.0f); mn = std::min (mn, v); mx = std::max (mx, v); } check (mn >= 0.0f && mx <= 1.0f, juce::String ("curve ") + juce::String (c) + " stays inside 0..1 (min " + juce::String (mn, 2) + ")"); }

    // SYNC: DC in, compare the output with the curve
    FakeHead head; p.setPlayHead (&head);
    for (int c = 0; c < 6; ++c)
    {
        p.prepareToPlay (SR, 512); setParam (p.apvts, "pump", 100.0f); setParam (p.apvts, "curve", (float) c); setParam (p.apvts, "mode", 0.0f);
        head.ppq = 0.0; head.playing = true;
        Buf b (4, 24000); for (int ch = 0; ch < 2; ++ch) for (int i = 0; i < 24000; ++i) b.setSample (ch, i, 1.0f); for (int ch = 2; ch < 4; ++ch) for (int i = 0; i < 24000; ++i) b.setSample (ch, i, 0.0f);
        juce::MidiBuffer mb; double worst = 0;
        for (int s = 0; s < 24000; s += 512)
        {
            const int n = juce::jmin (512, 24000 - s); head.ppq = (double) s * 120.0 / (60.0 * SR);
            Buf v (b.getArrayOfWritePointers(), 4, s, n); p.processBlock (v, mb);
            for (int i = 0; i < n; ++i) { if (s + i < 200 || s + i > 23800) continue; const double ph = (double) (s + i) / 24000.0; worst = std::max (worst, (double) std::fabs (v.getSample (0, i) - pumpcurves::value (c, (float) ph))); }
        }
        std::printf ("  SYNC curve %d: max deviation from the curve %.3f\n", c, worst);
        check (worst < 0.06, "SYNC output follows the curve");
    }
    // amount 0, stopped transport
    { p.prepareToPlay (SR, 512); setParam (p.apvts, "pump", 0.0f); head.playing = true; head.ppq = 0.0; Buf b (4, 4800); b.clear(); for (int i = 0; i < 4800; ++i) { b.setSample (0, i, 0.7f); b.setSample (1, i, 0.7f); } juce::MidiBuffer mb; p.processBlock (b, mb);
      float mn = 9; for (int i = 2400; i < 4800; ++i) mn = std::min (mn, b.getSample (0, i)); check (std::fabs (mn - 0.7f) < 1e-4f, "Pump 0 % leaves the signal alone"); }
    { p.prepareToPlay (SR, 512); setParam (p.apvts, "pump", 100.0f); head.playing = false; Buf b (4, 4800); b.clear(); for (int i = 0; i < 4800; ++i) { b.setSample (0, i, 0.7f); b.setSample (1, i, 0.7f); } juce::MidiBuffer mb; p.processBlock (b, mb);
      check (std::fabs (b.getSample (0, 4799) - 0.7f) < 1e-4f && std::fabs (b.getSample (0, 100) - 0.7f) < 1e-4f, "SYNC does nothing while the transport is stopped"); head.playing = true; }

    // AUDIO: kick on the sidechain every 0.5 s
    {
        p.prepareToPlay (SR, 512); setParam (p.apvts, "pump", 100.0f); setParam (p.apvts, "curve", 0.0f); setParam (p.apvts, "mode", 1.0f); head.playing = true;
        const int N = (int) (SR * 3);
        Buf b (4, N); for (int i = 0; i < N; ++i) { b.setSample (0, i, 0.5f); b.setSample (1, i, 0.5f); const int pos = i % (int) (SR * 0.5);
            const float k = pos < 0.15 * SR ? 0.6f * std::exp (-(float) pos / (0.05f * (float) SR)) * std::sin (2.0f * 3.14159f * 55.0f * (float) pos / (float) SR) : 0.0f; b.setSample (2, i, k); b.setSample (3, i, k); }
        juce::MidiBuffer mb; for (int s = 0; s < N; s += 512) { const int n = juce::jmin (512, N - s); head.ppq = 0; Buf v (b.getArrayOfWritePointers(), 4, s, n); p.processBlock (v, mb); }
        // look at the third kick
        const int k0 = (int) (SR * 1.0);
        auto g = [&] (double ms) { return b.getSample (0, k0 + (int) (ms * 0.001 * SR)) / 0.5f; };
        std::printf ("  AUDIO: gain at +3 ms %.2f, +20 ms %.2f, +60 ms %.2f, +150 ms %.2f, +400 ms %.2f\n", g (3), g (20), g (60), g (150), g (400));
        check (g (20) < 0.3f && g (150) > 0.6f && g (300) > 0.95f && g (400) > 0.99f, "AUDIO mode ducks on each kick and recovers");
    }
    // mono main layout
    { PumpProcessor m; juce::AudioProcessor::BusesLayout l; l.inputBuses.add (juce::AudioChannelSet::mono()); l.inputBuses.add (juce::AudioChannelSet::disabled()); l.outputBuses.add (juce::AudioChannelSet::mono()); check (m.setBusesLayout (l), "mono layout accepted"); }
}

static void snap (juce::Component& c, const juce::String& name)
{
    auto img = c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f);
    juce::File f ("/home/claude/snap/" + name + ".png"); f.getParentDirectory().createDirectory(); f.deleteFile();
    juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
}

static void testSnapshots()
{
    for (float h : { 0.0f, 3.0f, 6.0f, 10.0f })
    {
        ToasterProcessor p; setParam (p.apvts, "heat", h);
        std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor()); snap (*e, "toaster_" + juce::String ((int) h));
    }
    for (float w : { 0.0f, 100.0f, 160.0f, 200.0f })
    {
        AccordionProcessor p; setParam (p.apvts, "width", w);
        std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor()); snap (*e, "accordion_" + juce::String ((int) w));
    }
    for (int c : { 0, 3 })
    {
        PumpProcessor p; setParam (p.apvts, "curve", (float) c); setParam (p.apvts, "pump", c == 0 ? 100.0f : 70.0f); setParam (p.apvts, "mode", c == 0 ? 0.0f : 1.0f);
        p.uiGain.store (c == 0 ? 0.02f : 1.0f); p.uiPhase.store (c == 0 ? 0.13f : 0.5f);
        std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
        for (int i = 0; i < 40; ++i) static_cast<PumpEditor*> (e.get())->timerCallback();
        snap (*e, "pump_" + juce::String (c));
    }
    for (float lvl : { 0.0f, 0.5f, 1.0f })
    {
        FryingPanProcessor p; setParam (p.apvts, "sizzle", lvl * 10.0f); setParam (p.apvts, "listen", lvl == 1.0f ? 1.0f : 0.0f);
        std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
        for (int i = 0; i < 60; ++i) static_cast<FryingPanEditor*> (e.get())->timerCallback();
        snap (*e, "pan_" + juce::String ((int) (lvl * 10)));
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const bool fit = argc > 1 && juce::String (argv[1]) == "fit";
    testOsLatency();
    testPanDebug();
    if (argc > 1 && juce::String (argv[1]) == "snap") { testSnapshots(); return 0; }
    if (argc > 1 && juce::String (argv[1]) == "pump") { testPump(); return fails ? 1 : 0; }
    testPump();
    testToaster (fit);
    testAccordion();
    testFryingPan();
    std::printf ("\n%s (%d failures)\n", fails ? "SOME CHECKS FAILED" : "ALL OK", fails);
    return fails ? 1 : 0;
}
