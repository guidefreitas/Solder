#include "Guitar.h"
#include <algorithm>
#include <cmath>
#include <complex>

namespace solder {

// Resistance and inductance: middle of the ranges at planetz.com/pickup-inductance; for the hot one, early Seymour Duncan JBs measured by
// their owner (forum.seymourduncan.com, 8.0 to 8.5 H, 16.2 k). Capacitance: near the measurements at sound-au.com/articles/pickups.htm.
// The losses and how loud the pickups are next to each other are estimates.
const std::vector<PickupModel>& pickupModels()
{
    static const std::vector<PickupModel> v {
        { "Single coil",           2.3,  6.0e3,  120e-12, 2.0e6, 250e3, 47e-9,  1.0 },
        { "P-90",                  5.8,  8.0e3,  100e-12, 1.0e6, 500e3, 22e-9,  1.5 },
        { "Humbucker, vintage",    4.0,  7.8e3,  60e-12,  0.6e6, 500e3, 22e-9,  1.6 },
        { "Humbucker, high output", 8.2, 16.2e3, 80e-12,  0.6e6, 500e3, 22e-9,  2.3 },
        { "Active",                0.05, 10.0e3, 100e-12, 1.0e6, 25e3,  100e-9, 2.5 } };
    return v;
}
const std::vector<InputModel>& interfaceInputs()
{
    static const std::vector<InputModel> v { { "Instrument input, 1 megohm", 1e6 }, { "Instrument input, 500 k", 500e3 }, { "Line input, 10 k", 10e3 } };
    return v;
}

namespace {
struct Values { double ratio, L1, R1, C1, G1, L2, R2, Cp, Gp, top, bottom, toneR, toneC, cable; };
template <class T> const T& pick (const std::vector<T>& v, int i) { return v[(size_t) std::clamp (i, 0, (int) v.size() - 1)]; }

Values valuesOf (const GuitarSpec& g)
{
    const auto &mine = pick (pickupModels(), g.mine), &now = g.pickup <= 0 ? mine : pick (pickupModels(), g.pickup - 1); Values v;
    v.ratio = now.output / mine.output; v.L1 = mine.henries; v.R1 = mine.ohms; v.C1 = mine.farads + std::max (0.1, g.myCable) * cableFarads;
    v.G1 = 1 / mine.loss + 2 / mine.pot + 1 / pick (interfaceInputs(), g.input).ohms;       // both its controls all the way up; above some 15 Hz the tone capacitor is as good as a wire
    v.L2 = now.henries; v.R2 = now.ohms; v.Cp = now.farads; v.Gp = 1 / now.loss; v.toneC = now.toneCap; v.cable = std::max (0.1, g.cable) * cableFarads;
    auto track = [] (double x) { const double r = 0.85 / 0.15, k = r * r; return (std::pow (k, std::clamp (x, 0.0, 1.0)) - 1) / (k - 1); };      // an audio pot: 15 % halfway, as in the circuits
    const double least = std::max (1.0, now.pot * 3e-5), w = track (g.volume); v.top = now.pot * (1 - w) + least; v.bottom = now.pot * w + least; v.toneR = now.pot * track (g.tone) + least;
    return v;
}
}

double guitarResponse (const GuitarSpec& g, double hz)
{
    using C = std::complex<double>; const auto v = valuesOf (g); const C s (0, 2 * 3.14159265358979 * hz);
    const C end = 1.0 / (s * v.cable + 1 / v.bottom + 1 / pickupLoad), path = v.top + end, y = s * v.Cp + v.Gp + 1.0 / path + 1.0 / (v.toneR + 1.0 / (s * v.toneC));
    return std::abs (v.ratio / (1.0 + (v.R2 + s * v.L2) * y) * end / path);
}
double ownResponse (const GuitarSpec& g, double hz)
{
    using C = std::complex<double>; const auto v = valuesOf (g); const C s (0, 2 * 3.14159265358979 * hz); return std::abs (1.0 / (1.0 + (v.R1 + s * v.L1) * (s * v.C1 + v.G1)));
}

// The strings' voltage is e = u + R1 i1 + L1 i1', where u is the recording and i1 = C1 u' + G1 u the current in the coil that made it.
// The other coil carries L2 i2' = ratio e - R2 i2 - va into Cp va' = i2 - ... Written like that it takes two derivatives of u.
// With x = L2 i2 - ratio L1 i1 - beta u and q = Cp va - share C1 u as the unknowns, none are left.
static constexpr double theta = 0.505;       // as in the circuits
void GuitarNetwork::set (const GuitarSpec& g, double rate) noexcept
{
    const auto v = valuesOf (g); const double share1 = v.ratio * v.L1 / v.L2, beta1 = v.ratio * (v.R1 - v.R2 * v.L1 / v.L2) * v.C1;
    if (h > 0)       // the same currents and voltages in the new unknowns
    {
        const double i2 = (s[0] + beta * u) / henries + share * (before * du + leak * u), va = (s[1] + share * before * u) / farads;
        s[0] = v.L2 * (i2 - share1 * (v.C1 * du + v.G1 * u)) - beta1 * u; s[1] = v.Cp * va - share1 * v.C1 * u;
    }
    h = 1 / rate; share = share1; beta = beta1; henries = v.L2; farads = v.Cp; before = v.C1; leak = v.G1;
    const double r = v.R2 / v.L2, gt = 1 / v.top, gn = 1 / v.toneR, cu = share * v.C1 / v.Cp;                // va = q / Cp + cu u
    a = {}; b = {};
    a[0] = { -r, -1 / v.Cp, 0, 0 };                                   b[0] = v.ratio + v.ratio * (v.R1 - v.R2 * v.L1 / v.L2) * v.G1 - r * beta - cu;
    a[1] = { 1 / v.L2, -(v.Gp + gt + gn) / v.Cp, gn, gt };            b[1] = beta / v.L2 + share * v.G1 - (v.Gp + gt + gn) * cu;
    a[2] = { 0, gn / v.Cp / v.toneC, -gn / v.toneC, 0 };              b[2] = gn * cu / v.toneC;
    a[3] = { 0, gt / v.Cp / v.cable, 0, -(gt + 1 / v.bottom) / v.cable }; b[3] = gt * cu / v.cable;
    cable = v.cable;
    // m = (1 - theta h a)^-1
    double w[4][8] = {}; for (size_t i = 0; i < 4; ++i) for (size_t j = 0; j < 4; ++j) { w[i][j] = (i == j ? 1 : 0) - theta * h * a[i][j]; w[i][j + 4] = i == j ? 1 : 0; }
    for (int c = 0; c < 4; ++c)
    {
        int p = c; for (int i = c + 1; i < 4; ++i) if (std::abs (w[i][c]) > std::abs (w[p][c])) p = i;
        if (p != c) for (int j = 0; j < 8; ++j) std::swap (w[p][j], w[c][j]);
        const double k = 1 / w[c][c]; for (int j = 0; j < 8; ++j) w[c][j] *= k;
        for (int i = 0; i < 4; ++i) if (i != c) { const double q = w[i][c]; for (int j = 0; j < 8; ++j) w[i][j] -= q * w[c][j]; }
    }
    for (size_t i = 0; i < 4; ++i) for (size_t j = 0; j < 4; ++j) m[i][j] = w[i][j + 4];
    for (size_t i = 0; i < 4; ++i) out[i] = m[i][3] * theta * h / v.cable;
    port = out[3]; f = slope (u, drawn);
}

GuitarNetwork::Four GuitarNetwork::slope (double x, double amps) const noexcept
{
    Four d; for (size_t i = 0; i < 4; ++i) d[i] = a[i][0] * s[0] + a[i][1] * s[1] + a[i][2] * s[2] + a[i][3] * s[3] + b[i] * x; d[3] -= amps / cable; return d;
}

double GuitarNetwork::open (double x) noexcept
{
    Four k; for (size_t i = 0; i < 4; ++i) { known[i] = s[i] + (1 - theta) * h * f[i]; k[i] = known[i] + theta * h * b[i] * x; }
    for (size_t i = 0; i < 4; ++i) next[i] = m[i][0] * k[0] + m[i][1] * k[1] + m[i][2] * k[2] + m[i][3] * k[3];
    du = (x - u) / h; u = x; return next[3];
}

void GuitarNetwork::close (double amps) noexcept
{
    drawn = amps; const double k = 1 / (theta * h); for (size_t i = 0; i < 4; ++i) { s[i] = next[i] - out[i] * amps; f[i] = (s[i] - known[i]) * k; }
    if (! std::isfinite (s[0] + s[1] + s[2] + s[3])) reset();
}

void GuitarNetwork::takeOver (const GuitarNetwork& o) noexcept { const double mine = h; const auto matrix = m; const auto o1 = out; const double p = port; *this = o; h = mine; m = matrix; out = o1; port = p; }

int drawnGuitar (const Schematic& s)
{
    const int coil = s.findPart ("LP"), wire = s.findPart ("RP"); if (coil < 0 || wire < 0 || s.parts[(size_t) coil].type != PartType::Inductor || s.parts[(size_t) wire].type != PartType::Resistor) return -1;
    for (size_t i = 0; i < s.parts.size(); ++i) if (s.parts[i].type == PartType::Pot && s.parts[i].get ("knob") == "Guitar") return (int) i;
    return -1;
}

Schematic plugIn (const Schematic& s)
{
    Schematic r = s; r.guitar = true; if (const int pot = drawnGuitar (s); pot >= 0) for (int i : { pot, s.findPart ("LP"), s.findPart ("RP") }) r.parts[(size_t) i].params["passed"] = "by"; return r;
}

} // namespace solder
