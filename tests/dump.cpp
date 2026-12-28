// solder-dump: runs a test tone through an amp and writes chosen nets as raw doubles.
#include "../core/Circuit.h"
#include <cstdio>
#include <cmath>
#include <fstream>
#include <sstream>
#include <cstring>
using namespace solder;
int main (int argc, char** argv) // file amp freq seconds fs [knob=val] [net=name|part.pinindex]
{
    std::ifstream f (argv[1]); std::stringstream ss; ss << f.rdbuf(); Schematic s; std::string err; Schematic::fromText (ss.str(), s, err);
    std::vector<Diagnostic> dg; auto c = Circuit::build (s, dg); if (! c) return 1;
    double amp = atof (argv[2]), fr = atof (argv[3]), sec = atof (argv[4]), fs = atof (argv[5]); std::vector<int> nets;
    for (int i = 6; i < argc; ++i) { std::string a = argv[i]; auto e = a.find ('='); auto k = a.substr (0, e), v = a.substr (e + 1);
        if (k == "net") { auto d = v.find ('.'); nets.push_back (c->netlist().pinNet[(size_t) s.findPart (v.substr (0, d))][(size_t) atoi (v.substr (d + 1).c_str())]); }
        else for (size_t q = 0; q < c->controls().size(); ++q) if (c->controls()[q].label == k) c->setControl ((int) q, atof (v.c_str()) / 10); }
    c->prepare (fs); c->warmUp (12);
    std::vector<double> o;
    for (int i = 0; i < (int) (sec * fs); ++i) { o.push_back (c->process (amp * std::sin (2 * M_PI * fr * i / fs))); for (int n : nets) o.push_back (c->probe (n)); }
    fwrite (o.data(), 8, o.size(), stdout);
}
