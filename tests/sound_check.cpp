// solder-sound-check: listens to the whole plugin with numbers instead of ears, and prints what it hears as tab-separated lines.
//   solder_sound_check <what> [part/parts] [name filter]
// what:  levels   every amp with the demo riff: soft, normal and hot, knobs all up and all down; silence afterwards
//        knobs    every panel control of every amp at five positions, on its own
//        steady   every amp with an unchanging chord: any difference between two repeats is crackle, noise or instability
//        pedals   every pedal in front of a clean and a driven amp
//        silence  hum and instability with everything on 10
//        instability  which knob it takes
//        rigs     every ready-made rig
//        rates    every amp at every sample rate, against 48 kHz
//        blocks   everything switched on, with different block sizes: must be the same sound
//        quality  every amp in Eco and Normal, against Best
//        params   jumps of every parameter during a note: clicks
//        switches amps, pedals, rigs, cabinets, qualities changing during a note: clicks, bangs, gaps
//        one      one change of amps, "from>to" as the name filter, saved to /tmp/change.wav
//        alias    a high note through every amp, pedal and rack unit: tones that aren't its overtones
//        gear     the studio gear by itself: level, noise, response, rates, everything up and down
//        rack     rack units coming, going, moving and turning during a note
//        long     every rig with the whole rack in, for a minute
//        load     time per block, as part of its deadline. Run it alone
#include "../plugin/PluginProcessor.h"
#include <BinaryData.h>
#include <iostream>
#include <iomanip>
#include <thread>
using namespace solder; using Audio = juce::AudioBuffer<float>;

static void ui (std::function<void()> f) { juce::MessageManager::callSync (std::move (f)); }
static double dB (double x) { return 20 * std::log10 (std::max (x, 1e-9)); }

struct Rig
{
    std::unique_ptr<SolderProcessor> p; juce::MidiBuffer midi; double rate = 48000; int block = 256;
    Rig (int quality = QualityMode::best) { ui ([this, quality] { p = std::make_unique<SolderProcessor>(); p->setQualityMode (quality); }); }
    ~Rig() { ui ([this] { p = nullptr; }); }
    void prepare (double r = 48000, int b = 256) { rate = r; block = b; ui ([&] { p->setRateAndBufferSizeDetails (r, b); p->prepareToPlay (r, b); }); }
    bool building() { bool busy = false; ui ([&] { for (int k = 0; k < SolderProcessor::numSlots; ++k) { auto& s = p->slot (k); busy |= s.loaded() && s.engine.isBuilding(); } busy |= p->cab.busy(); }); return busy; }
    void settle() { for (int i = 0; i < 3000; ++i) { const bool busy = building(); ui ([&] { for (int k = 0; k < SolderProcessor::numSlots; ++k) p->slot (k).engine.finishNow(); }); if (! busy) break; juce::Thread::sleep (5); } ui ([] {}); }
    void amp (const Schematic& s) { ui ([&] { p->amp().setSchematic (s, CircuitSlot::newAmp); }); }
    /** in: one channel. Returns two. */
    Audio play (const std::vector<float>& in, size_t from = 0, size_t count = ~(size_t) 0)
    {
        count = std::min (count, in.size() - from); Audio all (2, (int) count), b (2, block);
        for (size_t pos = 0; pos < count;)
        {
            const int n = (int) std::min ((size_t) block, count - pos); b.setSize (2, n, false, false, true); b.clear(); b.copyFrom (0, 0, in.data() + from + pos, n);
            p->processBlock (b, midi); for (int c = 0; c < 2; ++c) all.copyFrom (c, (int) pos, b, c, 0, n); pos += (size_t) n;
        }
        return all;
    }
};

static std::vector<float> riff (double rate, double from, double seconds, float peakVolts)
{
    static const auto src = [] { juce::FlacAudioFormat f; std::unique_ptr<juce::AudioFormatReader> r (f.createReaderFor (new juce::MemoryInputStream (BinaryData::demo_riff_flac, (size_t) BinaryData::demo_riff_flacSize, false), true)); Audio b (1, (int) r->lengthInSamples); r->read (&b, 0, b.getNumSamples(), 0, true, false); return b; }();
    const int a = (int) (from * 48000), n = juce::jmin (src.getNumSamples() - a, (int) (seconds * 48000)); std::vector<float> x (src.getReadPointer (0) + a, src.getReadPointer (0) + a + n);
    for (int i = 0; i < 480; ++i) x[(size_t) i] *= (float) i / 480;
    const float k = peakVolts / SolderProcessor::inputVolts / src.getMagnitude (0, src.getNumSamples()); for (auto& v : x) v *= k;
    if (rate == 48000) return x;
    juce::WindowedSincInterpolator w; std::vector<float> y ((size_t) (n * rate / 48000) - 400); x.resize (x.size() + 400); w.process (48000 / rate, x.data(), y.data(), (int) y.size()); return y;
}
static std::vector<float> chord (double rate, double seconds, float peakVolts, std::initializer_list<double> hz = { 120, 180, 300 })
{
    std::vector<float> x ((size_t) (seconds * rate)); for (size_t i = 0; i < x.size(); ++i) { double v = 0; for (double f : hz) v += std::sin (juce::MathConstants<double>::twoPi * f * (double) i / rate); x[i] = (float) (v / (double) hz.size() * peakVolts / SolderProcessor::inputVolts * std::min (1.0, (double) i / (0.05 * rate))); } return x;
}

// Loudness as in ITU-R BS.1770, with its gates
static double lufs (const Audio& b, double rate, double from = 0)
{
    const int start = (int) (from * rate), n = b.getNumSamples() - start, step = (int) (rate * 0.1); std::vector<double> e ((size_t) (n / step));
    for (int c = 0; c < b.getNumChannels(); ++c)
    {
        double z1 = 0, z2 = 0, y1 = 0, y2 = 0;
        const double K = std::tan (juce::MathConstants<double>::pi * 1681.974450955533 / rate), Q = 0.7071752369554196, Vh = std::pow (10.0, 3.999843853973347 / 20), Vb = std::pow (Vh, 0.4996667741545416), a0 = 1 + K / Q + K * K, b0 = (Vh + Vb * K / Q + K * K) / a0, b1 = 2 * (K * K - Vh) / a0, b2 = (Vh - Vb * K / Q + K * K) / a0, a1 = 2 * (K * K - 1) / a0, a2 = (1 - K / Q + K * K) / a0;
        const double J = std::tan (juce::MathConstants<double>::pi * 38.13547087602444 / rate), P = 0.5003270373238773, d0 = 1 + J / P + J * J, c1 = 2 * (J * J - 1) / d0, c2 = (1 - J / P + J * J) / d0;
        for (int i = 0; i < n; ++i) { const double x = b.getSample (c, start + i), v = b0 * x + z1; z1 = b1 * x - a1 * v + z2; z2 = b2 * x - a2 * v; const double w = v + y1; y1 = -2 * v - c1 * w + y2; y2 = v - c2 * w; if (const auto k = (size_t) (i / step); k < e.size()) e[k] += w * w; }
    }
    std::vector<double> g; for (size_t i = 0; i + 4 <= e.size(); ++i) g.push_back ((e[i] + e[i + 1] + e[i + 2] + e[i + 3]) / (4 * step)); auto mean = [&] (double gate) { double s = 0; int m = 0; for (double x : g) if (x > gate) { s += x; ++m; } return m ? s / m : 0.0; };
    const double a = mean (1e-7), r = mean (std::max (1e-7, a * 0.1)); return -0.691 + 10 * std::log10 (std::max (r, 1e-12));
}
static double peak (const Audio& b, double from = 0, double rate = 48000) { const int a = (int) (from * rate); return b.getMagnitude (a, b.getNumSamples() - a); }
static bool finite (const Audio& b) { for (int c = 0; c < b.getNumChannels(); ++c) for (int i = 0; i < b.getNumSamples(); ++i) if (! std::isfinite (b.getSample (c, i))) return false; return true; }
static double mean (const Audio& b, int c) { double s = 0; for (int i = 0; i < b.getNumSamples(); ++i) s += b.getSample (c, i); return s / b.getNumSamples(); }
static double rms (const Audio& b, double from, double rate) { const int a = (int) (from * rate); double e = 0; for (int c = 0; c < 2; ++c) e += std::pow (b.getRMSLevel (c, a, b.getNumSamples() - a), 2); return std::sqrt (e / 2); }

/** Loudest moment above hz, per hundredth of a second. A click stands out from the same note's own harmonics there. */
static std::vector<float> treble (const Audio& b, double rate, double hz = 6000)
{
    std::vector<float> r ((size_t) (b.getNumSamples() / (int) (rate * 0.01)) + 1); for (int c = 0; c < b.getNumChannels(); ++c) { juce::dsp::IIR::Filter<double> f[3]; for (int k = 0; k < 3; ++k) { static constexpr double q[] = { 0.5176, 0.7071, 1.9319 }; f[k].coefficients = juce::dsp::IIR::Coefficients<double>::makeHighPass (rate, hz, q[k]); }
        for (int i = 0; i < b.getNumSamples(); ++i) { double x = b.getSample (c, i); for (auto& q : f) x = q.processSample (x); auto& m = r[(size_t) (i / (int) (rate * 0.01))]; m = std::max (m, (float) std::abs (x)); } }
    return r;
}
/** Level in bands, in dB. */
static std::array<double, 8> bands (const Audio& b, double rate)
{
    static constexpr double hz[] = { 80, 160, 320, 640, 1280, 2560, 5120, 9000 }; std::array<double, 8> r {}; const int a = b.getNumSamples() / 8;
    for (size_t k = 0; k < 8; ++k) { double e = 0; for (int c = 0; c < 2; ++c) { juce::dsp::IIR::Filter<double> f[2]; for (auto& q : f) q.coefficients = juce::dsp::IIR::Coefficients<double>::makeBandPass (rate, hz[k], 1.41); for (int i = 0; i < b.getNumSamples(); ++i) { const double x = f[1].processSample (f[0].processSample (b.getSample (c, i))); if (i > a) e += x * x; } } r[k] = 10 * std::log10 (e / b.getNumSamples() + 1e-14); } return r;
}

static int part = 0, parts = 1, item = 0; static juce::String filter;
static bool mine (const juce::String& name) { return (filter.isEmpty() || name.containsIgnoreCase (filter)) && item++ % parts == part; }
template <class... T> static void say (T&&... t) { std::ostringstream s; s << std::fixed << std::setprecision (2); ((s << t << '\t'), ...); std::cout << s.str() << std::endl; }
static const std::vector<SolderProcessor::Factory>& amps() { return SolderProcessor::factoryAmps(); }
static const Schematic& find (const std::vector<SolderProcessor::Factory>& v, const juce::String& n) { for (auto& f : v) if (f.name.containsIgnoreCase (n)) return f.amp; std::cerr << "no " << n << std::endl; std::exit (1); }
static void allKnobs (SolderProcessor& p, float v) { ui ([&] { for (auto* k : p.knobParams) if (k->getLabelOnly().isNotEmpty()) k->setValueNotifyingHost (v); }); }
static int failures (Rig& r) { int n = 0; for (int i = 0; i < SolderProcessor::numSlots; ++i) if (auto* q = r.p->slot (i).engine.live(); q != nullptr && r.p->slot (i).loaded()) n += q->failures.load(); return n; }

static void levels()
{
    say ("amp", "case", "LUFS", "peak dB", "crest", "DC dB", "R-L dB", "hum dB", "failed", "finite"); const float volts[] = { 0.1f, 0.8f, 2.0f };
    for (auto& a : amps()) if (mine (a.name))
    {
        Rig r; r.amp (a.amp); r.prepare(); r.settle();
        auto run = [&] (const char* what, float v) { auto x = riff (48000, 0.06, 5, v); r.play (std::vector<float> (24000)); const auto b = r.play (x); const auto q = r.play (std::vector<float> (144000)); say (a.name, what, lufs (b, 48000), dB (peak (b)), dB (peak (b)) - dB (rms (b, 0, 48000)), dB (std::abs (mean (b, 0))), dB (b.getRMSLevel (1, 0, b.getNumSamples())) - dB (b.getRMSLevel (0, 0, b.getNumSamples())), dB (rms (q, 2, 48000)), failures (r), finite (b) && finite (q)); };
        run ("soft", volts[0]); run ("normal", volts[1]); run ("hot", volts[2]); allKnobs (*r.p, 1); run ("all 10, hot", volts[2]); allKnobs (*r.p, 0); run ("all 0", volts[1]);
    }
}
static void knobs()
{
    say ("amp", "knob", "default", "LUFS at 0", "2.5", "5", "7.5", "10", "treble click dB while sweeping", "failed");
    for (auto& a : amps()) if (mine (a.name))
    {
        Rig r; r.amp (a.amp); r.prepare(); r.settle(); const auto x = riff (48000, 1.0, 1.6, 0.8f);
        for (auto* k : r.p->knobParams) if (k->getLabelOnly().isNotEmpty())
        {
            const float was = k->get(); std::array<double, 5> l {}; for (int i = 0; i < 5; ++i) { ui ([&] { k->setValueNotifyingHost ((float) i / 4); }); r.play (std::vector<float> (12000)); l[(size_t) i] = lufs (r.play (x), 48000); }
            ui ([&] { k->setValueNotifyingHost (was); }); r.play (std::vector<float> (12000)); say (a.name, k->getLabelOnly(), was * 10, l[0], l[1], l[2], l[3], l[4], failures (r));
        }
    }
}
static void steady()
{
    say ("amp", "volts", "case", "level dB", "difference dB", "worst sample dB", "failed");
    for (auto& a : amps()) if (mine (a.name))
    {
        Rig r; r.amp (a.amp); r.prepare(); r.settle();
        ui ([&] { for (auto* k : r.p->knobParams) { const auto n = k->getLabelOnly(); if (n.containsIgnoreCase ("trem") || n.containsIgnoreCase ("intensity") || n.containsIgnoreCase ("depth") || n.containsIgnoreCase ("speed")) k->setValueNotifyingHost (0); } });       // these are meant to change
        for (int c = 0; c < 2; ++c)
        {
            if (c == 1) ui ([&] { for (auto* k : r.p->knobParams) { const auto n = k->getLabelOnly(); if (n.containsIgnoreCase ("gain") || n.containsIgnoreCase ("vol") || n.containsIgnoreCase ("drive") || n.containsIgnoreCase ("master") || n.containsIgnoreCase ("treble") || n.containsIgnoreCase ("presence")) k->setValueNotifyingHost (1); } });
            for (float v : { 0.0f, 0.05f, 0.5f, 1.4f, 3.0f }) { const auto x = chord (48000, 4, v); const auto b = r.play (x); double e = 0, w = 0; const int from = 48000 * 3, n = b.getNumSamples() - from; for (int i = from; i < b.getNumSamples(); ++i) { const double d = b.getSample (0, i) - b.getSample (0, i - 800); e += d * d; w = std::max (w, std::abs (d)); } const double l = dB (rms (b, 3, 48000)); say (a.name, v, c ? "all up" : "as opened", l, dB (std::sqrt (e / n)) - l, dB (w) - l, failures (r)); }
        }
    }
}
static void pedals()
{
    say ("pedal", "amp", "knobs", "LUFS off", "LUFS on", "peak on", "hum off", "hum on", "failed");
    for (auto& q : SolderProcessor::factoryPedals()) if (mine (q.name)) for (auto* n : { "Twin Reverb", "JCM800 2203" })
    {
        Rig r; r.amp (find (amps(), n)); ui ([&] { r.p->pedal (0).setSchematic (q.amp, CircuitSlot::newAmp); r.p->pedalOn[0]->setValueNotifyingHost (0); }); r.prepare(); r.settle(); const auto x = riff (48000, 0.06, 4, 0.8f); const std::vector<float> none (96000);
        const auto off = r.play (x), hush = r.play (none); ui ([&] { r.p->pedalOn[0]->setValueNotifyingHost (1); }); r.play (none);
        for (int c = 0; c < 3; ++c) { if (c) ui ([&] { for (auto* k : r.p->pedal (0).knobs) if (k->getLabelOnly().isNotEmpty()) k->setValueNotifyingHost (c == 1 ? 1.0f : 0.0f); }); r.play (none); const auto on = r.play (x), quiet = r.play (none); say (q.name, n, c == 0 ? "as opened" : c == 1 ? "all 10" : "all 0", lufs (off, 48000), lufs (on, 48000), dB (peak (on)), dB (rms (hush, 1, 48000)), dB (rms (quiet, 1, 48000)), failures (r)); }
    }
}
/** What's left in silence with everything on 10, after loud playing and from the start: hum stays the same and has the line's frequencies, instability doesn't. */
static void silence()
{
    say ("amp", "after", "1 s", "2 s", "4 s", "6 s", "8 s", "loudest Hz", "R-L dB");
    for (auto& a : amps()) if (mine (a.name)) for (bool played : { false, true })
    {
        Rig r; r.amp (a.amp); r.prepare(); r.settle(); allKnobs (*r.p, 1); if (played) r.play (riff (48000, 0.06, 2, 2.0f)); const auto q = r.play (std::vector<float> (48000 * 9)); auto at = [&] (int s) { return dB (std::max (q.getRMSLevel (0, s * 48000, 48000), q.getRMSLevel (1, s * 48000, 48000))); };
        juce::dsp::FFT fft (17); std::vector<float> x (1 << 18); for (int i = 0; i < 1 << 17; ++i) x[(size_t) i] = q.getSample (0, 48000 * 6 + i) * (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (1 << 17))); fft.performFrequencyOnlyForwardTransform (x.data()); const auto top = std::max_element (x.begin() + 10, x.begin() + (1 << 16)) - x.begin(); say (a.name, played ? "playing" : "nothing", at (0), at (1), at (3), at (5), at (7), (double) top * 48000 / (1 << 17), dB (q.getRMSLevel (1, 0, q.getNumSamples())) - dB (q.getRMSLevel (0, 0, q.getNumSamples())));
    }
}
/** Which knob an instability at 10 depends on, and whether it depends on the simulation's rate, in which case it isn't the circuit's own. */
static void instability()
{
    say ("amp", "case", "3 s after playing", "loudest Hz");
    for (auto& a : amps()) if (mine (a.name))
    {
        auto run = [&] (const juce::String& name, double fs, int over, int back) { Rig r; r.amp (a.amp); ui ([&] { r.p->set ("quality", (float) over); }); r.prepare (fs); r.settle(); std::vector<float> was; for (auto* k : r.p->knobParams) was.push_back (k->get()); allKnobs (*r.p, 1); if (back >= 0) ui ([&] { r.p->knobParams[(size_t) back]->setValueNotifyingHost (was[(size_t) back]); }); r.play (riff (fs, 0.06, 2, 2.0f)); r.play (std::vector<float> ((size_t) fs * 2)); const auto q = r.play (std::vector<float> ((size_t) fs)); int cross = 0; for (int i = 1; i < q.getNumSamples(); ++i) cross += q.getSample (0, i - 1) < 0 && q.getSample (0, i) >= 0; say (a.name, name, dB (q.getRMSLevel (0, 0, q.getNumSamples())), cross); };
        run ("all 10", 48000, 0, -1); run ("all 10, 8x", 48000, 3, -1); run ("all 10, 192 kHz", 192000, 0, -1); Rig n; n.amp (a.amp); n.prepare(); n.settle(); for (int i = 0; i < 16; ++i) if (const auto l = n.p->knobParams[(size_t) i]->getLabelOnly(); l.isNotEmpty() && n.p->knobParams[(size_t) i]->get() < 0.99f) run (l + " back at " + juce::String (n.p->knobParams[(size_t) i]->get() * 10, 1), 48000, 0, i);
    }
}
static void rigs()
{
    say ("rig", "LUFS", "peak dB", "R-L dB", "hum dB", "LUFS soft 0.2 V", "failed");
    for (auto& q : RigLibrary::readyMade()) if (mine (q.name))
    {
        Rig r; ui ([&] { if (const auto e = r.p->loadRig (q); e.failed()) std::cout << e.getErrorMessage() << std::endl; }); r.prepare(); r.settle(); r.play (std::vector<float> (24000)); const auto b = r.play (riff (48000, 0, 15.5, 0.8f)), s = r.play (std::vector<float> (48000 * 10)), t = r.play (riff (48000, 0, 5, 0.2f)); say (q.name, lufs (b, 48000), dB (peak (b)), dB (b.getRMSLevel (1, 0, b.getNumSamples())) - dB (b.getRMSLevel (0, 0, b.getNumSamples())), dB (rms (s, 9, 48000)), lufs (t, 48000), failures (r));
    }
}
static void rates()
{
    say ("amp", "rate", "LUFS", "against 48 kHz", "80", "160", "320", "640", "1280", "2560", "5120", "9000", "failed");
    for (auto& a : amps()) if (mine (a.name))
    {
        std::array<double, 8> w {}; double l = 0;
        for (double fs : { 48000.0, 44100.0, 88200.0, 96000.0, 192000.0 }) { Rig r; r.amp (a.amp); r.prepare (fs); r.settle(); r.play (std::vector<float> ((size_t) fs / 4)); const auto b = r.play (riff (fs, 0.06, 2.5, 0.8f)); const auto s = bands (b, fs); const double m = lufs (b, fs); if (fs == 48000) { w = s; l = m; } say (a.name, (int) fs, m, m - l, s[0] - w[0], s[1] - w[1], s[2] - w[2], s[3] - w[3], s[4] - w[4], s[5] - w[5], s[6] - w[6], s[7] - w[7], failures (r)); }
    }
}
static void quality()
{
    say ("amp", "quality", "LUFS", "against Best", "80", "160", "320", "640", "1280", "2560", "5120", "9000");
    for (auto& a : amps()) if (mine (a.name))
    {
        std::array<double, 8> w {}; double l = 0;
        for (int m : { (int) QualityMode::best, (int) QualityMode::normal, (int) QualityMode::eco }) { Rig r (m); r.amp (a.amp); r.prepare(); r.settle(); r.play (std::vector<float> (12000)); const auto b = r.play (riff (48000, 0.06, 2.5, 0.8f)); const auto s = bands (b, 48000); const double u = lufs (b, 48000); if (m == QualityMode::best) { w = s; l = u; } say (a.name, QualityMode::names()[m], u, u - l, s[0] - w[0], s[1] - w[1], s[2] - w[2], s[3] - w[3], s[4] - w[4], s[5] - w[5], s[6] - w[6], s[7] - w[7]); }
    }
}
static void blocks()
{
    say ("rig", "block", "difference dB (against the sound)", "first bad second");
    struct Case { const char* name; std::function<void (SolderProcessor&)> f; }; const Case all[] = { { "JCM800", [] (auto&) {} }, { "cab off", [] (auto& p) { p.set ("cab", 0); } }, { "room mic", [] (auto& p) { p.set ("roomon", 1); } }, { "in the room", [] (auto& p) { p.set ("inRoom", 1); } }, { "delay", [] (auto& p) { p.set ("delay", 1); } }, { "tape delay", [] (auto& p) { p.set ("delay", 1); p.set ("delayType", 1); } }, { "plate", [] (auto& p) { p.set ("reverb", 1); } }, { "hall", [] (auto& p) { p.set ("reverb", 1); p.set ("reverbType", 1); } }, { "eq", [] (auto& p) { p.addEqBand (EqBand::peak, 800, 6); p.addEqBand (EqBand::highPass, 90, 0); } }, { "guitar", [] (auto& p) { p.set ("guitar", 1); p.set ("guitarVolume", 6); } }, { "auto level", [] (auto& p) { p.set ("autoLevel", 1); } }, { "amp feedback", [] (auto& p) { p.set ("ampFeedback", 1); } }, { "pedals", [] (auto& p) { p.pedal (0).setSchematic (find (SolderProcessor::factoryPedals(), "NS-2"), CircuitSlot::newAmp); p.pedal (1).setSchematic (find (SolderProcessor::factoryPedals(), "TS-808"), CircuitSlot::newAmp); } }, { "JC-120", [] (auto& p) { p.amp().setSchematic (find (SolderProcessor::factoryAmps(), "JC-120"), CircuitSlot::newAmp); } } };
    for (auto& c : all) if (mine (c.name))
    {
        const auto x = riff (48000, 0.06, 3, 0.8f); Audio first;
        for (int n : { 256, 1, 16, 32, 100, 333, 1024, 4096 }) { Rig r; r.prepare (48000, n); r.settle(); ui ([&] { c.f (*r.p); }); juce::Thread::sleep (80); r.settle(); r.prepare (48000, n); r.settle(); const auto b = r.play (x); if (n == 256) { first = b; continue; } double e = 0; double bad = -1; for (int i = 0; i < b.getNumSamples(); ++i) { const double d = b.getSample (0, i) - first.getSample (0, i); e += d * d; if (bad < 0 && std::abs (d) > 1e-3) bad = i / 48000.0; } say (c.name, n, 10 * std::log10 (e / b.getNumSamples() + 1e-18) - dB (first.getRMSLevel (0, 0, first.getNumSamples())), bad); }
    }
}

/** Plays a low, clean note in real time, does something in the middle, and tells how the change sounded. */
struct Event { double click = 0, clickAt = 0, bang = 0, gap = 0, before = 0, after = 0; bool ok = true; };
static Event during (Rig& r, std::function<void()> what, double seconds = 0.7, float volts = 0.3f, const char* save = nullptr)
{
    static double phase = 0; const int n = r.block; auto run = [&] (double sec, bool paced) { const int total = (int) (sec * r.rate) / n * n; Audio all (2, total), b (2, n); for (int pos = 0; pos < total; pos += n) { b.clear(); for (int i = 0; i < n; ++i) { b.setSample (0, i, volts / SolderProcessor::inputVolts * (float) std::sin (phase)); phase = std::fmod (phase + juce::MathConstants<double>::twoPi * 110 / r.rate, juce::MathConstants<double>::twoPi); } r.p->processBlock (b, r.midi); for (int c = 0; c < 2; ++c) all.copyFrom (c, pos, b, c, 0, n); if (paced) juce::Thread::sleep (juce::jmax (1, (int) (1000 * n / r.rate) - 1)); } return all; };
    const auto a = run (0.3, false); std::atomic<bool> done { false }; std::vector<Audio> pieces; std::thread act ([&] { juce::Thread::sleep (30); ui (what); done = true; }); double t = 0; while (! done || t < seconds) { pieces.push_back (run (0.05, true)); t += 0.05; } act.join();
    for (int i = 0; i < 400 && r.building(); ++i) pieces.push_back (run (0.05, true)); for (int i = 0; i < 6; ++i) pieces.push_back (run (0.05, true)); const auto z = run (0.5, false);
    Audio mid (2, (int) pieces.size() * pieces[0].getNumSamples()); int at = 0; for (auto& q : pieces) { for (int c = 0; c < 2; ++c) mid.copyFrom (c, at, q, c, 0, q.getNumSamples()); at += q.getNumSamples(); }
    Audio all (2, a.getNumSamples() + mid.getNumSamples() + z.getNumSamples()); for (int c = 0; c < 2; ++c) { all.copyFrom (c, 0, a, c, 0, a.getNumSamples()); all.copyFrom (c, a.getNumSamples(), mid, c, 0, mid.getNumSamples()); all.copyFrom (c, a.getNumSamples() + mid.getNumSamples(), z, c, 0, z.getNumSamples()); }
    if (save != nullptr) Cabinet::writeWav (juce::File (save), all, r.rate);
    Event e; const auto h = treble (all, r.rate); const size_t one = (size_t) (a.getNumSamples() / (r.rate * 0.01)), two = (size_t) ((a.getNumSamples() + mid.getNumSamples()) / (r.rate * 0.01)); float calm = 0, top = 0; for (size_t i = 5; i < h.size(); ++i) { if (i < one || i > two + 3) calm = std::max (calm, h[i]); else if (h[i] > top) { top = h[i]; e.clickAt = (double) (i - one) * 0.01; } }
    e.before = a.getMagnitude (a.getNumSamples() / 2, a.getNumSamples() / 2); e.after = z.getMagnitude (z.getNumSamples() / 2, z.getNumSamples() / 2); const double loud = std::max ({ e.before, e.after, 1e-6 }); e.click = top > calm * 1.2f ? dB (top - calm) - dB (loud) : -180; e.bang = dB (mid.getMagnitude (0, mid.getNumSamples()) / loud);
    const int w = (int) (r.rate * 0.02); int still = 0, most = 0; for (int i = 0; i + w <= mid.getNumSamples(); i += w) { if (mid.getMagnitude (i, w) < 0.03f * std::min (e.before, e.after)) most = std::max (most, ++still); else still = 0; } e.gap = most * 0.02; e.ok = finite (all); return e;
}
static void tell (const juce::String& kind, const juce::String& name, const Event& e) { say (kind, name, e.click, e.clickAt, e.bang, e.gap, dB (e.before), dB (e.after), e.ok); }
static const char* const eventHead[] = { "kind", "what", "click dB (against the note)", "at s", "peak dB against before/after", "gap s", "before dB", "after dB", "finite" };
static void head() { for (auto* h : eventHead) std::cout << h << '\t'; std::cout << std::endl; }

static void paramsJump()
{
    head(); Rig r; r.amp (find (amps(), "Twin Reverb AB763")); r.prepare(); r.settle(); auto& p = *r.p;
    ui ([&] { p.addEqBand (EqBand::peak, 800, 6); p.set ("delayFeedback", 50); p.set ("roomon", 1); p.set ("micBon", 1); }); juce::Thread::sleep (200); r.settle(); r.prepare(); r.settle();
    const auto clean = [&] { r.play (std::vector<float> (24000)); }; clean(); tell ("nothing", "nothing", during (r, [] {}));
    for (auto* q : p.getParameters()) if (auto* x = dynamic_cast<juce::RangedAudioParameter*> (q))
    {
        const auto id = x->paramID; if (auto* k = dynamic_cast<KnobParameter*> (x); k != nullptr && k->getLabelOnly().isEmpty()) continue; if (id.startsWith ("eq") && id.length() > 3 && juce::CharacterFunctions::isDigit (id[2]) && id[2] != '1') continue; if (id.startsWith ("eq10") || id.startsWith ("pedal") || ! mine (id)) continue;
        const float was = x->getValue(); const bool delay = id.startsWith ("delay") && id != "delay", verb = id.startsWith ("reverb") && id != "reverb", ears = id.startsWith ("you"), fb = id.startsWith ("ampFeedback") && id != "ampFeedback", gtr = id.startsWith ("guitar") && id != "guitar";
        ui ([&] { if (delay) p.set ("delay", 1); if (verb) p.set ("reverb", 1); if (ears) p.set ("inRoom", 1); if (fb) p.set ("ampFeedback", 1); if (gtr) p.set ("guitar", 1); }); if (delay || verb || ears || fb || gtr) { juce::Thread::sleep (100); r.settle(); r.play (std::vector<float> (24000)); }
        for (float to : { 0.0f, 1.0f, was }) if (std::abs (x->getValue() - to) > 1e-4f) { const auto from = x->getCurrentValueAsText(); const auto e = during (r, [&] { x->setValueNotifyingHost (to); }); tell (id, from + " to " + x->getCurrentValueAsText(), e); }
        ui ([&] { x->setValueNotifyingHost (was); p.set ("delay", 0); p.set ("reverb", 0); p.set ("inRoom", 0); p.set ("ampFeedback", 0); p.set ("guitar", 0); }); juce::Thread::sleep (60); r.settle(); clean();
    }
}
static void switches()
{
    head(); Rig r; auto& p = *r.p; auto& all = amps(); r.prepare(); r.settle();
    for (size_t i = 0; i < all.size(); ++i) if (mine (all[i].name)) { r.amp (find (all, "Twin Reverb AB763")); r.settle(); r.play (std::vector<float> (24000)); tell ("amp", "Twin to " + all[i].name, during (r, [&] { p.amp().setSchematic (all[i].amp, CircuitSlot::newAmp); })); tell ("amp", all[i].name + " to Twin", during (r, [&] { p.amp().setSchematic (find (all, "Twin Reverb AB763"), CircuitSlot::newAmp); })); }
    for (auto& q : SolderProcessor::factoryPedals()) if (mine (q.name)) { r.amp (find (all, "Twin Reverb AB763")); r.settle(); r.play (std::vector<float> (24000)); tell ("pedal", q.name + " added", during (r, [&] { p.pedal (0).setSchematic (q.amp, CircuitSlot::newAmp); })); tell ("pedal", q.name + " off", during (r, [&] { p.pedalOn[0]->setValueNotifyingHost (0); })); tell ("pedal", q.name + " on", during (r, [&] { p.pedalOn[0]->setValueNotifyingHost (1); })); for (auto* k : p.pedal (0).knobs) if (k->getLabelOnly().isNotEmpty()) for (float v : { 0.0f, 1.0f }) tell ("pedal knob", q.name + ": " + k->getLabelOnly() + " to " + juce::String (v * 10), during (r, [&] { k->setValueNotifyingHost (v); }, 0.3)); tell ("pedal", q.name + " removed", during (r, [&] { p.pedal (0).clear(); })); }
    for (auto& f : all) if (mine (f.name)) { r.amp (f.amp); r.settle(); r.play (std::vector<float> (24000)); for (auto* k : p.knobParams) if (k->getLabelOnly().isNotEmpty()) { const float was = k->get(); for (float v : { 0.0f, 1.0f, was }) if (std::abs (k->get() - v) > 0.01f) tell ("amp knob", f.name + ": " + k->getLabelOnly() + " to " + juce::String (v * 10, 1), during (r, [&] { k->setValueNotifyingHost (v); }, 0.25)); } }
    for (auto& f : all) if (mine (f.name)) { r.amp (f.amp); r.settle(); r.play (std::vector<float> (24000)); for (int m : { 1, 2, 3 }) tell ("quality", f.name + " to " + QualityMode::names()[m], during (r, [&] { p.setQualityMode (m); }, 0.3)); }
    r.amp (find (all, "Twin Reverb AB763")); r.settle();
    for (auto& q : cabinetPresets()) if (mine (q.name)) tell ("cabinet", q.name, during (r, [&] { p.setCabinet (q.spec); }));
    if (mine ("tuner")) for (int k = 0; k < 2; ++k) tell ("tuner", k ? "off" : "on", during (r, [&] { p.tuner.on = k == 0; }));
    const auto& g = RigLibrary::readyMade(); for (size_t i = 0; i < g.size(); ++i) if (mine (g[i].name)) tell ("rig", g[i].name, during (r, [&] { p.loadRig (g[i]); }, 1.2));
}
/** Two amps by name, "from>to", or an amp and two quality modes, "amp>q12": saves the change as a WAV file. */
static void one()
{
    head(); Rig r; r.prepare(); r.settle(); const auto from = filter.upToFirstOccurrenceOf (">", false, false), to = filter.fromFirstOccurrenceOf (">", false, false); r.amp (find (amps(), from)); r.settle(); if (to.startsWith ("q")) { ui ([&] { r.p->setQualityMode (to.substring (1, 2).getIntValue()); }); r.settle(); } r.play (std::vector<float> (24000)); tell ("change", filter, during (r, [&] { if (to.startsWith ("q")) r.p->setQualityMode (to.substring (2, 3).getIntValue()); else r.p->amp().setSchematic (find (amps(), to), CircuitSlot::newAmp); }, 0.7, 0.3f, "/tmp/change.wav"));
}
static void load()
{
    say ("amp", "quality", "block", "average %", "99.9 % of blocks", "slowest %", "over 75 %", "blocks", "average % in silence after");
    for (auto& a : amps()) if (mine (a.name)) for (int m : { (int) QualityMode::best, (int) QualityMode::eco, 4 })          // 4: Best with 4x oversampling
    {
        Rig r (m == 4 ? (int) QualityMode::best : m); if (m == 4) ui ([&] { r.p->set ("quality", 2); }); r.amp (a.amp); r.prepare (48000, 128); r.settle(); const auto x = riff (48000, 0.06, 6, 1.4f); Audio b (2, 128); std::vector<double> t; auto run = [&] (const float* d) { b.clear(); if (d != nullptr) b.copyFrom (0, 0, d, 128); const auto t0 = juce::Time::getHighResolutionTicks(); r.p->processBlock (b, r.midi); return juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0) / (128.0 / 48000) * 100; };
        for (int i = 0; i < 100; ++i) run (nullptr); for (size_t i = 0; i + 128 <= x.size(); i += 128) t.push_back (run (x.data() + i)); double s = 0, q = 0; for (double v : t) s += v; for (int i = 0; i < 1500; ++i) { const double v = run (nullptr); if (i >= 1000) q += v / 500; } const auto over = std::count_if (t.begin(), t.end(), [] (double v) { return v > 75; }); const double n = (double) t.size(); std::sort (t.begin(), t.end()); say (a.name, m == 4 ? juce::String ("Best, 4x") : juce::String (QualityMode::names()[m]), 128, s / n, t[(size_t) (n * 0.999)], t.back(), over, (int) n, q);
    }
}

// --- One circuit by itself, without the rest of the chain -------------------------------------------------------
/** An amp, a pedal or studio gear, fed straight and heard straight. Input in volts, output in volts for pedals and gear and in full scale for amps. */
struct Alone
{
    std::unique_ptr<AmpEngine> e; double rate; Schematic s; std::vector<KnobParameter*> none; std::vector<Runner::Slot> slots;
    Alone (const Schematic& q, double fs, SimQuality quality) : rate (fs), s (q)
    {
        ui ([&] { e = std::make_unique<AmpEngine>(); if (q.rack) quality = { SimQuality::hostRate, false, 0, false }; e->setSchematic (q); e->onNewRunner = [this] (Runner& r) { if (slots.empty()) { slots = r.slots; for (size_t i = 0; i < slots.size(); ++i) e->knobs[i] = slots[i].def; } }; e->prepare (fs, 256, quality); });
        for (int i = 0; i < 4000; ++i) { bool busy = false; ui ([&] { e->finishNow(); busy = e->isBuilding(); }); if (! busy) break; juce::Thread::sleep (5); } play (std::vector<float> ((size_t) fs / 4));
    }
    ~Alone() { ui ([this] { e = nullptr; }); }
    void knobs (float v) { for (size_t i = 0; i < slots.size(); ++i) e->knobs[i] = v; }
    void asDrawn() { for (size_t i = 0; i < slots.size(); ++i) e->knobs[i] = slots[i].def; }
    int failures() const { const auto* r = e->live(); return r ? r->failures.load() : -1; }
    Audio play (const std::vector<float>& in, const std::vector<float>* inRight = nullptr)
    {
        Audio out (2, (int) in.size()); for (size_t at = 0; at < in.size(); at += 256) { const int n = (int) std::min<size_t> (256, in.size() - at); e->process (in.data() + at, out.getWritePointer (0, (int) at), n, 1.0, out.getWritePointer (1, (int) at), s.rack ? (inRight ? inRight->data() : in.data()) + at : nullptr); }
        const auto* r = e->live(); if (r != nullptr && (s.pedal || s.rack)) out.applyGain (r->outputVolts() * (s.rack ? r->outputGain() : 1.0f)); return out;
    }
};
static std::vector<std::pair<juce::String, const Schematic*>> everything() { std::vector<std::pair<juce::String, const Schematic*>> v; for (auto& f : amps()) v.push_back ({ "amp: " + f.name, &f.amp }); for (auto& f : SolderProcessor::factoryPedals()) v.push_back ({ "pedal: " + f.name, &f.amp }); for (auto& f : SolderProcessor::factoryRack()) v.push_back ({ "rack: " + f.name, &f.amp }); return v; }

/** Aliasing: what a single high note makes that isn't one of its overtones. Overtones too high for the sample rate come back as tones that don't belong to the note. */
static void alias()
{
    say ("circuit", "note Hz", "volts", "simulated at", "overtones dB", "aliases below 5k dB", "aliases below 15k dB", "strongest dB", "at Hz", "noise and hum dB");
    constexpr int order = 16, N = 1 << order; static juce::dsp::FFT fft (order);
    for (auto& [name, s] : everything()) if (mine (name))
    {
        struct Q { const char* n; double fs; SimQuality q; }; std::vector<Q> all { { "48k", 48000, {} } }; if (! s->rack) { all.push_back ({ "48k Eco", 48000, { 0, false, 1, false } }); all.push_back ({ "48k 4x", 48000, { 2, false, 0, false } }); all.push_back ({ "48k 8x", 48000, { 3, false, 0, false } }); } else all.push_back ({ "96k", 96000, {} });
        for (auto& q : all)
        {
            Alone a (*s, q.fs, q.q);
            for (double about : { 660.0, 1245.0 }) for (float v : s->rack ? std::initializer_list<float> { 1.1f, 4.4f } : std::initializer_list<float> { 0.5f })
            {
                int bin = (int) std::round (about * N / q.fs); if (bin % 2 == 0) ++bin; const double hz = bin * q.fs / N; std::vector<float> x ((size_t) (N + q.fs)); for (size_t i = 0; i < x.size(); ++i) x[i] = v * (float) std::sin (juce::MathConstants<double>::twoPi * hz * (double) i / q.fs);
                const auto b = a.play (x); std::vector<float> f (2 * N); for (int i = 0; i < N; ++i) { const double t = juce::MathConstants<double>::twoPi * i / N; f[(size_t) i] = b.getSample (0, b.getNumSamples() - N + i) * (float) (0.35875 - 0.48829 * std::cos (t) + 0.14128 * std::cos (2 * t) - 0.01168 * std::cos (3 * t)); } fft.performFrequencyOnlyForwardTransform (f.data());
                auto line = [&] (int k) { double e = 0; for (int j = -3; j <= 3; ++j) if (k + j > 0 && k + j < N / 2) e += std::pow (f[(size_t) (k + j)], 2); return e; }; std::vector<char> taken ((size_t) N / 2); double own = 0; const int lowest = (int) (40 * N / q.fs); for (int k = bin; k < N / 2; k += bin) { own += line (k); for (int j = -4; j <= 4; ++j) if (k + j < N / 2) taken[(size_t) (k + j)] = 1; }
                double low = 0, mid = 0, top = 0; int where = 0; for (int h = N / 2 / bin + 1; h < 400; ++h) { int k = (int) ((juce::int64) h * bin % N); if (k > N / 2) k = N - k; if (k < lowest || k >= N / 2 - 4 || taken[(size_t) k]) continue; for (int j = -4; j <= 4; ++j) taken[(size_t) (k + j)] = 2; const double e = line (k), rest = 0.5 * (line (k - 10) + line (k + 10)), net = std::max (0.0, e - rest), at = k * q.fs / N; if (at < 5000) low += net; if (at < 15000) { mid += net; if (net > top) { top = net; where = (int) at; } } }
                double other = 0; for (int k = lowest; k < (int) (15000 * N / q.fs); ++k) if (! taken[(size_t) k]) other += std::pow (f[(size_t) k], 2); auto rel = [&] (double e) { return 10 * std::log10 (e / own + 1e-16); }; say (name, hz, v, q.n, 10 * std::log10 (own / std::max (1e-30, line (bin))), rel (low), rel (mid), rel (top), where, rel (other));
            }
        }
    }
}
/** The studio gear by itself: level, noise, response, both channels, everything up and down, every rate. */
static void gear()
{
    say ("gear", "rate", "case", "in LUFS", "out LUFS", "peak dBFS", "R-L dB", "DC dBFS", "silence dBFS", "40 Hz", "100", "3k", "10k", "15k", "failed", "finite");
    const float volts = SolderProcessor::rackVolts;
    for (auto& f : SolderProcessor::factoryRack()) if (mine (f.name)) for (double fs : { 48000.0, 44100.0, 96000.0, 192000.0 })
    {
        Alone a (f.amp, fs, {}); auto x = riff (fs, 0.06, 4, 0.5f * SolderProcessor::inputVolts); for (auto& v : x) v *= volts; Audio dry (2, (int) x.size()); for (int c = 0; c < 2; ++c) for (size_t i = 0; i < x.size(); ++i) dry.setSample (c, (int) i, x[i] / volts); const double was = lufs (dry, fs);
        for (int k = 0; k < (fs == 48000 ? 3 : 1); ++k)
        {
            if (k) a.knobs (k == 1 ? 1.0f : 0.0f); a.play (std::vector<float> ((size_t) fs)); auto b = a.play (x); b.applyGain (1 / volts); auto q = a.play (std::vector<float> ((size_t) fs * 4)); q.applyGain (1 / volts); std::array<double, 6> r {}; int i = 0;
            if (k == 0) for (double hz : { 1000.0, 40.0, 100.0, 3000.0, 10000.0, 15000.0 }) { std::vector<float> t ((size_t) (fs * 0.6)); for (size_t j = 0; j < t.size(); ++j) t[j] = 0.03f * (float) std::sin (juce::MathConstants<double>::twoPi * hz * (double) j / fs); r[(size_t) i++] = dB (rms (a.play (t), 0.4, fs)); }
            say (f.name, (int) fs, k == 0 ? "as opened" : k == 1 ? "all 10" : "all 0", was, lufs (b, fs), dB (peak (b)), dB (b.getRMSLevel (1, 0, b.getNumSamples())) - dB (b.getRMSLevel (0, 0, b.getNumSamples())), dB (std::abs (mean (b, 0))), dB (rms (q, 3, fs)), r[1] - r[0], r[2] - r[0], r[3] - r[0], r[4] - r[0], r[5] - r[0], a.failures(), finite (b) && finite (q));
        }
    }
}
/** The rack while playing: units in, out, on, off, moved, knobs turned. */
static void rackSwitches()
{
    head(); Rig r; auto& p = *r.p; r.amp (find (amps(), "Twin Reverb AB763")); r.prepare(); r.settle(); r.play (std::vector<float> (24000));
    for (int fx = 0; fx < SolderProcessor::numOwn; ++fx) if (const juce::String n = SolderProcessor::effectTitles[fx]; mine (n))
    {
        ui ([&] { if (p.inRack (fx)) p.takeFromRack (fx); }); r.settle(); r.play (std::vector<float> (48000)); tell ("rack", n + " added", during (r, [&] { p.addToRack (fx, 0); })); tell ("rack", n + " off", during (r, [&] { p.set (SolderProcessor::effectNames[fx], 0); })); tell ("rack", n + " on", during (r, [&] { p.set (SolderProcessor::effectNames[fx], 1); })); tell ("rack", n + " moved", during (r, [&] { p.moveInRack (fx, (int) p.rack().size() - 1); }));
        if (const int k = SolderProcessor::slotOf (fx); k >= 0) { for (auto& u : SolderProcessor::factoryUnits (fx)) { tell ("rack", n + " to " + u.name, during (r, [&] { p.gear (fx).setSchematic (u.amp, CircuitSlot::newAmp); })); for (auto* q : p.gear (fx).knobs) if (q->getLabelOnly().isNotEmpty()) { const float was = q->get(); for (float v : { 0.0f, 1.0f, was }) if (std::abs (q->get() - v) > 0.01f) tell ("rack knob", u.name + ": " + q->getLabelOnly() + " to " + juce::String (v * 10, 1), during (r, [&] { q->setValueNotifyingHost (v); }, 0.3)); } } }
        tell ("rack", n + " taken out", during (r, [&] { p.takeFromRack (fx); }));
    }
}
/** Each ready-made rig played for a while with the whole studio rack in: does anything drift, build up or fail? */
static void longPlay()
{
    say ("rig", "from s", "LUFS", "peak dB", "R-L dB", "DC dB", "failed", "finite");
    for (auto& q : RigLibrary::readyMade()) if (mine (q.name))
    {
        Rig r; ui ([&] { r.p->loadRig (q); for (int fx = 0; fx < SolderProcessor::numOwn; ++fx) if (! r.p->inRack (fx)) r.p->addToRack (fx, 0); else r.p->set (SolderProcessor::effectNames[fx], 1); }); r.prepare(); r.settle(); const auto x = riff (48000, 0, 15, 0.8f);
        for (int i = 0; i < 4; ++i) { const auto b = r.play (x); say (q.name, i * 15, lufs (b, 48000), dB (peak (b)), dB (b.getRMSLevel (1, 0, b.getNumSamples())) - dB (b.getRMSLevel (0, 0, b.getNumSamples())), dB (std::abs (mean (b, 0))), failures (r), finite (b)); } const auto s = r.play (std::vector<float> (48000 * 12)); say (q.name, "silence", lufs (s, 48000, 11), dB (peak (s, 11)), 0, 0, failures (r), finite (s));
    }
}

int main (int argc, char** argv)
{
    const auto settings = juce::File::createTempFile (".settings"); QualityMode::file() = settings; juce::ScopedJuceInitialiser_GUI gui; const juce::String what (argc > 1 ? argv[1] : ""); if (argc > 2) { part = juce::String (argv[2]).getIntValue(); parts = juce::jmax (1, juce::String (argv[2]).fromFirstOccurrenceOf ("/", false, false).getIntValue()); } if (argc > 3) filter = argv[3];
    struct T { const char* n; void (*f)(); }; const T all[] = { { "levels", levels }, { "knobs", knobs }, { "steady", steady }, { "pedals", pedals }, { "rigs", rigs }, { "silence", silence }, { "instability", instability }, { "rates", rates }, { "blocks", blocks }, { "quality", quality }, { "params", paramsJump }, { "switches", switches }, { "one", one }, { "load", load }, { "alias", alias }, { "gear", gear }, { "rack", rackSwitches }, { "long", longPlay } };
    void (*f)() = nullptr; for (auto& t : all) if (what == t.n) f = t.f; if (f == nullptr) { std::cout << "levels, knobs, steady, pedals, rigs, rates, blocks, quality, params, switches, load, alias, gear, rack or long" << std::endl; return 1; }
    std::thread t ([&] { f(); juce::MessageManager::getInstance()->stopDispatchLoop(); }); juce::MessageManager::getInstance()->runDispatchLoop(); t.join(); settings.deleteFile(); return 0;
}
