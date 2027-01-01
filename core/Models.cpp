#include "Models.h"
#include "Units.h"
#include <sstream>

namespace solder {

static DeviceModel triode (const char* n, const char* info, double mu, double ex, double kg1, double kp, double vct, double cgk, double cgp, double cpk, double kvb = 300)
{
    return { n, ModelKind::Triode, info, { {"mu",mu},{"ex",ex},{"kg1",kg1},{"kp",kp},{"kvb",kvb},{"vct",vct},
        {"gg",6.0e-4},{"cg",9.9},{"xi",1.31},{"cgk",cgk},{"cgp",cgp},{"cpk",cpk},{"pmax",1.0} } };
}
static DeviceModel pentode (const char* n, const char* info, double mu, double ex, double kg1, double kp, double kvb, double lam, double kg2, double cgk, double cgp, double pmax, double ks = 4.0)
{
    return { n, ModelKind::Pentode, info, { {"mu",mu},{"ex",ex},{"kg1",kg1},{"kp",kp},{"kvb",kvb},{"lam",lam},{"kg2",kg2},{"ks",ks},
        {"gg",5.0e-4},{"cg",8.0},{"xi",1.35},{"cgk",cgk},{"cgp",cgp},{"pmax",pmax} } };
}
static DeviceModel rect (const char* n, const char* info, double volts, double amps)
{
    return { n, ModelKind::Rectifier, info, { {"perv", amps / std::pow (volts, 1.5)} } };
}
static DeviceModel diode (const char* n, const char* info, double is, double nn, double cj)
{
    return { n, ModelKind::Diode, info, { {"is",is},{"n",nn},{"cj",cj} } };
}

const std::vector<DeviceModel>& modelLibrary()
{
    static const std::vector<DeviceModel> lib {
        // Triodes: fitted to published characteristics (tools/fit_*.py). 12AX7 and 12AU7 also to measured distortion (tools/fit_triodes.py)
        triode ("12AX7", "High-mu twin triode, mu 100 (ECC83)",          102.528, 1.694, 2235.0, 661.8, 0.719, 1.6e-12, 1.7e-12, 0.46e-12, 190.6),
        triode ("7025",  "Low-noise 12AX7, electrically identical",      102.528, 1.694, 2235.0, 661.8, 0.719, 1.6e-12, 1.7e-12, 0.46e-12, 190.6),
        triode ("12AT7", "Medium/high-mu twin triode, mu 60 (ECC81)",     59.39,  1.223,  519.2, 301.3, 0.0,  2.2e-12, 1.5e-12, 0.5e-12),
        triode ("12AY7", "Medium-mu, low gain drop-in, mu 44 (6072)",     43.80,  1.391, 1672.4, 224.9, 0.0,  1.3e-12, 1.3e-12, 0.6e-12),
        [] { auto m = triode ("12AU7", "Medium-mu twin triode, mu 20 (ECC82)", 22.109, 1.207, 983.3, 75.51, -0.2, 1.6e-12, 1.5e-12, 0.5e-12, 150); m.p["pmax"] = 2.75; return m; }(),
        triode ("5751",  "Lower-gain 12AX7 substitute, mu 70",            69.20,  1.064, 1333.2, 535.8, 0.0,  1.4e-12, 1.4e-12, 0.46e-12),
        triode ("6SL7",  "Octal high-mu twin triode, mu 70",              69.35,  1.380, 1823.7, 322.2, 0.0,  3.0e-12, 2.8e-12, 3.8e-12),
        triode ("6SN7",  "Octal medium-mu twin triode, mu 20",            20.92,  1.366, 1522.4, 141.2, 0.0,  2.4e-12, 4.0e-12, 0.7e-12),
        // Fitted to the plate curves and ratings on Ei's data sheet (tools/fit_12bh7.py)
        [] { auto m = triode ("12BH7", "Medium-mu driver, 3.5 W plate", 24.189, 1.323, 535.3, 73.6, 0.0, 3.2e-12, 2.6e-12, 0.5e-12); m.p["pmax"] = 3.5; return m; }(),
        // Remote cutoff, for limiters: another equation, see Dev::Remote in Circuit.cpp. Raffensperger's fit to the data sheet
        { "6386", ModelKind::Triode, "Remote-cutoff twin triode (GE 5-star, Fairchild 670)", { {"remote",1},{"k",3.981e-8},{"ep",2.383},{"g0",0.5},{"g1",0.1},{"eg",1.8},{"s0",0.5},{"s1",0.03922},{"s2",0.2},
            {"mu",17},{"kg1",1},{"gg",6.0e-4},{"cg",9.9},{"xi",1.31},{"cgk",2.0e-12},{"cgp",1.2e-12},{"cpk",1.1e-12},{"pmax",1.5} } },
        // Power tubes: plate curves, idle currents, power and distortion from their data sheets, alone and in push-pull (tools/fit_pentodes.py)
        pentode ("6V6GT", "Beam power tube, 12 W plate (small Fenders)",   12.196, 1.244, 1374.3, 44.48, 7.19, 7.29e-4, 10299, 9.0e-12, 0.7e-12, 14.0, 15.08),
        pentode ("6L6GC", "Beam power tube, 30 W plate (big Fenders)",     10.402, 1.285, 1138.9, 32.83, 8.12, 5.06e-4, 14781, 10.0e-12, 0.6e-12, 30.0, 14.79),
        pentode ("5881",  "Rugged 6L6, 23 W plate (tweed Fenders)",        10.402, 1.285, 1138.9, 32.83, 8.12, 5.06e-4, 14781, 10.8e-12, 0.4e-12, 23.0, 14.79),
        pentode ("EL84",  "Power pentode, 12 W plate (6BQ5)",              23.546, 1.231, 424.9, 105.78, 7.91, 9.32e-4, 2094, 10.8e-12, 0.5e-12, 12.0, 5.51),
        pentode ("EL34",  "Power pentode, 25 W plate (6CA7)",              10.541, 1.477, 1388.0, 66.41, 18.95, 7.40e-4, 5860, 15.2e-12, 1.1e-12, 25.0, 3.12),
        pentode ("6550",  "Beam power tube, 42 W plate (US Marshalls)",    9.441, 1.283, 607.4, 35.05, 15.58, 1.16e-4, 7441, 15.0e-12, 0.8e-12, 42.0, 12.82),
        pentode ("KT88",  "Beam power tube, 42 W plate (Koren fit)",       8.8,   1.35,   730.0,  32.0,  16, 0.0,     21000, 14.0e-12, 0.85e-12, 42.0),
        pentode ("KT66",  "Beam tetrode, 25 W plate (first Marshalls)",    8.794, 1.326, 1411.1, 38.47, 9.96, 4.16e-4, 15733, 14.5e-12, 1.1e-12, 25.0, 9.29),
        // Small-signal pentode: fitted to its datasheet's resistance-coupled tables (tools/fit_ef86.py)
        pentode ("EF86",  "Low-noise preamp pentode (6267)",             38.805, 1.110, 1615.5, 220.82, 10, 1.97e-5,  6255,  3.8e-12, 0.05e-12, 1.0),
        // Rectifiers: from rated tube voltage drop
        rect ("GZ34",  "Indirectly heated, 17 V drop at 225 mA (5AR4)", 17, 0.225),
        rect ("5U4GB", "Directly heated, 44 V drop at 225 mA",          44, 0.225),
        rect ("5Y3GT", "Directly heated, 60 V drop at 125 mA",          60, 0.125),
        rect ("5V4G",  "Indirectly heated, 25 V drop at 175 mA",        25, 0.175),
        rect ("EZ80",  "Indirectly heated, 25 V drop at 90 mA (6V4)",   25, 0.090),
        rect ("EZ81",  "Indirectly heated, 20 V drop at 150 mA (6CA4)",  20, 0.150),
        rect ("Silicon", "Solid-state plug-in, about 1 V drop",          1, 1.0),
        // Semiconductors
        diode ("1N4007", "Rectifier diode, 1000 V",       7.0e-9,  1.80, 0),
        diode ("1N4148", "Silicon signal diode",          4.35e-9, 1.906, 0),
        diode ("1N34A",  "Germanium signal diode",        2.0e-7,  1.30, 0),
        diode ("BAT42",  "Small Schottky diode",          5.0e-8,  1.03, 0),
        diode ("LED Red", "Red LED",                      9.3e-20, 1.70, 0),
        // Zeners: voltage from the data sheet at 5 mA
        { "RD3.0E",  ModelKind::Diode, "Zener, 3.0 V", { {"is",1.0e-14},{"n",1.0},{"cj",0},{"bv",3.0},{"nbv",2.0} } },
        { "RD5.6E",  ModelKind::Diode, "Zener, 5.6 V", { {"is",1.0e-14},{"n",1.0},{"cj",0},{"bv",5.6},{"nbv",1.0} } },
        { "2N3904",  ModelKind::BJT, "NPN silicon, medium gain", { {"is",6.73e-15},{"bf",300},{"br",0.74},{"n",1.0},{"pnp",0} } },
        { "2N5088",  ModelKind::BJT, "NPN silicon, high gain",   { {"is",5.91e-15},{"bf",700},{"br",1.27},{"n",1.0},{"pnp",0} } },
        { "2SC1815", ModelKind::BJT, "NPN silicon, Japanese pedals",{ {"is",2.0e-14},{"bf",400},{"br",3.4},{"n",1.0},{"pnp",0} } },
        { "BC108C",  ModelKind::BJT, "NPN silicon, later Fuzz Faces",{ {"is",1.8e-14},{"bf",500},{"br",4.0},{"n",1.0},{"pnp",0} } },
        { "2N3906",  ModelKind::BJT, "PNP silicon",              { {"is",1.41e-15},{"bf",180},{"br",4.98},{"n",1.0},{"pnp",1} } },
        { "2SA1015", ModelKind::BJT, "PNP silicon, partner of the 2SC1815",{ {"is",1.0e-14},{"bf",280},{"br",4.0},{"n",1.0},{"pnp",1} } },
        { "AC128",   ModelKind::BJT, "PNP germanium",            { {"is",1.0e-6}, {"bf",85}, {"br",5.0}, {"n",1.0},{"pnp",1} } },
        { "OC44",    ModelKind::BJT, "PNP germanium, Rangemaster", { {"is",5.0e-7}, {"bf",100},{"br",5.0}, {"n",1.0},{"pnp",1} } },
        { "J201",    ModelKind::JFET, "N-channel, Vp -0.8 V",    { {"beta",1.0e-3},{"vto",-0.8},{"lambda",0.02} } },
        { "2N5458",  ModelKind::JFET, "N-channel, Vp -3.4 V",    { {"beta",5.2e-4},{"vto",-3.4},{"lambda",0.01} } },
        { "2N5457",  ModelKind::JFET, "N-channel, Vp -1.8 V",    { {"beta",1.1e-3},{"vto",-1.8},{"lambda",0.01} } },
        { "2SK184",  ModelKind::JFET, "N-channel, Vp -0.6 V, low noise", { {"beta",1.1e-2},{"vto",-0.6},{"lambda",0.006} } },
        { "J113",    ModelKind::JFET, "N-channel, Vp -1.5 V",    { {"beta",9.0e-3},{"vto",-1.5},{"lambda",0.02} } },
        // A MOSFET is the same square law with a positive cutoff. Data sheet: 4.9 S at 4.8 A, turn-on 2 to 4 V
        { "IRF840",  ModelKind::JFET, "Power MOSFET, N-channel, turns on at 3 V", { {"beta",1.25},{"vto",3.0},{"lambda",0.002} } },
        // Op-amps: open-loop gain, gain-bandwidth, slew rate (V/s), how close the output gets to the rails. Datasheet typicals.
        { "TL072",   ModelKind::OpAmp, "JFET input, fast and clean",               { {"gain",2.0e5},{"gbw",3.0e6},{"slew",13.0e6},{"drop",1.5},{"rout",100} } },
        { "4558",    ModelKind::OpAmp, "Dual bipolar, the overdrive classic",      { {"gain",1.0e5},{"gbw",3.0e6},{"slew",1.7e6},{"drop",1.2},{"rout",75} } },
        { "LM308",   ModelKind::OpAmp, "Slow precision type, with 30 pF (RAT)",    { {"gain",3.0e5},{"gbw",1.0e6},{"slew",0.3e6},{"drop",1.0},{"rout",200} } },
        { "OP07",    ModelKind::OpAmp, "Slow precision type (later RATs)",         { {"gain",4.0e5},{"gbw",0.6e6},{"slew",0.3e6},{"drop",1.5},{"rout",60} } },
        { "BA15218", ModelKind::OpAmp, "Dual bipolar, low noise (Roland)",         { {"gain",3.0e5},{"gbw",10.0e6},{"slew",3.0e6},{"drop",1.2},{"rout",50} } },
        { "Power amp", ModelKind::OpAmp, "A whole transistor power amp",          { {"gain",1.0e5},{"gbw",5.0e6},{"slew",15.0e6},{"drop",4.0},{"rout",0.15} } },
        { "LM741",   ModelKind::OpAmp, "General purpose, slow",                    { {"gain",2.0e5},{"gbw",1.0e6},{"slew",0.5e6},{"drop",1.2},{"rout",75} } },
        { "LM358",   ModelKind::OpAmp, "Single-supply type, slow (M5223)",         { {"gain",1.0e5},{"gbw",1.0e6},{"slew",0.5e6},{"drop",1.5},{"rout",100} } },
        { "LM386",   ModelKind::OpAmp, "Small power amplifier; add its internal feedback", { {"gain",1.0e4},{"gbw",6.0e6},{"slew",2.0e6},{"drop",0.9},{"rout",1} } },
    };
    return lib;
}

const DeviceModel* findModel (const std::string& name, ModelKind kind)
{
    auto norm = [] (const std::string& s) { std::string r; for (char c : s) if (c != ' ' && c != '-') r += (char) std::toupper ((unsigned char) c); return r; };
    std::string n = norm (name);
    if (n == "ECC83") n = "12AX7"; else if (n == "ECC81") n = "12AT7"; else if (n == "ECC82") n = "12AU7";
    else if (n == "5AR4") n = "GZ34"; else if (n == "6V6" || n == "6AQ5") n = "6V6GT"; else if (n == "6L6") n = "6L6GC"; else if (n == "6BQ5") n = "EL84"; else if (n == "6CA7") n = "EL34"; else if (n == "6267") n = "EF86"; else if (n == "6V4") n = "EZ80"; else if (n == "6CA4") n = "EZ81";
    else if (n == "1N914" || n == "MA150" || n == "1SS133") n = "1N4148"; else if (n == "RC4558" || n == "JRC4558") n = "4558"; else if (n == "M5218") n = "4558"; else if (n == "M5223") n = "LM358"; else if (n == "TL071" || n == "TL074") n = "TL072";
    else if (n == "5Y3") n = "5Y3GT"; else if (n == "5U4") n = "5U4GB";
    for (auto& m : modelLibrary())
        if (m.kind == kind && norm (m.name) == n) return &m;
    return nullptr;
}

std::vector<std::string> modelNames (ModelKind kind)
{
    std::vector<std::string> r;
    for (auto& m : modelLibrary()) if (m.kind == kind) r.push_back (m.name);
    return r;
}

bool applyTweaks (DeviceModel& m, const std::string& tweaks, std::string& err)
{
    std::istringstream ss (tweaks);
    std::string tok;
    while (ss >> tok)
    {
        const auto eq = tok.find ('=');
        double v = 0;
        if (eq == std::string::npos || ! parseValue (tok.substr (eq + 1), v)) { err = "Can't read tweak \"" + tok + "\" (write it like mu=95)"; return false; }
        const auto key = tok.substr (0, eq);
        if (m.p.find (key) == m.p.end())
        {
            err = "\"" + key + "\" isn't a parameter of " + m.name + ". Available:";
            for (auto& kv : m.p) err += " " + kv.first;
            return false;
        }
        m.p[key] = v;
    }
    return true;
}

} // namespace solder
