#include "Reverb.h"

static constexpr double tau = 6.28318530717959;
static double leftAfter (double seconds, double decay) { return std::pow (10.0, -3 * seconds / std::max (0.05, decay)); }       // 60 dB per decay time

// ------------------------------------------------------------------------------------------- Plate
// Lengths and taps are the paper's, in samples at 29761 Hz
static constexpr double plateRate = 29761, inLength[] = { 142, 107, 379, 277 }, halfLength[2][4] = { { 672, 4453, 1800, 3720 }, { 908, 4217, 2656, 3163 } }, halfSeconds = (672 + 4453 + 1800 + 3720 + 908 + 4217 + 2656 + 3163) / plateRate / 2;
static constexpr double plateTaps[2][7] = { { 266, 2974, 1913, 1996, 1990, 187, 1066 }, { 353, 3627, 1228, 2673, 2111, 335, 121 } };

void PlateTank::prepare (double sampleRate)
{
    rate = sampleRate; scale = rate / plateRate; for (size_t i = 0; i < 4; ++i) { in[i].len = at (inLength[i]); in[i].g = i < 2 ? 0.75f : 0.625f; in[i].l.resize (in[i].len); }
    for (size_t h = 0; h < 2; ++h) { auto& p = half[h]; p.nFirst = at (halfLength[h][0]); p.nA = at (halfLength[h][1]); p.nSecond = at (halfLength[h][2]); p.nB = at (halfLength[h][3]); p.first.resize (p.nFirst + at (40)); p.a.resize (p.nA); p.second.resize (p.nSecond); p.b.resize (p.nB); p.phase = h * 1.7; for (size_t k = 0; k < 7; ++k) taps[h][k] = at (plateTaps[h][k]); }
    clear();
}
void PlateTank::clear() noexcept { for (auto& a : in) a.l.clear(); for (auto& p : half) { p.first.clear(); p.a.clear(); p.second.clear(); p.b.clear(); p.damper.z = 0; } }
void PlateTank::tune (double decay, double highDecay) noexcept
{
    // Every half of the figure of eight loses its share of the 60 dB, in two steps
    g = (float) std::sqrt (leftAfter (halfSeconds, decay)); g2 = std::clamp (g + 0.15f, 0.25f, 0.5f); for (auto& p : half) p.damper.set (leftAfter (halfSeconds, highDecay) / leftAfter (halfSeconds, decay), ReverbSettings::dampedAt, rate);
    level = (float) (0.247 * std::pow (2 / decay, 0.2));
}
void PlateTank::process (const float* inL, const float* inR, float* outL, float* outR, int n) noexcept
{
    auto &p = half[0], &q = half[1];
    for (int i = 0; i < n; ++i)
    {
        if ((count++ & 31) == 0) for (auto& h : half) { h.phase += tau * (&h == &p ? 0.93 : 1.11) * 32 / rate; if (h.phase > tau) h.phase -= tau; h.shakeTo = (float) (8 * scale * (1 + std::sin (h.phase))); }
        float x = 0.5f * (inL[i] + inR[i]); for (auto& a : in) x = a.process (x);
        const float ends[] = { q.b.at (q.nB), p.b.at (p.nB) };
        for (size_t k = 0; k < 2; ++k)
        {
            auto& h = half[k]; h.shake += (h.shakeTo - h.shake) / 32; const float v = x + g * ends[k];
            const float d = h.first.between (h.nFirst + h.shake), w = v + 0.7f * d; h.first.put (w); const float t = g * h.damper.process (h.a.at (h.nA)); h.a.put (d - 0.7f * w);
            const float e = h.second.at (h.nSecond), u = t - g2 * e; h.second.put (u); h.b.put (e + g2 * u);
        }
        const auto &l = taps[0], &r = taps[1];
        outL[i] = level * (q.a.at (l[0]) + q.a.at (l[1]) - q.second.at (l[2]) + q.b.at (l[3]) - p.a.at (l[4]) - p.second.at (l[5]) - p.b.at (l[6]));
        outR[i] = level * (p.a.at (r[0]) + p.a.at (r[1]) - p.second.at (r[2]) + p.b.at (r[3]) - q.a.at (r[4]) - q.second.at (r[5]) - q.b.at (r[6]));
    }
}

// ------------------------------------------------------------------------------------------- Hall
static constexpr double hallMs[] = { 37.1, 41.3, 44.9, 48.7, 53.3, 57.7, 61.1, 65.9, 70.3, 75.7, 80.9, 86.1, 91.7, 97.3, 103.9, 109.7 };
static constexpr double diffuserMs[2][4] = { { 4.7, 7.3, 11.9, 17.1 }, { 5.3, 7.9, 11.1, 18.3 } }, earlyMs[2][7] = { { 13.1, 21.7, 29.9, 37.7, 48.1, 59.3, 73.9 }, { 15.7, 19.9, 32.3, 41.1, 45.7, 62.9, 70.1 } };
static constexpr float earlyGain[] = { 0.50f, -0.42f, 0.36f, 0.31f, -0.26f, 0.21f, -0.17f };
static bool isPrime (int n) { if (n < 4) return n > 1; if (n % 2 == 0) return false; for (int i = 3; i * i <= n; i += 2) if (n % i == 0) return false; return true; }

void HallTank::prepare (double sampleRate)
{
    rate = sampleRate; auto prime = [this] (double ms) { int n = juce::roundToInt (ms * 0.001 * rate); while (! isPrime (n)) ++n; return n; };       // no common factors, so echoes don't pile up
    for (size_t i = 0; i < N; ++i) { length[i] = prime (hallMs[i]); lines[i].resize (length[i] + (int) (0.001 * rate) + 4); phase[i] = 2.4 * (double) i; }
    for (size_t c = 0; c < 2; ++c) { for (size_t k = 0; k < 4; ++k) { in[c][k].len = prime (diffuserMs[c][k]); in[c][k].l.resize (in[c][k].len); } early[c].resize ((int) (0.08 * rate)); for (size_t k = 0; k < 7; ++k) taps[c][k] = juce::roundToInt (earlyMs[c][k] * 0.001 * rate); }
    clear();
}
void HallTank::clear() noexcept { for (auto& l : lines) l.clear(); for (auto& d : damper) d.z = 0; for (auto& c : in) for (auto& d : c) d.l.clear(); for (auto& e : early) e.clear(); }
void HallTank::tune (double decay, double highDecay) noexcept
{
    for (size_t i = 0; i < N; ++i) { const double t = length[i] / rate, all = leftAfter (t, decay); gain[i] = (float) all; damper[i].set (leftAfter (t, highDecay) / all, ReverbSettings::dampedAt, rate); } level = (float) (0.143 * std::pow (2 / decay, 0.35));
}
void HallTank::process (const float* inL, const float* inR, float* outL, float* outR, int n) noexcept
{
    const float *input[] = { inL, inR }; float* output[] = { outL, outR }; const float deep = (float) (0.00022 * rate);
    for (int i = 0; i < n; ++i)
    {
        if ((count++ & 31) == 0) for (size_t k = 0; k < N; k += 2) { phase[k] += tau * (0.21 + 0.047 * (double) k) * 32 / rate; if (phase[k] > tau) phase[k] -= tau; shakeTo[k] = deep * (float) (1 + std::sin (phase[k])); }
        float x[2], v[N];
        for (size_t c = 0; c < 2; ++c) { x[c] = input[c][i]; early[c].put (x[c]); for (auto& d : in[c]) { const float o = d.l.at (d.len), w = x[c] - 0.62f * o; d.l.put (w); x[c] = o + 0.62f * w; } }
        for (size_t k = 0; k < N; ++k) { float y; if (k & 1) y = lines[k].at (length[k]); else { shake[k] += (shakeTo[k] - shake[k]) / 32; y = lines[k].between (length[k] + shake[k]); } v[k] = gain[k] * damper[k].process (y); }
        float late[2] = {}; for (size_t k = 0; k < N; ++k) late[k & 1] += (k & 2) ? -v[k] : v[k];
        for (size_t h = 1; h < N; h *= 2) for (size_t a = 0; a < N; a += 2 * h) for (size_t k = a; k < a + h; ++k) { const float p = v[k], q = v[k + h]; v[k] = p + q; v[k + h] = p - q; }       // every line into every other, without gaining or losing energy
        for (size_t k = 0; k < N; ++k) lines[k].put (0.25f * v[k] + ((k & 4) ? -x[k & 1] : x[k & 1]));
        for (size_t c = 0; c < 2; ++c) { float e = 0; for (size_t k = 0; k < 7; ++k) e += earlyGain[k] * early[c].at (taps[c][k]); output[c][i] = level * (late[c] + 1.1f * e); }
    }
}

// ------------------------------------------------------------------------------------------- Impulse response
ImpulsePlayer::ImpulsePlayer (const juce::AudioBuffer<float>& ir, double sampleRate) : rate (sampleRate), seconds (ir.getNumSamples() / sampleRate)
{
    const int c = ir.getNumChannels(), n = ir.getNumSamples(); if (n == 0) return; crossed = c >= 4; const int wide = crossed ? 2 : 1;
    for (int i = 0; i < 2; ++i) { juce::AudioBuffer<float> one (wide, n); for (int k = 0; k < wide; ++k) one.copyFrom (k, 0, ir, juce::jmin (c - 1, i * wide + k), 0, n); conv.push_back (std::make_unique<LongConvolver> (one, rate)); }
}
void ImpulsePlayer::process (const float* inL, const float* inR, float* outL, float* outR, int n) noexcept
{
    if (conv.empty()) { std::fill (outL, outL + n, 0.0f); std::fill (outR, outR + n, 0.0f); return; }
    if (! crossed) { conv[0]->process (inL, outL, spare.data(), n); conv[1]->process (inR, outR, spare.data(), n); return; }
    conv[0]->process (inL, outL, outR, n); conv[1]->process (inR, l.data(), r.data(), n); juce::FloatVectorOperations::add (outL, l.data(), n); juce::FloatVectorOperations::add (outR, r.data(), n);
}

juce::AudioBuffer<float> StudioReverb::resampled (const Buffer& x, double from, double to)
{
    if (from == to) return x; const double step = from / to, cut = 0.97 * juce::jmin (1.0, 1 / step); const int N = x.getNumSamples(), half = (int) std::ceil (24 / cut), n = (int) ((N + half) / step); Buffer y (x.getNumChannels(), n);
    // Windowed sinc. The level is divided by the rates' ratio, because the longer response adds up more samples
    std::vector<float> w ((size_t) (2 * half + 1));
    for (int i = 0; i < n; ++i)
    {
        const double at = i * step; const int mid = (int) at; for (int k = -half; k <= half; ++k) { const double d = mid + k - at, p = juce::MathConstants<double>::pi * d * cut, s = std::abs (d) < 1e-9 ? 1.0 : std::sin (p) / p, u = d / (half + 1); w[(size_t) (k + half)] = (float) (cut * step * s * (0.42 + 0.5 * std::cos (juce::MathConstants<double>::pi * u) + 0.08 * std::cos (2 * juce::MathConstants<double>::pi * u))); }
        for (int c = 0; c < y.getNumChannels(); ++c) { const float* d = x.getReadPointer (c); float a = 0; for (int k = juce::jmax (-half, -mid), last = juce::jmin (half, N - 1 - mid); k <= last; ++k) a += w[(size_t) (k + half)] * d[mid + k]; y.setSample (c, i, a); }
    }
    return y;
}

void StudioReverb::normalise (Buffer& b, double rate)
{
    // The average gain between 150 Hz and 4 kHz becomes -6 dB, about where the plate and the hall are
    const int n = b.getNumSamples(), order = juce::jmax (8, (int) std::ceil (std::log2 (n))), size = 1 << order; juce::dsp::FFT fft (order); std::vector<float> x ((size_t) size * 2); double sum = 0; int count = 0;
    for (int c = 0; c < b.getNumChannels(); ++c) { std::fill (x.begin(), x.end(), 0.0f); std::copy (b.getReadPointer (c), b.getReadPointer (c) + n, x.begin()); fft.performRealOnlyForwardTransform (x.data(), true); for (int k = juce::jmax (1, (int) (150 * size / rate)); k <= juce::jmin (size / 2, (int) (4000 * size / rate)); ++k, ++count) sum += (double) x[(size_t) (2 * k)] * x[(size_t) (2 * k)] + (double) x[(size_t) (2 * k + 1)] * x[(size_t) (2 * k + 1)]; }
    const double mean = sum / juce::jmax (1, count) * (b.getNumChannels() >= 4 ? 2 : 1); if (mean > 0) b.applyGain ((float) (0.5 / std::sqrt (mean)));
}

juce::Result StudioReverb::loadFile (const juce::File& f)
{
    if (f.getSize() > 200 * 1024 * 1024) return juce::Result::fail ("That file is too big to be a reverb impulse response."); juce::MemoryBlock m; if (! f.loadFileAsData (m)) return juce::Result::fail ("Couldn't read " + f.getFileName() + "."); return loadMemory (m, f.getFileNameWithoutExtension());
}
juce::Result StudioReverb::loadText (const juce::String& t, const juce::String& nm)
{
    { const juce::ScopedLock l (lock); if (t.isNotEmpty() && t == text) { title = nm; return juce::Result::ok(); } }      // it's already there
    juce::MemoryOutputStream o; if (! juce::Base64::convertFromBase64 (o, t)) return juce::Result::fail ("The saved impulse response is damaged."); return load (o.getMemoryBlock(), nm, t);
}
juce::Result StudioReverb::load (const juce::MemoryBlock& m, const juce::String& nm, const juce::String& saved)
{
    juce::AudioFormatManager fm; fm.registerBasicFormats(); std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (std::make_unique<juce::MemoryInputStream> (m, false)));
    if (r == nullptr || r->sampleRate < 8000 || r->sampleRate > 800000) return juce::Result::fail (nm + " isn't a WAV, AIFF or FLAC file this app can read."); if (r->lengthInSamples < 16) return juce::Result::fail (nm + " is empty.");
    const int chans = r->numChannels >= 4 ? 4 : r->numChannels >= 2 ? 2 : 1, all = (int) juce::jmin (r->lengthInSamples, (juce::int64) (r->sampleRate * longestImpulse)); Buffer x (chans, all); if (! r->read (x.getArrayOfWritePointers(), chans, 0, all)) return juce::Result::fail ("Couldn't read " + nm + ".");
    for (int c = 0; c < chans; ++c) for (int i = 0; i < all; ++i) if (! std::isfinite (x.getSample (c, i))) return juce::Result::fail (nm + " holds damaged samples."); const float peak = x.getMagnitude (0, all); if (peak < 1e-6f) return juce::Result::fail (nm + " is silent.");
    if (saved.isNotEmpty()) { normalise (x, r->sampleRate); { const juce::ScopedLock l (lock); source = std::move (x); sourceRate = r->sampleRate; title = nm; text = saved; } hand(); return juce::Result::ok(); }       // from a project: trimmed already, and saved again as it is
    // Only silence is taken off the start, and off the end what is 90 dB down
    auto loud = [&] (int i, float th) { for (int c = 0; c < chans; ++c) if (std::abs (x.getSample (c, i)) > th) return true; return false; }; int a = 0, b = all; while (a < all - 16 && ! loud (a, peak * 1e-3f)) ++a; a = juce::jmax (0, a - 8); while (b > a + 16 && ! loud (b - 1, peak * 3e-5f)) --b;
    Buffer y (chans, b - a); for (int c = 0; c < chans; ++c) y.copyFrom (c, 0, x, c, a, b - a); if (b == all) { const int f = juce::jmin ((b - a) / 8, (int) (r->sampleRate * 0.05)); if (f > 0) y.applyGainRamp (b - a - f, f, 1, 0); } y.applyGain (0.98f / peak);
    // Kept in the project as a FLAC file, a fraction of the original's size
    juce::MemoryBlock packed; { juce::FlacAudioFormat flac; std::unique_ptr<juce::OutputStream> os = std::make_unique<juce::MemoryOutputStream> (packed, false); auto w = flac.createWriterFor (os, juce::AudioFormatWriterOptions().withSampleRate (r->sampleRate).withNumChannels (chans).withBitsPerSample (24).withQualityOptionIndex (5)); if (w == nullptr || ! w->writeFromAudioSampleBuffer (y, 0, y.getNumSamples())) packed.reset(); }
    if (packed.isEmpty()) packed = m; auto t = juce::Base64::toBase64 (packed.getData(), packed.getSize()); normalise (y, r->sampleRate);
    { const juce::ScopedLock l (lock); source = std::move (y); sourceRate = r->sampleRate; title = nm; text = t; } hand(); return juce::Result::ok();
}
void StudioReverb::unload() { { const juce::ScopedLock l (lock); if (source.getNumSamples() == 0) return; source.setSize (0, 0); sourceRate = 0; title.clear(); text.clear(); } hand(); }
void StudioReverb::hand()
{
    const juce::ScopedLock l (lock); if (playRate <= 0) return; collect(); delete next.exchange (new ImpulsePlayer (source.getNumSamples() > 0 ? resampled (source, sourceRate, playRate) : source, playRate));
}
std::vector<float> StudioReverb::shape (int points) const
{
    const juce::ScopedLock l (lock); std::vector<float> v; const int n = source.getNumSamples(); if (n == 0 || points < 1) return v; const float top = source.getMagnitude (0, n);
    for (int i = 0; i < points; ++i) { const int a = (int) ((juce::int64) n * i / points), b = juce::jmax (a + 1, (int) ((juce::int64) n * (i + 1) / points)); v.push_back (juce::Decibels::gainToDecibels (source.getMagnitude (juce::jmin (a, n - 1), juce::jmin (b, n) - juce::jmin (a, n - 1)) / top, -100.0f)); } return v;
}

// ------------------------------------------------------------------------------------------- Playing
StudioReverb::~StudioReverb() { delete next.exchange (nullptr); delete done.exchange (nullptr); }
void StudioReverb::prepare (double sampleRate)
{
    const juce::ScopedLock l (lock); rate = sampleRate; plateTank.prepare (rate); hallTank.prepare (rate); for (auto& b : before) b.resize ((int) (ReverbSettings::longestPre * rate) + 8); decay = 0;
    if (playRate != rate) { playRate = rate; hand(); } collect(); if (std::unique_ptr<ImpulsePlayer> p { next.exchange (nullptr) }) now = std::move (p); ringing = true; rest();
}
void StudioReverb::clearTank() noexcept { if (type == ReverbSettings::plate) plateTank.clear(); else if (type == ReverbSettings::hall) hallTank.clear(); else if (now != nullptr) now->reset(); low.clear(); high.clear(); }
void StudioReverb::forget() noexcept { clearTank(); for (auto& b : before) b.clear(); ringing = false; quiet = 0; }
void StudioReverb::takeImpulse() noexcept { if (done.load() == nullptr) if (auto* p = next.exchange (nullptr)) { done = now.release(); now.reset (p); } }

void StudioReverb::process (float* left, float* right, int n, const ReverbSettings& s) noexcept
{
    const bool waiting = next.load() != nullptr && done.load() == nullptr; if (waiting && (type != ReverbSettings::impulse || ! ringing)) takeImpulse();
    const bool have = now != nullptr && now->seconds > 0, on = s.on && (s.type != ReverbSettings::impulse || have || next.load() != nullptr);
    if (! on && ! ringing && dry == 1) { fresh = false; return; }
    const double wantDry = on ? MixLaw::dry (s.mix) : 1, wantWet = MixLaw::wet (s.mix), wantSend = on ? 1 : 0, wantPre = std::clamp (s.pre, 0.0, ReverbSettings::longestPre) * rate + 2, step = 1 / (0.015 * rate);
    if (fresh) { if (type != s.type) { type = s.type; clearTank(); } dry = wantDry; wet = wantWet; send = wantSend; pre = wantPre; width = s.width; gate = 1; decay = 0; fresh = false; }
    ringing = ringing || on; const double needed = (0.5 + ReverbSettings::longestPre + (type == ReverbSettings::impulse && have ? now->seconds : 0)) * rate;
    auto to = [step] (double& v, double t) { v = std::clamp (t, v - step, v + step); };
    for (int pos = 0; pos < n; pos += chunk)
    {
        const int m = std::min (chunk, n - pos); float *l = left + pos, *r = right + pos, inL[chunk], inR[chunk], a[chunk], b[chunk];
        // Another kind, or another file: out, then in from silence
        const bool change = on && (type != s.type || (type == ReverbSettings::impulse && next.load() != nullptr && done.load() == nullptr)); if (change && gate == 0) { clearTank(); type = s.type; if (type == ReverbSettings::impulse) takeImpulse(); clearTank(); decay = 0; }
        if (const double d = std::max (0.1, s.decay), h = std::max (0.05, s.highDecay()); decay != d || highDecay != h)
        {
            auto near = [this] (double& v, double t) { v = decay == 0 || std::abs (v / t - 1) < 1e-3 ? t : v * std::pow (t / v, 0.05); }; if (decay == 0) highDecay = h; else near (highDecay, h); near (decay, d); if (type == ReverbSettings::plate) plateTank.tune (decay, highDecay); else hallTank.tune (decay, highDecay);
        }
        for (int i = 0; i < m; ++i) { to (send, wantSend); pre += std::clamp ((wantPre - pre) / (0.05 * rate), -0.5, 0.5); if (std::abs (wantPre - pre) < 1e-3) pre = wantPre; const float g = (float) send; before[0].put (std::isfinite (l[i]) ? l[i] * g : 0); before[1].put (std::isfinite (r[i]) ? r[i] * g : 0); inL[i] = before[0].between (pre); inR[i] = before[1].between (pre); }
        if (type == ReverbSettings::plate) plateTank.process (inL, inR, a, b, m); else if (type == ReverbSettings::hall) hallTank.process (inL, inR, a, b, m); else if (now != nullptr) now->process (inL, inR, a, b, m); else { std::fill (a, a + m, 0.0f); std::fill (b, b + m, 0.0f); }
        low.set (s.lowCut, rate, true); high.set (s.highCut, rate, false);
        for (int i = 0; i < m; ++i)
        {
            to (dry, wantDry); to (wet, wantWet); to (width, s.width); to (gate, change ? 0 : 1); const float x = high.process (0, low.process (0, a[i])), y = high.process (1, low.process (1, b[i])), mid = 0.5f * (x + y), sid = 0.5f * (x - y) * (float) width, g = (float) (wet * gate), d = (float) dry;
            quiet = std::abs (x) + std::abs (y) > 1e-5f ? 0 : std::min (quiet + 1, 1 << 30); l[i] = l[i] * d + g * (mid + sid); r[i] = r[i] * d + g * (mid - sid);
        }
        if (! std::isfinite (l[m - 1] + r[m - 1])) { forget(); ringing = on; for (int i = 0; i < m; ++i) l[i] = r[i] = 0; }
    }
    if (! on && send == 0 && quiet > needed) forget();
}
