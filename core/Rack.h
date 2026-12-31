// Two of the same studio unit side by side, one per channel. For a compressor: its meter, and the link that makes left and
// right turn down together, so that the stereo picture doesn't move.
#pragma once
#include "SplitCircuit.h"
#include "Units.h"
#include <cmath>

namespace solder {

class StereoPair
{
public:
    /** The drawing with a current source across its control capacitor. It carries nothing until the link uses it. */
    static Schematic prepared (const Schematic& s)
    {
        Schematic r = s; const int c = s.control.empty() ? -1 : s.findPart (s.control); if (c < 0 || s.parts[(size_t) c].type != PartType::Capacitor) return r;
        int beyond = 0; for (auto& p : s.parts) for (size_t k = 0; k < partDef (p.type).pins.size(); ++k) beyond = std::max (beyond, p.pin ((int) k).x);        // last from left to right, so the nets keep their numbers
        Part v; v.type = PartType::VDC; v.name = "#link"; v.x = beyond + 40; v.y = 0; v.params = { { "value", "0" }, { "rs", "1e9" } }; r.parts.push_back (v);
        for (int k = 0; k < 2; ++k) for (auto at : { v.pin (k), s.parts[(size_t) c].pin (k) }) { Part n; n.type = PartType::Label; n.name = "NET"; n.x = at.x; n.y = at.y; n.params["value"] = k == 0 ? "#link+" : "#link-"; r.parts.push_back (n); }
        return r;
    }

    void prepare (const Schematic& s, SplitCircuit& a, SplitCircuit& b, double rate)
    {
        left = &a; right = &b; source = a.dcSource ("#link"); held = a.capacitor (s.control); if (source < 0 || held < 0) { left = right = nullptr; return; }
        double farads = 0; parseValue (s.parts[(size_t) s.findPart (s.control)].get ("value"), farads); siemens = std::min (1e-3, 0.25 * farads * rate);        // 1k between the two, or as much as can run a sample apart
        const int q = s.findPart (s.controlFet), f = s.findPart (s.controlFeed); std::string err;
        if (q >= 0 && f >= 0 && s.parts[(size_t) q].type == PartType::JFET) if (const auto* m = findModel (s.parts[(size_t) q].get ("model"), ModelKind::JFET)) { auto d = *m; applyTweaks (d, s.parts[(size_t) q].get ("tweak"), err); beta = d.get ("beta"); cutoff = d.get ("vto"); feed = 0; parseValue (s.parts[(size_t) f].get ("value"), feed); feed *= 0.49; const auto n = s.extractNets(); const auto& pins = partDef (PartType::JFET).pins; for (size_t k = 0; k < pins.size() && k < 3; ++k) { const char c = (char) std::toupper ((unsigned char) pins[k].name[0]); (c == 'G' ? gate : c == 'D' ? drain : tail) = n.pinNet[(size_t) q][k]; } }
        resting = lost();
    }

    /** Before each sample. */
    void link() noexcept
    {
        if (left == nullptr) return; const double amps = (right->capacitorVolts (held) - left->capacitorVolts (held)) * siemens; if (! (std::abs (amps) < 1)) return;
        left->setDcCurrent (source, amps); right->setDcCurrent (source, -amps);
    }
    void unlink() noexcept { if (left == nullptr) return; left->setDcCurrent (source, 0); right->setDcCurrent (source, 0); }

    /** Gain reduction now, in dB: 0 or more. */
    double reduction() noexcept { if (left == nullptr || feed <= 0) return 0; const double db = lost() - resting; return db > 0 && db < 100 ? db : 0; }

private:
    /** What the FET takes away: with the resistor in front of it, it's a voltage divider. In the 1176 the preamp behind it loads that
        resistor to about half, fitted to the level that comes out: right within 0.3 dB from 1 to 20 dB. */
    double lost() noexcept { const double over = left->probe (gate) - 0.5 * (left->probe (drain) + left->probe (tail)) - cutoff; return beta > 0 && over > 0 ? 20 * std::log10 (1 + feed * 2 * beta * over) : 0; }
    SplitCircuit *left = nullptr, *right = nullptr; int source = -1, held = -1, gate = 0, drain = 0, tail = 0; double siemens = 0, beta = 0, cutoff = 0, feed = 0, resting = 0;
};

} // namespace solder
