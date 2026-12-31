#include "Cabinet.h"
using namespace solder;

// ------------------------------------------------------------------------------------------- Building
Cabinet::Cabinet() : juce::Thread ("Solder acoustics")
{
    // Close responses are short: no delay, evenly split
    for (int i = 0; i < numStrips; ++i) if (i != room) players[(size_t) i].conv = std::make_unique<juce::dsp::Convolution> (juce::dsp::Convolution::Latency { 0 }, queue);
    startThread (juce::Thread::Priority::normal);
}
Cabinet::~Cabinet()
{
    cancelPendingUpdate(); signalThreadShouldExit(); notify(); stopThread (10000);
    for (auto& p : players) { delete p.next.exchange (nullptr); delete p.done.exchange (nullptr); }
    delete hall.next.exchange (nullptr); delete hall.done.exchange (nullptr); delete ears.next.exchange (nullptr); delete ears.done.exchange (nullptr);
}

float Cabinet::normalise (Buffer& b, double sr)
{
    // Unity average gain over 150 Hz - 4 kHz, so moving a microphone or changing the cabinet changes the tone and not the level
    double acc = 0; int cnt = 0;
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        for (double f = 150; f < juce::jmin (4000.0, sr * 0.45); f *= 1.0905)
        {
            const double w = 2 * juce::MathConstants<double>::pi * f / sr, cw = std::cos (w), sw = std::sin (w); double re = 0, im = 0, c = 1, s = 0; const float* d = b.getReadPointer (ch);
            for (int i = 0; i < b.getNumSamples(); ++i) { re += d[i] * c; im += d[i] * s; const double t = c * cw - s * sw; s = s * cw + c * sw; c = t; }
            acc += re * re + im * im; ++cnt;
        }
    const double g = std::sqrt (acc / juce::jmax (1, cnt)); if (g <= 1e-12) return 1.0f;
    b.applyGain ((float) (1.0 / g)); return (float) (1.0 / g);
}

std::vector<std::complex<float>> Cabinet::responseOf (const Buffer& b, double sr)
{
    std::vector<std::complex<float>> r ((size_t) showPoints); const float* d = b.getReadPointer (0); const int n = juce::jmin (b.getNumSamples(), (int) (sr * 0.12));
    for (int p = 0; p < showPoints; ++p)
    {
        const double w = 2 * juce::MathConstants<double>::pi * juce::jmin (showHz (p), sr * 0.49) / sr, cw = std::cos (w), sw = std::sin (w); double re = 0, im = 0, c = 1, s = 0;
        for (int i = 0; i < n; ++i) { re += d[i] * c; im -= d[i] * s; const double t = c * cw - s * sw; s = s * cw + c * sw; c = t; } r[(size_t) p] = { (float) re, (float) im };
    }
    return r;
}

void Cabinet::hand (int strip, Buffer b, double sr) { if (strip == room) { delete hall.next.exchange (new LongConvolver (b, sr)); collect(); return; } auto* r = new Ready { std::move (b), sr }; delete players[(size_t) strip].next.exchange (r); collect(); }
void Cabinet::collect() { for (auto& p : players) delete p.done.exchange (nullptr); delete hall.done.exchange (nullptr); delete ears.done.exchange (nullptr); }

Cabinet::Close Cabinet::closeMics (const CabSettings& s, double sr)
{
    Close c; int size = 1024; while (size * 12.0 < sr) size *= 2; const auto model = std::make_shared<CabinetModel> (s.cab, sr, size); c.model = model; const Fourier fft (size);
    double first = 1e9; std::array<double, 2> arrive {}; for (size_t i = 0; i < 2; ++i) { arrive[i] = model->arrival (s.mics[i].place.at); if (s.mics[i].on) first = juce::jmin (first, arrive[i]); }
    if (s.roomOn) first = juce::jmin (first, roomFacts (s.room, model->spec()).arrival); c.start = first > 1e8 ? 0 : first;
    for (size_t i = 0; i < 2; ++i)
        if (s.mics[i].on)
        {
            // The time the sound takes to each microphone stays in, relative to the first one: that's what makes two microphones add and cancel
            const double from = (s.align ? arrive[i] : c.start) - 4 / sr; const auto t = fft.toTime (model->micSignal (s.mics[i].place, from)); const int n = size * 7 / 8, fade = size / 8; Buffer b (1, n);
            for (int k = 0; k < n; ++k) b.setSample (0, k, (float) (t[(size_t) k] * (k < n - fade ? 1.0 : 0.5 + 0.5 * std::cos (pi * (k - n + fade) / fade))));
            const float g = normalise (b, sr);
            if (s.stereo && model->spec().count > 1)
            {
                // Which speaker plays what: the two channels are averaged when played, and give the same as above if both get the same signal
                const auto l = fft.toTime (model->micSignal (s.mics[i].place, from, -1)); Buffer two (2, n);
                for (int k = 0; k < n; ++k) { const float w = g * (float) (k < n - fade ? 1.0 : 0.5 + 0.5 * std::cos (pi * (k - n + fade) / fade)), left = w * (float) l[(size_t) k]; two.setSample (0, k, 2 * left); two.setSample (1, k, 2 * (b.getSample (0, k) - left)); }
                b = std::move (two);
            }
            c.mics[i] = std::move (b);
        }
    return c;
}

void Cabinet::buildClose (const CabSettings& s, double sr)
{
    auto c = closeMics (s, sr); model = c.model; start = c.start;
    for (size_t i = 0; i < 2; ++i)
    {
        std::vector<std::complex<float>> r; if (c.mics[i].getNumSamples() > 0) { if (c.mics[i].getNumChannels() > 1) { Buffer both (1, c.mics[i].getNumSamples()); both.clear(); for (int ch = 0; ch < 2; ++ch) both.addFrom (0, 0, c.mics[i], ch, 0, both.getNumSamples(), 0.5f); r = responseOf (both, sr); } else r = responseOf (c.mics[i], sr); hand ((int) i, std::move (c.mics[i]), sr); }
        const juce::ScopedLock l (showLock); show.response[i] = std::move (r);
    }
    const juce::ScopedLock l (showLock); show.litres = model->spec().litres(); show.resonance = model->boxResonance(); show.facts = roomFacts (s.room, model->spec());
}

Cabinet::Buffer Cabinet::roomMic (const CabSettings& s, const CabinetModel& m, double from, double sr)
{
    auto h = roomResponse (s.room, m, sr, juce::jmin (from, roomFacts (s.room, m.spec()).arrival)); Buffer b ((int) h.size(), (int) h[0].size()); for (size_t c = 0; c < h.size(); ++c) b.copyFrom ((int) c, 0, h[c].data(), (int) h[c].size());
    normalise (b, sr); return b;
}

// For the page: a smoothed response, and how the sound dies away
std::vector<std::complex<float>> Cabinet::smoothResponse (const Buffer& b, int ch, double sr)
{
    int size = 1024; while (size < b.getNumSamples()) size *= 2; const Fourier fft (size); std::vector<Cpx> x ((size_t) size); for (int i = 0; i < b.getNumSamples(); ++i) x[(size_t) i] = b.getSample (ch, i); fft.run (x, false);
    std::vector<std::complex<float>> r; for (int p = 0; p < showPoints; ++p) { const double f = showHz (p); const int a = juce::jlimit (1, size / 2, (int) (f / 1.06 * size / sr)), z = juce::jlimit (a, size / 2, (int) (f * 1.06 * size / sr)); double e = 0; for (int k = a; k <= z; ++k) e += std::norm (x[(size_t) k]); r.push_back ((float) std::sqrt (e / (z - a + 1))); }
    return r;
}
std::vector<float> Cabinet::decayOf (const Buffer& b, double sr)
{
    const int step = juce::jmax (1, (int) (sr * 0.01)), slots = b.getNumSamples() / step; std::vector<float> decay ((size_t) slots); double left = 0; for (int i = slots - 1; i >= 0; --i) { for (int k = 0; k < step; ++k) left += juce::square ((double) b.getSample (0, i * step + k)); decay[(size_t) i] = (float) left; } for (auto& v : decay) v = (float) (10 * std::log10 (v / left + 1e-12)); return decay;
}

void Cabinet::buildRoom (const CabSettings& s, double sr)
{
    auto b = roomMic (s, *model, start, sr); roomStart = start; auto r = smoothResponse (b, 0, sr); auto decay = decayOf (b, sr);
    hand (room, std::move (b), sr); const juce::ScopedLock l (showLock); show.response[room] = std::move (r); show.roomDecay = std::move (decay);
}

void Cabinet::buildEars (const CabSettings& s, double sr)
{
    const auto& box = model->spec(); const auto at = listenerInRoom (s.room, box, s.you), cab = cabinetInRoom (s.room, box); const double away = (at - cab).length();
    // The way to the listener's head is left out, so distance doesn't make the guitar feel late. Half a millisecond stays, as the nearer ear hears it first
    const double from = juce::jmax (0.0, juce::jmin (away / airSpeed, model->arrival ({ at.x - cab.x, at.z - cab.z, at.y - cab.y })) - 0.5e-3); const bool two = s.stereo && box.count > 1;
    auto make = [&] (int side) { const auto h = earResponse (s.room, s.you, *model, sr, from, side); Buffer b (2, (int) h[0].size()); for (int c = 0; c < 2; ++c) b.copyFrom (c, 0, h[(size_t) c].data(), b.getNumSamples()); return b; };
    Buffer all = make (two ? -1 : 0), other; if (two) { other = make (1); for (int c = 0; c < 2; ++c) all.addFrom (c, 0, other, c, 0, all.getNumSamples()); }
    const float g = normalise (all, sr); std::array<std::vector<std::complex<float>>, 2> r { smoothResponse (all, 0, sr), smoothResponse (all, 1, sr) }; auto decay = decayOf (all, sr); std::unique_ptr<Ears> e;
    if (two) { other.applyGain (g); for (int c = 0; c < 2; ++c) all.addFrom (c, 0, other, c, 0, all.getNumSamples(), -1.0f); e = std::make_unique<Ears> (all, other, sr); } else e = std::make_unique<Ears> (all, sr);
    delete ears.next.exchange (e.release()); collect(); const juce::ScopedLock l (showLock); show.ears = std::move (r); show.earDecay = std::move (decay); show.away = away;
}

// ------------------------------------------------------------------------------------------- Exporting
static std::array<float, 2> gainOf (const Cabinet::Channel& c)       // left, right. In the middle both sides are at full level
{
    const float g = juce::Decibels::decibelsToGain (c.level, -59.9f) * (c.invert ? -1.0f : 1.0f), turn = juce::MathConstants<float>::halfPi, toRight = juce::jmax (0.0f, c.pan), toLeft = toRight - c.pan;
    return { g * std::cos (toRight * turn), g * std::cos (toLeft * turn) };       // not max (0, -pan): GCC 13 drops that minus sign inside a cosine, and panning left does nothing
}

juce::AudioBuffer<float> Cabinet::render (Export what, CabSettings s, const Mix& mix, float loHz, float hiHz, double sr)
{
    s.roomOn = true; s.stereo = false; auto c = closeMics (s, sr); std::array<Buffer, 3> parts { std::move (c.mics[0]), std::move (c.mics[1]), Buffer() };
    if (what == Export::room) parts[0] = parts[1] = Buffer();
    if (what != Export::close) parts[2] = roomMic (s, *c.model, c.start, sr);
    const bool doLo = loHz > 21.0f, doHi = hiHz < 18900.0f; int n = 0; for (auto& p : parts) n = juce::jmax (n, p.getNumSamples()); if (n == 0) return {}; if (doLo) n += (int) (sr * 0.05);       // room for the low cut to ring out
    Buffer out (2, n); out.clear();
    for (size_t i = 0; i < parts.size(); ++i) if (const auto& p = parts[i]; p.getNumSamples() > 0) { const auto g = gainOf (mix[i]); for (int ch = 0; ch < 2; ++ch) out.addFrom (ch, 0, p, juce::jmin (ch, p.getNumChannels() - 1), 0, p.getNumSamples(), g[(size_t) ch]); }
    using C = juce::dsp::IIR::ArrayCoefficients<float>; const float top = (float) sr * 0.45f;
    for (int ch = 0; ch < 2; ++ch)
    {
        auto cut = [&] (const std::array<float, 6>& k) { juce::dsp::IIR::Filter<float> f; *f.coefficients = k; f.reset(); float* d = out.getWritePointer (ch); for (int i = 0; i < n; ++i) d[i] = f.processSample (d[i]); };
        if (doLo) cut (C::makeHighPass (sr, juce::jlimit (10.0f, top, loHz)));
        if (doHi) cut (C::makeLowPass (sr, juce::jlimit (10.0f, top, hiHz)));
    }
    if (std::equal (out.getReadPointer (0), out.getReadPointer (0) + n, out.getReadPointer (1))) out.setSize (1, n, true);
    return out;
}

juce::Result Cabinet::writeWav (const juce::File& f, const Buffer& b, double sr)
{
    if (b.getNumSamples() == 0 || b.getMagnitude (0, b.getNumSamples()) < 1.0e-9f) return juce::Result::fail ("There's nothing to export: the microphones are off or turned all the way down.");
    Buffer x (b); const float peak = x.getMagnitude (0, x.getNumSamples()); if (peak > 0.99f) x.applyGain (0.99f / peak);       // the level of the mixer, unless that would clip
    juce::TemporaryFile temp (f); auto file = temp.getFile().createOutputStream(); const juce::String sorry = "Couldn't write " + f.getFileName() + "."; if (file == nullptr) return juce::Result::fail (sorry);
    {
        std::unique_ptr<juce::OutputStream> os = std::move (file); juce::WavAudioFormat wav; auto w = wav.createWriterFor (os, juce::AudioFormatWriterOptions().withSampleRate (sr).withNumChannels (x.getNumChannels()).withBitsPerSample (24));
        if (w == nullptr || ! w->writeFromAudioSampleBuffer (x, 0, x.getNumSamples())) return juce::Result::fail (sorry);
    }
    return temp.overwriteTargetFileWithTemporary() ? juce::Result::ok() : juce::Result::fail (sorry);
}

static bool sameForRoom (const CabSettings& a, const CabSettings& b) { return a.cab == b.cab && a.room == b.room && a.roomOn == b.roomOn; }
static bool sameForEars (const CabSettings& a, const CabSettings& b)
{
    auto r = b.room; r.micX = a.room.micX; r.micY = a.room.micY; r.micHeight = a.room.micHeight; r.mic = a.room.mic; r.stereo = a.room.stereo; return a.cab == b.cab && a.room == r && a.inRoom == b.inRoom && a.you == b.you && a.stereo == b.stereo;
}
static bool sameForClose (const CabSettings& a, CabSettings b) { b.inRoom = a.inRoom; b.you = a.you; return a == b; }

void Cabinet::update (const CabSettings& s)
{
    collect(); const juce::ScopedLock l (lock); if (s == wanted && asked) return; asked = true; wanted = s; pending = true; working = true; notify();
}

void Cabinet::run()
{
    while (! threadShouldExit())
    {
        CabSettings s; bool have = false; { const juce::ScopedLock l (lock); s = wanted; std::swap (have, pending); if (! have) working = false; }
        if (! have) { wait (-1); continue; }
        {
            const juce::ScopedLock b (buildLock); const double sr = rate;
            if (! sameForClose (s, builtClose) || sr != closeRate) { buildClose (s, sr); builtClose = s; closeRate = sr; triggerAsyncUpdate(); }
            const bool late = std::abs (roomStart - start) > 0.2e-3;       // the room moves against the close microphones when they move
            if (s.roomOn && (late || ! sameForRoom (s, builtRoom) || sr != roomRate))
            {
                bool newer; { const juce::ScopedLock l (lock); newer = pending; }
                if (newer) roomRate = -1;                               // still being dragged: the room can wait for the next round
                else { buildRoom (s, sr); builtRoom = s; roomRate = sr; triggerAsyncUpdate(); }
            }
            if (s.inRoom && (! sameForEars (s, builtEars) || sr != earRate))
            {
                bool newer; { const juce::ScopedLock l (lock); newer = pending; }
                if (newer) earRate = -1; else { buildEars (s, sr); builtEars = s; earRate = sr; triggerAsyncUpdate(); }
            }
        }
    }
}

// ------------------------------------------------------------------------------------------- The impulse response strip
const std::vector<juce::String>& Cabinet::curveNames()
{
    static const std::vector<juce::String> n { "1x10 open back (drawn curve)", "1x12 open back (drawn curve)", "4x12 closed back (drawn curve)" };
    return n;
}

juce::AudioBuffer<float> Cabinet::makeCurve (int index, double sr)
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

void Cabinet::applyIR (Buffer b, double sr)
{
    normalise (b, sr); auto r = responseOf (b, sr); { const juce::ScopedLock l (showLock); show.response[ir] = std::move (r); } hand (ir, std::move (b), sr);
}

void Cabinet::useCurve (int i) { curve = juce::jlimit (0, (int) curveNames().size() - 1, i); title = curveNames()[(size_t) curve]; bytes.reset(); applyIR (makeCurve (curve, rate), rate); }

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
    juce::AudioBuffer<float> x ((int) juce::jmin (2u, r->numChannels), n);
    r->read (&x, 0, n, 0, true, true);
    for (int c = 0; c < x.getNumChannels(); ++c) for (int i = 0; i < n; ++i) if (! std::isfinite (x.getSample (c, i))) return juce::Result::fail (nm + " holds damaged samples.");
    if (x.getMagnitude (0, n) < 1.0e-6f) return juce::Result::fail (nm + " is silent.");
    // Trim leading silence (keeps the amp feeling immediate), then fade the tail
    const float th = x.getMagnitude (0, n) * 0.001f; int start = 0;
    for (; start < n - 16; ++start) { bool hit = false; for (int c = 0; c < x.getNumChannels(); ++c) hit = hit || std::abs (x.getSample (c, start)) > th; if (hit) break; }
    start = juce::jmax (0, start - 8);
    juce::AudioBuffer<float> t (x.getNumChannels(), n - start);
    for (int c = 0; c < t.getNumChannels(); ++c) t.copyFrom (c, 0, x, c, start, n - start);
    const int fade = juce::jmin (t.getNumSamples() / 8, (int) (r->sampleRate * 0.01));
    if (fade > 0) t.applyGainRamp (t.getNumSamples() - fade, fade, 1.0f, 0.0f);
    curve = -1; title = nm; bytes = m;
    applyIR (std::move (t), r->sampleRate);
    return juce::Result::ok();
}

// ------------------------------------------------------------------------------------------- Playing
void Cabinet::prepare (const juce::dsp::ProcessSpec& s, const CabSettings& set)
{
    { const juce::ScopedLock l (lock); wanted = set; asked = true; pending = false; }
    const juce::ScopedLock b (buildLock); const bool changed = s.sampleRate != rate; rate = s.sampleRate;
    if (! sameForClose (set, builtClose) || closeRate != rate) { buildClose (set, rate); builtClose = set; closeRate = rate; roomRate = -1; }
    if (set.roomOn && (! sameForRoom (set, builtRoom) || roomRate != rate)) { buildRoom (set, rate); builtRoom = set; roomRate = rate; }
    if (set.inRoom && (! sameForEars (set, builtEars) || earRate != rate)) { buildEars (set, rate); builtEars = set; earRate = rate; }
    if (changed && curve >= 0) useCurve (curve);
    wet.setSize (2, (int) s.maximumBlockSize); fading.setSize (2, (int) s.maximumBlockSize); sum.setSize (1, (int) s.maximumBlockSize); extra.setSize (2, (int) s.maximumBlockSize);
    if (std::unique_ptr<LongConvolver> r { hall.next.exchange (nullptr) }) hall.now = std::move (r); hall.before = nullptr; hall.fade = 1;
    if (std::unique_ptr<Ears> r { ears.next.exchange (nullptr) }) ears.now = std::move (r); ears.before = nullptr; ears.fade = 1; earsPlaying = false; earsFresh = true;
    for (auto& p : players)
    {
        p.playing = false; p.fresh = true; if (p.conv == nullptr) continue;
        if (std::unique_ptr<Ready> r { p.next.exchange (nullptr) }) p.conv->loadImpulseResponse (std::move (r->ir), r->rate, r->ir.getNumChannels() > 1 ? juce::dsp::Convolution::Stereo::yes : juce::dsp::Convolution::Stereo::no, juce::dsp::Convolution::Trim::no, juce::dsp::Convolution::Normalise::no);
        p.conv->prepare ({ s.sampleRate, s.maximumBlockSize, 2u });
    }
    lo.fresh = hi.fresh = true; triggerAsyncUpdate();
}

/** Leaves the result in wet. play: runs one response into two channels. */
template <class T, class F> void Cabinet::playChanging (Changing<T>& h, int n, F&& play) noexcept
{
    if (h.before == nullptr && h.done.load() == nullptr) if (auto* r = h.next.exchange (nullptr)) { h.before = std::move (h.now); h.now.reset (r); h.fade = h.before != nullptr && h.before->rate == rate ? 0.0f : 1.0f; }       // it comes in with nothing ringing
    if (h.now != nullptr && h.now->rate == rate) play (*h.now, wet.getWritePointer (0), wet.getWritePointer (1)); else wet.clear (0, n);
    if (h.before == nullptr) return;
    if (h.fade < 1)
    {
        play (*h.before, fading.getWritePointer (0), fading.getWritePointer (1)); const float step = 1.0f / (0.05f * (float) rate), from = h.fade;
        for (int c = 0; c < 2; ++c) { float* d = wet.getWritePointer (c); const float* o = fading.getReadPointer (c); float g = from; for (int i = 0; i < n; ++i) { g = juce::jmin (1.0f, g + step); d[i] = o[i] + g * (d[i] - o[i]); } h.fade = g; }
    }
    if (h.fade >= 1) h.done = h.before.release();
}

void Cabinet::playEars (const float* in, const float* right, Buffer& out, int n, float gain) noexcept
{
    if (! earsPlaying && ears.now != nullptr) ears.now->reset(); earsPlaying = true;
    const float* both = in; if (right != nullptr) { juce::FloatVectorOperations::copy (sum.getWritePointer (0), in, n); sum.addFrom (0, 0, right, n); sum.applyGain (0, 0, n, 0.5f); both = sum.getReadPointer (0); }
    playChanging (ears, n, [&] (Ears& e, float* l, float* r)
    {
        if (e.right == nullptr) { e.left.process (both, l, r, n); return; }
        e.left.process (in, l, r, n); e.right->process (right != nullptr ? right : in, extra.getWritePointer (0), extra.getWritePointer (1), n); juce::FloatVectorOperations::add (l, extra.getReadPointer (0), n); juce::FloatVectorOperations::add (r, extra.getReadPointer (1), n);
    });
    const float slew = 1 - std::exp (-1.0f / (0.008f * (float) rate)); float g = earGain;
    for (int c = 0; c < 2; ++c) { g = earGain; const float* w = wet.getReadPointer (c); float* o = out.getWritePointer (c); for (int i = 0; i < n; ++i) { g += (gain - g) * slew; o[i] += w[i] * g; } }
    earGain = std::abs (g - gain) < 1.0e-4f ? gain : g;
}

void Cabinet::Cut::process (Buffer& b, int n, double want, bool on, bool highPass, double rate) noexcept
{
    if (fresh) { fresh = false; mix = on ? 1.0f : 0.0f; hz = want; f.clear(); }
    if (! on && mix == 0) return;
    if (mix == 0) { hz = want; f.clear(); }
    if (! on) want = hz;                                    // fades out where it was
    constexpr int chunk = 16; const float fade = (float) (1 / (0.012 * rate));
    for (int pos = 0; pos < n; pos += chunk)
    {
        const int m = juce::jmin (chunk, n - pos); if (hz != want) { hz *= std::pow (want / hz, 1 - std::exp (-m / (0.012 * rate))); if (std::abs (hz / want - 1) < 1e-4) hz = want; } f.set (hz, rate, highPass); float g = mix;
        for (int c = 0; c < 2; ++c) { g = mix; float* d = b.getWritePointer (c, pos); for (int i = 0; i < m; ++i) { g = juce::jlimit (0.0f, 1.0f, g + (on ? fade : -fade)); d[i] += g * (f.process (c, d[i]) - d[i]); } }
        mix = g;
    }
}

void Cabinet::process (const float* in, const float* right, Buffer& out, int n, const Mix& mix, float loHz, float hiHz, bool inRoom) noexcept
{
    const bool listening = inRoom && ((ears.now != nullptr && ears.now->rate == rate) || ears.next.load() != nullptr);       // until there's something to hear, the microphones play on
    if (earsFresh) { earGain = listening ? 1.0f : 0.0f; earsFresh = false; }
    if (right != nullptr && ! lastBoth) for (size_t i = 0; i < room; ++i) if (players[i].conv != nullptr) players[i].conv->reset();        // the second side still holds what a stereo amp last left there
    lastBoth = right != nullptr; out.clear (0, n); bool anySolo = false; for (auto& c : mix) anySolo = anySolo || (c.on && c.solo);
    for (size_t i = 0; i < numStrips; ++i)
    {
        auto& p = players[i]; const auto& c = mix[i];
        // A new response goes in only when the last one has been collected, so nothing is ever freed here
        if (p.conv != nullptr && p.done.load() == nullptr) if (auto* r = p.next.exchange (nullptr)) { p.conv->loadImpulseResponse (std::move (r->ir), r->rate, r->ir.getNumChannels() > 1 ? juce::dsp::Convolution::Stereo::yes : juce::dsp::Convolution::Stereo::no, juce::dsp::Convolution::Trim::no, juce::dsp::Convolution::Normalise::no); p.done = r; }
        const auto want = ! listening && c.on && (! anySolo || c.solo) ? gainOf (c) : std::array<float, 2> {};
        if (p.fresh) { p.gain = want; p.fresh = false; }                   // just prepared: start at the right level
        if (want[0] == 0 && want[1] == 0 && p.gain[0] == 0 && p.gain[1] == 0) { p.playing = false; continue; }
        const bool close = i < room, both = right != nullptr; int channels = close && ! both ? 1 : 2; wet.copyFrom (0, 0, in, n);
        if (i == room)
        {
            // The room hears the two sides of a stereo amp mixed
            const float* x = in; if (both) { wet.addFrom (0, 0, right, n); wet.applyGain (0, 0, n, 0.5f); sum.copyFrom (0, 0, wet, 0, 0, n); x = sum.getReadPointer (0); }
            if (! p.playing && hall.now != nullptr) hall.now->reset(); playChanging (hall, n, [&] (LongConvolver& h, float* l, float* r) { h.process (x, l, r, n); });
        }
        else
        {
            // A close microphone is one channel, panned afterwards: of a stereo amp it hears both sides, each through its own speakers
            if (! p.playing) p.conv->reset(); if (channels > 1) wet.copyFrom (1, 0, both ? right : in, n);
            juce::dsp::AudioBlock<float> block (wet.getArrayOfWritePointers(), (size_t) channels, (size_t) n); p.conv->process (juce::dsp::ProcessContextReplacing<float> (block));
            if (close && both) { wet.addFrom (0, 0, wet, 1, 0, n); wet.applyGain (0, 0, n, 0.5f); channels = 1; }
        }
        p.playing = true;
        const float slew = 1 - std::exp (-1.0f / (0.008f * (float) rate)); float pk = 0;
        for (size_t ch = 0; ch < 2; ++ch)
        {
            const float* w = wet.getReadPointer (juce::jmin ((int) ch, channels - 1)); float* o = out.getWritePointer ((int) ch); float a = p.gain[ch]; const float t = want[ch];
            for (int k = 0; k < n; ++k) { a += (t - a) * slew; const float v = w[k] * a; o[k] += v; pk = juce::jmax (pk, std::abs (v)); }
            p.gain[ch] = std::abs (a - t) < 1.0e-4f ? t : a;
        }
        if (pk > peaks[i].load (std::memory_order_relaxed)) peaks[i].store (pk, std::memory_order_relaxed);
    }
    if (listening || earGain > 0) playEars (in, right, out, n, listening ? 1.0f : 0.0f); else earsPlaying = false;
    const float top = (float) rate * 0.45f;
    lo.process (out, n, juce::jlimit (10.0f, top, loHz), loHz > 21.0f, true, rate); hi.process (out, n, juce::jlimit (10.0f, top, hiHz), hiHz < 18900.0f, false, rate);
}
