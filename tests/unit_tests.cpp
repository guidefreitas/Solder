// Core checks: parsing, circuit rules, operating points against Fender's published voltages, robustness.
#include "../core/Circuit.h"
#include "../core/Spice.h"
#include "../core/Units.h"
#include "../core/Variation.h"
#include "../app/SignalGenerator.h"
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <random>
using namespace solder;
static int fails = 0, checks = 0;
#define CHECK(c, ...) do { ++checks; if (! (c)) { ++fails; std::printf ("FAIL line %d: ", __LINE__); std::printf (__VA_ARGS__); std::puts (""); } } while (0)
static Schematic loadFrom (const char* dir, const char* f) { std::ifstream i (std::string (dir) + "/" + f); std::stringstream ss; ss << i.rdbuf(); Schematic s; std::string e; const bool ok = Schematic::fromText (ss.str(), s, e); CHECK (ok, "%s: %s", f, e.c_str()); return s; }
static Schematic load (const char* f) { return loadFrom (PRESET_DIR, f); }
static std::map<std::string, double> dc (Circuit& c, double secs = 0.5) { std::vector<double> v ((size_t) c.numNodes()), a (v.size(), 0.0); const int N = (int) (96000 * secs); for (int i = 0; i < N; ++i) { c.process (0); c.nodeVoltages (v.data()); for (size_t k = 0; k < v.size(); ++k) a[k] += v[k] / N; } std::map<std::string, double> m; for (size_t k = 0; k < v.size(); ++k) m[std::to_string (k)] = a[k]; return m; }
int main()
{
    auto P = [] (const char* s) { double v = -1; return parseValue (s, v) ? v : -999; };
    CHECK (std::abs (P ("4k7") - 4700) < 1e-9, "4k7"); CHECK (std::abs (P ("100k") - 1e5) < 1e-6, "100k"); CHECK (std::abs (P ("0.022u") / 22e-9 - 1) < 1e-9, "0.022u"); CHECK (std::abs (P ("250pF") / 250e-12 - 1) < 1e-9, "250pF"); CHECK (P ("1M") == 1e6 && P ("2.2meg") == 2.2e6, "M"); CHECK (std::abs (P ("10m") - 0.01) < 1e-12, "m"); CHECK (std::abs (P ("4.7 k\xce\xa9") - 4700) < 1e-9, "ohm sign"); CHECK (std::abs (P ("22\xc2\xb5") / 22e-6 - 1) < 1e-9, "micro"); CHECK (P ("abc") == -999 && P ("") == -999, "junk"); CHECK (std::abs (P ("2u2") / 2.2e-6 - 1) < 1e-9, "2u2");

    // Signal generator: level, frequency, DC, aliasing, silence when stopped
    for (int w = 0; w < SignalGenerator::numWaves; ++w)
        for (double hz : { 82.4, 440.0, 3001.0 })
        {
            SignalGenerator g; g.prepare (48000); g.wave = w; g.frequency = (float) hz; g.peak = 0.5f; g.running = true;
            std::vector<float> x (48000 * 2); g.process (x.data(), (int) x.size());
            double pk = 0, mean = 0; int up = 0; for (size_t i = 48000; i < x.size(); ++i) { pk = std::max (pk, (double) std::abs (x[i])); mean += x[i] / 48000; up += x[i-1] < 0 && x[i] >= 0; }
            const char* n = SignalGenerator::waveName (w);
            const bool edges = w == SignalGenerator::square || w == SignalGenerator::saw || w == SignalGenerator::pulse;      // band-limiting rings at the edges
            CHECK (pk > (edges ? 0.42 : 0.48) && pk < (edges ? 0.6 : 0.51), "%s %g Hz peaks at %g, wanted 0.5", n, hz, pk);
            if (w != SignalGenerator::noise) CHECK (std::abs (up - hz) <= 1.01, "%s: %d cycles in a second, wanted %g", n, up, hz);
            CHECK (std::abs (mean - (w == SignalGenerator::pulse ? -0.25 : 0)) < 0.01, "%s %g Hz has a mean of %g", n, hz, mean);
            if ((w == SignalGenerator::square || w == SignalGenerator::saw) && hz > 3000)       // energy that isn't at a harmonic is aliasing
            {
                double tot = 0, harm = 0; for (size_t i = 48000; i < x.size(); ++i) tot += x[i] * x[i];
                for (int k = 1; k * hz < 24000; ++k) { double c = 0, q = 0; for (size_t i = 48000; i < x.size(); ++i) { const double p = 6.283185307179586 * k * hz * (double) i / 48000; c += x[i] * std::cos (p); q += x[i] * std::sin (p); } harm += 2 * (c * c + q * q) / 48000; }
                const double db = 10 * std::log10 (std::max (1e-12, 1 - harm / tot)); CHECK (db < -40, "%s aliasing %g dB", n, db); std::printf ("generator %s at %g Hz: aliasing %.0f dB\n", n, hz, db);
            }
            g.running = false; g.process (x.data(), 48000); CHECK (std::abs (x[47999]) < 1e-9, "%s doesn't stop", n);
        }

    // Matched output tubes are solved once per group. Breaking the match by one part in 10^10 forces the full solve: same sound?
    for (auto* f : { "04 Marshall JCM800 2203.solder", "05 Vox AC30 Top Boost.solder", "06 Fender Twin 5F8-A.solder" })
    {
        auto s = load (f), q = s; for (auto& p : q.parts) if (p.name == "R33" && p.get ("value") == "5.6k") p.params["value"] = "5600.0000006"; else if (p.name == "R27" && p.get ("value") == "1.5k") p.params["value"] = "1500.0000002"; else if (p.name == "R28" && p.get ("value") == "470") p.params["value"] = "470.00000005";
        std::vector<Diagnostic> d; auto a = Circuit::build (s, d), b = Circuit::build (q, d); CHECK (a && b && a->numPorts() <= b->numPorts() - 3, "%s: matched tubes weren't grouped", f); if (! a || ! b) continue;
        for (auto* c : { a.get(), b.get() }) { c->prepare (96000); c->warmUp(); }
        double err = 0, ref = 0; for (int i = 0; i < 24000; ++i) { const double x = 0.3 * std::sin (i * 0.0144); const double u = a->process (x), v = b->process (x); err += (u - v) * (u - v); ref += v * v; }
        const double e = std::sqrt (err / ref); std::printf ("%-46s %d ports instead of %d, difference %.1e\n", f, a->numPorts(), b->numPorts(), e); CHECK (e < 1e-4, "%s: grouping changes the sound by %g", f, e);
    }

    // One particular amp: repeatable, inside tolerance, saved with the file, and still playing when everything is loose and old
    {
        auto s = load ("04 Marshall JCM800 2203.solder"); std::vector<Change> ch, ch2; const auto text = s.toText();
        CHECK (applyUnit (s, &ch).toText() == text && ch.empty(), "a unit with no tolerance or wear isn't the drawing");
        s.unit = { 37, 5, 0, true }; const auto a = applyUnit (s, &ch).toText(); CHECK (a == applyUnit (s, &ch2).toText() && a != text, "unit 37 isn't repeatable"); s.unit.number = 38; CHECK (applyUnit (s).toText() != a, "unit 38 is the same as unit 37"); s.unit.number = 37;
        double worst = 0, sum = 0; int nr = 0; for (int u = 1; u <= 200; ++u) { s.unit.number = u; applyUnit (s, &ch); for (auto& c : ch) if (c.what == "Resistance" && c.part[0] == 'R' && c.part[1] != 'V') { worst = std::max (worst, std::abs (c.percent)); sum += c.percent; ++nr; } }
        CHECK (worst > 8 && worst < 13 && std::abs (sum / nr) < 0.3, "resistors at factory tolerance reach %.1f%% with a mean of %.2f%%", worst, sum / nr);
        s.unit = { 12, 6.5, 3, false }; Schematic r; std::string e; CHECK (Schematic::fromText (s.toText(), r, e) && r.unit.number == 12 && r.unit.tolerance == 6.5 && r.unit.wear == 3 && ! r.unit.on, "unit setting isn't saved: %s", e.c_str());
        s.unit = { 37, 0, 10, true }; applyUnit (s, &ch); for (auto& c : ch) if (c.what == "Emission") CHECK (c.percent < -5, "old tube %s gained emission", c.part.c_str());
        s.unit = { 5, 5, 5, true }; const auto only = applyUnit (s, &ch, "V4"); CHECK (ch.size() == 1 && ch[0].part == "V4", "varying one part changed %d", (int) ch.size());
    }
    for (auto* f : { "01 Fender Princeton AA964.solder", "02 Fender Princeton Reverb AA1164.solder", "03 Fender Champ 5F1.solder", "04 Marshall JCM800 2203.solder", "05 Vox AC30 Top Boost.solder", "06 Fender Twin 5F8-A.solder", "07 Marshall 1959 Slash SIR 34-36.solder" })
    {
        const auto s = load (f); const auto ref = testPhrase (s); std::string line;
        for (auto un : { Unit { 1, 5, 0, true }, Unit { 2, 5, 0, true }, Unit { 3, 10, 10, true }, Unit { 4, 0, 10, true } })
        {
            auto q = s; q.unit = un; const auto v = applyUnit (q); std::vector<Diagnostic> d; auto c = Circuit::build (v, d); CHECK (c != nullptr, "%s unit %d doesn't build", f, un.number); if (! c) continue;
            c->prepare (96000); c->warmUp(); double pk = 0; bool fin = true; for (int i = 0; i < 20000; ++i) { const double y = c->process (0.3 * std::sin (i * 0.0144)); fin &= std::isfinite (y); pk = std::max (pk, std::abs (y)); }
            CHECK (fin && pk > 0.1 && c->failedSamples() == 0, "%s unit %d: peak %g, %ld unsolved", f, un.number, pk, c->failedSamples());
            const auto x = compareSound (ref, testPhrase (v)); char b[64]; std::snprintf (b, sizeof b, "  %4.1f%% %+.1f dB", 100 * x.esr, x.levelDb); line += b;
        }
        std::printf ("%-46s vs drawing:%s\n", f, line.c_str());
    }

    const char* files[] = { "01 Fender Princeton AA964.solder", "02 Fender Princeton Reverb AA1164.solder", "03 Fender Champ 5F1.solder", "08 Starter - one gain stage.solder", "04 Marshall JCM800 2203.solder", "05 Vox AC30 Top Boost.solder", "06 Fender Twin 5F8-A.solder", "07 Marshall 1959 Slash SIR 34-36.solder" };
    for (auto* f : files)
    {
        auto s = load (f); Schematic t; std::string e; CHECK (Schematic::fromText (s.toText(), t, e) && t.toText() == s.toText(), "round trip %s", f);
        std::vector<Diagnostic> d; auto c = Circuit::build (s, d); CHECK (c != nullptr, "build %s", f); for (auto& x : d) CHECK (false, "%s %s: %s", f, x.part.c_str(), x.message.c_str()); if (! c) continue;
        c->prepare (96000); c->warmUp(); CHECK (c->failedSamples() == 0, "warm-up failures %s", f);
        // Hot but physical: 6 V peaks, band-limited to 20 kHz, while every control is thrown around. Must solve every sample.
        std::mt19937 r (1); std::uniform_real_distribution<double> u (0, 1);
        auto thrash = [&] (int i) { if (i % 256 == 0) { c->setControl ((int) (u (r) * (double) c->controls().size()), u (r) < 0.2 ? 0 : (u (r) > 0.8 ? 1 : u (r))); c->applyControls(); } };
        double pk = 0, z1 = 0, z2 = 0; bool finite = true;
        for (int i = 0; i < 96000 * 4; ++i) { thrash (i); const double a = (i / 24000) % 2 == 0 ? 6 : 0.1; z1 += 0.73 * (a * (std::sin (i * 0.012) + 0.6 * (2 * u (r) - 1)) - z1); z2 += 0.73 * (z1 - z2); const double y = c->process (z2); finite = finite && std::isfinite (y); pk = std::max (pk, std::abs (y)); }
        CHECK (finite && c->failedSamples() == 0, "%s: %ld unsolved samples with hot input", f, c->failedSamples()); const double hot = pk, hotIt = c->averageIterations();
        // Torture: 20 V white noise at the full internal rate. No real signal looks like this; it must stay bounded and all but solve.
        const long before = c->failedSamples(); pk = 0;
        for (int i = 0; i < 96000 * 4; ++i) { thrash (i); const double y = c->process (20 * (2 * u (r) - 1)); finite = finite && std::isfinite (y); pk = std::max (pk, std::abs (y)); }
        CHECK (finite && pk < 200, "%s torture peak %f", f, pk); CHECK (c->failedSamples() - before < 400, "%s: %ld unsolved torture samples", f, c->failedSamples() - before);
        std::printf ("%-46s hot input: peak %5.1f V, %.2f Newton steps/sample | torture: peak %5.1f V, %ld of 384000 samples unsolved\n", f, hot, hotIt, pk, c->failedSamples() - before);
    }
    {   // The op-amp: closed-loop bandwidth, slew rate and rails follow the datasheet numbers it's given
        auto build = [&] (const char* model, const char* rf, const char* rg)
        {
            const std::string t = std::string ("solder 1\ntitle t\npart IN J1 0 0 r0 rs=1\npart OPAMP U1 5 1 r0 vcc=9 vee=-9 model=") + model + "\npart R RF 5 6 r0 value=" + rf + "\npart R RG 2 8 r1 value=" + rg + "\npart GND GND 2 10 r0\npart OUT OUT1 12 1 r0 fs=1\nwire 2 2 2 6\nwire 2 6 3 6\nwire 7 6 8 6\nwire 8 6 8 1\nwire 8 1 10 1\n";
            Schematic s; std::string e; CHECK (Schematic::fromText (t, s, e), "%s", e.c_str()); std::vector<Diagnostic> d; auto c = Circuit::build (s, d); CHECK (c != nullptr, "op-amp test circuit"); for (auto& x : d) std::printf ("   %s %s\n", x.part.c_str(), x.message.c_str()); return c;
        };
        auto gainAt = [] (Circuit& c, double f, double fs) { const double a = 1e-4; double re = 0, im = 0; const int n = (int) (fs * 0.05); for (int i = 0; i < 2 * n; ++i) { const double w = 6.283185307179586 * f * i / fs, y = c.process (a * std::sin (w)); if (i >= n) { re += y * std::sin (w); im += y * std::cos (w); } } return 2 * std::sqrt (re * re + im * im) / n / a; };
        struct { const char* m; double gbw, slew; } amps[] = { { "LM308", 1.0e6, 0.3e6 }, { "4558", 3.0e6, 1.7e6 } };
        for (auto& a : amps)
        {
            const double fs = 384000; auto c = build (a.m, "99k", "1k"); if (! c) continue; c->prepare (fs); c->warmUp (0.5);
            const double low = gainAt (*c, 200, fs), corner = a.gbw / 100, at = gainAt (*c, corner, fs); CHECK (std::abs (low / 100 - 1) < 0.01, "%s: gain %g instead of 100", a.m, low); CHECK (std::abs (at / low / 0.7071 - 1) < 0.08, "%s: %.3f of its gain at %.0f Hz, expected 0.707", a.m, at / low, corner);
            c = build (a.m, "1", "1e9"); if (! c) continue; const double fh = 3072000; c->prepare (fh); c->warmUp (0.5); double y0 = 0, steepest = 0, top = 0; for (int i = 0; i < 6000; ++i) { const double y = c->process (i < 3000 ? 3 : -3); steepest = std::max (steepest, std::abs (y - y0) * fh); y0 = y; }
            for (int i = 0; i < 60000; ++i) top = std::max (top, c->process (12)); CHECK (std::abs (steepest / a.slew - 1) < 0.05, "%s: slews at %g V/s instead of %g", a.m, steepest, a.slew); CHECK (top > 7 && top < 8.6, "%s: %g V on a 9 V rail", a.m, top);
            std::printf ("  %-6s gain 100: %.3f at %.1f kHz | slew %.2f V/us | swings to %.2f V of 9\n", a.m, at / low, corner / 1000, steepest / 1e6, top);
        }
    }
    for (auto* f : { "01 Tube Screamer TS-808.solder", "02 Boss SD-1 Super Overdrive.solder", "03 ProCo RAT.solder", "04 Fuzz Face.solder", "05 Starter pedal.solder" })
    {
        auto s = loadFrom (PEDAL_DIR, f); CHECK (s.pedal, "%s isn't marked as a pedal", f); Schematic t; std::string e; CHECK (Schematic::fromText (s.toText(), t, e) && t.toText() == s.toText() && t.pedal, "round trip %s", f);
        std::vector<Diagnostic> d; auto c = Circuit::build (s, d); CHECK (c != nullptr, "build %s", f); for (auto& x : d) CHECK (false, "%s %s: %s", f, x.part.c_str(), x.message.c_str()); if (! c) continue; CHECK (c->controls().size() <= 8, "%s has too many knobs", f);
        c->prepare (96000); c->warmUp(); std::mt19937 r (3); std::uniform_real_distribution<double> u (0, 1); double pk = 0, z = 0; bool finite = true;
        auto thrash = [&] (int i) { if (i % 256 == 0) { c->setControl ((int) (u (r) * (double) c->controls().size()), u (r) < 0.2 ? 0 : (u (r) > 0.8 ? 1 : u (r))); c->applyControls(); } };
        for (int i = 0; i < 96000 * 4; ++i) { thrash (i); const double a = (i / 24000) % 2 == 0 ? 3 : 0.05; z += 0.7 * (a * (std::sin (i * 0.02) + 0.5 * (2 * u (r) - 1)) - z); const double y = c->process (z); finite &= std::isfinite (y); if (i > 9600) pk = std::max (pk, std::abs (y)); }
        CHECK (finite && c->failedSamples() == 0 && pk > 0.05 && pk < 9, "%s: peak %g, %ld unsolved", f, pk, c->failedSamples()); const long before = c->failedSamples();
        for (int i = 0; i < 96000 * 2; ++i) { thrash (i); finite &= std::isfinite (c->process (12 * (2 * u (r) - 1))); } CHECK (finite && c->failedSamples() - before < 200, "%s torture: %ld unsolved", f, c->failedSamples() - before);
        std::printf ("%-46s hot input: peak %.2f V, %.2f Newton steps/sample | torture: %ld unsolved\n", f, pk, c->averageIterations(), c->failedSamples() - before);
        for (int n = 1; n <= 6; ++n) { auto q = s; q.unit = { n, 10, 10, true }; d.clear(); auto w = Circuit::build (applyUnit (q), d); CHECK (w != nullptr, "%s worn unit", f); if (! w) continue; w->prepare (96000); w->warmUp(); bool ok = true; for (int i = 0; i < 9600; ++i) ok &= std::isfinite (w->process (0.2 * std::sin (i * 0.02))); CHECK (ok && w->failedSamples() == 0, "%s unit %d: %ld unsolved", f, n, w->failedSamples()); }
    }
    {   // Fuzz Face bias: published targets are -0.5 to -0.7 V on Q1's collector and about -4.5 V on Q2's
        auto s = loadFrom (PEDAL_DIR, "04 Fuzz Face.solder"); std::vector<Diagnostic> d; auto c = Circuit::build (s, d); c->prepare (96000); c->warmUp(); auto v = dc (*c); auto at = [&] (const char* p) { return v[std::to_string (c->netlist().pinNet[(size_t) s.findPart (p)][0])]; };
        std::printf ("  Fuzz Face bias: Q1 %.2f V, Q2 %.2f V\n", at ("Q1"), at ("Q2")); CHECK (at ("Q1") < -0.5 && at ("Q1") > -0.75, "Q1 bias %g", at ("Q1")); CHECK (std::abs (at ("Q2") + 4.5) < 0.6, "Q2 bias %g", at ("Q2"));
    }
    {   // Fender's AA964 chart: values are specified +/-20 %; hold the model to 12 %
        auto s = load (files[0]); std::vector<Diagnostic> d; auto c = Circuit::build (s, d); c->prepare (96000); c->warmUp(); auto v = dc (*c);
        struct { const char* part; int pin; double volts; } chart[] = { {"V1A",0,190},{"V1A",2,1.5},{"V1B",0,190},{"V1B",2,1.5},{"V2B",0,220},{"V2B",2,65},{"V3",0,420},{"V3",3,415},{"V4",0,420},{"V3",1,-34},{"V2A",0,260},{"V2A",2,2.4},{"C20",0,420},{"C21",0,415},{"C23",0,290} };
        for (auto& q : chart) { const int n = c->netlist().pinNet[(size_t) s.findPart (q.part)][(size_t) q.pin]; const double x = v[std::to_string (n)]; std::printf ("  %-4s %-8s factory %7.1f  model %7.2f  (%+.1f%%)\n", q.part, partDef (s.parts[(size_t) s.findPart (q.part)].type).pins[(size_t) q.pin].name, q.volts, x, 100 * (x / q.volts - 1)); CHECK (std::abs (x / q.volts - 1) < 0.12, "%s pin %d", q.part, q.pin); }
        // Tremolo: the bias oscillator must start by itself and modulate the output at a musical rate
        for (size_t k = 0; k < c->controls().size(); ++k) if (c->controls()[k].label == "Vibrato") c->setControl ((int) k, 1); else if (c->controls()[k].label == "Intensity") c->setControl ((int) k, 1); c->applyControls();
        const int g = c->netlist().pinNet[(size_t) s.findPart ("V3")][1]; for (int i = 0; i < 96000 * 4; ++i) c->process (0);
        double lo = 1e9, hi = -1e9, prev = 0; int cross = 0; for (int i = 0; i < 96000 * 4; ++i) { c->process (0); const double x = c->probe (g); lo = std::min (lo, x); hi = std::max (hi, x); if (i && prev < -36 && x >= -36) ++cross; prev = x; }
        std::printf ("  tremolo: 6V6 bias swings %.1f to %.1f V, %.1f Hz\n", lo, hi, cross / 4.0); CHECK (hi - lo > 5 && cross / 4.0 > 2 && cross / 4.0 < 15, "tremolo");
    }
    {   // Every part type builds with its defaults, and bad input is reported rather than simulated
        for (int t = 0; t < (int) PartType::NumTypes; ++t)
        {
            Schematic s = load (files[3]); auto p = s.makePart ((PartType) t, 100, 100); s.parts.push_back (p); auto& pins = partDef (p.type).pins; if (p.type == PartType::Input || p.type == PartType::Output) continue;
            for (size_t i = 0; i < pins.size(); ++i) { const auto q = p.pin ((int) i); Part r = s.makePart (PartType::Resistor, q.x, q.y); r.x += 2; r.params["value"] = "10k"; s.parts.push_back (r); Part l; l.type = i == 0 ? PartType::Label : PartType::Ground; l.name = "x"; l.params["value"] = "B+"; l.x = q.x + 4; l.y = q.y; s.parts.push_back (l); }
            std::vector<Diagnostic> d; auto c = Circuit::build (s, d); CHECK (c != nullptr, "%s", partDef ((PartType) t).id); if (! c) { for (auto& x : d) std::printf ("   %s\n", x.message.c_str()); continue; } c->prepare (96000); c->warmUp (1); bool ok = true; for (int i = 0; i < 9600; ++i) ok = ok && std::isfinite (c->process (std::sin (i * 0.03))); CHECK (ok && c->failedSamples() == 0, "%s: %ld failures", partDef ((PartType) t).id, c->failedSamples());
        }
        Schematic s = load (files[0]); s.parts[(size_t) s.findPart ("R4")].params["value"] = "banana"; std::vector<Diagnostic> d; CHECK (Circuit::build (s, d) == nullptr && ! d.empty() && d[0].part == "R4", "bad value reported");
        s = load (files[0]); s.parts[(size_t) s.findPart ("V1A")].params["tweak"] = "zz=3"; d.clear(); CHECK (Circuit::build (s, d) == nullptr, "bad tweak"); Schematic empty; d.clear(); CHECK (Circuit::build (empty, d) == nullptr && d.size() == 2, "empty");
        std::string e; Schematic q; CHECK (! Schematic::fromText ("hello", q, e), "not an amp file"); CHECK (! Schematic::fromText ("solder 1\npart Q x 0 0 r0", q, e), "bad part"); CHECK (exportSpice (load (files[1]), {}).size() > 2000, "export");
    }
    {   // Random damage: delete parts at random; it may sound awful but must stay finite
        std::mt19937 r (9); int built = 0; for (int k = 0; k < 40; ++k) { auto s = load (files[k & 1]); for (int j = 0; j < 6; ++j) s.parts.erase (s.parts.begin() + (long) (r() % s.parts.size())); std::vector<Diagnostic> d; auto c = Circuit::build (s, d); if (! c) continue; ++built; c->prepare (96000); c->warmUp (2); bool ok = true; double pk = 0; for (int i = 0; i < 20000; ++i) { const double y = c->process (0.5 * std::sin (i * 0.02)); ok = ok && std::isfinite (y); pk = std::max (pk, std::abs (y)); } CHECK (ok, "damage %d", k); if (c->failedSamples() > 100) std::printf ("  note: damaged circuit %d had %ld unsolved samples\n", k, c->failedSamples()); }
        std::printf ("  %d randomly damaged circuits simulated\n", built);
    }
    std::printf ("%d checks, %d failed\n", checks, fails); return fails != 0;
}
