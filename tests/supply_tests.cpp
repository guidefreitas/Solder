// Power supplies under load, against measurements of real amps, and the Variac.
#include "../core/SplitCircuit.h"
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
using namespace solder;
static int fails = 0, checks = 0;
#define CHECK(c, ...) do { ++checks; if (! (c)) { ++fails; std::printf ("FAIL line %d: ", __LINE__); std::printf (__VA_ARGS__); std::puts (""); } } while (0)
static Schematic load (const char* f) { std::ifstream i (std::string (PRESET_DIR) + "/" + f); std::stringstream ss; ss << i.rdbuf(); Schematic s; std::string e; const bool ok = Schematic::fromText (ss.str(), s, e); CHECK (ok, "%s: %s", f, e.c_str()); return s; }

struct Meter { double ht = 0, bias = 0, amps = 0; };       // averages; amps: everything the output tubes draw
template <class C> static Meter measure (C& c, int ht, int bias, double secs, double input = 0)
{
    Meter m; const int N = (int) (96000 * secs); std::vector<TubeReading> t;
    for (int i = 0; i < N; ++i) { c.process (input * std::sin (i * 0.0262)); m.ht += c.probe (ht) / N; if (bias >= 0) m.bias += c.probe (bias) / N; }
    c.tubeReadings (t); for (auto& x : t) if (x.maxDissipation > 10) m.amps += x.plateAmps + x.screenAmps; return m;
}
static int labelled (const Schematic& s, const char* name) { for (size_t i = 0; i < s.parts.size(); ++i) if (s.parts[i].type == PartType::Label && s.parts[i].get ("value") == name) return (int) i; return -1; }

int main()
{
    std::vector<Diagnostic> dg;
    // How far the high voltage drops for each ampere drawn. Measured: marshallforum.com, "Electrical HT characteristics of PTs used in the 45-50W amps".
    struct Real { const char* file; double ohms, amps; };
    for (auto& q : { Real { "15 Marshall 1987 50 W Plexi.solder", 203, 0.25 }, Real { "14 Marshall JTM45.solder", 333, 0.12 } })
    {
        Meter m[2]; double extra = 0;
        for (int on = 0; on < 2; ++on)
        {
            auto s = load (q.file); const int ht = labelled (s, "HT1"); CHECK (ht >= 0, "%s: no HT1", q.file); if (ht < 0) return 1;
            const double ohms = 440 / q.amps;
            if (on)
            {
                Part r; r.type = PartType::Resistor; r.name = "RLOAD"; r.x = 900; r.y = 900; r.params["value"] = std::to_string (ohms);
                Part n = s.parts[(size_t) ht], g; n.x = r.pin (0).x; n.y = r.pin (0).y; g.type = PartType::Ground; g.name = "GND"; g.x = r.pin (1).x; g.y = r.pin (1).y;
                s.parts.push_back (r); s.parts.push_back (n); s.parts.push_back (g);
            }
            auto c = Circuit::build (s, dg); CHECK (c != nullptr, "%s doesn't build", q.file); if (c == nullptr) return 1;
            c->prepare (96000); c->warmUp(); m[on] = measure (*c, c->netlist().pinNet[(size_t) ht][0], -1, 0.5); if (on) extra = m[1].ht / ohms;
        }
        const double ohms = (m[0].ht - m[1].ht) / (extra + m[1].amps - m[0].amps);
        std::printf ("%-38s %.0f V idle, %.0f V with %.0f mA more: %.0f ohm, measured %.0f\n", q.file, m[0].ht, m[1].ht, 1000 * (extra + m[1].amps - m[0].amps), ohms, q.ohms);
        CHECK (std::abs (ohms / q.ohms - 1) < 0.2, "%s: supply of %.0f ohm, measured %.0f", q.file, ohms, q.ohms);
    }

    {   // The bias winding shares the transformer, so when a chord pulls the high voltage down, the bias source comes down with it, and the Variac moves both
        auto s = load ("04 Marshall JCM800 2203.solder"); auto c = SplitCircuit::build (s, false, dg); auto one = Circuit::build (s, dg); auto net = [&] (const char* p, int i) { return one->netlist().pinNet[(size_t) s.findPart (p)][(size_t) i]; };
        const int ht = one->netlist().pinNet[(size_t) labelled (s, "HT1")][0], v20 = net ("V21", 0);
        auto peak = [&] (double secs, double in) { double top = 0; for (int i = 0; i < (int) (96000 * secs); ++i) { c->process (in * std::sin (i * 0.0144)); top = std::max (top, std::abs (c->probe (v20))); } return top; };
        c->prepare (96000); c->warmUp(); const double quiet = peak (0.1, 0), a = measure (*c, ht, -1, 0.1).ht; peak (0.5, 0.5); const double loud = peak (0.1, 0.5); std::printf ("JCM800 bias winding: %.1f V peak at rest, %.1f V flat out\n", quiet, loud); const double held = measure (*c, ht, -1, 0.1, 0.5).ht; std::printf ("JCM800 flat out: %.0f V, from %.0f V at rest\n", held, a); CHECK (held > 395 && held < 435, "flat out a 100 W Marshall should sag to about 425 V (ampgarage.com), this one to %g", held); CHECK (loud < quiet * 0.995 && loud > quiet * 0.9, "the bias winding doesn't feel the load: %g and %g V", quiet, loud);
        c->setMains (0.75, true); c->warmUp(); const double low = peak (0.1, 0), b = measure (*c, ht, -1, 0.1).ht; std::printf ("JCM800 at 90 V: high voltage %.0f instead of %.0f V\n", b, a); CHECK (std::abs (b / a - 0.75) < 0.02 && std::abs (low / quiet - 0.75) < 0.02, "at 90 V the supplies are %g and %g of normal", b / a, low / quiet);
    }

    {   // Turning it while playing: no jump, the voltages follow at once and the heaters over seconds, and it all comes back
        auto s = load ("03 Fender Champ 5F1.solder"); auto make = [&] (double x) { auto c = Circuit::build (s, dg); c->prepare (96000); c->setMains (x); c->warmUp(); return c; };
        auto turned = make (1), normal = make (1), low = make (0.6); const int ht = turned->netlist().pinNet[(size_t) labelled (s, "B+")][0];
        auto on = [&] (Circuit& c, double secs) { return measure (c, ht, -1, secs); };
        const auto n = on (*normal, 0.5), l = on (*low, 0.5); turned->setMains (0.6); on (*turned, 1.5); const auto early = on (*turned, 0.5); on (*turned, 38); const auto late = on (*turned, 0.5); turned->setMains (1); on (*turned, 40); const auto back = on (*turned, 0.5);
        std::printf ("Champ from 120 to 72 V: output tube %.1f mA, after 2 s %.1f, after 40 s %.1f (started there: %.1f), back at 120 V %.1f\n", n.amps * 1e3, early.amps * 1e3, late.amps * 1e3, l.amps * 1e3, back.amps * 1e3);
        CHECK (l.amps < 0.7 * n.amps && l.amps > 0.1 * n.amps, "at 72 V the tube draws %g of normal", l.amps / n.amps); CHECK (early.amps > late.amps * 1.01, "the heater doesn't lag"); CHECK (std::abs (late.amps / l.amps - 1) < 0.01, "turned down, it settles %g off", late.amps / l.amps - 1); CHECK (std::abs (back.amps / n.amps - 1) < 0.01, "turned back up, it settles %g off", back.amps / n.amps - 1);
    }

    // The line's frequency: the switch plays exactly what a drawing for 50 Hz does (which compare_spice.py can check), the ripple grows and is at 100 Hz, and changing it doesn't jump
    for (auto* f : { "15 Marshall 1987 50 W Plexi.solder", "03 Fender Champ 5F1.solder", "39 Marshall JMP-1.solder" })
    {
        auto s = load (f), drawn = s; for (auto& p : drawn.parts) if (p.params.count ("freq")) p.params["freq"] = "50";
        auto make = [&] (const Schematic& d, double hz) { auto c = Circuit::build (d, dg); c->prepare (96000); c->setMainsHz (hz); c->warmUp(); return c; }; auto fifty = make (s, 50), same = make (drawn, 0), sixty = make (s, 60), plain = make (s, 0);
        double off = 0, off60 = 0; for (int i = 0; i < 9600; ++i) { const double x = 0.05 * std::sin (i * 0.0144); off = std::max (off, std::abs (fifty->process (x) - same->process (x))); off60 = std::max (off60, std::abs (sixty->process (x) - plain->process (x))); } CHECK (off == 0 && off60 == 0, "%s: the switch differs from the drawing by %g and %g V", f, off, off60);
        if (f[0] == '3') continue;
        int ht = labelled (s, "HT1"); if (ht < 0) ht = labelled (s, "B+"); ht = fifty->netlist().pinNet[(size_t) ht][0];
        auto part = [&] (Circuit& c, double hz) { double a = 0, b = 0, m = 0; const int N = 96000; for (int i = 0; i < N; ++i) { c.process (0); const double v = c.probe (ht); m += v / N; a += v * std::sin (2 * M_PI * hz * i / N); b += v * std::cos (2 * M_PI * hz * i / N); } return std::pair { 2 * std::hypot (a, b) / N, m }; };
        for (int i = 0; i < 48000; ++i) { fifty->process (0); sixty->process (0); } const auto r50 = part (*fifty, 100), r60 = part (*sixty, 120), wrong = part (*fifty, 120);
        std::printf ("%-38s ripple %.2f V at 120 Hz, %.2f V at 100 Hz; %.1f and %.1f V DC\n", f, r60.first, r50.first, r60.second, r50.second); CHECK (r50.first / r60.first > 1.1 && r50.first / r60.first < 1.45 && wrong.first < 0.05 * r50.first, "%s: ripple %g V on 50 Hz, %g on 60", f, r50.first, r60.first); CHECK (r50.second <= r60.second && r50.second > 0.97 * r60.second, "%s: high voltage on 50 Hz", f);
        double step = 0, steady = 0, last = sixty->probe (ht); for (int i = 0; i < 9600; ++i) { if (i == 4800) sixty->setMainsHz (50); sixty->process (0); const double v = sixty->probe (ht), d = std::abs (v - last); last = v; (i < 4800 ? steady : step) = std::max (i < 4800 ? steady : step, d); } CHECK (step < 1.3 * steady, "%s: the high voltage jumps by %g V, normally %g", f, step, steady);
    }

    // Amps whose supply isn't a transformer: the JC-120's rails sag as they should for 60 W a side, and follow the Variac
    {
        auto s = load ("22 Roland JC-120.solder"); auto clip = [&] (double mains, double from, double to) { auto c = Circuit::build (s, dg); for (size_t i = 0; i < c->controls().size(); ++i) if (c->controls()[i].label == "Volume") c->setControl ((int) i, 1); c->prepare (96000); c->setMains (mains); c->warmUp(); double top = 0; for (int i = 0; i < (int) (96000 * to); ++i) { const double y = c->process (0.6 * std::sin (i * 0.0144)); if (i >= from * 96000) top = std::max (top, std::abs (y)); } CHECK (c->failedSamples() == 0, "JC-120 at %g mains", mains); return top; };
        const double first = clip (1, 0, 0.012), later = clip (1, 0.4, 0.5), low = clip (0.75, 0.4, 0.5); std::printf ("JC-120 clips at %.1f V at first, %.1f V when held, %.1f V at 90 V\n", first, later, low); CHECK (later < first * 0.97 && later > first * 0.8, "JC-120 clips at %g, then %g V", first, later); CHECK (low / later > 0.68 && low / later < 0.8, "JC-120 at 90 V clips at %g of normal", low / later);
    }

    // Every amp solves and stays bounded with the Variac thrown around, and a new version takes over mid-note, whether split or not
    for (auto* f : { "01 Fender Princeton AA964.solder", "05 Vox AC30 Top Boost.solder", "06 Fender Twin 5F8-A.solder", "11 Mesa Boogie Mark IIC+.solder", "14 Marshall JTM45.solder", "18 Peavey 5150.solder", "21 Mesa Boogie Dual Rectifier.solder", "22 Roland JC-120.solder", "24 Fender Tweed Deluxe 5E3.solder", "25 Fender Blues Junior.solder", "26 Ampeg SVT.solder" })
    {
        auto s = load (f); auto a = SplitCircuit::build (s, false, dg), b = SplitCircuit::build (s, false, dg), t = SplitCircuit::build (s, true, dg); auto in = [] (int i) { return 0.5 * std::sin (i * 0.0144) * std::exp (-(i % 24000) / 9600.0); };
        for (auto* c : { a.get(), b.get(), t.get() }) { c->prepare (96000); c->warmUp (4); } int n = 0; double top = 0; bool ok = true;
        for (double v : { 60.0, 140.0, 85.0 }) for (int i = 0; i < 48000; ++i, ++n) { if (i == 0) a->setMains (v / 120); const double y = a->process (in (n)); ok = ok && std::isfinite (y); top = std::max (top, std::abs (y)); }
        for (auto* c : { b.get(), t.get() }) { c->takeOver (*a); c->setMains (85 / 120.0); } double e = 0, sum = 0, far = 0; for (int i = 0; i < 9600; ++i, ++n) { const double y = a->process (in (n)), z = b->process (in (n)), w = t->process (in (n)); e += (y - z) * (y - z); far += (y - w) * (y - w); sum += y * y; }
        std::printf ("%-38s 60 to 140 V: peak %.1f V; carries on %.0e off, split %.3f off\n", f, top, std::sqrt (e / sum), std::sqrt (far / sum));
        CHECK (ok && a->failedSamples() == 0, "%s with the Variac moving: %ld unsolved", f, a->failedSamples()); CHECK (e < sum * 1e-8, "%s: another version doesn't carry on at this voltage", f); CHECK (far < sum * 0.01, "%s: the split version is %g off at this voltage", f, std::sqrt (far / sum));
    }
    std::printf ("%d checks, %d failed\n", checks, fails); return fails != 0;
}
