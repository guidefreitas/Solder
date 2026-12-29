#include "SplitCircuit.h"
#include "Units.h"
#include <algorithm>

namespace solder {

namespace {
struct Cut { bool ok = false; int signal = -1, dropper = -1; int signalNet = 0, above = 0, below = 0; std::vector<bool> pre; Netlist nets; };

Cut findCut (const Schematic& s)
{
    Cut c;
    if (s.splitSignal.empty() || s.splitSupply.empty()) return c;
    c.signal = s.findPart (s.splitSignal); c.dropper = s.findPart (s.splitSupply);
    if (c.signal < 0 || c.dropper < 0 || c.signal == c.dropper) return c;
    const auto type = s.parts[(size_t) c.signal].type;
    if ((type != PartType::Capacitor && type != PartType::Resistor) || s.parts[(size_t) c.dropper].type != PartType::Resistor) return c;
    c.nets = s.extractNets();
    auto drawn = [&] (size_t p) { return s.parts[p].type != PartType::Label && s.parts[p].type != PartType::Ground; };

    // The preamp is everything reachable from the input without passing the two parts or ground. All the rest, such as a
    // bias supply that touches neither, goes with the power amp.
    std::vector<bool> seen (c.nets.netNames.size(), false);
    c.pre.assign (s.parts.size(), false);
    for (size_t p = 0; p < s.parts.size(); ++p) if (s.parts[p].type == PartType::Input) seen[(size_t) c.nets.pinNet[p][0]] = true;
    seen[0] = false;
    for (bool more = true; more;)
    {
        more = false;
        for (size_t p = 0; p < s.parts.size(); ++p)
        {
            if (c.pre[p] || ! drawn (p) || (int) p == c.signal || (int) p == c.dropper) continue;
            const auto& pins = c.nets.pinNet[p];
            if (std::none_of (pins.begin(), pins.end(), [&] (int n) { return seen[(size_t) n]; })) continue;
            c.pre[p] = more = true;
            for (int n : pins) if (n != 0) seen[(size_t) n] = true;
        }
    }
    for (size_t p = 0; p < s.parts.size(); ++p) if (s.parts[p].type == PartType::Output && (c.pre[p] || seen[(size_t) c.nets.pinNet[p][0]])) return c;
    const auto &sig = c.nets.pinNet[(size_t) c.signal], &drop = c.nets.pinNet[(size_t) c.dropper];
    if (sig[0] == 0 || sig[1] == 0 || drop[0] == 0 || drop[1] == 0) return c;
    if (seen[(size_t) sig[0]] == seen[(size_t) sig[1]] || seen[(size_t) drop[0]] == seen[(size_t) drop[1]]) return c;     // still joined some other way, or not joined at all
    c.signalNet = seen[(size_t) sig[0]] ? sig[0] : sig[1];
    c.below = seen[(size_t) drop[0]] ? drop[0] : drop[1]; c.above = seen[(size_t) drop[0]] ? drop[1] : drop[0];
    c.ok = true;
    return c;
}

std::string netLabel (int net) { return net == 0 ? "0" : "#" + std::to_string (net); }

// One side of the drawing as a drawing of its own. A label on every pin stands in for the wires.
Schematic half (const Schematic& s, const Cut& c, bool power, double dropperOhms)
{
    Schematic o; int right = 0; o.guitar = s.guitar && ! power;
    auto label = [&] (Point at, int net) { Part l; l.type = PartType::Label; l.name = "NET"; l.x = at.x; l.y = at.y; l.params["value"] = netLabel (net); o.parts.push_back (l); };
    for (size_t p = 0; p < s.parts.size(); ++p)
    {
        auto& part = s.parts[p];
        right = std::max (right, part.x);
        if (part.type == PartType::Label || part.type == PartType::Ground || (int) p == c.dropper || c.pre[p] == power) continue;
        o.parts.push_back (part);
        for (size_t k = 0; k < c.nets.pinNet[p].size(); ++k) label (part.pin ((int) k), c.nets.pinNet[p][k]);
    }
    int y = 0;
    auto add = [&] (PartType t, const char* name, std::map<std::string, std::string> params, std::vector<int> nets)
    {
        Part p; p.type = t; p.name = name; p.x = right + 100; p.y = y += 40; p.params = std::move (params);
        o.parts.push_back (p);
        for (size_t k = 0; k < nets.size(); ++k) label (p.pin ((int) k), nets[k]);
    };
    // The supply is a current: into the preamp the Norton equivalent of the voltage behind the dropper, out of the power amp the
    // current through it. The tiny capacitor changes nothing and is the quickest way to read the voltage.
    if (power) add (PartType::Input, "#in", { { "rs", formatValue (inputOhms) } }, { c.signalNet });
    else       add (PartType::Output, "#out", { { "fs", "1" } }, { c.signalNet });
    if (s.parts[(size_t) c.signal].type == PartType::Resistor)
    {
        if (power) add (PartType::Capacitor, "#drawn", { { "value", "1p" } }, { c.signalNet, 0 });
        else       add (PartType::VDC, "#load", { { "value", "0" }, { "rs", "1e9" } }, { c.signalNet, 0 });
    }
    add (PartType::VDC, "#supply", { { "value", "0" }, { "rs", power ? "1e9" : formatValue (dropperOhms, 12) } }, { power ? c.above : c.below, 0 });
    add (PartType::Capacitor, "#sense", { { "value", "1p" } }, { power ? c.above : c.below, 0 });
    return o;
}
}

bool canSplit (const Schematic& s) { return findCut (s).ok; }

std::unique_ptr<SplitCircuit> SplitCircuit::build (const Schematic& s, bool split, std::vector<Diagnostic>& diagnostics)
{
    auto whole = Circuit::build (s, diagnostics);           // also for a split amp: the drawing is checked as it was drawn
    if (whole == nullptr) return nullptr;
    std::unique_ptr<SplitCircuit> r (new SplitCircuit());
    r->infos = whole->controls(); r->nodes = whole->numNodes(); r->snap = whole->snapshot(); r->volts.assign ((size_t) r->nodes, 0.0);

    const Cut cut = split ? findCut (s) : Cut();
    if (cut.ok)
    {
        double ohms = 0; parseValue (s.parts[(size_t) cut.dropper].get ("value"), ohms); ohms = std::max (ohms, 1e-3);
        std::vector<Diagnostic> ignored;
        auto a = Circuit::build (half (s, cut, false, ohms), ignored), b = Circuit::build (half (s, cut, true, ohms), ignored);
        if (a != nullptr && b != nullptr)
        {
            r->conductance = 1 / ohms;
            r->preSupply = a->dcSource ("#supply"); r->mainSupply = b->dcSource ("#supply"); r->preSense = a->capacitor ("#sense"); r->mainSense = b->capacitor ("#sense"); 
            r->preLoad = a->dcSource ("#load"); r->drawn = b->capacitor ("#drawn"); r->loads = r->preLoad >= 0 && r->drawn >= 0; r->above = cut.above; r->below = cut.below;
            r->nodeAt.assign ((size_t) r->nodes, {}); r->where.assign (r->infos.size(), {});
            for (auto* q : { a.get(), b.get() })
            {
                const auto& names = q->netlist().netNames;
                for (size_t n = 1; n < names.size(); ++n) if (names[n][0] == '#') r->nodeAt[(size_t) std::stoi (names[n].substr (1))] = { q, (int) n };
                for (size_t k = 0; k < q->controls().size(); ++k) for (size_t i = 0; i < r->infos.size(); ++i) if (r->infos[i].partName == q->controls()[k].partName) r->where[i] = { q, (int) k };
            }
            // The driving net is in both halves: read it where it's driven
            const auto& names = a->netlist().netNames; for (size_t n = 1; n < names.size(); ++n) if (names[n] == netLabel (cut.signalNet)) r->nodeAt[(size_t) cut.signalNet] = { a.get(), (int) n };
            r->preNodes.assign ((size_t) a->numNodes(), 0.0); r->mainNodes.assign ((size_t) b->numNodes(), 0.0);
            a->alignWith (*whole); b->alignWith (*whole);
            r->pre = std::move (a); r->main = std::move (b);
            return r;
        }
    }
    whole->alignWith (*whole); r->main = std::move (whole);
    for (int i = 0; i < (int) r->infos.size(); ++i) r->where.push_back ({ r->main.get(), i });
    return r;
}

void SplitCircuit::prepare (double rate) { if (pre) pre->prepare (rate); main->prepare (rate); }

void SplitCircuit::warmUp (double seconds)
{
    if (pre == nullptr) { main->warmUp (seconds); return; }
    // Neither side settles without the other. The preamp's current moves the supply very little, so taking turns gets there quickly.
    double amps = 0;
    for (int turn = 0; turn < 3; ++turn)
    {
        main->setDcCurrent (mainSupply, -amps); main->warmUp (seconds); keep (supply, main->capacitorVolts (mainSense));
        pre->setDcCurrent (preSupply, supply * conductance); pre->warmUp (seconds);
        amps = (supply - keep (preVolts, pre->capacitorVolts (preSense))) * conductance;
    }
    if (! loads) return;
    // How much a change in the preamp's output comes back through the current it draws, within one sample. Well before it could feed on
    // itself the two halves stop sounding like the whole amp: at 0.02 to 0.05 the difference is about 45 dB down, at 0.075 it is 34 dB down, at 0.11 it is as loud as the signal.
    // Supply ripple moves both sides meanwhile, so each change is measured against where the last two samples were heading.
    load = loadBefore = 0; auto idle = [this] { pre->setDcCurrent (preLoad, 0); return pre->process (0); };
    const double probeAmps = 1e-6, probeVolts = 1e-2; double x0 = idle(), x = idle(); pre->setDcCurrent (preLoad, probeAmps); const double ohms = (pre->process (0) - (2 * x - x0)) / probeAmps; idle();
    auto draw = [this] (double volts) { main->process (volts); return drawnFrom (volts); };
    for (int i = 0; i < 8; ++i) draw (x);
    const double i0 = draw (x), before = draw (x), siemens = (draw (x + probeVolts) - (2 * before - i0)) / probeVolts; draw (x);
    stable = std::abs (ohms * siemens) < 0.08; load = loadBefore = before;
}

void SplitCircuit::takeOver (SplitCircuit& from) noexcept
{
    if (from.nodes != nodes || from.infos.size() != infos.size()) return;
    from.main->save (from.snap); if (from.pre) from.pre->save (from.snap);        // each in a snapshot of its own size
    if (! snap.take (from.snap)) return;
    from.nodeVoltages (volts.data());
    main->load (snap); if (pre == nullptr) return;
    pre->load (snap); supply = volts[(size_t) above]; preVolts = volts[(size_t) below]; load = loadBefore = from.load;
}

void SplitCircuit::nodeVoltages (double* out) noexcept
{
    if (pre == nullptr) { main->nodeVoltages (out); return; }
    pre->nodeVoltages (preNodes.data()); main->nodeVoltages (mainNodes.data());
    for (int n = 0; n < nodes; ++n) { const auto& w = nodeAt[(size_t) n]; out[n] = w.circuit == nullptr ? 0 : (w.circuit == pre.get() ? preNodes : mainNodes)[(size_t) w.index]; }
}

double SplitCircuit::probe (int n) const noexcept
{
    if (pre == nullptr) return main->probe (n);
    if (n <= 0 || n >= nodes || nodeAt[(size_t) n].circuit == nullptr) return 0;
    return nodeAt[(size_t) n].circuit->probe (nodeAt[(size_t) n].index);
}

void SplitCircuit::tubeReadings (std::vector<TubeReading>& out)
{
    if (pre == nullptr) { main->tubeReadings (out); return; }
    pre->tubeReadings (preTubes); main->tubeReadings (mainTubes);
    out.resize (preTubes.size() + mainTubes.size());        // the same every time, so only the first call allocates
    std::copy (mainTubes.begin(), mainTubes.end(), std::copy (preTubes.begin(), preTubes.end(), out.begin()));
}

} // namespace solder
