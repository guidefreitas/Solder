// solder-split-bench: an experiment. Simulates the Mark IIC+ as two circuits, preamp and power amp, and compares
// sound and speed with the full simulation.
//
// Signal cut: the EQ OUT net. The EQ's op-amp drives it from almost no impedance, and the feedback loop starts after it.
// Supply cut: R85, the dropper from the power amp's supply (C85) to the preamp's (C86). The preamp sees C85's voltage
// through R85, and the power amp sees the current that R85 draws.
//   split 1: both circuits on one thread, sample by sample. The supply voltage arrives one sample late, no audio delay.
//   split 2: a pipeline on two threads. The audio is one block late, the supply voltage reaches the preamp two blocks late.
#include "../core/Circuit.h"
#include "../core/Units.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <set>
#include <sstream>
#include <thread>
#if defined(__APPLE__)
 #include <pthread/qos.h>
#endif
using namespace solder;

static double now() { return std::chrono::duration<double> (std::chrono::steady_clock::now().time_since_epoch()).count(); }
static void relax() noexcept
{
#if defined(__x86_64__)
    __builtin_ia32_pause();
#elif defined(__aarch64__)
    __asm__ __volatile__ ("yield");
#endif
}
static void highPriority()
{
#if defined(__APPLE__)
    pthread_set_qos_class_self_np (QOS_CLASS_USER_INTERACTIVE, 0);
#endif
}

static const char *signalNet = "EQ OUT", *signalLoad = "C66", *supplyR = "R85", *capAbove = "C85", *capBelow = "C86";

static std::unique_ptr<Circuit> build (const Schematic& s)
{
    std::vector<Diagnostic> dg;
    auto c = Circuit::build (s, dg);
    for (auto& d : dg) if (d.error) std::fprintf (stderr, "%s: %s\n", d.part.c_str(), d.message.c_str());
    if (! c) std::exit (1);
    return c;
}

// Keeps one side of the drawing. Wires are replaced by net labels on every pin.
static Schematic half (const Schematic& s, bool power, double rs)
{
    const auto nets = s.extractNets();
    const int load = s.findPart (signalLoad), dropper = s.findPart (supplyR);
    auto netOf = [&] (const char* name) { for (size_t i = 0; i < nets.netNames.size(); ++i) if (nets.netNames[i] == name) return (int) i; std::fprintf (stderr, "no net %s\n", name); std::exit (1); };
    const int cut = netOf (signalNet);
    // Everything reachable from the input is the preamp, with the two cuts closed off
    std::set<int> seen { nets.pinNet[(size_t) s.findPart ("J1")][0] };
    std::vector<bool> pre (s.parts.size(), false);
    for (bool more = true; more;)
    {
        more = false;
        for (size_t p = 0; p < s.parts.size(); ++p)
        {
            if (pre[p] || (int) p == load || (int) p == dropper || s.parts[p].type == PartType::Label || s.parts[p].type == PartType::Ground) continue;
            bool touches = false;
            for (int n : nets.pinNet[p]) touches = touches || (n != 0 && seen.count (n));
            if (! touches) continue;
            pre[p] = more = true;
            for (int n : nets.pinNet[p]) if (n) seen.insert (n);
        }
    }
    // The bias supply and the like aren't reachable from the input, so they stay with the power amp
    Schematic o; o.title = s.title + (power ? " power amp" : " preamp");
    auto label = [&] (Point at, const std::string& net) { Part l = o.makePart (PartType::Label, at.x, at.y); l.params["value"] = net; o.parts.push_back (l); };
    int counts[2] = {};
    for (size_t p = 0; p < s.parts.size(); ++p)
    {
        auto& part = s.parts[p];
        if (part.type == PartType::Label || part.type == PartType::Ground || (int) p == dropper) continue;
        ++counts[pre[p] ? 0 : 1];
        if (pre[p] == power) continue;
        o.parts.push_back (part);
        for (size_t k = 0; k < nets.pinNet[p].size(); ++k) label (part.pin ((int) k), nets.netNames[(size_t) nets.pinNet[p][k]]);
    }
    auto add = [&] (PartType t, const char* name, int y, std::map<std::string, std::string> params, std::vector<std::string> pins)
    {
        Part p = o.makePart (t, 1000, y); p.name = name; for (auto& kv : params) p.params[kv.first] = kv.second;
        o.parts.push_back (p); for (size_t k = 0; k < pins.size(); ++k) label (p.pin ((int) k), pins[k]);
    };
    const std::string cutName = nets.netNames[(size_t) cut];
    const auto& dp = nets.pinNet[(size_t) dropper];
    if (power) { add (PartType::Input, "FROMPRE", 0, { { "rs", "0.1" } }, { cutName }); add (PartType::VDC, "SUPPLY", 40, { { "value", "0" }, { "rs", "1e9" } }, { nets.netNames[(size_t) dp[0]], "0" }); }
    else       { add (PartType::Output, "TOPOWER", 0, { { "fs", "1" } }, { cutName }); add (PartType::VDC, "SUPPLY", 40, { { "value", "0" }, { "rs", std::to_string (rs) } }, { nets.netNames[(size_t) dp[1]], "0" }); }
    std::fprintf (stderr, "%s: %d parts\n", o.title.c_str(), counts[power ? 1 : 0]);
    return o;
}

struct Split
{
    std::unique_ptr<Circuit> pre, power;
    int preSrc, powSrc, cAbove, cBelow; double g;
    double above = 0, below = 0;

    Split (const Schematic& s, double fs)
    {
        double r = 0; parseValue (s.parts[(size_t) s.findPart (supplyR)].get ("value"), r); g = 1 / r;
        pre = build (half (s, false, r)); power = build (half (s, true, r));
        preSrc = pre->dcSource ("SUPPLY"); powSrc = power->dcSource ("SUPPLY"); cAbove = power->capacitor (capAbove); cBelow = pre->capacitor (capBelow);
        if (preSrc < 0 || powSrc < 0 || cAbove < 0 || cBelow < 0) { std::fprintf (stderr, "the cut's parts are missing\n"); std::exit (1); }
        pre->prepare (fs); power->prepare (fs);
        // Neither can settle without the other: alternate a few times, then run them joined
        double amps = 0;
        for (int i = 0; i < 4; ++i)
        {
            power->setDcCurrent (powSrc, -amps); power->warmUp(); above = power->capacitorVolts (cAbove);
            pre->setDcCurrent (preSrc, above * g); pre->warmUp(); below = pre->capacitorVolts (cBelow);
            amps = (above - below) * g;
        }
    }
    double preStep (double x, double supply, double& amps) noexcept
    {
        pre->setDcCurrent (preSrc, supply * g);
        const double y = pre->process (x);
        below = pre->capacitorVolts (cBelow);
        amps = (supply - below) * g;
        return y;
    }
    double powerStep (double x, double amps, double& supply) noexcept
    {
        power->setDcCurrent (powSrc, -amps);
        const double y = power->process (x);
        supply = above = power->capacitorVolts (cAbove);
        return y;
    }
    double process (double x) noexcept { double amps, s; const double m = preStep (x, above, amps); return powerStep (m, amps, s); }
};

// The preamp runs on its own thread while the caller runs the power amp on the previous block.
struct Pipeline
{
    Split& s; int block; bool spin;
    std::vector<double> mid[2], amps[2], volts[2], in;
    std::atomic<unsigned> go { 0 }, done { 0 }; std::atomic<bool> quit { false };
    unsigned k = 0; std::thread worker;

    Pipeline (Split& sp, int n, bool sp2) : s (sp), block (n), spin (sp2)
    {
        for (int i = 0; i < 2; ++i) { mid[i].assign ((size_t) n, 0.0); amps[i].assign ((size_t) n, (s.above - s.below) * s.g); volts[i].assign ((size_t) n, s.above); }
        in.assign ((size_t) n, 0.0);
        worker = std::thread ([this] { highPriority(); run(); });
    }
    ~Pipeline() { quit = true; ++go; go.notify_all(); worker.join(); }
    void await (std::atomic<unsigned>& a, unsigned v) noexcept
    {
        for (int i = 0; spin || i < 2000; ++i) { if (a.load (std::memory_order_acquire) == v) return; relax(); }
        for (unsigned c; (c = a.load (std::memory_order_acquire)) != v;) a.wait (c, std::memory_order_acquire);
    }
    void run()
    {
        for (unsigned b = 1;; ++b)
        {
            await (go, b);
            if (quit) return;
            for (int i = 0; i < block; ++i) mid[b & 1][(size_t) i] = s.preStep (in[(size_t) i], volts[(b - 1) & 1][(size_t) i], amps[b & 1][(size_t) i]);
            done.store (b, std::memory_order_release); if (! spin) done.notify_one();
        }
    }
    void process (const double* x, double* y) noexcept
    {
        std::copy (x, x + block, in.begin());
        const unsigned b = ++k;
        go.store (b, std::memory_order_release); if (! spin) go.notify_one();
        for (int i = 0; i < block; ++i) y[i] = s.powerStep (mid[(b - 1) & 1][(size_t) i], amps[(b - 1) & 1][(size_t) i], volts[b & 1][(size_t) i]);
        await (done, b);
    }
};

struct Timing { double mean, p999, worst; };
// Blocks per real-time block length. paced: one block per deadline, as an audio device asks for them.
template <class F> static Timing timeBlocks (const std::vector<double>& x, int block, double fs, bool paced, F&& f)
{
    const double len = block / fs; const size_t n = x.size() / (size_t) block;
    std::vector<double> out ((size_t) block), t; t.reserve (n);
    double next = now();
    for (size_t b = 0; b < n; ++b)
    {
        if (paced) { next = std::max (next + len, now()); std::this_thread::sleep_until (std::chrono::steady_clock::time_point (std::chrono::duration_cast<std::chrono::steady_clock::duration> (std::chrono::duration<double> (next)))); }
        const double t0 = now(); f (&x[b * (size_t) block], out.data()); t.push_back ((now() - t0) / len);
    }
    double sum = 0; for (double v : t) sum += v;
    std::sort (t.begin(), t.end());
    return { 100 * sum / (double) n, 100 * t[(size_t) (0.999 * (double) (n - 1))], 100 * t.back() };
}

int main (int argc, char** argv)
{
    if (argc < 4) { std::puts ("usage: solder-split-bench sound amp.solder in.f64 outdir [Part.key=value ...] [Knob=0..10 ...]\n       solder-split-bench speed amp.solder in.f64 [runs] [block]     (in.f64: raw doubles, volts, 96 kHz)"); return 1; }
    highPriority();
    const bool sound = ! std::strcmp (argv[1], "sound");
    const double fs = 96000;
    std::ifstream f (argv[2]); std::stringstream ss; ss << f.rdbuf(); Schematic s; std::string err;
    if (! Schematic::fromText (ss.str(), s, err)) { std::puts (err.c_str()); return 1; }
    std::ifstream xf (argv[3], std::ios::binary); std::vector<double> x; for (double v; xf.read ((char*) &v, 8);) x.push_back (v);
    x.resize (x.size() / 1024 * 1024);
    const int settle = (int) fs;                    // one second, joined, before anything is compared: whole mains cycles for all

    if (sound)
    {
        std::vector<std::pair<std::string, double>> knobs; Schematic changed = s; bool isChanged = false;
        for (int i = 5; i < argc; ++i)
        {
            const std::string a = argv[i]; const auto e = a.find ('='), d = a.find ('.');
            if (d < e) { changed.parts[(size_t) s.findPart (a.substr (0, d))].params[a.substr (d + 1, e - d - 1)] = a.substr (e + 1); isChanged = true; }
            else knobs.push_back ({ a.substr (0, e), std::atof (a.c_str() + e + 1) / 10 });
        }
        auto turn = [&] (Circuit& c) { for (auto& k : knobs) for (size_t q = 0; q < c.controls().size(); ++q) if (c.controls()[q].label == k.first) c.setControl ((int) q, k.second); };
        auto save = [&] (const char* name, const std::vector<double>& y) { std::ofstream o (std::string (argv[4]) + "/" + name + ".f64", std::ios::binary); o.write ((const char*) y.data(), (std::streamsize) (y.size() * 8)); };
        std::vector<double> y (x.size());
        auto full = [&] (const Schematic& sch, const char* name, int start)
        {
            auto c = build (sch); turn (*c); c->prepare (fs); c->warmUp(); for (int i = 0; i < start; ++i) c->process (0);
            for (size_t i = 0; i < x.size(); ++i) y[i] = c->process (x[i]);
            save (name, y); std::fprintf (stderr, "%s: %d ports, %d states, %ld failures\n", name, c->numPorts(), c->numStates(), c->failedSamples());
        };
        if (isChanged) { full (changed, "changed", settle); return 0; }
        full (s, "full", settle);
        full (s, "full_mains", settle + 128);        // the same amp, played 1.3 ms later in the mains cycle: a difference nobody would call an error
        {
            Split p (s, fs); turn (*p.pre); turn (*p.power); p.pre->applyControls(); p.power->applyControls();
            for (int i = 0; i < settle; ++i) p.process (0);
            for (size_t i = 0; i < x.size(); ++i) y[i] = p.process (x[i]);
            save ("split1", y); std::fprintf (stderr, "split1: %d + %d ports, %d + %d states, %ld + %ld failures, supply %.3f V\n", p.pre->numPorts(), p.power->numPorts(), p.pre->numStates(), p.power->numStates(), p.pre->failedSamples(), p.power->failedSamples(), p.above);
        }
        for (int block : { 128, 512 })
        {
            Split p (s, fs); turn (*p.pre); turn (*p.power); p.pre->applyControls(); p.power->applyControls();
            for (int i = 0; i < settle - 2 * block; ++i) p.process (0);      // the power amp meets the signal at the same point of the mains cycle as in the others
            Pipeline q (p, block, false);
            std::vector<double> z ((size_t) block), o ((size_t) block);
            q.process (z.data(), o.data());          // fills the pipe, so the output lines up with the others
            for (size_t i = 0; i + (size_t) block <= x.size(); i += (size_t) block) q.process (&x[i], i ? &y[i - (size_t) block] : o.data());
            save (block == 128 ? "split2" : "split2_512", y);      // the last block isn't written
        }
        return 0;
    }

    const int runs = argc > 4 ? std::atoi (argv[4]) : 5, block = argc > 5 ? std::atoi (argv[5]) : 128;
    auto full = build (s); full->prepare (fs); full->warmUp();
    Split one (s, fs), two (s, fs), lone (s, fs);
    std::vector<double> mid (x.size()), amps (x.size()), volts (x.size());
    for (size_t i = 0; i < x.size(); ++i) { const double v = volts[i] = lone.above; double sup; mid[i] = lone.preStep (x[i], v, amps[i]); lone.powerStep (mid[i], amps[i], sup); }
    std::printf ("%d-sample blocks at 96 kHz (%.2f ms), %.0f s of signal, per cent of real time. best mean of %d runs, median 99.9th percentile and median worst block\n", block, 1000 * block / fs, (double) x.size() / fs, runs);
    const char* names[] = { "full", "split, one core", "split, two cores", "  preamp alone", "  power amp alone" };
    for (int paced = 0; paced < 2; ++paced)
    {
        std::vector<Timing> r[5];
        Pipeline pipe (two, block, false);
        for (int k = 0; k < runs; ++k)               // interleaved, so that a busy moment doesn't land on one of them only
        {
            r[0].push_back (timeBlocks (x, block, fs, paced, [&] (const double* a, double* b) { for (int i = 0; i < block; ++i) b[i] = full->process (a[i]); }));
            r[1].push_back (timeBlocks (x, block, fs, paced, [&] (const double* a, double* b) { for (int i = 0; i < block; ++i) b[i] = one.process (a[i]); }));
            r[2].push_back (timeBlocks (x, block, fs, paced, [&] (const double* a, double* b) { pipe.process (a, b); }));
            if (paced) continue;
            r[3].push_back (timeBlocks (x, block, fs, false, [&] (const double* a, double* b) { const size_t o = (size_t) (a - x.data()); double c; for (int i = 0; i < block; ++i) b[i] = lone.preStep (a[i], volts[o + (size_t) i], c); }));
            r[4].push_back (timeBlocks (x, block, fs, false, [&] (const double* a, double* b) { const size_t o = (size_t) (a - x.data()); double c; for (int i = 0; i < block; ++i) b[i] = lone.powerStep (mid[o + (size_t) i], amps[o + (size_t) i], c); }));
        }
        std::printf ("%s\n", paced ? "one block per deadline, as a sound card asks for them" : "blocks back to back");
        for (int m = 0; m < (paced ? 3 : 5); ++m)
        {
            double best = 1e9; std::vector<double> p, w;
            for (auto& t : r[m]) { best = std::min (best, t.mean); p.push_back (t.p999); w.push_back (t.worst); }
            std::sort (p.begin(), p.end()); std::sort (w.begin(), w.end());
            std::printf ("  %-18s mean %6.1f   99.9%% %6.1f   worst %6.1f\n", names[m], best, p[p.size() / 2], w[w.size() / 2]);
        }
    }
    std::printf ("failures: full %ld, one core %ld + %ld, two cores %ld + %ld\n", full->failedSamples(), one.pre->failedSamples(), one.power->failedSamples(), two.pre->failedSamples(), two.power->failedSamples());
}
