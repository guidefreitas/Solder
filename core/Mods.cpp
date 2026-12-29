#include "Mods.h"
#include "Units.h"
#include <algorithm>
#include <sstream>

namespace solder {

std::string mainSetting (PartType t)
{
    for (auto& p : partDef (t).params) { const std::string k (p.key); if (k == "value" || k == "model" || k == "zp" || k == "re" || k == "decay" || k == "fs" || k == "rs" || k == "rlit") return k; }
    return {};
}

static bool same (const std::string& a, const std::string& b) { double x = 0, y = 0; return a == b || (parseValue (a, x) && parseValue (b, y) && std::abs (x - y) <= 1e-9 * std::abs (x) && (x != 0 || y == 0)); }
static bool same (const std::string& key, const std::string& a, const std::string& b) { return key == "model" ? a == b : same (a, b); }       // 12AX7 isn't a number
static bool same (const Wire& a, const Wire& b) { return (a.x1 == b.x1 && a.y1 == b.y1 && a.x2 == b.x2 && a.y2 == b.y2) || (a.x1 == b.x2 && a.y1 == b.y2 && a.x2 == b.x1 && a.y2 == b.y1); }
static bool unnamed (PartType t) { return t == PartType::Ground || t == PartType::Label; }
static int find (const Schematic& s, const Mod::Change& c)
{
    if (c.kind == Mod::Change::add && ! unnamed (c.added.type)) return s.findPart (c.added.name);
    if (! c.part.empty()) return s.findPart (c.part);
    const bool adding = c.kind == Mod::Change::add; const Point at = adding ? Point { c.added.x, c.added.y } : c.at;
    for (size_t i = 0; i < s.parts.size(); ++i) { auto& p = s.parts[i]; if (unnamed (p.type) && p.x == at.x && p.y == at.y && (! adding || (p.type == c.added.type && p.get ("value") == c.added.get ("value")))) return (int) i; }
    return -1;
}
static std::vector<Wire>::iterator find (std::vector<Wire>& w, const Wire& x) { return std::find_if (w.begin(), w.end(), [&] (auto& y) { return same (x, y); }); }
static bool has (const Schematic& s, const Wire& x) { return std::any_of (s.wires.begin(), s.wires.end(), [&] (auto& y) { return same (x, y); }); }
static std::string nameOf (const Mod::Change& c) { return ! c.part.empty() ? c.part : c.kind == Mod::Change::add && ! unnamed (c.added.type) ? c.added.name : std::string(); }

bool Mod::isFor (const Schematic& o) const { return std::find (amps.begin(), amps.end(), o.title) != amps.end(); }

bool Mod::isIn (const Schematic& s, const Schematic& original) const
{
    for (auto& c : changes)
    {
        const int i = c.kind == Change::wire || c.kind == Change::cut ? -1 : find (s, c);
        switch (c.kind)
        {
            case Change::set: if (i < 0 || ! same (c.key, s.parts[(size_t) i].get (c.key), c.value)) return false; break;
            case Change::remove:
                if (i < 0) break;
                if (const int o = find (original, c); ! c.part.empty() || (o >= 0 && s.parts[(size_t) i].get ("value") == original.parts[(size_t) o].get ("value"))) return false;       // a label may have made way for another
                break;
            case Change::add: { if (i < 0 || s.parts[(size_t) i].type != c.added.type) return false; const auto k = mainSetting (c.added.type); if (! k.empty() && ! same (k, s.parts[(size_t) i].get (k), c.added.get (k))) return false; break; }
            case Change::wire: if (! has (s, c.w)) return false; break;
            case Change::cut: if (has (s, c.w)) return false; break;
        }
    }
    return ! changes.empty();
}

bool Mod::apply (Schematic& into, const Schematic&, std::string& why) const
{
    Schematic s = into;
    for (auto& c : changes)          // first what goes, then what comes: a new label can take an old one's place
    {
        if (c.kind == Change::remove) { const int i = find (s, c); if (i < 0) { why = (c.part.empty() ? "A connection" : c.part) + " isn't there any more."; return false; } s.parts.erase (s.parts.begin() + i); }
        if (c.kind == Change::cut) { const auto w = find (s.wires, c.w); if (w == s.wires.end()) { why = "The wiring there has been changed."; return false; } s.wires.erase (w); }
    }
    for (auto& c : changes)
    {
        if (c.kind == Change::set) { const int i = find (s, c); if (i < 0) { why = c.part + " isn't there any more."; return false; } s.parts[(size_t) i].params[c.key] = c.value; }
        if (c.kind == Change::add) { if (find (s, c) >= 0) { why = "There is already a part called " + c.added.name + "."; return false; } s.parts.push_back (c.added); }
        if (c.kind == Change::wire && ! has (s, c.w)) s.wires.push_back (c.w);
    }
    into = std::move (s); return true;
}

bool Mod::takeOut (Schematic& from, const Schematic& original, std::string& why) const
{
    Schematic s = from;
    for (auto& c : changes)
    {
        if (c.kind == Change::add) if (const int i = find (s, c); i >= 0) s.parts.erase (s.parts.begin() + i);
        if (c.kind == Change::wire) if (const auto w = find (s.wires, c.w); w != s.wires.end()) s.wires.erase (w);
    }
    struct Back { int at; Part p; }; std::vector<Back> back; std::vector<std::pair<int, Wire>> wires;
    for (auto& c : changes)
    {
        if (c.kind == Change::cut) for (size_t k = 0; k < original.wires.size(); ++k) if (same (original.wires[k], c.w)) wires.push_back ({ (int) k, original.wires[k] });
        if (c.kind != Change::set && c.kind != Change::remove) continue;
        const int o = find (original, c), i = find (s, c); if (o < 0) { why = "The original has no " + c.part + "."; return false; }
        const auto& was = original.parts[(size_t) o];
        if (c.kind == Change::remove) { if (i < 0) back.push_back ({ o, was }); continue; }
        if (i < 0) continue;            // deleted since
        if (const auto v = was.params.find (c.key); v != was.params.end()) s.parts[(size_t) i].params[c.key] = v->second; else s.parts[(size_t) i].params.erase (c.key);
    }
    // In their old order, so that taking everything out gives exactly the drawing it was
    std::sort (back.begin(), back.end(), [] (auto& a, auto& b) { return a.at < b.at; }); std::sort (wires.begin(), wires.end(), [] (auto& a, auto& b) { return a.first < b.first; });
    for (auto& b : back) s.parts.insert (s.parts.begin() + std::min (b.at, (int) s.parts.size()), b.p);
    for (auto& w : wires) if (! has (s, w.second)) s.wires.insert (s.wires.begin() + std::min (w.first, (int) s.wires.size()), w.second);
    from = std::move (s); return true;
}

bool Mod::clashesWith (const Mod& o) const
{
    for (auto& a : changes) for (auto& b : o.changes)
    {
        const bool wa = a.kind == Change::wire || a.kind == Change::cut, wb = b.kind == Change::wire || b.kind == Change::cut; if (wa != wb) continue;
        if (wa) { if (same (a.w, b.w)) return true; continue; }
        const auto na = nameOf (a), nb = nameOf (b); if (! na.empty() && na == nb && (a.kind != Change::set || b.kind != Change::set || a.key == b.key)) return true;
        if (na.empty() && nb.empty()) { const Point pa = a.kind == Change::add ? Point { a.added.x, a.added.y } : a.at, pb = b.kind == Change::add ? Point { b.added.x, b.added.y } : b.at; if (pa == pb) return true; }
    }
    return false;
}

std::vector<Mod::Line> Mod::lines (const Schematic& original) const
{
    std::vector<Line> r; bool wiring = false;
    for (auto& c : changes)
    {
        const auto n = nameOf (c); if (n.empty()) { wiring = true; continue; }
        if (c.kind == Change::add) { r.push_back ({ n, "", c.added.get (mainSetting (c.added.type)) }); continue; }
        const int o = original.findPart (n); if (o < 0) continue; auto& p = original.parts[(size_t) o];
        if (c.kind == Change::remove) r.push_back ({ n, p.get (mainSetting (p.type)), "" }); else r.push_back ({ n, p.get (c.key), c.value });
    }
    if (wiring) r.push_back ({ "Wiring", "", "" });
    return r;
}

std::vector<const Mod*> modsIn (const std::vector<Mod>& all, const Schematic& s, const Schematic& original) { std::vector<const Mod*> r; for (auto& m : all) if (m.isFor (original) && m.isIn (s, original)) r.push_back (&m); return r; }
Schematic withoutMods (const std::vector<Mod>& all, const Schematic& from, const Schematic& original) { auto s = from; std::string why; for (auto* m : modsIn (all, from, original)) m->takeOut (s, original, why); return s; }
bool putIn (const Mod& m, const std::vector<Mod>& all, Schematic& into, const Schematic& original, std::string& why)
{
    auto s = into; for (auto* o : modsIn (all, into, original)) if (o != &m && o->clashesWith (m)) if (! o->takeOut (s, original, why)) return false;
    if (! m.apply (s, original, why)) return false; into = std::move (s); return true;
}

bool parseMods (const std::string& text, std::vector<Mod>& out, std::string& err)
{
    std::istringstream in (text); std::string line; int ln = 0; std::vector<Mod> v;
    auto fail = [&] (const std::string& m) { err = "Line " + std::to_string (ln) + ": " + m; return false; };
    while (std::getline (in, line))
    {
        ++ln; if (! line.empty() && line.back() == '\r') line.pop_back(); if (line.empty() || line[0] == '#') continue;
        const auto sp = line.find (' '); const std::string key = line.substr (0, sp), rest = sp == std::string::npos ? "" : line.substr (sp + 1);
        if (key == "mod") { v.push_back ({}); v.back().name = rest; continue; }
        if (v.empty() || rest.empty()) return fail ("unexpected \"" + line + "\"");
        auto& m = v.back(); Mod::Change c; std::istringstream words (rest);
        if (key == "for") { m.amps.push_back (rest); continue; }
        if (key == "about") { m.about = rest; continue; }
        if (key == "source") { m.source = rest; continue; }
        if (key == "link") { m.link = rest; continue; }
        if (key == "set") { c.kind = Mod::Change::set; std::string val; if (! (words >> c.part >> val)) return fail ("set needs a part and a value"); const auto e = val.find ('='); c.key = e == std::string::npos ? "value" : val.substr (0, e); c.value = e == std::string::npos ? val : val.substr (e + 1); }
        else if (key == "remove") { c.kind = Mod::Change::remove; if (rest[0] != '@') c.part = rest; else { char comma = 0; words.get(); if (! (words >> c.at.x >> comma >> c.at.y) || comma != ',') return fail ("bad place"); } }
        else if (key == "wire" || key == "cut") { c.kind = key == "cut" ? Mod::Change::cut : Mod::Change::wire; if (! (words >> c.w.x1 >> c.w.y1 >> c.w.x2 >> c.w.y2)) return fail ("bad wire"); }
        else if (key == "add") { Schematic one; std::string e; if (! Schematic::fromText ("solder 1\npart " + rest, one, e) || one.parts.size() != 1) return fail (e); c.kind = Mod::Change::add; c.added = one.parts[0]; }
        else return fail ("unknown entry \"" + key + "\"");
        m.changes.push_back (std::move (c));
    }
    out = std::move (v); return true;
}

const Schematic* findOriginal (const Schematic& s, const std::vector<const Schematic*>& amps)
{
    for (auto* a : amps) if (a->title == s.title) return a;
    const Schematic* best = nullptr; size_t most = 0;
    for (auto* a : amps)
    {
        size_t shared = 0; for (auto& p : a->parts) for (auto& q : s.parts) if (q.type == p.type && q.name == p.name && q.x == p.x && q.y == p.y && same (mainSetting (p.type), q.get (mainSetting (q.type)), p.get (mainSetting (p.type)))) { ++shared; break; }
        if (shared * 10 >= a->parts.size() * 9 && shared > most && ! a->parts.empty()) { most = shared; best = a; }
    }
    return best;
}

} // namespace solder
