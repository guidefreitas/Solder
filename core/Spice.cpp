#include "Spice.h"
#include "Cone.h"
#include "Units.h"
#include <sstream>
#include <locale>
#include <cmath>
#include <set>
#include <algorithm>

namespace solder {

std::string exportSpice (const Schematic& s, const SpiceOptions& opt)
{
    const auto nets = s.extractNets();
    std::ostringstream o, sub; o.imbue (std::locale::classic()); sub.imbue (std::locale::classic());
    o.precision (12); sub.precision (12);
    std::set<std::string> done;
    int aux = 0;
    const double pi = 3.14159265358979323846;

    o << "* " << s.title << "\n* Exported by Solder. Device equations match the real-time engine.\n";
    auto nn = [&] (int i) { std::string r; for (char c : nets.netNames[(size_t) i]) r += (std::isalnum ((unsigned char) c) || c == '_') ? std::string (1, c) : (c == '+' ? "p" : (c == '-' ? "m" : "_")); return r; };
    auto fresh = [&] { return "x" + std::to_string (++aux); };
    auto ident = [] (const std::string& t) { std::string r; for (char c : t) r += (std::isalnum ((unsigned char) c)) ? c : '_'; return r; };
    auto ic = [&] (const std::string& key) -> std::string
    {
        if (opt.initialState == nullptr) return "";
        auto it = opt.initialState->find (key);
        if (it == opt.initialState->end()) return "";
        std::ostringstream q; q.imbue (std::locale::classic()); q.precision (12); q << " IC=" << it->second; return q.str();
    };
    auto R = [&] (const std::string& nm, const std::string& a, const std::string& b, double v) { o << "R" << ident (nm) << " " << a << " " << b << " " << std::max (v, 1e-3) << "\n"; };
    auto C = [&] (const std::string& key, const std::string& a, const std::string& b, double v) { if (v > 0) o << "C" << ident (key) << " " << a << " " << b << " " << v << ic (key) << "\n"; };
    auto L = [&] (const std::string& key, const std::string& a, const std::string& b, double v) { o << "L" << ident (key) << " " << a << " " << b << " " << v << ic (key) << "\n"; };

    for (size_t i = 0; i < s.parts.size(); ++i)
    {
        const Part& p = s.parts[i];
        if (p.type == PartType::Ground || p.type == PartType::Label) continue;
        std::vector<std::string> n; for (int k : nets.pinNet[i]) n.push_back (nn (k));
        auto val = [&] (const char* k) { double v = 0; parseValue (p.get (k), v); return v; };
        const std::string id = ident (p.name);
        auto model = [&] (ModelKind k) { DeviceModel m; if (auto* f = findModel (p.get ("model"), k)) m = *f; std::string e; applyTweaks (m, p.get ("tweak"), e); return m; };
        auto control = [&] (double def) { if (opt.controls) { auto it = opt.controls->find (p.name); if (it != opt.controls->end()) return it->second; } return def; };
        const std::string grid = "gg*pow(max(ln(1+exp(min(cg*V(G,K),600))),1e-30)/cg,xi)";

        switch (p.type)
        {
            case PartType::Resistor:  R (p.name, n[0], n[1], val ("value")); break;
            case PartType::Capacitor: { auto a = n[0]; if (val ("esr") > 0) { a = fresh(); R (p.name + "_esr", n[0], a, val ("esr")); } C (p.name, a, n[1], val ("value")); if (val ("leak") > 0) R (p.name + "_leak", n[0], n[1], val ("leak")); break; }
            case PartType::Inductor:  { auto a = fresh(); R (p.name + "_r", n[0], a, std::max (0.01, val ("r"))); L (p.name, a, n[1], val ("value")); break; }
            case PartType::Pot:
            {
                const double x = control (val ("set") / 10), r = val ("value"), mid = val ("mid") / 100, m = std::min (mid, 1 - mid), b = (1 - m) * (1 - m) / (m * m);
                const auto t = p.get ("taper");
                double w = x;
                if (t == "equalizer") w = equalizerTaper (x);
                else if (t != "linear" && std::abs (mid - 0.5) > 1e-3) w = t == "audio" ? (std::pow (b, x) - 1) / (b - 1) : 1 - (std::pow (b, 1 - x) - 1) / (b - 1);
                const double rm = std::max (1.0, r * 3e-5);
                R (p.name + "_a", n[0], n[1], r * (1 - w) + rm); R (p.name + "_b", n[1], n[2], r * w + rm);
                break;
            }
            case PartType::Switch: { const bool inv = p.get ("on") == "open"; const SwitchSetting sw (p); const double x = control (sw.value); R (p.name, n[0], n[1], (sw.closed (x) != inv) ? 0.05 : 1e9); break; }
            case PartType::Rotary:
            {
                const int last = (int) std::lround (val ("positions")) - 1, at = (int) std::lround (control (std::min (1.0, (std::round (val ("set")) - 1) / last)) * last);
                for (int k = 0; k <= last; ++k) R (p.name + "_" + std::to_string (k + 1), n[(size_t) k], n[6], k == at ? 0.05 : 1e9);
                break;
            }
            case PartType::VDC: { auto a = fresh(); o << "V" << id << " " << a << " " << n[1] << " DC " << val ("value") << "\n"; R (p.name + "_rs", n[0], a, val ("rs")); break; }
            case PartType::VAC: case PartType::PowerTransformer:
            {
                const auto* t = &p; if (p.type == PartType::VAC && ! p.get ("on").empty()) { const int k = s.findPart (p.get ("on")); if (k >= 0) t = &s.parts[(size_t) k]; }
                double rp = 0; const bool windings = (t->type == PartType::VAC || t->type == PartType::PowerTransformer) && parseValue (t->get ("rp"), rp) && rp > 0 && (t == &p || t->type == PartType::PowerTransformer || t->get ("on").empty());
                const std::string core = "prim_" + ident (t->name); const int halves = p.type == PartType::PowerTransformer ? 2 : 1;
                if (windings)
                {
                    if (t == &p) { const auto a = fresh(); o << "V" << id << " " << a << " 0 SIN(0 " << 120 * std::sqrt (2.0) << " " << val ("freq") << " 0 0 " << opt.mainsPhase * 360 << ")\n"; R (p.name + "_rp", a, core, rp); }
                    for (int k = 0; k < halves; ++k)       // the winding's voltage from the core, its current back into it
                    {
                        const auto a = fresh(), tag = id + "w" + std::to_string (k); const double ratio = val ("value") / 120;
                        o << "E" << tag << " " << a << " " << n[(size_t) k + 1] << " " << core << " 0 " << ratio << "\nR" << tag << " " << a << " " << a << "s " << std::max (val ("rs"), 1e-3) << "\nV" << tag << " " << a << "s " << n[(size_t) k] << " 0\nF" << tag << " " << core << " 0 V" << tag << " " << ratio << "\n";
                    }
                    break;
                }
                if (halves == 2)
                {
                    for (int k = 0; k < 2; ++k)
                    {
                        auto a = fresh(); const auto tag = id + (k ? "b" : "a");
                        o << "V" << tag << " " << a << " " << n[1] << " SIN(0 " << (k ? -1 : 1) * val ("value") * std::sqrt (2.0) << " " << val ("freq") << " 0 0 " << opt.mainsPhase * 360 << ")\n";
                        R (tag + "_rs", n[k ? 2 : 0], a, val ("rs"));
                    }
                    break;
                }
                auto a = fresh(); o << "V" << id << " " << a << " " << n[1] << " SIN(0 " << val ("value") * std::sqrt (2.0) << " " << val ("freq") << " 0 0 " << opt.mainsPhase * 360 << ")\n"; R (p.name + "_rs", n[0], a, val ("rs")); break; }
            case PartType::Input: { auto a = fresh(); o << "V" << id << " " << a << " 0 " << opt.inputSource << "\n"; R (p.name + "_rs", n[0], a, std::max (0.1, val ("rs"))); break; }
            case PartType::Output: break;
            case PartType::Triode:
            {
                const auto m = model (ModelKind::Triode); const double par = val ("par");
                if (m.get ("remote") > 0)
                {
                    sub << ".subckt T" << id << " P G K\n.param gg=" << m.get ("gg") * par << " cg=" << m.get ("cg") << " xi=" << m.get ("xi") << "\n"
                        << "BP P K I = " << m.get ("k") * par / m.get ("kg1") << "*pow(max(V(P,K),1u)," << m.get ("ep") << ")/(pow(max(" << m.get ("g0") << "-" << m.get ("g1") << "*V(G,K),0.15)," << m.get ("eg") << ")*(" << m.get ("s0") << "+exp(min(60,-" << m.get ("s1") << "*V(P,K)-" << m.get ("s2") << "*V(G,K))))) + 1e-9*V(P,K)\nBG G K I = " << grid << "\n.ends\n";
                    o << "X" << id << " " << n[0] << " " << n[1] << " " << n[2] << " T" << id << "\n"; C (p.name + ".cgk", n[1], n[2], m.get ("cgk") * par); C (p.name + ".cgp", n[1], n[0], m.get ("cgp") * par); break;
                }
                sub << ".subckt T" << id << " P G K\n.param mu=" << m.get ("mu") << " ex=" << m.get ("ex") << " kg1=" << m.get ("kg1") / par << " kp=" << m.get ("kp") << " kvb=" << m.get ("kvb") << " vct=" << m.get ("vct")
                    << " gg=" << m.get ("gg") * par << " cg=" << m.get ("cg") << " xi=" << m.get ("xi") << "\n"
                    << "BE E 0 V = V(P,K) > 0 ? V(P,K)/kp*ln(1+exp(min(kp*(1/mu+(V(G,K)+vct)/sqrt(kvb+V(P,K)*V(P,K))),600))) : 0\n"
                    << "BP P K I = 2*pow(max(V(E),1e-30),ex)/kg1 + 1e-9*V(P,K)\nBG G K I = " << grid << "\n.ends\n";
                o << "X" << id << " " << n[0] << " " << n[1] << " " << n[2] << " T" << id << "\n";
                C (p.name + ".cgk", n[1], n[2], m.get ("cgk") * par); C (p.name + ".cgp", n[1], n[0], m.get ("cgp") * par);
                break;
            }
            case PartType::Pentode:
            {
                const auto m = model (ModelKind::Pentode); const double par = val ("par");
                sub << ".subckt T" << id << " P G K S\n.param mu=" << m.get ("mu") << " ex=" << m.get ("ex") << " kg1=" << m.get ("kg1") / par << " kp=" << m.get ("kp") << " kvb=" << m.get ("kvb") << " lam=" << m.get ("lam") << " kg2=" << m.get ("kg2") / par << " ks=" << m.get ("ks")
                    << " gg=" << m.get ("gg") * par << " cg=" << m.get ("cg") << " xi=" << m.get ("xi") << "\n"
                    << "BE E 0 V = V(S,K) > 1m ? V(S,K)/kp*ln(1+exp(min(kp*(1/mu+V(G,K)/V(S,K)),600))) : 0\n"
                    << "BA A 0 V = atan(max(V(P,K),0)/kvb)\n"
                    << "BP P K I = 2*pow(max(V(E),1e-30),ex)/kg1*V(A)*(1+lam*max(V(P,K),0)) + 1e-9*V(P,K)\n"
                    << "BS S K I = 2*pow(max(V(E),1e-30),ex)/kg2*(1+ks*(1-V(A)*" << 2 / pi << ")) + 1e-9*V(S,K)\nBG G K I = " << grid << "\n.ends\n";
                o << "X" << id << " " << n[0] << " " << n[1] << " " << n[2] << " " << n[3] << " T" << id << "\n";
                C (p.name + ".cgk", n[1], n[2], m.get ("cgk") * par); C (p.name + ".cgp", n[1], n[0], m.get ("cgp") * par);
                break;
            }
            case PartType::Rectifier:
            {
                const auto m = model (ModelKind::Rectifier);
                for (int k = 0; k < 2; ++k) o << "B" << id << (k ? "b " : "a ") << n[(size_t) k] << " " << n[2] << " I = " << m.get ("perv") << "*pow(max(V(" << n[(size_t) k] << "," << n[2] << "),0),1.5) + 1e-9*V(" << n[(size_t) k] << "," << n[2] << ")\n";
                break;
            }
            case PartType::Diode: { const auto m = model (ModelKind::Diode); if (done.insert ("D" + id).second) sub << ".model D" << id << " D(IS=" << m.get ("is") << " N=" << m.get ("n") << ")\n"; o << "D" << id << " " << n[0] << " " << n[1] << " D" << id << "\n";
                if (const double bv = m.get ("bv"); bv > 0) { const auto x = fresh(); sub << ".model DZ" << id << " D(IS=1e-14 N=" << m.get ("nbv") << ")\n"; o << "V" << id << "z " << x << " " << n[0] << " " << bv - m.get ("nbv") * 0.02585 * std::log (5e-3 / 1e-14) << "\nD" << id << "z " << n[1] << " " << x << " DZ" << id << "\n"; }
                R (p.name + "_leak", n[0], n[1], 1e8); C (p.name + ".cj", n[0], n[1], m.get ("cj")); break; }
            case PartType::BJT:   { const auto m = model (ModelKind::BJT); sub << ".model Q" << id << (m.get ("pnp") > 0.5 ? " PNP" : " NPN") << "(IS=" << m.get ("is") << " BF=" << m.get ("bf") << " BR=" << m.get ("br") << ")\n"; o << "Q" << id << " " << n[0] << " " << n[1] << " " << n[2] << " Q" << id << "\n"; break; }
            case PartType::JFET:  { const auto m = model (ModelKind::JFET); if (m.get ("vto") > 0) { sub << ".model M" << id << " NMOS(LEVEL=1 KP=" << 2 * m.get ("beta") << " VTO=" << m.get ("vto") << " LAMBDA=" << m.get ("lambda") << ")\n"; o << "M" << id << " " << n[0] << " " << n[1] << " " << n[2] << " " << n[2] << " M" << id << " W=1u L=1u\n"; break; } sub << ".model J" << id << " NJF(BETA=" << m.get ("beta") << " VTO=" << m.get ("vto") << " LAMBDA=" << m.get ("lambda") << ")\n"; o << "J" << id << " " << n[0] << " " << n[1] << " " << n[2] << " J" << id << "\n"; break; }
            case PartType::OpAmp:
            {
                // Input pair into a compensation capacitor of 1 nF, held at the rails by a stiff clamp, then the output resistance
                const auto m = model (ModelKind::OpAmp); const auto x = fresh(), y = fresh(); const double gm = 2 * pi * m.get ("gbw") * 1e-9, im = m.get ("slew") * 1e-9, mid = (val ("vcc") + val ("vee")) / 2, sw = (val ("vcc") - val ("vee")) / 2 - m.get ("drop");
                o << "B" << id << " 0 " << x << " I = " << im << "*tanh(" << gm / im << "*V(" << n[0] << "," << n[1] << ")) - 1*max(V(" << x << ")-" << sw << ",0) + 1*max(-V(" << x << ")-" << sw << ",0)\n";
                C (p.name + ".comp", x, "0", 1e-9); R (p.name + "_gain", x, "0", m.get ("gain") / gm); o << "Bo" << id << " " << y << " 0 V = V(" << x << ") + " << mid << "\n"; R (p.name + "_ro", y, n[2], m.get ("rout")); break;
            }
            case PartType::VCA:
            {
                const double soft = 0.0065; auto plus = [] (const std::string& x) { return "(max(" + x + ",0)+ln(1+exp(-min(abs(" + x + "),60))))"; };       // ln(1+exp(x)) without the overflow
                auto num = [] (double v) { std::ostringstream q; q.imbue (std::locale::classic()); q.precision (12); q << v; return q.str(); }; const double span = val ("full") - val ("zero");
                o << "B" << id << " " << n[2] << " 0 I = " << val ("gain") / val ("rin") * soft << "*V(" << n[0] << "," << n[3] << ")*" << plus ("((V(" + n[1] + "," + n[3] + ")-" + num (val ("zero")) + ")/" + num (span * soft) + ")")
                  << " + 0.0025*(" << plus ("((V(" + n[2] + ")-" + num (val ("vcc") - val ("drop")) + ")/0.05)") << "-" << plus ("((" + num (val ("vee") + val ("drop")) + "-V(" + n[2] + "))/0.05)") << ")\n";
                R (p.name + "_in", n[0], n[3], val ("rin")); R (p.name + "_c", n[1], n[3], 1e7); R (p.name + "_o", n[2], n[3], 1e7); break;
            }
            case PartType::OutputTransformer: case PartType::Transformer: case PartType::UltralinearTransformer:
            {
                const bool pp = p.type == PartType::OutputTransformer;
                const std::string core = "core_" + id, vs = "Vm" + id;
                const double zp = val ("zp"), lp = val ("lp"), ll = val ("ll"), rp = val ("rp"), lam = std::sqrt (2 * val ("watts") * zp) / (2 * pi * val ("fsat"));
                int w = 0;
                auto winding = [&] (const std::string& a, const std::string& b, double turns, double r)
                {
                    const auto x = fresh(), z = fresh(), tag = id + "w" + std::to_string (++w);
                    R (tag, a, x, r); o << "Vs" << tag << " " << x << " " << z << " 0\nE" << tag << " " << z << " " << b << " " << core << " 0 " << turns << "\nF" << tag << " 0 " << core << " Vs" << tag << " " << turns << "\n";
                };
                auto leak = [&] (const std::string& a, double l, const char* key) { if (l <= 0) return a; const auto x = fresh(); L (p.name + key, a, x, l); R (p.name + key + "_d", a, x, 2 * pi * 40000 * l); return x; };
                if (p.type == PartType::UltralinearTransformer)
                {
                    const double inner = val ("tap") / 200, outer = 0.5 - inner;
                    winding (leak (n[0], ll / 2, ".l1"), n[1], outer, rp * outer); winding (n[1], n[2], inner, rp * inner); winding (n[2], n[3], inner, rp * inner); winding (n[3], leak (n[4], ll / 2, ".l2"), outer, rp * outer);
                    winding (n[6], n[5], std::sqrt (val ("zs") / zp), val ("rs")); C (p.name + ".cw", n[0], n[4], val ("cp"));
                }
                else if (pp) { winding (leak (n[0], ll / 2, ".l1"), n[1], 0.5, rp / 2); winding (n[1], leak (n[2], ll / 2, ".l2"), 0.5, rp / 2); winding (n[4], n[3], std::sqrt (val ("zs") / zp), val ("rs")); C (p.name + ".cw", n[0], n[2], val ("cp")); }
                else    { winding (leak (n[0], ll, ".l1"), n[1], 1.0, rp); winding (n[2], n[3], std::sqrt (val ("zs") / zp), val ("rs")); C (p.name + ".cw", n[0], n[1], val ("cp")); }
                const auto m = fresh();
                o << vs << " " << core << " " << m << " 0\n"; L (p.name + ".lm", m, "0", lp);
                o << "Bsat" << id << " " << core << " 0 I = " << 5 * lam / lp << "*pow(abs(" << lp / lam << "*i(" << vs << ")),7)*sgn(i(" << vs << "))\n";
                break;
            }
            case PartType::Speaker:
            {
                const auto a = fresh(), b = fresh(); const double re = val ("re"), le = val ("le"), w = 2 * pi * val ("fs");
                R (p.name + "_re", n[0], a, re); if (p.get ("coil") == "lossy" || val ("travel") > 0 || val ("watts") > 0 || val ("rough") > 0)
                {
                    const auto m = fresh(), q = fresh(); const LossyCoil k (le);
                    L (p.name + ".le", a, m, k.l0); L (p.name + ".le1", m, q, k.l1); R (p.name + "_e1", m, q, k.r1); L (p.name + ".le2", q, b, k.l2); R (p.name + "_e2", q, b, k.r2);
                    if (val ("travel") > 0 || val ("watts") > 0 || val ("rough") > 0) o << "* cone strain, coil heating and break-up are left out here: this is the speaker played quietly\n";
                }
                else { L (p.name + ".le", a, b, le); R (p.name + "_ed", a, b, 2 * pi * 6000 * le); }
                R (p.name + "_ms", b, n[1], re * val ("qms") / val ("qes")); L (p.name + ".ls", b, n[1], re / (w * val ("qes"))); C (p.name + ".cs", b, n[1], val ("qes") / (w * re));
                if (const double air = val ("air") * 0.01, vent = val ("vent") * 0.01, lb = air > 1e-4 ? re / (w * val ("qes")) / air : 0, cb = val ("qes") / (w * re) * vent; lb > 0)
                {
                    if (vent < 1e-4) L (p.name + ".lb", b, n[1], lb);
                    else { const auto m = fresh(); L (p.name + ".lb", b, m, lb); C (p.name + ".cb", m, n[1], cb); R (p.name + "_vent", m, n[1], val ("ventq") * std::sqrt (lb / cb)); }
                }
                break;
            }
            case PartType::SpringTank:
            {
                const auto a = fresh(), b = fresh();
                o << "* spring delay itself is not a SPICE element: only the transducer coils are exported\n";
                R (p.name + "_ri", n[0], a, val ("zin") * 0.12); L (p.name + ".li", a, n[1], val ("zin") * 0.99 / (2 * pi * 1000));
                R (p.name + "_ro", b, n[3], val ("zout") * 0.09); L (p.name + ".lo", b, n[2], val ("zout") * 0.995 / (2 * pi * 1000));
                break;
            }
            case PartType::BucketBrigade: o << "* the bucket-brigade delay itself is not a SPICE element: its output is silent here\n"; R (p.name + "_ro", n[2], n[3], val ("rout")); R (p.name + "_in", n[0], n[3], 1e7); R (p.name + "_ck", n[1], n[3], 1e8); break;
            case PartType::Tape: o << "* the tape itself is not a SPICE element: its playback heads are silent here\n"; R (p.name + "_rr", n[0], n[2], val ("rrec")); R (p.name + "_ck", n[1], n[2], 1e8); for (int k = 0; k < 4; ++k) R (p.name + "_h" + std::to_string (k + 1), n[(size_t) (3 + k)], n[2], val ("rplay")); break;
            case PartType::LightCell: o << "* the cell is shown in the dark: what its panel does to it is not a SPICE element\n"; R (p.name + "_rp", n[0], n[1], val ("rpanel")); C (p.name + ".cp", n[0], n[1], val ("cpanel")); R (p.name + "_ldr", n[2], n[3], val ("rdark")); break;
            case PartType::Optocoupler:
            {
                // A switch with hysteresis decides whether the gas is lit, a 50 us lag ionises it, and a 1 F capacitor holds the LDR's conductance
                const auto u = fresh(), a = fresh(), b = fresh(), g = "light_" + id, v = "V(" + n[0] + "," + n[1] + ")"; const double burn = val ("burn"), off = burn + 0.2, on = val ("strike"); auto was = [&] (const char* key, double def) { return opt.initialState && opt.initialState->count (p.name + key) ? opt.initialState->at (p.name + key) : def; };
                const double ion = was (".lit", 0), light = was (".light", 1 / val ("rdark"));
                sub << ".model N" << id << " SW(VT=" << (on + off) / 2 << " VH=" << (on - off) / 2 << " RON=1 ROFF=1e9)\n";
                o << "B" << id << "u " << u << " 0 V = abs(" << v << ")\nV" << id << " " << id << "_one 0 1\nS" << id << " " << id << "_one " << a << " " << u << " 0 N" << id << (ion > 0.5 ? " ON" : " OFF") << "\nR" << id << "s " << a << " 0 1e5\n"
                  << "B" << id << "i 0 " << b << " I = V(" << a << ")-V(" << b << ")\nC" << id << "i " << b << " 0 50u IC=" << ion << "\n"
                  << "B" << id << "l " << n[0] << " " << n[1] << " I = V(" << b << ")*max(abs(" << v << ")-" << burn << ",0)/" << val ("rlamp") << "*sgn(" << v << ")+1e-9*" << v << "\n"
                  << "B" << id << "g 0 " << g << " I = " << 1e3 * val ("rise") << "*(pow(" << 1 / val ("rdark") << "+pow(max(V(" << b << ")*max(abs(" << v << ")-" << burn << ",0)/" << val ("rlamp") << "*1e3,1e-9),0.7)/" << val ("rlit") << ",2)-V(" << g << ")*V(" << g << "))\nC" << id << "g " << g << " 0 1 IC=" << light << "\n"
                  << "B" << id << "r " << n[2] << " " << n[3] << " I = V(" << g << ")*V(" << n[2] << "," << n[3] << ")\n";
                break;
            }
            default: break;
        }
    }
    int outNet = -1;
    for (size_t i = 0; i < s.parts.size(); ++i) if (s.parts[i].type == PartType::Output && s.parts[i].get ("side") != "right") outNet = nets.pinNet[i][0];
    o << "\n" << sub.str() << "\n.options method=trap reltol=1e-5 abstol=1e-12 vntol=1e-7\n" << opt.analysis << (opt.initialState ? " uic" : "") << "\n";
    if (outNet >= 0) o << "* output: v(" << nn (outNet) << ")\n.save v(" << nn (outNet) << ")\n";
    o << ".end\n";
    return o.str();
}

} // namespace solder
