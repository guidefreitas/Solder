// What a loudspeaker does to the amp that a fixed impedance can't: the cone strains at the end of its travel, and the coil warms up.
//
// The speaker's impedance at low level is an ordinary part of the circuit. This adds the difference when it's played loud, as two
// sources that follow the circuit one sample behind, extrapolated. The cone and the coil's temperature move slowly next to a
// sample, so that is accurate, and it costs the solver nothing.
//
//   coil     u = (Re + dRe) i + Zcoil i + B e        B = Bl(x) / Bl(0), e = Bl(0) x cone speed
//   cone     Zmotion e = B i - S                     S = the current that stands for the suspension's extra stiffness
//
// The cabinet simulation after the amp is linear and expects volts. So it gets the voltage that would move the cone of a linear
// speaker the way this one moves: that carries the strain and the heat into the sound.
#pragma once
#include <algorithm>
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

struct Cone
{
    std::string part;
    LossyCoil coil;
    double re = 6.4, ls = 0, bl = 10;                  // bl: volts per m/s at the terminals, for all speakers together
    double travel = 0, kelvinPerWatt = 0;              // m, 0: any; 0: stays cold
    int coilState = 0, springState = 0, plus = 0, minus = 0, side = 0;       // side: 1 the output probe is on this speaker, 2 the right one is

    struct Memory { double kelvin = 0, lost = 0, lost0 = 0, held = 0, held0 = 0, i1 = 0, i2 = 0, x = 0, h = 0; } now;

    /** Volts lost in the coil (0) or amps that don't move the cone (1), expected at the next sample. */
    double next (int which) const noexcept { return which == 0 ? 2 * now.lost - now.lost0 : 2 * now.held - now.held0; }

    void resume (const Memory& m, double h) noexcept { now = m; const double r = m.h > 0 ? h / m.h : 0; now.lost0 = m.lost - r * (m.lost - m.lost0); now.held0 = m.held - r * (m.held - m.held0); }      // from another rate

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
        const double rise = coil.l0 * (held - m.held) / h; m.held0 = m.held; m.held = held;
        auto branch = [h, held] (double& il, double l, double r) { const double k = r * h / l; il = (il + k * held) / (1 + k); return r * (held - il); };
        return -(re * held + rise + branch (m.i1, coil.l1, coil.r1) + branch (m.i2, coil.l2, coil.r2)) - m.lost;
    }
};

} // namespace solder
