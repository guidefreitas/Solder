#include "Variation.h"
#include "Circuit.h"
#include "Units.h"
#include <algorithm>
#include <cstdint>
#include <memory>

namespace solder {

namespace {
struct Dice                      // independent numbers for each part name, so adding a part leaves the others alone
{
    std::uint64_t s;
    Dice (int unit, const std::string& name) { s = 1469598103934665603ull ^ ((std::uint64_t) unit * 0x9E3779B97F4A7C15ull); for (unsigned char c : name) { s ^= c; s *= 1099511628211ull; } }
    double uniform() { s += 0x9E3779B97F4A7C15ull; auto z = s; z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull; z = (z ^ (z >> 27)) * 0x94D049BB133111EBull; return (double) ((z ^ (z >> 31)) >> 11) / 9007199254740992.0; }
    double bell() { for (;;) { const double g = std::sqrt (-2 * std::log (uniform() + 1e-300)) * std::cos (6.283185307179586 * uniform()) / 2; if (std::abs (g) <= 1) return g; } }    // -1..1, the limits being two standard deviations
};
std::string pc (double f) { char b[32]; std::snprintf (b, sizeof b, "%+.0f%%", 100 * (f - 1)); return b; }
}

Schematic applyUnit (const Schematic& in, std::vector<Change>* out, const std::string& only)
{
    Schematic s = in; s.unit = {};
    if (out) out->clear();
    if (! in.unit.active()) return s;
    const double t = in.unit.tolerance / 5, w = in.unit.wear / 10;       // t = 1: the tolerance printed on the part. w = 1: decades of use
    const int number = in.unit.number;
    const std::string wall = "Wall voltage"; bool wallListed = false;

    for (auto& p : s.parts)
    {
        const bool mains = p.type == PartType::VAC || p.type == PartType::PowerTransformer;
        if (! only.empty() && only != (mains ? wall : p.name)) continue;
        Dice d (number, mains ? wall : p.name);
        auto num = [&] (const char* key) { double v = 0; parseValue (p.get (key), v); return v; };
        auto scale = [&] (const char* key, double f) { const double v = num (key); if (v > 0) p.params[key] = formatValue (v * f, 9); };
        auto log = [&] (const char* what, const std::string& drawn, const std::string& actual, double f, const std::string& note = {}) { if (out) out->push_back ({ mains ? wall : p.name, what, drawn, actual, 100 * (f - 1), note }); };
        auto main = [&] (const char* key, const char* what, double f, const std::string& note = {}) { const double v = num (key); if (v <= 0) return; const auto was = p.get (key); scale (key, f); log (what, was, formatValue (v * f, 4), f, note); };

        switch (p.type)
        {
            case PartType::Resistor:         // carbon composition: 10 %, and high values creep upwards over the years
            {
                const double g = d.bell(), u = d.uniform();
                main ("value", "Resistance", (1 + 0.10 * t * g) * (1 + w * (0.02 + 0.16 * u * u) * (num ("value") >= 47e3 ? 1.0 : 0.5)));
                break;
            }
            case PartType::Capacitor:
            {
                const double c = num ("value"), g = d.bell(), u = d.uniform(), k = d.uniform();
                if (c >= 1e-6)               // electrolytic: wide tolerance; with age it dries out, losing capacitance and gaining series resistance
                {
                    const double esr = num ("esr") + 40 * w * w * (0.3 + k) * std::sqrt (20e-6 / c);
                    if (w > 0) p.params["esr"] = formatValue (esr, 4);
                    main ("value", "Capacitance", (1 + t * (0.05 + 0.20 * g)) * (1 - w * (0.15 + 0.5 * u)), w > 0 ? "ESR " + formatValue (esr, 2) + " ohm" : "");
                }
                else                         // film, paper, ceramic: old coupling caps let a little DC through
                {
                    std::string note;
                    if (w > 0 && c >= 1e-9) { const double r = std::pow (10.0, 10 - 2.6 * w * u); p.params["leak"] = formatValue (r, 4); if (r < 1e9) note = "leaks, " + formatValue (r, 2) + "ohm"; }
                    main ("value", "Capacitance", 1 + t * (c < 1e-9 ? 0.20 : 0.10) * g, note);
                }
                break;
            }
            case PartType::Pot: main ("value", "Resistance", 1 + 0.20 * t * d.bell()); break;
            case PartType::Inductor: scale ("r", 1 + 0.05 * t * d.bell()); main ("value", "Inductance", 1 + 0.10 * t * d.bell()); break;
            case PartType::OutputTransformer: case PartType::Transformer: case PartType::UltralinearTransformer:
            {
                const double lk = 1 + 0.20 * t * d.bell(), z = 1 + 0.03 * t * d.bell(); scale ("ll", lk); scale ("zp", z); scale ("rp", 1 + 0.05 * t * d.bell()); scale ("rs", 1 + 0.05 * t * d.bell());
                main ("lp", "Primary inductance", 1 + 0.15 * t * d.bell(), "leakage " + pc (lk) + ", impedance " + pc (z)); break;
            }
            case PartType::VAC: case PartType::PowerTransformer:
            {
                const double f = 1 + 0.03 * t * d.bell(), v = num ("value"); if (v <= 0) break; scale ("value", f);
                if (! wallListed) { log ("All mains windings", "nominal", pc (f), f); wallListed = true; } break;
            }
            case PartType::Triode: case PartType::Pentode:
            {
                DeviceModel m; if (auto* f = findModel (p.get ("model"), p.type == PartType::Triode ? ModelKind::Triode : ModelKind::Pentode)) m = *f; else break;
                std::string err; if (! applyTweaks (m, p.get ("tweak"), err)) break;
                // Two triodes in one bottle (V1A, V1B) share a history but not everything
                std::string bottle = p.name; if (bottle.size() > 2 && std::isalpha ((unsigned char) bottle.back()) && std::isdigit ((unsigned char) bottle[bottle.size() - 2])) bottle.pop_back();
                Dice b (number, bottle + " bottle"); const double shared = b.bell(), age = b.uniform(); const bool power = p.type == PartType::Pentode;
                const double emission = (1 + 0.12 * t * (0.7 * shared + 0.3 * d.bell())) * (1 - w * (power ? 0.15 + 0.40 * age : 0.10 + 0.35 * age));
                const double mu = (1 + (power ? 0.02 : 0.05) * t * d.bell()) * (1 - (power ? 0.01 : 0.06) * w * age);
                std::string tw = p.get ("tweak"); char buf[64]; auto add = [&] (const char* key, double v) { tw += std::string (" ") + key + "=" + writeNumber ("%.*g", 7, v); };
                add ("kg1", m.get ("kg1") / emission); add ("mu", m.get ("mu") * mu); if (power) add ("kg2", m.get ("kg2") / emission); else add ("vct", m.get ("vct") + 0.05 * t * d.bell());
                p.params["tweak"] = tw; std::snprintf (buf, sizeof buf, "%.0f%% current", 100 * emission); log ("Emission", p.get ("model"), buf, emission, power ? "grid control " + pc (mu) : "gain " + pc (mu));
                break;
            }
            case PartType::Rectifier:
            {
                DeviceModel m; if (auto* f = findModel (p.get ("model"), ModelKind::Rectifier)) m = *f; else break;
                std::string err; if (m.name == "Silicon" || ! applyTweaks (m, p.get ("tweak"), err)) break;
                const double f = (1 + 0.08 * t * d.bell()) * (1 - 0.45 * w * (0.3 + 0.7 * d.uniform())); char buf[64]; p.params["tweak"] = p.get ("tweak") + " perv=" + writeNumber ("%.*g", 7, m.get ("perv") * f);
                std::snprintf (buf, sizeof buf, "%.0f%% current", 100 * f); log ("Emission", p.get ("model"), buf, f); break;
            }
            case PartType::BJT: case PartType::JFET:
            {
                const bool fet = p.type == PartType::JFET; DeviceModel m; if (auto* f = findModel (p.get ("model"), fet ? ModelKind::JFET : ModelKind::BJT)) m = *f; else break; std::string err; if (! applyTweaks (m, p.get ("tweak"), err)) break;
                const char* key = fet ? "vto" : "bf"; const double f = 1 + (fet ? 0.25 : 0.35) * t * d.bell(); p.params["tweak"] = p.get ("tweak") + " " + key + "=" + writeNumber ("%.*g", 7, m.get (key) * f);
                log (fet ? "Cutoff voltage" : "Current gain", formatValue (m.get (key)), formatValue (m.get (key) * f), f); break;
            }
            case PartType::Speaker:
            {
                const double f = (1 + 0.10 * t * d.bell()) * (1 - 0.12 * w * d.uniform()), re = 1 + 0.05 * t * d.bell(); scale ("re", re); scale ("qms", 1 + 0.10 * t * d.bell()); scale ("qes", 1 + 0.10 * t * d.bell());
                main ("fs", "Cone resonance", f, "coil " + pc (re)); break;
            }
            case PartType::SpringTank: scale ("gain", 1 + 0.10 * t * d.bell()); main ("decay", "Decay time", 1 + 0.15 * t * d.bell()); break;
            case PartType::BucketBrigade: { const double f = 1 + 0.10 * t * d.bell(); scale ("d1", f); scale ("d2", f); scale ("dmin", f); main ("dmax", "Clock", f); break; }
            case PartType::VCA: { const double z = num ("zero"); p.params["zero"] = formatValue (z + 0.02 * t * d.bell(), 5); main ("gain", "Gain", 1 + 0.10 * t * d.bell()); break; }      // the data sheet allows -1 to +2 dB
            case PartType::Tape: main ("top", "Treble", (1 + 0.15 * t * d.bell()) * (1 - 0.5 * w * (0.3 + 0.7 * d.uniform()))); scale ("gain", 1 + 0.10 * t * d.bell()); scale ("full", 1 + 0.10 * t * d.bell()); break;      // heads wear, and get dirty
            case PartType::LightCell: scale ("release", 1 + 0.30 * t * d.bell()); scale ("memory", 1 + 0.30 * t * d.bell()); main ("rlit", "Lit resistance", (1 + 0.25 * t * d.bell()) * (1 + 1.5 * w * d.uniform())); break;       // the panel fades with the years
            case PartType::Optocoupler:           // hand-made parts; the neon slowly blackens its own glass
            {
                const double v = 1 + 0.10 * t * d.bell(); scale ("strike", v); scale ("burn", v); scale ("rise", 1 + 0.30 * t * d.bell());
                main ("rlit", "Lit resistance", (1 + 0.35 * t * d.bell()) * (1 + 1.5 * w * d.uniform()), "lamp voltage " + pc (v)); break;
            }
            default: break;
        }
    }
    return s;
}

std::vector<float> testPhrase (const Schematic& s)
{
    std::vector<Diagnostic> diag; auto c = Circuit::build (s, diag); if (! c) return {};
    constexpr double fs = 48000; const int n = (int) (fs * 0.9);
    c->prepare (fs); c->warmUp(); std::vector<float> out ((size_t) n);
    // An open fifth, then a higher note, plucked hard and left to ring: 0.35 V peak, a healthy humbucker
    const struct { double f, at, amp; } notes[] = { { 110, 0, .5 }, { 164.8, .008, .4 }, { 440, .5, .5 } };
    for (int i = 0; i < n; ++i)
    {
        double x = 0; const double t = i / fs;
        for (auto& q : notes) if (t >= q.at) for (int h = 1; h <= 8; ++h) { const double u = t - q.at; x += q.amp * std::sin (0.45 * h) / (h * 0.9) * std::exp (-u * (1.5 + 1.1 * h)) * (1 - std::exp (-u * 1500)) * std::sin (6.283185307179586 * q.f * h * u); }
        out[(size_t) i] = (float) c->process (0.35 * x);
    }
    return out;
}

Difference compareSound (const std::vector<float>& a, const std::vector<float>& b)
{
    double e = 0, pa = 1e-20, pb = 1e-20; for (size_t i = 0; i < std::min (a.size(), b.size()); ++i) { const double d = (double) a[i] - b[i]; e += d * d; pa += (double) a[i] * a[i]; pb += (double) b[i] * b[i]; }
    return { e / pa, 10 * std::log10 (pb / pa) };
}

} // namespace solder
