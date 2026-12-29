// What a loudspeaker does that a fixed impedance and a fixed sound can't: the cone strains at the end of its travel, the coil warms up,
// and pushed hard the cone breaks up roughly in the mids and highs.
//
// The speaker's impedance at low level is an ordinary part of the circuit. This adds the difference when it's played loud, as two
// sources that follow the circuit one sample behind, extrapolated. The cone and the coil's temperature move slowly next to a
// sample, so that is accurate, and it costs the solver nothing.
//
//   coil     u = (Re + dRe) i + Zcoil i + B e        B = Bl(x) / Bl(0), e = Bl(0) x cone speed
//   cone     Zmotion e = B i - S                     S = the current that stands for the suspension's extra stiffness
//
// The cabinet simulation after the amp is linear and expects volts. So it gets the voltage that would move the cone of a linear
// speaker the way this one moves: that carries the strain, the heat and the break-up into the sound. The break-up stays out of the amp:
// the cone's bending hardly reaches the coil.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <string>

namespace solder {

/** A voice coil around an iron pole: eddy currents make its impedance rise as f^0.7 instead of f. Within 16 % of that law from 150 Hz to 24 kHz, 7 % on average. `le` is the inductance at 1 kHz. */
struct LossyCoil
{
    double l0 = 0, l1 = 0, r1 = 0, l2 = 0, r2 = 0;
    LossyCoil() = default;
    explicit LossyCoil (double le) : l0 (0.3578 * le), l1 (1.5086 * le), r1 (0.37196 * w * le), l2 (0.52648 * le), r2 (2.87365 * w * le) {}
private:
    static constexpr double w = 6283.185307179586;
};

/** Above a few hundred hertz a cone bends in resonances of its own. Bent far, it stiffens, and more one way than the other, so the resonances rub against each other: harmonics, and highs that roughen under a loud low note.
    The bends q share the coil's push u, less the push back N(S) of their sum S:  q'' = w^2 (c (u - N(S)) - q) - (w / Q) q',  N = a S^2 + b S^3.
    So N is all that separates this cone from one that doesn't mind, and taking it off the push gives its sound through a linear speaker.
    The figures were fitted to the 2nd and 3rd harmonics that M. Zollner measured on a Celestion Vintage 30 and a Blue at 10 V, 50 Hz to 5 kHz (Physics of the Electric Guitar, fig. 11.67), within 5 dB rms
    up to 3 kHz. The two are nearly alike. The half-frequency tones he found in some speakers don't come out of it, and with 10 V at 4 kHz and up it stays cleaner than his. */
struct Breakup
{
    struct Mode { double hz, share, q; };
    static constexpr std::array<Mode, 9> modes { { { 305, 0.0275, 24.3 }, { 1053, 0.0401, 8.6 }, { 1113, 0.0056, 3.5 }, { 1215, 0.0283, 19.8 }, { 1737, 0.2638, 8.5 }, { 2082, 0.1382, 13.1 }, { 2797, 0.3549, 13.1 }, { 2525, 0.1242, 10.1 }, { 3466, 0.0174, 2.9 } } };
    static constexpr double a = 0.0172, b = 0.01858, reference = 754;       // m/s^2 of push on the moving mass where u = 1: a Vintage 30 at 10 V
    struct Memory { std::array<double, modes.size()> q {}, step {}; double low1 = 0, low2 = 0; };

    double push = 0, pitch = 1;                                             // u per ampere, 0: never breaks up; frequencies against those above

    /** Coil current now. Returns the amps that the cone takes back. */
    double advance (Memory& m, double amps, double h) noexcept
    {
        if (h > 1.0 / 20000) { m = {}; last = 0; return 0; }                 // the long steps of a warm-up can't follow the bends, and would leave them ringing
        if (h != last) { if (last > 0) m = {}; last = h; const double pi = 3.141592653589793; for (size_t j = 0; j < modes.size(); ++j) { const double w = 2 * std::sin (std::min (1.2, pi * modes[j].hz * pitch * h)); spring[j] = w * w; drag[j] = w / modes[j].q; } low = 1 - std::exp (-2 * pi * 200 * h); }
        double s = 0; for (double x : m.q) s += x; s = std::clamp (s, -12.0, 12.0);
        const double u = push * amps, n = a * s * s + b * s * s * s;
        for (size_t j = 0; j < modes.size(); ++j) { m.step[j] += spring[j] * (modes[j].share * (u - n) - m.q[j]) - drag[j] * m.step[j]; m.q[j] += m.step[j]; }
        // Forces within the cone don't move it as a whole, so nothing low comes of them
        m.low1 += low * (n - m.low1); const double high = n - m.low1; m.low2 += low * (high - m.low2); return (high - m.low2) / push;
    }
private:
    double last = 0, low = 0; std::array<double, modes.size()> spring {}, drag {};
};

struct Cone
{
    std::string part;
    LossyCoil coil;
    Breakup breakup;
    double re = 6.4, ls = 0, bl = 10;                  // bl: volts per m/s at the terminals, for all speakers together
    double travel = 0, kelvinPerWatt = 0;              // m, 0: any; 0: stays cold
    int coilState = 0, springState = 0, plus = 0, minus = 0, side = 0;       // side: 1 the output probe is on this speaker, 2 the right one is

    struct Memory { double kelvin = 0, lost = 0, lost0 = 0, held = 0, held0 = 0, i1 = 0, i2 = 0, x = 0, h = 0, all = 0; Breakup::Memory bends; } now;

    /** Volts lost in the coil (0) or amps that don't move the cone (1), expected at the next sample. */
    double next (int which) const noexcept { return which == 0 ? 2 * now.lost - now.lost0 : 2 * now.held - now.held0; }

    void resume (const Memory& m, double h) noexcept { now = m; const double r = m.h > 0 ? h / m.h : 0; now.lost0 = m.lost - r * (m.lost - m.lost0); now.held0 = m.held - r * (m.held - m.held0); for (auto& x : now.bends.step) x *= r; }      // from another rate

    /** After a sample: coil current, current through the motional inductance, motional voltage. Returns what to add to the terminal voltage for a linear speaker. */
    double advance (double i, double iSpring, double e, double h) noexcept
    {
        auto& m = now; double weak = 0, strain = 0; m.h = h;
        m.x = iSpring * ls / bl;
        if (travel > 0)
        {
            // At `travel` the magnet's pull is down to 82 % and the suspension's give to 75 %, the usual limits for a speaker's linear range
            const double q = std::min (m.x * m.x / (travel * travel), 25.0);
            weak = 1 - 1 / (1 + 0.2195 * q); strain = iSpring * q / 3;
        }
        if (kelvinPerWatt > 0) { const double watts = re * (1 + 0.0039 * m.kelvin) * i * i; m.kelvin += h / 6.0 * (std::min (watts * kelvinPerWatt, 400.0) - m.kelvin); }     // the coil follows in about six seconds. The magnet, which takes half an hour, is left out
        const double hot = 0.0039 * m.kelvin * re * i, held = weak * i + strain;
        m.lost0 = m.lost; m.lost = hot - weak * e;
        m.held0 = m.held; m.held = held;
        const double all = held + (breakup.push > 0 ? breakup.advance (m.bends, i - held, h) : 0), rise = coil.l0 * (all - m.all) / h; m.all = all;
        auto branch = [h, all] (double& il, double l, double r) { const double k = r * h / l; il = (il + k * all) / (1 + k); return r * (all - il); };
        return -(re * all + rise + branch (m.i1, coil.l1, coil.r1) + branch (m.i2, coil.l2, coil.r2)) - m.lost;
    }
};

} // namespace solder
