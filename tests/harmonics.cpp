// solder-harmonics: the overtones each amp adds to a pure tone, as it opens from the menu.
//   solder_harmonics [-hz 220] [-in 0.02,0.1,0.5] file.solder ...
// One tab-separated line per amp and input level (volts, peak): output in volts, total distortion in %, 2nd to 7th harmonic in dB below the tone.
#include "../core/SplitCircuit.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
using namespace solder;
int main (int argc, char** argv)
{
    double hz = 220; std::vector<double> levels { 0.02, 0.1, 0.5 }; std::puts ("amp\tin V\tout Vrms\ttotal %\t2nd\t3rd\t4th\t5th\t6th\t7th\tfailed");
    for (int a = 1; a < argc; ++a)
    {
        if (! std::strcmp (argv[a], "-hz") && a + 1 < argc) { hz = std::atof (argv[++a]); continue; }
        if (! std::strcmp (argv[a], "-in") && a + 1 < argc) { levels.clear(); std::stringstream l (argv[++a]); for (std::string v; std::getline (l, v, ',');) levels.push_back (std::atof (v.c_str())); continue; }
        std::ifstream f (argv[a]); std::stringstream ss; ss << f.rdbuf(); Schematic s; std::string err; std::vector<Diagnostic> dg;
        if (! Schematic::fromText (ss.str(), s, err)) { std::printf ("%s\t%s\n", argv[a], err.c_str()); return 1; }
        auto c = SplitCircuit::build (s, false, dg); if (! c) { std::printf ("%s\tcan't be built\n", argv[a]); return 1; }
        std::string name = argv[a]; name = name.substr (name.find_last_of ('/') + 1); name = name.substr (0, name.find (".solder"));
        const double fs = 96000, w = 2 * M_PI * hz / fs; const int settle = (int) (0.6 * fs), n = (int) (0.5 * fs);
        for (double in : levels)
        {
            c->prepare (fs); c->warmUp(); for (int i = 0; i < settle; ++i) c->process (in * std::sin (w * i));
            double re[8] = {}, im[8] = {}; for (int i = 0; i < n; ++i) { const double y = c->process (in * std::sin (w * (settle + i))) * (1 - std::cos (2 * M_PI * i / n)); for (int k = 1; k < 8; ++k) { re[k] += y * std::cos (k * w * i); im[k] += y * std::sin (k * w * i); } }
            double m[8], t = 0; for (int k = 1; k < 8; ++k) { m[k] = std::hypot (re[k], im[k]) * 2 / n; if (k > 1) t += m[k] * m[k]; }
            std::printf ("%s\t%g\t%.4f\t%.2f", name.c_str(), in, m[1] / std::sqrt (2.0), 100 * std::sqrt (t) / m[1]); for (int k = 2; k < 8; ++k) std::printf ("\t%.1f", 20 * std::log10 (m[k] / m[1] + 1e-9)); std::printf ("\t%ld\n", c->failedSamples()); std::fflush (stdout);
        }
    }
}
