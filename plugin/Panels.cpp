#include "Panels.h"
#include "../core/Units.h"
using namespace solder;

// ------------------------------------------------------------------------------------------- Palette
struct Palette::Item : public juce::Button
{
    Item (PartType t) : juce::Button (partDef (t).title), type (t) { setTooltip (juce::String (partDef (t).title) + ". " + partDef (t).help); }
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        auto r = getLocalBounds().toFloat().reduced (1);
        g.setColour (theme::paper.withMultipliedBrightness (down ? 0.86f : (over ? 1.0f : 0.95f))); g.fillRoundedRectangle (r, 2);
        if (hasKeyboardFocus (true)) { g.setColour (theme::amber); g.drawRoundedRectangle (r, 2, 2); }
        Part p; p.type = type; auto& d = partDef (type);
        const float w = (float) juce::jmax (d.x1 - d.x0, 3), h = (float) juce::jmax (d.y1 - d.y0, 2);
        auto area = r.removeFromTop (r.getHeight() - 15).reduced (4, 3);
        const float u = juce::jmin (6.5f, juce::jmin (area.getWidth() / (w + 1.0f), area.getHeight() / (h + 1.2f)));
        drawPartSymbol (g, p, area.getCentre() - juce::Point<float> ((float) (d.x0 + d.x1) / 2, (float) (d.y0 + d.y1) / 2 + (type == PartType::Ground ? 0.3f : 0.0f)) * u, u, theme::ink, 1.2f);
        g.setFont (theme::font (11.5f, 500)); g.setColour (theme::ink);
        static const std::map<PartType, const char*> shortName { { PartType::OutputTransformer, "Push-pull OT" }, { PartType::UltralinearTransformer, "Ultralinear OT" }, { PartType::Transformer, "Transformer" }, { PartType::PowerTransformer, "Power trans." }, { PartType::Pentode, "Pentode" }, { PartType::BucketBrigade, "Delay chip" }, { PartType::VCA, "VCA" }, { PartType::Rectifier, "Rectifier" }, { PartType::Pot, "Pot" }, { PartType::BJT, "BJT" }, { PartType::SpringTank, "Spring tank" }, { PartType::Speaker, "Speaker" }, { PartType::Optocoupler, "Optocoupler" }, { PartType::Tape, "Tape echo" }, { PartType::LightCell, "Light cell" } };
        auto it = shortName.find (type);
        g.drawText (it != shortName.end() ? it->second : d.title, r, juce::Justification::centred, false);
    }
    PartType type;
};
struct Palette::Content : public juce::Component
{
    std::vector<std::unique_ptr<Item>> items; std::vector<std::pair<juce::String, int>> heads;
    void paint (juce::Graphics& g) override { g.setFont (theme::font (13, 600)); g.setColour (theme::chalkDim); for (auto& h : heads) g.drawText (h.first, 2, h.second, getWidth(), 18, juce::Justification::centredLeft); }
    void layout (int w)
    {
        heads.clear(); int y = 2, x = 0; const int cw = w / 2, ch = 52; juce::String last;
        for (auto& it : items)
        {
            const juce::String g (partDef (it->type).group);
            if (g != last) { if (x) { y += ch; x = 0; } if (last.isNotEmpty()) y += 6; heads.push_back ({ g, y }); y += 19; last = g; }
            it->setBounds (x * cw, y, cw, ch); if (++x == 2) { x = 0; y += ch; }
        }
        setSize (w, y + (x ? ch : 0) + 4);
    }
};
Palette::Palette (std::function<void (PartType)> cb) : content (std::make_unique<Content>())
{
    static const PartType order[] = { PartType::Resistor, PartType::Capacitor, PartType::Inductor, PartType::Pot, PartType::Switch, PartType::Rotary, PartType::Triode, PartType::Pentode, PartType::Rectifier, PartType::Ground, PartType::Label,
        PartType::OutputTransformer, PartType::UltralinearTransformer, PartType::Transformer, PartType::PowerTransformer, PartType::VDC, PartType::VAC, PartType::Input, PartType::Output, PartType::Speaker, PartType::SpringTank, PartType::Diode, PartType::BJT, PartType::JFET, PartType::OpAmp, PartType::Optocoupler, PartType::LightCell, PartType::BucketBrigade, PartType::Tape, PartType::VCA };
    for (auto t : order) { auto i = std::make_unique<Item> (t); i->onClick = [cb, t] { cb (t); }; content->addAndMakeVisible (*i); content->items.push_back (std::move (i)); }
    vp.setViewedComponent (content.get(), false); vp.setScrollBarsShown (true, false); vp.setScrollBarThickness (8); addAndMakeVisible (vp);
}
Palette::~Palette() = default;
void Palette::resized() { vp.setBounds (getLocalBounds()); content->layout (getWidth() - 10); }

// ------------------------------------------------------------------------------------------- Inspector
Inspector::Inspector (SolderProcessor& p, SchematicView& v) : proc (p), view (v)
{
    vp.setViewedComponent (&body, false); vp.setScrollBarsShown (true, false); vp.setScrollBarThickness (8); addAndMakeVisible (vp);
    for (auto* b : { &rot, &flip, &del }) addAndMakeVisible (b);
    rot.onClick = [this] { view.rotateSelection(); }; flip.onClick = [this] { view.flipSelection(); }; del.onClick = [this] { view.deleteSelection(); };
    rot.setTooltip ("Rotate (R)"); flip.setTooltip ("Flip (F)"); del.setTooltip ("Delete (Backspace)");
    refresh(); startTimerHz (4);
}
Inspector::~Inspector() { rows.clear(); }

void Inspector::addText (const juce::String& label, const std::string& key, const juce::String& value, const juce::String& unit, int height, bool multi)
{
    Row r; r.key = key; r.unit = unit; r.height = height;
    r.label = std::make_unique<juce::Label> ("", label); r.label->setFont (theme::font (14)); r.label->setColour (juce::Label::textColourId, theme::chalkDim); r.label->setMinimumHorizontalScale (0.8f);
    auto e = std::make_unique<juce::TextEditor>(); e->setFont (multi ? theme::font (14.5f) : theme::mono (14)); e->setMultiLine (multi, true); e->setReturnKeyStartsNewLine (false); e->setText (value, false); e->setTitle (label); if (! multi) { e->setIndents (6, 4); e->setSelectAllWhenFocused (true); }
    auto* raw = e.get();
    e->onReturnKey = [this, key, raw] { applyField (key, raw->getText()); }; e->onFocusLost = [this, key, raw] { applyField (key, raw->getText()); }; e->onEscapeKey = [this] { shownKey.clear(); juce::MessageManager::callAsync ([s = juce::Component::SafePointer<Inspector> (this)] { if (s) s->refresh(); }); };
    r.field = std::move (e); body.addAndMakeVisible (*r.label); body.addAndMakeVisible (*r.field); rows.push_back (std::move (r));
}
void Inspector::addChoice (const juce::String& label, const std::string& key, const juce::StringArray& items, const juce::String& value)
{
    Row r; r.key = key; r.label = std::make_unique<juce::Label> ("", label); r.label->setFont (theme::font (14)); r.label->setColour (juce::Label::textColourId, theme::chalkDim); r.label->setMinimumHorizontalScale (0.8f);
    auto c = std::make_unique<juce::ComboBox>(); c->addItemList (items, 1); c->setText (value, juce::dontSendNotification); c->setTitle (label);
    auto* raw = c.get(); c->onChange = [this, key, raw] { applyField (key, raw->getText()); };
    r.field = std::move (c); body.addAndMakeVisible (*r.label); body.addAndMakeVisible (*r.field); rows.push_back (std::move (r));
}

void Inspector::applyField (const std::string& key, const juce::String& text)
{
    auto s = proc.edit().schematic(); const int i = view.selectedPart(); const auto t = text.trim().toStdString();
    if (key == "@title") { if (s.title == t) return; s.title = t; }
    else if (key == "@notes") { if (s.notes == t) return; s.notes = t; }
    else if (i >= 0 && i < (int) s.parts.size())
    {
        auto& p = s.parts[(size_t) i];
        if (key == "@name") { if (t.empty() || p.name == t) return; for (auto* n : { &s.splitSignal, &s.splitSupply, &s.control, &s.controlFet, &s.controlFeed }) if (*n == p.name) *n = t; p.name = t; }
        else { if (p.get (key) == t) return; if (t.empty()) p.params.erase (key); else p.params[key] = t; }
    }
    else return;
    juce::MessageManager::callAsync ([v = juce::Component::SafePointer<SchematicView> (&view), s] { if (v) v->commit (s); });
}

void Inspector::refresh()
{
    const int i = view.selectedPart(); auto& s = proc.edit().schematic();
    std::string k = i >= 0 && i < (int) s.parts.size() ? "p" + std::to_string (i) : (view.selectedNet() > 0 ? "n" + std::to_string (view.selectedNet()) : "a");
    std::string state = k + s.title; if (k[0] == 'p') { auto& p = s.parts[(size_t) i]; state += p.name + partDef (p.type).id; for (auto& q : p.params) state += q.first + "=" + q.second + ";"; }
    if (state == shownKey) { timerCallback(); return; }
    shownKey = state; rows.clear(); help.clear(); readings.clear(); meter = -1;
    const bool part = k[0] == 'p';
    rot.setVisible (part); flip.setVisible (part); del.setVisible (part);
    if (part)
    {
        auto& p = s.parts[(size_t) i]; auto& d = partDef (p.type);
        heading = juce::String::fromUTF8 (p.name.c_str()); sub = d.title; help = d.help;
        if (p.type == PartType::Ground) heading = "Ground"; else if (p.type == PartType::Label) heading = juce::String::fromUTF8 (p.get ("value").c_str()); else addText ("Name", "@name", heading, "");
        for (auto& pd : d.params)
        {
            const auto v = juce::String::fromUTF8 (p.get (pd.key).c_str());
            if (pd.kind == ParamDef::Choice) { juce::StringArray a; for (auto& c : pd.choices) a.add (c); addChoice (pd.label, pd.key, a, v); }
            else if (pd.kind == ParamDef::Model) { juce::StringArray a; for (auto& c : modelNames (pd.modelKind)) a.add (c); addChoice (pd.label, pd.key, a, v); if (auto* m = findModel (p.get ("model"), pd.modelKind)) { help = juce::String (m->info) + ".\nModel parameters you can tweak:"; for (auto& kv : m->p) help << " " << kv.first << "=" << juce::String (formatValue (kv.second, 4)); } }
            else addText (pd.label, pd.key, v, pd.unit);
        }
    }
    else if (k[0] == 'n') { heading = view.netlist().netNames[(size_t) view.selectedNet()]; if (heading.startsWithChar ('n') && heading.substring (1).containsOnly ("0123456789")) heading = "Wire"; sub = "Scope is showing this point"; }
    else
    {
        heading = proc.edit().isPedal() ? "Pedal" : proc.edit().isRack() ? (s.control.empty() ? "Studio unit" : "Compressor") : "Amp"; sub = juce::String ((int) std::count_if (s.parts.begin(), s.parts.end(), [] (auto& p) { return p.type != PartType::Ground && p.type != PartType::Label; })) + " parts";
        addText ("Title", "@title", juce::String::fromUTF8 (s.title.c_str()), ""); addText ("Notes", "@notes", juce::String::fromUTF8 (s.notes.c_str()), "", 230, true);
        help = "Click a part to edit it. Click a wire to see its voltage and waveform.\n\nDrag to move, W draws a wire, R rotates, F flips. Scroll to pan, pinch or Cmd/Ctrl-scroll to zoom, 0 fits the drawing.";
    }
    timerCallback(); resized(); repaint();
}

void Inspector::timerCallback()
{
    readings.clear(); meter = -1; auto r = proc.edit().engine.current(); auto& s = proc.edit().schematic(); const int i = view.selectedPart();
    if (r != nullptr && ! proc.edit().auditioning() && r->nodeVolts.size() == view.netlist().netNames.size())
    {
        if (i >= 0 && i < (int) s.parts.size())
        {
            auto& p = s.parts[(size_t) i]; auto& pn = view.netlist().pinNet[(size_t) i]; auto& pins = partDef (p.type).pins;
            if (p.type != PartType::Ground && p.type != PartType::Label) for (size_t k = 0; k < pins.size(); ++k) readings.push_back (juce::String (pins[k].name) + "\t" + theme::volts (r->nodeVolts[(size_t) pn[k]].load()));
            for (auto& t : r->tubes) if (t->part == juce::String::fromUTF8 (p.name.c_str())) { readings.push_back ("plate current\t" + juce::String (t->amps.load() * 1000, 2) + " mA"); if (p.type == PartType::Pentode) readings.push_back ("screen current\t" + juce::String (t->screen.load() * 1000, 2) + " mA"); readings.push_back ("plate dissipation\t" + juce::String (t->watts.load(), 2) + " of " + juce::String (juce::roundToInt (t->maxWatts)) + " W"); meter = t->watts.load() / t->maxWatts; }
            if (p.type == PartType::Resistor) { double v = 0; if (parseValue (p.get ("value"), v) && v > 0) readings.push_back ("average current\t" + juce::String (formatValue (std::abs (r->nodeVolts[(size_t) pn[0]].load() - r->nodeVolts[(size_t) pn[1]].load()) / v)) + "A"); }
        }
        else if (view.selectedNet() > 0) readings.push_back ("average voltage\t" + theme::volts (r->nodeVolts[(size_t) view.selectedNet()].load()));
    }
    repaint();
}

void Inspector::resized()
{
    auto r = getLocalBounds().reduced (10, 8); r.removeFromTop (44);
    if (rot.isVisible()) { auto b = r.removeFromBottom (26); const int w = (b.getWidth() - 12) / 3; rot.setBounds (b.removeFromLeft (w)); b.removeFromLeft (6); flip.setBounds (b.removeFromLeft (w)); b.removeFromLeft (6); del.setBounds (b); r.removeFromBottom (8); }
    const int w = r.getWidth() - 10; int y = 0;
    for (auto& row : rows)
    {
        if (row.height > 40) { row.label->setBounds (0, y, w, 18); row.field->setBounds (0, y + 20, w, row.height); y += row.height + 26; }
        else if (row.key == "@title") { row.label->setBounds (0, y, w, 18); row.field->setBounds (0, y + 20, w, 26); y += 52; }
        else { const int f = 118; row.label->setBounds (0, y, w - f - 4, 26); row.field->setBounds (w - f, y, f, 26); y += 30; }
    }
    body.setSize (w, y + 2);
    vp.setBounds (r.removeFromTop (juce::jmin (y + 2, juce::jmax (60, r.getHeight() - 150)))); readingsY = (float) vp.getBottom() + 8;
}

void Inspector::paint (juce::Graphics& g)
{
    g.fillAll (theme::enamel); auto r = getLocalBounds().reduced (12, 8);
    g.setColour (theme::chalk); g.setFont (theme::font (21, 600)); g.drawText (heading, r.removeFromTop (22), juce::Justification::centredLeft, true);
    g.setColour (theme::chalkDim); g.setFont (theme::font (14)); g.drawText (sub, r.removeFromTop (17), juce::Justification::centredLeft, true);
    float y = readingsY; const float x = (float) r.getX(), w = (float) r.getWidth(); const float bottom = (float) (rot.isVisible() ? rot.getY() : getHeight()) - 6;
    if (! readings.empty())
    {
        g.setColour (theme::line); g.drawHorizontalLine ((int) y, x, x + w); y += 6;
        for (auto& t : readings) { if (y + 18 > bottom) break; const auto a = t.upToFirstOccurrenceOf ("\t", false, false), b = t.fromFirstOccurrenceOf ("\t", false, false); g.setFont (theme::font (14)); g.setColour (theme::chalkDim); g.drawText (a, juce::Rectangle<float> (x, y, w, 18), juce::Justification::centredLeft); g.setFont (theme::mono (13.5f)); g.setColour (juce::Colour (0xffff8f72)); g.drawText (b, juce::Rectangle<float> (x, y, w, 18), juce::Justification::centredRight); y += 19; }
        if (meter >= 0 && y + 10 < bottom) { juce::Rectangle<float> m (x, y + 2, w, 5); g.setColour (theme::enamelLo); g.fillRoundedRectangle (m, 2.5f); g.setColour (meter > 1 ? theme::pencil : (meter > 0.85f ? theme::amber : theme::ok)); g.fillRoundedRectangle (m.withWidth (w * juce::jlimit (0.0f, 1.0f, meter)), 2.5f); y += 12; }
        y += 6;
    }
    if (help.isNotEmpty() && y + 30 < bottom)
    {
        g.setColour (theme::line); g.drawHorizontalLine ((int) y, x, x + w); y += 6;
        juce::AttributedString a; a.append (help, theme::font (13.5f), theme::chalkDim); a.setLineSpacing (1.5f); juce::TextLayout l; l.createLayout (a, w); g.saveState(); g.reduceClipRegion (juce::Rectangle<float> (x, y, w, bottom - y).toNearestInt()); l.draw (g, { x, y, w, l.getHeight() }); g.restoreState();
    }
}

// ------------------------------------------------------------------------------------------- Parts table
struct ValueCell : public juce::Label
{
    ValueCell (PartsTable& t) : owner (t) { setEditable (false, true, false); setFont (theme::mono (13.5f)); setColour (juce::Label::textColourId, theme::chalk); setColour (juce::Label::backgroundWhenEditingColourId, theme::enamelLo); }
    void mouseDown (const juce::MouseEvent& e) override { owner.table.selectRow (row); juce::Label::mouseDown (e); }
    void textWasEdited() override { owner.setValue (row, getText()); }
    PartsTable& owner; int row = 0;
};
PartsTable::PartsTable (SolderProcessor& p, SchematicView& v) : proc (p), view (v)
{
    table.setModel (this); table.setRowHeight (23); table.setHeaderHeight (24); addAndMakeVisible (table); table.setTitle ("Parts list");
    const int f = juce::TableHeaderComponent::visible | juce::TableHeaderComponent::resizable; table.getHeader().addColumn ("Name", 1, 62, 40, 120, f); table.getHeader().addColumn ("Part", 2, 96, 50, 200, f); table.getHeader().addColumn ("Value", 3, 100, 60, 240, f); table.getHeader().setStretchToFitActive (true);
    refresh();
}
PartsTable::~PartsTable() { table.setModel (nullptr); }
void PartsTable::refresh()
{
    auto& s = proc.edit().schematic(); order.clear(); for (size_t i = 0; i < s.parts.size(); ++i) if (s.parts[i].type != PartType::Ground && s.parts[i].type != PartType::Label) order.push_back ((int) i);
    std::stable_sort (order.begin(), order.end(), [&] (int a, int b) { return juce::String (s.parts[(size_t) a].name).compareNatural (juce::String (s.parts[(size_t) b].name)) < 0; });
    internal = true; table.updateContent(); const int sel = view.selectedPart(); const auto it = std::find (order.begin(), order.end(), sel); if (it != order.end()) table.selectRow ((int) (it - order.begin())); else table.deselectAllRows(); internal = false; table.repaint();
}
void PartsTable::resized() { table.setBounds (getLocalBounds()); table.getHeader().resizeAllColumnsToFit (getWidth() - 10); }
static const char* mainKey (PartType t) { for (auto& p : partDef (t).params) { const std::string k (p.key); if (k == "value" || k == "model" || k == "zp" || k == "re" || k == "decay" || k == "fs" || k == "rs" || k == "rlit") return p.key; } return ""; }
void PartsTable::paintRowBackground (juce::Graphics& g, int row, int, int, bool sel) { g.fillAll (sel ? theme::blue : (row & 1 ? theme::enamel : theme::enamelLo)); }
void PartsTable::paintCell (juce::Graphics& g, int row, int col, int w, int h, bool)
{
    auto& s = proc.edit().schematic(); if (row >= (int) order.size() || order[(size_t) row] >= (int) s.parts.size()) return; auto& p = s.parts[(size_t) order[(size_t) row]];
    g.setColour (col == 1 ? theme::chalk : theme::chalkDim); g.setFont (theme::font (14, col == 1 ? 600 : 400)); g.drawText (col == 1 ? juce::String::fromUTF8 (p.name.c_str()) : juce::String (partDef (p.type).title), 6, 0, w - 8, h, juce::Justification::centredLeft, true);
}
juce::Component* PartsTable::refreshComponentForCell (int row, int col, bool, juce::Component* c)
{
    if (col != 3) { delete c; return nullptr; }
    auto* v = dynamic_cast<ValueCell*> (c); if (v == nullptr) { delete c; v = new ValueCell (*this); }
    v->row = row; auto& s = proc.edit().schematic(); if (row < (int) order.size() && order[(size_t) row] < (int) s.parts.size()) { auto& p = s.parts[(size_t) order[(size_t) row]]; v->setText (juce::String (p.get (mainKey (p.type))), juce::dontSendNotification); }
    return v;
}
void PartsTable::selectedRowsChanged (int row) { if (! internal && row >= 0 && row < (int) order.size()) view.selectPart (order[(size_t) row], true); }
void PartsTable::setValue (int row, const juce::String& t)
{
    auto s = proc.edit().schematic(); if (row >= (int) order.size()) return; auto& p = s.parts[(size_t) order[(size_t) row]]; const std::string k = mainKey (p.type); if (k.empty() || p.get (k) == t.trim().toStdString()) return;
    p.params[k] = t.trim().toStdString(); juce::MessageManager::callAsync ([v = juce::Component::SafePointer<SchematicView> (&view), s] { if (v) v->commit (s); });
}

// ------------------------------------------------------------------------------------------- Scope
ScopeView::ScopeView (SolderProcessor& p, SchematicView& v) : proc (p), view (v) { startTimerHz (25); }
void ScopeView::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff14211c)); auto r = getLocalBounds().toFloat(); auto plot = r.reduced (10, 8).withTrimmedTop (16);
    g.setColour (juce::Colour (0xff274036)); for (int i = 0; i <= 10; ++i) g.drawVerticalLine ((int) (plot.getX() + plot.getWidth() * (float) i / 10), plot.getY(), plot.getBottom()); for (int i = 0; i <= 4; ++i) g.drawHorizontalLine ((int) (plot.getY() + plot.getHeight() * (float) i / 4), plot.getX(), plot.getRight());
    const auto green = juce::Colour (0xff9fe8b5); g.setFont (theme::font (14));
    if (view.selectedNet() <= 0) { g.setColour (green.withAlpha (0.75f)); g.drawText ("Click a wire to put the scope probe on it.", r, juce::Justification::centred); return; }
    auto& sc = proc.edit().engine.scope; const int N = ScopeBuffer::size, show = juce::jmin (N / 2 - 1, (int) (proc.getSampleRate() * 0.02)), w = sc.write.load();
    if (show < 16) return;
    auto at = [&] (int back) { return sc.data[(size_t) ((w - 1 - back + 2 * N) % N)].load (std::memory_order_relaxed); };
    double mean = 0; float lo = 1e9f, hi = -1e9f; for (int i = 0; i < show * 2; ++i) { const float v = at (i); mean += v; lo = juce::jmin (lo, v); hi = juce::jmax (hi, v); } mean /= show * 2;
    int trig = show; for (int i = show; i < show * 2 - 1; ++i) if (at (i) >= mean && at (i + 1) < mean) { trig = i; break; }
    float span = juce::jmax (0.01f, juce::jmax (hi - (float) mean, (float) mean - lo)); const float e = std::pow (10.0f, std::floor (std::log10 (span))); const float full = span <= e * 1.001f ? e : (span <= 2 * e ? 2 * e : (span <= 5 * e ? 5 * e : 10 * e));
    juce::Path p; const int W = juce::jmax (2, (int) plot.getWidth());
    for (int x = 0; x < W; ++x) { const float v = at (juce::jmax (0, trig - (int) ((float) x / (float) W * (float) show))) - (float) mean; const float y = plot.getCentreY() - v / full * plot.getHeight() / 2; if (x) p.lineTo (plot.getX() + (float) x, y); else p.startNewSubPath (plot.getX(), y); }
    g.setColour (green); g.strokePath (p, juce::PathStrokeType (1.6f));
    g.setFont (theme::mono (12.5f)); g.drawText (theme::volts ((float) mean) + " DC   " + juce::String (formatValue ((hi - lo))) + "V p-p", juce::Rectangle<float> (plot.getX(), 4, plot.getWidth(), 18), juce::Justification::centredLeft); g.drawText (juce::String (formatValue (full / 2, 2)) + "V/div  2 ms/div", juce::Rectangle<float> (plot.getX(), 4, plot.getWidth(), 18), juce::Justification::centredRight);
}

// ------------------------------------------------------------------------------------------- Amp page
AmpPage::AmpPage (SolderProcessor& p) : proc (p), splitLink (*p.params.getParameter ("splitSim"), [this] (float v) { split.setToggleState (v > 0.5f, juce::dontSendNotification); }), 
    voltsLink (*p.params.getParameter ("lineVoltage"), [this] (float v) { volts.setToggleState (v > 0.5f, juce::dontSendNotification); lineChanged(); }), hertzLink (*p.params.getParameter ("lineFrequency"), [this] (float v) { hertz.setToggleState (v > 0.5f, juce::dontSendNotification); }), feedbackLink (p.params, "ampFeedback", feedback),
    distance (p, "ampFeedbackDistance", "Distance", "m", "How far the guitar is from the amp. Closer is stronger, and every distance favors other overtones: move it to find the one you want."),
    amount (p, "ampFeedbackAmount", "Strength", "%", "How strongly the amp's sound shakes the strings. More of it makes held notes take off sooner.")
{
    feedback.setTooltip ("Lets held notes grow into feedback, as when you stand near a loud amp. Damp the strings and it stops. It never gets louder at the amp's input than your own picking."); for (auto* c : std::initializer_list<juce::Component*> { &feedback, &distance, &amount }) addAndMakeVisible (c);
    split.setTitle ("Split simulation"); split.onClick = [this] { splitLink.setValueAsCompleteGesture (split.getToggleState() ? 1.0f : 0.0f); }; addChildComponent (split); splitLink.sendInitialUpdate();
    variac.setTitle ("Variac"); variac.setWantsKeyboardFocus (true); variac.onValueChange = [this] { repaint (panel); };
    addAndMakeVisible (variac); variacLink = std::make_unique<juce::SliderParameterAttachment> (*p.params.getParameter ("variac"), variac); variac.setDoubleClickReturnValue (true, AmpEngine::nominalMains);
    volts.setTooltip ("The power line the amp is wired for. The Variac's range follows: 60 to 140 V, or 120 to 280 V. The transformer is wired to match, so the amp sounds the same on either."); hertz.setTooltip ("The power line's frequency. On 50 Hz the filter capacitors are topped up less often: a little more hum and sag, and the hum is lower, at 50 and 100 Hz.");
    for (auto [b, l] : { std::pair { &volts, &voltsLink }, { &hertz, &hertzLink } }) { b->onClick = [b = b, l = l] { l->setValueAsCompleteGesture (b->getToggleState() ? 1.0f : 0.0f); }; addAndMakeVisible (*b); l->sendInitialUpdate(); }
    circuit.setTooltip ("See and change this amp's schematic"); circuit.onClick = [this] { if (onEdit) onEdit(); }; addAndMakeVisible (circuit); mods.setTooltip ("Well-known mods for this amp, ready to put in"); mods.onClick = [this] { if (onMods) onMods(); }; addAndMakeVisible (mods); rebuild(); startTimerHz (8); }
void AmpPage::lineChanged()
{
    variac.scale = proc.lineScale(); variac.updateText(); repaint (panel); proc.updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withParameterInfoChanged (true));
    variac.setTooltip ("The mains voltage feeding the amp. Lower it for less headroom, softer attack and less volume. The tubes' heaters follow within a few seconds. Double-click for the normal " + juce::String (juce::roundToInt (AmpEngine::nominalMains * variac.scale)) + " V.");
}
void TwoWay::paintButton (juce::Graphics& g, bool over, bool)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f); const auto lit = (getToggleState() ? r.withTrimmedLeft (r.getWidth() / 2) : r.withTrimmedRight (r.getWidth() / 2));
    g.setColour (theme::enamelLo); g.fillRoundedRectangle (r, 3); g.setColour (theme::chalk); g.fillRoundedRectangle (lit, 3); g.setColour (over || hasKeyboardFocus (true) ? theme::amber : juce::Colour (0xff4a5156)); g.drawRoundedRectangle (r, 3, 1);
    g.setFont (theme::font (13, 600)); for (bool right : { false, true }) { g.setColour (right == getToggleState() ? theme::enamelLo : theme::chalkDim); g.drawText (right ? second : first, right ? r.withTrimmedLeft (r.getWidth() / 2) : r.withTrimmedRight (r.getWidth() / 2), juce::Justification::centred); }
}
void AmpPage::timerCallback()
{
    if (! isShowing()) return; repaint (cloth); repaint (glow); const bool on = feedback.getToggleState(); if (on == feedbackShown) return; feedbackShown = on; for (auto* c : { &distance, &amount }) { c->setEnabled (on); c->setAlpha (on ? 1.0f : 0.4f); }
}
void AmpPage::rebuild()
{
    struct E { double order; juce::String part, label; bool sw; int steps; }; std::vector<E> e; juce::String sig;
    for (auto& q : proc.amp().schematic().parts) if (isPanelControl (q.type) && ! q.get ("knob").empty()) e.push_back ({ juce::String (q.get ("order")).getDoubleValue(), juce::String (q.name), juce::String::fromUTF8 (q.get ("knob").c_str()), q.type == PartType::Switch, q.type == PartType::Pot ? 0 : SwitchSetting (q).steps });
    std::stable_sort (e.begin(), e.end(), [] (auto& a, auto& b) { return a.order < b.order; }); dropGanged (e); if (e.size() > 16) e.resize (16); for (auto& x : e) sig << x.part << x.label << (int) x.sw << x.steps << ";";
    const auto& sch = proc.amp().schematic(); const bool can = canSplit (sch);
    split.setVisible (! sch.splitSignal.empty()); split.setEnabled (can); resized();
    split.setTooltip (can ? "Simulates the preamp and the power amp as two circuits. Uses a quarter to a third less processor time and adds no delay. The sound differs very slightly from the full simulation. When the quality is set to Auto, Solder also does this by itself when it needs to."
                          : "This circuit has been changed so that the preamp and the power amp can't be separated. It plays with the full simulation.");
    repaint(); if (sig == signature && ! controls.empty()) return; signature = sig; controls.clear();
    for (size_t i = 0; i < e.size(); ++i)
    {
        Control c; c.name = e[i].label; c.isSwitch = e[i].sw; auto& prm = *proc.knobParams[i];
        if (c.isSwitch && e[i].steps == 2)
        {
            c.toggle = std::make_unique<juce::ToggleButton> (""); c.toggle->setTitle (c.name); auto* t = c.toggle.get();
            c.ta = std::make_unique<juce::ParameterAttachment> (prm, [t] (float v) { t->setToggleState (v > 0.5f, juce::dontSendNotification); }); auto* a = c.ta.get(); t->onClick = [t, a] { a->setValueAsCompleteGesture (t->getToggleState() ? 1.0f : 0.0f); }; c.ta->sendInitialUpdate(); addAndMakeVisible (*c.toggle);
        }
        else
        {
            c.knob = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox); c.knob->getProperties().set ("panel", true); c.knob->setTitle (c.name); c.knob->setPopupDisplayEnabled (true, true, this); c.knob->setWantsKeyboardFocus (true);
            if (e[i].steps > 2) { c.knob->getProperties().set ("steps", e[i].steps); c.ta = attachRotary (prm, *c.knob, e[i].steps); } else { c.ka = std::make_unique<juce::SliderParameterAttachment> (prm, *c.knob); c.knob->setDoubleClickReturnValue (true, 0.5); } addAndMakeVisible (*c.knob);
        }
        controls.push_back (std::move (c));
    }
    resized();
}
void AmpPage::resized()
{
    auto r = getLocalBounds().reduced (24, 20); if (r.isEmpty()) return;
    const int rowsN = controls.size() > 8 ? 2 : 1; panel = r.removeFromTop (juce::jlimit (150, 330, (int) ((float) getHeight() * (rowsN == 2 ? 0.55f : 0.4f)))); r.removeFromTop (8); strip = r.removeFromTop (38); r.removeFromTop (8); cloth = r; circuit.setBounds (panel.getRight() - 136, panel.getY() + 10, 76, 30); mods.setBounds (circuit.getX() - 82, circuit.getY(), 76, 30); split.setBounds (mods.getX() - 50, circuit.getY(), 36, 30); splitText = { split.getX() - 126, circuit.getY(), 120, 30 };
    const int lineX = (split.isVisible() ? splitText.getX() : mods.getX() - 14) - 92; volts.setBounds (lineX, panel.getY() + 5, 92, 19); hertz.setBounds (lineX, panel.getY() + 27, 92, 19);
    variacVolts = { lineX - 54, circuit.getY(), 46, 30 }; variac.setBounds (variacVolts.getX() - 44, panel.getY() + 5, 40, 40); variacText = { variac.getX() - 56, circuit.getY(), 50, 30 };
    auto a = panel.reduced (30, 14).withTrimmedTop (34); const int perRow = (int) std::ceil ((double) controls.size() / rowsN); const int rh = a.getHeight() / rowsN;
    for (size_t i = 0; i < controls.size(); ++i)
    {
        const int row = (int) i / juce::jmax (1, perRow), inRow = juce::jmin (perRow, (int) controls.size() - row * perRow), w = juce::jmin (150, a.getWidth() / juce::jmax (1, inRow)); const int x0 = a.getX() + (a.getWidth() - w * inRow) / 2;
        juce::Rectangle<int> c (x0 + w * ((int) i - row * perRow), a.getY() + row * rh, w, rh); c.removeFromBottom (22);
        if (controls[i].knob) { const int d = juce::jmin (c.getWidth(), c.getHeight()); controls[i].knob->setBounds (c.withSizeKeepingCentre (d, d)); } else controls[i].toggle->setBounds (c.withSizeKeepingCentre (36, 30));
    }
    { auto s = strip.reduced (12, 6); feedback.setBounds (s.removeFromLeft (140)); s.removeFromLeft (16); glow = s.removeFromRight (juce::jmin (150, s.getWidth() / 5)); s.removeFromRight (16); distance.labelWidth = amount.labelWidth = 66; distance.setBounds (s.removeFromLeft ((s.getWidth() - 18) / 2)); s.removeFromLeft (18); amount.setBounds (s); }
    clothTexture = {};
}
void AmpPage::paint (juce::Graphics& g)
{
    g.fillAll (theme::enamel);
    {   // control panel
        auto p = panel.toFloat(); g.setGradientFill ({ juce::Colour (0xff101214), p.getTopLeft(), juce::Colour (0xff1b1e21), p.getBottomLeft(), false }); g.fillRoundedRectangle (p, 4); g.setColour (juce::Colour (0xff8d9296)); g.drawRoundedRectangle (p.reduced (1), 4, 1.4f);
        g.setColour (theme::chalk); g.setFont (theme::font (22, 600)); g.drawText (juce::String::fromUTF8 (proc.amp().schematic().title.c_str()), panel.withTrimmedLeft (22).withTrimmedTop (12).withHeight (26).withTrimmedRight (panel.getRight() - variacText.getX() + 10), juce::Justification::centredLeft, true);
        if (split.isVisible()) { g.setFont (theme::font (15, 600)); g.setColour (split.isEnabled() ? theme::chalk : theme::chalkDim); g.drawText ("Split simulation", splitText, juce::Justification::centredRight); }
        g.setFont (theme::font (15, 600)); g.setColour (theme::chalk); g.drawText ("Variac", variacText, juce::Justification::centredRight); g.setColour (juce::roundToInt (variac.getValue()) == juce::roundToInt (AmpEngine::nominalMains) ? theme::chalk : theme::amber); g.drawText (juce::String (juce::roundToInt (variac.getValue() * variac.scale)) + " V", variacVolts, juce::Justification::centredLeft);
        const juce::Point<float> j (p.getRight() - 30, p.getY() + 25); g.setGradientFill ({ juce::Colour (0xffffb494), j.x - 3, j.y - 4, theme::jewel.darker (0.3f), j.x + 6, j.y + 8, true }); g.fillEllipse (j.x - 8, j.y - 8, 16, 16); g.setColour (juce::Colour (0xffb9bec2)); g.drawEllipse (j.x - 9, j.y - 9, 18, 18, 2);
        g.setFont (theme::font (16, 600)); g.setColour (theme::chalk);
        for (auto& c : controls) { auto b = (c.knob ? c.knob->getBounds() : c.toggle->getBounds()); auto t = juce::Rectangle<int> (150, 20).withCentre ({ b.getCentreX(), 0 }); const int base = controls.size() > 8 ? b.getBottom() + 11 : panel.getBottom() - 25; g.drawText (c.name, t.withCentre ({ b.getCentreX(), base }), juce::Justification::centred, true); }
        if (controls.empty()) { g.setColour (theme::chalkDim); g.setFont (theme::font (16)); g.drawText ("No panel controls yet. Give a pot or switch a knob name on the Circuit page and it appears here.", panel, juce::Justification::centred); }
    }
    {   // amp feedback, and how strongly it rings
        g.setColour (theme::enamelHi); g.fillRoundedRectangle (strip.toFloat(), 4); auto m = glow.toFloat().withSizeKeepingCentre ((float) glow.getWidth(), 8); g.setColour (theme::enamelLo); g.fillRoundedRectangle (m, 3);
        if (const float v = juce::jlimit (0.0f, 1.0f, proc.feedbackNow.load()); v > 0.01f) { g.setColour (theme::jewel); g.fillRoundedRectangle (m.withWidth (juce::jmax (6.0f, m.getWidth() * v)), 3); }
    }
    // grille cloth
    if (clothTexture.isNull() && ! cloth.isEmpty())
    {
        clothTexture = juce::Image (juce::Image::RGB, cloth.getWidth(), cloth.getHeight(), false); juce::Graphics t (clothTexture); t.fillAll (juce::Colour (0xffb9b6aa)); juce::Random rnd (7);
        for (int x = 0; x < cloth.getWidth(); x += 3) { t.setColour (juce::Colour (0xff8f9294).withAlpha (0.35f + 0.3f * rnd.nextFloat())); t.drawVerticalLine (x, 0, (float) cloth.getHeight()); }
        for (int y = 0; y < cloth.getHeight(); y += 4) { t.setColour (juce::Colours::white.withAlpha (0.10f + 0.12f * rnd.nextFloat())); t.drawHorizontalLine (y, 0, (float) cloth.getWidth()); t.setColour (juce::Colours::black.withAlpha (0.10f)); t.drawHorizontalLine (y + 2, 0, (float) cloth.getWidth()); }
        for (int x = 9; x < cloth.getWidth(); x += 18) { t.setColour (juce::Colour (0xff3d4550).withAlpha (0.28f)); t.fillRect (x, 0, 2, cloth.getHeight()); }
    }
    g.drawImageAt (clothTexture, cloth.getX(), cloth.getY()); g.setColour (juce::Colours::black.withAlpha (0.6f)); g.drawRect (cloth, 2);
    // service tag with live tube readings, taped to the cloth
    auto run = proc.amp().engine.current();
    if (run == nullptr) { return; }
    auto& drawn = proc.amp().schematic(); bool previous = proc.amp().engine.isBuilding() && run->title != drawn.title;      // still the amp before this one, whose readings would be shown under this one's tubes
    for (auto& t : run->tubes) if (std::none_of (drawn.parts.begin(), drawn.parts.end(), [&] (const Part& p) { return t->part == juce::String::fromUTF8 (p.name.c_str()) && t->model == p.get ("model"); })) previous = true;
    const int n = previous ? 0 : (int) run->tubes.size(); const juce::String notes = juce::String::fromUTF8 (proc.amp().schematic().notes.c_str()); if (n == 0 && notes.isEmpty()) return;
    const int colsN = n > 6 ? 2 : 1, rows = (n + colsN - 1) / colsN, colW = 330, rh = juce::jlimit (16, 22, (cloth.getHeight() - 82) / juce::jmax (1, rows)); auto card = juce::Rectangle<int> (colW * colsN + 30, rows * rh + 62).constrainedWithin (cloth.reduced (10)).withCentre (cloth.getCentre()).getIntersection (cloth.reduced (6));
    if (n == 0) card = card.withWidth (0);              // no tubes in it: just the notes
    if (notes.isNotEmpty() && cloth.getWidth() - card.getWidth() > 340)
    {
        const int nw = juce::jmin (n == 0 ? 900 : 400, cloth.getWidth() - card.getWidth() - 60), gap = n == 0 ? 0 : 24, x0 = cloth.getCentreX() - (card.getWidth() + gap + nw) / 2; card.setX (x0);
        juce::TextLayout tl; const float room = (float) cloth.getHeight() - 66;        // long notes: smaller letters, and if that isn't enough, as many whole lines as fit
        for (float size = 14.5f; ; size -= 0.5f) { juce::AttributedString as; as.append (notes, theme::font (size), theme::ink); as.setLineSpacing (1.0f); tl = {}; tl.createLayout (as, (float) nw - 30); if (tl.getHeight() <= room || size <= 12.5f) break; }
        const int nh = juce::jlimit (juce::jmin (card.getHeight(), cloth.getHeight() - 20), cloth.getHeight() - 20, (int) tl.getHeight() + 50); juce::Rectangle<int> nc (card.getRight() + gap, cloth.getCentreY() - nh / 2, nw, nh); card.setY (nc.getY());
        g.setColour (juce::Colours::black.withAlpha (0.3f)); g.fillRect (nc.translated (2, 3)); g.setColour (theme::paper); g.fillRect (nc); auto ni = nc.reduced (15, 10); g.setColour (theme::ink); g.setFont (theme::font (16, 600)); g.drawText ("About this circuit", ni.removeFromTop (20), juce::Justification::centredLeft); ni.removeFromTop (6); const bool all = tl.getHeight() <= (float) ni.getHeight(); auto foot = ni; if (! all) foot = ni.removeFromBottom (18);
        int fits = 0; for (int i = 0; i < tl.getNumLines(); ++i) { auto& l = tl.getLine (i); const float end = l.lineOrigin.y + l.descent; if (all || end <= (float) ni.getHeight()) fits = juce::jmax (fits, juce::roundToInt (std::ceil (end)) + 1); }
        g.saveState(); g.reduceClipRegion (ni.withHeight (all ? ni.getHeight() : juce::jmin (fits, ni.getHeight()))); tl.draw (g, ni.toFloat().withHeight (tl.getHeight())); g.restoreState();
        if (! all) { g.setFont (theme::font (12.5f)); g.setColour (theme::inkSoft); g.drawText ("The rest is on the Circuit page.", foot, juce::Justification::centredLeft); }
    }
    if (n == 0 || card.getHeight() < 70) return;
    g.setColour (juce::Colours::black.withAlpha (0.3f)); g.fillRect (card.translated (2, 3)); g.setColour (theme::paper); g.fillRect (card);
    auto in = card.reduced (15, 10); g.setColour (theme::ink); g.setFont (theme::font (16, 600)); g.drawText ("Tube readings", in.removeFromTop (20), juce::Justification::centredLeft); in.removeFromTop (20); const int top = in.getY() - 19;
    for (int c = 0; c < colsN; ++c) { const int x = in.getX() + c * colW; g.setFont (theme::font (12.5f, 500)); g.setColour (theme::inkSoft); int q = 0; for (auto* h : { "P-K volts", "mA", "watts" }) g.drawText (h, x + 98 + 66 * q++, top, 58, 18, juce::Justification::centredRight); }
    for (int i = 0; i < n; ++i)
    {
        auto& t = *run->tubes[(size_t) i]; const int c = i / rows, x = in.getX() + c * colW, y = in.getY() + (i % rows) * rh; if (y + rh > card.getBottom()) continue; juce::String model; for (auto& p : proc.amp().schematic().parts) if (t.part == juce::String::fromUTF8 (p.name.c_str())) model = p.get ("model");
        g.setColour (theme::ink); g.setFont (theme::font (15, 600)); g.drawText (t.part, x, y, 42, rh, juce::Justification::centredLeft); g.setFont (theme::font (14)); g.drawText (model, x + 42, y, 62, rh, juce::Justification::centredLeft);
        g.setFont (theme::mono (13.5f)); g.setColour (theme::pencil); g.drawText (juce::String (juce::roundToInt (t.volts.load())), x + 98, y, 58, rh, juce::Justification::centredRight); g.drawText (juce::String (t.amps.load() * 1000, 2), x + 164, y, 58, rh, juce::Justification::centredRight); g.drawText (juce::String (t.watts.load(), t.maxWatts > 5 ? 1 : 2), x + 230, y, 58, rh, juce::Justification::centredRight);
        const float f = juce::jlimit (0.0f, 1.0f, t.watts.load() / t.maxWatts); juce::Rectangle<float> m ((float) x + 296, (float) y + 5, 7, (float) rh - 10); g.setColour (theme::grid); g.fillRect (m); g.setColour (f > 0.99f ? theme::pencil : (f > 0.85f ? theme::amber : theme::ok.darker (0.3f))); g.fillRect (m.withTop (m.getBottom() - m.getHeight() * f));
    }
}
