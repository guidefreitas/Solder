// Core checks: parsing, circuit rules, operating points against Fender's published voltages, robustness.
#include "../core/SplitCircuit.h"
#include "../core/Spice.h"
#include "../core/Units.h"
#include "../core/Variation.h"
#include "../core/RoomSim.h"
#include "../core/HeadSim.h"
#include "../core/SpeakerLoad.h"
#include "../app/SignalGenerator.h"
#include <clocale>
#include <cmath>
#include <locale>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <random>
using namespace solder;
static int fails = 0, checks = 0;
#define CHECK(c, ...) do { ++checks; if (! (c)) { ++fails; std::printf ("FAIL line %d: ", __LINE__); std::printf (__VA_ARGS__); std::puts (""); } } while (0)
static Schematic loadFrom (const char* dir, const char* f) { std::ifstream i (std::string (dir) + "/" + f); std::stringstream ss; ss << i.rdbuf(); Schematic s; std::string e; const bool ok = Schematic::fromText (ss.str(), s, e); CHECK (ok, "%s: %s", f, e.c_str()); return s; }
static Schematic load (const char* f) { return loadFrom (PRESET_DIR, f); }
static std::map<std::string, double> dc (Circuit& c, double secs = 0.5) { std::vector<double> v ((size_t) c.numNodes()), a (v.size(), 0.0); const int N = (int) (96000 * secs); for (int i = 0; i < N; ++i) { c.process (0); c.nodeVoltages (v.data()); for (size_t k = 0; k < v.size(); ++k) a[k] += v[k] / N; } std::map<std::string, double> m; for (size_t k = 0; k < v.size(); ++k) m[std::to_string (k)] = a[k]; return m; }
// Turns a control and every other one that shares its panel name, as Engine does
static void setTogether (Circuit& c, int k, double x)
{
    const auto& all = c.controls(); const auto& one = all[(size_t) k];
    for (int j = 0; j < (int) all.size(); ++j) if (j == k || (! one.label.empty() && all[(size_t) j].label == one.label && all[(size_t) j].isSwitch == one.isSwitch)) c.setControl (j, x);
}

// With "2 3" as arguments, only the second of three parts runs, so that all three can run at once. No arguments: everything
static int section = 0, onlyPart = 1, ofParts = 1;
static bool mine() { return section++ % ofParts == onlyPart - 1; }
int main (int argc, char** argv)
{
    if (argc == 3) { onlyPart = std::atoi (argv[1]); ofParts = std::atoi (argv[2]); if (onlyPart < 1 || onlyPart > ofParts) { std::puts ("usage: solder_tests [part parts]"); return 1; } }
    auto P = [] (const char* s) { double v = -1; return parseValue (s, v) ? v : -999; };
    if (mine()) { CHECK (std::abs (P ("4k7") - 4700) < 1e-9, "4k7"); CHECK (std::abs (P ("100k") - 1e5) < 1e-6, "100k"); CHECK (std::abs (P ("0.022u") / 22e-9 - 1) < 1e-9, "0.022u"); CHECK (std::abs (P ("250pF") / 250e-12 - 1) < 1e-9, "250pF"); CHECK (P ("1M") == 1e6 && P ("2.2meg") == 2.2e6, "M"); CHECK (std::abs (P ("10m") - 0.01) < 1e-12, "m"); CHECK (std::abs (P ("4.7 k\xce\xa9") - 4700) < 1e-9, "ohm sign"); CHECK (std::abs (P ("22\xc2\xb5") / 22e-6 - 1) < 1e-9, "micro"); CHECK (P ("abc") == -999 && P ("") == -999, "junk"); CHECK (std::abs (P ("2u2") / 2.2e-6 - 1) < 1e-9, "2u2"); }

    // A program set to a language with a decimal comma reads and writes the same circuits
    if (mine())
    {
        const std::string was = std::setlocale (LC_ALL, nullptr); auto s = load ("04 Marshall JCM800 2203.solder"); s.unit = { 7, 8, 8, true }; const auto text = s.toText(), unit = applyUnit (s).toText(), spice = exportSpice (s, {}); bool found = false;
        for (auto* l : { "pt_BR.UTF-8", "de_DE.UTF-8", "fr_FR.UTF-8", "Portuguese_Brazil.1252", "German_Germany.1252" })
            if (std::setlocale (LC_ALL, l) != nullptr)
            {
                found = true; const auto global = std::locale(); try { std::locale::global (std::locale (l)); } catch (...) {}
                CHECK (std::abs (P ("4.7k") - 4700) < 1e-9 && std::abs (P ("0,022u") / 22e-9 - 1) < 1e-9 && std::abs (P ("4k7") - 4700) < 1e-9 && P ("1.5e3") == 1500, "%s reads numbers wrongly: 4.7k is %g", l, P ("4.7k"));
                CHECK (formatValue (4700) == "4.7k" && formatValue (0.022e-6) == "22n" && formatValue (1234.5, 5) == "1.2345k", "%s writes 4700 as %s", l, formatValue (4700).c_str());
                Schematic back; std::string err; CHECK (Schematic::fromText (text, back, err) && back.toText() == text && applyUnit (back).toText() == unit && exportSpice (back, {}) == spice, "%s changes the circuit %s", l, err.c_str());
                std::locale::global (global); std::setlocale (LC_ALL, was.c_str());
            }
        if (! found) std::printf ("no language with a decimal comma on this computer: not tested\n");
    }

    // Signal generator: level, frequency, DC, aliasing, silence when stopped
    for (int w = 0; w < SignalGenerator::numWaves; ++w)
        for (double hz : { 82.4, 440.0, 3001.0 })
        {
            if (! mine()) continue;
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
        if (! mine()) continue;
        auto s = load (f), q = s; for (auto& p : q.parts) if (p.name == "R33" && p.get ("value") == "5.6k") p.params["value"] = "5600.0000006"; else if (p.name == "R27" && p.get ("value") == "1.5k") p.params["value"] = "1500.0000002"; else if (p.name == "R28" && p.get ("value") == "470") p.params["value"] = "470.00000005";
        std::vector<Diagnostic> d; auto a = Circuit::build (s, d), b = Circuit::build (q, d); CHECK (a && b && a->numPorts() <= b->numPorts() - 3, "%s: matched tubes weren't grouped", f); if (! a || ! b) continue;
        for (auto* c : { a.get(), b.get() }) { c->prepare (96000); c->warmUp(); }
        double err = 0, ref = 0; for (int i = 0; i < 24000; ++i) { const double x = 0.3 * std::sin (i * 0.0144); const double u = a->process (x), v = b->process (x); err += (u - v) * (u - v); ref += v * v; }
        const double e = std::sqrt (err / ref); std::printf ("%-46s %d ports instead of %d, difference %.1e\n", f, a->numPorts(), b->numPorts(), e); CHECK (e < 1e-4, "%s: grouping changes the sound by %g", f, e);
    }

    // One particular amp: repeatable, inside tolerance, saved with the file, and still playing when everything is loose and old
    if (mine())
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
    for (auto* f : { "01 Fender Princeton AA964.solder", "02 Fender Princeton Reverb AA1164.solder", "03 Fender Champ 5F1.solder", "04 Marshall JCM800 2203.solder", "05 Vox AC30 Top Boost.solder", "06 Fender Twin 5F8-A.solder", "07 Marshall 1959 Slash SIR 34-36.solder", "09 Fender 65 Deluxe Reverb AB763.solder", "10 Vox AC4.solder", "11 Mesa Boogie Mark IIC+.solder", "12 Soldano SLO-100.solder", "13 Fender Bassman 5F6-A.solder", "14 Marshall JTM45.solder", "15 Marshall 1987 50 W Plexi.solder", "16 Hiwatt DR103.solder", "17 Orange OR120.solder", "18 Peavey 5150.solder", "19 Fender Twin Reverb AB763.solder", "20 Matchless DC-30.solder", "21 Mesa Boogie Dual Rectifier.solder", "22 Roland JC-120.solder", "24 Fender Tweed Deluxe 5E3.solder", "25 Fender Blues Junior.solder", "26 Ampeg SVT.solder", "27 Marshall Silver Jubilee 2555.solder", "28 Laney Supergroup LA100BL.solder", "29 Sunn Model T.solder", "40 Tone King Imperial MK II.solder" })
    {
        if (! mine()) continue;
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

    const char* files[] = { "01 Fender Princeton AA964.solder", "02 Fender Princeton Reverb AA1164.solder", "03 Fender Champ 5F1.solder", "08 Starter - one gain stage.solder", "04 Marshall JCM800 2203.solder", "05 Vox AC30 Top Boost.solder", "06 Fender Twin 5F8-A.solder", "07 Marshall 1959 Slash SIR 34-36.solder", "09 Fender 65 Deluxe Reverb AB763.solder", "10 Vox AC4.solder", "11 Mesa Boogie Mark IIC+.solder", "12 Soldano SLO-100.solder", "13 Fender Bassman 5F6-A.solder", "14 Marshall JTM45.solder", "15 Marshall 1987 50 W Plexi.solder", "16 Hiwatt DR103.solder", "17 Orange OR120.solder", "18 Peavey 5150.solder", "19 Fender Twin Reverb AB763.solder", "20 Matchless DC-30.solder", "21 Mesa Boogie Dual Rectifier.solder", "22 Roland JC-120.solder", "23 Marshall JCM800 2203 Zakk Wylde.solder", "24 Fender Tweed Deluxe 5E3.solder", "25 Fender Blues Junior.solder", "26 Ampeg SVT.solder", "27 Marshall Silver Jubilee 2555.solder", "28 Laney Supergroup LA100BL.solder", "29 Sunn Model T.solder",
        "30 Dumble Overdrive Special.solder", "31 Trainwreck Express.solder", "32 Bogner Ecstasy.solder", "33 Diezel VH4.solder", "34 Fender Super Reverb AB763.solder", "35 Vox AC15.solder", "36 Friedman BE-100.solder", "37 Supro Thunderbolt S6420.solder", "38 Two-Rock Signature 83.solder", "39 Marshall JMP-1.solder", "40 Tone King Imperial MK II.solder" };
    for (auto* f : files)
    {
        if (! mine()) continue;
        auto s = load (f); Schematic t; std::string e; CHECK (Schematic::fromText (s.toText(), t, e) && t.toText() == s.toText(), "round trip %s", f);
        std::vector<Diagnostic> d; auto c = Circuit::build (s, d); CHECK (c != nullptr, "build %s", f); for (auto& x : d) CHECK (false, "%s %s: %s", f, x.part.c_str(), x.message.c_str()); if (! c) continue;
        c->prepare (96000); c->warmUp(); CHECK (c->failedSamples() == 0, "warm-up failures %s", f);
        // Hot but physical: 6 V peaks, band-limited to 20 kHz, while every control is thrown around. Must solve every sample.
        std::mt19937 r (1); std::uniform_real_distribution<double> u (0, 1);
        // Parts on one knob turn together, as on the panel: the halves of the 2555's Low power switch would short its supply otherwise, and the Dumble's relays join its output stage to its input
        auto thrash = [&] (int i) { if (i % 256 == 0) { const int k = (int) (u (r) * (double) c->controls().size()); setTogether (*c, k, u (r) < 0.2 ? 0 : (u (r) > 0.8 ? 1 : u (r))); c->applyControls(); } };
        double pk = 0, z1 = 0, z2 = 0; bool finite = true;
        for (int i = 0; i < 96000 * 4; ++i) { thrash (i); const double a = (i / 24000) % 2 == 0 ? 6 : 0.1; z1 += 0.73 * (a * (std::sin (i * 0.012) + 0.6 * (2 * u (r) - 1)) - z1); z2 += 0.73 * (z1 - z2); const double y = c->process (z2); finite = finite && std::isfinite (y); pk = std::max (pk, std::abs (y)); }
        CHECK (finite && c->failedSamples() == 0, "%s: %ld unsolved samples with hot input", f, c->failedSamples()); const double hot = pk, hotIt = c->averageIterations();
        // Torture: 20 V white noise at the full internal rate. No real signal looks like this; it must stay bounded and all but solve.
        const long before = c->failedSamples(); pk = 0;
        for (int i = 0; i < 96000 * 4; ++i) { thrash (i); const double y = c->process (20 * (2 * u (r) - 1)); finite = finite && std::isfinite (y); pk = std::max (pk, std::abs (y)); }
        // A 16 ohm tap swings further, and a real coil pushes back harder at high notes than the plain one did: 203 V on the Mark IIC+, 321 V on the Hiwatt and 255 V on the BE-100 with their 16 ohm loads, and 239 V on the 2203ZW with its high-inductance EVM12Ls (226 V if the plain 2203 gets them)
        // The Laney has a 16 ohm tap too, with the highest plate voltage and primary impedance of them all: 452 V. With the tubes refitted to their published distortion: 274 V on the Mark IIC+, 283 V on the VH4 and 260 V on the Dumble
        const double most = std::max (std::string (f).rfind ("28 ", 0) == 0 ? 500.0 : std::string (f).rfind ("16 ", 0) == 0 || std::string (f).rfind ("36 ", 0) == 0 ? 350.0 : 300.0, 4 * std::atof (s.parts[(size_t) s.findPart ("OUT1")].get ("fs").c_str())); CHECK (finite && pk < most, "%s torture peak %f", f, pk);
        CHECK (c->failedSamples() - before < 400, "%s: %ld unsolved torture samples", f, c->failedSamples() - before);
        std::printf ("%-46s hot input: peak %5.1f V, %.2f Newton steps/sample | torture: peak %5.1f V, %ld of 384000 samples unsolved\n", f, hot, hotIt, pk, c->failedSamples() - before);
    }
    if (mine())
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
    for (auto* f : { "01 Tube Screamer TS-808.solder", "02 Boss SD-1 Super Overdrive.solder", "03 ProCo RAT.solder", "04 Fuzz Face.solder", "05 Starter pedal.solder", "06 Klon Centaur.solder", "07 Nobels ODR-Mini 2.solder", "08 Dallas Rangemaster.solder", "09 SoloDallas Schaffer Replica.solder", "10 Boss NS-2 Noise Suppressor.solder" })
    {
        if (! mine()) continue;
        auto s = loadFrom (PEDAL_DIR, f); CHECK (s.pedal, "%s isn't marked as a pedal", f); Schematic t; std::string e; CHECK (Schematic::fromText (s.toText(), t, e) && t.toText() == s.toText() && t.pedal, "round trip %s", f);
        std::vector<Diagnostic> d; auto c = Circuit::build (s, d); CHECK (c != nullptr, "build %s", f); for (auto& x : d) CHECK (false, "%s %s: %s", f, x.part.c_str(), x.message.c_str()); if (! c) continue; CHECK (c->controls().size() <= 8, "%s has too many knobs", f);
        c->prepare (96000); c->warmUp(); std::mt19937 r (3); std::uniform_real_distribution<double> u (0, 1); double pk = 0, z = 0; bool finite = true;
        auto thrash = [&] (int i) { if (i % 256 == 0) { const int k = (int) (u (r) * (double) c->controls().size()); setTogether (*c, k, u (r) < 0.2 ? 0 : (u (r) > 0.8 ? 1 : u (r))); c->applyControls(); } };
        for (int i = 0; i < 96000 * 4; ++i) { thrash (i); const double a = (i / 24000) % 2 == 0 ? 3 : 0.05; z += 0.7 * (a * (std::sin (i * 0.02) + 0.5 * (2 * u (r) - 1)) - z); const double y = c->process (z); finite &= std::isfinite (y); if (i > 9600) pk = std::max (pk, std::abs (y)); }
        CHECK (finite && c->failedSamples() == 0 && pk > 0.05 && pk < (s.findPart ("U2A") >= 0 && s.parts[(size_t) s.findPart ("U2A")].get ("vee") == "-9" ? 13 : 9), "%s: peak %g, %ld unsolved", f, pk, c->failedSamples()); const long before = c->failedSamples();
        for (int i = 0; i < 96000 * 2; ++i) { thrash (i); finite &= std::isfinite (c->process (12 * (2 * u (r) - 1))); } CHECK (finite && c->failedSamples() - before < 200, "%s torture: %ld unsolved", f, c->failedSamples() - before);
        std::printf ("%-46s hot input: peak %.2f V, %.2f Newton steps/sample | torture: %ld unsolved\n", f, pk, c->averageIterations(), c->failedSamples() - before);
        for (int n = 1; n <= 6; ++n) { auto q = s; q.unit = { n, 10, 10, true }; d.clear(); auto w = Circuit::build (applyUnit (q), d); CHECK (w != nullptr, "%s worn unit", f); if (! w) continue; w->prepare (96000); w->warmUp(); bool ok = true; for (int i = 0; i < 9600; ++i) ok &= std::isfinite (w->process (0.2 * std::sin (i * 0.02))); CHECK (ok && w->failedSamples() == 0, "%s unit %d: %ld unsolved", f, n, w->failedSamples()); }
    }
    if (mine())
    {   // Fuzz Face bias: published targets are -0.5 to -0.7 V on Q1's collector and about -4.5 V on Q2's
        auto s = loadFrom (PEDAL_DIR, "04 Fuzz Face.solder"); std::vector<Diagnostic> d; auto c = Circuit::build (s, d); c->prepare (96000); c->warmUp(); auto v = dc (*c); auto at = [&] (const char* p) { return v[std::to_string (c->netlist().pinNet[(size_t) s.findPart (p)][0])]; };
        std::printf ("  Fuzz Face bias: Q1 %.2f V, Q2 %.2f V\n", at ("Q1"), at ("Q2")); CHECK (at ("Q1") < -0.5 && at ("Q1") > -0.75, "Q1 bias %g", at ("Q1")); CHECK (std::abs (at ("Q2") + 4.5) < 0.6, "Q2 bias %g", at ("Q2"));
    }
    if (mine())
    {   // What each of these pedals is known for
        auto open = [&] (const char* f, Schematic& s) { s = loadFrom (PEDAL_DIR, f); std::vector<Diagnostic> d; auto c = Circuit::build (s, d); c->prepare (96000); c->warmUp(); return c; };
        auto set = [] (Circuit& c, const char* n, double x) { int hit = 0; for (size_t k = 0; k < c.controls().size(); ++k) if (c.controls()[k].label == n) { c.setControl ((int) k, x); ++hit; } CHECK (hit > 0, "no knob called %s", n); c.applyControls(); };
        auto gain = [] (Circuit& c, double hz, double a) { double re = 0, im = 0; for (int i = 0; i < 38400; ++i) { const double w = 6.283185307179586 * hz * i / 96000, y = c.process (a * std::sin (w)); if (i >= 19200) { re += y * std::sin (w); im += y * std::cos (w); } } return 20 * std::log10 (2 * std::sqrt (re * re + im * im) / 19200 / a); };
        Schematic s;
        auto k = open ("06 Klon Centaur.solder", s); set (*k, "Output", 1); set (*k, "Gain", 0); const double lo = gain (*k, 1000, 0.001), bass = gain (*k, 100, 0.001); set (*k, "Gain", 1); const double hi = gain (*k, 1000, 0.001); set (*k, "Treble", 1); set (*k, "Gain", 0); const double up = gain (*k, 5000, 0.001); set (*k, "Treble", 0); const double down = gain (*k, 5000, 0.001);
        std::printf ("  Klon: %.1f dB at Gain 0, %.1f dB at 10; Treble spans %.1f dB at 5 kHz\n", lo, hi, up - down); CHECK (hi > lo + 15 && std::abs (bass - lo) < 4 && up > down + 15, "Klon: %g, %g, %g, %g, %g dB", lo, bass, hi, up, down);
        auto n = open ("07 Nobels ODR-Mini 2.solder", s); double g[2][2]; for (int i : { 0, 1 }) { set (*n, "Bass cut", i); g[i][0] = gain (*n, 80, 0.0005); g[i][1] = gain (*n, 1000, 0.0005); }
        const double cut = (g[0][0] - g[0][1]) - (g[1][0] - g[1][1]); std::printf ("  ODR-Mini 2: Bass cut takes %.1f dB off 80 Hz against 1 kHz\n", cut); CHECK (cut > 6 && cut < 20, "ODR-Mini 2 bass cut: %g dB", cut);
        auto r = open ("08 Dallas Rangemaster.solder", s); auto v = dc (*r); const double vc = v[std::to_string (r->netlist().pinNet[(size_t) s.findPart ("Q1")][0])]; set (*r, "Boost", 1); const double treble = gain (*r, 2500, 0.001), low = gain (*r, 100, 0.001);
        std::printf ("  Rangemaster: collector %.2f V, %.1f dB at 2.5 kHz, %.1f dB at 100 Hz\n", vc, treble, low); CHECK (std::abs (vc + 7) < 0.3, "Rangemaster collector at %g V", vc); CHECK (treble > 22 && treble < 36 && treble > low + 15, "Rangemaster gain: %g and %g dB", treble, low);
        auto h = open ("09 SoloDallas Schaffer Replica.solder", s); double held[2]; for (int i : { 0, 1 }) { set (*h, "Limiter", i); gain (*h, 1000, 0.001); const double quiet = gain (*h, 1000, 0.001); held[i] = quiet - gain (*h, 1000, 0.3); }
        std::printf ("  Schaffer: 0.3 V is held back %.1f dB with Limiter at 0, %.1f dB at 10\n", held[0], held[1]); CHECK (held[0] < 3 && held[1] > held[0] + 6, "Schaffer limiter: %g and %g dB", held[0], held[1]);
        // Boss NS-2: normal volume when open, nearly silent on hum below the threshold, and Decay sets how long it takes to close
        double closed[2], open1 = 0, high = 0; for (int i : { 0, 1 })
        {
            auto b = open ("10 Boss NS-2 Noise Suppressor.solder", s); set (*b, "Decay", i); set (*b, "Threshold", 0.9); open1 = gain (*b, 1000, 0.3); high = gain (*b, 8000, 0.1);
            closed[i] = 9; for (int k = 0; k < 20 && closed[i] == 9; ++k) if (gain (*b, 100, 0.0003) < -20) closed[i] = 0.4 * (k + 1);
        }
        std::printf ("  NS-2: %.1f dB open at 1 kHz, %.1f dB at 8 kHz; closes by 20 dB within %.1f s with Decay at 0, %.1f s at 10\n", open1, high, closed[0], closed[1]); CHECK (std::abs (open1) < 1 && std::abs (high) < 1 && closed[0] < 1 && closed[1] > 2, "NS-2: %g and %g dB, %g and %g s", open1, high, closed[0], closed[1]);
        for (double th : { 0.2, 0.9 }) { auto b = open ("10 Boss NS-2 Noise Suppressor.solder", s); set (*b, "Threshold", th); set (*b, "Decay", 0); gain (*b, 1000, 0.001); gain (*b, 1000, 0.001); const double g = gain (*b, 1000, 0.001); CHECK (th < 0.5 ? std::abs (g) < 1 : g < -10, "NS-2 with Threshold at %g: %g dB on 1 mV", th * 10, g); }
    }
    if (mine())
    {   // One tube, or a push-pull pair, between ideal supplies and an ideal transformer: power and total distortion as RCA, Philips, GEC and Tung-Sol published them
        // The 12AX7 is a 100k stage on 250 V, 2nd harmonic measured on real tubes at 20 V out (jacmusic.com, SBENCH)
        struct Stage { const char* tube; int tubes; double plate, screen, bias, load, drive, watts, thd; };
        for (auto& q : { Stage { "6L6GC", 1, 250, 250, 14, 2500, 14, 6.5, 10 }, { "6L6GC", 2, 450, 400, 37, 5600, 37, 55, 1.8 }, { "6V6GT", 1, 250, 250, 12.5, 5000, 12.45, 4.5, 8 }, { "6V6GT", 2, 285, 285, 19, 8000, 19, 14, 3.5 }, { "EL84", 1, 250, 250, 7.3, 4500, 6.22, 5.7, 10 }, { "EL84", 2, 250, 250, 11.6, 8000, 8.34, 6, 3.2 },
                         { "EL34", 1, 250, 265, 13.5, 2000, 12.3, 11, 10 }, { "EL34", 2, 372, 365, 32, 2800, 18.2, 20, 2 }, { "6550", 1, 250, 250, 14, 1500, 14, 12.5, 7 }, { "6550", 2, 400, 275, 23, 3500, 23, 55, 3 }, { "KT66", 1, 250, 250, 15, 2200, 15, 7.25, 9 }, { "12AX7", 0, 250, 0, 0, 0, 0.535, 0, 2.5 } })
        {
            std::ostringstream t; int nr = 0; auto net = [&] (int x, int y, const char* n) { if (! std::strcmp (n, "0")) t << "part GND G" << nr++ << " " << x << " " << y << " r0\n"; else t << "part NET N" << nr++ << " " << x << " " << y << " r0 value=" << n << "\n"; };
            auto dc = [&] (int x, const char* plus, const char* minus, double v) { t << "part VDC V" << nr++ << " " << x << " 20 r0 value=" << v << "\n"; net (x, 18, plus); net (x, 22, minus); };
            t << "part IN J1 0 0 r0 rs=1\n"; net (2, 0, "A"); dc (50, "B", "0", q.plate);
            if (q.tubes == 0)
            {
                t << "part TRIODE T1 30 20 r0 model=" << q.tube << "\npart R RL 40 20 r1 value=100k\npart R RK 60 20 r1 value=1.8k\npart C CK 70 20 r1 value=100u\n";
                net (30, 17, "O"); net (27, 20, "A"); net (30, 23, "K"); net (40, 18, "B"); net (40, 22, "O"); net (60, 18, "K"); net (60, 22, "0"); net (70, 18, "K"); net (70, 22, "0");
            }
            else
            {
                dc (40, "S", "0", q.screen); dc (10, "A", "G1", q.bias); const std::string iron = " lp=500 ll=10u rp=0.1 rs=0.001 cp=1p watts=1000\n";
                t << "part PENTODE T1 30 20 r0 model=" << q.tube << "\n"; net (30, 17, "P1"); net (27, 20, "G1"); net (30, 23, "0"); net (33, 20, "S");
                if (q.tubes == 1) { t << "part XFMR X1 70 20 r0 zs=8 zp=" << q.load << iron; net (68, 18, "B"); net (68, 22, "P1"); }
                else
                {
                    t << "part XFMR X2 20 40 r0 zp=1k zs=1k" << iron; net (18, 38, "A"); net (18, 42, "0"); net (22, 38, "0"); net (22, 42, "AX"); dc (15, "AX", "G2", q.bias);
                    t << "part PENTODE T2 30 60 r0 model=" << q.tube << "\n"; net (30, 57, "P2"); net (27, 60, "G2"); net (30, 63, "0"); net (33, 60, "S");
                    t << "part OT X1 70 20 r0 zs=8 zp=" << q.load << iron; net (68, 17, "P1"); net (68, 20, "B"); net (68, 23, "P2");
                }
                net (72, 18, "O"); net (72, 22, "0"); t << "part R RL 80 20 r1 value=8\n"; net (80, 18, "O"); net (80, 22, "0");
            }
            t << "part OUT OUT1 92 20 r0 fs=20\n"; net (90, 20, "O");
            Schematic z; std::string e; CHECK (Schematic::fromText ("solder 1\ntitle t\n" + t.str(), z, e), "%s", e.c_str()); std::vector<Diagnostic> d; auto c = Circuit::build (z, d); for (auto& x : d) CHECK (false, "%s bench: %s %s", q.tube, x.part.c_str(), x.message.c_str()); if (! c) continue;
            c->prepare (96000); c->warmUp(); double re[9] = {}, im[9] = {}; for (int i = 0; i < 96000; ++i) { const double w = 6.283185307179586 * 400 * i / 96000, y = c->process (q.drive * std::min (1.0, i / 9600.0) * std::sin (w)); if (i >= 72000) for (int k = 1; k < 9; ++k) { re[k] += y * std::cos (k * w) / 12000; im[k] += y * std::sin (k * w) / 12000; } }
            double h = 0; for (int k = 2; k < 9; ++k) h += re[k] * re[k] + im[k] * im[k]; const double f = re[1] * re[1] + im[1] * im[1], thd = 100 * std::sqrt (h / f), watts = f / 16;
            std::printf ("  %-6s %s: %5.1f W of %.1f, %4.1f %% distortion, published %.1f %% (2nd %.1f, 3rd %.1f)\n", q.tube, q.tubes == 0 ? "preamp" : q.tubes == 1 ? "single" : "pair", watts, q.watts, thd, q.thd, 100 * std::sqrt ((re[2] * re[2] + im[2] * im[2]) / f), 100 * std::sqrt ((re[3] * re[3] + im[3] * im[3]) / f));
            CHECK (thd > 0.7 * q.thd && thd < 1.3 * q.thd && (q.tubes == 0 || std::abs (watts / q.watts - 1) < 0.27), "%s x%d: %.1f W and %.1f %%, published %.1f W and %.1f %%", q.tube, q.tubes, watts, thd, q.watts, q.thd);
        }
    }
    if (mine())
    {   // The volume chip on its own, wired as in Mitsubishi's M5207L01 data sheet: 10k in, 20k out gives 100 % at 1 V, 50 % halfway and next to nothing at 0 V. A zener holds its voltage
        auto run = [] (const std::string& text) { Schematic q; std::string e; CHECK (Schematic::fromText ("solder 1\ntitle t\n" + text, q, e), "%s", e.c_str()); std::vector<Diagnostic> d; auto c = Circuit::build (q, d); CHECK (c != nullptr, "test circuit"); for (auto& x : d) std::printf ("   %s %s\n", x.part.c_str(), x.message.c_str()); if (c) { c->prepare (96000); c->warmUp (0.5); } return c; };
        for (auto [vc, want] : { std::pair { 1.0, 1.0 }, { 0.52, 0.5 }, { 0.0, 0.0 } })
        {
            auto c = run ("part IN J1 0 0 r0 rs=1\npart R RI 6 0 r0 value=10k\npart VCA U1 11 1 r0 vcc=9 vee=-9\npart VDC VC 8 6 r0 value=" + std::to_string (vc) + "\npart GND G1 8 8 r0\npart GND G2 14 2 r0\npart R RO 16 2 r1 value=20k\npart GND G3 16 4 r0\npart OUT OUT1 20 0 r0 fs=1\nwire 2 0 4 0\nwire 8 2 8 4\nwire 14 0 18 0\nwire 16 0 16 0\n"); if (! c) continue;
            double y = 0; for (int i = 0; i < 200; ++i) y = c->process (1.0); CHECK (std::abs (-y - want) < 0.005, "VCA at %g V: %g instead of %g", vc, -y, want);
        }
        auto z = run ("part IN J1 0 0 r0 rs=1\npart R R1 6 0 r0 value=1.4k\npart D D1 10 2 r3 model=RD3.0E\npart GND G1 10 4 r0\npart OUT OUT1 14 0 r0 fs=20\nwire 2 0 4 0\nwire 8 0 12 0\n");
        if (z) { double up = 0, down = 0; for (int i = 0; i < 200; ++i) up = z->process (10); for (int i = 0; i < 200; ++i) down = z->process (-10); CHECK (std::abs (up - 3) < 0.03 && down < -0.6 && down > -0.8, "zener: %g and %g V", up, down); }
    }
    if (mine())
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
    if (mine())
    {   // Fender's AB763 chart for the Deluxe Reverb. The tremolo tube's voltages are read with the tremolo running.
        auto s = load ("09 Fender 65 Deluxe Reverb AB763.solder"); std::vector<Diagnostic> d; auto c = Circuit::build (s, d);
        auto set = [&] (const char* name, double x) { for (size_t k = 0; k < c->controls().size(); ++k) if (c->controls()[k].label == name) c->setControl ((int) k, x); };
        auto node = [&] (const char* part, int pin) { return c->netlist().pinNet[(size_t) s.findPart (part)][(size_t) pin]; };
        set ("Vibrato", 1); set ("Intensity", 1); set ("Reverb", 0); set ("Volume", 0.3); c->prepare (48000); c->warmUp(); auto v = dc (*c, 1.0);
        struct { const char* part; int pin; double volts; } chart[] = { {"V1A",0,180},{"V1A",2,1.3},{"V1B",0,180},{"V2A",0,170},{"V2A",2,1.3},{"V2B",0,170},{"V2B",2,1.3},{"V4A",0,170},{"V4B",0,180},{"V4B",2,1.3},{"V3",0,410},{"V3",2,8.7},{"V5A",0,270},{"V5A",2,2.1},{"V5B",0,345},{"V5B",2,17},{"V6A",0,170},{"V6B",0,180},{"V6A",2,77},{"V7",0,415},{"V7",1,-35},{"V8",0,415},{"C62",0,415},{"C63",0,325},{"C64",0,280} };
        for (auto& q : chart) { const double x = v[std::to_string (node (q.part, q.pin))]; std::printf ("  %-4s %-8s factory %7.1f  model %7.2f  (%+.1f%%)\n", q.part, partDef (s.parts[(size_t) s.findPart (q.part)].type).pins[(size_t) q.pin].name, q.volts, x, 100 * (x / q.volts - 1)); CHECK (std::abs (x / q.volts - 1) < 0.20, "%s pin %d is %g V", q.part, q.pin, x); }
        // The lamp flashes at a musical rate, each flash turns the sound well down, and with the switch off it stays dark
        const double fs = 48000; auto run = [&] (double& deepest, int& flashes) { double e = 0, hi = 0, lo = 1e9; flashes = 0; bool lit = false; for (int i = 0; i < (int) (3 * fs); ++i) { const double y = c->process (0.01 * std::sin (2 * pi * 1000 * i / fs)); e += y * y; const double amps = (c->probe (node ("R58", 0)) - c->probe (node ("R58", 1))) / 100e3; if (std::abs (amps) > 5e-5 && ! lit) { lit = true; ++flashes; } else if (std::abs (amps) < 1e-5) lit = false; if (i % 240 == 239) { if (i > fs) { hi = std::max (hi, e); lo = std::min (lo, e); } e = 0; } } deepest = 10 * std::log10 (hi / lo); };
        double depth = 0; int n = 0; run (depth, n); std::printf ("  tremolo: %.1f flashes a second, %.1f dB deep\n", n / 3.0, depth); CHECK (n > 9 && n < 36 && depth > 8 && depth < 25, "Deluxe Reverb tremolo: %d flashes in 3 s, %.1f dB", n, depth);
        set ("Vibrato", 0); c->applyControls(); for (int i = 0; i < (int) (5 * fs); ++i) c->process (0); run (depth, n); CHECK (n == 0 && depth < 1, "tremolo off: %d flashes, %.1f dB", n, depth);
        // The channel switch moves the guitar: only the channel it's plugged into may pass it
        auto level = [&] { double e = 0; for (int i = 0; i < 9600; ++i) { const double y = c->process (0.01 * std::sin (2 * pi * 1000 * i / fs)); if (i >= 4800) e += y * y; } return 10 * std::log10 (e / 4800); };
        set ("Volume", 0); set ("Normal volume", 0.5); c->applyControls(); const double off = level(); set ("Normal channel", 1); c->applyControls(); level(); const double on = level(); CHECK (on > off + 25, "normal channel: %.1f dB on, %.1f dB off", on, off);
    }
    if (mine())
    {   // Vox AC4: the voltages printed on drawing V-1-1. C2, the 270 V supply, is what T1 was set by; the rest follow from the circuit
        auto s = load ("10 Vox AC4.solder"); std::vector<Diagnostic> d; auto c = Circuit::build (s, d); c->prepare (96000); c->warmUp(); auto v = dc (*c);
        struct { const char* part; int pin; double volts; } chart[] = { {"C2",0,270},{"C5",0,260},{"V2",0,215},{"V2",2,2.7},{"V4",2,8.5},{"V3B",0,155},{"V3B",2,1.7} };
        for (auto& q : chart) { const double x = v[std::to_string (c->netlist().pinNet[(size_t) s.findPart (q.part)][(size_t) q.pin])]; std::printf ("  AC4 %-4s %-8s drawing %6.1f  model %7.2f  (%+.1f%%)\n", q.part, partDef (s.parts[(size_t) s.findPart (q.part)].type).pins[(size_t) q.pin].name, q.volts, x, 100 * (x / q.volts - 1)); CHECK (std::abs (x / q.volts - 1) < 0.12, "AC4 %s pin %d", q.part, q.pin); }
        auto knob = [&] (const char* n, double x) { for (size_t k = 0; k < c->controls().size(); ++k) if (c->controls()[k].label == n) c->setControl ((int) k, x); c->applyControls(); };
        const auto& pn = c->netlist().pinNet; const int kat = pn[(size_t) s.findPart ("V2")][2]; knob ("Vibrato", 1);
        // Tremolo: with Vibrato on the oscillator must start by itself and swing the EF86's cathode; off, it must stop
        auto swing = [&] (double& hz) { for (int i = 0; i < 96000 * 3; ++i) c->process (0); double lo = 1e9, hi = -1e9, sum = 0; std::vector<double> t; for (int i = 0; i < 96000 * 3; ++i) { c->process (0); const double x = c->probe (kat); lo = std::min (lo, x); hi = std::max (hi, x); sum += x; if (i % 96 == 0) t.push_back (x); } const double mean = sum / (96000 * 3); int up = 0; for (size_t i = 1; i < t.size(); ++i) up += t[i-1] < mean && t[i] >= mean; hz = up / 3.0; return hi - lo; };
        double hz = 0; for (double sp : { 0.0, 0.5, 1.0 }) { knob ("Speed", sp); const double w = swing (hz); std::printf ("  AC4 vibrato, speed %2.0f: EF86 cathode swings %.2f V at %.1f Hz\n", sp * 10, w, hz); CHECK (w > 0.3 && hz > 1.5 && hz < 15, "AC4 vibrato at speed %g: %g V, %g Hz", sp, w, hz); }
        knob ("Vibrato", 0); CHECK (swing (hz) < 0.05, "AC4 vibrato doesn't stop");
    }
    if (mine())
    {   // Mark IIC+: bias from the drawing, a lead channel with far more gain than rhythm, and an equalizer that's flat in the middle
        auto s = load ("11 Mesa Boogie Mark IIC+.solder"); std::vector<Diagnostic> d; auto c = Circuit::build (s, d); auto pin = [&] (const char* p, int i) { return c->netlist().pinNet[(size_t) s.findPart (p)][(size_t) i]; };
        auto set = [&] (const char* n, double x) { for (size_t k = 0; k < c->controls().size(); ++k) if (c->controls()[k].label == n) c->setControl ((int) k, x); };
        auto level = [&] (double hz, int net) { double re = 0, im = 0; for (int i = 0; i < 38400; ++i) { c->process (0.0005 * std::sin (6.283185307179586 * hz * i / 96000)); if (i >= 19200) { const double w = 6.283185307179586 * hz * i / 96000, y = c->probe (net); re += y * std::sin (w); im += y * std::cos (w); } } return 20 * std::log10 (std::sqrt (re * re + im * im)); };
        c->prepare (96000); c->warmUp(); auto v = dc (*c); const double bias = v[std::to_string (pin ("V6", 1))]; CHECK (std::abs (bias + 52) < 1.5, "IIC+ bias %g", bias);
        for (auto* b : { "60 Hz", "240 Hz", "750 Hz", "2200 Hz", "6600 Hz" }) set (b, 0.5); set ("Lead", 1); c->applyControls(); const double lead = level (750, pin ("V2B", 1)); set ("Lead", 0); c->applyControls(); const double rhythm = level (750, pin ("V2B", 1)); CHECK (lead - rhythm > 25, "IIC+ lead only adds %g dB", lead - rhythm);
        const int in = pin ("C41", 0), out = pin ("C48", 1); double worst = 0; for (double hz : { 90.0, 375.0, 725.0, 1575.0, 4825.0 }) worst = std::max (worst, std::abs (level (hz, out) - level (hz, in))); CHECK (worst < 0.3, "IIC+ EQ is %g dB from flat", worst);
        set ("750 Hz", 1); c->applyControls(); const double up = level (725, out) - level (725, in); set ("750 Hz", 0); c->applyControls(); const double down = level (725, out) - level (725, in); CHECK (up > 11 && up < 16 && std::abs (up + down) < 0.5, "IIC+ 750 Hz slider: %g and %g dB", up, down);
        std::printf ("  Mark IIC+: bias %.1f V, lead %+.0f dB over rhythm, 750 Hz slider %+.1f / %+.1f dB\n", bias, lead - rhythm, up, down);
    }
    if (mine())
    {   // Silver Jubilee, Laney Supergroup and Sunn Model T
        struct Amp { Schematic s; std::unique_ptr<Circuit> c; }; auto open = [] (const char* f) { Amp a { load (f), {} }; std::vector<Diagnostic> d; a.c = Circuit::build (a.s, d); a.c->prepare (96000); a.c->warmUp(); return a; };
        auto pin = [] (Amp& a, const char* p, int i) { return a.c->netlist().pinNet[(size_t) a.s.findPart (p)][(size_t) i]; };
        auto set = [] (Amp& a, const char* n, double x) { int hit = 0; for (size_t k = 0; k < a.c->controls().size(); ++k) if (a.c->controls()[k].label == n) { a.c->setControl ((int) k, x); ++hit; } a.c->applyControls(); CHECK (hit > 0, "no knob called %s", n); return hit; };
        auto tone = [] (Amp& a, double hz, double in, int net) { std::complex<double> t; double e = 0; for (int i = 0; i < 38400; ++i) { const double w = 6.283185307179586 * hz * i / 96000; a.c->process (in * std::sin (w)); if (i >= 19200) { const double y = a.c->probe (net); t += y * std::polar (1.0, -w); e += y * y; } } return std::pair { t * (2.0 / 19200), std::sqrt (e / 19200) }; };
        auto db = [&] (Amp& a, double hz) { return 20 * std::log10 (std::abs (tone (a, hz, 0.0005, pin (a, "OUT1", 0)).first)); };
        auto idle = [] (Amp& a, double limit) { std::vector<TubeReading> r; a.c->tubeReadings (r); double top = 0; for (auto& q : r) if (q.maxDissipation > 20) { top = std::max (top, q.dissipation); CHECK (q.dissipation > 12 && q.dissipation < limit, "%s: %s idles at %.1f W", a.s.title.c_str(), q.part.c_str(), q.dissipation); } return top; };
        auto j = open ("27 Marshall Silver Jubilee 2555.solder"); const double jw = idle (j, 25); CHECK (set (j, "Bass", 0.5) == 2, "Bass on the 2555 is two pots"); set (j, "Output Master", 0.3);
        auto swing = [&] (double in) { const int net = pin (j, "V2A", 1); return tone (j, 330, in, net).second; }; const double soft = swing (0.02), hard = swing (0.2); CHECK (hard < soft * 1.5, "the 2555's lead diodes let ten times the input through as %g times", hard / soft);
        const double lead = db (j, 1000), full = lead; set (j, "Low power", 1); const double low = db (j, 1000); set (j, "Low power", 0); CHECK (full - low > 1 && full - low < 8, "2555 low power changes the gain by %g dB", low - full);
        // Triode-connected tubes pull their screens to nothing when driven hard, where the pentode formula used to jump
        for (auto* k : { "Low power", "Gain", "Lead Master", "Output Master", "Treble", "Presence" }) set (j, k, 1); { const long was = j.c->failedSamples(); tone (j, 3056, 0.3, pin (j, "OUT1", 0)); CHECK (j.c->failedSamples() == was, "2555 low power: %ld unsolved samples when driven hard", j.c->failedSamples() - was); }
        j = open ("27 Marshall Silver Jubilee 2555.solder"); set (j, "Output Master", 0.3); set (j, "Lead", 0); const double rhythm = db (j, 1000); CHECK (lead - rhythm > 10 && lead - rhythm < 40, "2555 lead is %g dB over rhythm", lead - rhythm); set (j, "Gain", 1); const double open1 = swing (0.3); set (j, "Rhythm clip", 1); const double clipped = swing (0.3); CHECK (clipped < 0.8 * open1, "2555 rhythm clip: %g V instead of %g", clipped, open1);
        auto l = open ("28 Laney Supergroup LA100BL.solder"); const double lw = idle (l, 25); auto lv = dc (*l.c); const double ht = lv[std::to_string (pin (l, "C1", 0))]; CHECK (std::abs (ht / 600 - 1) < 0.03, "Laney high voltage %g instead of the drawing's 600", ht); auto fb = [&] (Amp& a, const char* n, double hz) { set (a, n, 1); const double up = db (a, hz); set (a, n, 0); return up - db (a, hz); }; const double lp = fb (l, "Presence", 6000); CHECK (lp > 5, "Laney presence adds %g dB", lp);
        auto m = open ("29 Sunn Model T.solder"); const double mw = idle (m, 42); auto mv = dc (*m.c);      // Sunn's voltage chart, no signal
        struct { const char* part; int pin; double volts; } chart[] = { {"V1A",0,227},{"V1B",0,232},{"V1A",2,1.71},{"V2A",0,203},{"V2A",2,1.3},{"V2B",2,205},{"V3A",0,271},{"V3B",0,251},{"V3A",2,38},{"V4",0,507},{"V4",3,504},{"V4",1,-53},{"C18",0,519},{"C19",0,419},{"C20",0,351} };
        for (auto& q : chart) { const double x = mv[std::to_string (pin (m, q.part, q.pin))]; std::printf ("  Model T %-4s %-8s factory %7.2f  model %7.2f  (%+.1f%%)\n", q.part, partDef (m.s.parts[(size_t) m.s.findPart (q.part)].type).pins[(size_t) q.pin].name, q.volts, x, 100 * (x / q.volts - 1)); CHECK (std::abs (x / q.volts - 1) < 0.08, "Model T %s pin %d", q.part, q.pin); }
        const auto plate = tone (m, 440, 0.02, pin (m, "T1", 4)).first, tap = tone (m, 440, 0.02, pin (m, "T1", 3)).first; const double share = std::real (tap / plate); CHECK (std::abs (share - 0.4) < 0.03, "Model T screens follow %g of the plates", share); const double mp = fb (m, "Presence", 6000); CHECK (mp > 5, "Model T presence adds %g dB", mp);
        std::printf ("  idle: 2555 %.1f W, Laney %.1f W, Model T %.1f W a tube | 2555 lead %+.0f dB over rhythm, low power %+.1f dB | presence %+.1f and %+.1f dB | screens at %.2f of the plates\n", jw, lw, mw, lead - rhythm, low - full, lp, mp, share);
    }
    if (mine())
    {   // Bucket brigade: a steady clock voltage gives the delay it's set to, and a moving one shifts the pitch
        BucketClock k; k.v1 = 3; k.d1 = 7e-3; k.v2 = 9; k.d2 = 3e-3; k.shortest = 1e-3; k.longest = 9e-3;
        for (double v : { 3.0, 6.0, 9.0 }) { BucketBrigade b; b.prepare (96000, k, 10); int at = -1; double top = 0; for (int i = 0; i < 4800; ++i) { const double y = b.process (std::exp (-0.5 * std::pow ((i - 1000) / 8.0, 2)), v); if (y > top) { top = y; at = i; } } const double ms = (at - 1000) / 96.0; CHECK (std::abs (ms - k.delay (v) * 1000) < 0.03 && top > 0.98, "bucket brigade at %g V: %g ms, wanted %g, peak %g", v, ms, k.delay (v) * 1000, top); }
        BucketBrigade b; b.prepare (96000, k, 10); int up = 0; double last = 0; for (int i = 0; i < 96000; ++i) { const double y = b.process (0.5 * std::sin (6.283185307179586 * 1000 * i / 96000), 3 + 6.0 * i / 96000); if (i >= 24000 && i < 72000) up += last < 0 && y >= 0; last = y; } CHECK (std::abs (up / 0.5 - 1004) < 3, "bucket brigade: a delay shrinking by 4 ms a second turns 1000 Hz into %g", up / 0.5);
    }
    if (mine())
    {   // JC-120: two outputs that match until the chorus is on, then a dry left and a right that arrives late by a slowly moving time
        auto s = load ("22 Roland JC-120.solder"); std::vector<Diagnostic> d; auto c = Circuit::build (s, d); CHECK (s.stereo() && c->stereo(), "JC-120 isn't stereo");
        auto set = [&] (const char* n, double x) { for (size_t k = 0; k < c->controls().size(); ++k) if (c->controls()[k].label == n) c->setControl ((int) k, x); };
        auto pin = [&] (const char* p, int i) { return c->netlist().pinNet[(size_t) s.findPart (p)][(size_t) i]; };
        c->prepare (96000); c->warmUp(); set ("Reverb", 0); set ("Chorus", 0); set ("Volume", 0.2); c->applyControls(); auto v = dc (*c);
        for (auto* q : { "Q26", "Q27" }) { const double x = v[std::to_string (pin (q, 2))]; CHECK (x > 10 && x < 14, "JC-120 %s sits at %g V", q, x); }
        // Phase of a 200 Hz tone on each side, every 10 ms: the delay between them
        auto phase = [&] (double secs, double& ratio) { std::vector<double> ms; double prev = 0, turn = 0, el = 0, er = 0; int i = 0; for (int n = 0; n < (int) (secs * 100); ++n) { std::complex<double> l, r; for (int k = 0; k < 960; ++k, ++i) { const double w = 6.283185307179586 * 200 * i / 96000, y = c->process (0.02 * std::sin (w)), z = c->right(); const auto e = std::polar (1.0, -w); l += y * e; r += z * e; el += y * y; er += z * z; } double p = std::arg (r / l) + turn; while (p - prev > 3.14159) { p -= 6.2831853; turn -= 6.2831853; } while (p - prev < -3.14159) { p += 6.2831853; turn += 6.2831853; } prev = p; ms.push_back (-p / (6.2831853 * 200) * 1000); } ratio = std::sqrt (er / el); return ms; };
        double ratio = 0; auto off = phase (0.2, ratio); CHECK (std::abs (ratio - 1) < 0.03 && std::abs (off.back()) < 0.05, "JC-120 with chorus off: right is %g of left, %g ms late", ratio, off.back());
        set ("Chorus", 1); c->applyControls(); phase (0.5, ratio); const auto on = phase (6, ratio); const auto [lo, hi] = std::minmax_element (on.begin(), on.end()); const double mid = (*lo + *hi) / 2; int first = -1, latest = 0, n = 0; for (int i = 1; i < (int) on.size(); ++i) if (on[(size_t) i - 1] < mid && on[(size_t) i] >= mid) { if (first < 0) first = i; latest = i; ++n; }
        const double hz = n > 1 ? (n - 1) * 100.0 / (latest - first) : 0; CHECK (*hi - *lo > 3 && *hi - *lo < 6.5 && hz > 0.3 && hz < 1, "JC-120 chorus moves by %g ms at %g Hz", *hi - *lo, hz); CHECK (ratio > 0.5 && ratio < 2, "JC-120 chorus is %g times as loud as the dry side", ratio);
        // Clean at half power, and out of steam near the rated 60 W into 8 ohm
        set ("Chorus", 0); c->applyControls(); auto drive = [&] (double a, double& thd) { double e = 0; std::complex<double> t; for (int i = 0; i < 28800; ++i) { const double w = 6.283185307179586 * 400 * i / 96000, y = c->process (a * std::sin (w)); if (i >= 9600) { e += y * y; t += y * std::polar (1.0, -w); } } const double all = e / 19200, tone = 2 * std::norm (t / 19200.0); thd = 100 * std::sqrt (std::max (0.0, all - tone) / tone); return all / 8; };
        double thd = 0, loud = 0; const double half = drive (0.2, thd); drive (0.6, loud); CHECK (half > 20 && thd < 1 && loud > 5, "JC-120: %g W at %g%%, then %g%%", half, thd, loud);
        std::printf ("  JC-120: chorus moves by %.1f ms at %.2f Hz; %.0f W per speaker at %.2f%% distortion\n", *hi - *lo, hz, half, thd);
    }
    if (mine())
    {   // A stereo amp's speakers heard one side at a time add up to the whole cabinet
        for (int preset : { 1, 2, 3 }) { const CabinetModel c (cabinetPresets()[(size_t) preset].spec, 48000, 2048); const MicPlacement q { 0, { -0.1, 0.02, 0.05 }, 10 }; const auto all = c.micSignal (q, 0), l = c.micSignal (q, 0, -1), r = c.micSignal (q, 0, 1); double e = 0, w = 0; for (size_t i = 0; i < all.size(); ++i) { e += std::norm (all[i] - l[i] - r[i]); w += std::norm (all[i]); } CHECK (e < 1e-20 * w, "%s: left and right don't add up", cabinetPresets()[(size_t) preset].name); }
    }
    if (mine())
    {   // Soldano SLO-100: the voltages on the drawing, and at ampbooks.com for the preamp plates (plate to cathode plus bias)
        auto s = load ("12 Soldano SLO-100.solder"); std::vector<Diagnostic> d; auto c = Circuit::build (s, d); auto pin = [&] (const char* p, int i) { return c->netlist().pinNet[(size_t) s.findPart (p)][(size_t) i]; };
        c->prepare (96000); c->warmUp(); auto v = dc (*c); std::printf ("  SLO-100");
        struct { const char* part; int pin; double volts; } chart[] = { {"C26",0,497},{"C30",0,495},{"C32",0,378},{"C33",0,350},{"C34",0,359},{"V1B",0,177.5},{"V2A",0,242},{"V2B",0,340},{"V3B",0,177.5},{"V4B",0,201.8} };
        for (auto& q : chart) { const double x = v[std::to_string (pin (q.part, q.pin))]; std::printf (" %s %.0f/%.0f V", q.part, x, q.volts); CHECK (std::abs (x / q.volts - 1) < 0.07, "SLO-100 %s: %g V, published %g", q.part, x, q.volts); }
        auto set = [&] (const char* n, double x) { bool found = false; for (size_t k = 0; k < c->controls().size(); ++k) if (c->controls()[k].label == n) { c->setControl ((int) k, x); found = true; } CHECK (found, "SLO-100 has no %s", n); c->applyControls(); };
        auto level = [&] (double hz, int net) { double re = 0, im = 0; for (int i = 0; i < 38400; ++i) { c->process (0.0002 * std::sin (6.283185307179586 * hz * i / 96000)); if (i >= 19200) { const double w = 6.283185307179586 * hz * i / 96000, y = c->probe (net); re += y * std::sin (w); im += y * std::cos (w); } } return 20 * std::log10 (std::sqrt (re * re + im * im)); };
        // Channels: each gain knob works on its own channel only (0.5 dB, because both pots load the first stage), and Overdrive has far more gain
        const int last = pin ("V3B", 1), out = pin ("OUT1", 0); set ("OD Gain", 0.5); set ("Normal Gain", 0.5);
        const double od = level (750, last); set ("Normal Gain", 0); const double odN = level (750, last); set ("Normal Gain", 0.5); set ("OD Gain", 0); const double odOff = level (750, last); CHECK (std::abs (od - odN) < 1 && od - odOff > 15, "SLO-100 overdrive gains: %g %g %g dB", od, odN, odOff);
        set ("Overdrive", 0); const double clean = level (750, last); set ("OD Gain", 1); CHECK (std::abs (level (750, last) - clean) < 0.5, "SLO-100 overdrive leaks into Normal"); set ("Crunch", 1); const double crunch = level (750, last); CHECK (od - clean > 40 && crunch - clean > 15 && crunch - clean < 30, "SLO-100 gain: overdrive %g, clean %g, crunch %g dB", od, clean, crunch);
        const double dark = level (5000, last); set ("Bright", 1); CHECK (level (5000, last) - dark > 3, "SLO-100 bright switch");
        // Power amp: depth lifts the lows and presence the highs, by taking away feedback there
        set ("Depth", 0); const double lo = level (80, out); set ("Depth", 1); const double depth = level (80, out) - lo; set ("Presence", 0); const double hi = level (5000, out); set ("Presence", 1); const double pres = level (5000, out) - hi; CHECK (depth > 2 && depth < 15 && pres > 2 && pres < 15, "SLO-100 depth %g dB, presence %g dB", depth, pres);
        std::printf ("\n  SLO-100: overdrive %+.0f dB and crunch %+.0f dB over clean, depth %+.1f dB at 80 Hz, presence %+.1f dB at 5 kHz\n", od - clean, crunch - clean, depth, pres);
    }
    if (mine())
    {   // Bassman and its British relatives: voltages printed on the drawings (Fender allows 20 %), and feedback that really is negative
        struct Reading { const char* part; int pin; double volts, within; }; struct Amp { const char* file; const char* feedback; std::vector<Reading> chart; };
        const Amp amps[] = {
            { "13 Fender Bassman 5F6-A.solder", "R22", { {"C14",0,432,.1},{"C16",0,430,.1},{"C17",0,385,.1},{"C18",0,325,.1},{"V1A",0,150,.1},{"V1A",2,2.5,.1},{"V2A",0,180,.1},{"V2B",2,180,.1},{"V3A",0,235,.1},{"V3B",0,230,.1},{"V4",1,-48,.1} } },
            { "14 Marshall JTM45.solder", "R22", { {"C15",0,450,.1},{"C16",0,440,.1},{"C17",0,380,.1},{"C18",0,310,.1},{"V1A",0,220,.1},{"V1A",2,1.6,.1},{"V2A",0,190,.1},{"V2B",2,190,.1},{"V3A",0,250,.1},{"V3B",0,250,.1},{"V3A",2,40,.1} } },
            { "15 Marshall 1987 50 W Plexi.solder", "R22", { {"C17",0,320,.1},{"C18",0,275,.1} } },
            { "16 Hiwatt DR103.solder", "R28", { {"V5",1,-38,.15},{"V2A",0,140,.25},{"V1A",0,160,.4} } },
            { "17 Orange OR120.solder", "R18", {} } };
        for (auto& a : amps)
        {
            auto s = load (a.file); std::vector<Diagnostic> d; auto c = Circuit::build (s, d); if (! c) { CHECK (false, "%s", a.file); continue; } c->prepare (96000); c->warmUp(); auto v = dc (*c, 0.25);
            for (auto& q : a.chart) { const double x = v[std::to_string (c->netlist().pinNet[(size_t) s.findPart (q.part)][(size_t) q.pin])]; std::printf ("  %.8s %-4s %-8s drawing %6.1f  model %7.2f  (%+.1f%%)\n", a.file + 3, q.part, partDef (s.parts[(size_t) s.findPart (q.part)].type).pins[(size_t) q.pin].name, q.volts, x, 100 * (x / q.volts - 1)); CHECK (std::abs (x / q.volts - 1) < q.within, "%s %s pin %d is %g V", a.file, q.part, q.pin, x); }
            std::vector<TubeReading> tubes; c->tubeReadings (tubes); for (auto& t : tubes) CHECK (t.dissipation < t.maxDissipation, "%s: %s idles at %.1f W of %.0f", a.file, t.part.c_str(), t.dissipation, t.maxDissipation);
            const auto& mains = c->netlist().pinNet[(size_t) s.findPart ("T1")]; CHECK (mains[0] != mains[2] && mains[1] != mains[2], "%s: half the high-voltage winding is shorted", a.file);
            double late = 0; for (int i = 0; i < 96000 * 3; ++i) { const double y = c->process (i < 24000 ? 0.8 * std::sin (6.283185307179586 * 82 * i / 96000) : 0); if (i >= 96000 * 2) late = std::max (late, std::abs (y)); } CHECK (late < 1, "%s still puts out %g V two seconds after a loud note", a.file, late);
            c->prepare (96000); c->warmUp();
            auto q = s; q.parts[(size_t) q.findPart (a.feedback)].params["value"] = "100M"; auto o = Circuit::build (q, d); double level[2]; int k = 0;
            for (auto* x : { c.get(), o.get() }) { x->prepare (96000); x->warmUp(); double e = 0; for (int i = 0; i < 19200; ++i) { const double y = x->process (0.0005 * std::sin (6.283185307179586 * 440 * i / 96000)); if (i >= 9600) e += y * y; } level[k++] = 10 * std::log10 (e); }
            std::printf ("  %.8s feedback takes off %.1f dB\n", a.file + 3, level[1] - level[0]); CHECK (level[1] - level[0] > 2 && level[1] - level[0] < 40, "%s: feedback changes the gain by %g dB", a.file, level[0] - level[1]);
        }
    }
    if (mine())
    {   // The 2203ZW: 6550s that idle at a sane power and hit the data sheet's currents, on negative feedback, with everything but the listed parts as in the 2203
        auto stock = load ("04 Marshall JCM800 2203.solder"), s = load ("23 Marshall JCM800 2203 Zakk Wylde.solder"); std::string changed; CHECK (s.parts.size() == stock.parts.size() && s.wires.size() == stock.wires.size(), "2203ZW and 2203 drawings differ");
        for (size_t i = 0; i < std::min (s.parts.size(), stock.parts.size()); ++i) { auto a = s.parts[i].params, b = stock.parts[i].params; a.erase ("set"); b.erase ("set"); if (a != b) changed += s.parts[i].name + " "; } CHECK (changed == "R24 R25 V4 V5 V6 V7 LS1 OUT1 R30 ", "2203ZW changes %s", changed.c_str());
        std::vector<Diagnostic> d; double level[2]; int k = 0;
        for (auto* value : { "", "100M" })
        {
            auto q = s; if (*value) q.parts[(size_t) q.findPart ("R22")].params["value"] = value; auto c = Circuit::build (q, d); c->prepare (96000); c->warmUp();
            if (! *value) { std::vector<TubeReading> tubes; c->tubeReadings (tubes); int power = 0; for (auto& t : tubes) if (t.maxDissipation == 42) { ++power; CHECK (t.dissipation > 15 && t.dissipation < 30, "2203ZW %s idles at %.1f W", t.part.c_str(), t.dissipation); } CHECK (power == 4, "2203ZW has %d 6550s", power); }
            double e = 0; for (int i = 0; i < 19200; ++i) { const double y = c->process (0.0002 * std::sin (6.283185307179586 * 440 * i / 96000)); if (i >= 9600) e += y * y; } level[k++] = 10 * std::log10 (e);
        }
        std::printf ("  2203ZW: feedback takes off %.1f dB\n", level[1] - level[0]); CHECK (level[1] - level[0] > 2 && level[1] - level[0] < 20, "2203ZW: feedback changes the gain by %g dB", level[0] - level[1]);
        const DeviceModel* m = nullptr; for (auto& x : modelLibrary()) if (x.name == "6550") m = &x; CHECK (m, "no 6550"); if (m)
            for (auto& p : { std::array<double, 4> { 250, 250, -14, 140 }, { 400, 225, -16.5, 87 }, { 400, 270, -23, 85 }, { 450, 310, -29.5, 75 }, { 600, 300, -32.5, 50 } })
            { const double kp = m->get ("kp"), e = p[1] / kp * std::log1p (std::exp (kp * (1 / m->get ("mu") + p[2] / p[1]))), ip = 2000 * std::pow (e, m->get ("ex")) / m->get ("kg1") * std::atan (p[0] / m->get ("kvb")) * (1 + m->get ("lam") * p[0]); CHECK (std::abs (ip / p[3] - 1) < 0.05, "6550 at %g/%g/%g V draws %g mA, data sheet %g", p[0], p[1], p[2], ip, p[3]); }
    }
    if (mine())
    {   // Rotary switch: the Orange's F.A.C. must take out more bass at each of its six positions, and the setting is saved with the amp
        auto s = load ("17 Orange OR120.solder"); std::vector<Diagnostic> d; auto c = Circuit::build (s, d); std::vector<int> fac; for (size_t k = 0; k < c->controls().size(); ++k) if (c->controls()[k].label == "F.A.C.") { fac.push_back ((int) k); CHECK (c->controls()[k].steps == 6 && c->controls()[k].defaultValue == 0, "F.A.C. contact set-up"); } CHECK (fac.size() == 5, "F.A.C. has %d contacts", (int) fac.size());
        auto level = [] (Circuit& a, double hz) { double e = 0; for (int i = 0; i < 28800; ++i) { const double y = a.process (0.001 * std::sin (6.283185307179586 * hz * i / 96000)); if (i >= 19200) e += y * y; } return 10 * std::log10 (e / 9600); };
        c->prepare (96000); c->warmUp(); double last = 1e9; std::printf ("  F.A.C. at 100 Hz:"); for (int pos = 0; pos < 6; ++pos) { for (int k : fac) c->setControl (k, pos / 5.0); c->applyControls(); const double x = level (*c, 100); std::printf (" %.1f", x); CHECK (x < last - 1.5, "F.A.C. position %d: %g dB after %g", pos + 1, x, last); last = x; } std::puts (" dB");
        for (auto& p : s.parts) if (p.get ("knob") == "F.A.C.") p.params["pos"] = "6"; Schematic r; std::string e; CHECK (Schematic::fromText (s.toText(), r, e), "%s", e.c_str()); auto b = Circuit::build (r, d); b->prepare (96000); b->warmUp(); CHECK (std::abs (level (*b, 100) - last) < 0.2, "saved F.A.C. position isn't used");
        Part plain; plain.type = PartType::Switch; CHECK (SwitchSetting (plain).steps == 2 && SwitchSetting (plain).threshold == 0.5 && SwitchSetting (plain).value == 0, "plain switch"); plain.params["set"] = "closed"; CHECK (SwitchSetting (plain).value == 1, "closed switch");
    }
    if (mine())
    {   // The amps from the 5150 on: voltages from the drawings (5150: plate and bias as owners measure them), and what their channel and mode switches do
        struct Q { const char* part; int pin; double volts; }; struct Amp { const char *file, *what, *feedback; double tolerance; std::vector<Q> chart; };
        const std::vector<Amp> amps { { "18 Peavey 5150.solder", "5150", "R56", 0.05, { {"V5",0,487},{"V5",1,-55} } },
            { "19 Fender Twin Reverb AB763.solder", "Twin", "R67", 0.2, { {"C60",0,460},{"C62",0,450},{"C63",0,410},{"V7",1,-52},{"V6A",0,245},{"V6B",0,235},{"V1A",0,270} } },
            { "20 Matchless DC-30.solder", "DC-30", nullptr, 0.05, { {"C23",0,350},{"C24",0,338},{"C25",0,308},{"C26",0,317},{"C27",0,319},{"C28",0,320} } },
            { "21 Mesa Boogie Dual Rectifier.solder", "Rectifier", "R275", 0.05, { {"C30",0,460},{"C31",0,454},{"C32",0,422},{"C33",0,406},{"C34",0,402},{"V7",1,-51},{"V1A",0,200},{"V2A",0,280},{"V2B",0,384},{"V3A",0,213},{"V3B",2,216},{"V5B",0,280},{"V5A",0,280} } },
            { "30 Dumble Overdrive Special.solder", "Dumble", "R28", 0.06, { {"C22",0,465},{"C23",0,458},{"C24",0,433},{"C25",0,361},{"C26",0,323},{"V4",1,-40.7},{"V1B",0,206},{"V1A",0,209.6},{"V2A",0,227.5},{"V2B",0,229},{"V3A",0,317},{"V3B",0,303},{"V3A",2,60.9},{"V2A",2,2.03},{"V2B",2,2.03} } },
            { "31 Trainwreck Express.solder", "Express", "R16", 0.05, { {"C14",0,410},{"V4",1,-30} } },
            { "32 Bogner Ecstasy.solder", "Ecstasy", "R43", 0.05, { {"C37",0,415},{"C38",0,400},{"C39",0,265},{"C40",0,256},{"C41",0,240},{"V6",1,-36} } },
            { "33 Diezel VH4.solder", "VH4", "R60", 0.05, { {"C37",0,463},{"C38",0,460},{"C39",0,380},{"C40",0,367} } },
            { "34 Fender Super Reverb AB763.solder", "Super", "R67", 0.2, { {"C60",0,460},{"C61",0,460},{"C62",0,450},{"C63",0,410},{"V7",1,-52},{"V6A",0,230},{"V6B",0,230},{"V6A",2,106},{"V1A",0,270} } },
            { "35 Vox AC15.solder", "AC15", nullptr, 0.2, { {"C40",0,325},{"C41",0,315},{"C20",0,210},{"V1",0,90},{"V2A",0,220},{"V5B",0,190},{"V5B",2,22},{"V6A",0,80},{"V7B",0,200} } },
            { "36 Friedman BE-100.solder", "BE-100", "R50", 0.05, { {"C37",0,470},{"V5",1,-43} } },    // as owners measure them: the drawing has none
            { "37 Supro Thunderbolt S6420.solder", "Supro", nullptr, 0.15, { {"C10",0,380},{"C11",0,370},{"C12",0,330},{"C13",0,230} } },
            { "38 Two-Rock Signature 83.solder", "Two-Rock", "R52", 0.08, { {"C40",0,449},{"C41",0,449},{"C42",0,437},{"C43",0,369},{"C44",0,364},{"C46",0,330},{"V1A",0,228.8},{"V1B",0,262},{"V2A",0,230.8},{"V2B",0,236.7},{"V4B",0,235.6},{"V5A",0,305.7},{"V5B",0,301.5},{"V6",1,-46.5} } },    // supplies as an owner measured a sister amp, the rest from the netlist it's drawn after
            { "40 Tone King Imperial MK II.solder", "Imperial", nullptr, 0.05, { {"C62",0,350},{"C60",0,430} } } };    // what a builder of the circuit reports: the drawing has none
        for (auto& a : amps)
        {
            const std::string amp = a.what; auto s = load (a.file); std::vector<Diagnostic> d; auto c = Circuit::build (s, d); auto pin = [&] (const char* p, int i) { return c->netlist().pinNet[(size_t) s.findPart (p)][(size_t) i]; };
            auto set = [&] (const char* n, double x) { for (size_t k = 0; k < c->controls().size(); ++k) if (c->controls()[k].label == n) c->setControl ((int) k, x); c->applyControls(); };
            auto level = [&] (double hz, int net) { double re = 0, im = 0; for (int i = 0; i < 67200; ++i) { const double w = 6.283185307179586 * hz * i / 96000, x = c->process (0.0002 * std::sin (w)), y = net < 0 ? x : c->probe (net); if (i >= 48000) { re += y * std::sin (w); im += y * std::cos (w); } } return 20 * std::log10 (std::max (1e-12, std::sqrt (re * re + im * im))); };
            const auto& mains = c->netlist().pinNet[(size_t) s.findPart ("T1")]; CHECK (mains[0] != mains[1] && mains[1] != mains[2] && mains[0] != mains[2], "%s: the high-voltage winding is shorted", a.what);
            c->prepare (96000); if (amp == "Rectifier") set ("Red channel", 0);     // Orange has the power amp feedback, Red doesn't
            c->warmUp(); double late = 0; for (int i = 0; i < 96000 * 3; ++i) { const double y = c->process (i < 24000 ? 0.8 * std::sin (6.283185307179586 * 82 * i / 96000) : 0); if (i >= 96000 * 2) late = std::max (late, std::abs (y)); } CHECK (late < 1, "%s still puts out %g V two seconds after a loud note", a.what, late);
            if (a.feedback)
            {
                const double closed = level (440, -1); auto q = s; q.parts[(size_t) q.findPart (a.feedback)].params["value"] = "100M"; auto keep = std::move (c); c = Circuit::build (q, d); c->prepare (96000); if (amp == "Rectifier") set ("Red channel", 0); c->warmUp();
                const double open = level (440, -1); c = std::move (keep); std::printf ("  %s: feedback takes off %.1f dB\n", a.what, open - closed); CHECK (open - closed > 1.5 && open - closed < 20, "%s: feedback changes the gain by %g dB", a.what, closed - open);
            }
            if (amp == "Rectifier") set ("Red channel", 1);
            c->prepare (96000); c->warmUp(); auto v = dc (*c);
            for (auto& q : a.chart) { const double x = v[std::to_string (pin (q.part, q.pin))]; std::printf ("  %-9s %-4s %-8s drawing %6.1f  model %7.2f  (%+.1f%%)\n", a.what, q.part, partDef (s.parts[(size_t) s.findPart (q.part)].type).pins[(size_t) q.pin].name, q.volts, x, 100 * (x / q.volts - 1)); CHECK (std::abs (x / q.volts - 1) < a.tolerance, "%s %s pin %d is %g V, wanted %g", a.what, q.part, q.pin, x, q.volts); }
            std::vector<TubeReading> tubes; c->tubeReadings (tubes); if (const int number = std::atoi (a.file); number >= 30 && number <= 33) for (auto& q : tubes) CHECK (q.dissipation < q.maxDissipation, "%s: %s idles at %.1f W of %.0f", a.what, q.part.c_str(), q.dissipation, q.maxDissipation);
            if (amp == "Dumble") { const double clean = level (750, -1); set ("Drive", 1); CHECK (std::abs (level (750, -1) - clean) < 0.5, "Dumble: Drive works while Overdrive is off"); set ("Drive", 0.6); set ("Overdrive", 1); const double od = level (750, -1); set ("Master", 0); const double same = level (750, -1); std::printf ("  Dumble: overdrive %+.0f dB over clean\n", od - clean); CHECK (od - clean > 10 && std::abs (same - od) < 1, "Dumble overdrive adds %g dB, and Master changes it by %g dB", od - clean, same - od); }
            if (amp == "Express") { double last = -1e9; set ("Volume", 0.3); for (double x : { 0.0, 0.5, 1.0 }) { set ("Bright", x); const double hi = level (3000, -1) - level (150, -1); CHECK (hi > last + 1, "Express bright position %g: %g dB after %g", x, hi, last); last = hi; } }
            if (amp == "Ecstasy")
            {   // each channel has its own gain and volume, the drive channels share tone controls, and Boost and Structure add gain
                const char* names[] = { "Clean", "Blue", "Red" }; double base[3];
                for (int k = 0; k < 3; ++k) { set ("Channel", k / 2.0); base[k] = level (750, -1); for (int j = 0; j < 3; ++j) for (auto* knob : { " Gain", " Volume" }) { const std::string n = std::string (names[j]) + knob; set (n.c_str(), 0); const double lost = base[k] - level (750, -1); set (n.c_str(), knob[1] == 'G' ? (j ? 0.6 : 0.5) : j == 0 ? 0.5 : j == 1 ? 0.3 : 0.25); CHECK (j == k ? lost > 15 : std::abs (lost) < 0.5, "Ecstasy %s: %s takes off %g dB", names[k], n.c_str(), lost); } }
                set ("Structure", 0); const double low = level (750, -1); set ("Structure", 1); set ("Boost", 1); const double high = level (750, -1); std::printf ("  Ecstasy: clean %.0f, blue %.0f, red %.0f dB; structure %+.1f dB, boost %+.1f dB\n", base[0], base[1], base[2], base[2] - low, high - base[2]); CHECK (base[1] > base[0] + 5 && base[2] > base[1] + 5 && base[2] > low + 2 && high > base[2] + 5, "Ecstasy gains: %g %g %g %g %g dB", base[0], base[1], base[2], low, high);
            }
            if (amp == "VH4")
            {
                double base[4], gain[] = { 0.5, 0.6, 0.6, 0.6 }, volume[] = { 0.6, 0.35, 0.3, 0.3 };
                for (int k = 0; k < 4; ++k) { set ("Channel", k / 3.0); base[k] = level (750, -1); for (int j = 0; j < 4; ++j) for (bool g : { true, false }) { const std::string n = (g ? "Gain " : "Volume ") + std::to_string (j + 1); set (n.c_str(), 0); const double lost = base[k] - level (750, -1); set (n.c_str(), g ? gain[j] : volume[j]); CHECK (j == k ? lost > 15 : std::abs (lost) < 0.7, "VH4 channel %d: %s takes off %g dB", k + 1, n.c_str(), lost); } }
                std::printf ("  VH4: channels at %.0f, %.0f, %.0f and %.0f dB\n", base[0], base[1], base[2], base[3]); CHECK (base[1] > base[0] + 5 && base[2] > base[1] && base[3] > base[2], "VH4 gains: %g %g %g %g dB", base[0], base[1], base[2], base[3]);
                for (auto* n : { "Gain 4", "Volume 4", "Master", "Deep", "Presence", "Bass", "Middle", "Treble" }) set (n, 1); double howl = 0; for (int i = 0; i < 96000 * 3; ++i) { const double y = c->process (i < 9600 ? 0.01 * std::sin (6.283185307179586 * 142 * i / 96000) : 0); if (i > 192000) howl = std::max (howl, std::abs (y)); } CHECK (howl < 1, "VH4 howls at %g V with everything on 10", howl);
            }
            if (amp == "5150") { set ("Lead Gain", 0.5); set ("Rhythm Gain", 0.5); set ("Lead Volume", 0.3); set ("Rhythm Volume", 0.3); set ("Ultra", 1); const double lead = level (750, -1); set ("Ultra", 0); const double rhythm = level (750, -1); std::printf ("  5150: lead %+.0f dB over rhythm\n", lead - rhythm); CHECK (lead - rhythm > 10, "5150 lead only adds %g dB", lead - rhythm); }
            if (amp == "Twin" || amp == "Super") { set ("Reverb", 0); set ("Volume", 0); set ("Normal volume", 0.5); const double off = level (400, pin ("V1B", 0)); set ("Normal channel", 1); const double on = level (400, pin ("V1B", 0)); CHECK (on > off + 25, "%s normal channel: %.1f dB on, %.1f dB off", a.what, on, off); }
            if (amp == "AC15")
            {   // the Vib/Trem channel bends the pitch, or with Tremolo on changes the volume; and Brilliance takes out bass
                const double full = level (100, -1) - level (3000, -1); set ("Brilliance", 1); const double thin = level (100, -1) - level (3000, -1); CHECK (full - thin > 6, "AC15 Brilliance takes out %g dB of bass", full - thin); set ("Brilliance", 0);
                auto wobble = [&] { double phase = 0, last = 0, sw = 0, lo = 1e9, hi = -1e9, slow = 1e9, fast = -1e9; bool started = false; Cpx sum = 0; const int bin = 960;     // volume (dB) and pitch (cents) over 100 Hz slices of a 400 Hz note
                    for (int i = 0; i < 96000 * 3; ++i) { const double w = 6.283185307179586 * 400 * i / 96000, y = c->process (0.002 * std::sin (w)); if (i < 96000 * 2) continue; sum += y * Cpx (std::cos (w), -std::sin (w)); if ((i + 1) % bin) continue;
                        const double db = 20 * std::log10 (std::abs (sum)); phase = std::arg (sum); if (started) { const double turn = std::remainder (phase - last, 6.283185307179586) * 100 / 6.283185307179586, cents = 1731 * turn / 400; slow = std::min (slow, cents); fast = std::max (fast, cents); } last = phase; started = true; lo = std::min (lo, db); hi = std::max (hi, db); sum = 0; }
                    sw = hi - lo; return std::pair (sw, fast - slow); };
                const double dry = level (400, -1); set ("Vib/Trem channel", 1); const double wet = level (400, -1); CHECK (std::abs (wet - dry) < 40 && wet > -80, "AC15 Vib/Trem channel: %g dB, Normal %g dB", wet, dry);
                const auto [volume, pitch] = wobble(); set ("Tremolo", 1); const auto [volume2, pitch2] = wobble(); set ("Vibrato", 0); for (int i = 0; i < 96000 * 2; ++i) c->process (0); const auto [volume3, pitch3] = wobble();
                std::printf ("  AC15: vibrato %.1f dB and %.0f cents, tremolo %.1f dB and %.0f cents, off %.1f dB\n", volume, pitch, volume2, pitch2, volume3); CHECK (pitch > 15 && volume < 5, "AC15 vibrato"); CHECK (volume2 > 8 && pitch2 < pitch / 2, "AC15 tremolo"); CHECK (volume3 < 0.5 && pitch3 < 3, "AC15 vibrato off");
            }
            if (amp == "BE-100")
            {
                auto tilt = [&] { return level (100, -1) - level (1500, -1); }; const double be = level (750, -1), flat = tilt(); set ("C45", 1); const double c45 = level (750, -1); set ("C45", 0); set ("Fat", 1); const double fat = tilt(); set ("Fat", 0); set ("HBE", 1); const double hbe = level (750, -1); set ("HBE", 0);
                std::printf ("  BE-100: HBE %+.0f dB, C45 %+.1f dB, bass with Fat %+.1f dB\n", hbe - be, c45 - be, fat - flat); CHECK (hbe - be > 6 && c45 > be + 2 && fat > flat + 3, "BE-100 switches");
                set ("Clean channel", 1); const double clean = level (750, -1); set ("Gain", 0); set ("Master", 0); const double same = level (750, -1); CHECK (clean < be - 6 && std::abs (clean - same) < 0.5, "BE-100 clean %g dB under BE, %g dB with the other channel down", be - clean, same - clean);
                set ("Clean Volume", 0.3); double last = -1e9; for (double x : { 0.5, 1.0, 0.0 }) { set ("Clean Bright", x); const double top = level (5000, -1) - level (400, -1); CHECK (top > last + 1, "BE-100 clean bright at %g: %g dB after %g dB", x, top, last); last = top; }     // off, 100p, 220p
            }
            if (amp == "Two-Rock")
            {   // the lead channel adds gain and its trimmer path is dead in clean, every tone switch does its job, and 35 W is really a lower supply
                const double clean = level (750, -1); set ("Lead gain", 0); CHECK (std::abs (level (750, -1) - clean) < 0.2, "Two-Rock: Lead gain works while Lead is off"); set ("Lead gain", 0.6); set ("Lead", 1); const double lead = level (750, -1); set ("Lead", 0); CHECK (lead - clean > 10, "Two-Rock lead adds %g dB", lead - clean);
                auto adds = [&] (const char* n, double hz) { const double a = level (hz, -1); set (n, 1); const double b = level (hz, -1); set (n, 0); return b - a; };
                const double bright = adds ("Bright", 4000), mid = adds ("Mid boost", 400), deep = adds ("Deep", 100), eq = adds ("EQ 2", 400); std::printf ("  Two-Rock: lead %+.0f dB, bright %+.1f at 4 kHz, mid boost %+.1f and EQ 2 %+.1f at 400 Hz, deep %+.1f at 100 Hz\n", lead - clean, bright, mid, eq, deep);
                CHECK (bright > 1 && mid > 1 && std::abs (eq) > 1 && std::abs (deep) > 0.5, "Two-Rock switches: %g %g %g %g dB", bright, mid, eq, deep);
                set ("35 W", 1); c->warmUp(); auto low = dc (*c); const double ht = low[std::to_string (pin ("C41", 0))], bias = low[std::to_string (pin ("V6", 1))]; std::printf ("  Two-Rock at 35 W: %.0f V, bias %.1f V\n", ht, bias); CHECK (std::abs (ht / 390 - 1) < 0.05 && std::abs (bias / -41 - 1) < 0.05, "Two-Rock at 35 W: %g V and %g V", ht, bias);
            }
            if (amp == "Imperial")
            {   // each channel has its own volume, Mid-Bite adds gain and mids, the tremolo pulses only when it's on, and the reverb's bare coil doesn't howl
                set ("Reverb", 0); const double rhythm = level (750, -1); set ("Lead Volume", 0); const double same = level (750, -1); set ("Rhythm Volume", 0); const double off = level (750, -1); set ("Lead Volume", 0.6); set ("Lead", 1); const double lead = level (750, -1);
                set ("Mid-Bite", 0.1); const double low = level (80, -1), mid = level (750, -1); set ("Mid-Bite", 0.9); const double low2 = level (80, -1), mid2 = level (750, -1); std::printf ("  Imperial: lead %+.0f dB, Mid-Bite %+.1f dB at 750 Hz and %+.1f at 80 Hz\n", lead - rhythm, mid2 - mid, low2 - low);
                CHECK (std::abs (same - rhythm) < 0.5 && rhythm - off > 40 && lead - rhythm > 10, "Imperial channels: %g %g %g %g dB", rhythm, same, off, lead); CHECK (mid2 - mid > 8 && mid2 - mid > low2 - low + 6, "Imperial Mid-Bite: %g and %g dB", mid2 - mid, low2 - low);
                auto pulse = [&] { double lo = 1e9, hi = 0, e = 0; for (int i = 0; i < 96000 * 4; ++i) { const double y = c->process (0.01 * std::sin (6.283185307179586 * 400 * i / 96000)); e += y * y; if (i % 2400 == 2399) { if (i > 96000 * 2) { lo = std::min (lo, e); hi = std::max (hi, e); } e = 0; } } return 10 * std::log10 (hi / std::max (lo, 1e-12)); };
                const double still = pulse(); set ("Tremolo", 1); const double depth4 = pulse(); set ("Depth", 0); const double none = pulse(); std::printf ("  Imperial: tremolo %.1f dB at the opening Depth, %.1f with Depth on 0, %.1f switched off\n", depth4, none, still); CHECK (depth4 > 3 && none < 0.5 && still < 0.5, "Imperial tremolo: %g %g %g dB", depth4, none, still); set ("Tremolo", 0);
                set ("Reverb", 1); for (int i = 0; i < 96000 * 3; ++i) c->process (0); double howl = 0; for (int i = 0; i < 48000; ++i) howl = std::max (howl, std::abs (c->process (0))); CHECK (howl < 0.1, "Imperial howls at %g V with Reverb on 10", howl);
            }
            if (amp == "Supro") { auto at = [&] (double hz) { set ("Tone", 0); const double dark = level (hz, -1); set ("Tone", 1); return level (hz, -1) - dark; }; const double low = at (80), high = at (3000); std::printf ("  Supro: Tone %+.0f dB at 80 Hz, %+.0f dB at 3 kHz\n", low, high); CHECK (low < -6 && high > 10, "Supro tone control"); }
            if (amp == "DC-30")
            {   // the rotary switch: each step clockwise lets more bass through, and it only ever closes one contact
                const int plate = pin ("V3", 0), out = pin ("S3", 6); set ("EF86 channel", 1); double last = -1e9;
                for (int k = 0; k < 6; ++k) { set ("Tone", k / 5.0); const double low = level (80, out); CHECK (low > last + 0.5, "DC-30 tone position %d: %g dB after %g dB", k + 1, low, last); last = low; for (int j = 0; j < 6; ++j) { const double gap = level (400, pin ("S3", j)) - level (400, out); CHECK ((std::abs (gap) < 1e-3) == (j == k), "DC-30 tone position %d: contact %d is %g dB from C", k + 1, j + 1, gap); } }
                CHECK (std::abs (level (80, plate) - last) < 1, "DC-30 full tone loses %g dB of bass", level (80, plate) - last);
                set ("Half power", 1); auto w = dc (*c, 3); CHECK (w[std::to_string (pin ("V6", 2))] > 50 && w[std::to_string (pin ("V5", 2))] < 20, "DC-30 half power leaves cathodes at %g and %g V", w[std::to_string (pin ("V5", 2))], w[std::to_string (pin ("V6", 2))]);
            }
            if (amp == "Rectifier")
            {
                set ("Red Gain", 0.6); set ("Orange Gain", 0.6); const int v3 = pin ("V3B", 2); const double redGain = level (750, v3); set ("Red channel", 0); const double orange = level (750, v3); set ("Clean mode", 1); const double clean = level (750, v3);
                std::printf ("  Rectifier: red %+.0f dB over clean, orange %+.0f dB\n", redGain - clean, orange - clean); CHECK (redGain - clean > 10 && orange - clean > 10, "Rectifier clean mode only takes out %g dB", orange - clean);
                set ("Tube rectifier", 1); for (int i = 0; i < 96000 * 4; ++i) c->process (0); auto w = dc (*c); const double tube = w[std::to_string (pin ("C30", 0))]; CHECK (tube < v[std::to_string (pin ("C30", 0))] - 15 && tube > 400, "Rectifier on tubes gives %g V", tube);
            }
        }
    }
    if (mine())
    {   // Tweed Deluxe, Blues Junior and SVT: published voltages, feedback that is negative, and what makes each of them itself
        struct Q { const char* part; int pin; double volts, within; }; struct Amp { const char *file, *what, *feedback, *mains; double watts; std::vector<Q> chart; };
        const std::vector<Amp> amps {     // watts: the most an output tube may idle at. The Blues Junior's bias on the drawing runs its EL84s hot
            { "24 Fender Tweed Deluxe 5E3.solder", "5E3", nullptr, "T1", 14, { {"C11",0,370,.05},{"C12",0,318,.05},{"C13",0,247,.05},{"V3",0,362,.05},{"V3",2,20,.05},{"V1A",0,138,.13},{"V1B",0,135,.1},{"V1A",2,1.9,.05},{"V2A",0,164,.1},{"V2A",2,1.2,.1},{"V2B",0,200,.05},{"V2B",2,45,.1} } },
            { "25 Fender Blues Junior.solder", "BluesJr", "R27", "T2", 15, { {"C15",0,329,.03},{"C17",0,307,.03},{"C18",0,267,.03},{"C10",0,242,.03},{"V4",1,-10.7,.03},{"V3B",2,54.4,.03},{"V1A",2,1.27,.03},{"V1B",2,1.27,.03},{"V2B",2,1.26,.03} } },
            { "26 Ampeg SVT.solder", "SVT", "R90", "T1", 60, { {"C40",0,690,.03},{"C44",0,350,.04} } } };
        for (auto& a : amps)
        {
            const std::string amp = a.what; auto s = load (a.file); std::vector<Diagnostic> d; auto c = Circuit::build (s, d); if (! c) { CHECK (false, "%s", a.file); continue; } auto pin = [&] (const char* p, int i) { return c->netlist().pinNet[(size_t) s.findPart (p)][(size_t) i]; };
            auto set = [&] (const char* n, double x) { int hit = 0; for (size_t k = 0; k < c->controls().size(); ++k) if (c->controls()[k].label == n) { c->setControl ((int) k, x); ++hit; } CHECK (hit > 0, "%s has no %s", a.what, n); c->applyControls(); };
            auto level = [&] (double hz, int net = -1) { double re = 0, im = 0; for (int i = 0; i < 48000; ++i) { const double w = 6.283185307179586 * hz * i / 96000, x = c->process (0.0005 * std::sin (w)), y = net < 0 ? x : c->probe (net); if (i >= 28800) { re += y * std::sin (w); im += y * std::cos (w); } } return 20 * std::log10 (std::max (1e-12, std::sqrt (re * re + im * im))); };
            const auto& mains = c->netlist().pinNet[(size_t) s.findPart (a.mains)]; CHECK (mains[0] != mains[1] && mains[1] != mains[2] && mains[0] != mains[2], "%s: the high-voltage winding is shorted", a.what);
            c->prepare (96000); c->warmUp(); auto v = dc (*c);
            for (auto& q : a.chart) { const double x = v[std::to_string (pin (q.part, q.pin))]; std::printf ("  %-9s %-4s %-8s published %6.1f  model %7.2f  (%+.1f%%)\n", a.what, q.part, partDef (s.parts[(size_t) s.findPart (q.part)].type).pins[(size_t) q.pin].name, q.volts, x, 100 * (x / q.volts - 1)); CHECK (std::abs (x / q.volts - 1) < q.within, "%s %s pin %d is %g V, wanted %g", a.what, q.part, q.pin, x, q.volts); }
            std::vector<TubeReading> tubes; c->tubeReadings (tubes); for (auto& t : tubes) { const auto type = s.parts[(size_t) s.findPart (t.part)].type; CHECK (type == PartType::Triode ? t.dissipation < t.maxDissipation : t.dissipation < a.watts, "%s: %s idles at %.1f W of %.0f", a.what, t.part.c_str(), t.dissipation, t.maxDissipation); if (amp == "SVT" && type == PartType::Pentode) CHECK (t.plateAmps / 3 > 0.02 && t.plateAmps / 3 < 0.028, "SVT: %g A per 6550", t.plateAmps / 3); }
            double late = 0; for (int i = 0; i < 96000 * 3; ++i) { const double y = c->process (i < 24000 ? 0.8 * std::sin (6.283185307179586 * 82 * i / 96000) : 0); if (i >= 96000 * 2) late = std::max (late, std::abs (y)); } CHECK (late < 1, "%s still puts out %g V two seconds after a loud note", a.what, late);
            c->prepare (96000); c->warmUp();
            if (a.feedback)
            {
                const double closed = level (440); auto q = s; q.parts[(size_t) q.findPart (a.feedback)].params["value"] = "100M"; auto o = Circuit::build (q, d); o->prepare (96000); o->warmUp(); std::swap (c, o); const double open = level (440); std::swap (c, o);
                std::printf ("  %s: feedback takes off %.1f dB\n", a.what, open - closed); CHECK (open - closed > (amp == "Two-Rock" ? 1 : 2) && open - closed < 20, "%s: feedback changes the gain by %g dB", a.what, closed - open);
            }
            if (amp == "5E3")
            {   // the channels work on each other: the volume of the one that isn't plugged in changes the sound
                const double low = level (440); set ("Normal volume", 1); const double high = level (440); set ("Normal volume", 0); set ("Tone", 0); const double dark = level (3000); set ("Tone", 1); const double bright = level (3000);
                std::printf ("  5E3: the unused volume turned up takes off %.1f dB, tone spans %.1f dB at 3 kHz\n", low - high, bright - dark); CHECK (std::abs (low - high) > 3, "5E3 volumes don't interact: %g dB", low - high); CHECK (bright - dark > 15, "5E3 tone spans %g dB", bright - dark);
            }
            if (amp == "BluesJr")
            {
                set ("Reverb", 0); set ("Fat", 0); const double lean = level (440); set ("Fat", 1); const double fat = level (440); CHECK (fat - lean > 4 && fat - lean < 9, "Blues Junior Fat adds %g dB", fat - lean);
                const int wet = pin ("R51", 1); const double off = level (440, wet); set ("Reverb", 1); const double on = level (440, wet); CHECK (on > off + 40, "Blues Junior reverb: %g dB on, %g dB off", on, off); std::printf ("  Blues Junior: Fat adds %.1f dB\n", fat - lean);
            }
            if (amp == "SVT")
            {   // each switch position does its own thing: Cut, Flat, Ultra low; and the midrange boost moves up with Mid select
                double low[3], mid[3]; for (int k = 0; k < 3; ++k) { set ("Bass select", k / 2.0); low[k] = level (50); mid[k] = level (640); } std::printf ("  SVT bass select, 50 / 640 Hz: cut %.1f / %.1f, flat %.1f / %.1f, ultra low %.1f / %.1f dB\n", low[0], mid[0], low[1], mid[1], low[2], mid[2]);
                CHECK (low[1] - low[0] > 6, "SVT bass cut takes off %g dB", low[1] - low[0]); CHECK ((low[2] - mid[2]) - (low[1] - mid[1]) > 10, "SVT ultra low"); set ("Bass select", 0.5); set ("Midrange", 1);
                int last = -1; for (int k = 0; k < 3; ++k) { set ("Mid select", k / 2.0); const double hz[] = { 150, 220, 330, 500, 800, 1200, 1900, 3000, 4500 }; int at = 0; double top = -1e9; for (int j = 0; j < 9; ++j) { const double x = level (hz[j]); set ("Midrange", 0); const double y = level (hz[j]); set ("Midrange", 1); if (x - y > top) { top = x - y; at = j; } } std::printf ("  SVT mid select %d: strongest at %.0f Hz, %.0f dB of range\n", k + 1, hz[at], top); CHECK (at > last && top > 10, "SVT mid select %d peaks at %g Hz by %g dB", k + 1, hz[at], top); last = at; }
                set ("Midrange", 0.5); set ("Volume", 0.2); const double off = level (5000), lows = level (100); set ("Ultra high", 1); CHECK (level (5000) > off + 5 && std::abs (level (100) - lows) < 1.5, "SVT ultra high adds %g dB", level (5000) - off);
            }
        }
        const DeviceModel* m = nullptr; for (auto& x : modelLibrary()) if (x.name == "12BH7") m = &x; CHECK (m, "no 12BH7"); if (m)
            for (auto& p : { std::array<double, 3> { 250, -10.5, 11.5 }, { 223, -5, 31.4 }, { 282, -10, 20 }, { 384.6, -15, 24.2 }, { 445, -20, 19 } })
            { const double kp = m->get ("kp"), e = p[0] / kp * std::log1p (std::exp (kp * (1 / m->get ("mu") + (p[1] + m->get ("vct")) / std::sqrt (m->get ("kvb") + p[0] * p[0])))), ip = 2000 * std::pow (e, m->get ("ex")) / m->get ("kg1"); CHECK (std::abs (ip / p[2] - 1) < 0.05, "12BH7 at %g/%g V draws %g mA, data sheet %g", p[0], p[1], ip, p[2]); }
    }
    if (mine())
    {   // Marshall JMP-1: supply, tone controls that boost as much as they cut, four different channels, and op-amps without limits that stay within them
        const auto s = load ("39 Marshall JMP-1.solder"); std::vector<Diagnostic> d; auto c = Circuit::build (s, d); CHECK (c != nullptr, "JMP-1 doesn't build"); if (c == nullptr) return 1;
        const auto nets = s.extractNets(); std::vector<double> v ((size_t) c->numNodes()); auto pin = [&] (const char* part, int k) { return (size_t) nets.pinNet[(size_t) s.findPart (part)][(size_t) k]; };
        auto set = [&] (const char* knob, double x) { for (size_t i = 0; i < c->controls().size(); ++i) if (c->controls()[i].label == knob) c->setControl ((int) i, x); };
        for (auto& k : c->controls()) if (k.label == "Channel") CHECK (k.isSwitch, "JMP-1 has two Channel knobs");
        c->prepare (96000); c->warmUp(); c->nodeVoltages (v.data()); std::printf ("  JMP-1: HT %.0f V, plates %.0f, %.0f, %.0f V\n", v[pin ("C57", 0)], v[pin ("VB1A", 0)], v[pin ("VB1B", 0)], v[pin ("VB2A", 0)]); CHECK (std::abs (v[pin ("C57", 0)] / 160 - 1) < 0.03, "JMP-1 HT is %g V", v[pin ("C57", 0)]);
        auto level = [&] (double hz) { c->applyControls(); const double w = 2 * M_PI * hz / 96000; double re = 0, im = 0; for (int i = 0; i < 28800; ++i) { const double y = c->process (1e-4 * std::sin (w * i)); if (i >= 19200) { re += y * std::cos (w * i); im += y * std::sin (w * i); } } return 20 * std::log10 (std::hypot (re, im) / 4800 / 1e-4); };
        const char* tones[] = { "Bass", "Middle", "Treble", "Presence" }; const double at[] = { 80, 800, 8000, 5000 }; for (auto* k : tones) set (k, 0.5); set ("Channel", 0);
        for (int k = 0; k < 4; ++k) { const double flat = level (at[k]); set (tones[k], 1); const double up = level (at[k]) - flat; set (tones[k], 0); const double down = flat - level (at[k]); set (tones[k], 0.5); std::printf ("  JMP-1 %s at %g Hz: %+.1f, %+.1f dB\n", tones[k], at[k], up, -down); CHECK (up > 4 && up < 12 && std::abs (up - down) < 0.2, "JMP-1 %s: +%g, -%g dB", tones[k], up, down); }
        double lows[4], highs[4]; set ("Gain", 0.3); for (int k = 0; k < 4; ++k) { set ("Channel", k / 3.0); set ("Bass shift", 0); const double a = level (80); highs[k] = level (4000) - level (800); set ("Bass shift", 1); lows[k] = level (80) - a; }
        std::printf ("  JMP-1 channels: 4 kHz against 800 Hz %+.1f, %+.1f, %+.1f, %+.1f dB; Bass shift adds %.1f, %.1f, %.1f, %.1f dB at 80 Hz\n", highs[0], highs[1], highs[2], highs[3], lows[0], lows[1], lows[2], lows[3]);
        CHECK (highs[1] > highs[0] + 0.5, "JMP-1 Clean 2 isn't brighter than Clean 1"); for (double x : lows) CHECK (x > 2 && x < 10, "JMP-1 Bass shift adds %g dB", x);
        // Everything that raises the level turned up, and a guitar far too hot
        std::vector<std::pair<std::string, size_t>> free; for (auto& p : s.parts) if (p.type == PartType::OpAmp && p.get ("limits") == "never reached") free.push_back ({ p.name, pin (p.name.c_str(), 2) }); CHECK (free.size() == 8, "%d op-amps without limits", (int) free.size()); std::vector<double> top (free.size(), 0.0);
        set ("Gain", 1); set ("Volume", 1); set ("Output", 1); for (int bits = 0; bits < 64; ++bits) { set ("Channel", (bits & 3) / 3.0); for (int k = 0; k < 4; ++k) set (tones[k], (bits >> (2 + k)) & 1); c->applyControls(); const double hz = 80 * std::pow (2.0, bits % 7); for (int i = 0; i < 6000; ++i) { c->process (2 * std::sin (2 * M_PI * hz * i / 96000)); if (i < 2000) continue; c->nodeVoltages (v.data()); for (size_t k = 0; k < free.size(); ++k) top[k] = std::max (top[k], std::abs (v[free[k].second])); } }
        for (size_t k = 0; k < free.size(); ++k) CHECK (top[k] < 13.5, "%s has to give %g V", free[k].first.c_str(), top[k]); CHECK (c->failedSamples() == 0, "JMP-1: %ld unsolved", c->failedSamples());
    }
    if (mine())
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
    if (mine())
    {   // Random damage: delete parts at random; it may sound awful but must stay finite
        std::mt19937 r (9); int built = 0; for (int k = 0; k < 40; ++k) { auto s = load (files[k & 1]); for (int j = 0; j < 6; ++j) s.parts.erase (s.parts.begin() + (long) (r() % s.parts.size())); std::vector<Diagnostic> d; auto c = Circuit::build (s, d); if (! c) continue; ++built; c->prepare (96000); c->warmUp (2); bool ok = true; double pk = 0; for (int i = 0; i < 20000; ++i) { const double y = c->process (0.5 * std::sin (i * 0.02)); ok = ok && std::isfinite (y); pk = std::max (pk, std::abs (y)); } CHECK (ok, "damage %d", k); if (c->failedSamples() > 100) std::printf ("  note: damaged circuit %d had %ld unsolved samples\n", k, c->failedSamples()); }
        std::printf ("  %d randomly damaged circuits simulated\n", built);
    }
    if (mine())
    {   // Cabinet acoustics, against textbook results
        const double sr = 48000; const int N = 8192; const double hz = sr / N; auto level = [&] (const std::vector<Cpx>& x, double f0, double f1) { double e = 0; int n = 0; for (int k = (int) (f0 / hz); k <= (int) (f1 / hz); ++k) { e += std::norm (x[(size_t) k]); ++n; } return 10 * std::log10 (e / n); };
        Fourier fft (1024); std::vector<Cpx> x (1024); std::mt19937 r (3); for (auto& v : x) v = { (double) (r() % 1000) / 500 - 1, 0 }; auto y = x; fft.run (y, false); fft.run (y, true); double worst = 0; for (size_t i = 0; i < x.size(); ++i) worst = std::max (worst, std::abs (x[i] - y[i])); CHECK (worst < 1e-10, "FFT round trip %g", worst);
        // A closed box adds its air's stiffness: fc = fs sqrt (1 + Vas / Vb)
        for (double depth : { 0.25, 0.40, 0.60 })
        {
            const CabinetSpec c { 0, 1, 0.5, 0.5, depth, 0 }; const auto& s = speakerModels()[0]; const double sd = pi * s.radius * s.radius, w = 2 * pi * s.fs, vas = 1.4 * 101325 * sd * sd / (w * w * s.mms), want = s.fs * std::sqrt (1 + vas / (c.litres() * 0.001)), got = CabinetModel (c, sr, 32768).boxResonance(); CHECK (std::abs (got / want - 1) < 0.06, "box resonance %.1f, expected %.1f", got, want);
        }
        const CabinetModel closed ({ 1, 1, 0.5, 0.45, 0.26, 0 }, sr, N), open ({ 1, 1, 0.5, 0.45, 0.26, 0.9 }, sr, N); const Vec3 ahead { 0, 0, -1 };
        // Low notes from a closed box: the same all round, falling 6 dB per doubling, and equal to a small source of the cone's volume velocity
        const auto f2 = closed.at ({ 0, 0, 2 }, nullptr, ahead, 0, false), f4 = closed.at ({ 0, 0, 4 }, nullptr, ahead, 0, false), side = closed.at ({ 4, 0, 0.1 }, nullptr, ahead, 0, false), behind = closed.at ({ 0, 0, -4 }, nullptr, ahead, 0, false);
        CHECK (std::abs (level (f2, 40, 80) - level (f4, 40, 80) - 6.02) < 0.4, "distance law %.2f dB", level (f2, 40, 80) - level (f4, 40, 80)); CHECK (std::abs (level (f4, 40, 80) - level (side, 40, 80)) < 1 && std::abs (level (f4, 40, 80) - level (behind, 40, 80)) < 2, "omni at low frequencies %.1f %.1f %.1f", level (f4, 40, 80), level (side, 40, 80), level (behind, 40, 80));
        CHECK (std::abs (level (f4, 40, 80) - level (closed.frontStrength(), 40, 80) + 20 * std::log10 (4 * pi * 4)) < 1.2, "monopole strength %.2f", level (f4, 40, 80) - level (closed.frontStrength(), 40, 80) + 20 * std::log10 (4 * pi * 4)); CHECK (level (f4, 3000, 5000) - level (closed.at ({ 2.83, 0, 2.83 }, nullptr, ahead, 0, false), 3000, 5000) > 3, "the top end beams");
        // An open back cancels itself far away, and mostly not close up
        const auto o4 = open.at ({ 0, 0, 4 }, nullptr, ahead, 0, false); const double farLoss = level (open.frontStrength(), 40, 60) - 20 * std::log10 (4 * pi * 4) - level (o4, 40, 60), nearLoss = level (open.at ({ 0, 0, 0.02 }, nullptr, ahead, 0, true), 40, 60) - level (o4, 40, 60) - (level (closed.at ({ 0, 0, 0.02 }, nullptr, ahead, 0, true), 40, 60) - level (f4, 40, 60)); CHECK (farLoss > 3 && nearLoss > 3, "open back loses %.1f dB far away, %.1f dB more than close up", farLoss, nearLoss);
        // Proximity effect of a far enough source, against |1-B + B (1 + 1/jkr)|, and a figure-8's null at the side
        MicModel eight { "", "", 1, 0.001, {} }, card { "", "", 0.5, 0.001, {} }; for (auto* m : { &eight, &card }) for (double d : { 0.6, 1.2 }) { const auto a = closed.at ({ 0, 0, d }, m, ahead, 0, false), b = closed.at ({ 0, 0, d }, nullptr, ahead, 0, false); const double f = 100, k = 2 * pi * f / airSpeed, want = 20 * std::log10 (std::abs (1 - m->gradient + m->gradient * (1.0 + 1.0 / Cpx (0, k * (d + 0.05))))), got = level (a, 95, 105) - level (b, 95, 105); CHECK (std::abs (got - want) < 1.2, "proximity at %.1f m: %.1f dB, expected %.1f", d, got, want); }
        const auto null = closed.at ({ 0, 0, 1.5 }, &eight, { 1, 0, 0 }, 0, false), full = closed.at ({ 0, 0, 1.5 }, &eight, ahead, 0, false); CHECK (level (full, 200, 2000) - level (null, 200, 2000) > 25, "figure-8 null %.1f dB", level (full, 200, 2000) - level (null, 200, 2000));
        // Close microphones: bright in the middle of the cone, darker towards the edge; nothing arrives before the sound can
        for (int s = 0; s < (int) speakerModels().size(); ++s) { const CabinetModel m ({ s, 1, 0.5, 0.45, 0.26, 0.4 }, sr, 4096); auto tilt = [&] (double a) { const auto q = m.at ({ a, 0, 0.03 }, nullptr, ahead, 0, true); auto lv = [&] (double f0, double f1) { double e = 0; for (int k = (int) (f0 * 4096 / sr); k <= (int) (f1 * 4096 / sr); ++k) e += std::norm (q[(size_t) k]); return 10 * std::log10 (e); }; return lv (4000, 6000) - lv (300, 800); }; CHECK (tilt (0) > tilt (0.06) - 0.5 && tilt (0) > tilt (0.85 * speakerModels()[(size_t) s].radius) + 2.5, "%s from centre to edge: %.1f %.1f %.1f dB", speakerModels()[(size_t) s].name, tilt (0), tilt (0.06), tilt (0.11)); }
        for (auto& p : cabinetPresets()) for (int m = 0; m < (int) micModels().size(); ++m)
        {
            const CabinetModel c (p.spec, sr, 4096); const auto at = c.spec().speakers()[0]; const MicPlacement q { m, { at.x + 0.05, at.y, 0.1 }, 20 }; const auto h = Fourier (4096).toTime (c.micSignal (q, 0)); double all = 0, early = 0; const int first = (int) (c.arrival (q.at) * sr) - 6; for (int i = 0; i < 4096; ++i) { all += h[(size_t) i] * h[(size_t) i]; if (i < first) early += h[(size_t) i] * h[(size_t) i]; } CHECK (std::isfinite (all) && all > 0 && early < all * 1e-3, "%s, %s: %.4f of the energy arrives too early", p.name, micModels()[(size_t) m].name, early / all);
        }
        for (int s = 0; s < (int) speakerModels().size(); ++s) for (int n = 1; n <= CabinetSpec::maxCount; ++n) { const auto c = CabinetSpec { s, n, 0.1, 0.1, 0.1, 0 }.fitted(); const auto v = c.speakers(); const double rim = speakerModels()[(size_t) s].inches * 0.0127; CHECK ((int) v.size() == c.count && c.count - n == (n > 4 ? n % 2 : 0), "speaker count"); for (size_t i = 0; i < v.size(); ++i) { CHECK (std::abs (v[i].x) + rim < c.width / 2 && std::abs (v[i].y) + rim < c.height / 2, "speaker sticks out"); for (size_t k = 0; k < i; ++k) CHECK ((v[i] - v[k]).length() > 2 * rim, "speakers overlap"); } }
    }
    if (mine())
    {   // Room: published figures, decay times and echoes that can be worked out by hand
        CHECK (std::abs (airLoss (1000) - 0.00466) < 0.0003 && std::abs (airLoss (4000) - 0.0297) < 0.002 && std::abs (airLoss (8000) - 0.105) < 0.006, "air loss"); const auto wool = panelAbsorption (0.05, 12000), deep = panelAbsorption (0.10, 12000); CHECK (wool[1] < 0.3 && wool[4] > 0.7 && deep[2] > wool[2] + 0.2, "panels");
        const double sr = 48000; const CabinetModel cab (cabinetPresets()[1].spec, sr, 4096); RoomSpec rooms[4]; rooms[1] = { 5, 8, 2.5, 0, 0, 1, 0, 0.05, false, 0 }; rooms[2] = { 4, 5, 2.6, 5, 3, 3, 0.4, 0.1, true, 0.2 }; rooms[3] = { 12, 18, 6, 1, 1, 2, 0.1, 0.05, false, 0.2 };
        auto decay = [&] (const std::vector<float>& h, double f)       // from the slope between -5 and -25 dB, in one octave
        {
            int n = 1; while (n < (int) h.size()) n *= 2; const Fourier q (n); std::vector<Cpx> x ((size_t) n); for (size_t i = 0; i < h.size(); ++i) x[i] = h[i]; q.run (x, false); std::vector<Cpx> half ((size_t) n / 2 + 1); for (int k = 1; k <= n / 2; ++k) half[(size_t) k] = x[(size_t) k] * std::exp (-0.5 * std::pow (std::log2 (k * sr / n / f) / 0.3, 4)); const auto y = q.toTime (half);
            std::vector<double> e (h.size() + 1); for (size_t i = h.size(); i-- > 0;) e[i] = e[i + 1] + y[i] * y[i]; size_t a = 0, b = 0; while (a < h.size() && e[a] > e[0] * 0.3162) ++a; b = a; while (b < h.size() && e[b] > e[0] * 0.003162) ++b; return (double) (b - a) / sr * 3;
        };
        for (auto& r : rooms)
        {
            const auto f = roomFacts (r, cab.spec()); const auto h = roomResponse (r, cab, sr, 0)[0]; std::printf ("  room %.0f m3: T60 %.2f s at 1 kHz\n", r.volume(), f.t60[4]); for (int b = 4; b < 7; ++b) { const double got = decay (h, bandHz (b)); CHECK (std::abs (got - f.t60[(size_t) b]) < 0.12 * f.t60[(size_t) b] + 0.03, "T60 at %.0f Hz: %.2f, Eyring %.2f", bandHz (b), got, f.t60[(size_t) b]); }
            double before = 0, all = 0; const size_t first = (size_t) (f.arrival * sr); for (size_t i = 0; i < h.size(); ++i) { all += h[i] * h[i]; if (i + 20 < first) before += h[i] * h[i]; } CHECK (std::isfinite (all) && before < all * 0.01, "%.4f of the room's energy arrives before the sound can", before / all);
        }
        RoomSpec dead = rooms[0]; const double live = roomFacts (dead, cab.spec()).t60mid(); dead.panels = 0.5; CHECK (roomFacts (dead, cab.spec()).t60mid() < live * 0.6, "panels shorten the decay"); dead = rooms[0]; dead.traps = true; CHECK (roomFacts (dead, cab.spec()).t60[0] < roomFacts (rooms[0], cab.spec()).t60[0] * 0.8, "traps shorten the lows");
        const auto a = roomResponse (rooms[0], cab, sr, 0), b = roomResponse (rooms[0], cab, sr, 0.005); RoomSpec two = rooms[0]; two.stereo = true; const auto c = roomResponse (two, cab, sr, 0); CHECK (a.size() == 1 && c.size() == 2 && b[0].size() + 240 == a[0].size() && std::abs (b[0][1000] - a[0][1240]) < 1e-9, "delay and stereo");
        {       // Cabinet and mics close to one side wall: the mic of the pair on that side hears its echo louder, and the echo of the left wall is on the left
            CabinetSpec box {}; const CabinetModel m (box, 48000, 8192); double louder[2][2];
            for (int wall = 0; wall < 2; ++wall) for (int old = 0; old < 2; ++old)
            {
                RoomSpec r; r.cabX = r.micX = wall ? 0.8 : 0.2; r.stereo = true; r.swapped = old == 1; const auto x = roomResponse (r, m, 48000, 0); const double away = 0.48 * r.length, side = 2 * 0.2 * r.width; double e[2] = {};
                for (int k = 0; k < 2; ++k) { const int at = (int) (std::sqrt (away * away + (side - 0.25) * (side - 0.25) + 1.0) / 343.4 * 48000); for (int i = at - 20; i < at + 30; ++i) e[k] += x[(size_t) k][(size_t) i] * x[(size_t) k][(size_t) i]; }
                louder[old][wall] = 10 * std::log10 (e[0] / e[1]);
            }
            std::printf ("  stereo pair: echo of the left wall %+.1f dB on the left, of the right wall %+.1f dB; before 1.7 %+.1f and %+.1f\n", louder[0][0], louder[0][1], louder[1][0], louder[1][1]);
            CHECK (louder[0][0] > louder[0][1] + 1 && louder[1][0] < louder[1][1] - 1, "the room's stereo pair has left and right the wrong way round");
        }
        for (auto& q : { RoomSpec { 1.5, 2, 2, 2, 1, 1, 0, 0.05, false, 0, 1, 1, 0, 0, 8, 3, true }, RoomSpec { 15, 25, 9, 5, 4, 3, 0.8, 0.2, true, 0.8, 0, 0, 1, 1, 0.1, 0, true } }) for (auto& h : roomResponse (q, cab, 44100, 0)) { bool ok = true; for (float v : h) ok = ok && std::isfinite (v); CHECK (ok, "extreme room"); }
    }
    if (mine())
    {   // Two ears in the room. The head: published size and shape of the effect
        const auto l = Head::left ({ -1, 0, 0 }), r = Head::right ({ -1, 0, 0 }), ahead = Head::left ({ 0, 0, 1 }), aheadR = Head::right ({ 0, 0, 1 }); const double apart = (r.late - l.late) * 1e6;
        CHECK (apart > 600 && apart < 800, "from the side the ears hear it %.0f us apart", apart); CHECK (std::abs (ahead.late - aheadR.late) < 2e-6 && std::abs (ahead.db (4000) - aheadR.db (4000)) < 0.1, "straight ahead both hear the same"); CHECK (l.db (6000) - r.db (6000) > 15 && l.db (300) - r.db (300) < 5 && std::abs (l.db (60)) < 0.5, "the head shades highs, not lows");
        double worst = 0; auto was = Head::left ({ 0, 0.2, 1 }); for (int a = 1; a <= 360; ++a) { const auto now = Head::left ({ std::sin (a * pi / 180), 0.2, std::cos (a * pi / 180) }); for (double f : { 500.0, 2000.0, 5000.0 }) worst = std::max (worst, std::abs (now.db (f) - was.db (f))); was = now; } CHECK (worst < 3, "smooth from one direction to the next: %.1f dB per degree", worst);
        CHECK (Head::likeness (50) > 0.95 && std::abs (Head::likeness (1500)) < 0.2, "sound from everywhere");
        const double sr = 48000; for (int c : { 1, 8, 17 }) for (int big = 0; big < 2; ++big)
        {
            const CabinetModel cab (cabinetPresets()[(size_t) c].spec, sr, 4096); RoomSpec room; if (big) room = { 12, 18, 6, 1, 1, 2, 0.1, 0.05, false, 0.2 }; const Listener you { 0.45, 0.5, 1.5, 90 }; const auto at = listenerInRoom (room, cab.spec(), you), box = cabinetInRoom (room, cab.spec()); const double away = (at - box).length();
            const auto h = earResponse (room, you, cab, sr, 0), a = earResponse (room, you, cab, sr, 0, -1), b = earResponse (room, you, cab, sr, 0, 1); room.micX = at.x / room.width; room.micY = at.y / room.length; room.micHeight = at.z; const auto mic = roomResponse (room, cab, sr, 0);
            auto energy = [] (const std::vector<float>& x, double from, double to) { double e = 0; for (size_t i = (size_t) std::max (0.0, from); i < x.size() && (double) i < to; ++i) e += (double) x[i] * x[i]; return 10 * std::log10 (e + 1e-30); }; const double t = away / airSpeed * sr;
            CHECK (h.size() == 2 && energy (h[0], 0, t - 60) < energy (h[0], 0, 1e9) - 35, "nothing arrives before the sound can: %.1f dB", energy (h[0], 0, t - 60) - energy (h[0], 0, 1e9)); CHECK (energy (h[0], t - 40, t + 100) > energy (h[1], t - 40, t + 100) + 4, "the amp is on the left");
            for (size_t e = 0; e < 2; ++e) { CHECK (std::abs (energy (h[e], t + 3000, 1e9) - energy (mic[0], t + 3000, 1e9)) < 1.0, "the late sound is as loud as at a perfect microphone: %.1f dB off", energy (h[e], t + 3000, 1e9) - energy (mic[0], t + 3000, 1e9)); auto both = a[e]; for (size_t i = 0; i < both.size(); ++i) both[i] += b[e][i]; CHECK (std::abs (energy (both, 0, 1e9) - energy (h[e], 0, 1e9)) < 1.5, "left and right speakers add up to the cabinet: %.1f dB off", energy (both, 0, 1e9) - energy (h[e], 0, 1e9)); }
        }
    }
    if (mine())
    {   // The Mark IIC+ as a preamp and a power amp has to sound like the whole one
        const Schematic m = load ("11 Mesa Boogie Mark IIC+.solder"); const double fs = 96000; std::vector<Diagnostic> dg; Schematic again; std::string err;
        CHECK (canSplit (m), "the Mark IIC+ can be split"); CHECK (Schematic::fromText (m.toText(), again, err) && again.splitSignal == "C66" && again.splitSupply == "R85" && again.toText() == m.toText(), "the cut is saved with the amp");
        CHECK (! canSplit (load ("04 Marshall JCM800 2203.solder")), "an amp that names no cut");
        auto split = [&] (const Schematic& s, bool on) { dg.clear(); auto c = SplitCircuit::build (s, on, dg); CHECK (c != nullptr, "builds"); return c; };
        CHECK (! split (m, false)->isSplit() && ! split (load ("03 Fender Champ 5F1.solder"), true)->isSplit(), "full simulation when it's off or there's no cut");
        auto joined = m; joined.parts[(size_t) joined.findPart ("C85")].type = PartType::Resistor; CHECK (canSplit (joined), "a changed part doesn't matter");
        Part l = m.makePart (PartType::Label, 0, 0); l.params["value"] = "EQ OUT"; Part r = m.makePart (PartType::Resistor, 2000, 0); r.params["value"] = "1meg"; joined = m; joined.parts.push_back (r); for (int k = 0; k < 2; ++k) { l.x = r.pin (k).x; l.y = r.pin (k).y; l.params["value"] = k ? "C" : "EQ OUT"; joined.parts.push_back (l); }
        CHECK (! canSplit (joined) && ! split (joined, true)->isSplit(), "a new part between the halves means no split"); joined = m; joined.parts[(size_t) joined.findPart ("R85")].name = "R999"; CHECK (! canSplit (joined), "the dropper is gone");

        for (int worn = 0; worn < 2; ++worn)
        {
            Schematic s = m; if (worn) { s.unit = { 7, 8, 8, true }; s = applyUnit (s); CHECK (canSplit (s), "a worn amp can be split"); }
            auto whole = split (s, false), two = split (s, true); CHECK (two->isSplit(), "split"); if (! two->isSplit()) continue;
            CHECK (whole->controls().size() == two->controls().size() && whole->numNodes() == two->numNodes(), "same controls and nets");
            for (auto* c : { whole.get(), two.get() }) { c->prepare (fs); c->warmUp (c == whole.get() ? 30 : 10); }       // the split one warms up in three turns. The supply's divider takes 16 s to settle
            std::vector<double> v[2]; std::vector<TubeReading> t[2]; int q = 0; for (auto* c : { whole.get(), two.get() }) { for (int i = 0; i < 96000; ++i) c->process (0); v[q].resize ((size_t) c->numNodes()); c->nodeVoltages (v[q].data()); c->tubeReadings (t[q]); CHECK (std::abs (c->probe (5) - v[q][5]) < 1e-6, "probe"); ++q; }
            for (size_t n = 0; n < v[0].size(); ++n) CHECK (std::abs (v[0][n] - v[1][n]) < 0.1 + 1e-3 * std::abs (v[0][n]), "net %d: %.3f V whole, %.3f V split", (int) n, v[0][n], v[1][n]);
            CHECK (t[0].size() == t[1].size(), "tubes"); for (size_t k = 0; k < std::min (t[0].size(), t[1].size()); ++k) CHECK (t[0][k].part == t[1][k].part && std::abs (t[0][k].plateAmps - t[1][k].plateAmps) < 1e-4, "tube %s", t[0][k].part.c_str());
            for (int pass = 0; pass < 3; ++pass)     // lead channel, rhythm channel, and with every knob turned
            {
                for (size_t k = 0; k < whole->controls().size(); ++k) { auto& ci = whole->controls()[k]; for (auto* c : { whole.get(), two.get() }) { if (pass == 1 && ci.label == "Lead") c->setControl ((int) k, 0); if (pass == 2 && ! ci.isSwitch) c->setControl ((int) k, 0.15 + 0.7 * (double) (k * 7 % 10) / 10); } }
                for (auto* c : { whole.get(), two.get() }) c->applyControls();
                double e = 0, a = 0; for (int i = 0; i < 96000; ++i) { const double x = 0.4 * std::sin (2 * M_PI * 110 * i / fs) * std::exp (-(i % 24000) / 9000.0), y = whole->process (x), z = two->process (x); if (i > 2000) { a += y * y; e += (y - z) * (y - z); } }
                const double d = 10 * std::log10 (e / a); std::printf ("  split Mark IIC+%s, setting %d: difference %.1f dB\n", worn ? ", worn" : "", pass, d); CHECK (a > 1 && d < -50, "split differs by %.1f dB", d);
            }
            CHECK (two->failedSamples() == 0, "solver");
        }
    }
    if (mine())
    {   // The 5150 is cut at a resistor, where the power amp's load on the preamp is passed back
        const Schematic m = load ("18 Peavey 5150.solder"); const double fs = 96000; std::vector<Diagnostic> dg; CHECK (canSplit (m), "the 5150 can be split");
        for (int worn = 0; worn < 2; ++worn)
        {
            Schematic s = m; if (worn) { s.unit = { 7, 8, 8, true }; s = applyUnit (s); } Schematic other = s; auto& q = other.parts[(size_t) other.findPart (s.splitSignal)]; double ohms = 0; parseValue (q.get ("value"), ohms); q.params["value"] = formatValue (ohms * 1.01, 6);
            auto whole = SplitCircuit::build (s, false, dg), two = SplitCircuit::build (s, true, dg), one = SplitCircuit::build (other, false, dg); for (auto* c : { whole.get(), two.get(), one.get() }) { c->prepare (fs); c->warmUp (c == two.get() ? 6 : 18); } CHECK (two->isSplit() && two->isStable(), "split and stable");
            double e = 0, r = 0, a = 0; for (int i = 0; i < 96000; ++i) { const double t = i / fs, x = 0.4 * std::sin (2 * M_PI * 110 * t) * std::exp (-std::fmod (t, 0.25) * 8) + 0.1 * std::sin (2 * M_PI * 623 * t), y = whole->process (x), z = two->process (x), w = one->process (x); if (i > 4000) { a += y * y; e += (y - z) * (y - z); r += (y - w) * (y - w); } }
            std::printf ("  split 5150%s: difference %.1f dB, a 1%% resistor makes %.1f dB\n", worn ? ", worn" : "", 10 * std::log10 (e / a), 10 * std::log10 (r / a)); CHECK (e < a * 1e-4 && e < r, "less than a resistor within 1%%"); CHECK (two->failedSamples() == 0, "solver");
        }
        auto tight = m; tight.parts[(size_t) tight.findPart (m.splitSignal)].params["value"] = "10"; auto c = SplitCircuit::build (tight, true, dg); c->prepare (fs); c->warmUp(); CHECK (! c->isSplit() || ! c->isStable(), "halves that are joined too closely are noticed");
    }
    if (mine())
    {   // Half the rate has to mean less work in the slowest moments too, or Auto makes dropouts worse. The JC-120's op-amps clip hard here
        double slowest[2] = {}; for (int q = 0; q < 2; ++q)
        {
            const double fs = 48000 * (q + 1); std::vector<Diagnostic> dg; auto c = Circuit::build (load ("22 Roland JC-120.solder"), dg); c->prepare (fs); c->warmUp(); const int block = 128 * (q + 1); long n = 0; double before = 0;
            for (int b = 0; b < 750; ++b) { for (int i = 0; i < block; ++i, ++n) { const double t = (double) n / fs; double x = 0; for (double f : { 82.4, 123.5, 164.8, 207.7, 246.9, 329.6 }) for (int h = 1; h < 6; ++h) x += std::sin (2 * M_PI * f * h * t) / h; c->process (x * 1.4 / 9 * std::exp (-std::fmod (t, 0.5) * 5)); } const double all = c->averageIterations() * (double) n; if (b > 20) slowest[q] = std::max (slowest[q], all - before); before = all; }
            CHECK (c->failedSamples() == 0, "solver");
        }
        std::printf ("  JC-120, solver steps in the slowest block: %.0f at 48 kHz, %.0f at 96 kHz\n", slowest[0], slowest[1]); CHECK (slowest[0] < slowest[1] * 0.95, "the lower rate isn't lighter: %.0f steps against %.0f", slowest[0], slowest[1]);
    }
    // One simulation carries on from another of the same drawing. At the same rate that has to be exact, springs and delay chips included
    for (auto* file : { "11 Mesa Boogie Mark IIC+.solder", "09 Fender 65 Deluxe Reverb AB763.solder", "22 Roland JC-120.solder" })
    {
        if (! mine()) continue;
        const Schematic m = load (file); std::vector<Diagnostic> dg; const double fs = 48000; auto make = [&] (bool split, double rate) { auto c = SplitCircuit::build (m, split, dg); c->prepare (rate); c->warmUp(); return c; };
        auto a = make (false, fs), b = make (false, fs), c = make (true, 2 * fs); auto in = [] (double t) { return 0.2 * std::sin (2 * M_PI * 196 * t) * std::exp (-std::fmod (t, 0.2) * 6); }; int n = 0; for (; n < 14400; ++n) a->process (in (n / fs));
        b->takeOver (*a); double e = 0, s = 0; for (; n < 21600; ++n) { const double x = in (n / fs), y = a->process (x), z = b->process (x); s += y * y; e += (y - z) * (y - z); } CHECK (e < s * 1e-10, "%s: carries on exactly (%.1f dB)", file, 10 * std::log10 (e / s));
        c->takeOver (*a); double top = 0, jump = 0; s = 0; for (int i = 0; i < 9600; ++i) { const double y = c->process (in ((n + 0.5 * i) / fs)); top = std::max (top, std::abs (y)); s += y * y; if (i % 2 == 1) { const double w = a->process (in ((n + (i - 1) / 2) / fs)); jump = std::max (jump, std::abs (w)); } } CHECK (std::isfinite (s) && c->failedSamples() == 0 && top < 1.4 * jump + 1 && top > 0.6 * jump, "%s: at twice the rate, %.1f V against %.1f V", file, top, jump);
    }
    if (mine())
    {   // The load that a cabinet puts on the amp: the small circuit against the acoustic model, for every speaker in every kind of box
        Schematic s; Part in = s.makePart (PartType::Input, 0, 0), spk = s.makePart (PartType::Speaker, 40, 0), out = s.makePart (PartType::Output, 80, 0); in.params["rs"] = "10"; spk.params["load"] = "cabinet page"; s.parts = { in, spk, out };
        auto tie = [&] (Point p, const char* net) { Part l = s.makePart (PartType::Label, p.x, p.y); l.params["value"] = net; s.parts.push_back (l); }; tie (in.pin (0), "HOT"); tie (spk.pin (0), "HOT"); tie (out.pin (0), "HOT"); tie (spk.pin (1), "0");
        auto num = [] (const Part& p, const char* key) { double v = 0; parseValue (p.get (key), v); return v; }; const Cpx j (0, 1); auto both = [] (Cpx a, Cpx b) { return a * b / (a + b); }; double worst = 0, lowest = 1e9, highest = 0;
        for (int m = 0; m < (int) speakerModels().size(); ++m) for (int n : { 1, 2, 4 }) for (double open : { 0.0, 0.2, 0.45, 0.9 })
        {
            const CabinetSpec cab { m, n, 0.5, 0.45, 0.28, open }; s.parts[1].params["re"] = formatValue (speakerModels()[(size_t) m].re, 6); const auto p = applyCabinet (s, cab).parts[1]; const double re = num (p, "re"), w0 = 2 * pi * num (p, "fs"), ls = re / (w0 * num (p, "qes")), cs = 1 / (w0 * w0 * ls), lb = ls / (num (p, "air") * 0.01), cb = cs * num (p, "vent") * 0.01; const LossyCoil q (num (p, "le"));
            for (double f = 30; f < 16000; f *= 1.03) { const Cpx jw = j * 2.0 * pi * f; Cpx y = num (p, "qes") / (re * num (p, "qms")) + 1.0 / (jw * ls) + jw * cs + 1.0 / (jw * lb + (cb > 0 ? 1.0 / (jw * cb + 1 / (num (p, "ventq") * std::sqrt (lb / cb))) : Cpx())); const double z = std::abs (re + jw * q.l0 + both (jw * q.l1, q.r1) + both (jw * q.l2, q.r2) + 1.0 / y), d = std::abs (20 * std::log10 (z / std::abs (impedance (cab, f)))); if (d > worst) worst = d; if (f > 60 && f < 400) highest = std::max (highest, z); lowest = std::min (lowest, z); }
        }
        std::printf ("  speaker loads: within %.1f dB of the acoustic model, %.1f to %.0f ohm\n", worst, lowest, highest); CHECK (worst < 4.5 && lowest > 5, "speaker load is %.1f dB off", worst);

        // The simulated circuit has that impedance
        s.parts[1].params["re"] = "6.4"; std::vector<Diagnostic> dg; const auto loaded = applyCabinet (s, cabinetPresets()[2].spec); const auto& p = loaded.parts[1]; CHECK (applyCabinet (loaded, cabinetPresets()[0].spec).toText() == loaded.toText(), "a load is applied once"); auto quiet = Circuit::build (loaded, dg); CHECK (quiet != nullptr, "speaker load builds"); quiet->prepare (96000);
        const double re = num (p, "re"), w0 = 2 * pi * num (p, "fs"), qes = num (p, "qes"), ls = re / (w0 * qes), cs = 1 / (w0 * w0 * ls), rm = re * num (p, "qms") / qes, lb = ls / (num (p, "air") * 0.01); const LossyCoil q (num (p, "le"));
        for (double f : { 60.0, 115.0, 400.0, 3000.0, 10000.0 })
        {
            Cpx v; const int N = 96000; for (int i = 0; i < 2 * N; ++i) { const double y = quiet->process (1e-3 * std::sin (2 * pi * f * i / 96000)); if (i >= N) v += y * std::polar (2.0 / N, -2 * pi * f * i / 96000); }
            const Cpx jw = j * 2.0 * pi * f, z = re + jw * q.l0 + both (jw * q.l1, q.r1) + both (jw * q.l2, q.r2) + 1.0 / (1 / rm + 1.0 / (jw * ls) + jw * cs + 1.0 / (jw * lb)); const double want = 1e-3 * std::abs (z / (z + 10.0)); CHECK (std::abs (std::abs (v) / want - 1) < 0.01, "speaker at %g Hz: %g V, wanted %g", f, std::abs (v), want);
        }

        // Played loud, against the speaker's own equations in metres and newtons, solved separately in much finer steps
        const double count = num (p, "count"), mass = num (p, "mms") * 1e-3, bl1 = std::sqrt (w0 * mass * re / qes), many = std::sqrt (count), kSpring = w0 * w0 * mass, kBox = kSpring * num (p, "air") * 0.01, friction = bl1 * bl1 / rm, limit = num (p, "travel") * 1e-3;
        for (double f : { 82.0, 220.0 })
        {
            auto smooth = loaded; smooth.parts[1].params["rough"] = "0"; auto c = Circuit::build (smooth, dg); c->prepare (96000); const double volts = f < 100 ? 110 : 60; std::array<double, 5> st {}; double kelvin = 0;      // coil current, two eddy currents, position, speed of one speaker
            auto drive = [&] (double t) { return volts * std::sin (2 * pi * f * t) + 0.25 * volts * std::sin (2 * pi * 1870 * t); };
            auto slope = [&] (const std::array<double, 5>& a, double t, double* terminal, double* i2) { const double amps = a[0], x = a[3], u = a[4], pull = bl1 / (1 + 0.2195 * x * x / (limit * limit)), hot = re * (1 + 0.0039 * kelvin), e1 = q.r1 * (amps - a[1]), e2 = q.r2 * (amps - a[2]), back = pull * u * many; std::array<double, 5> d; d[0] = (drive (t) - (10 + hot) * amps - e1 - e2 - back) / q.l0; d[1] = e1 / q.l1; d[2] = e2 / q.l2; d[3] = u; d[4] = (pull * amps / many - friction * u - kSpring * x * (1 + x * x / (3 * limit * limit)) - kBox * x) / mass; if (terminal) *terminal = drive (t) - 10 * amps; if (i2) *i2 = amps * amps * hot; return d; };
            // What comes out is the voltage that moves a linear speaker the same way: run one on it
            std::array<double, 5> lin {}; double e = 0, sum = 0, far = 0, eLin = 0, sLin = 0, before = 0; const int per = 40; const double h = 1 / (96000.0 * per); double t = 0;
            for (int i = 1; i <= 96000; ++i)
            {
                for (int n = 0; n < per; ++n, t += h) { double heat; auto k1 = slope (st, t, nullptr, &heat); auto mid = st; for (size_t g = 0; g < 5; ++g) mid[g] += k1[g] * h / 2; const auto k2 = slope (mid, t + h / 2, nullptr, nullptr); for (size_t g = 0; g < 5; ++g) st[g] += k2[g] * h; kelvin += h / 6 * (heat * 120 / (num (p, "watts") * count) - kelvin); }
                const double y = c->process (drive (i / 96000.0)), x = c->speakers()[0].now.x;
                for (int n = 0; n < 8; ++n) { const double u = before + (y - before) * (n + 0.5) / 8, dt = 1 / (96000.0 * 8), e1 = q.r1 * (lin[0] - lin[1]), e2 = q.r2 * (lin[0] - lin[2]); lin[0] += dt * (u - re * lin[0] - e1 - e2 - bl1 * many * lin[4]) / q.l0; lin[1] += dt * e1 / q.l1; lin[2] += dt * e2 / q.l2; lin[4] += dt * (bl1 * lin[0] / many - friction * lin[4] - (kSpring + kBox) * lin[3]) / mass; lin[3] += dt * lin[4]; } before = y;
                if (i > 48000) { e += (x - st[3]) * (x - st[3]); sum += st[3] * st[3]; far = std::max (far, std::abs (st[3])); eLin += (lin[3] - st[3]) * (lin[3] - st[3]); sLin += st[3] * st[3]; }
            }
            const double off = 100 * std::sqrt (e / sum), offLin = 100 * std::sqrt (eLin / sLin), k = c->speakers()[0].now.kelvin; std::printf ("  loud speaker at %.0f Hz: cone travels %.1f mm, %.2f%% from the separate solution, the voltage passed on %.2f%%; coil +%.1f K (%.1f)\n", f, far * 1e3, off, offLin, k, kelvin); CHECK (off < 2 && offLin < 3 && std::abs (k / kelvin - 1) < 0.03, "loud speaker");
        }

        // Quietly it's the plain linear load, and shorted, open or absurd ones stay finite
        auto plain = loaded; plain.parts[1].params["travel"] = "0"; plain.parts[1].params["watts"] = "0"; plain.parts[1].params["rough"] = "0"; auto a = Circuit::build (loaded, dg), b = Circuit::build (plain, dg); CHECK (a->speakers().size() == 1 && b->speakers().empty(), "strain and heat can be left out"); a->prepare (96000); b->prepare (96000); double e = 0, sum = 0; for (int i = 0; i < 48000; ++i) { const double x = 0.01 * std::sin (2 * pi * 110 * i / 96000.0), y = a->process (x), z = b->process (x); e += (y - z) * (y - z); sum += z * z; } CHECK (e < sum * 1e-8, "a quiet speaker isn't linear: %g", std::sqrt (e / sum));
        for (const char* rs : { "0.01", "1meg" }) for (double fs : { 44100.0, 192000.0 }) for (const char* travel : { "0.01", "2" }) { auto x = loaded; x.parts[0].params["rs"] = rs; x.parts[1].params["travel"] = travel; auto c = Circuit::build (x, dg); c->prepare (fs); double top = 0; bool ok = true; for (int i = 0; i < (int) fs; ++i) { const double y = c->process (std::fmod (i * 97 / fs, 1.0) < 0.5 ? 100 : -100); ok = ok && std::isfinite (y); top = std::max (top, std::abs (y)); } CHECK (ok && top < 2000 && c->failedSamples() == 0, "speaker behind %s ohm, travel %s, %g Hz: %g V", rs, travel, fs, top); }
    }
    if (mine())
    {   // The cone breaking up, against the harmonics that Zollner measured on a Vintage 30 at 10 V (Physics of the Electric Guitar, fig. 11.67, read off by eye)
        Schematic s; Part in = s.makePart (PartType::Input, 0, 0), spk = s.makePart (PartType::Speaker, 40, 0), out = s.makePart (PartType::Output, 80, 0); in.params["rs"] = "0.01"; spk.params["re"] = "7.3"; spk.params["load"] = "cabinet page"; s.parts = { in, spk, out };
        auto tie = [&] (Point p, const char* net) { Part l = s.makePart (PartType::Label, p.x, p.y); l.params["value"] = net; s.parts.push_back (l); }; tie (in.pin (0), "HOT"); tie (spk.pin (0), "HOT"); tie (out.pin (0), "HOT"); tie (spk.pin (1), "0");
        auto on = [&] (int speaker) { return applyCabinet (s, { speaker, 1, 0.6, 0.5, 0.27, 0.4 }); }; int v30 = -1, ev = -1; for (size_t i = 0; i < speakerModels().size(); ++i) { const std::string n = speakerModels()[i].name; if (n.find ("Vintage 30") != std::string::npos) v30 = (int) i; if (n.find ("EVM12L") != std::string::npos) ev = (int) i; }
        const CabinetModel sound ({ v30, 1, 0.6, 0.5, 0.27, 0.4 }, 96000, 8192); const auto far = sound.at ({ 0, 0, 3 }, nullptr, { 0, 0, 0 }, sound.arrival ({ 0, 0, 3 }), false);
        auto loudness = [&] (double f) { double e = 0; int n = 0; for (int k = (int) (f / 1.06 / sound.binHz()); k <= (int) (f * 1.06 / sound.binHz()) + 1; ++k, ++n) e += std::norm (far[(size_t) k]); return std::sqrt (e / n); }; std::vector<Diagnostic> dg;
        // Volts at f, 2f, 3f
        auto tones = [&] (const Schematic& m, double f, double volts, double fs, double bass = 0) { auto c = Circuit::build (m, dg); c->prepare (fs); const int skip = (int) (0.25 * fs), N = (int) std::lround (std::round (0.2 * f) / f * fs); std::array<double, 3> r {}; std::array<Cpx, 3> v {}; for (int i = 0; i < skip + N; ++i) { const double t = i / fs, y = c->process (volts * std::sqrt (2.0) * std::sin (2 * pi * f * t) + bass * std::sqrt (2.0) * std::sin (2 * pi * 90 * t)); if (i >= skip) for (int k = 0; k < 3; ++k) v[(size_t) k] += (0.5 - 0.5 * std::cos (2 * pi * (i - skip) / N)) * y * std::polar (4.0 / N, -2 * pi * f * (k + 1) * t); } for (size_t k = 0; k < 3; ++k) r[k] = std::abs (v[k]); return r; };
        auto down = [&] (const std::array<double, 3>& t, double f, int k) { return 20 * std::log10 (t[0] * loudness (f) / (t[(size_t) k - 1] * loudness (k * f) + 1e-12)); };
        struct At { double f, k2, k3; }; double sum = 0; int n = 0;
        for (auto& m : { At { 300, 24, 35 }, At { 450, 48, 52 }, At { 700, 46, 42 }, At { 900, 33, 36 }, At { 1200, 25, 31 }, At { 1500, 25, 31 }, At { 1800, 28, 40 }, At { 2100, 30, 52 }, At { 2500, 32, 58 } })
        {
            const auto t = tones (on (v30), m.f, 10, 96000), quiet = tones (on (v30), m.f, 1, 96000), slow = tones (on (v30), m.f, 10, 48000), fast = tones (on (v30), m.f, 10, 192000), hard = tones (on (ev), m.f, 10, 96000); const double a = down (t, m.f, 2), b = down (t, m.f, 3), q = down (quiet, m.f, 2);
            std::printf ("  Vintage 30 at %4.0f Hz, 10 V: 2nd harmonic %.0f dB down (measured %.0f), 3rd %.0f (%.0f); at 1 V %.0f; at 48 / 192 kHz %.0f / %.0f; EVM12L %.0f, %.0f\n", m.f, a, m.k2, b, m.k3, q, down (slow, m.f, 2), down (fast, m.f, 2), down (hard, m.f, 2), down (hard, m.f, 3));
            CHECK (std::abs (a - m.k2) < 12 && std::abs (b - m.k3) < 12, "break-up at %g Hz", m.f); CHECK (q > a + 14, "quietly the cone stays clean at %g Hz", m.f); CHECK (std::abs (down (slow, m.f, 2) - down (fast, m.f, 2)) < 3, "break-up depends on the rate at %g Hz", m.f); sum += (a - m.k2) * (a - m.k2) + (b - m.k3) * (b - m.k3); n += 2;
        }
        std::printf ("  break-up: %.1f dB rms from the measurement\n", std::sqrt (sum / n)); CHECK (std::sqrt (sum / n) < 6.5, "break-up is %.1f dB rms off", std::sqrt (sum / n));
        // Far too loud, at the lowest rate, it stays finite
        for (double volts : { 100.0, 1000.0 }) { auto c = Circuit::build (on (v30), dg); c->prepare (44100); double top = 0; bool ok = true; for (int i = 0; i < 44100; ++i) { const double y = c->process (std::fmod (i * 1210 / 44100.0, 1.0) < 0.5 ? volts : -volts); ok = ok && std::isfinite (y); top = std::max (top, std::abs (y)); } CHECK (ok && top < 12 * volts, "break-up at %g V: %g V", volts, top); }
    }
    // Every amp on its own cabinet, loud, at both rates the app uses: it settles, and a new version or another cabinet takes over mid-note
    for (auto* file : { "04 Marshall JCM800 2203.solder", "05 Vox AC30 Top Boost.solder", "11 Mesa Boogie Mark IIC+.solder", "18 Peavey 5150.solder", "22 Roland JC-120.solder" })
    {
        if (! mine()) continue;
        const Schematic m = load (file); std::vector<Diagnostic> dg; auto make = [&] (int cab, bool split, double rate) { auto c = SplitCircuit::build (applyCabinet (m, cabinetPresets()[(size_t) cab].spec), split, dg); c->prepare (rate); c->warmUp (4); return c; };
        const double fs = 48000; auto a = make (2, false, fs), b = make (2, false, fs), c = make (8, false, fs), d = make (2, true, 2 * fs); auto in = [] (double t) { return 0.4 * std::sin (2 * M_PI * 82.4 * t) * std::exp (-std::fmod (t, 0.25) * 6); }; int n = 0; for (; n < 14000; ++n) a->process (in (n / fs)); b->takeOver (*a); c->takeOver (*a); d->takeOver (*a);
        double e = 0, s = 0, last = 0, top = 0, jumpC = 0, jumpD = 0; for (int i = 0; i < 6000; ++i, ++n) { const double x = in (n / fs), y = a->process (x), z = b->process (x), w = c->process (x); d->process (in ((n - 0.5) / fs)); const double v = d->process (x); s += y * y; e += (y - z) * (y - z); top = std::max (top, std::abs (y)); if (i == 1) { jumpC = std::abs (w - y); jumpD = std::abs (v - y); } last = v; }
        CHECK (e < s * 1e-10, "%s: the same speaker carries on %g off", file, std::sqrt (e / s)); CHECK (jumpC < 0.15 * top && jumpD < 0.15 * top && std::isfinite (last), "%s: takes over with a jump of %.2f and %.2f", file, jumpC / top, jumpD / top); CHECK (a->failedSamples() + b->failedSamples() + c->failedSamples() + d->failedSamples() == 0, "%s on its cabinet: solver", file);
    }
    // From a closed box to an open one and back, which has one element more: nothing is written where it doesn't belong, and the note goes on.
    // Closing a box takes away air that was moving, so the voltage does step. The app fades over that
    for (auto* file : { "04 Marshall JCM800 2203.solder", "11 Mesa Boogie Mark IIC+.solder", "18 Peavey 5150.solder" }) for (bool split : { false, true }) for (auto [from, to] : { std::pair { 2, 3 }, std::pair { 3, 2 } })
    {
        if (! mine()) continue;
        const Schematic m = load (file); std::vector<Diagnostic> dg; auto make = [&] (int cab) { auto c = SplitCircuit::build (applyCabinet (m, cabinetPresets()[(size_t) cab].spec), split, dg); c->prepare (48000); c->warmUp (4); return c; };
        auto a = make (from), b = make (to); int n = 0; auto in = [&] { return 0.3 * std::sin (2 * M_PI * 82.4 * n++ / 48000.0); }; double top = 0, jump = 0; for (int i = 0; i < 14000; ++i) top = std::max (top, std::abs (a->process (in())));
        b->takeOver (*a); bool ok = true; for (int i = 0; i < 4800; ++i) { const double x = in(), y = a->process (x), z = b->process (x); ok = ok && std::isfinite (z) && std::abs (z) < 3 * top; if (i == 2) jump = std::abs (z - y) / top; }
        CHECK (ok && jump < 0.7, "%s from cabinet %d to %d: jumps by %.2f", file, from, to, jump); if (! split) std::printf ("  %s, cabinet %d to %d: %.2f of the peak apart after 2 samples\n", file, from, to, jump);
    }
    std::printf ("%d checks, %d failed\n", checks, fails); return fails != 0;
}
