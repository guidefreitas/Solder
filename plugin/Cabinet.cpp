#include "Cabinet.h"

const std::vector<juce::String>& Cabinet::builtInNames()
{
    static const std::vector<juce::String> n { "1x10 open back (synthesised)", "1x12 open back (synthesised)", "4x12 closed back (synthesised)" };
    return n;
}

juce::AudioBuffer<float> Cabinet::makeBuiltIn (int index, double sr)
{
    struct P { double hz, db; };
    static const std::vector<P> curves[] = {
        { {20,-38},{45,-22},{70,-9},{95,0},{120,1.5},{170,0},{260,-1.5},{400,-3.5},{600,-3},{900,-1},{1300,0.5},{1800,3},{2400,6},{3000,6.5},{3600,4},{4200,3},{4800,-2},{5600,-11},{7000,-20},{9000,-28},{13000,-38},{20000,-55} },
        { {20,-34},{45,-18},{65,-6},{85,1},{110,2.5},{160,1.5},{250,0},{400,-3},{550,-4},{800,-2},{1200,0},{1700,2.5},{2300,6},{2900,7},{3500,5},{4100,4},{4700,0},{5400,-8},{6500,-18},{9000,-28},{13000,-40},{20000,-56} },
        { {20,-30},{45,-12},{65,-1},{85,3.5},{115,4.5},{150,3},{230,0},{350,-3},{500,-4.5},{750,-3},{1100,-0.5},{1600,2},{2200,5},{2800,6},{3400,4.5},{4000,3},{4600,-1},{5300,-10},{6300,-20},{9000,-31},{13000,-44},{20000,-60} } };
    auto& c = curves[(size_t) juce::jlimit (0, 2, index)];
    constexpr int order = 13, N = 1 << order;
    juce::dsp::FFT fft (order);
    std::vector<juce::dsp::Complex<float>> x ((size_t) N), y ((size_t) N);
    juce::Random rnd (1234 + index);
    // A little comb structure from cone and room reflections keeps it from sounding like a plain EQ
    for (int k = 0; k <= N / 2; ++k)
    {
        const double f = juce::jmax (1.0, k * sr / N), lf = std::log (f);
        double db = c.back().db - 12 * std::log2 (juce::jmax (1.0, f / 20000.0));
        if (f <= c.front().hz) db = c.front().db + 24 * std::log2 (f / c.front().hz);
        else for (size_t i = 0; i + 1 < c.size(); ++i) if (f >= c[i].hz && f < c[i+1].hz) { const double t = (lf - std::log (c[i].hz)) / (std::log (c[i+1].hz) - std::log (c[i].hz)), s = t * t * (3 - 2 * t); db = c[i].db + (c[i+1].db - c[i].db) * s; break; }
        const double w = 2 * juce::MathConstants<double>::pi * f;
        db += juce::jmin (1.0, f / 700.0) * (1.4 * std::cos (w * 0.00061 + index) + 1.0 * std::cos (w * 0.00143 + 2 * index) + 0.7 * std::cos (w * 0.0027));
        const float lm = (float) (juce::jmax (-90.0, db) * 0.115129254649702);
        x[(size_t) k] = { lm, 0 }; if (k > 0 && k < N / 2) x[(size_t) (N - k)] = { lm, 0 };
    }
    // Minimum phase through the real cepstrum
    fft.perform (x.data(), y.data(), true);
    for (int i = 1; i < N / 2; ++i) y[(size_t) i] *= 2.0f;
    for (int i = N / 2 + 1; i < N; ++i) y[(size_t) i] = {};
    fft.perform (y.data(), x.data(), false);
    for (auto& v : x) v = std::exp (v);
    fft.perform (x.data(), y.data(), true);
    const int len = (int) (0.045 * sr);
    juce::AudioBuffer<float> ir (1, juce::jmin (len, N / 2));
    for (int i = 0; i < ir.getNumSamples(); ++i) { const float t = (float) i / (float) ir.getNumSamples(); ir.setSample (0, i, y[(size_t) i].real() * (t < 0.7f ? 1.0f : 0.5f + 0.5f * std::cos (juce::MathConstants<float>::pi * (t - 0.7f) / 0.3f))); }
    return ir;
}

void Cabinet::normalise (juce::AudioBuffer<float>& ir, double sr)
{
    // Unity average gain over 150 Hz - 4 kHz so switching IRs doesn't jump in level
    const int n = ir.getNumSamples();
    double acc = 0; int cnt = 0;
    for (double f = 150; f < juce::jmin (4000.0, sr * 0.45); f *= 1.0905)
    {
        const double w = 2 * juce::MathConstants<double>::pi * f / sr;
        double re = 0, im = 0; const float* d = ir.getReadPointer (0);
        const double cw = std::cos (w), sw = std::sin (w); double c = 1, s = 0;
        for (int i = 0; i < n; ++i) { re += d[i] * c; im += d[i] * s; const double t = c * cw - s * sw; s = s * cw + c * sw; c = t; }
        acc += re * re + im * im; ++cnt;
    }
    const double g = std::sqrt (acc / juce::jmax (1, cnt));
    if (g > 1e-9) ir.applyGain ((float) (1.0 / g));
}

void Cabinet::apply (juce::AudioBuffer<float> ir, double sr)
{
    normalise (ir, sr);
    shownIR = ir; shownRate = sr;
    conv.loadImpulseResponse (std::move (ir), sr, shownIR.getNumChannels() > 1 ? juce::dsp::Convolution::Stereo::yes : juce::dsp::Convolution::Stereo::no, juce::dsp::Convolution::Trim::no, juce::dsp::Convolution::Normalise::no);
}

void Cabinet::useBuiltIn (int i) { builtIn = juce::jlimit (0, (int) builtInNames().size() - 1, i); title = builtInNames()[(size_t) builtIn]; bytes.reset(); apply (makeBuiltIn (builtIn, rate), rate); }

juce::Result Cabinet::loadFile (const juce::File& f)
{
    juce::MemoryBlock m;
    if (f.getSize() > 50 * 1024 * 1024) return juce::Result::fail ("That file is too big to be a cabinet impulse response.");
    if (! f.loadFileAsData (m)) return juce::Result::fail ("Couldn't read " + f.getFileName() + ".");
    return loadMemory (m, f.getFileNameWithoutExtension());
}

juce::Result Cabinet::loadMemory (const juce::MemoryBlock& m, const juce::String& nm)
{
    juce::AudioFormatManager fm; fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (std::make_unique<juce::MemoryInputStream> (m, false)));
    if (r == nullptr) return juce::Result::fail (nm + " isn't a WAV or AIFF file this app can read.");
    if (r->lengthInSamples < 16) return juce::Result::fail (nm + " is empty.");
    const int n = (int) juce::jmin (r->lengthInSamples, (juce::int64) (r->sampleRate * 2.0));
    juce::AudioBuffer<float> ir ((int) juce::jmin (2u, r->numChannels), n);
    r->read (&ir, 0, n, 0, true, true);
    if (ir.getMagnitude (0, n) < 1.0e-6f) return juce::Result::fail (nm + " is silent.");
    // Trim leading silence (keeps the amp feeling immediate), then fade the tail
    const float th = ir.getMagnitude (0, n) * 0.001f; int start = 0;
    for (; start < n - 16; ++start) { bool hit = false; for (int c = 0; c < ir.getNumChannels(); ++c) hit = hit || std::abs (ir.getSample (c, start)) > th; if (hit) break; }
    start = juce::jmax (0, start - 8);
    juce::AudioBuffer<float> t (ir.getNumChannels(), n - start);
    for (int c = 0; c < t.getNumChannels(); ++c) t.copyFrom (c, 0, ir, c, start, n - start);
    const int fade = juce::jmin (t.getNumSamples() / 8, (int) (r->sampleRate * 0.01));
    if (fade > 0) t.applyGainRamp (t.getNumSamples() - fade, fade, 1.0f, 0.0f);
    builtIn = -1; title = nm; bytes = m;
    apply (std::move (t), r->sampleRate);
    return juce::Result::ok();
}

void Cabinet::prepare (const juce::dsp::ProcessSpec& s)
{
    const bool changed = s.sampleRate != rate;
    rate = s.sampleRate;
    conv.prepare (s);
    for (auto& f : lo) f.prepare ({ s.sampleRate, s.maximumBlockSize, 1 });
    for (auto& f : hi) f.prepare ({ s.sampleRate, s.maximumBlockSize, 1 });
    for (auto& f : lo) *f.coefficients = juce::dsp::IIR::ArrayCoefficients<float>::makeHighPass (rate, 20.0f);
    for (auto& f : hi) *f.coefficients = juce::dsp::IIR::ArrayCoefficients<float>::makeLowPass (rate, 19000.0f);
    lastLo = lastHi = 0;
    if (changed && builtIn >= 0) useBuiltIn (builtIn);
}

void Cabinet::process (juce::AudioBuffer<float>& b, int n, float loHz, float hiHz) noexcept
{
    juce::dsp::AudioBlock<float> block (b.getArrayOfWritePointers(), 2, (size_t) n);
    conv.process (juce::dsp::ProcessContextReplacing<float> (block));
    const float top = (float) rate * 0.45f;
    if (loHz != lastLo) { lastLo = loHz; const auto c = juce::dsp::IIR::ArrayCoefficients<float>::makeHighPass (rate, juce::jlimit (10.0f, top, loHz)); for (auto& f : lo) *f.coefficients = c; }
    if (hiHz != lastHi) { lastHi = hiHz; const auto c = juce::dsp::IIR::ArrayCoefficients<float>::makeLowPass (rate, juce::jlimit (10.0f, top, hiHz)); for (auto& f : hi) *f.coefficients = c; }
    for (int ch = 0; ch < 2; ++ch)
    {
        float* d = b.getWritePointer (ch);
        const bool doLo = loHz > 21.0f, doHi = hiHz < 18900.0f;
        if (doLo) for (int i = 0; i < n; ++i) d[i] = lo[ch].processSample (d[i]);
        if (doHi) for (int i = 0; i < n; ++i) d[i] = hi[ch].processSample (d[i]);
    }
}
