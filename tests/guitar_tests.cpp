// The guitar model against theory, and against a circuit that has the same pickup, controls and cable drawn as ordinary parts.
#include "../core/SplitCircuit.h"
#include "../core/Guitar.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
using namespace solder;
static int fails = 0, checks = 0;
#define CHECK(c, ...) do { ++checks; if (! (c)) { ++fails; std::printf ("FAIL line %d: ", __LINE__); std::printf (__VA_ARGS__); std::puts (""); } } while (0)
static Schematic load (const std::string& f) { std::ifstream i (f); std::stringstream ss; ss << i.rdbuf(); Schematic s; std::string e; CHECK (Schematic::fromText (ss.str(), s, e), "%s: %s", f.c_str(), e.c_str()); return s; }
static double db (double x) { return 20 * std::log10 (std::max (x, 1e-12)); }

static Part& part (Schematic& s, const char* name) { return s.parts[(size_t) s.findPart (name)]; }
static void add (Schematic& s, PartType t, const char* name, const char* value, std::vector<std::string> nets)
{
    static int y = 1000; Part p; p.type = t; p.name = name; p.x = 1000; p.y = y += 40; p.params["value"] = value; s.parts.push_back (p);
    for (size_t k = 0; k < nets.size(); ++k) { Part l; l.type = PartType::Label; l.name = "NET"; const auto at = p.pin ((int) k); l.x = at.x; l.y = at.y; l.params["value"] = nets[k]; s.parts.push_back (l); }
}
static void name (Schematic& s, const char* p, int pin, const char* net) { const auto at = part (s, p).pin (pin); Part l; l.type = PartType::Label; l.name = "NET"; l.x = at.x; l.y = at.y; l.params["value"] = net; s.parts.push_back (l); }

int main()
{
    // The difference between two guitars, measured with sines
    for (double rate : { 48000.0, 96000.0 }) for (int k = 0; k < 8; ++k)
    {
        GuitarSpec g; if (k == 1) g.volume = 0.7; if (k == 2) g.tone = 0; if (k == 3) g.pickup = 4; if (k == 4) { g.mine = 3; g.pickup = 1; } if (k == 5) g.cable = 20; if (k == 6) { g.mine = 4; g.pickup = 3; } if (k == 7) g.input = 2;
        for (double hz : { 82.0, 440.0, 1500.0, 3000.0, 5000.0 })
        {
            GuitarNetwork w; w.set (g, rate); double c = 0, s = 0; const int n = (int) rate / 5; for (int i = 0; i < 2 * n; ++i) { const double p = 2 * M_PI * hz * i / rate, y = w.process (std::sin (p)); if (i >= n) { c += y * std::cos (p); s += y * std::sin (p); } }
            const double got = db (2 * std::hypot (c, s) / n), want = db (guitarResponse (g, hz) / ownResponse (g, hz)); CHECK (std::abs (got - want) < (hz > 4000 ? 1.2 : 0.6), "guitar %d at %g Hz, rate %g: %.2f dB, theory %.2f", k, hz, rate, got, want); if (k == 0) CHECK (std::abs (got) < 0.05, "the same guitar changes %g Hz by %.3f dB", hz, got);
        }
    }
    // Changing the pickup or a cable while it plays doesn't jump. (The knobs are turned gradually, by GuitarStage.)
    {
        GuitarNetwork w; GuitarSpec g; w.set (g, 48000); double last = 0, most = 0; for (int i = 0; i < 96000; ++i)
        {
            if (i % 4000 == 0) { const int k = i / 4000; g.pickup = k % 5; g.cable = k % 3 == 0 ? 1 : 15; g.mine = k % 7 == 6 ? 2 : 0; w.set (g, 48000); }
            const double y = w.process (0.3 * std::sin (2 * M_PI * 200 * i / 48000.0)); most = std::max (most, std::abs (y - last)); last = y; } CHECK (most < 0.12, "a change of guitar jumps by %g", most);
    }

    // The Fuzz Face loads the guitar as heavily as anything, and not evenly. Once with this guitar drawn in its schematic, once plugged in
    const auto fuzz = load (PEDAL_DIR "/04 Fuzz Face.solder"); CHECK (drawnGuitar (fuzz) >= 0 && drawnGuitar (load (PEDAL_DIR "/08 Dallas Rangemaster.solder")) >= 0 && drawnGuitar (load (PEDAL_DIR "/03 ProCo RAT.solder")) < 0, "drawn guitars");
    for (double volume : { 1.0, 0.7, 0.4 })
    {
        const double rate = 192000; GuitarSpec g; g.volume = volume; std::vector<Diagnostic> d;
        auto drawn = fuzz; part (drawn, "RP").params["value"] = "5899"; part (drawn, "LP").params["value"] = "2.3"; part (drawn, "GV").params["set"] = std::to_string (volume * 10);
        drawn.wires.erase (std::remove_if (drawn.wires.begin(), drawn.wires.end(), [] (const Wire& w) { return w.x1 == 22 && w.y1 == 23; }), drawn.wires.end());
        name (drawn, "GV", 0, "TOP"); name (drawn, "GV", 1, "WIPER"); name (drawn, "C1", 0, "JACK"); add (drawn, PartType::Resistor, "Rs", "100", { "WIPER", "JACK" }); add (drawn, PartType::Capacitor, "Cw", "500p", { "WIPER", "0" });
        add (drawn, PartType::Capacitor, "Cc", "120p", { "TOP", "0" }); add (drawn, PartType::Resistor, "Rl", "2M", { "TOP", "0" }); add (drawn, PartType::Resistor, "Rt", "250007.5", { "TOP", "TONE" }); add (drawn, PartType::Capacitor, "Ct", "47n", { "TONE", "0" });
        auto a = Circuit::build (drawn, d); auto b = SplitCircuit::build (plugIn (fuzz), false, d); CHECK (a && b, "builds: %s", d.empty() ? "" : d.front().message.c_str()); if (! a || ! b) break;
        a->prepare (rate); a->warmUp(); b->prepare (rate); b->warmUp(); GuitarNetwork first, coil; first.set (g, rate); coil.set (g, rate); b->setSourceOhms (coil.ohms()); b->applyControls();
        double own = 0, amps = 0, before = 0, err = 0, sum = 0, unloaded = 0; const double C = 620e-12, G = 1 / 2e6 + 2 / 250e3 + 1e-6;
        auto c = SplitCircuit::build (plugIn (fuzz), false, d); c->prepare (rate); c->warmUp(); GuitarNetwork flat; flat.set (g, rate);        // and without feeling the load
        for (int i = 0; i < (int) (rate * 0.4); ++i)
        {
            const double t = i / rate, e = 0.15 * std::exp (-std::fmod (t, 0.2) * 8) * (std::sin (2 * M_PI * 196 * t) + 0.4 * std::sin (2 * M_PI * 2351 * t)); const int fine = 64; const double h = 1 / rate / fine;
            for (int k = 1; k <= fine; ++k) { const double x = before + (e - before) * k / fine; amps += h / 2.3 * (x - 6000 * amps - own); own += h / C * (amps - G * own); } before = e;       // what an interface would record
            const double v = first.process (own), usual = v / pickupLoad, open = v + coil.open (0) + coil.ohms() * usual, y = b->process (open); coil.close (b->inputAmps (open) - usual);
            const double z = a->process (e), w = c->process (flat.process (own)); if (t > 0.1) { err += (y - z) * (y - z); sum += z * z; unloaded += (w - z) * (w - z); }
        }
        std::printf ("Fuzz Face, guitar at %g: plugged in, %.1f dB from the drawn one; without the load %.1f dB\n", volume * 10, 10 * std::log10 (err / sum), 10 * std::log10 (unloaded / sum));
        CHECK (err < sum * 1e-3, "plugged in at %g: %.1f dB from the same guitar drawn", volume * 10, 10 * std::log10 (err / sum)); CHECK (unloaded > err * 10, "the load should matter"); CHECK (b->failedSamples() == 0, "solver");
    }
    // An amp made ready for the guitar, with nothing connected, sounds as before
    for (auto* f : { "/01 Fender Princeton AA964.solder", "/11 Mesa Boogie Mark IIC+.solder" }) for (bool split : { false, true })
    {
        const auto s = load (std::string (PRESET_DIR) + f); std::vector<Diagnostic> d; auto a = SplitCircuit::build (s, split, d), b = SplitCircuit::build (plugIn (s), split, d); double err = 0, sum = 0; for (auto* c : { a.get(), b.get() }) { c->prepare (96000); c->warmUp (4); }
        for (int i = 0; i < 9600; ++i) { const double x = 0.2 * std::sin (i * 0.03), y = a->process (x), z = b->process (x); err += (y - z) * (y - z); sum += y * y; } CHECK (err < sum * 1e-8, "%s: %.1f dB apart", f, 10 * std::log10 (err / sum));
    }
    std::printf ("%d checks, %d failed\n", checks, fails); return fails != 0;
}
