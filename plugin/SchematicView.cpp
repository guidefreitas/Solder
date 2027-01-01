#include "SchematicView.h"

using namespace solder;
using PF = juce::Point<float>;
Schematic SchematicView::clipboard;

void drawPartSymbol (juce::Graphics& g, const Part& part, PF org, float u, juce::Colour col, float th)
{
    juce::AffineTransform t;
    if (part.mirror) t = t.scaled (-1, 1);
    t = t.rotated ((float) (part.rot & 3) * juce::MathConstants<float>::halfPi).scaled (u).translated (org);
    juce::Path p, fill, thick;
    auto L = [&] (std::initializer_list<PF> pts) { bool first = true; for (auto q : pts) { if (first) p.startNewSubPath (q); else p.lineTo (q); first = false; } };
    auto circle = [&] (float x, float y, float r) { p.addEllipse (x - r, y - r, 2 * r, 2 * r); };
    auto dot = [&] (float x, float y, float r = 0.16f) { fill.addEllipse (x - r, y - r, 2 * r, 2 * r); };
    auto coil = [&] (float x, float y0, float y1, int n, float side) { const float h = (y1 - y0) / (float) n; p.startNewSubPath (x, y0); for (int i = 0; i < n; ++i) p.addCentredArc (x, y0 + h * ((float) i + 0.5f), 0.42f, h / 2, 0, side > 0 ? 0.0f : 0.0f, side > 0 ? juce::MathConstants<float>::pi : -juce::MathConstants<float>::pi, false); };
    auto zig = [&] { L ({ {-2,0},{-1.2f,0},{-1,-0.45f},{-0.6f,0.45f},{-0.2f,-0.45f},{0.2f,0.45f},{0.6f,-0.45f},{1,0.45f},{1.2f,0},{2,0} }); };
    auto arrow = [&] (PF tip, PF dir, float s = 0.45f) { const PF n (-dir.y, dir.x); fill.startNewSubPath (tip); fill.lineTo (tip - dir * s + n * s * 0.5f); fill.lineTo (tip - dir * s - n * s * 0.5f); fill.closeSubPath(); };

    switch (part.type)
    {
        case PartType::Resistor: zig(); break;
        case PartType::Capacitor: L ({ {-2,0},{-0.25f,0} }); L ({ {2,0},{0.25f,0} }); thick.startNewSubPath (-0.25f, -0.8f); thick.lineTo (-0.25f, 0.8f); thick.startNewSubPath (0.25f, -0.8f); thick.lineTo (0.25f, 0.8f); break;
        case PartType::Inductor: L ({ {-2,0},{-1.2f,0} }); for (int i = 0; i < 4; ++i) p.addCentredArc (-0.9f + 0.6f * (float) i, 0, 0.3f, 0.5f, 0, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, i == 0); L ({ {1.2f,0},{2,0} }); break;
        case PartType::Pot: zig(); L ({ {0,2},{0,0.9f} }); arrow ({ 0, 0.45f }, { 0, -1 }, 0.6f); break;
        case PartType::Switch: L ({ {-2,0},{-0.9f,0} }); L ({ {2,0},{0.9f,0} }); dot (-0.8f, 0); dot (0.8f, 0); L ({ {-0.8f,0},{0.7f,-0.75f} }); break;
        case PartType::Rotary: for (float y = -5; y < 6; y += 2) { L ({ {-3,y},{-2,y} }); dot (-1.9f, y); } L ({ {3,0},{1.2f,0},{-1.6f,-4.7f} }); dot (1.2f, 0); break;
        case PartType::VDC: L ({ {0,-2},{0,-0.3f} }); L ({ {0,2},{0,0.3f} }); thick.startNewSubPath (-0.9f, -0.3f); thick.lineTo (0.9f, -0.3f); thick.startNewSubPath (-0.45f, 0.3f); thick.lineTo (0.45f, 0.3f); L ({ {-1.1f,-1.1f},{-0.6f,-1.1f} }); L ({ {-0.85f,-1.35f},{-0.85f,-0.85f} }); break;
        case PartType::VAC: L ({ {0,-2},{0,-1} }); L ({ {0,2},{0,1} }); circle (0, 0, 1); p.startNewSubPath (-0.55f, 0); p.cubicTo (-0.3f, -0.8f, 0.3f, 0.8f, 0.55f, 0); break;
        case PartType::Input: L ({ {2,0},{0.4f,0},{-0.1f,0.5f},{-0.6f,0} }); p.addRectangle (-1.9f, -0.75f, 0.55f, 1.5f); break;
        case PartType::Output: L ({ {-2,0},{-0.7f,0} }); p.startNewSubPath (-0.7f, -0.7f); p.lineTo (0.9f, -0.7f); p.lineTo (1.7f, 0); p.lineTo (0.9f, 0.7f); p.lineTo (-0.7f, 0.7f); p.closeSubPath(); break;
        case PartType::Triode: case PartType::Pentode:
        {
            const bool pen = part.type == PartType::Pentode;
            circle (0, 0, 2); L ({ {0,-3},{0,-1.05f} }); thick.startNewSubPath (-0.85f, -1.05f); thick.lineTo (0.85f, -1.05f);
            const float gy = 0;
            L ({ {-3,gy},{-1.25f,gy} }); for (float x = -1.25f; x < 1.2f; x += 0.62f) L ({ {x,gy},{x + 0.38f,gy} });
            if (pen) { L ({ {3,0},{2.2f,0} }); L ({ {2.2f,0},{1.7f,0},{1.7f,-0.55f},{1.25f,-0.55f} }); for (float x = -1.25f; x < 1.2f; x += 0.62f) L ({ {x,-0.55f},{x + 0.38f,-0.55f} }); }
            L ({ {0,3},{0,1.75f} }); p.startNewSubPath (-0.85f, 1.25f); p.lineTo (-0.85f, 0.95f); p.lineTo (0.85f, 0.95f); p.lineTo (0.85f, 1.25f); L ({ {0,1.75f},{0,0.95f} });
            break;
        }
        case PartType::Rectifier: circle (0, 0, 2); L ({ {-1,-3},{-1,-0.7f} }); L ({ {1,-3},{1,-0.7f} }); thick.startNewSubPath (-1.45f, -0.7f); thick.lineTo (-0.45f, -0.7f); thick.startNewSubPath (0.45f, -0.7f); thick.lineTo (1.45f, -0.7f); L ({ {0,3},{0,0.7f} }); L ({ {-0.9f,1.1f},{-0.9f,0.7f},{0.9f,0.7f},{0.9f,1.1f} }); break;
        case PartType::Diode: L ({ {-2,0},{-0.6f,0} }); L ({ {2,0},{0.6f,0} }); fill.addTriangle (-0.6f, -0.65f, -0.6f, 0.65f, 0.6f, 0); thick.startNewSubPath (0.6f, -0.65f); thick.lineTo (0.6f, 0.65f);
            if (auto* m = findModel (part.get ("model"), ModelKind::Diode); m != nullptr && m->get ("bv") > 0) { thick.startNewSubPath (0.6f, -0.65f); thick.lineTo (0.3f, -0.85f); thick.startNewSubPath (0.6f, 0.65f); thick.lineTo (0.9f, 0.85f); }      // a zener's bent bar
            break;
        case PartType::BJT:
        {
            auto* m = findModel (part.get ("model"), ModelKind::BJT); const bool pnp = m != nullptr && m->get ("pnp") > 0.5;
            circle (-0.1f, 0, 1.25f); L ({ {-2,0},{-0.6f,0} }); thick.startNewSubPath (-0.6f, -0.75f); thick.lineTo (-0.6f, 0.75f); L ({ {-0.6f,-0.35f},{0,-0.9f},{0,-2} }); L ({ {-0.6f,0.35f},{0,0.9f},{0,2} });
            const PF dir (0.737f, 0.676f); if (pnp) arrow (PF (-0.5f, 0.44f), dir * -1.0f, 0.42f); else arrow (PF (-0.05f, 0.86f), dir, 0.42f); break;
        }
        case PartType::JFET:
            if (const auto* m = findModel (part.get ("model"), ModelKind::JFET); m && m->get ("vto") > 0)      // MOSFET: the gate stands clear of the channel
            { circle (-0.1f, 0, 1.25f); L ({ {-2,0},{-0.95f,0} }); L ({ {-0.95f,-0.6f},{-0.95f,0.6f} }); thick.startNewSubPath (-0.55f, -0.75f); thick.lineTo (-0.55f, 0.75f); L ({ {-0.55f,-0.5f},{0,-0.5f},{0,-2} }); L ({ {-0.55f,0.5f},{0,0.5f},{0,2} }); L ({ {-0.5f,0},{0,0},{0,0.5f} }); arrow ({ -0.5f, 0 }, { -1, 0 }, 0.4f); break; }
            circle (-0.1f, 0, 1.25f); L ({ {-2,0},{-0.6f,0} }); thick.startNewSubPath (-0.6f, -0.75f); thick.lineTo (-0.6f, 0.75f); L ({ {-0.6f,-0.5f},{0,-0.5f},{0,-2} }); L ({ {-0.6f,0.5f},{0,0.5f},{0,2} }); arrow ({ -0.65f, 0 }, { 1, 0 }, 0.45f); break;
        case PartType::OpAmp: p.startNewSubPath (-2, -2); p.lineTo (-2, 2); p.lineTo (2, 0); p.closeSubPath(); L ({ {-3,-1},{-2,-1} }); L ({ {-3,1},{-2,1} }); L ({ {2,0},{3,0} }); L ({ {-1.75f,-1},{-1.25f,-1} }); L ({ {-1.5f,-1.25f},{-1.5f,-0.75f} }); L ({ {-1.75f,1},{-1.25f,1} }); break;
        case PartType::OutputTransformer: case PartType::UltralinearTransformer: if (part.type == PartType::UltralinearTransformer) { L ({ {-2,-2},{-1,-2} }); L ({ {-2,2},{-1,2} }); } coil (-1, -3, 3, 8, 1); L ({ {-2,-3},{-1,-3} }); L ({ {-2,0},{-1,0} }); L ({ {-2,3},{-1,3} }); coil (1, -2, 2, 5, -1); L ({ {2,-2},{1,-2} }); L ({ {2,2},{1,2} }); L ({ {-0.15f,-2.8f},{-0.15f,2.8f} }); L ({ {0.15f,-2.8f},{0.15f,2.8f} }); dot (-1.4f, 2.5f, 0.13f); dot (1.4f, -1.5f, 0.13f); break;
        case PartType::Transformer: coil (-1, -2, 2, 5, 1); L ({ {-2,-2},{-1,-2} }); L ({ {-2,2},{-1,2} }); coil (1, -2, 2, 5, -1); L ({ {2,-2},{1,-2} }); L ({ {2,2},{1,2} }); L ({ {-0.15f,-1.9f},{-0.15f,1.9f} }); L ({ {0.15f,-1.9f},{0.15f,1.9f} }); dot (-1.4f, -1.5f, 0.13f); dot (1.4f, -1.5f, 0.13f); break;
        case PartType::PowerTransformer: coil (-1, -2.2f, 2.2f, 6, 1); L ({ {-2,-2.2f},{-1,-2.2f} }); L ({ {-2,2.2f},{-1,2.2f} }); coil (1, -3, 3, 8, -1); L ({ {2,-3},{1,-3} }); L ({ {2,0},{1,0} }); L ({ {2,3},{1,3} }); L ({ {-0.15f,-2.8f},{-0.15f,2.8f} }); L ({ {0.15f,-2.8f},{0.15f,2.8f} }); break;
        case PartType::Speaker: L ({ {-2,-1},{-0.9f,-1} }); L ({ {-2,1},{-0.9f,1} }); p.addRectangle (-0.9f, -1.2f, 0.8f, 2.4f); p.startNewSubPath (-0.1f, -1.0f); p.lineTo (1.4f, -2.0f); p.lineTo (1.4f, 2.0f); p.lineTo (-0.1f, 1.0f); break;
        case PartType::SpringTank: p.addRectangle (-2.4f, -1.7f, 4.8f, 3.4f); L ({ {-3,-1},{-2.4f,-1} }); L ({ {-3,1},{-2.4f,1} }); L ({ {3,-1},{2.4f,-1} }); L ({ {3,1},{2.4f,1} });
            for (float y : { -0.6f, 0.6f }) { p.startNewSubPath (-1.9f, y); for (int i = 0; i <= 16; ++i) p.lineTo (-1.5f + 3.0f * (float) i / 16.0f, y + ((i & 1) ? 0.35f : -0.35f)); p.lineTo (1.9f, y); } break;
        case PartType::Optocoupler: p.addRoundedRectangle (-1.9f, -1.6f, 3.8f, 3.2f, 1.2f); circle (-1, 0, 0.7f); L ({ {-2,-2},{-1,-2},{-1,-0.25f} }); L ({ {-2,2},{-1,2},{-1,0.25f} }); thick.startNewSubPath (-1.4f, -0.25f); thick.lineTo (-0.6f, -0.25f); thick.startNewSubPath (-1.4f, 0.25f); thick.lineTo (-0.6f, 0.25f);
            L ({ {2,-2},{1,-2},{1,-0.95f} }); L ({ {2,2},{1,2},{1,0.95f} }); p.addRectangle (0.65f, -0.95f, 0.7f, 1.9f); arrow ({ 0.45f, -0.3f }, { 1, 0 }, 0.4f); arrow ({ 0.45f, 0.35f }, { 1, 0 }, 0.4f); L ({ {-0.15f,-0.3f},{0.2f,-0.3f} }); L ({ {-0.15f,0.35f},{0.2f,0.35f} }); break;
        case PartType::VCA: p.startNewSubPath (-2, -2); p.lineTo (-2, 2); p.lineTo (2, 0); p.closeSubPath(); L ({ {-3,-1},{-2,-1} }); L ({ {-3,1},{-2,1} }); L ({ {3,-1},{0,-1} }); L ({ {3,1},{0,1} }); L ({ {-1.4f,0.9f},{-0.1f,-0.5f} }); arrow ({ -0.1f, -0.5f }, { 0.68f, -0.73f }, 0.4f); break;
        case PartType::BucketBrigade: p.addRectangle (-2.4f, -1.7f, 4.8f, 3.4f); L ({ {-3,-1},{-2.4f,-1} }); L ({ {-3,1},{-2.4f,1} }); L ({ {3,-1},{2.4f,-1} }); L ({ {3,1},{2.4f,1} });
            for (float x : { -1.8f, -0.6f, 0.6f }) L ({ {x,-1.1f},{x + 0.15f,-0.1f},{x + 0.75f,-0.1f},{x + 0.9f,-1.1f} });       // buckets, and the clock that passes them on
            L ({ {-1.9f,1.1f},{-1.4f,1.1f},{-1.4f,0.5f},{-0.7f,0.5f},{-0.7f,1.1f},{0,1.1f},{0,0.5f},{0.7f,0.5f},{0.7f,1.1f},{1.4f,1.1f},{1.4f,0.5f},{1.9f,0.5f} }); break;
        case PartType::Tape:
            p.addRectangle (-3.2f, -3.6f, 6.4f, 7.2f); for (float y : { -2.0f, 0.0f, 2.0f }) L ({ {-4,y},{-3.2f,y} }); for (float y : { -3.0f, -1.0f, 1.0f, 3.0f }) L ({ {4,y},{3.2f,y} });
            circle (-1.4f, 0.9f, 1.1f); circle (1.4f, 0.9f, 1.1f); circle (-1.4f, 0.9f, 0.25f); circle (1.4f, 0.9f, 0.25f); L ({ {-2.45f,0.6f},{-2.2f,-1.5f},{2.2f,-1.5f},{2.45f,0.6f} }); for (float x : { -1.8f, -0.6f, 0.4f, 1.4f }) { thick.startNewSubPath (x, -1.6f); thick.lineTo (x, -2.4f); } break;        // reels, and the tape over its heads
        case PartType::LightCell: p.addRoundedRectangle (-1.9f, -1.6f, 3.8f, 3.2f, 1.2f); L ({ {-2,-2},{-1,-2},{-1,-0.25f} }); L ({ {-2,2},{-1,2},{-1,0.25f} }); thick.startNewSubPath (-1.5f, -0.25f); thick.lineTo (-0.5f, -0.25f); thick.startNewSubPath (-1.5f, 0.25f); thick.lineTo (-0.5f, 0.25f);
            L ({ {2,-2},{1,-2},{1,-0.95f} }); L ({ {2,2},{1,2},{1,0.95f} }); p.addRectangle (0.65f, -0.95f, 0.7f, 1.9f); arrow ({ 0.45f, -0.5f }, { 1, 0 }, 0.4f); arrow ({ 0.45f, 0.5f }, { 1, 0 }, 0.4f); L ({ {-0.15f,-0.5f},{0.2f,-0.5f} }); L ({ {-0.15f,0.5f},{0.2f,0.5f} }); break;
        case PartType::Ground: L ({ {0,0},{0,0.6f} }); L ({ {-0.8f,0.6f},{0.8f,0.6f} }); L ({ {-0.5f,0.95f},{0.5f,0.95f} }); L ({ {-0.2f,1.3f},{0.2f,1.3f} }); break;
        case PartType::Label: L ({ {0,0},{0,-0.5f} }); circle (0, -0.75f, 0.25f); break;
        case PartType::NumTypes: break;
    }
    g.setColour (col);
    g.strokePath (p, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), t);
    g.strokePath (thick, juce::PathStrokeType (th * 1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::butt), t);
    g.fillPath (fill, t);
}

static juce::String valueText (const Part& p)
{
    switch (p.type)
    {
        case PartType::Triode: case PartType::Pentode: case PartType::Rectifier: case PartType::Diode: case PartType::BJT: case PartType::JFET: case PartType::OpAmp: return juce::String (p.get ("model")) + (p.get ("tweak").empty() ? "" : " *");
        case PartType::Pot: return juce::String (p.get ("value")) + (p.get ("taper") == "audio" ? " A" : (p.get ("taper") == "linear" ? " L" : (p.get ("taper") == "equalizer" ? " EQ" : " RA")));
        case PartType::Resistor: case PartType::Capacitor: case PartType::Inductor: return juce::String (p.get ("value"));
        case PartType::BucketBrigade: return juce::String (p.get ("dmin")) + " to " + juce::String (p.get ("dmax"));
        case PartType::LightCell: return "T4"; case PartType::Tape: return p.get ("moves") == "the motor" ? "" : "sliding head";
        case PartType::VCA: return "gain " + juce::String (p.get ("gain"));
        case PartType::Output: return p.get ("side") == "right" ? "right speaker" : "";
        case PartType::VDC: return juce::String (p.get ("value")) + " V"; case PartType::VAC: return juce::String (p.get ("value")) + " V~";
        case PartType::OutputTransformer: case PartType::UltralinearTransformer: case PartType::Transformer: return juce::String (p.get ("zp")) + " : " + juce::String (p.get ("zs"));
        case PartType::PowerTransformer: return juce::String (p.get ("value")) + "-0-" + juce::String (p.get ("value")) + " V~";
        default: return {};
    }
}

SchematicView::SchematicView (SolderProcessor& p) : proc (p)
{
    setWantsKeyboardFocus (true);
    setTitle ("Schematic"); setDescription ("Circuit drawing. Use the parts list for a keyboard-friendly view of the same circuit.");
    schematicChanged (true);
    startTimerHz (6);
}

void SchematicView::timerCallback() { if (isShowing() && showVoltages && drag == Drag::none && tool != Tool::place) repaint(); }

void SchematicView::schematicChanged (bool newAmp)
{
    std::vector<std::pair<std::string, size_t>> on;                           // pins on the selected net: nets are numbered afresh after every change
    if (! newAmp && netSel > 0) for (size_t i = 0; i < sch.parts.size() && i < nets.pinNet.size(); ++i) for (size_t k = 0; k < nets.pinNet[i].size(); ++k) if (nets.pinNet[i][k] == netSel) on.push_back ({ sch.parts[i].name, k });
    sch = proc.edit().schematic(); drawing = proc.edit().drawing;
    if (newAmp) { selParts.clear(); selWires.clear(); netSel = -1; wirePts.clear(); needFit = true; if (getWidth() > 0) zoomToFit(); }
    else
    {
        for (auto it = selParts.begin(); it != selParts.end();) it = *it >= (int) sch.parts.size() ? selParts.erase (it) : std::next (it);
        for (auto it = selWires.begin(); it != selWires.end();) it = *it >= (int) sch.wires.size() ? selWires.erase (it) : std::next (it);
    }
    updateNets();
    if (! on.empty())
    {
        netSel = -1; for (auto& [name, k] : on) if (const int i = name.empty() ? -1 : sch.findPart (name); i >= 0 && k < nets.pinNet[(size_t) i].size()) { netSel = nets.pinNet[(size_t) i][k]; break; }
        proc.edit().engine.probeNode = juce::jmax (0, netSel);
    }
    repaint();
}

void SchematicView::updateMarks()
{
    marks = {}; if (proc.focused() > 0) return; const auto* original = findOriginal (sch, SolderProcessor::originals()); if (original == nullptr) return;
    auto say = [&] (const std::string& part, const juce::String& t) { if (const int i = sch.findPart (part); i >= 0) marks.parts[i] = t; };
    for (auto* m : modsIn (SolderProcessor::mods(), sch, *original))
    {
        for (auto& l : m->lines (*original)) if (l.part != "Wiring") { if (l.from.empty()) say (l.part, "added"); else if (! l.to.empty()) say (l.part, "was " + juce::String::fromUTF8 (l.from.c_str())); else if (const int o = original->findPart (l.part); o >= 0) marks.gone.push_back (original->parts[(size_t) o]); }
        for (auto& c : m->changes)
        {
            if (c.kind == Mod::Change::cut) marks.cut.push_back (c.w);
            if (c.kind == Mod::Change::wire) for (size_t i = 0; i < sch.wires.size(); ++i) { auto& w = sch.wires[i]; if (w.x1 == c.w.x1 && w.y1 == c.w.y1 && w.x2 == c.w.x2 && w.y2 == c.w.y2) marks.wires.insert ((int) i); }
            if (c.kind == Mod::Change::add) for (size_t i = 0; i < sch.parts.size(); ++i) { auto& p = sch.parts[i]; if (p.type == c.added.type && p.x == c.added.x && p.y == c.added.y) marks.parts.insert ({ (int) i, juce::String() }); }
        }
    }
}

juce::Rectangle<float> SchematicView::boundsOf (const std::vector<Part>& v) const { juce::Rectangle<float> r; for (size_t i = 0; i < v.size(); ++i) r = i == 0 ? partBounds (v[i]) : r.getUnion (partBounds (v[i])); return r; }

void SchematicView::showMod (const Mod& m, const Schematic& original)
{
    std::vector<Part> v; auto spot = [&] (int x, int y) { Part p; p.type = PartType::Label; p.x = x; p.y = y; v.push_back (p); };
    for (auto& c : m.changes)
    {
        if (c.kind == Mod::Change::add) v.push_back (c.added);
        else if (c.kind == Mod::Change::wire || c.kind == Mod::Change::cut) { spot (c.w.x1, c.w.y1); spot (c.w.x2, c.w.y2); }
        else if (c.part.empty()) spot (c.at.x, c.at.y);
        else if (const int i = sch.findPart (c.part); i >= 0) v.push_back (sch.parts[(size_t) i]); else if (const int o = original.findPart (c.part); o >= 0) v.push_back (original.parts[(size_t) o]);
    }
    if (v.empty() || getWidth() < 20) return; const auto r = boundsOf (v).expanded (14, 10);
    unit = juce::jlimit (1.5f, 13.0f, juce::jmin ((float) getWidth() / r.getWidth(), (float) getHeight() / r.getHeight())); off = PF ((float) getWidth() / 2, (float) getHeight() / 2) - r.getCentre() * unit; needFit = false; repaint();
}

void SchematicView::updateNets()
{
    nets = sch.extractNets(); updateMarks();
    if (netSel >= (int) nets.netNames.size()) netSel = -1;
    // One voltage readout per net: on the longest wire of that net that touches a tube, transistor or supply pin
    readouts.clear();
    std::vector<int> best (nets.netNames.size(), -1); std::vector<float> score (nets.netNames.size(), -1);
    std::vector<int> pins (nets.netNames.size(), 0);
    for (size_t i = 0; i < sch.parts.size(); ++i) if (sch.parts[i].type != PartType::Label) for (int n : nets.pinNet[i]) ++pins[(size_t) n];
    for (size_t i = 0; i < sch.wires.size(); ++i)
    {
        const int n = nets.wireNet[i]; if (n == 0 || pins[(size_t) n] < 2) continue;
        auto& w = sch.wires[i];
        const float len = (float) (std::abs (w.x2 - w.x1) + std::abs (w.y2 - w.y1)) + (w.y1 == w.y2 ? 1.5f : 0.0f);
        if (len > score[(size_t) n]) { score[(size_t) n] = len; best[(size_t) n] = (int) i; }
    }
    for (size_t n = 0; n < best.size(); ++n) if (best[n] >= 0) { auto& w = sch.wires[(size_t) best[n]]; readouts.push_back ({ (int) n, { (float) (w.x1 + w.x2) / 2, (float) (w.y1 + w.y2) / 2 } }); }
}

juce::Rectangle<float> SchematicView::partBounds (const Part& p) const
{
    auto& d = partDef (p.type);
    const auto a = p.transform (d.x0, d.y0), b = p.transform (d.x1, d.y1);
    return juce::Rectangle<float> (PF ((float) a.x, (float) a.y), PF ((float) b.x, (float) b.y));
}

void SchematicView::zoomToFit()
{
    if (sch.parts.empty() || getWidth() < 20) { unit = 10; off = { 60, 60 }; repaint(); return; }
    auto r = partBounds (sch.parts[0]); for (auto& p : sch.parts) r = r.getUnion (partBounds (p));
    r = r.expanded (3);
    unit = juce::jlimit (1.5f, 16.0f, juce::jmin ((float) getWidth() / r.getWidth(), (float) getHeight() / r.getHeight()));
    off = PF ((float) getWidth() / 2, (float) getHeight() / 2) - r.getCentre() * unit;
    needFit = true; repaint();
}
bool SchematicView::showsEverything() const { for (auto& p : sch.parts) { const auto b = partBounds (p); if (! getLocalBounds().toFloat().contains (juce::Rectangle<float> (toScreen (b.getX(), b.getY()), toScreen (b.getRight(), b.getBottom())))) return false; } return true; }
void SchematicView::zoomBy (float f, PF about) { needFit = false; const float nu = juce::jlimit (1.5f, 40.0f, unit * f); off = about - (about - off) * (nu / unit); unit = nu; repaint(); }

void SchematicView::paint (juce::Graphics& g)
{
    g.fillAll (theme::paper);
    {   // drafting grid
        const float step = unit * (unit < 7 ? 10.0f : 5.0f);
        g.setColour (theme::grid);
        for (float x = std::fmod (off.x, step); x < (float) getWidth(); x += step) g.drawVerticalLine ((int) x, 0, (float) getHeight());
        for (float y = std::fmod (off.y, step); y < (float) getHeight(); y += step) g.drawHorizontalLine ((int) y, 0, (float) getWidth());
    }
    const auto& s = previewing ? preview : sch;
    const float th = juce::jlimit (1.0f, 2.6f, unit * 0.15f);
    auto clip = g.getClipBounds().toFloat();

    const bool marked = ! previewing; const auto glow = theme::amber.withAlpha (0.45f), said = juce::Colour (0xff8a5200);       // dark enough to read on paper
    if (marked) { g.setColour (glow); for (int i : marks.wires) { auto& w = s.wires[(size_t) i]; g.drawLine ({ toScreen ((float) w.x1, (float) w.y1), toScreen ((float) w.x2, (float) w.y2) }, th * 5); }
                  g.setColour (theme::amber); const float dash[] = { th * 3, th * 2.5f }; for (auto& w : marks.cut) g.drawDashedLine ({ toScreen ((float) w.x1, (float) w.y1), toScreen ((float) w.x2, (float) w.y2) }, dash, 2, th); }
    for (size_t i = 0; i < s.wires.size(); ++i)
    {
        auto& w = s.wires[i];
        const bool sel = ! previewing && selWires.count ((int) i), hot = ! previewing && netSel > 0 && i < nets.wireNet.size() && nets.wireNet[i] == netSel;
        g.setColour (sel ? theme::blue : (hot ? theme::pencil : theme::ink));
        g.drawLine ({ toScreen ((float) w.x1, (float) w.y1), toScreen ((float) w.x2, (float) w.y2) }, sel || hot ? th * 1.7f : th);
    }
    if (! previewing) { g.setColour (theme::ink); for (auto& j : nets.junctions) { const auto c = toScreen ((float) j.x, (float) j.y); const float r = juce::jmax (1.8f, unit * 0.24f); g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r); } }

    const float fs = juce::jlimit (6.0f, 20.0f, unit * 1.3f);
    const bool text = unit >= 3.9f;
    for (size_t i = 0; i < s.parts.size(); ++i)
    {
        auto& p = s.parts[i];
        const auto b = partBounds (p); const auto tl = toScreen (b.getX(), b.getY()), br = toScreen (b.getRight(), b.getBottom());
        juce::Rectangle<float> sb (tl, br);
        if (! clip.intersects (sb.expanded (unit * 8))) continue;
        const bool sel = selParts.count ((int) i) > 0;
        if (sel) { g.setColour (theme::blue.withAlpha (0.13f)); g.fillRoundedRectangle (sb.expanded (unit * 0.4f), 4); }
        const auto c = sel ? theme::blue : theme::ink;
        juce::String was; if (const auto m = marks.parts.find ((int) i); marked && m != marks.parts.end()) { was = m->second; g.setColour (glow); g.fillRoundedRectangle (sb.expanded (unit * 0.5f), 4); }
        drawPartSymbol (g, p, toScreen ((float) p.x, (float) p.y), unit, c, th);
        if (! text || p.type == PartType::Ground) continue;
        g.setColour (c);
        if (p.type == PartType::Label)
        {
            g.setFont (theme::font (fs, 600));
            const auto n = juce::String::fromUTF8 (p.get ("value").c_str()); const auto e = toScreen ((float) p.x, (float) p.y);
            const float o = unit * 1.15f; const int r = p.rot & 3;
            const auto box = juce::Rectangle<float> (140, fs + 2);
            if (r == 0)      g.drawText (n, box.withCentre ({ e.x, e.y - o - fs * 0.6f }), juce::Justification::centred, false);
            else if (r == 2) g.drawText (n, box.withCentre ({ e.x, e.y + o + fs * 0.6f }), juce::Justification::centred, false);
            else if (r == 1) g.drawText (n, box.withPosition (e.x + o, e.y - fs * 0.55f), juce::Justification::centredLeft, false);
            else             g.drawText (n, box.withPosition (e.x - o - 140, e.y - fs * 0.55f), juce::Justification::centredRight, false);
            continue;
        }
        const auto name = juce::String::fromUTF8 (p.name.c_str()); auto val = valueText (p);
        const auto knob = juce::String::fromUTF8 (p.get ("knob").c_str());
        const bool vertical = b.getHeight() > b.getWidth() * 1.2f, small = p.type <= PartType::VAC || p.type == PartType::Diode;
        const auto fn = theme::font (fs, 600), fv = theme::font (fs, 400);
        if (small && ! vertical)
        {
            // name above, value beside it
            g.setFont (fn); const float wn = juce::GlyphArrangement::getStringWidth (fn, name), wv = juce::GlyphArrangement::getStringWidth (fv, val), gap = fs * 0.35f, x0 = sb.getCentreX() - (wn + gap + wv) / 2, y = sb.getY() - fs * (p.type == PartType::Capacitor ? 1.0f : 0.85f) + unit * 0.12f + (p.type == PartType::Pot && p.pin (1).y < p.y ? unit * 3.2f + fs * (knob.isNotEmpty() ? 1.3f : 0.4f) : 0.0f);      // wiper on top: text underneath
            g.setColour (c.withMultipliedAlpha (0.62f)); g.drawText (name, juce::Rectangle<float> (x0, y, wn + 4, fs), juce::Justification::centredLeft, false);
            g.setFont (fv); g.setColour (c); g.drawText (val, juce::Rectangle<float> (x0 + wn + gap, y, wv + 6, fs), juce::Justification::centredLeft, false);
            if (was.isNotEmpty()) { g.setColour (said); g.setFont (fn); g.drawText (was, juce::Rectangle<float> (x0 + wn + gap + wv + gap, y, 140, fs), juce::Justification::centredLeft, false); }
            if (knob.isNotEmpty()) { g.setFont (fn); g.drawText (knob, juce::Rectangle<float> (120, fs).withCentre ({ sb.getCentreX(), y - fs * 0.5f }), juce::Justification::centred, false); }
        }
        else
        {
            const bool power = p.type == PartType::Pentode;                               // its screen lead is on the right
            const bool leftSide = (p.type == PartType::Pot && p.pin (1).x > p.x) || power;   // keep clear of the wiper
            float x = small ? toScreen ((float) p.x, 0).x + unit * 0.95f : sb.getRight() + unit * 0.1f; float y = small ? sb.getCentreY() - fs : sb.getY() - fs * 0.25f;
            if (p.type == PartType::Triode || p.type == PartType::Pentode || p.type == PartType::Rectifier) y = sb.getY() - fs * (power ? 0.95f : 0.8f);
            if (p.type == PartType::OutputTransformer || p.type == PartType::UltralinearTransformer || p.type == PartType::Transformer || p.type == PartType::PowerTransformer || p.type == PartType::Speaker || p.type == PartType::SpringTank || p.type == PartType::Optocoupler || p.type == PartType::LightCell || p.type == PartType::Tape || p.type == PartType::BucketBrigade || p.type == PartType::Input || p.type == PartType::Output) { x = sb.getX(); y = sb.getY() - fs * 2.1f; }
            if (p.type == PartType::BJT || p.type == PartType::JFET) { x += unit * 0.42f; y -= fs * 0.35f; }       // clear of the circle
            if (p.type == PartType::OpAmp || p.type == PartType::VCA) { x = sb.getCentreX() - unit * 0.6f; y = sb.getBottom() + fs * 0.15f; }
            const auto just = leftSide ? juce::Justification::centredRight : juce::Justification::centredLeft;
            if (leftSide) x = toScreen ((float) p.x, 0).x - unit * (power ? 1.5f : 0.9f) - 140;
            int row = 0; auto put = [&] (const juce::String& t, const juce::Font& f, float a) { if (t.isEmpty()) return; g.setFont (f); g.setColour (c.withMultipliedAlpha (a)); g.drawText (t, juce::Rectangle<float> (x, y + (float) row++ * fs * 0.98f, 140, fs), just, false); };
            if (knob.isNotEmpty()) { y -= fs * 0.5f; put (knob, fn, 1.0f); }
            put (name, fn, knob.isEmpty() ? 0.62f : 0.5f); put (val, fv, 1.0f);
            if (was.isNotEmpty()) { g.setFont (fn); g.setColour (said); g.drawText (was, juce::Rectangle<float> (x, y + (float) row * fs * 0.98f, 140, fs), just, false); }
        }
    }
    if (marked) for (auto& p : marks.gone)      // where a part used to be
    {
        const auto b = partBounds (p); const juce::Rectangle<float> sb (toScreen (b.getX(), b.getY()), toScreen (b.getRight(), b.getBottom())); g.setColour (glow.withMultipliedAlpha (0.5f)); g.fillRoundedRectangle (sb.expanded (unit * 0.5f), 4);
        drawPartSymbol (g, p, toScreen ((float) p.x, (float) p.y), unit, theme::ink.withAlpha (0.3f), th); if (! text) continue;
        const auto f = theme::font (fs, 600); const auto n = juce::String::fromUTF8 (p.name.c_str()) + " removed"; auto box = juce::Rectangle<float> (juce::GlyphArrangement::getStringWidth (f, n) + 4, fs * 1.05f);
        box = b.getHeight() > b.getWidth() * 1.2f ? box.withPosition (toScreen ((float) p.x, 0).x + unit * 0.95f, sb.getCentreY() - fs * 0.5f) : box.withCentre ({ sb.getCentreX(), sb.getY() - fs * 0.6f });
        g.setColour (theme::paper.withAlpha (0.9f)); g.fillRect (box); g.setColour (said); g.setFont (f); g.drawText (n, box, juce::Justification::centred, false);
    }

    if (proc.edit().auditioning()) { const juce::String t ("You're hearing the amp before its mods"); const auto f = theme::font (15, 600); const auto box = juce::Rectangle<float> (juce::GlyphArrangement::getStringWidth (f, t) + 24, 26).withPosition (10, 10); g.setColour (theme::amber); g.fillRoundedRectangle (box, 4); g.setColour (theme::enamelLo); g.setFont (f); g.drawText (t, box, juce::Justification::centred, false); }
    else if (showVoltages && ! previewing && text)
        if (auto r = proc.edit().engine.current())
        {
            const float vf = juce::jlimit (6.0f, 16.0f, unit * 1.15f);
            g.setFont (theme::font (vf, 600));
            for (auto& ro : readouts)
                if (ro.first < (int) r->nodeVolts.size() && r->nodeVolts.size() == nets.netNames.size())
                {
                    const float v = r->nodeVolts[(size_t) ro.first].load();
                    if (std::abs (v) < 0.05f && ro.first != netSel) continue;
                    const auto t = theme::volts (v); const auto q = toScreen (ro.second.x, ro.second.y);
                    const auto box = juce::Rectangle<float> (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), t) + 5, vf * 1.02f).withCentre (q);
                    g.setColour (theme::paper.withAlpha (0.94f)); g.fillRect (box); g.setColour (theme::pencil); g.drawText (t, box, juce::Justification::centred, false);
                }
        }

    if (tool == Tool::wire)
    {
        const auto m = toGrid (mouse); const auto c = toScreen ((float) m.x, (float) m.y);
        g.setColour (theme::blue); g.drawEllipse (c.x - 4, c.y - 4, 8, 8, 1.5f);
        if (! wirePts.empty())
        {
            for (size_t i = 0; i + 1 < wirePts.size(); ++i) g.drawLine ({ toScreen ((float) wirePts[i].x, (float) wirePts[i].y), toScreen ((float) wirePts[i+1].x, (float) wirePts[i+1].y) }, th * 1.4f);
            const auto a = wirePts.back(); const Point e = wireVerticalFirst ? Point { a.x, m.y } : Point { m.x, a.y };
            g.drawLine ({ toScreen ((float) a.x, (float) a.y), toScreen ((float) e.x, (float) e.y) }, th * 1.4f); g.drawLine ({ toScreen ((float) e.x, (float) e.y), c }, th * 1.4f);
        }
    }
    if (tool == Tool::place && isMouseOver()) { const auto m = toGrid (mouse); drawPartSymbol (g, placing, toScreen ((float) m.x, (float) m.y), unit, theme::blue, th); }
    if (drag == Drag::box) { const juce::Rectangle<float> r (boxStart, boxEnd); g.setColour (theme::blue.withAlpha (0.1f)); g.fillRect (r); g.setColour (theme::blue); g.drawRect (r, 1); }
    if (hasKeyboardFocus (false)) { g.setColour (theme::amber.withAlpha (0.7f)); g.drawRect (getLocalBounds(), 1); }
    if (sch.parts.empty()) { g.setColour (theme::inkSoft); g.setFont (theme::font (18)); g.drawText ("Empty board. Pick a part on the left and click here to place it.", getLocalBounds(), juce::Justification::centred); }
}

int SchematicView::partAt (PF p) const
{
    const PF q ((p.x - off.x) / unit, (p.y - off.y) / unit); int best = -1; float area = 1e9f;
    for (size_t i = 0; i < sch.parts.size(); ++i) { const auto b = partBounds (sch.parts[i]).expanded (0.25f); if (b.contains (q) && b.getWidth() * b.getHeight() < area) { best = (int) i; area = b.getWidth() * b.getHeight(); } }
    return best;
}
int SchematicView::wireAt (PF p) const
{
    for (size_t i = 0; i < sch.wires.size(); ++i) { auto& w = sch.wires[i]; PF n; if (juce::Line<float> (toScreen ((float) w.x1, (float) w.y1), toScreen ((float) w.x2, (float) w.y2)).getDistanceFromPoint (p, n) < 5.0f) return (int) i; }
    return -1;
}
bool SchematicView::isConnectionPoint (Point p) const
{
    if (nets.pointNet.count (p)) return true;
    for (auto& w : sch.wires) if ((w.x1 == w.x2 && w.x1 == p.x && p.y >= juce::jmin (w.y1, w.y2) && p.y <= juce::jmax (w.y1, w.y2)) || (w.y1 == w.y2 && w.y1 == p.y && p.x >= juce::jmin (w.x1, w.x2) && p.x <= juce::jmax (w.x1, w.x2))) return true;
    return false;
}

void SchematicView::setTool (Tool t) { tool = t; wirePts.clear(); setMouseCursor (t == Tool::select ? juce::MouseCursor::NormalCursor : juce::MouseCursor::CrosshairCursor); if (onToolChange) onToolChange(); repaint(); }
void SchematicView::setWireTool (bool on) { setTool (on ? Tool::wire : Tool::select); }
void SchematicView::selectNet (int net)
{
    selParts.clear(); selWires.clear(); netSel = net; proc.edit().engine.probeNode = juce::jmax (0, net);
    if (onSelection) onSelection();
    repaint();
}
void SchematicView::selectWire (int i) { selectNet (i >= 0 && i < (int) nets.wireNet.size() ? nets.wireNet[(size_t) i] : -1); if (netSel >= 0) selWires = { i }; }
void SchematicView::beginPlacing (PartType t) { placing = sch.makePart (t, 0, 0); setTool (Tool::place); grabKeyboardFocus(); }

void SchematicView::selectPart (int i, bool centre)
{
    selParts.clear(); selWires.clear(); netSel = -1; proc.edit().engine.probeNode = 0;
    if (i >= 0 && i < (int) sch.parts.size()) { selParts.insert (i); if (centre) { auto& p = sch.parts[(size_t) i]; const auto q = toScreen ((float) p.x, (float) p.y); if (! getLocalBounds().toFloat().reduced (30).contains (q)) off += getLocalBounds().toFloat().getCentre() - q; } }
    if (onSelection) onSelection();
    repaint();
}

// Moves the selection; wires attached to moved pins stretch and stay orthogonal.
Schematic SchematicView::moved (int dx, int dy, std::set<int>& kept) const
{
    Schematic s = sch; kept = selWires; if (dx == 0 && dy == 0) return s; kept.clear();
    std::set<Point> pins;
    for (int i : selParts) for (int k = 0; k < (int) partDef (s.parts[(size_t) i].type).pins.size(); ++k) pins.insert (s.parts[(size_t) i].pin (k));
    for (int i : selWires) { auto& w = s.wires[(size_t) i]; pins.insert ({ w.x1, w.y1 }); pins.insert ({ w.x2, w.y2 }); }
    for (int i : selParts) { s.parts[(size_t) i].x += dx; s.parts[(size_t) i].y += dy; }
    std::vector<Wire> out;
    for (size_t i = 0; i < s.wires.size(); ++i)
    {
        Wire w = s.wires[i];
        const bool a = selWires.count ((int) i) || pins.count ({ w.x1, w.y1 }), b = selWires.count ((int) i) || pins.count ({ w.x2, w.y2 });
        const bool horiz = w.y1 == w.y2 && w.x1 != w.x2;
        if (a) { w.x1 += dx; w.y1 += dy; } if (b) { w.x2 += dx; w.y2 += dy; }
        if (selWires.count ((int) i)) kept.insert ((int) out.size());       // a stretched wire becomes two, so the numbers shift
        if (w.x1 != w.x2 && w.y1 != w.y2 && ! (a && b))
        {
            // keep the original direction at the end that didn't move
            const Point fixed = a ? Point { w.x2, w.y2 } : Point { w.x1, w.y1 }, mv = a ? Point { w.x1, w.y1 } : Point { w.x2, w.y2 };
            const Point e = horiz ? Point { mv.x, fixed.y } : Point { fixed.x, mv.y };
            out.push_back ({ fixed.x, fixed.y, e.x, e.y }); out.push_back ({ e.x, e.y, mv.x, mv.y });
        }
        else out.push_back (w);
    }
    s.wires = std::move (out);
    return s;
}

void SchematicView::tidy (Schematic& s, std::set<int>& selected)
{
    auto drop = [&] (size_t k) { s.wires.erase (s.wires.begin() + (long) k); std::set<int> r; for (int i : selected) if (i != (int) k) r.insert (i > (int) k ? i - 1 : i); selected = std::move (r); };
    for (size_t i = s.wires.size(); i-- > 0;) if (const auto& w = s.wires[i]; w.x1 == w.x2 && w.y1 == w.y2) drop (i);
    for (size_t i = 0; i < s.wires.size(); ++i) for (size_t j = s.wires.size(); j-- > i + 1;) { auto &a = s.wires[i], &b = s.wires[j]; if ((a.x1 == b.x1 && a.y1 == b.y1 && a.x2 == b.x2 && a.y2 == b.y2) || (a.x1 == b.x2 && a.y1 == b.y2 && a.x2 == b.x1 && a.y2 == b.y1)) { if (selected.count ((int) j)) selected.insert ((int) i); drop (j); } }
}

void SchematicView::commit (const Schematic& n) { Schematic s = n; tidy (s, selWires); proc.edit().setSchematic (s, CircuitSlot::sameAmp); schematicChanged (false); if (onSelection) onSelection(); }

void SchematicView::sync()
{
    const bool other = drawing != proc.edit().drawing; if (! other && sch.toText() == proc.edit().schematic().toText()) return;
    previewing = false; if (drag == Drag::move) drag = Drag::none; schematicChanged (other); if (onSelection) onSelection();
}

void SchematicView::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus(); mouse = e.position; const auto g = toGrid (e.position);
    if (e.mods.isMiddleButtonDown() || e.mods.isRightButtonDown() || juce::KeyPress::isKeyCurrentlyDown (juce::KeyPress::spaceKey)) { if (tool != Tool::select && e.mods.isRightButtonDown()) { setTool (Tool::select); return; } drag = Drag::pan; panStart = e.position; offStart = off; return; }
    if (tool == Tool::place)
    {
        auto s = sch; auto p = placing; p.x = g.x; p.y = g.y; s.parts.push_back (p);
        const int idx = (int) s.parts.size() - 1; commit (s); selectPart (idx, false);
        placing = sch.makePart (p.type, 0, 0); placing.rot = p.rot; placing.mirror = p.mirror; placing.params = p.params; if (placing.params.count ("knob")) placing.params.erase ("knob");
        if (! e.mods.isShiftDown()) setTool (Tool::select);
        return;
    }
    if (tool == Tool::wire)
    {
        if (wirePts.empty()) { wirePts.push_back (g); repaint(); return; }
        const auto a = wirePts.back(); if (a == g) return;
        const Point c = wireVerticalFirst ? Point { a.x, g.y } : Point { g.x, a.y };
        if (! (c == a) && ! (c == g)) wirePts.push_back (c);
        wirePts.push_back (g);
        if (isConnectionPoint (g) || e.getNumberOfClicks() > 1)
        {
            auto s = sch; for (size_t i = 0; i + 1 < wirePts.size(); ++i) s.wires.push_back ({ wirePts[i].x, wirePts[i].y, wirePts[i+1].x, wirePts[i+1].y });
            wirePts.clear(); commit (s);
        }
        else { wireVerticalFirst = ! (wirePts[wirePts.size() - 2].x == wirePts.back().x); repaint(); }
        return;
    }
    const int p = partAt (e.position), w = p < 0 ? wireAt (e.position) : -1;
    const bool add = e.mods.isShiftDown() || e.mods.isCommandDown();
    if (p >= 0)
    {
        if (add) { if (! selParts.erase (p)) selParts.insert (p); } else if (! selParts.count (p)) { selParts = { p }; selWires.clear(); }
        netSel = -1; proc.edit().engine.probeNode = 0;
    }
    else if (w >= 0)
    {
        if (add) { if (! selWires.erase (w)) selWires.insert (w); } else if (! selWires.count (w)) { selWires = { w }; selParts.clear(); }
        netSel = nets.wireNet[(size_t) w]; proc.edit().engine.probeNode = juce::jmax (0, netSel);
    }
    else { if (! add) { selParts.clear(); selWires.clear(); netSel = -1; proc.edit().engine.probeNode = 0; } drag = Drag::box; boxStart = boxEnd = e.position; }
    if (p >= 0 || w >= 0) { drag = Drag::move; grabbed = g; lastDelta = {}; }
    if (onSelection) onSelection();
    repaint();
}
void SchematicView::mouseDrag (const juce::MouseEvent& e)
{
    mouse = e.position;
    if (drag == Drag::pan) { needFit = false; off = offStart + e.position - panStart; repaint(); }
    else if (drag == Drag::box) { boxEnd = e.position; repaint(); }
    else if (drag == Drag::move) { const auto g = toGrid (e.position); const Point d { g.x - grabbed.x, g.y - grabbed.y }; if (! (d == lastDelta)) { lastDelta = d; preview = moved (d.x, d.y, previewWires); previewing = true; repaint(); } }
}
void SchematicView::mouseUp (const juce::MouseEvent&)
{
    const auto d = drag; drag = Drag::none;
    if (d == Drag::move && previewing) { previewing = false; if (! (lastDelta == Point {})) { selWires = previewWires; commit (preview); } }
    if (d == Drag::box)
    {
        const juce::Rectangle<float> r (boxStart, boxEnd);
        if (r.getWidth() > 4 || r.getHeight() > 4)
        {
            for (size_t i = 0; i < sch.parts.size(); ++i) { const auto b = partBounds (sch.parts[i]); if (r.contains (toScreen (b.getCentreX(), b.getCentreY()))) selParts.insert ((int) i); }
            for (size_t i = 0; i < sch.wires.size(); ++i) { auto& w = sch.wires[i]; if (r.contains (toScreen ((float) w.x1, (float) w.y1)) && r.contains (toScreen ((float) w.x2, (float) w.y2))) selWires.insert ((int) i); }
            if (onSelection) onSelection();
        }
    }
    repaint();
}
void SchematicView::mouseMove (const juce::MouseEvent& e) { mouse = e.position; if (tool != Tool::select) repaint(); }
void SchematicView::mouseDoubleClick (const juce::MouseEvent& e) { if (tool == Tool::select && partAt (e.position) < 0 && wireAt (e.position) < 0) zoomToFit(); }
void SchematicView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (e.mods.isCommandDown() || e.mods.isAltDown() || ! w.isSmooth) zoomBy (std::exp (w.deltaY * 1.2f), e.position);
    else { needFit = false; off += PF (w.deltaX, w.deltaY) * 320.0f; repaint(); }
}
void SchematicView::mouseMagnify (const juce::MouseEvent& e, float f) { zoomBy (f, e.position); }

static void turn (Schematic& s, const std::set<int>& parts, const std::set<int>& wires, bool flip)
{
    if (parts.empty() && wires.empty()) return;
    int cx = 0, cy = 0;
    if (parts.size() == 1 && wires.empty()) { cx = s.parts[(size_t) *parts.begin()].x; cy = s.parts[(size_t) *parts.begin()].y; }
    else { int n = 0; for (int i : parts) { cx += s.parts[(size_t) i].x; cy += s.parts[(size_t) i].y; ++n; } if (n == 0) return; cx /= n; cy /= n; }
    auto tf = [&] (int& x, int& y) { const int dx = x - cx, dy = y - cy; if (flip) x = cx - dx; else { x = cx - dy; y = cy + dx; } };
    for (int i : parts) { auto& p = s.parts[(size_t) i]; tf (p.x, p.y); if (flip) { p.mirror = ! p.mirror; p.rot = (4 - p.rot) & 3; } else p.rot = (p.rot + 1) & 3; }
    for (int i : wires) { auto& w = s.wires[(size_t) i]; tf (w.x1, w.y1); tf (w.x2, w.y2); }
}
void SchematicView::rotateSelection() { if (tool == Tool::place) { placing.rot = (placing.rot + 1) & 3; repaint(); return; } if (selParts.empty()) return; auto s = sch; turn (s, selParts, selWires, false); commit (s); }
void SchematicView::flipSelection()   { if (tool == Tool::place) { placing.mirror = ! placing.mirror; placing.rot = (4 - placing.rot) & 3; repaint(); return; } if (selParts.empty()) return; auto s = sch; turn (s, selParts, selWires, true); commit (s); }
void SchematicView::deleteSelection()
{
    if (selParts.empty() && selWires.empty()) return;
    auto s = sch;
    for (auto it = selParts.rbegin(); it != selParts.rend(); ++it) s.parts.erase (s.parts.begin() + *it);
    for (auto it = selWires.rbegin(); it != selWires.rend(); ++it) s.wires.erase (s.wires.begin() + *it);
    selParts.clear(); selWires.clear(); netSel = -1; proc.edit().engine.probeNode = 0; commit (s);
}
void SchematicView::copySelection() { if (selParts.empty() && selWires.empty()) return; clipboard = {}; for (int i : selParts) clipboard.parts.push_back (sch.parts[(size_t) i]); for (int i : selWires) clipboard.wires.push_back (sch.wires[(size_t) i]); }
void SchematicView::paste()
{
    if (clipboard.parts.empty() && clipboard.wires.empty()) return;
    auto s = sch; selParts.clear(); selWires.clear();
    for (auto p : clipboard.parts) { if (p.type != PartType::Ground && p.type != PartType::Label) p.name = s.uniqueName (p.type); p.x += 3; p.y += 3; s.parts.push_back (p); selParts.insert ((int) s.parts.size() - 1); }
    for (auto w : clipboard.wires) { w.x1 += 3; w.x2 += 3; w.y1 += 3; w.y2 += 3; s.wires.push_back (w); selWires.insert ((int) s.wires.size() - 1); }
    for (auto& p : clipboard.parts) { p.x += 3; p.y += 3; } for (auto& w : clipboard.wires) { w.x1 += 3; w.x2 += 3; w.y1 += 3; w.y2 += 3; }
    commit (s);
}
void SchematicView::selectAll() { for (size_t i = 0; i < sch.parts.size(); ++i) selParts.insert ((int) i); for (size_t i = 0; i < sch.wires.size(); ++i) selWires.insert ((int) i); if (onSelection) onSelection(); repaint(); }

bool SchematicView::keyPressed (const juce::KeyPress& k)
{
    const auto m = k.getModifiers(); const int c = juce::CharacterFunctions::toLowerCase ((juce::juce_wchar) k.getKeyCode());
    if (m.isCommandDown())
    {
        if (c == 'z') { if (m.isShiftDown() ? proc.edit().redo() : proc.edit().undo()) sync(); return true; }
        if (c == 'y') { if (proc.edit().redo()) sync(); return true; }
        if (c == 'c') { copySelection(); return true; }
        if (c == 'x') { copySelection(); deleteSelection(); return true; }
        if (c == 'v') { paste(); return true; }
        if (c == 'd') { if (! selParts.empty() || ! selWires.empty()) { copySelection(); paste(); } return true; }
        if (c == 'a') { selectAll(); return true; }
        return false;
    }
    if (k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey) { deleteSelection(); return true; }
    if (k == juce::KeyPress::escapeKey) { if (tool == Tool::wire && ! wirePts.empty()) { wirePts.clear(); repaint(); } else if (tool != Tool::select) setTool (Tool::select); else selectPart (-1, false); return true; }
    if (c == 'w') { setWireTool (tool != Tool::wire); return true; }
    if (c == 'r') { rotateSelection(); return true; }
    if (c == 'f') { flipSelection(); return true; }
    if (c == '0') { zoomToFit(); return true; }
    if (c == '+' || c == '=') { zoomBy (1.2f, getLocalBounds().toFloat().getCentre()); return true; }
    if (c == '-') { zoomBy (1 / 1.2f, getLocalBounds().toFloat().getCentre()); return true; }
    int dx = 0, dy = 0;
    if (k.getKeyCode() == juce::KeyPress::leftKey) dx = -1; else if (k.getKeyCode() == juce::KeyPress::rightKey) dx = 1; else if (k.getKeyCode() == juce::KeyPress::upKey) dy = -1; else if (k.getKeyCode() == juce::KeyPress::downKey) dy = 1;
    if ((dx || dy) && (! selParts.empty() || ! selWires.empty())) { std::set<int> w; const auto s = moved (dx, dy, w); selWires = w; commit (s); return true; }
    return false;
}
