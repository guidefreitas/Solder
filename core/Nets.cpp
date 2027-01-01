#include "Nets.h"
#include "Units.h"
#include <algorithm>
#include <climits>
#include <cmath>
#include <queue>
#include <set>
#include <sstream>

namespace solder {

// ---------------------------------------------------------------------------------------------- Words
std::string pinName (const PartDef& d, size_t k) { std::string n = d.pins[k].name; std::replace (n.begin(), n.end(), ' ', '_'); return n; }

static std::string quoted (const std::string& s)
{
    if (! s.empty() && s.find_first_of (" \"\\\n\t=#") == std::string::npos) return s;
    std::string r = "\""; for (char c : s) { if (c == '"' || c == '\\') r += '\\'; if (c == '\n') r += "\\n"; else r += c; } return r + "\"";
}
/** Words of a line, with quotes taken off. ended: false when a quote is never closed. */
static std::vector<std::string> words (const std::string& line, bool& ended)
{
    std::vector<std::string> r; std::string cur; bool inQ = false, any = false;
    for (size_t i = 0; i < line.size(); ++i)
    {
        const char c = line[i];
        if (inQ) { if (c == '\\' && i + 1 < line.size()) { const char d = line[++i]; cur += d == 'n' ? '\n' : d; } else if (c == '"') inQ = false; else cur += c; }
        else if (c == '"') { inQ = true; any = true; }
        else if (c == '#' && cur.empty() && ! any) break;
        else if (c == ' ' || c == '\t' || c == '\r') { if (any || ! cur.empty()) r.push_back (cur); cur.clear(); any = false; }
        else cur += c;
    }
    if (any || ! cur.empty()) r.push_back (cur);
    ended = ! inQ; return r;
}
static bool isGround (const std::string& n) { return n == "0" || n == "GND" || n == "gnd" || n == "Gnd" || n == "ground"; }

std::string toNets (const Schematic& s)
{
    std::ostringstream o; const auto n = s.extractNets();
    o << "title " << quoted (s.title) << "\nkind " << (s.pedal ? "pedal" : s.rack ? "rack" : "amp") << "\n"; if (! s.pedal && ! s.rack && s.cab >= 0) o << "cab " << s.cab << "\n";
    for (size_t i = 0; i < s.parts.size(); ++i)
    {
        const auto& p = s.parts[i]; if (p.type == PartType::Ground || p.type == PartType::Label) continue; const auto& d = partDef (p.type);
        o << "part " << d.id << " " << quoted (p.name); for (size_t k = 0; k < d.pins.size(); ++k) o << " " << pinName (d, k) << "=" << quoted (n.netNames[(size_t) n.pinNet[i][k]]);
        for (auto& q : d.params) if (auto it = p.params.find (q.key); it != p.params.end() && ! it->second.empty()) o << " " << q.key << "=" << quoted (it->second);
        o << "\n";
    }
    return o.str();
}

bool fromNets (const std::string& text, Schematic& out, std::vector<std::string>& problems)
{
    NetCircuit c; c.s.title.clear(); std::istringstream in (text); std::string line; int ln = 0; const size_t before = problems.size(); std::set<std::string> names; bool kind = false;
    auto wrong = [&] (const std::string& m) { if (problems.size() < before + 40) problems.push_back ("Line " + std::to_string (ln) + ": " + m); };
    if (text.size() > 200000) { problems.push_back ("The circuit is too long."); return false; }
    while (std::getline (in, line))
    {
        ++ln; bool ended = true; const auto t = words (line, ended); if (t.empty()) continue; if (! ended) { wrong ("a quote isn't closed."); continue; }
        if (t[0] == "title") c.s.title = t.size() > 1 ? t[1] : "";
        else if (t[0] == "notes") c.s.notes = t.size() > 1 ? t[1] : "";
        else if (t[0] == "kind") { if (t.size() != 2 || (t[1] != "pedal" && t[1] != "amp" && t[1] != "rack")) wrong ("kind has to be amp, pedal or rack."); else { kind = true; c.s.pedal = t[1] == "pedal"; c.s.rack = t[1] == "rack"; } }
        else if (t[0] == "cab") { double v = -1; if (t.size() != 2 || ! parseValue (t[1], v) || v < 0 || v > 999 || v != std::floor (v)) wrong ("cab has to be the number of a cabinet."); else c.s.cab = (int) v; }
        else if (t[0] == "part")
        {
            if (t.size() < 3) { wrong ("a part needs a type and a name."); continue; }
            const auto* d = partDefById (t[1]); if (d == nullptr || d->type == PartType::Ground || d->type == PartType::Label) { wrong ("there is no part type " + t[1] + "." + (d != nullptr ? " Connect pins to net 0 for ground, and give nets the same name to join them." : "")); continue; }
            Part p; p.type = d->type; p.name = t[2]; if (p.name.find ('=') != std::string::npos) { wrong ("the part has no name."); continue; }
            if (! names.insert (p.name).second) wrong ("there are two parts called " + p.name + ".");
            std::vector<std::string> nets (d->pins.size()); std::vector<bool> given (d->pins.size());
            for (size_t i = 3; i < t.size(); ++i)
            {
                const auto e = t[i].find ('='); if (e == std::string::npos || e == 0) { wrong (p.name + ": \"" + t[i] + "\" should be pin=net or setting=value."); continue; }
                const auto key = t[i].substr (0, e), value = t[i].substr (e + 1); bool known = false;
                for (size_t k = 0; k < d->pins.size(); ++k) if (key == pinName (*d, k)) { known = true; if (given[k]) wrong (p.name + ": pin " + key + " is given twice."); given[k] = true; nets[k] = isGround (value) ? "0" : value; if (value.size() > 40) wrong (p.name + ": the net's name is too long."); }
                for (auto& q : d->params) if (! known && key == q.key)
                {
                    known = true; p.params[key] = value; double v = 0; std::string err;
                    if (q.kind == ParamDef::Number && ! parseValue (value, v)) wrong (p.name + ": can't read " + key + "=" + value + ". Write it like 100k, 4k7 or 0.022u.");
                    if (q.kind == ParamDef::Choice && std::find (q.choices.begin(), q.choices.end(), value) == q.choices.end()) { std::string all; for (auto& x : q.choices) all += (all.empty() ? "" : ", ") + quoted (x); wrong (p.name + ": " + key + " has to be one of " + all + "."); }
                    if (q.kind == ParamDef::Model && findModel (value, q.modelKind) == nullptr) { std::string all; for (auto& x : modelNames (q.modelKind)) all += (all.empty() ? "" : ", ") + quoted (x); wrong (p.name + ": there is no model " + value + " for this part. There are " + all + "."); }
                }
                if (! known) { std::string pins, sets; for (size_t k = 0; k < d->pins.size(); ++k) pins += " " + pinName (*d, k); for (auto& q : d->params) sets += std::string (" ") + q.key; wrong (p.name + ": " + d->id + " has no pin or setting called " + key + ". Pins:" + pins + ". Settings:" + sets + "."); }
            }
            if (p.type != PartType::Rotary) for (size_t k = 0; k < given.size(); ++k) if (! given[k] && ! (p.type == PartType::Tape && k > 3)) wrong (p.name + ": pin " + pinName (*d, k) + " isn't connected to anything.");
            c.s.parts.push_back (std::move (p)); c.nets.push_back (std::move (nets));
        }
        else wrong ("\"" + t[0].substr (0, 40) + "\" isn't title, kind, notes, cab or part.");
    }
    if (c.s.parts.empty() && problems.size() == before) problems.push_back ("The circuit has no parts.");
    if (! kind) problems.push_back ("The line that says kind amp, pedal or rack is missing.");
    if (c.s.parts.size() > 250) problems.push_back ("The circuit has more than 250 parts, too many to run in real time.");
    std::map<std::string, std::pair<int, std::string>> uses; for (size_t i = 0; i < c.nets.size(); ++i) for (auto& n : c.nets[i]) if (! n.empty() && n != "0") { auto& u = uses[n]; ++u.first; u.second = c.s.parts[i].name; }
    for (auto& [n, u] : uses) if (u.first == 1 && c.s.parts[(size_t) c.s.findPart (u.second)].type != PartType::Rotary && c.s.parts[(size_t) c.s.findPart (u.second)].type != PartType::Tape && problems.size() < before + 60) problems.push_back ("Net " + n + " only touches " + u.second + ", so nothing flows there. Is its name misspelt?");
    if (problems.size() != before) return false;
    if (c.s.title.empty()) c.s.title = c.s.pedal ? "New pedal" : c.s.rack ? "New effect" : "New amp";
    if (c.s.title.size() > 80) { size_t n = 80; while (n > 0 && ((unsigned char) c.s.title[n] & 0xC0) == 0x80) --n; c.s.title.resize (n); }
    if (c.s.pedal || c.s.rack) c.s.cab = -1;
    out = draw (c); return true;
}

// ---------------------------------------------------------------------------------------------- Drawing
namespace {

struct Box { int x0 = 0, y0 = 0, x1 = 0, y1 = 0; bool meets (const Box& o) const { return x0 <= o.x1 && o.x0 <= x1 && y0 <= o.y1 && o.y0 <= y1; } void add (Point p) { x0 = std::min (x0, p.x); y0 = std::min (y0, p.y); x1 = std::max (x1, p.x); y1 = std::max (y1, p.y); } };
constexpr Point steps[] = { { 1, 0 }, { 0, 1 }, { -1, 0 }, { 0, -1 } };      // right, down, left, up

/** Which way a wire leaves a pin, as an index into steps. */
int wayOut (const Part& p, int pin)
{
    const auto& d = partDef (p.type); const auto& k = d.pins[(size_t) pin]; Point v = k.x <= d.x0 ? Point { -1, 0 } : k.x >= d.x1 ? Point { 1, 0 } : k.y < 0 ? Point { 0, -1 } : Point { 0, 1 };
    const auto a = p.transform (v.x, v.y); for (int i = 0; i < 4; ++i) if (steps[i] == Point { a.x - p.x, a.y - p.y }) return i; return 0;
}

class Sheet
{
public:
    explicit Sheet (const NetCircuit& c) : from (c), out (c.s), N (c.s.parts.size())
    {
        std::map<std::string, int> id { { "0", 0 } }; names.push_back ("0"); net.resize (N);
        for (size_t i = 0; i < N; ++i) for (auto& n : c.nets[i]) { if (n.empty()) { net[i].push_back (-1); continue; } auto [it, fresh] = id.insert ({ n, (int) names.size() }); if (fresh) names.push_back (n); net[i].push_back (it->second); }
        pins.resize (names.size()); for (size_t i = 0; i < N; ++i) for (size_t k = 0; k < net[i].size(); ++k) if (net[i][k] >= 0) pins[(size_t) net[i][k]].push_back ({ (int) i, (int) k });
        sortOut();
    }

    Schematic drawn()
    {
        for (int pass = 0; pass < 2; ++pass) for (size_t i = 0; i < N; ++i) if (supply[i] == (pass == 1)) place (i, pass == 1);
        for (size_t i = 0; i < N; ++i) for (size_t k = 0; k < net[i].size(); ++k) if (const int n = net[i][k]; n == 0 || (n > 0 && rail[(size_t) n])) finish ((int) i, (int) k);
        std::vector<int> order; for (size_t n = 1; n < names.size(); ++n) if (! rail[n]) order.push_back ((int) n);
        auto spread = [&] (int n) { Box b { INT_MAX, INT_MAX, INT_MIN, INT_MIN }; for (auto [i, k] : pins[(size_t) n]) b.add (out.parts[(size_t) i].pin (k)); return b.x1 - b.x0 + b.y1 - b.y0; };
        std::stable_sort (order.begin(), order.end(), [&] (int a, int b) { return spread (a) < spread (b); }); for (int n : order) connect (n);
        if (! right (out)) out = plain();       // never seen, but a wrong connection would be a different circuit
        return out;
    }

private:
    using Pin = std::pair<int, int>;
    const NetCircuit& from; Schematic out; const size_t N; std::vector<std::string> names; std::vector<std::vector<int>> net; std::vector<std::vector<Pin>> pins; std::vector<bool> supply, rail, placed;

    bool is (size_t i, std::initializer_list<PartType> t) const { return std::find (t.begin(), t.end(), from.s.parts[i].type) != t.end(); }

    /** Which parts belong to the power supply, drawn by itself at the bottom, and which nets are shown by name instead of wires. */
    void sortOut()
    {
        supply.assign (N, false); rail.assign (names.size(), false); placed.assign (N, false); std::vector<bool> fed (names.size());
        for (size_t i = 0; i < N; ++i) if (is (i, { PartType::VDC, PartType::VAC, PartType::PowerTransformer, PartType::Rectifier })) { supply[i] = true; for (int n : net[i]) if (n > 0) fed[(size_t) n] = true; }
        // Behind a resistor or choke with a big capacitor to ground there's another supply
        std::vector<bool> held (names.size()); for (size_t i = 0; i < N; ++i) if (is (i, { PartType::Capacitor }) && (net[i][0] == 0) != (net[i][1] == 0)) { double f = 0; if (parseValue (from.s.parts[i].get ("value"), f) && f >= 1e-6) held[(size_t) std::max (net[i][0], net[i][1])] = true; }
        for (bool more = true; more;) { more = false; for (size_t i = 0; i < N; ++i) if (is (i, { PartType::Resistor, PartType::Inductor, PartType::Diode })) for (int k = 0; k < 2; ++k) { const int a = net[i][(size_t) k], b = net[i][(size_t) (1 - k)]; if (a > 0 && b > 0 && fed[(size_t) a] && ! fed[(size_t) b] && held[(size_t) b]) { fed[(size_t) b] = true; more = true; } } }
        for (size_t i = 0; i < N; ++i) if (is (i, { PartType::Resistor, PartType::Capacitor, PartType::Inductor, PartType::Diode })) { bool all = true; for (int n : net[i]) all &= n == 0 || (n > 0 && fed[(size_t) n]); supply[i] = supply[i] || all; }
        for (size_t n = 1; n < names.size(); ++n) { bool in = false, outside = false; for (auto [i, k] : pins[n]) (supply[(size_t) i] ? in : outside) = true; rail[n] = (in && outside) || pins[n].size() > 8; }
    }

    // --- Placing ------------------------------------------------------------------------------------
    std::vector<Box> taken; int rowTop = 0, rowLow = 0, base = 20, edge = 2; std::vector<std::vector<Point>> there; bool inSupply = false; static constexpr int widest = 150;

    /** What a part covers with its text, and the ground signs and names on its pins. */
    Box covered (size_t i, const Part& p) const
    {
        const auto& d = partDef (p.type); Box b { INT_MAX, INT_MAX, INT_MIN, INT_MIN }; b.add (p.transform (d.x0, d.y0)); b.add (p.transform (d.x1, d.y1)); const bool upright = b.y1 - b.y0 > (b.x1 - b.x0) * 1.2;
        if (d.type <= PartType::VAC || d.type == PartType::Diode) { if (upright) (p.type == PartType::Pot && p.pin (1).x > p.x ? b.x0 : b.x1) += p.type == PartType::Pot && p.pin (1).x > p.x ? -4 : 3; else b.y0 -= 1; }
        else if (d.type == PartType::BJT || d.type == PartType::JFET) b.x1 += 4; else if (d.type == PartType::OpAmp) b.y1 += 3; else b.y0 -= 1;
        for (size_t k = 0; k < d.pins.size(); ++k)
        {
            const auto q = p.pin ((int) k); const auto s = steps[wayOut (p, (int) k)]; const int n = net[i][k]; b.add ({ q.x + s.x, q.y + s.y });
            if (n == 0) b.add ({ q.x + s.x, q.y + s.y + 2 }); else if (n > 0 && rail[(size_t) n]) { const int w = 1 + (int) names[(size_t) n].size(); b.add ({ q.x + s.x * (2 + w * 2 / 3), q.y + s.y * 3 }); }
        }
        return b;
    }

    void place (size_t i, bool low)
    {
        if (low != inSupply) { inSupply = low; newRow(); } Part p = from.s.parts[i]; if (there.empty()) there.resize (names.size()); const auto& d = partDef (p.type);
        std::vector<Pin> held; for (size_t k = 0; k < d.pins.size(); ++k) if (const int n = net[i][k]; n > 0 && ! (rail[(size_t) n] && ! low) && ! there[(size_t) n].empty()) held.push_back ({ (int) k, n });
        if (edge > widest && (held.empty() || d.pins.size() > 2)) { newRow(); held.clear(); }
        const bool two = d.pins.size() == 2 && d.type != PartType::VDC && d.type != PartType::VAC; double best = 1e9; Part chosen = p; Box where; 
        auto consider = [&] (Part& q)
        {
            const Box b = covered (i, q); if (b.y0 < rowTop || b.x0 < 0) return; double cost = 0;
            for (size_t k = 0; k < d.pins.size(); ++k)
            {
                const int n = net[i][k], w = wayOut (q, (int) k); const auto at = q.pin ((int) k);
                if (n == 0) cost += w == 1 ? 0 : w == 3 ? 14 : 5;
                else if (n > 0 && rail[(size_t) n] && ! low) cost += w == 3 ? 0 : w == 1 ? 8 : 4;
                else if (n > 0 && ! there[(size_t) n].empty())
                {
                    int near = INT_MAX; double turn = 0; for (auto o : there[(size_t) n]) { const int dx = at.x - o.x, dy = at.y - o.y, l = std::abs (dx) + std::abs (dy); if (l < near) { near = l; turn = dx != 0 && dy != 0 ? 2 : 0; if (steps[w].x * dx > 0 || steps[w].y * dy > 0) turn += 2; } } cost += near + turn;
                }
                else if (n > 0) cost += w == 0 ? 0 : w == 2 ? 6 : 2;
            }
            cost += std::abs (q.y - base) * 0.12 + std::max (0, b.x1 - edge) * 0.25; if (cost >= best) return;
            const Box room { b.x0 - 1, b.y0 - 1, b.x1 + 1, b.y1 + 1 }; for (auto& t : taken) if (room.meets (t)) return;
            best = cost; chosen = q; where = b;
        };
        const bool turns = two || d.type == PartType::Pot;
        for (int r = 0; r < (turns ? 4 : 1); ++r) for (int m = 0; m < (d.type == PartType::Pot ? 2 : 1); ++m)
        {
            Part q = p; q.rot = r; q.mirror = m == 1; 
            if (held.empty()) { for (int x = edge + 4; x < edge + 16; ++x) for (int y = base - 4; y <= base + 4; ++y) { q.x = x; q.y = y; consider (q); } continue; }
            for (auto [k, n] : held) { const auto o = there[(size_t) n].back(); q.x = q.y = 0; const auto pin = q.pin (k); const int cx = o.x - pin.x, cy = o.y - pin.y; for (int dx = -14; dx <= 20; ++dx) for (int dy = -16; dy <= 16; ++dy) { q.x = cx + dx; q.y = cy + dy; consider (q); } }
        }
        if (best > 1e8) { p.x = edge + 12; p.y = base; for (Part q = p;; ++q.x) { const Box b = covered (i, q); bool clear = b.x0 >= 0 && b.y0 >= rowTop - 12; for (auto& t : taken) clear = clear && ! Box { b.x0 - 1, b.y0 - 1, b.x1 + 1, b.y1 + 1 }.meets (t); if (clear) { chosen = q; where = b; break; } } }
        taken.push_back (where); edge = std::max (edge, where.x1); rowLow = std::max (rowLow, where.y1); out.parts[i].x = chosen.x; out.parts[i].y = chosen.y; out.parts[i].rot = chosen.rot; out.parts[i].mirror = chosen.mirror; placed[i] = true;
        for (size_t k = 0; k < d.pins.size(); ++k) if (const int n = net[i][k]; n > 0) there[(size_t) n].push_back (chosen.pin ((int) k));
    }
    void newRow() { if (taken.empty()) return; rowTop = rowLow + 4; base = rowTop + (inSupply ? 8 : 18); edge = 2; for (auto& t : there) t.clear(); }

    // --- Wires --------------------------------------------------------------------------------------
    struct Node { int across = 0, along = 0, point = 0; bool body = false, text = false; };      // the nets, from 1, of wires through here sideways and up and down, and of a pin, corner or end
    std::vector<Node> grid; Box area; bool mapped = false;
    Node* node (Point p) { return p.x < area.x0 || p.x > area.x1 || p.y < area.y0 || p.y > area.y1 ? nullptr : &grid[(size_t) ((p.y - area.y0) * (area.x1 - area.x0 + 1) + p.x - area.x0)]; }
    void map()
    {
        mapped = true; area = { 0, 0, 0, 0 }; for (auto& t : taken) { area.add ({ t.x0 - 8, t.y0 - 8 }); area.add ({ t.x1 + 8, t.y1 + 8 }); } grid.assign ((size_t) (area.x1 - area.x0 + 1) * (size_t) (area.y1 - area.y0 + 1), {}); for (auto& t : taken) for (int y = t.y0; y <= t.y1; ++y) for (int x = t.x0; x <= t.x1; ++x) if (auto* n = node ({ x, y })) n->text = true;
        for (auto& p : out.parts) { const auto& d = partDef (p.type); Box b { INT_MAX, INT_MAX, INT_MIN, INT_MIN }; b.add (p.transform (d.x0, d.y0)); b.add (p.transform (d.x1, d.y1)); for (int y = b.y0; y <= b.y1; ++y) for (int x = b.x0; x <= b.x1; ++x) if (auto* n = node ({ x, y })) n->body = true; }
        for (size_t i = 0; i < N; ++i) for (size_t k = 0; k < net[i].size(); ++k) if (auto* n = node (out.parts[i].pin ((int) k))) { n->point = net[i][k] < 0 ? 1000000 : net[i][k] + 1; n->body = false; }
    }
    bool isFree (Point p, int n) { const auto* q = node (p); return q != nullptr && ! q->body && (q->point == 0 || q->point == n) && (q->across == 0 || q->across == n) && (q->along == 0 || q->along == n); }
    void wire (Point a, Point b, int n)
    {
        if (a == b) return; out.wires.push_back ({ a.x, a.y, b.x, b.y }); const int dx = (b.x > a.x) - (b.x < a.x), dy = (b.y > a.y) - (b.y < a.y);
        for (Point p = a;; p = { p.x + dx, p.y + dy }) { if (auto* q = node (p)) (dx != 0 ? q->across : q->along) = n; if (p == b) break; } if (auto* q = node (a)) q->point = n; if (auto* q = node (b)) q->point = n;
    }
    /** A ground sign or a name at a pin. */
    void finish (int i, int k)
    {
        if (! mapped) map(); const auto& p = out.parts[(size_t) i]; const int n = net[(size_t) i][(size_t) k], w = wayOut (p, k); const auto a = p.pin (k); Point b { a.x + steps[w].x, a.y + steps[w].y };
        if (isFree (b, n + 1)) wire (a, b, n + 1); else b = a;
        Part s; s.type = n == 0 ? PartType::Ground : PartType::Label; s.name = partDef (s.type).prefix; s.x = b.x; s.y = b.y; if (n == 0) for (int x = b.x - 1; x <= b.x + 1; ++x) if (auto* q = node ({ x, b.y + 1 }); q != nullptr && q->point == 0) q->body = true;      // no wire through the sign
        if (n > 0) { s.params["value"] = names[(size_t) n]; s.rot = w == 3 ? 0 : w == 0 ? 1 : w == 1 ? 2 : 3; } out.parts.push_back (s);
    }

    /** The shortest way with few corners from a pin to anything that already belongs to its net. */
    bool route (Point start, int n, const std::set<Point>& goal)
    {
        struct Step { double cost; Point at; int way; bool operator< (const Step& o) const { return cost > o.cost; } }; std::priority_queue<Step> open; const size_t size = grid.size(); auto key = [&] (Point p, int w) { return (size_t) ((p.y - area.y0) * (area.x1 - area.x0 + 1) + p.x - area.x0) * 4 + (size_t) w; };
        std::vector<double> dist (size * 4, 1e9); std::vector<int> back (size * 4, -1); Box b { INT_MAX, INT_MAX, INT_MIN, INT_MIN }; for (auto& g : goal) b.add (g); auto left = [&] (Point p) { return (double) (std::max ({ 0, b.x0 - p.x, p.x - b.x1 }) + std::max ({ 0, b.y0 - p.y, p.y - b.y1 })); };
        for (int w = 0; w < 4; ++w) { dist[key (start, w)] = 0; open.push ({ left (start), start, w }); }
        while (! open.empty())
        {
            const auto s = open.top(); open.pop(); const auto here = key (s.at, s.way); if (s.cost > dist[here] + left (s.at) + 1e-9) continue; if (dist[here] > 75) return false;
            if (! (s.at == start) && goal.count (s.at) && isFree (s.at, n))
            {
                std::vector<Point> path { s.at }; for (int at = (int) here; back[(size_t) at] >= 0;) { at = back[(size_t) at]; const int c = at / 4, W = area.x1 - area.x0 + 1; path.push_back ({ c % W + area.x0, c / W + area.y0 }); }
                std::vector<Point> corners { path.front() }; for (size_t i = 1; i + 1 < path.size(); ++i) if (! (path[i - 1].x == path[i + 1].x || path[i - 1].y == path[i + 1].y) && ! (path[i] == corners.back())) corners.push_back (path[i]); if (! (path.back() == corners.back())) corners.push_back (path.back());
                for (size_t i = 0; i + 1 < corners.size(); ++i) wire (corners[i], corners[i + 1], n); return true;
            }
            for (int w = 0; w < 4; ++w)
            {
                if (w == (s.way + 2) % 4 || (w != s.way && ! isFree (s.at, n))) continue; const Point to { s.at.x + steps[w].x, s.at.y + steps[w].y }; const auto* q = node (to); if (q == nullptr || q->body || (q->point != 0 && q->point != n)) continue;
                const int same = w % 2 == 0 ? q->across : q->along, other = w % 2 == 0 ? q->along : q->across; if (same != 0 && same != n) continue;
                double c = dist[here] + 1 + (w != s.way && ! (s.at == start) ? 3 : 0) + (other != 0 && other != n ? 2 : 0) + (q->text ? 0.8 : 0); for (auto& e : steps) if (const auto* z = node ({ to.x + e.x, to.y + e.y }); z != nullptr && z->body) { c += 0.3; break; }
                if (const auto k = key (to, w); c < dist[k] - 1e-9) { dist[k] = c; back[k] = (int) here; open.push ({ c + left (to), to, w }); }
            }
        }
        return false;
    }
    /** All pins of a net: with wires where there is a reasonable way, otherwise by name. */
    void connect (int n)
    {
        if (! mapped) map(); const auto& all = pins[(size_t) n]; if (all.size() < 2) return; std::vector<Point> at; for (auto [i, k] : all) at.push_back (out.parts[(size_t) i].pin (k));
        std::vector<int> group (all.size()); for (size_t i = 0; i < group.size(); ++i) group[i] = (int) i; std::vector<std::set<Point>> has (all.size()); for (size_t i = 0; i < all.size(); ++i) has[i].insert (at[i]);
        struct Pair { int l, a, b; }; std::vector<Pair> pairs; for (size_t a = 0; a < at.size(); ++a) for (size_t b = a + 1; b < at.size(); ++b) pairs.push_back ({ std::abs (at[a].x - at[b].x) + std::abs (at[a].y - at[b].y), (int) a, (int) b }); std::stable_sort (pairs.begin(), pairs.end(), [] (auto& x, auto& y) { return x.l < y.l; });
        for (auto& q : pairs)
        {
            const int ga = group[(size_t) q.a], gb = group[(size_t) q.b]; if (ga == gb || q.l > 70) continue; const size_t was = out.wires.size(); if (! route (at[(size_t) q.b], n + 1, has[(size_t) ga])) continue;
            auto& h = has[(size_t) ga]; h.insert (has[(size_t) gb].begin(), has[(size_t) gb].end()); for (size_t w = was; w < out.wires.size(); ++w) { const auto& z = out.wires[w]; const int dx = (z.x2 > z.x1) - (z.x2 < z.x1), dy = (z.y2 > z.y1) - (z.y2 < z.y1); for (Point p { z.x1, z.y1 };; p = { p.x + dx, p.y + dy }) { h.insert (p); if (p == Point { z.x2, z.y2 }) break; } }
            for (auto& g : group) if (g == gb) g = ga;
        }
        std::set<int> parts (group.begin(), group.end()); if (parts.size() > 1) for (int g : parts) for (size_t i = 0; i < group.size(); ++i) if (group[i] == g) { finish (all[i].first, all[i].second); break; }
    }

    // --- Is it the same circuit? ---------------------------------------------------------------------
    bool right (const Schematic& s) const
    {
        const auto n = s.extractNets(); std::map<int, int> there2, back; int open = -1;
        for (size_t i = 0; i < N; ++i) for (size_t k = 0; k < net[i].size(); ++k) { const int want = net[i][k] < 0 ? open-- : net[i][k], got = n.pinNet[i][k]; if ((want == 0) != (got == 0)) return false; if (auto [a, fresh] = there2.insert ({ want, got }); ! fresh && a->second != got) return false; if (auto [a, fresh] = back.insert ({ got, want }); ! fresh && a->second != want) return false; }
        return true;
    }
    /** Every pin by name, without a single wire. */
    Schematic plain() const
    {
        Schematic s = from.s; s.wires.clear(); int x = 8, y = 10; for (size_t i = 0; i < N; ++i) { s.parts[i].x = x; s.parts[i].y = y; if ((x += 16) > widest) { x = 8; y += 18; } }
        for (size_t i = 0; i < N; ++i) for (size_t k = 0; k < net[i].size(); ++k) if (const int n = net[i][k]; n >= 0) { const auto a = s.parts[i].pin ((int) k); Part q; q.type = n == 0 ? PartType::Ground : PartType::Label; q.name = partDef (q.type).prefix; q.x = a.x; q.y = a.y; if (n > 0) q.params["value"] = names[(size_t) n]; s.parts.push_back (q); }
        return s;
    }
};

} // namespace

Schematic draw (const NetCircuit& c) { return Sheet (c).drawn(); }

} // namespace solder
