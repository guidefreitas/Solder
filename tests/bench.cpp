// solder-bench: loads an amp file, warms it up, prints operating point, gain, power and CPU use.
#include "../core/SplitCircuit.h"
#include "../core/Units.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <fstream>
#include <sstream>
using namespace solder;
static double now() { return std::chrono::duration<double> (std::chrono::steady_clock::now().time_since_epoch()).count(); }
int main (int argc, char** argv)
{
    if (argc < 2) { std::puts ("usage: solder-bench file.solder [-nets] [-split] [Knob=0..10 ...]"); return 1; }
    std::ifstream f (argv[1]); std::stringstream ss; ss << f.rdbuf();
    Schematic s; std::string err;
    if (! Schematic::fromText (ss.str(), s, err)) { std::printf ("error: %s\n", err.c_str()); return 1; }
    std::vector<Diagnostic> dg;
    bool split = false; for (int i = 2; i < argc; ++i) split = split || ! std::strcmp (argv[i], "-split");
    if (split && ! canSplit (s)) std::puts ("this amp can't be split");
    const auto nets = s.extractNets();
    auto c = SplitCircuit::build (s, split, dg);
    for (auto& d : dg) std::printf ("%s %s: %s\n", d.error ? "ERROR" : "warning", d.part.c_str(), d.message.c_str());
    if (! c) return 1;
    const double fs = 96000;
    for (int i = 2; i < argc; ++i) if (auto* e = std::strchr (argv[i], '='))
        for (size_t k = 0; k < c->controls().size(); ++k) if (c->controls()[k].label == std::string (argv[i], (size_t) (e - argv[i]))) c->setControl ((int) k, std::atof (e + 1) / 10);
    c->prepare (fs);
    double t0 = now(); c->warmUp(); 
    std::printf ("%s  nets %d  warm-up %.0f ms (failures %ld)\n", c->isSplit() ? "split" : "full", c->numNodes(), 1000 * (now() - t0), c->failedSamples());
    std::vector<double> v ((size_t) c->numNodes()), avg (v.size(), 0.0);
    const int N = (int) fs / 2;
    for (int i = 0; i < N; ++i) { c->process (0); c->nodeVoltages (v.data()); for (size_t k = 0; k < v.size(); ++k) avg[k] += v[k] / N; }
    if (argc > 2 && ! std::strcmp (argv[2], "-nets"))
        for (size_t n = 0; n < v.size(); ++n) { std::printf ("%-6s %8.2f V :", nets.netNames[n].c_str(), avg[n]); for (size_t p = 0; p < s.parts.size(); ++p) for (size_t k = 0; k < nets.pinNet[p].size(); ++k) if (nets.pinNet[p][k] == (int) n && s.parts[p].type != PartType::Label && s.parts[p].type != PartType::Ground) std::printf (" %s.%s", s.parts[p].name.c_str(), partDef (s.parts[p].type).pins[k].name); std::puts (""); }
    for (size_t p = 0; p < s.parts.size(); ++p) if (s.parts[p].type == PartType::Triode || s.parts[p].type == PartType::Pentode) { auto& n = nets.pinNet[p]; std::printf ("  %-4s plate %7.1f  grid %7.2f  cathode %7.2f", s.parts[p].name.c_str(), avg[(size_t) n[0]], avg[(size_t) n[1]], avg[(size_t) n[2]]); if (n.size() > 3) std::printf ("  screen %.1f", avg[(size_t) n[3]]); std::puts (""); }
    for (size_t n = 0; n < v.size(); ++n) { auto& nm = nets.netNames[n]; if (nm[0] != 'n' && nm != "0") std::printf ("  %s %.1f", nm.c_str(), avg[n]); } std::puts ("");
    std::vector<TubeReading> tr; c->tubeReadings (tr); for (auto& t : tr) std::printf ("  %s %.2f mA %.2f W;", t.part.c_str(), t.plateAmps * 1000, t.dissipation); std::puts ("");
    for (double a : { 0.0, 0.01, 0.1, 0.5 })
    {
        c->prepare (fs);
        double w = 2 * M_PI * 440 / fs, re = 0, im = 0, sq = 0, pk = 0; const int M = (int) fs;
        for (int i = 0; i < M / 5; ++i) c->process (a * std::sin (w * i));
        double worst = 0; t0 = now(); double tb = t0;
        for (int i = 0; i < M; ++i) { double y = c->process (a * std::sin (w * (i + M / 5))); sq += y * y; pk = std::max (pk, std::abs (y)); re += y * std::cos (w * (i + M/5)); im += y * std::sin (w * (i + M/5)); if (i % 128 == 127) { double t = now(); worst = std::max (worst, (t - tb) / (128 / fs)); tb = t; } }
        double el = now() - t0, rms = std::sqrt (sq / M), fund = std::sqrt (re * re + im * im) * 2 / M / std::sqrt (2.0);
        std::printf ("  in %.2f Vpk -> %6.3f Vrms (%5.2f W/8ohm) pk %6.2f  THD+N %5.1f%%  CPU %5.1f%% of real time @96k (worst 128-block %.0f%%), failures %ld\n", a, rms, rms * rms / 8, pk, a > 0 ? 100 * std::sqrt (std::max (0.0, rms * rms - fund * fund)) / rms : 0, 100 * el, 100 * worst, c->failedSamples());
    }
}
