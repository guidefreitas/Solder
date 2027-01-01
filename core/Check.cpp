#include "Check.h"
#include "Circuit.h"
#include "Units.h"
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <set>

namespace solder {

namespace {
constexpr double pi = 3.14159265358979323846;
double dB (double x) { return 20 * std::log10 (std::max (x, 1e-9)); }
std::string say (const char* f, ...) { char b[900]; va_list a; va_start (a, f); std::vsnprintf (b, sizeof b, f, a); va_end (a); const auto* l = std::localeconv(); if (l != nullptr && l->decimal_point != nullptr && *l->decimal_point != '.' && *l->decimal_point != 0) for (char* c = b + 1; c[0] != 0 && c[1] != 0; ++c) if (*c == *l->decimal_point && std::isdigit ((unsigned char) c[-1]) && std::isdigit ((unsigned char) c[1])) *c = '.'; return b; }
std::string volts (double v) { return std::abs (v) >= 100 ? say ("%.0f V", v) : std::abs (v) >= 10 ? say ("%.1f V", v) : say ("%.2f V", v); }

/** The strength of one frequency in a stretch of sound, as an amplitude. */
double tone (const std::vector<double>& x, size_t from, size_t n, double hz, double rate)
{
    double re = 0, im = 0; const double w = 2 * pi * hz / rate; for (size_t i = 0; i < n; ++i) { const double v = x[from + i] * (1 - std::cos (2 * pi * (double) i / (double) n)); re += v * std::cos (w * (double) i); im += v * std::sin (w * (double) i); } return std::hypot (re, im) * 2 / (double) n;
}
double mean (const std::vector<double>& x, size_t from = 0) { double s = 0; for (size_t i = from; i < x.size(); ++i) s += x[i]; return x.size() > from ? s / (double) (x.size() - from) : 0; }
double rms (const std::vector<double>& x, size_t from = 0) { const double m = mean (x, from); double s = 0; for (size_t i = from; i < x.size(); ++i) s += (x[i] - m) * (x[i] - m); return x.size() > from ? std::sqrt (s / (double) (x.size() - from)) : 0; }

/** Three strummed notes with overtones, peak 1. */
std::vector<double> strum (double rate)
{
    std::vector<double> x ((size_t) (1.5 * rate)); double top = 0; const double notes[] = { 110, 164.8, 220 };
    for (size_t i = 0; i < x.size(); ++i) for (int n = 0; n < 3; ++n) { const double t = (double) i / rate - 0.03 * n - 0.01; if (t < 0) continue; for (int k = 1; k < 16; ++k) x[i] += std::sin (2 * pi * notes[n] * k * t + k) * std::exp (-t * (1 + 0.5 * k)) / k * (1 - std::exp (-t * 2000)); }
    for (double v : x) top = std::max (top, std::abs (v)); for (double& v : x) v /= top; return x;
}
/** Roughly how loud it is, dB: what a guitar speaker lets through (speaker), as the ear hears it. */
double loudness (const std::vector<double>& x, double rate, bool speaker)
{
    struct Filter { double b0, b1, b2, a1, a2, z1 = 0, z2 = 0; double operator() (double v) { const double y = b0 * v + z1; z1 = b1 * v - a1 * y + z2; z2 = b2 * v - a2 * y; return y; } };
    auto pass = [&] (double hz, double q, bool high) { const double k = std::tan (pi * hz / rate), a = 1 + k / q + k * k; return high ? Filter { 1 / a, -2 / a, 1 / a, 2 * (k * k - 1) / a, (1 - k / q + k * k) / a } : Filter { k * k / a, 2 * k * k / a, k * k / a, 2 * (k * k - 1) / a, (1 - k / q + k * k) / a }; };
    auto shelf = [&] { const double k = std::tan (pi * 1682 / rate), v = 1.5849, r = 0.7072, a = 1 + k / r + k * k, w = std::sqrt (v); return Filter { (v + w * k / r + k * k) / a, 2 * (k * k - v) / a, (v - w * k / r + k * k) / a, 2 * (k * k - 1) / a, (1 - k / r + k * k) / a }; };
    Filter f[] = { pass (38, 0.5, true), shelf(), pass (speaker ? 85 : 20, 0.9, true), pass (speaker ? 4500 : 20000, 0.8, false), pass (speaker ? 5000 : 20000, 0.8, false) };
    double e = 0; for (double v : x) { for (auto& q : f) v = q (v); e += v * v; } return 10 * std::log10 (e / (double) x.size() + 1e-14);
}

struct Player
{
    Circuit& c; double rate; const std::atomic<bool>* stop; Circuit::Snapshot rest, now; double load = 0; bool finite = true;
    bool stopped() const { return stop != nullptr && stop->load(); }
    std::vector<double> play (const std::vector<double>& in, double gain = 1, std::vector<double>* nodes = nullptr)
    {
        std::vector<double> y (in.size()); if (stopped()) return y; std::vector<double> v ((size_t) c.numNodes()); int n = 0; if (nodes) nodes->assign (v.size(), 0.0); c.applyControls();
        const auto t = std::chrono::steady_clock::now();
        for (size_t i = 0; i < in.size(); ++i) { const double out = c.process (in[i] * gain); if (! std::isfinite (out)) { finite = false; y[i] = 0; } else y[i] = out; if (nodes && i % 16 == 0) { c.nodeVoltages (v.data()); for (size_t k = 0; k < v.size(); ++k) (*nodes)[k] += v[k]; ++n; } if (i % 4096 == 0 && stopped()) return y; }
        if (nodes) for (auto& k : *nodes) k /= std::max (1, n); else if ((double) in.size() > 0.3 * rate) { const double l = std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count() * rate / (double) in.size(); load = load > 0 ? std::min (load, l) : l; }      // the quickest stretch: another program may have been busy during the others
        return y;
    }
    std::vector<double> silence (double s) { return std::vector<double> ((size_t) (s * rate)); }
    void back() { c.load (rest); }
};
}

CircuitCheck check (const Schematic& drawn, const std::atomic<bool>* stop)
{
    CircuitCheck r; Schematic s = drawn; const bool amp = ! s.pedal && ! s.rack; auto problem = [&] (const std::string& t) { r.problems.push_back (t); }; auto remark = [&] (const std::string& t) { r.remarks.push_back (t); };
    auto line = [&] (const std::string& t) { r.report += t + "\n"; };

    // What the app needs of any circuit
    int ins = 0, outs = 0, controls = 0; std::map<std::string, int> names; double fullScale = 25;
    for (auto& p : s.parts)
    {
        if (p.type == PartType::Input) ++ins;
        if (p.type == PartType::Output) { if (p.get ("side") == "main") { ++outs; parseValue (p.get ("fs"), fullScale); } else if (! amp) problem ("Only an amp can have a second OUT for the right speaker."); if (amp) p.params.erase ("level"); }
        if (isPanelControl (p.type)) { const auto k = p.get ("knob"); if (k.empty()) { if (p.type != PartType::Pot) remark ("Switch " + p.name + " has no panel name (knob), so nobody can move it."); continue; } const bool same = names[k]++ > 0; if (! same) ++controls; }
    }
    if (ins != 1) problem (say ("There must be exactly one IN part, and there are %d.", ins));
    if (outs != 1) problem (say ("There must be exactly one OUT part, and there are %d.", outs));
    const int most = amp ? ampControls : s.pedal ? pedalControls : rackControls; if (controls > most) problem (say ("It has %d knobs and switches, and the panel of %s takes %d. Turn some pots into fixed resistors.", controls, amp ? "an amp" : s.pedal ? "a pedal" : "studio gear", most));
    std::vector<Diagnostic> dg; auto circuit = Circuit::build (s, dg);
    for (auto& d : dg) (d.error ? r.problems : r.remarks).push_back ((d.part.empty() ? "" : d.part + ": ") + d.message);
    if (circuit == nullptr) { if (r.problems.empty()) problem ("The circuit can't be simulated."); return r; } if (ins != 1 || outs != 1) return r;
    auto& c = *circuit; const double rate = s.rack ? 48000 : 96000; c.alignWith (c); c.prepare (rate); c.warmUp(); Player p { c, rate, stop, c.snapshot(), c.snapshot() }; r.played = true;
    if (p.stopped()) return r; if (c.failedSamples() > 0) remark ("The simulation has trouble finding a resting state.");

    // At rest
    std::vector<double> node; const auto idle = p.play (p.silence (0.3), 1, &node); c.save (p.rest); std::vector<TubeReading> tubes; c.tubeReadings (tubes); const double atRest = mean (idle), noise = rms (idle, idle.size() / 3);
    if (! p.finite) { problem ("The simulation breaks down: voltages grow without limit. Look for feedback with the wrong sign, or nets without any path to ground."); return r; }
    const double in = s.rack ? 0.87 : 0.1, hot = s.rack ? 4.35 : 0.8; const char* unit = s.rack ? "0.87 V (-20 dBFS)" : "0.1 V";

    line ("DC voltages to ground at rest (average):");
    const auto& nets = c.netlist();
    for (size_t i = 0; i < s.parts.size(); ++i)
    {
        const auto& q = s.parts[i]; const auto& d = partDef (q.type); const bool active = (q.type >= PartType::Triode && q.type <= PartType::OpAmp && q.type != PartType::Diode) || q.type == PartType::VCA || q.type == PartType::BucketBrigade || q.type == PartType::Optocoupler || q.type == PartType::Tape || q.type == PartType::LightCell; if (! active) continue;
        std::string t = "  " + q.name + " (" + (q.get ("model").empty() ? d.id : q.get ("model").c_str()) + ")"; std::vector<double> v; for (size_t k = 0; k < d.pins.size(); ++k) { v.push_back (node[(size_t) nets.pinNet[i][k]]); t += std::string (k ? ", " : ": ") + d.pins[k].name + " " + volts (v.back()); } line (t);
        if (q.type == PartType::Triode || q.type == PartType::Pentode)
        {
            const double across = v[0] - v[2], bias = v[1] - v[2];
            if (across < 8) problem (q.name + " has no voltage across it (" + volts (across) + " from cathode to plate), so it can't work.");
            else if (bias > 0.6) problem (q.name + "'s grid sits " + volts (bias) + " above its cathode. A tube's grid must be below its cathode at rest.");
        }
        if (q.type == PartType::OpAmp && q.get ("limits") != "never reached") { double hi = 9, lo = 0; parseValue (q.get ("vcc"), hi); parseValue (q.get ("vee"), lo); if (v[2] > hi - (hi - lo) * 0.12 || v[2] < lo + (hi - lo) * 0.12) remark (q.name + "'s output rests at " + volts (v[2]) + ", near a supply rail (" + volts (lo) + " and " + volts (hi) + "). Right for a comparator or an oscillator, wrong for an amplifier."); }
        if (q.type == PartType::BJT && std::abs (v[0] - v[2]) < 0.15 && v[1] - v[2] > 0.3) remark (q.name + " is saturated at rest: only " + volts (v[0] - v[2]) + " from emitter to collector.");
    }
    for (auto& t : tubes) if (t.maxDissipation > 0)
    {
        if (t.dissipation > t.maxDissipation * 0.4 || t.maxDissipation > 5) line (say ("  %s dissipates %.1f W of the %.1f W it may, plate current %.1f mA", t.part.c_str(), t.dissipation, t.maxDissipation, t.plateAmps * 1000));
        if (t.dissipation > t.maxDissipation * 1.6) problem (say ("%s dissipates %.1f W and may only do %.1f W: it would glow red. Use more bias or less voltage.", t.part.c_str(), t.dissipation, t.maxDissipation));
        else if (t.dissipation > t.maxDissipation * 1.15) remark (say ("%s dissipates %.1f W, above its rating of %.1f W.", t.part.c_str(), t.dissipation, t.maxDissipation));
        if (t.maxDissipation > 5 && t.plateAmps < 0.001) remark (say ("%s draws almost no current at rest (%.2f mA).", t.part.c_str(), t.plateAmps * 1000));
    }
    std::set<std::string> told; std::string supplies; for (size_t n = 1; n < nets.netNames.size(); ++n) { const auto& q = nets.netNames[n]; bool own = q.size() > 1 && q[0] == 'n'; for (size_t k = 1; k < q.size() && own; ++k) own = std::isdigit ((unsigned char) q[k]) != 0; if (! own && told.insert (q).second && told.size() < 30) supplies += (supplies.empty() ? "  nets: " : ", ") + q + " " + volts (node[n]); } if (! supplies.empty()) line (supplies);

    // How it amplifies
    const size_t settle = (size_t) (0.15 * rate), measure = (size_t) (0.25 * rate); std::vector<double> sine (settle + measure); for (size_t i = 0; i < sine.size(); ++i) sine[i] = std::sin (2 * pi * 220 * (double) i / rate);
    double normal = 0, loud = 0, softDirt = 0, dirt = 0, loudDirt = 0; const double tries[] = { in / 5, in, hot };
    for (int k = 0; k < 3; ++k)
    {
        p.back(); auto y = p.play (sine, tries[k]); if (p.stopped()) return r; if (! p.finite) { problem (say ("The simulation breaks down when %.2g V goes in.", tries[k])); return r; }
        const double a = tone (y, settle, measure, 220, rate); double h = 0; std::string over; for (int n = 2; n < 9; ++n) { const double v = tone (y, settle, measure, 220 * n, rate); h += v * v; if (n < 6 && a > 0) over += say ("%s%d: %.1f %%", n > 2 ? ", " : "", n, 100 * v / a); } const double d = a > 1e-9 ? 100 * std::sqrt (h) / a : 0;
        if (k > 0) (k == 1 ? normal : loud) = a; (k == 0 ? softDirt : k == 1 ? dirt : loudDirt) = d;
        line (say ("220 Hz sine, %.3g V peak in: %.3g V out (gain %.1f dB), distortion %.1f %%", tries[k], a, dB (a / tries[k]), d) + (d > 0.05 ? " (harmonics " + over + ")" : ""));
    }
    const double gain = dB (normal / in);
    if (loud < (s.rack ? hot * 0.003 : hot * 0.004)) problem (say ("Hardly any sound comes out: %.2g V for %.2g V in at 220 Hz. Check the signal path from IN to OUT, pin by pin.", loud, hot));
    else if (c.failedSamples() > (long) (0.02 * rate)) problem ("The simulation often finds no solution for this circuit. Look for parts that fight each other, such as two voltage sources or diodes joined without any resistance.");
    line (say ("With no input: %s DC and %.3g V RMS of hum or noise at the output", volts (atRest).c_str(), noise)); if (std::abs (atRest) > (amp ? 1.0 : 0.3)) problem ("The output rests at " + volts (atRest) + ". OUT needs a coupling capacitor in front of it" + (amp ? ", or the transformer's secondary" : ", with a resistor to ground behind it") + ".");
    if (noise > normal * 0.5 && noise > 1e-3 && r.problems.empty()) problem (say ("It makes a sound by itself: %.3g V RMS with no input, against %.3g V for a %s signal. It hums or oscillates.", noise, normal, unit)); else if (noise > normal * 0.05 && noise > 1e-3) remark (say ("It hums, oscillates or leaks its LFO by itself: %.0f dB below a %s signal.", -dB (noise * std::sqrt (2.0) / std::max (normal, 1e-9)), unit));
    if (! r.problems.empty()) { r.load = p.load; return r; }      // the rest only means something for a circuit that plays

    // Frequency response, with all the tones at once and quietly
    static constexpr double hz[] = { 42, 82, 118, 166, 234, 330, 466, 658, 930, 1314, 1858, 2626, 3714, 5252, 7426, 10502 }; constexpr int tones = 16; std::vector<double> many ((size_t) (0.7 * rate)); for (size_t i = 0; i < many.size(); ++i) for (int k = 0; k < tones; ++k) many[i] += std::sin (2 * pi * hz[k] * (double) i / rate + k * k * 0.7) / tones;
    p.back(); const auto wide = p.play (many, in * (s.rack ? 1 : 0.5)); const size_t half = (size_t) (0.5 * rate); double band[tones]; int top = 0; for (int k = 0; k < tones; ++k) { band[k] = dB (tone (wide, wide.size() - half, half, hz[k], rate) * tones / (in * (s.rack ? 1 : 0.5))); if (band[k] > band[top]) top = k; }
    std::string curve = "Frequency response, knobs as drawn (gain in dB): "; for (int k = 0; k < tones; ++k) curve += say ("%s%.0f Hz %.1f", k ? ", " : "", hz[k], band[k]); line (curve);
    int low = top, high = top; while (low > 0 && band[low - 1] > band[top] - 6) --low; while (high < tones - 1 && band[high + 1] > band[top] - 6) ++high;

    // Movement: tremolo, vibrato, chorus
    double wobble = 0, speed = 0, bend = 0;
    for (double seconds : { 1.8, 6.0 })      // the second time only for something that moved too slowly to time
    {
        std::vector<double> held ((size_t) (seconds * rate)); for (size_t i = 0; i < held.size(); ++i) held[i] = std::sin (2 * pi * 400 * (double) i / rate); p.back(); const auto moved = p.play (held, in); if (p.stopped()) break; bend = 0;
        { const size_t w = (size_t) (rate / 100), first = 30; std::vector<double> a, f; double last = 0; for (size_t k = 0; (k + 1) * w <= moved.size(); ++k) { double re = 0, im = 0; for (size_t i = k * w; i < (k + 1) * w; ++i) { re += moved[i] * std::cos (2 * pi * 400 * (double) i / rate); im -= moved[i] * std::sin (2 * pi * 400 * (double) i / rate); } const double ph = std::atan2 (im, re); if (k >= first) { a.push_back (std::hypot (re, im)); f.push_back (std::remainder (ph - last, 2 * pi) / (2 * pi) * 100); } last = ph; }
          const double hi = *std::max_element (a.begin(), a.end()), lo = *std::min_element (a.begin(), a.end()); wobble = std::min (60.0, dB (hi / std::max (lo, hi * 1e-3))); const double mid = (hi + lo) / 2; int cross = 0; size_t one = 0, end = 0; bool up = a[0] > mid; for (size_t i = 1; i < a.size(); ++i) { const bool is = up ? a[i] > mid - (hi - lo) * 0.15 : a[i] > mid + (hi - lo) * 0.15; if (is != up) { up = is; if (up) { if (cross++ == 0) one = i; end = i; } } } if (cross > 2) speed = (cross - 1) * 100.0 / (double) (end - one);
          if (lo > hi * 0.05) { const double fh = *std::max_element (f.begin(), f.end()), fl = *std::min_element (f.begin(), f.end()); bend = 1200 * (fh - fl) / 2 / 400 / std::log (2.0); } }
        if (wobble <= 1 || speed > 0) break;
    }
    const bool moves = wobble > 1 && speed > 0; if (moves) line (say ("A steady tone goes up and down by %.1f dB, about %.1f times a second. So the gains above are those of one moment in that movement.", wobble, speed)); else line ("A steady tone stays steady: no tremolo."); if (bend > 3 && moves) line (say ("Its pitch moves by about %.0f cents each way.", bend));

    // Loudness
    const auto played = strum (rate); p.back(); const double reference = loudness (played, rate, false) + dB (hot); const auto music = p.play (played, hot); double musicPeak = 0; for (double v : music) musicPeak = std::max (musicPeak, std::abs (v)); double louder = 0;
    if (amp) { const double l = loudness (music, rate, true) - dB (fullScale); r.level = std::round (std::clamp (-11.5 - l, -40.0, 12.0) * 10) / 10; line (say ("Loudness: the app sets the level of OUT to %.1f dB so that it's as loud as its other amps (+12 is the most). Strummed hard, %.1f V peak at OUT.", r.level, musicPeak)); }
    else { louder = loudness (music, rate, false) - reference; line (say ("Strummed hard, it is %.1f dB %s than with the %s switched off.", std::abs (louder), louder < 0 ? "quieter" : "louder", s.pedal ? "pedal" : "unit")); if (louder < -8) remark (say ("It's %.0f dB quieter than bypass with its knobs as drawn.", -louder)); if (louder > 14) remark (say ("It's %.0f dB louder than bypass with its knobs as drawn. Set its level knob lower.", louder)); }

    // After a loud note it has to calm down again
    c.save (p.now); const auto quiet = p.play (p.silence (0.6)); const double rest = rms (quiet, quiet.size() * 2 / 3); if (! moves && rest > std::max (normal * 0.15, noise * 4) && rest > 2e-3) remark (say ("After a loud chord something keeps sounding: %.3g V RMS. Perhaps it oscillates once it's woken up.", rest));

    // What each knob does
    std::vector<double> probe ((size_t) (0.4 * rate)); const double spots[] = { 100, 640, 3200 }; for (size_t i = 0; i < probe.size(); ++i) for (int k = 0; k < 3; ++k) probe[i] += std::sin (2 * pi * spots[k] * (double) i / rate + k) / 3; const size_t window = (size_t) (0.2 * rate);
    std::vector<std::string> dead; std::map<std::string, bool> done; if (! c.controls().empty()) line ("What each control does to tones of 100, 640 and 3200 Hz, from fully down to fully up:");
    for (size_t i = 0; i < c.controls().size(); ++i)
    {
        const auto& k = c.controls()[i]; if (k.label.empty() || done[k.label]) continue; done[k.label] = true; if (p.stopped()) return r; std::vector<double> y[2]; double a[2][3], d[2];
        for (int e = 0; e < 2; ++e)
        {
            p.back(); for (size_t j = 0; j < c.controls().size(); ++j) c.setControl ((int) j, c.controls()[j].label == k.label ? (double) e : c.controls()[j].defaultValue); y[e] = p.play (probe, in * 2); for (int q = 0; q < 3; ++q) a[e][q] = tone (y[e], probe.size() - window, window, spots[q], rate);
            double all = 0; for (size_t n = probe.size() - window; n < probe.size(); ++n) all += y[e][n] * y[e][n]; double clean = 0; for (double v : a[e]) clean += v * v / 2; const double total = all / (double) window; d[e] = total > 1e-16 ? 100 * std::sqrt (std::max (0.0, total - clean - std::pow (mean (y[e], probe.size() - window), 2)) / total) : 0;
        }
        double apart = 0, size = 0; for (size_t n = probe.size() / 4; n < probe.size(); ++n) { apart += std::pow (y[1][n] - y[0][n], 2); size = std::max (size, std::max (y[0][n] * y[0][n], y[1][n] * y[1][n])); }
        const double difference = size > 0 ? 10 * std::log10 (apart / (0.75 * (double) probe.size() * size) + 1e-12) : -120;
        line (say ("  %s: %+.1f, %+.1f, %+.1f dB; distortion %.0f to %.0f %%", k.label.c_str(), std::clamp (dB (a[1][0] / std::max (1e-9, a[0][0])), -99.0, 99.0), std::clamp (dB (a[1][1] / std::max (1e-9, a[0][1])), -99.0, 99.0), std::clamp (dB (a[1][2] / std::max (1e-9, a[0][2])), -99.0, 99.0), d[0], d[1])); if (difference < -62) dead.push_back (k.label);
        if (! p.finite) { problem ("The simulation breaks down when \"" + k.label + "\" is turned."); return r; }
    }
    if (! dead.empty()) { std::string t; for (auto& k : dead) t += (t.empty() ? "" : ", ") + k; remark ("Hardly changes anything with the other knobs as drawn: " + t + ". That's right for the knobs of a channel that isn't selected, or of a tremolo that's turned down. Otherwise it's connected wrongly."); }
    for (size_t j = 0; j < c.controls().size(); ++j) c.setControl ((int) j, 1); p.back(); const auto full = p.play (p.silence (0.5)); if (! p.finite) problem ("The simulation breaks down with every knob fully up."); else if (const double howl = rms (full, full.size() / 2); howl > std::max (0.5 * loud, 4 * noise) && howl > 0.02) remark (say ("With every knob fully up it howls by itself (%.2g V RMS).", howl));

    r.load = p.load; const double whole = r.load * (s.rack ? 2 : 1); line (say ("It takes about %.0f %% of one processor core.", whole * 100));
    if (whole > 1.5) problem (say ("It takes %.0f %% of a processor core, so it can't play in real time. Use fewer tubes, transistors, diodes and op-amps, or set limits=\"never reached\" on op-amps that only filter or buffer.", whole * 100)); else if (whole > 0.8) remark (say ("It's heavy: %.0f %% of a processor core.", whole * 100));

    r.facts.push_back (dirt > 12 ? "Distorts heavily, even played softly" : loudDirt > 12 ? say ("Clean when played softly (%.1f %%), distorts when played hard (%.0f %%)", softDirt, loudDirt) : loudDirt > 3 ? say ("Mostly clean, %.0f %% distortion when played hard", loudDirt) : loudDirt < 0.1 ? std::string ("Clean: less than 0.1 % distortion when played hard") : say ("Clean: %.1f %% distortion when played hard", loudDirt));
    if (moves) r.facts.push_back (say ("Moves up and down by %.0f dB, %.1f times a second", wobble, speed));
    r.facts.push_back (low == 0 && high == tones - 1 ? "Even from the lowest to the highest notes" : say ("Strongest from %.0f to %.0f Hz", std::round (hz[low] / 10) * 10, std::round (hz[high] / 100) * 100));
    if (! amp) r.facts.push_back (std::abs (louder) < 1.5 ? "About as loud as bypass" : say ("%.0f dB %s than bypass", std::abs (louder), louder > 0 ? "louder" : "quieter")); else r.facts.push_back (say ("Gain %.0f dB", gain));
    r.facts.push_back (say ("Takes about %.0f %% of one processor core", std::max (1.0, whole * 100)));
    return r;
}

} // namespace solder
