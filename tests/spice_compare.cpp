// solder-spice: warms the amp up, writes an ngspice deck starting from that exact state, and writes the engine's own
// output for the same stimulus. tests/compare_spice.py runs ngspice and compares.
#include "../core/Circuit.h"
#include "../core/Spice.h"
#include <fstream>
#include <sstream>
#include <cmath>
#include <cstdio>
using namespace solder;
int main (int argc, char** argv)   // amp-file amplitude freq seconds fs outprefix [Knob=0..10]
{
    if (argc < 7) return 1;
    std::ifstream f (argv[1]); std::stringstream ss; ss << f.rdbuf(); Schematic s; std::string err;
    if (! Schematic::fromText (ss.str(), s, err)) { std::puts (err.c_str()); return 1; }
    std::vector<Diagnostic> dg; auto c = Circuit::build (s, dg); if (! c) return 1;
    const double a = std::atof (argv[2]), fr = std::atof (argv[3]), T = std::atof (argv[4]), fs = std::atof (argv[5]);
    std::map<std::string, double> ctl;
    for (size_t k = 0; k < c->controls().size(); ++k) { double v = c->controls()[k].defaultValue; for (int i = 7; i < argc; ++i) { std::string q = argv[i]; auto e = q.find ('='); if (c->controls()[k].label == q.substr (0, e)) v = std::atof (q.c_str() + e + 1) / 10; } c->setControl ((int) k, v); ctl[c->controls()[k].partName] = v; }
    c->prepare (fs); c->warmUp (15);
    auto st = c->electricalState();
    SpiceOptions o; o.initialState = &st; o.controls = &ctl; o.mainsPhase = c->mainsPhase();
    std::ostringstream in, an; in.precision (12); in << "SIN(0 " << a << " " << fr << ")"; an << ".tran 2u " << T << " 0 2u";
    o.inputSource = in.str(); o.analysis = an.str();
    std::ofstream (std::string (argv[6]) + ".cir") << exportSpice (s, o);
    std::ofstream out (std::string (argv[6]) + ".txt"); out.precision (10);
    for (int i = 1; i <= (int) (T * fs); ++i) out << i / fs << " " << c->process (a * std::sin (2 * M_PI * fr * i / fs)) << "\n";
}
