// Every ready-made mod against the amp it is for. With an argument it also tells what each one does: solder_mod_tests tell [part of an amp's name]
#include "../core/Circuit.h"
#include "../core/Mods.h"
#include "../core/Variation.h"
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <set>
#include <sstream>
#include <thread>
using namespace solder;
static std::atomic<int> fails { 0 }, checks { 0 };
static std::mutex printing;
#define CHECK(c, ...) do { ++checks; if (! (c)) { ++fails; std::lock_guard hold_ (printing); std::printf ("FAIL line %d: ", __LINE__); std::printf (__VA_ARGS__); std::puts (""); } } while (0)
static std::string read (const std::filesystem::path& p) { std::ifstream i (p); std::stringstream ss; ss << i.rdbuf(); return ss.str(); }

/** What is connected to what, whatever the drawing looks like. */
static std::set<std::string> connections (const Schematic& s)
{
    const auto n = s.extractNets(); std::map<int, std::set<std::string>> nets;
    for (size_t i = 0; i < s.parts.size(); ++i) if (s.parts[i].type != PartType::Ground && s.parts[i].type != PartType::Label)
        for (size_t k = 0; k < n.pinNet[i].size(); ++k) nets[n.pinNet[i][k]].insert (s.parts[i].name + "." + std::to_string (k));
    std::set<std::string> r; for (auto& [id, pins] : nets) { std::string t = id == 0 ? "ground:" : ""; for (auto& p : pins) t += " " + p; r.insert (t); } return r;
}

struct Idle { bool ok = false; double hottest = 0, noise = 0; std::string part, error; };       // hottest: of what the tube may dissipate
static Idle idle (const Schematic& s)
{
    Idle r; std::vector<Diagnostic> dg; auto c = Circuit::build (s, dg); for (auto& d : dg) if (d.error) r.error += d.part + " " + d.message + "; ";
    if (! c || ! r.error.empty()) return r;
    c->prepare (48000); c->warmUp(); double lo = 1e9, hi = -1e9; for (int i = 0; i < 24000; ++i) { const double y = c->process (0); if (i > 12000) { lo = std::min (lo, y); hi = std::max (hi, y); } }
    std::vector<TubeReading> t; c->tubeReadings (t); for (auto& x : t) if (x.maxDissipation > 0 && x.dissipation / x.maxDissipation > r.hottest) { r.hottest = x.dissipation / x.maxDissipation; r.part = x.part; }
    r.noise = hi - lo; r.ok = std::isfinite (r.noise) && std::isfinite (r.hottest); return r;
}

/** Mods that only matter with a knob somewhere else than the amp comes with; their text says so. No setting: the switch, flipped. */
static const struct { const char *mod, *knob, *set; } elsewhere[] = { { "Less bass on rhythm (C26)", "Ultra", "" }, { "Drake mains transformer", "Master", "10" } };

int main (int argc, char** argv)
{
    const bool tell = argc > 1; const std::string only = argc > 2 ? argv[2] : "";
    std::vector<Mod> mods; std::string err; CHECK (parseMods (read (MODS_FILE), mods, err), "mods.txt: %s", err.c_str());
    for (auto* bad : { "for X", "mod A\nset R1", "mod A\nadd NOPE X 1 2", "mod A\nwire 1 2 3", "mod A\nremove @3", "mod A\nhello there" }) { std::vector<Mod> v; std::string e; CHECK (! parseMods (bad, v, e) && ! e.empty() && v.empty(), "took: %s", bad); }
    std::vector<Schematic> amps; for (auto& f : std::filesystem::directory_iterator (PRESET_DIR)) if (f.path().extension() == ".solder") { Schematic s; std::string e; CHECK (Schematic::fromText (read (f.path()), s, e), "%s", e.c_str()); amps.push_back (std::move (s)); }
    std::vector<const Schematic*> list; for (auto& a : amps) list.push_back (&a);
    std::set<std::string> titles; for (auto& a : amps) titles.insert (a.title);
    for (auto& m : mods) { CHECK (! m.about.empty() && ! m.source.empty() && m.link.rfind ("https://", 0) == 0 && ! m.changes.empty() && ! m.amps.empty(), "%s: something is missing", m.name.c_str()); for (auto& a : m.amps) CHECK (titles.count (a), "%s: no amp called %s", m.name.c_str(), a.c_str()); }

    std::atomic<size_t> next { 0 };
    auto work = [&]
    {
        for (size_t at; (at = next++) < amps.size();)
        {
            const auto& amp = amps[at]; const char* title = amp.title.c_str(); std::vector<const Mod*> mine; for (auto& m : mods) if (m.isFor (amp)) mine.push_back (&m);
            if (mine.empty() || amp.title.find (only) == std::string::npos) continue;
            const auto stock = amp.toText(); const auto sound = testPhrase (amp); const auto quiet = idle (amp); const auto was = connections (amp); std::string report = "\n" + amp.title + "\n";
            auto everything = amp; std::vector<const Mod*> in; std::set<std::string> names;
            for (auto* m : mine)
            {
                const char* name = m->name.c_str(); std::string why; CHECK (names.insert (m->name).second, "%s has two mods called %s", title, name);
                CHECK (! m->isIn (amp, amp), "%s: %s is in from the start", title, name);
                for (auto& l : m->lines (amp)) CHECK (l.part == "Wiring" || l.from != l.to, "%s: %s changes nothing at %s", title, name, l.part.c_str());
                auto s = amp; CHECK (m->apply (s, amp, why), "%s: %s: %s", title, name, why.c_str()); CHECK (m->isIn (s, amp), "%s: %s isn't in after applying it", title, name);
                CHECK (findOriginal (s, list) == &amp, "%s with %s isn't recognised", title, name); { auto t = s; t.title = "Mine"; CHECK (findOriginal (t, list) == &amp, "%s with %s under another name isn't recognised", title, name); }
                for (auto* o : mine) if (o != m) CHECK (! o->isIn (s, amp), "%s: %s is a part of %s", title, o->name.c_str(), name);
                { Schematic again; std::string e; CHECK (Schematic::fromText (s.toText(), again, e) && m->isIn (again, amp), "%s: %s is lost when saved", title, name); }
                { auto back = s; CHECK (m->takeOut (back, amp, why) && back.toText() == stock, "%s: taking out %s doesn't give the amp back", title, name); }
                // Every end of what was added goes somewhere
                const auto nets = s.extractNets(); std::map<int, int> pins; for (auto& p : nets.pinNet) for (int n : p) ++pins[n];
                for (size_t i = 0; i < s.parts.size(); ++i) if (amp.findPart (s.parts[i].name) < 0) for (int n : nets.pinNet[i]) CHECK (n == 0 || pins[n] > 1, "%s: %s leaves %s hanging", title, name, s.parts[i].name.c_str());
                const auto q = idle (s); CHECK (q.ok, "%s: %s doesn't build: %s", title, name, q.error.c_str());
                CHECK (q.hottest < std::max (1.0, quiet.hottest * 1.05), "%s: %s runs %s at %.0f %%", title, name, q.part.c_str(), 100 * q.hottest);
                CHECK (q.noise < std::max (0.05, 4 * quiet.noise), "%s: %s makes %.2f V by itself (%.2f before)", title, name, q.noise, quiet.noise);
                const auto y = testPhrase (s); const auto d = compareSound (sound, y); bool finite = ! y.empty(); for (float v : y) finite = finite && std::isfinite (v); CHECK (finite, "%s: %s breaks the sound", title, name);
                double heard = d.esr;
                for (auto& w : elsewhere) if (m->name == w.mod) { auto a = amp, b = s; for (auto* x : { &a, &b }) for (auto& p : x->parts) if (p.get ("knob") == w.knob) p.params["set"] = *w.set ? w.set : p.get ("set") == "open" ? "closed" : "open"; heard = std::max (heard, compareSound (testPhrase (a), testPhrase (b)).esr); }
                const bool quietly = m->name == "Slower tremolo" || m->name == "Cooler bias"; CHECK (quietly || heard > 0.002, "%s: %s can't be heard (%.5f)", title, name, heard);
                char line[200]; std::snprintf (line, sizeof line, "  %-32s difference %.4f  level %+5.1f dB  hottest %3.0f %% (%3.0f)  idle %.3f V (%.3f)\n", name, d.esr, d.levelDb, 100 * q.hottest, 100 * quiet.hottest, q.noise, quiet.noise); report += line;
                if (heard > d.esr) { std::snprintf (line, sizeof line, "      %.4f with its knob turned\n", heard); report += line; }
                if (tell) { bool wiring = false; for (auto& c : m->changes) wiring = wiring || c.kind >= Mod::Change::add || (c.kind == Mod::Change::remove && c.part.empty()); if (wiring) { const auto now = connections (s); for (auto& x : was) if (! now.count (x)) report += "      -" + x + "\n"; for (auto& x : now) if (! was.count (x)) report += "      +" + x + "\n"; } }
                bool clash = false; for (auto* o : in) clash = clash || o->clashesWith (*m); if (! clash) { CHECK (m->apply (everything, amp, why), "%s: %s after the others: %s", title, name, why.c_str()); in.push_back (m); }
            }
            // All that go together at once, taken out in the order they went in
            for (auto* m : in) CHECK (m->isIn (everything, amp), "%s: %s is gone when all are in", title, m->name.c_str());
            { const auto q = idle (everything); CHECK (q.ok, "%s with everything: %s", title, q.error.c_str()); char line[120]; std::snprintf (line, sizeof line, "  all %d together: hottest %.0f %%, idle %.3f V\n", (int) in.size(), 100 * q.hottest, q.noise); report += line; }
            for (auto* m : in) { std::string why; CHECK (m->takeOut (everything, amp, why), "%s", why.c_str()); } CHECK (connections (everything) == was && everything.parts.size() == amp.parts.size() && everything.wires.size() == amp.wires.size(), "%s isn't itself again after all mods", title);
            if (tell) { std::lock_guard l (printing); std::fputs (report.c_str(), stdout); }
        }
    };
    std::vector<std::thread> crew; for (unsigned i = 0; i < std::max (1u, std::min (4u, std::thread::hardware_concurrency())); ++i) crew.emplace_back (work); for (auto& t : crew) t.join();

    // An amp changed by hand
    {
        const Schematic* a = nullptr; for (auto& x : amps) if (x.title == "Marshall JCM800 2203") a = &x; const Mod *bright = nullptr, *hot = nullptr, *cold = nullptr, *third = nullptr;
        for (auto& m : mods) if (a && m.isFor (*a)) { if (m.name == "Bright cap off") bright = &m; if (m.name == "Hotter second stage") hot = &m; if (m.name == "Soldano clipper") cold = &m; if (m.name == "Extra gain in the third stage") third = &m; }
        CHECK (a && bright && hot && cold && third, "the 2203's mods");
        if (a && bright && hot && cold && third)
        {
            CHECK (hot->clashesWith (*cold) && cold->clashesWith (*hot) && ! hot->clashesWith (*bright), "clashes"); std::string why;
            auto s = *a; const auto r6 = (size_t) s.findPart ("R6"); s.parts[r6].params["value"] = "4700"; CHECK (hot->isIn (s, *a), "4700 is 4.7k");
            s = *a; s.parts.erase (s.parts.begin() + (long) r6); const auto before = s.toText(); CHECK (! hot->apply (s, *a, why) && why.find ("R6") != std::string::npos && s.toText() == before, "a mod for a deleted part");
            s = *a; Part own = a->parts[(size_t) a->findPart ("C5")]; own.name = "C90"; own.x = 300; s.parts.push_back (own); CHECK (! third->apply (s, *a, why) && ! third->isIn (s, *a), "a name that's taken");
            Schematic empty; empty.title = "New"; CHECK (findOriginal (empty, list) == nullptr, "an empty drawing has no original");
        }
    }
    // The Drake mains transformers against what is published: volts at rest, and how far they drop flat out (100 W) or for each ampere drawn (50 W)
    for (const auto& q : { std::pair { "Marshall JCM800 2203", 490.0 }, std::pair { "Marshall 1959 Slash S.I.R. #34/#36", 490.0 }, std::pair { "Marshall 1987 50 W Plexi", 420.0 } })
        for (auto& a : amps) if (a.title == q.first) for (auto& m : mods) if (m.name == "Drake mains transformer" && m.isFor (a))
        {
            auto s = a; std::string why; CHECK (m.apply (s, a, why), "%s", why.c_str()); const bool big = q.second > 450; size_t ht = 0; while (ht + 1 < s.parts.size() && ! (s.parts[ht].type == PartType::Label && s.parts[ht].get ("value") == "HT1")) ++ht;
            auto volts = [&] (const Schematic& x, double in, double* amps) { std::vector<Diagnostic> dg; auto c = Circuit::build (x, dg); CHECK (c != nullptr, "%s doesn't build", q.first); if (! c) return 0.0; c->prepare (96000); c->warmUp(); const int net = c->netlist().pinNet[ht][0]; double v = 0; const int n = 96000; for (int i = 0; i < n; ++i) { c->process (in * std::sin (i * 0.0144)); if (i >= n / 2) v += c->probe (net) / (n - n / 2); } if (amps) { *amps = 0; std::vector<TubeReading> t; c->tubeReadings (t); for (auto& r : t) if (r.maxDissipation > 10) *amps += r.plateAmps + r.screenAmps; } return v; };
            double rest = 0; const double v = volts (s, 0, &rest); CHECK (std::abs (v - q.second) < 8, "%s: %g V at rest, published %g", q.first, v, q.second);
            if (big) { const double drop = v - volts (s, 1, nullptr); std::printf ("%s with the Drake: %.0f V, drops %.0f V\n", q.first, v, drop); CHECK (drop > 78 && drop < 92, "%s drops %g V, published 80 to 90", q.first, drop); continue; }
            Part r, n = s.parts[ht], g; r.type = PartType::Resistor; r.name = "RLOAD"; r.x = r.y = 900; r.params["value"] = "1760"; n.x = r.pin (0).x; n.y = r.pin (0).y; g.type = PartType::Ground; g.name = "GND"; g.x = r.pin (1).x; g.y = r.pin (1).y; for (auto* x : { &r, &n, &g }) s.parts.push_back (*x);
            double now = 0; const double w = volts (s, 0, &now), ohms = (v - w) / (w / 1760 + now - rest); std::printf ("%s with the Drake: %.0f V, %.0f ohm\n", q.first, v, ohms); CHECK (std::abs (ohms / 176 - 1) < 0.1, "%s: supply of %g ohm, measured 176", q.first, ohms);
        }

    std::printf ("%d mods, %d checks, %d failures\n", (int) mods.size(), checks.load(), fails.load()); return fails ? 1 : 0;
}
