#include "SpeakerLoad.h"
#include "Cone.h"
#include "Units.h"
#include <algorithm>
#include <array>

namespace solder {

static Cpx motional (const CabinetModel::Box& b, const SpeakerModel& s, double hz)
{
    const double w0 = 2 * pi * s.fs, w = 2 * pi * hz, sd = pi * s.radius * s.radius, k = w0 * w0 * s.mms, bl2 = w0 * s.mms * s.re / s.qes; const Cpx j (0, 1); Cpx through;
    return bl2 / (w0 * s.mms / s.qms + j * w * s.mms + k / (j * w) + sd * sd * b.load (hz, through));
}

Cpx impedance (const CabinetSpec& c, double hz)
{
    const auto cab = c.fitted(); const auto& s = speakerModels()[(size_t) cab.speaker]; const LossyCoil q (s.le); const Cpx jw (0, 2 * pi * hz); auto both = [] (Cpx a, Cpx b) { return a * b / (a + b); };
    return s.re + jw * q.l0 + both (jw * q.l1, q.r1) + both (jw * q.l2, q.r2) + motional (CabinetModel::Box (cab), s, hz);
}

BoxAir boxAir (const CabinetSpec& c)
{
    const auto cab = c.fitted(); const auto& s = speakerModels()[(size_t) cab.speaker]; const CabinetModel::Box b (cab); Cpx through; const Cpx j (0, 1); const double sd = pi * s.radius * s.radius, w0 = 2 * pi * s.fs, k0 = w0 * w0 * s.mms, rms = w0 * s.mms / s.qms, bl2 = w0 * s.mms * s.re / s.qes;
    // A first guess from the box alone: a spring, or a resonance with the opening
    const double w = 2 * pi * 20, low = sd * sd * b.load (20, through).imag(); std::array<double, 5> p { 1, 1, 1, 1, 3 };       // stiffness, moving mass, damping, mass and Q of the opening
    const bool open = low > 0; if (! open) p[0] = -low * w / k0;
    else
    {
        double peak = 20, top = 0; for (double f = 30; f < 1000; f *= 1.01) { const double z = std::abs (b.load (f, through)); if (z < top) break; top = z; peak = f; }
        const double wb = 2 * pi * peak, m = low / w / (1 + std::pow (20 / peak, 2)); p[3] = m / s.mms; p[0] = wb * wb * m / k0; p[4] = std::clamp (sd * sd * top / (wb * m), 0.3, 50.0);
    }
    // Then the impedance itself, up to where the voice coil takes over
    std::vector<std::pair<double, Cpx>> goal; for (double f = 30; f < 450; f *= 1.045) goal.push_back ({ 2 * pi * f, s.re + motional (b, s, f) });
    auto miss = [&] (const std::array<double, 5>& q)
    {
        double e = 0; const double k = q[0] * k0, m = q[3] * s.mms;
        for (auto& [om, z] : goal) { const Cpx spring = k / (j * om), air = open ? 1.0 / (1.0 / spring + 1.0 / (j * om * m + std::sqrt (k * m) / q[4])) : spring; e += std::norm (std::log ((s.re + bl2 / (rms * q[2] + j * om * s.mms * q[1] + k0 / (j * om) + air)) / z)); }
        return e;
    };
    double least = miss (p); for (double step = 0.2; step > 0.002; )
    {
        bool better = false; for (size_t i = 0; i < (open ? 5u : 3u); ++i) for (double by : { 1 + step, 1 / (1 + step) }) { auto q = p; q[i] = std::clamp (q[i] * by, 0.05, 50.0); if (const double e = miss (q); e < least) { least = e; p = q; better = true; } }
        if (! better) step /= 2;
    }
    return { p[0], open ? p[3] : 0, p[4], p[2], p[1] };
}

Schematic applyCabinet (const Schematic& in, const CabinetSpec& c)
{
    auto follows = [] (const Part& p) { return p.type == PartType::Speaker && p.get ("load") == "cabinet page"; };
    const auto parts = std::count_if (in.parts.begin(), in.parts.end(), follows); if (parts == 0) return in;
    Schematic s = in; const auto cab = c.fitted(); const auto& m = speakerModels()[(size_t) cab.speaker]; const auto air = boxAir (cab);
    for (auto& p : s.parts) if (follows (p))
    {
        double re = 0; if (! parseValue (p.get ("re"), re)) continue;
        auto put = [&] (const char* key, double v) { p.params[key] = formatValue (v, 6); };
        put ("le", m.le * re / m.re); const double heavier = std::sqrt (air.load); put ("fs", m.fs / heavier); put ("qms", std::min (90.0, m.qms * heavier / air.damping)); put ("qes", m.qes * heavier); put ("air", 100 * air.stiffness); put ("vent", 100 * air.mass / air.load); put ("ventq", air.q); put ("mms", 1000 * m.mms * air.load); put ("travel", m.travel); put ("watts", m.watts); put ("rough", 100 * m.rough); put ("bends", 100 * (12 / m.inches) * m.joint / 4000);
        put ("count", std::max (1.0, (double) cab.count / (double) parts)); p.params["coil"] = "lossy"; p.params["load"] = "as drawn";
    }
    return s;
}

} // namespace solder
