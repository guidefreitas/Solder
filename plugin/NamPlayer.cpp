#include "NamPlayer.h"
#include "NAM/get_dsp.h"
#include "NAM/slimmable.h"
#include "json.hpp"

struct NamPlayer::Engine
{
    std::unique_ptr<nam::DSP> dsp; double hostRate, modelRate; int maxBlock; double inputVoltsPeak = 0;      // volts that count as 1.0 into the model, 0 = unknown
    // Host rate differs from the model's: convert there and back
    juce::WindowedSincInterpolator up, down; std::vector<float> inF, outF; int inN = 0, outN = 0; std::vector<double> a, b; std::vector<float> fa, fb, delay; int dp = 0;

    Engine (std::unique_ptr<nam::DSP> d, double hr, int mb) : dsp (std::move (d)), hostRate (hr), maxBlock (mb)
    {
        modelRate = dsp->GetExpectedSampleRate() > 0 ? dsp->GetExpectedSampleRate() : hr; const int m = (int) std::ceil (mb * modelRate / hr) + 64;
        dsp->Reset (modelRate, m); a.assign ((size_t) m, 0); b = a; fa.assign ((size_t) m, 0); fb = fa; delay.assign (1024, 0); inF.assign ((size_t) mb * 2 + 1024, 0); outF.assign ((size_t) m * 2 + 1024, 0); if (resampling()) { inN = 0; outN = 256; }
    }
    bool resampling() const { return std::abs (hostRate - modelRate) > 0.5; }
    void model (const float* in, float* out, int n) { for (int i = 0; i < n; ++i) a[(size_t) i] = in[i]; double *pa = a.data(), *pb = b.data(); dsp->process (&pa, &pb, n); for (int i = 0; i < n; ++i) out[i] = std::isfinite (b[(size_t) i]) ? (float) b[(size_t) i] : 0.0f; }
    void run (const float* in, float* out, int n)
    {
        if (! resampling()) { model (in, out, n); return; }
        std::copy (in, in + n, inF.begin() + inN); inN += n; const double r = hostRate / modelRate;
        const int m = juce::jmin ((int) a.size(), (int) std::floor ((inN - 2) / r)); if (m > 0) { const int used = up.process (r, inF.data(), fa.data(), m); std::copy (inF.begin() + used, inF.begin() + inN, inF.begin()); inN -= used; model (fa.data(), fb.data(), m); if (outN + m < (int) outF.size()) { std::copy (fb.begin(), fb.begin() + m, outF.begin() + outN); outN += m; } }
        const double q = modelRate / hostRate; if (outN >= (int) std::ceil (n * q) + 2) { const int used = down.process (q, outF.data(), out, n); std::copy (outF.begin() + used, outF.begin() + outN, outF.begin()); outN -= used; } else std::fill (out, out + n, 0.0f);
    }
};

NamPlayer::NamPlayer() = default; NamPlayer::~NamPlayer() = default;

std::unique_ptr<NamPlayer::Engine> NamPlayer::make (const juce::String& t, juce::String& error)
{
    try
    {
        auto d = nam::get_dsp (nlohmann::json::parse (t.toStdString())); if (d == nullptr) { error = "The model couldn't be opened."; return {}; }
        if (d->NumInputChannels() != 1 || d->NumOutputChannels() != 1) { error = "Only models with one input and one output can be played here."; return {}; }
        if (auto* s = dynamic_cast<nam::SlimmableModel*> (d.get())) s->SetSlimmableSize (lite ? 0.0 : 1.0);
        const bool known = d->HasInputLevel(); const double dbu = known ? d->GetInputLevel() : 0; auto e = std::make_unique<Engine> (std::move (d), rate > 0 ? rate : 48000.0, juce::jmax (64, block)); if (known) e->inputVoltsPeak = 0.7745967 * std::sqrt (2.0) * std::pow (10.0, dbu / 20); return e;
    }
    catch (const std::exception& x) { error = juce::String::fromUTF8 (x.what()); return {}; }
}
juce::Result NamPlayer::load (const juce::File& f)
{
    if (f.getSize() > 64 * 1024 * 1024) return juce::Result::fail (f.getFileName() + " is too big to be a NAM model.");
    return loadData (f.loadFileAsString(), f.getFileNameWithoutExtension(), f);
}
juce::Result NamPlayer::loadData (const juce::String& t, const juce::String& name, const juce::File& from)
{
    juce::String err; auto e = make (t, err); if (e == nullptr) return juce::Result::fail (name + " can't be played: " + (err.isEmpty() ? "not a NAM model." : err));
    Info i; i.name = name; i.file = from; i.sampleRate = e->modelRate; i.hasInput = e->inputVoltsPeak > 0; i.sizes = dynamic_cast<nam::SlimmableModel*> (e->dsp.get()) != nullptr; const auto j = juce::JSON::parse (t); const auto m = j["metadata"]; i.gear = m["gear_model"].toString(); i.hasCab = m["gear_type"].toString().contains ("cab"); const auto kind = m["gear_type"].toString(); region = kind == "pedal" ? pedals : kind.contains ("pedal") ? rig : ampOnly; i.architecture = j["architecture"].toString(); if (i.architecture == "SlimmableContainer") i.architecture = "A2"; if (auto v = m["training"]["validation_esr"]; ! v.isVoid()) i.esr = v; if (i.hasInput) i.inputDbu = m["input_level_dbu"];
    { const juce::SpinLock::ScopedLockType l (lock); std::swap (eng, e); ready = eng != nullptr; restart(); lag = 0; loud = exact = 1; liveError = -1; } info = i; cabInside = i.hasCab; text = t; return juce::Result::ok();
}
void NamPlayer::clear() { std::unique_ptr<Engine> e; { const juce::SpinLock::ScopedLockType l (lock); std::swap (eng, e); ready = eng != nullptr; } info = {}; text.clear(); listen = circuit; }
void NamPlayer::prepare (double r, int b) { if (r == rate && b == block) return; rate = r; block = b; if (! loaded()) return; juce::String err; auto e = make (text, err); const juce::SpinLock::ScopedLockType l (lock); std::swap (eng, e); ready = eng != nullptr; restart(); }
void NamPlayer::setLite (bool b) { if (b == lite) return; lite = b; if (! loaded()) return; juce::String err; auto e = make (text, err); if (e == nullptr) return; const juce::SpinLock::ScopedLockType l (lock); std::swap (eng, e); ready = eng != nullptr; restart(); }

bool NamPlayer::process (const float* in, float* out, int n, double volts, int delaySamples) noexcept
{
    const juce::SpinLock::ScopedTryLockType l (lock); if (! l.isLocked() || eng == nullptr || n > eng->maxBlock) return false;
    const auto t0 = juce::Time::getHighResolutionTicks(); auto& e = *eng; const float g = e.inputVoltsPeak > 0 ? (float) (volts / e.inputVoltsPeak) : 1.0f; lastDelay = delaySamples; const int D = (int) e.delay.size(), d = juce::jlimit (0, D - 1, delaySamples - lag.load());
    float tmp[256]; for (int pos = 0; pos < n; pos += 256) { const int m = juce::jmin (256, n - pos); for (int i = 0; i < m; ++i) { e.delay[(size_t) e.dp] = in[pos + i] * g; tmp[i] = e.delay[(size_t) ((e.dp - d + D) % D)]; e.dp = (e.dp + 1) % D; } e.run (tmp, out + pos, m); }
    load_ = load_.load() * 0.95 + 0.05 * juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0) * rate / juce::jmax (1, n); return true;
}
void NamPlayer::match (const float* c, const float* m, int n) noexcept
{
    double a = 0, b = 0; for (int i = 0; i < n; ++i) { a += (double) c[i] * c[i]; b += (double) m[i] * m[i]; } if (a < 1e-7 * n || b < 1e-12 * n) return;      // only while something is playing
    const double k = std::exp (-n / (rate * (heard < rate * 2 ? 0.7 : 3.0))); double x[2 * maxLag + 1] = {};
    for (int i = 0; i < n; ++i)
    {
        hc[hp] = c[i]; hm[hp] = m[i]; const float now = hc[(hp - maxLag) & 255];
        for (int l = 0; l <= 2 * maxLag; ++l) x[l] += (double) now * hm[(hp - 2 * maxLag + l) & 255];      // l - maxLag = how late the model is
        hp = (hp + 1) & 255;
    }
    heard += n; sinceLag += n; cc = cc * k + a; mm = mm * k + b; int best = maxLag; for (int l = 0; l <= 2 * maxLag; ++l) { cm[l] = cm[l] * k + x[l]; if (cm[l] > cm[best]) best = l; } if (heard < rate * 0.05) return;
    loud = juce::jlimit (0.001, 1000.0, std::sqrt (cc / mm)); const double g = cm[maxLag] / mm, e = juce::jlimit (0.0, 9.99, (cc - g * cm[maxLag]) / cc), eb = (cc - cm[best] * cm[best] / mm) / cc; exact = g; liveError = (float) e;
    if (best != maxLag && sinceLag > rate * 0.4 && eb < 0.35 && eb < e * 0.7 && std::abs (rate - info.sampleRate) < 0.5) { const int to = juce::jlimit (-64, lastDelay, lag.load() + best - maxLag); if (to != lag.load()) { lag = to; restart(); } }
}
