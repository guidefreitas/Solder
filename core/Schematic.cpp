#include "Schematic.h"
#include "Units.h"
#include <sstream>
#include <locale>
#include <algorithm>
#include <cmath>
#include <functional>
#include <set>

namespace solder {

using K = ParamDef;

static std::vector<PartDef> buildDefs()
{
    std::vector<PartDef> d;
    auto num = [] (const char* k, const char* l, const char* u, const char* def) { return ParamDef { K::Number, k, l, u, def, {}, ModelKind::Triode }; };
    auto txt = [] (const char* k, const char* l, const char* def) { return ParamDef { K::Text, k, l, "", def, {}, ModelKind::Triode }; };
    auto cho = [] (const char* k, const char* l, const char* def, std::vector<std::string> c) { return ParamDef { K::Choice, k, l, "", def, std::move (c), ModelKind::Triode }; };
    auto mod = [] (const char* def, ModelKind mk) { return ParamDef { K::Model, "model", "Model", "", def, {}, mk }; };
    const auto tweak = txt ("tweak", "Model tweaks", "");

    d.push_back ({ PartType::Resistor, "R", "Resistor", "R", "Passive", "Fixed resistor.", { {"1",-2,0},{"2",2,0} }, { num ("value","Resistance","ohm","100k") }, -2,-1,2,1 });
    d.push_back ({ PartType::Capacitor, "C", "Capacitor", "C", "Passive", "Capacitor with optional series resistance (ESR) and DC leakage.", { {"1",-2,0},{"2",2,0} }, { num ("value","Capacitance","F","0.022u"), num ("esr","ESR","ohm","0"), num ("leak","Leakage (0 = none)","ohm","0") }, -2,-1,2,1 });
    d.push_back ({ PartType::Inductor, "L", "Inductor", "L", "Passive", "Inductor or choke with winding resistance.", { {"1",-2,0},{"2",2,0} }, { num ("value","Inductance","H","4"), num ("r","Winding resistance","ohm","100") }, -2,-1,2,1 });
    d.push_back ({ PartType::Pot, "POT", "Potentiometer", "P", "Controls", "Appears as a knob on the amp panel when it has a knob name. Pin 3 is the clockwise (10) end.",
                   { {"3",-2,0},{"w",0,2},{"1",2,0} }, { num ("value","Resistance","ohm","1M"), cho ("taper","Taper","audio",{"linear","audio","reverse audio","equalizer"}),
                     num ("mid","Resistance at half turn","%","15"), txt ("knob","Knob name",""), num ("order","Panel position","","0"), num ("set","Setting (0-10)","","5") }, -2,-1,2,2 });
    d.push_back ({ PartType::Switch, "SW", "Switch", "S", "Controls", "On/off switch. Appears on the amp panel when it has a name. For a rotary switch, give several of these the same panel name and more than two positions; each one is on from its own position upwards.",
                   { {"1",-2,0},{"2",2,0} }, { txt ("knob","Panel name",""), num ("order","Panel position","","0"), cho ("set","Default","open",{"open","closed"}), cho ("on","Panel 'on' means","closed",{"closed","open"}), num ("steps","Positions (2 = on/off)","","2"), num ("from","On from position","","2"), txt ("at","Or only in these positions (such as 1 3 4)",""), num ("pos","Rotary setting","","1"), txt ("names","Names of the positions (a|b|c)","") }, -2,-1,2,1 });
    d.push_back ({ PartType::VDC, "VDC", "DC supply", "V", "Sources", "Ideal DC voltage with internal resistance.", { {"+",0,-2},{"-",0,2} }, { num ("value","Voltage","V","300"), num ("rs","Internal resistance","ohm","0.1"), cho ("mains","When the Variac turns","steady",{"steady","follows"}) }, -1,-2,1,2 });
    d.push_back ({ PartType::VAC, "VAC", "AC supply", "V", "Sources", "Sine source (RMS volts), such as a transformer winding. At 50 or 60 Hz it is on the power line and follows the amp page's line frequency. With a primary resistance, or on another supply's transformer, every winding of that transformer drops when one of them is loaded.", { {"+",0,-2},{"-",0,2} }, { num ("value","Voltage (RMS)","V","6.3"), num ("freq","Frequency","Hz","60"), num ("rs","Internal resistance","ohm","1"), num ("rp","Primary resistance (120 V side)","ohm","0"), txt ("on","Winding on the transformer of","") }, -1,-2,1,2 });
    d.push_back ({ PartType::Input, "IN", "Guitar input", "J", "Input / output", "Where the instrument signal enters.", { {"tip",2,0} }, { num ("rs","Source resistance","ohm","1k") }, -2,-1,2,1 });
    d.push_back ({ PartType::Output, "OUT", "Output probe", "OUT", "Input / output", "The voltage here (to ground) feeds the cabinet. 'Full scale' sets which peak voltage equals 0 dBFS, and 'Level' turns the sound up or down after that. An amp with two power amps has a second probe set to 'right': the first then feeds the left speakers.", { {"in",-2,0} }, { num ("fs","Full scale (peak)","V","25"), num ("level","Level","dB","0"), cho ("side","Speaker","main",{"main","right"}) }, -2,-1,2,1 });
    d.push_back ({ PartType::Triode, "TRIODE", "Triode", "V", "Tubes", "One triode section.", { {"plate",0,-3},{"grid",-3,0},{"cathode",0,3} }, { mod ("12AX7", ModelKind::Triode), num ("par","Sections in parallel","","1"), tweak }, -2,-2,2,2 });
    d.push_back ({ PartType::Pentode, "PENTODE", "Pentode / beam tube", "V", "Tubes", "Power tube with screen grid.", { {"plate",0,-3},{"grid",-3,0},{"cathode",0,3},{"screen",3,0} }, { mod ("6V6GT", ModelKind::Pentode), num ("par","Tubes in parallel","","1"), tweak }, -2,-2,2,2 });
    d.push_back ({ PartType::Rectifier, "RECT", "Rectifier tube", "V", "Tubes", "Full-wave vacuum rectifier.", { {"plate A",-1,-3},{"plate B",1,-3},{"cathode",0,3} }, { mod ("GZ34", ModelKind::Rectifier), tweak }, -2,-2,2,2 });
    d.push_back ({ PartType::Diode, "D", "Diode", "D", "Semiconductors", "Current flows from anode to cathode. A zener also lets it back through above its voltage.", { {"anode",-2,0},{"cathode",2,0} }, { mod ("1N4007", ModelKind::Diode), tweak }, -2,-1,2,1 });
    d.push_back ({ PartType::BJT, "BJT", "Transistor (BJT)", "Q", "Semiconductors", "Bipolar transistor (Ebers-Moll).", { {"collector",0,-2},{"base",-2,0},{"emitter",0,2} }, { mod ("2N3904", ModelKind::BJT), tweak }, -1,-1,1,1 });
    d.push_back ({ PartType::JFET, "JFET", "JFET or MOSFET", "Q", "Semiconductors", "N-channel JFET, or a MOSFET if the model is one.", { {"drain",0,-2},{"gate",-2,0},{"source",0,2} }, { mod ("J201", ModelKind::JFET), tweak }, -1,-1,1,1 });
    d.push_back ({ PartType::OpAmp, "OPAMP", "Op-amp", "U", "Semiconductors", "Op-amp with limited bandwidth, slew rate and output swing. Its supply pins aren't drawn: set the rails here. One that never comes near its limits, in a filter or a follower, can do without them, which is quicker to simulate.", { {"+",-3,-1},{"-",-3,1},{"out",3,0} }, { mod ("TL072", ModelKind::OpAmp), num ("vcc","Positive rail","V","9"), num ("vee","Negative rail","V","0"), cho ("mains","When the Variac turns","steady",{"steady","follows"}), num ("sag","Supply resistance per rail (0 = no sag)","ohm","0"), num ("cap","Filter capacitor per rail","F","4700u"), cho ("limits","Speed and output limits","simulated",{"simulated","never reached"}), tweak }, -2,-2,2,2 });
    d.push_back ({ PartType::OutputTransformer, "OT", "Push-pull output transformer", "T", "Transformers", "Centre-tapped primary, with core saturation, leakage, winding resistance and capacitance.",
                   { {"P1",-2,-3},{"B+",-2,0},{"P2",-2,3},{"S1",2,-2},{"S2",2,2} },
                   { num ("zp","Primary impedance (plate-plate)","ohm","7k"), num ("zs","Secondary impedance","ohm","8"), num ("lp","Primary inductance","H","8"), num ("ll","Leakage inductance","H","20m"),
                     num ("rp","Primary resistance (total)","ohm","300"), num ("rs","Secondary resistance","ohm","0.6"), num ("cp","Winding capacitance","F","400p"), num ("watts","Rated power","W","15"), num ("fsat","Rated power down to","Hz","70") }, -2,-3,2,3 });
    d.push_back ({ PartType::Transformer, "XFMR", "Transformer (single-ended)", "T", "Transformers", "Two-winding transformer: single-ended output, reverb driver or interstage.",
                   { {"P1",-2,-2},{"P2",-2,2},{"S1",2,-2},{"S2",2,2} },
                   { num ("zp","Primary impedance","ohm","5k"), num ("zs","Secondary impedance","ohm","4"), num ("lp","Primary inductance","H","8"), num ("ll","Leakage inductance","H","20m"),
                     num ("rp","Primary resistance","ohm","250"), num ("rs","Secondary resistance","ohm","0.4"), num ("cp","Winding capacitance","F","400p"), num ("watts","Rated power","W","8"), num ("fsat","Rated power down to","Hz","70") }, -2,-2,2,2 });
    d.push_back ({ PartType::PowerTransformer, "PT", "Power transformer (HT)", "T", "Transformers", "High-voltage secondary with centre tap. Its winding resistances are a large part of the amp's sag. The primary's counts for every winding on the transformer, so the bias drops along with the high voltage.",
                   { {"A",2,-3},{"CT",2,0},{"B",2,3} }, { num ("value","HT voltage per side (RMS)","V","340"), num ("rs","Winding resistance per side","ohm","120"), num ("rp","Primary resistance (120 V side)","ohm","0"), num ("freq","Mains frequency","Hz","60") }, -2,-3,2,3 });
    d.push_back ({ PartType::Speaker, "SPK", "Speaker load", "LS", "Input / output", "Speaker impedance from Thiele-Small data: voice coil, cone resonance and eddy losses. It loads the amp; the sound of the cab comes from the Cabinet page. With 'cabinet page' the resistance is as drawn and the rest follows the speakers and the box chosen there. A lossy coil keeps rising towards the treble, as real ones do. Cone travel and rated power make it compress and strain when played loud, and break-up roughens its mids and highs.",
                   { {"+",-2,-1},{"-",-2,1} }, { num ("re","Voice coil resistance","ohm","6.7"), num ("le","Voice coil inductance","H","0.53m"), num ("fs","Resonance","Hz","96.6"), num ("qms","Mechanical Q","","9"), num ("qes","Electrical Q","","1.76"),
                     cho ("load","Everything but resistance from","as drawn",{"as drawn","cabinet page"}), cho ("coil","Voice coil","simple",{"simple","lossy"}), num ("count","Speakers it stands for","","1"), num ("mms","Moving mass of one","g","28"), num ("travel","Cone travel before it strains (0 = never)","mm","0"), num ("air","Air in the box: stiffness, % of the suspension","%","0"), num ("vent","Air in the open back: mass, % of the cone (0 = closed)","%","0"), num ("ventq","Q of the open back","","5"), num ("watts","Rated power of one (0 = stays cold)","W","0"), num ("rough","Break-up when pushed, % of a Vintage 30 (0 = never)","%","0"), num ("bends","Pitch of the cone's bending, % of a Vintage 30","%","100") }, -2,-2,2,2 });
    d.push_back ({ PartType::SpringTank, "SPRING", "Spring reverb tank", "RV", "Input / output", "Two-spring tank with input and output transducer coils.",
                   { {"in+",-3,-1},{"in-",-3,1},{"out+",3,-1},{"out-",3,1} }, { num ("zin","Input impedance at 1 kHz","ohm","8"), num ("zout","Output impedance at 1 kHz","ohm","2250"), num ("decay","Decay time","s","2.2"), num ("gain","Recovery level","mV/mA","0.15") }, -3,-2,3,2 });
    d.push_back ({ PartType::Optocoupler, "OPTO", "Optocoupler (neon and LDR)", "OP", "Semiconductors", "A neon lamp shining on a light-dependent resistor: the tremolo of the bigger blackface Fenders. The lamp strikes at one voltage and goes out at a lower one; the resistor reacts quickly to light and recovers slowly in the dark.",
                   { {"lamp 1",-2,-2},{"lamp 2",-2,2},{"LDR 1",2,-2},{"LDR 2",2,2} }, { num ("rlit","LDR resistance at 1 mA lamp current","ohm","5k"), num ("rdark","LDR resistance in the dark","ohm","10M"), num ("rise","LDR recovery in the dark","ohm/ms","1k"),
                     num ("strike","Lamp strikes at","V","80"), num ("burn","Lamp voltage when lit","V","58"), num ("rlamp","Lamp resistance when lit","ohm","4k") }, -2,-2,2,2 });
    d.push_back ({ PartType::Rotary, "ROTARY", "Rotary switch", "S", "Controls", "Connects C to one of up to six contacts. Appears as a knob on the amp panel when it has a knob name; contact 1 is fully counter-clockwise.",
                   { {"1",-3,-5},{"2",-3,-3},{"3",-3,-1},{"4",-3,1},{"5",-3,3},{"6",-3,5},{"C",3,0} }, { num ("positions","Positions (2-6)","","6"), txt ("knob","Knob name",""), num ("order","Panel position","","0"), num ("set","Setting (contact)","","1"), txt ("names","Names of the positions (a|b|c)","") }, -3,-6,3,6 });
    d.push_back ({ PartType::BucketBrigade, "BBD", "Bucket-brigade delay", "U", "Semiconductors", "Analogue delay chip together with its clock, as in choruses and flangers. The voltage at the clock pin sets the delay: a straight line through two points, levelling off at a shortest and a longest delay.",
                   { {"in",-3,-1},{"clock",-3,1},{"out",3,-1},{"gnd",3,1} }, { num ("v1","Clock voltage 1","V","3"), num ("d1","Delay at voltage 1","s","7m"), num ("v2","Clock voltage 2","V","9"), num ("d2","Delay at voltage 2","s","3m"),
                     num ("dmin","Shortest delay","s","1.5m"), num ("dmax","Longest delay","s","8m"), num ("bias","Input sits at","V","4.5"), num ("limit","Input limit (peak, around that)","V","3.8"), num ("rout","Output resistance","ohm","1k") }, -2,-2,2,2 });
    d.push_back ({ PartType::VCA, "VCA", "Voltage-controlled amplifier", "U", "Semiconductors", "Volume chip steered by a voltage, as in noise gates and compressors. The current that flows into the input comes out of the output, inverted and multiplied by the control voltage, so it needs a resistor in front of the input and one from the output to the common pin. The gain is a straight line from nothing to full. Its supply pins aren't drawn: set the rails here.",
                   { {"in",-3,-1},{"control",-3,1},{"out",3,-1},{"common",3,1} }, { num ("gain","Current gain at full","","0.5"), num ("full","Control voltage for full gain","V","1"), num ("zero","Control voltage for no gain","V","0.04"), num ("rin","Input resistance","ohm","10"),
                     num ("vcc","Positive rail","V","9"), num ("vee","Negative rail","V","0"), num ("drop","Volts lost at each rail","V","1.2") }, -2,-2,2,2 });
    d.push_back ({ PartType::UltralinearTransformer, "OTUL", "Ultralinear output transformer", "T", "Transformers", "Push-pull output transformer with a tap on each half of its primary for the screen grids. The screens then follow part of the plate voltage, which makes the tubes act somewhere between pentodes and triodes.",
                   { {"P1",-2,-3},{"SG1",-2,-2},{"B+",-2,0},{"SG2",-2,2},{"P2",-2,3},{"S1",2,-2},{"S2",2,2} },
                   { num ("zp","Primary impedance (plate-plate)","ohm","4k"), num ("zs","Secondary impedance","ohm","8"), num ("tap","Screen taps, % of the way from B+ to the plate","%","40"), num ("lp","Primary inductance","H","8"), num ("ll","Leakage inductance","H","20m"),
                     num ("rp","Primary resistance (total)","ohm","100"), num ("rs","Secondary resistance","ohm","0.3"), num ("cp","Winding capacitance","F","400p"), num ("watts","Rated power","W","50"), num ("fsat","Rated power down to","Hz","50") }, -2,-3,2,3 });
    d.push_back ({ PartType::Tape, "TAPE", "Tape or drum with its heads", "TD", "Input / output", "The moving part of a tape echo: a record head, up to four playback heads and what passes them. Current through the record pin is written down until the tape is full; every playback head hears it later, quietly and with more treble, as real heads do. The speed pin takes 0 to 1 V. It sets the motor's speed or, as in the Echoplex, slides the record head.",
                   { {"record",-4,-2},{"speed",-4,0},{"gnd",-4,2},{"head 1",4,-3},{"head 2",4,-1},{"head 3",4,1},{"head 4",4,3} }, { num ("d1","Delay of head 1","s","75m"), num ("d2","Delay of head 2 (0 = none)","s","0"), num ("d3","Delay of head 3 (0 = none)","s","0"), num ("d4","Delay of head 4 (0 = none)","s","0"),
                     cho ("moves","The speed pin moves","the motor",{"the motor","the record head"}), num ("slow","At 0 V: speed (1 = as above), or the head's delay in seconds","","1"), num ("fast","At 1 V: speed, or the head's delay in seconds","","1"),
                     num ("rrec","Record head impedance","ohm","400"), num ("full","Record current that fills the tape (peak)","A","1m"), num ("gain","Playback voltage of a full tape at 1 kHz (peak)","V","5m"), num ("rplay","Playback head resistance","ohm","600"),
                     num ("top","Treble falls off from","Hz","8k"), num ("wow","Slow wow, peak","%","0.1"), num ("wowhz","Turns per second","Hz","1"), num ("flutter","Flutter, rms","%","0.1") }, -3,-4,3,4 });
    d.push_back ({ PartType::LightCell, "CELL", "Light cell (glowing panel and LDR)", "OP", "Semiconductors", "An electroluminescent panel shining on a light-dependent resistor, as the T4 in the Teletronix LA-2A. The panel glows with the sound itself. The cell follows within milliseconds and lets go in two steps: part of the way at once, the rest slowly, and more slowly the longer it was lit.",
                   { {"panel 1",-2,-2},{"panel 2",-2,2},{"LDR 1",2,-2},{"LDR 2",2,2} }, { num ("rlit","LDR resistance at that voltage","ohm","1k"), num ("vlit","Panel voltage (peak)","V","100"), num ("law","Steepness: conductance goes with the voltage to the power of","","2"), num ("rdark","LDR resistance in the dark","ohm","10M"),
                     num ("attack","Attack","s","10m"), num ("release","Release, first part","s","60m"), num ("memory","Release, slow part","s","1.5"), num ("rest","Size of the slow part","%","40"), num ("cpanel","Panel capacitance","F","1n"), num ("rpanel","Panel leakage","ohm","2.2M") }, -2,-2,2,2 });
    d.push_back ({ PartType::Ground, "GND", "Ground", "GND", "Connections", "Circuit ground (0 V).", { {"gnd",0,0} }, {}, -1,0,1,1 });
    d.push_back ({ PartType::Label, "NET", "Net label", "NET", "Connections", "Labels with the same name are connected.", { {"net",0,0} }, { txt ("value","Net name","B+") }, -1,-1,1,0 });
    return d;
}

static const std::vector<PartDef>& defs() { static const auto d = buildDefs(); return d; }
const PartDef& partDef (PartType t) { return defs()[(size_t) t]; }
const PartDef* partDefById (const std::string& id) { for (auto& p : defs()) if (id == p.id) return &p; return nullptr; }

std::string Part::get (const std::string& key) const
{
    auto it = params.find (key);
    if (it != params.end() && ! it->second.empty()) return it->second;
    for (auto& pd : partDef (type).params) if (key == pd.key) return pd.def;
    return {};
}
Point Part::transform (int px, int py) const
{
    if (mirror) px = -px;
    for (int i = 0; i < (rot & 3); ++i) { const int t = px; px = -py; py = t; }
    return { x + px, y + py };
}
Point Part::pin (int i) const { auto& p = partDef (type).pins[(size_t) i]; return transform (p.x, p.y); }

SwitchSetting::SwitchSetting (const Part& p)
{
    auto num = [&] (const char* k, double lo, double hi) { double v = lo; parseValue (p.get (k), v); return std::clamp (std::round (v), lo, hi); };
    if (p.type == PartType::Rotary) { steps = (int) num ("positions", 2, 6); value = (num ("set", 1, steps) - 1) / (steps - 1); return; }
    steps = (int) num ("steps", 2, 24);
    threshold = (num ("from", 1, steps) - 1.5) / (steps - 1);
    value = steps > 2 ? (num ("pos", 1, steps) - 1) / (steps - 1) : (p.get ("set") == "closed") != (p.get ("on") == "open") ? 1.0 : 0.0;
    if (steps > 2) { std::istringstream list (p.get ("at")); for (int k; list >> k;) if (k >= 1 && k <= steps) at |= 1u << (k - 1); }
}
bool SwitchSetting::closed (double x) const { return at != 0 ? ((at >> std::lround (x * (steps - 1))) & 1) != 0 : x > threshold; }

static bool onSegment (const Wire& w, Point p)
{
    const long dx = w.x2 - w.x1, dy = w.y2 - w.y1;
    if (dx * (p.y - w.y1) - dy * (p.x - w.x1) != 0) return false;
    return p.x >= std::min (w.x1, w.x2) && p.x <= std::max (w.x1, w.x2) && p.y >= std::min (w.y1, w.y2) && p.y <= std::max (w.y1, w.y2);
}

Netlist Schematic::extractNets() const
{
    Netlist n;
    std::map<Point, int> id;
    std::vector<int> uf;
    std::vector<int> degree;
    std::function<int(int)> root = [&] (int a) { while (uf[(size_t) a] != a) { uf[(size_t) a] = uf[(size_t) uf[(size_t) a]]; a = uf[(size_t) a]; } return a; };
    auto join = [&] (int a, int b) { uf[(size_t) root (a)] = root (b); };
    auto pt = [&] (Point p) { auto it = id.find (p); if (it != id.end()) return it->second; const int k = (int) uf.size(); uf.push_back (k); degree.push_back (0); id[p] = k; return k; };

    for (auto& p : parts) for (int i = 0; i < (int) partDef (p.type).pins.size(); ++i) degree[(size_t) pt (p.pin (i))] += p.type == PartType::Label ? 0 : 1;
    for (auto& w : wires) { ++degree[(size_t) pt ({ w.x1, w.y1 })]; ++degree[(size_t) pt ({ w.x2, w.y2 })]; }
    for (auto& w : wires)
    {
        const int a = pt ({ w.x1, w.y1 });
        for (auto& kv : id)
            if (onSegment (w, kv.first))
            {
                join (kv.second, a);
                if (! (kv.first == Point { w.x1, w.y1 }) && ! (kv.first == Point { w.x2, w.y2 })) degree[(size_t) kv.second] += 2;
            }
    }
    std::map<std::string, int> named;
    const int gnd = (int) uf.size(); uf.push_back (gnd);
    for (auto& p : parts)
    {
        if (p.type == PartType::Ground) join (pt (p.pin (0)), gnd);
        if (p.type == PartType::Label)
        {
            const auto nm = p.get ("value");
            const int k = pt (p.pin (0));
            if (nm == "0" || nm == "GND" || nm == "gnd") { join (k, gnd); continue; }
            auto it = named.find (nm);
            if (it == named.end()) named[nm] = k; else join (k, it->second);
        }
    }
    std::map<int, int> netOf;
    n.netNames.push_back ("0");
    netOf[root (gnd)] = 0;
    for (auto& kv : named) { const int r = root (kv.second); if (! netOf.count (r)) { netOf[r] = (int) n.netNames.size(); n.netNames.push_back (kv.first); } }
    auto net = [&] (int k) { const int r = root (k); auto it = netOf.find (r); if (it != netOf.end()) return it->second; const int i = (int) n.netNames.size(); netOf[r] = i; n.netNames.push_back ("n" + std::to_string (i)); return i; };
    for (auto& p : parts)
    {
        std::vector<int> v;
        for (int i = 0; i < (int) partDef (p.type).pins.size(); ++i) v.push_back (net (pt (p.pin (i))));
        n.pinNet.push_back (v);
    }
    for (auto& w : wires) n.wireNet.push_back (net (pt ({ w.x1, w.y1 })));
    for (auto& kv : id) { n.pointNet[kv.first] = net (kv.second); if (degree[(size_t) kv.second] >= 3) n.junctions.push_back (kv.first); }
    return n;
}

std::string Schematic::uniqueName (PartType t) const
{
    const std::string pre = partDef (t).prefix;
    for (int i = 1;; ++i) { const auto s = pre + std::to_string (i); if (findPart (s) < 0) return s; }
}
Part Schematic::makePart (PartType t, int x, int y) const { Part p; p.type = t; p.name = uniqueName (t); p.x = x; p.y = y; return p; }
bool Schematic::stereo() const { return std::any_of (parts.begin(), parts.end(), [] (const Part& p) { return p.type == PartType::Output && p.get ("side") == "right"; }); }
int Schematic::findPart (const std::string& nm) const { for (size_t i = 0; i < parts.size(); ++i) if (parts[i].name == nm) return (int) i; return -1; }

static std::string quote (const std::string& s)
{
    if (! s.empty() && s.find_first_of (" \"\\\n\t=") == std::string::npos) return s;
    std::string r = "\"";
    for (char c : s) { if (c == '"' || c == '\\') r += '\\'; if (c == '\n') r += "\\n"; else r += c; }
    return r + "\"";
}
static std::vector<std::string> tokens (const std::string& line)
{
    std::vector<std::string> r; std::string cur; bool inQ = false, any = false;
    for (size_t i = 0; i < line.size(); ++i)
    {
        const char c = line[i];
        if (inQ) { if (c == '\\' && i + 1 < line.size()) { const char d = line[++i]; cur += d == 'n' ? '\n' : d; } else if (c == '"') inQ = false; else cur += c; }
        else if (c == '"') { inQ = true; any = true; }
        else if (c == ' ' || c == '\t' || c == '\r') { if (any || ! cur.empty()) r.push_back (cur); cur.clear(); any = false; }
        else cur += c;
    }
    if (any || ! cur.empty()) r.push_back (cur);
    return r;
}

std::string Schematic::toText() const
{
    std::ostringstream o; o.imbue (std::locale::classic());
    o << "solder 1\ntitle " << quote (title) << "\nnotes " << quote (notes) << "\n"; if (pedal) o << "kind pedal\n"; if (rack) o << "kind rack\n"; if (! control.empty()) o << "sidechain " << quote (control) << " " << quote (controlFet) << " " << quote (controlFeed) << "\n"; if (cab >= 0) o << "cab " << cab << "\n"; if (unit.set()) o << "unit " << unit.number << " " << formatValue (unit.tolerance, 4) << " " << formatValue (unit.wear, 4) << (unit.on ? "" : " off") << "\n"; if (! splitSignal.empty()) o << "split " << quote (splitSignal) << " " << quote (splitSupply) << "\n"; o << "\n";
    for (auto& p : parts)
    {
        o << "part " << partDef (p.type).id << " " << quote (p.name) << " " << p.x << " " << p.y << " r" << (p.rot & 3) << (p.mirror ? "m" : "");
        for (auto& pd : partDef (p.type).params)
        {
            auto it = p.params.find (pd.key);
            if (it != p.params.end() && ! it->second.empty()) o << " " << pd.key << "=" << quote (it->second);
        }
        o << "\n";
    }
    o << "\n";
    for (auto& w : wires) o << "wire " << w.x1 << " " << w.y1 << " " << w.x2 << " " << w.y2 << "\n";
    return o.str();
}

bool Schematic::fromText (const std::string& text, Schematic& out, std::string& err)
{
    std::istringstream in (text);
    std::string line; int ln = 0; Schematic s; bool header = false;
    auto fail = [&] (const std::string& m) { err = "Line " + std::to_string (ln) + ": " + m; return false; };
    auto toInt = [] (const std::string& t, int& v) { char* e = nullptr; const long l = std::strtol (t.c_str(), &e, 10); v = (int) l; return e && *e == 0 && ! t.empty() && l > -100000 && l < 100000; };
    while (std::getline (in, line))
    {
        ++ln;
        if (line.empty() || line[0] == '#') continue;
        const auto t = tokens (line);
        if (t.empty()) continue;
        if (! header) { if (t[0] != "solder") return fail ("this isn't a Solder amp file"); header = true; continue; }
        if (t[0] == "title") s.title = t.size() > 1 ? t[1] : "";
        else if (t[0] == "notes") s.notes = t.size() > 1 ? t[1] : "";
        else if (t[0] == "cab") { if (t.size() != 2 || ! toInt (t[1], s.cab) || s.cab < 0) return fail ("bad cabinet number"); }
        else if (t[0] == "kind") { if (t.size() != 2 || (t[1] != "pedal" && t[1] != "amp" && t[1] != "rack")) return fail ("the kind has to be amp, pedal or rack"); s.pedal = t[1] == "pedal"; s.rack = t[1] == "rack"; }
        else if (t[0] == "sidechain") { if (t.size() != 4 || t[1].empty() || t[2].empty() || t[3].empty()) return fail ("sidechain needs the names of a capacitor, a FET (or a light cell or tube) and a resistor"); s.control = t[1]; s.controlFet = t[2]; s.controlFeed = t[3]; }
        else if (t[0] == "unit") { if (t.size() < 4 || t.size() > 5 || ! toInt (t[1], s.unit.number) || ! parseValue (t[2], s.unit.tolerance) || ! parseValue (t[3], s.unit.wear) || s.unit.tolerance < 0 || s.unit.tolerance > 10 || s.unit.wear < 0 || s.unit.wear > 10) return fail ("bad unit setting"); s.unit.on = t.size() == 4 || t[4] != "off"; }
        else if (t[0] == "split") { if (t.size() != 3 || t[1].empty() || t[2].empty()) return fail ("split needs the names of two parts"); s.splitSignal = t[1]; s.splitSupply = t[2]; }
        else if (t[0] == "wire")
        {
            Wire w;
            if (t.size() != 5 || ! toInt (t[1], w.x1) || ! toInt (t[2], w.y1) || ! toInt (t[3], w.x2) || ! toInt (t[4], w.y2)) return fail ("bad wire");
            if (w.x1 != w.x2 && w.y1 != w.y2) return fail ("wires must be horizontal or vertical");
            s.wires.push_back (w);
        }
        else if (t[0] == "part")
        {
            if (t.size() < 6) return fail ("incomplete part");
            auto* d = partDefById (t[1]);
            if (d == nullptr) return fail ("unknown part type " + t[1]);
            Part p; p.type = d->type; p.name = t[2];
            if (! toInt (t[3], p.x) || ! toInt (t[4], p.y)) return fail ("bad position");
            if (t[5].size() < 2 || t[5][0] != 'r' || t[5][1] < '0' || t[5][1] > '3') return fail ("bad rotation");
            p.rot = t[5][1] - '0'; p.mirror = t[5].size() > 2 && t[5][2] == 'm';
            for (size_t i = 6; i < t.size(); ++i)
            {
                const auto e = t[i].find ('=');
                if (e == std::string::npos) return fail ("bad parameter " + t[i]);
                p.params[t[i].substr (0, e)] = t[i].substr (e + 1);
            }
            s.parts.push_back (std::move (p));
        }
        else return fail ("unknown entry \"" + t[0] + "\"");
    }
    if (! header) { err = "The file is empty."; return false; }
    if (s.parts.size() > 1000 || s.wires.size() > 5000) { err = "The circuit is too large."; return false; }
    out = std::move (s);
    return true;
}

} // namespace solder
