#include "CabPage.h"
using namespace solder;

static const juce::Colour stripColour[] = { theme::blue, juce::Colour (0xffc7641c), juce::Colour (0xff4f8a3f), juce::Colour (0xff7b5a96) };
static const char* const stripName[] = { "Mic A", "Mic B", "Room mic", "Impulse response" };
static const char* const stripId[] = { "micA", "micB", "room", "ir" };
static juce::String cmText (double metres) { return juce::String (metres * 100, metres < 0.0995 ? 1 : 0) + " cm"; }

// ------------------------------------------------------------------------------------------- Settings
static void setupBar (juce::Slider& s, const juce::String& name, const juce::String& unit)
{
    s.setTextValueSuffix (unit.isEmpty() ? juce::String() : " " + unit); s.setTitle (name); s.setWantsKeyboardFocus (true); s.setColour (juce::Slider::trackColourId, juce::Colour (0xff4a5258)); s.setColour (juce::Slider::backgroundColourId, theme::enamelLo); s.setColour (juce::Slider::textBoxOutlineColourId, theme::line); s.setColour (juce::Slider::textBoxTextColourId, theme::chalk);
}
BarSetting::BarSetting (SolderProcessor& p, const juce::String& id, const juce::String& n, const juce::String& unit, const juce::String& tip) : name (n), link (p.params, id, bar)
{
    setupBar (bar, n, unit); if (auto* q = p.params.getParameter (id)) bar.setDoubleClickReturnValue (true, q->convertFrom0to1 (q->getDefaultValue())); bar.setTooltip (tip); addAndMakeVisible (bar);
}
void BarSetting::resized() { bar.setBounds (getLocalBounds().withTrimmedLeft (labelWidth)); }
static void paintLabel (juce::Graphics& g, const juce::String& t, int w, int h) { g.setColour (theme::chalkDim); g.setFont (theme::font (14)); g.drawFittedText (t, 0, 0, w - 6, h, juce::Justification::centredLeft, 1, 0.8f); }
void BarSetting::paint (juce::Graphics& g) { paintLabel (g, name, labelWidth, getHeight()); }
PickSetting::PickSetting (SolderProcessor& p, const juce::String& id, const juce::String& n) : name (n)
{
    if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (p.params.getParameter (id))) box.addItemList (c->choices, 1); box.setTitle (n); addAndMakeVisible (box); link = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.params, id, box);
}
void PickSetting::paint (juce::Graphics& g) { paintLabel (g, name, labelWidth, getHeight()); }

// ------------------------------------------------------------------------------------------- Dragging
int DragSheet::hit (juce::Point<float> p) { int best = -1; float near = 1e9f; for (auto& h : handles()) { const float d = h.at.getDistanceFrom (p) - (h.item == selected || h.item == selected + 10 ? 3.0f : 0.0f); if (d < h.reach && d < near) { near = d; best = h.item; } } return best; }
void DragSheet::mouseMove (const juce::MouseEvent& e) { setMouseCursor (hit (e.position) >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor); }
void DragSheet::mouseDown (const juce::MouseEvent& e)
{
    dragging = hit (e.position); if (dragging < 0) return; for (auto& h : handles()) if (h.item == dragging) grab = h.at - e.position; if (dragging < 10) selected = dragging; if (onPick) onPick (dragging % 10);
    for (auto& id : idsOf (dragging)) proc.params.getParameter (id)->beginChangeGesture(); repaint();
}
void DragSheet::mouseDrag (const juce::MouseEvent& e) { if (dragging >= 0) { moveTo (dragging, e.position + grab); repaint(); } }
void DragSheet::mouseUp (const juce::MouseEvent&) { if (dragging < 0) return; for (auto& id : idsOf (dragging)) proc.params.getParameter (id)->endChangeGesture(); dragging = -1; repaint(); }
bool DragSheet::keyPressed (const juce::KeyPress& k)
{
    const float s = k.getModifiers().isShiftDown() ? 5.0f : 1.0f; const int c = k.getKeyCode(); const float dx = c == juce::KeyPress::rightKey ? s : c == juce::KeyPress::leftKey ? -s : 0.0f, dy = c == juce::KeyPress::downKey ? s : c == juce::KeyPress::upKey ? -s : 0.0f; if (dx == 0 && dy == 0) return false; nudge (selected, dx, dy); repaint(); return true;
}
void DragSheet::put (const juce::String& id, double v)
{
    auto* p = proc.params.getParameter (id); const float x = p->convertTo0to1 ((float) v); if (x == p->getValue()) return; if (dragging >= 0) p->setValueNotifyingHost (x); else proc.set (id, (float) v);
}
static void sheet (juce::Graphics& g, juce::Component& c, const juce::String& title)
{
    auto b = c.getLocalBounds(); g.setColour (theme::paper); g.fillRect (b); g.setColour (theme::grid.withAlpha (0.45f)); for (int x = 20; x < b.getWidth(); x += 20) g.drawVerticalLine (x, 0, (float) b.getHeight()); for (int y = 20; y < b.getHeight(); y += 20) g.drawHorizontalLine (y, 0, (float) b.getWidth());
    g.setColour (theme::ink); g.setFont (theme::font (15, 600)); g.drawText (title, b.reduced (10, 6).removeFromTop (18), juce::Justification::centredLeft); if (c.hasKeyboardFocus (true)) { g.setColour (theme::amber); g.drawRect (b, 2); }
}
static void tag (juce::Graphics& g, juce::Point<float> at, const juce::String& t, juce::Colour c, bool on, bool sel, float r = 11)
{
    if (sel) { g.setColour (c.withAlpha (0.25f)); g.fillEllipse (juce::Rectangle<float> (2 * r + 9, 2 * r + 9).withCentre (at)); }
    g.setColour (on ? c : theme::paper); g.fillEllipse (juce::Rectangle<float> (2 * r, 2 * r).withCentre (at)); g.setColour (on ? c.darker (0.3f) : c); g.drawEllipse (juce::Rectangle<float> (2 * r, 2 * r).withCentre (at), 1.6f);
    g.setColour (on ? juce::Colours::white : c); g.setFont (theme::font (14, 600)); g.drawText (t, juce::Rectangle<float> (2 * r, 2 * r).withCentre (at), juce::Justification::centred);
}

// ------------------------------------------------------------------------------------------- Front view
float FrontView::scale() const { const auto c = proc.cabSettings().cab; return (float) juce::jmin ((getWidth() - 40) / juce::jmax (c.width, 0.55), (getHeight() - 58) / juce::jmax (c.height, 0.5)); }
juce::Point<float> FrontView::toPage (double x, double y) const { return { (float) getWidth() / 2 + (float) x * scale(), (float) getHeight() / 2 + 6 - (float) y * scale() }; }
void FrontView::paint (juce::Graphics& g)
{
    sheet (g, *this, "Front"); const auto s = proc.cabSettings(); const auto& c = s.cab; const float k = scale(); const auto mid = toPage (0, 0); const auto& spk = speakerModels()[(size_t) c.speaker];
    auto box = juce::Rectangle<float> ((float) c.width * k, (float) c.height * k).withCentre (mid); g.setColour (theme::ink.withAlpha (0.10f)); g.fillRoundedRectangle (box, 5); g.setColour (theme::ink); g.drawRoundedRectangle (box, 5, 1.8f); g.setColour (theme::ink.withAlpha (0.5f)); g.drawRect (box.reduced ((float) CabinetSpec::wall * k), 1.0f);
    for (auto& p : c.speakers())
    {
        const auto at = toPage (p.x, p.y); auto ring = [&] (double r) { return juce::Rectangle<float> ((float) r * 2 * k, (float) r * 2 * k).withCentre (at); }; const double rim = spk.inches * 0.0254 / 2;
        g.setColour (theme::paper.darker (0.12f)); g.fillEllipse (ring (rim)); g.setColour (theme::ink); g.drawEllipse (ring (rim), 1.4f); g.setColour (theme::inkSoft); g.drawEllipse (ring (spk.radius), 1); g.setColour (theme::ink.withAlpha (0.18f)); g.fillEllipse (ring (spk.coil * 1.7)); g.setColour (theme::ink); g.drawEllipse (ring (spk.coil * 1.7), 1.2f);
    }
    g.setFont (theme::mono (12)); g.setColour (theme::inkSoft); g.drawText (juce::String (juce::roundToInt (c.width * 100)) + " x " + juce::String (juce::roundToInt (c.height * 100)) + " x " + juce::String (juce::roundToInt (c.depth * 100)) + " cm, " + juce::String (juce::roundToInt (c.litres())) + " litres", getLocalBounds().reduced (10, 6).removeFromTop (18), juce::Justification::centredRight);
    for (int i : { 1 - selected, selected }) tag (g, toPage (s.mics[(size_t) i].place.at.x, s.mics[(size_t) i].place.at.y), i ? "B" : "A", stripColour[i], s.mics[(size_t) i].on, i == selected);
}
std::vector<DragSheet::Handle> FrontView::handles() { const auto s = proc.cabSettings(); return { { 0, toPage (s.mics[0].place.at.x, s.mics[0].place.at.y) }, { 1, toPage (s.mics[1].place.at.x, s.mics[1].place.at.y) } }; }
std::vector<juce::String> FrontView::idsOf (int i) { const juce::String d (stripId[i]); return { d + "x", d + "y" }; }
void FrontView::moveTo (int i, juce::Point<float> p) { const auto m = toPage (0, 0); const auto c = proc.cabSettings().cab; const juce::String d (stripId[i]); put (d + "x", juce::jlimit (-c.width / 2, c.width / 2, (double) (p.x - m.x) / scale()) * 100); put (d + "y", juce::jlimit (-c.height / 2, c.height / 2, (double) (m.y - p.y) / scale()) * 100); }
void FrontView::nudge (int i, float dx, float dy) { const juce::String d (stripId[i]); if (dx != 0) put (d + "x", proc.get (d + "x") + dx * 0.5f); if (dy != 0) put (d + "y", proc.get (d + "y") - dy * 0.5f); }

// ------------------------------------------------------------------------------------------- From above
float TopView::frontY() const { return 24.0f + (float) getHeight() * 0.27f; }
float TopView::scale() const { const auto c = proc.cabSettings().cab; return (float) juce::jmin ((getWidth() - 70) / juce::jmax (c.width, 0.55), (frontY() - 30.0) / c.depth); }
static const double deepest = 1.0;
juce::Point<float> TopView::toPage (double x, double z) const { const float room = (float) getHeight() - frontY() - 24; return { (float) getWidth() / 2 + (float) x * scale(), frontY() + 8 + room * (float) std::sqrt (juce::jlimit (0.0, deepest, z) / deepest) }; }
double TopView::distanceAt (float y) const { const float room = (float) getHeight() - frontY() - 24; return deepest * juce::square (juce::jlimit (0.0f, 1.0f, (y - frontY() - 8) / room)); }
void TopView::paint (juce::Graphics& g)
{
    sheet (g, *this, "From above"); const auto s = proc.cabSettings(); const auto& c = s.cab; const float k = scale(), y1 = frontY(), y0 = y1 - (float) c.depth * k, x0 = (float) getWidth() / 2 - (float) c.width * k / 2, w = (float) c.width * k; const auto& spk = speakerModels()[(size_t) c.speaker];
    g.setFont (theme::mono (11.5f)); for (double d : { 0.0, 0.05, 0.15, 0.3, 0.6, 1.0 }) { const float y = toPage (0, d).y; g.setColour (theme::grid.darker (0.15f)); g.drawHorizontalLine ((int) y, 40, (float) getWidth() - 10); g.setColour (theme::inkSoft); g.drawText (d == 0 ? "0" : juce::String (d * 100, 0) + (d == 1.0 ? " cm" : ""), juce::Rectangle<float> (4, y - 8, 34, 16), juce::Justification::centredRight); }
    g.setColour (theme::ink.withAlpha (0.10f)); g.fillRect (x0, y0, w, y1 - y0); g.setColour (theme::ink); const float t = 1.8f; g.drawLine (x0, y0, x0, y1, t); g.drawLine (x0 + w, y0, x0 + w, y1, t); g.drawLine (x0, y1, x0 + w, y1, t);
    const float gap = w * (float) c.open / 2; g.drawLine (x0, y0, x0 + w / 2 - gap, y0, t); g.drawLine (x0 + w / 2 + gap, y0, x0 + w, y0, t);
    std::vector<double> seen; for (auto& p : c.speakers()) { if (std::any_of (seen.begin(), seen.end(), [&] (double q) { return std::abs (q - p.x) < 0.01; })) continue; seen.push_back (p.x); const float x = (float) getWidth() / 2 + (float) p.x * k, r = (float) spk.radius * k, n = (float) spk.coil * 1.4f * k, d = (float) spk.depth * k; juce::Path cone; cone.startNewSubPath (x - r, y1 - 2); cone.lineTo (x - n, y1 - 2 - d); cone.lineTo (x + n, y1 - 2 - d); cone.lineTo (x + r, y1 - 2); g.strokePath (cone, juce::PathStrokeType (1.4f)); g.fillRect (x - n * 1.6f, y1 - 2 - d - (float) 0.03 * k, n * 3.2f, (float) 0.03 * k); }
    for (int i : { 1 - selected, selected })
    {
        const auto& m = s.mics[(size_t) i]; const auto at = toPage (m.place.at.x, m.place.at.z); const float a = (float) (m.place.angle * pi / 180); const juce::Point<float> away (-std::sin (a), std::cos (a)); const auto col = stripColour[i]; const auto grip = at + away * 38.0f;
        g.setColour (col.withAlpha (m.on ? 1.0f : 0.5f)); g.drawLine ({ at + away * 9.0f, grip }, 7); g.setColour (theme::paper); g.fillEllipse (juce::Rectangle<float> (10, 10).withCentre (grip)); g.setColour (col); g.drawEllipse (juce::Rectangle<float> (10, 10).withCentre (grip), 1.6f); tag (g, at, i ? "B" : "A", col, m.on, i == selected);
        if (i == selected) { g.setFont (theme::mono (12)); g.setColour (theme::ink); g.drawText (cmText (m.place.at.z) + (std::abs (m.place.angle) >= 0.5 ? ", " + juce::String (juce::roundToInt (m.place.angle)) + juce::String::fromUTF8 ("\xc2\xb0") : juce::String()), getLocalBounds().reduced (10, 6).removeFromTop (18), juce::Justification::centredRight); }
    }
}
std::vector<DragSheet::Handle> TopView::handles() { const auto s = proc.cabSettings(); std::vector<Handle> h; for (int i = 0; i < 2; ++i) { const auto& m = s.mics[(size_t) i].place; const auto at = toPage (m.at.x, m.at.z); const float a = (float) (m.angle * pi / 180); h.push_back ({ i, at }); h.push_back ({ 10 + i, at + juce::Point<float> (-std::sin (a), std::cos (a)) * 38.0f, 10 }); } return h; }
std::vector<juce::String> TopView::idsOf (int i) { const juce::String d (stripId[i % 10]); return i >= 10 ? std::vector<juce::String> { d + "angle" } : std::vector<juce::String> { d + "x", d + "dist" }; }
void TopView::moveTo (int i, juce::Point<float> p)
{
    const juce::String d (stripId[i % 10]); const auto s = proc.cabSettings(); if (i >= 10) { const auto& m = s.mics[(size_t) i - 10].place; const auto v = p - toPage (m.at.x, m.at.z); if (v.getDistanceFromOrigin() > 4) put (d + "angle", juce::radiansToDegrees (std::atan2 (-v.x, juce::jmax (0.01f, v.y)))); return; }
    put (d + "x", juce::jlimit (-s.cab.width / 2, s.cab.width / 2, (double) (p.x - (float) getWidth() / 2) / scale()) * 100); put (d + "dist", distanceAt (p.y) * 100);
}
void TopView::nudge (int i, float dx, float dy) { const juce::String d (stripId[i]); if (dx != 0) put (d + "x", proc.get (d + "x") + dx * 0.5f); if (dy != 0) put (d + "dist", proc.get (d + "dist") + dy * 0.5f); }

// ------------------------------------------------------------------------------------------- Floor plan
juce::Rectangle<float> RoomPlan::floor() const { const auto r = proc.cabSettings().room; const float k = (float) juce::jmin ((getWidth() - 60) / r.width, (getHeight() - 66) / r.length); return juce::Rectangle<float> ((float) r.width * k, (float) r.length * k).withCentre ({ (float) getWidth() / 2, (float) getHeight() / 2 + 8 }); }
void RoomPlan::paint (juce::Graphics& g)
{
    sheet (g, *this, "Floor plan"); const auto s = proc.cabSettings(); const auto& r = s.room; const auto f = floor(); const float k = f.getWidth() / (float) r.width; auto at = [&] (const Vec3& p) { return juce::Point<float> (f.getX() + (float) p.x * k, f.getY() + (float) p.y * k); };
    static const juce::Colour ground[] = { juce::Colour (0xffc9c6bd), juce::Colour (0xffd9b98a), juce::Colour (0xffd6dcdc), juce::Colour (0xffcfd0b8), juce::Colour (0xffc7b8ae), juce::Colour (0xffb7a3a0) }, wall[] = { juce::Colour (0xff8d8d88), juce::Colour (0xffa4553c), juce::Colour (0xff77736a), juce::Colour (0xffb9b5a8), juce::Colour (0xff8a6236) };
    g.setColour (ground[juce::jlimit (0, 5, r.floor)].withAlpha (0.55f)); g.fillRect (f); g.setColour (wall[juce::jlimit (0, 4, r.walls)]); g.drawRect (f.expanded (7), 7);
    if (r.panels > 0.005) { g.setColour (theme::ink.withAlpha (0.75f)); const float share = (float) r.panels, t = juce::jlimit (3.0f, 12.0f, (float) r.thickness * k); for (int side = 0; side < 4; ++side) { const bool across = side < 2; const float len = across ? f.getWidth() : f.getHeight(); const int n = juce::jmax (1, (int) (len / 60)); const float cell = len / (float) n; for (int i = 0; i < n; ++i) { const float a = cell * ((float) i + 0.5f * (1 - share)); juce::Rectangle<float> p; if (across) p = { f.getX() + a, side == 0 ? f.getY() : f.getBottom() - t, cell * share, t }; else p = { side == 2 ? f.getX() : f.getRight() - t, f.getY() + a, t, cell * share }; g.fillRect (p); } } }
    if (r.traps) for (int i = 0; i < 4; ++i) { const float x = i & 1 ? f.getRight() : f.getX(), y = i & 2 ? f.getBottom() : f.getY(), q = juce::jmin (0.6f * k, f.getWidth() / 3) , sx = i & 1 ? -1.0f : 1.0f, sy = i & 2 ? -1.0f : 1.0f; juce::Path p; p.addTriangle (x, y, x + sx * q, y, x, y + sy * q); g.setColour (theme::ink.withAlpha (0.8f)); g.fillPath (p); }
    g.setFont (theme::mono (12)); g.setColour (theme::inkSoft); g.drawText (juce::String (r.width, 1) + " x " + juce::String (r.length, 1) + " x " + juce::String (r.height, 1) + " m, " + juce::String (juce::roundToInt (r.volume())) + juce::String::fromUTF8 (" m\xc2\xb3"), getLocalBounds().reduced (10, 6).removeFromTop (18), juce::Justification::centredRight);
    const auto c = cabinetInRoom (r, s.cab), m = s.inRoom ? listenerInRoom (r, s.cab, s.you) : micInRoom (r); const auto pc = at (c), pm = at (m); juce::Path aim; aim.startNewSubPath (pc); aim.lineTo (pm); const float dash[] = { 4, 4 }; juce::Path dashed; juce::PathStrokeType (1.2f).createDashedStroke (dashed, aim, dash, 2); g.setColour (theme::inkSoft); g.fillPath (dashed);
    const auto box = juce::Rectangle<float> (pc.x - (float) s.cab.width * k / 2, pc.y - (float) s.cab.depth * k, (float) s.cab.width * k, (float) s.cab.depth * k); g.setColour (selected == 0 ? theme::ink : theme::ink.withAlpha (0.75f)); g.fillRect (box); g.setColour (theme::amber); g.fillRect (box.withTop (box.getBottom() - 2.5f)); if (selected == 0) { g.setColour (theme::blue); g.drawRect (box.expanded (3), 1.5f); }
    if (r.stereo && ! s.inRoom) { const auto v = (pc - pm) / juce::jmax (1.0f, pc.getDistanceFrom (pm)); const juce::Point<float> side (-v.y, v.x); g.setColour (stripColour[2]); for (float q : { -1.0f, 1.0f }) g.fillEllipse (juce::Rectangle<float> (9, 9).withCentre (pm + side * q * juce::jmax (17.0f, 0.25f * k))); } if (! s.inRoom) { tag (g, pm, "R", stripColour[2], s.roomOn, selected == 1); return; }
    const auto p = pm; const auto look = listenerFacing (r, s.cab, s.you); const juce::Point<float> f0 ((float) look.x, (float) look.y), rt (-f0.y, f0.x); const auto skin = juce::Colour (0xffe9c9a4);
    if (selected == you) { g.setColour (theme::amber.withAlpha (0.35f)); g.fillEllipse (juce::Rectangle<float> (40, 40).withCentre (p)); }
    juce::Path nose; nose.addTriangle (p + f0 * 19.0f, p + f0 * 9.0f + rt * 5.5f, p + f0 * 9.0f - rt * 5.5f); g.setColour (skin); g.fillPath (nose); g.setColour (theme::ink); g.strokePath (nose, juce::PathStrokeType (1.4f));
    for (float q : { -1.0f, 1.0f }) { const auto e = juce::Rectangle<float> (8, 8).withCentre (p + rt * q * 13.0f); g.setColour (theme::ink); g.fillEllipse (e); }        // headphones
    const auto head = juce::Rectangle<float> (25, 25).withCentre (p); g.setColour (skin); g.fillEllipse (head); g.setColour (theme::ink); g.drawEllipse (head, 1.6f); g.setFont (theme::font (11.5f, 600)); g.drawText ("You", head.expanded (4), juce::Justification::centred);
}
std::vector<DragSheet::Handle> RoomPlan::handles() { const auto s = proc.cabSettings(); const auto f = floor(); const float k = f.getWidth() / (float) s.room.width; const auto c = cabinetInRoom (s.room, s.cab), m = micInRoom (s.room); auto at = [&] (const Vec3& p, float up) { return juce::Point<float> (f.getX() + (float) p.x * k, f.getY() + (float) p.y * k - up); }; std::vector<Handle> h { { 0, at (c, (float) s.cab.depth * k / 2), juce::jmax (18.0f, (float) s.cab.width * k / 2) } }; if (! s.inRoom) h.push_back ({ 1, at (m, 0) });        // the microphone only where it's heard
    else { const auto p = at (listenerInRoom (s.room, s.cab, s.you), 0); const auto look = listenerFacing (s.room, s.cab, s.you); h.push_back ({ you, p }); h.push_back ({ 10 + you, p + juce::Point<float> ((float) look.x, (float) look.y) * 22.0f, 10 }); } return h; }
std::vector<juce::String> RoomPlan::idsOf (int i) { return i == 10 + you ? std::vector<juce::String> { "youTurn" } : i == you ? std::vector<juce::String> { "youX", "youY" } : i == 0 ? std::vector<juce::String> { "roomCabX", "roomCabY" } : std::vector<juce::String> { "roomMicX", "roomMicY" }; }
void RoomPlan::moveTo (int i, juce::Point<float> p)
{
    const auto f = floor(); const auto s = proc.cabSettings();
    if (i == 10 + you)
    {
        const float k = f.getWidth() / (float) s.room.width; const auto at = listenerInRoom (s.room, s.cab, s.you), cab = cabinetInRoom (s.room, s.cab); const auto v = p - juce::Point<float> (f.getX() + (float) at.x * k, f.getY() + (float) at.y * k); if (v.getDistanceFromOrigin() < 4) return;
        double a = juce::radiansToDegrees (std::atan2 ((double) v.y, (double) v.x) - std::atan2 (cab.y - at.y, cab.x - at.x)); while (a > 180) a -= 360; while (a < -180) a += 360; put ("youTurn", a); return;
    }
    const float up = i == 0 ? (float) s.cab.depth * f.getWidth() / (float) s.room.width / 2 : 0.0f; const auto id = idsOf (i); put (id[0], juce::jlimit (0.0f, 1.0f, (p.x - f.getX()) / f.getWidth()) * 100); put (id[1], juce::jlimit (0.0f, 1.0f, (p.y + up - f.getY()) / f.getHeight()) * 100);
}
void RoomPlan::nudge (int i, float dx, float dy) { const auto id = idsOf (i); if (dx != 0) put (id[0], proc.get (id[0]) + dx); if (dy != 0) put (id[1], proc.get (id[1]) + dy); }

// ------------------------------------------------------------------------------------------- Mixer
CabPage::Strip::Strip (SolderProcessor& p, int i) : proc (p), index (i), onA (p.params, juce::String (stripId[i]) + "on", on), soloA (p.params, juce::String (stripId[i]) + "solo", solo), invertA (p.params, juce::String (stripId[i]) + "invert", invert), levelA (p.params, juce::String (stripId[i]) + "level", level), panA (p.params, juce::String (stripId[i]) + "pan", pan)
{
    const juce::String n (stripName[i]); on.setButtonText (n); solo.setClickingTogglesState (true); invert.setClickingTogglesState (true); solo.setTitle (n + " solo"); invert.setTitle (n + " invert polarity"); invert.setTooltip ("Turn the signal upside down. Try it when two microphones sound thin together."); level.setTitle (n + " level"); level.setTextBoxStyle (juce::Slider::TextBoxRight, false, 62, 20); level.setTextValueSuffix (" dB"); level.setDoubleClickReturnValue (true, 0); pan.setTitle (n + " pan"); pan.setTooltip ("Pan"); pan.setDoubleClickReturnValue (true, 0); pan.setPopupDisplayEnabled (true, true, nullptr); type.setTitle (n + (i == Cabinet::ir ? "" : " type"));
    for (auto* c : std::initializer_list<juce::Component*> { &on, &type, &solo, &invert, &level, &pan }) addAndMakeVisible (c);
    if (i != Cabinet::ir) { const juce::String id = i == Cabinet::room ? juce::String ("roomMicType") : juce::String (stripId[i]) + "type"; type.addItemList (dynamic_cast<juce::AudioParameterChoice*> (p.params.getParameter (id))->choices, 1); typeA = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.params, id, type); }
}
void CabPage::Strip::resized() { auto r = getLocalBounds().reduced (10, 8).withTrimmedLeft (4); auto a = r.removeFromTop (22); on.setBounds (a); r.removeFromTop (5); type.setBounds (r.removeFromTop (24)); r.removeFromTop (5); level.setBounds (r.removeFromTop (22)); r.removeFromTop (3); meterArea = r.removeFromTop (5); r.removeFromTop (5); auto b = r.removeFromTop (30); pan.setBounds (b.removeFromRight (34)); b.removeFromRight (6); b = b.withSizeKeepingCentre (b.getWidth(), 24); solo.setBounds (b.removeFromLeft (b.getWidth() / 2 - 2)); b.removeFromLeft (4); invert.setBounds (b); }
void CabPage::Strip::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat(); g.setColour (theme::enamelHi); g.fillRoundedRectangle (r, 4); g.setColour (stripColour[index].brighter (0.2f).withAlpha (on.getToggleState() ? 1.0f : 0.35f)); g.fillRoundedRectangle (r.withWidth (5), 2);
    g.setColour (theme::enamelLo); g.fillRoundedRectangle (meterArea.toFloat(), 2); const float db = juce::Decibels::gainToDecibels (meter, -60.0f), f = juce::jlimit (0.0f, 1.0f, (db + 60) / 60); g.setColour (db > 0 ? theme::pencil : db > -6 ? theme::amber : theme::ok); g.fillRoundedRectangle (meterArea.toFloat().withWidth ((float) meterArea.getWidth() * f), 2);
}
void CabPage::Strip::tick() { meter = juce::jmax (meter * 0.86f, proc.cab.peaks[(size_t) index].exchange (0.0f)); repaint (meterArea); const float a = on.getToggleState() ? 1.0f : 0.55f; for (auto* c : std::initializer_list<juce::Component*> { &type, &solo, &invert, &level, &pan }) if (c->getAlpha() != a) { c->setAlpha (a); repaint(); } }

// ------------------------------------------------------------------------------------------- Page
CabPage::CabPage (SolderProcessor& p) : proc (p), front (p, "Cabinet from the front"), above (p, "Cabinet from above"), plan (p, "Floor plan"), onA (p.params, "cab", on), alignA (p.params, "micAlign", align), trapsA (p.params, "roomTraps", traps), stereoA (p.params, "roomStereo", stereo), lA (p.params, "cabLevel", level), loA (p.params, "lowCut", low), hiA (p.params, "highCut", high)
{
    addAndMakeVisible (on); const char* tn[] = { "Cabinet and mics", "Room" }; for (int i = 0; i < 2; ++i) { tabs[i].setButtonText (tn[i]); tabs[i].onClick = [this, i] { showRoom (i == 1); }; addAndMakeVisible (tabs[i]); }
    preset.setTitle ("Cabinet preset"); int id = 1; for (auto& q : cabinetPresets()) preset.addItem (q.name, id++); preset.setTextWhenNothingSelected ("Custom cabinet"); preset.onChange = [this] { const int i = preset.getSelectedId() - 1; if (i >= 0 && i != proc.cabinetPreset()) proc.setCabinet (cabinetPresets()[(size_t) i].spec); }; addChildComponent (preset);
    for (int i = 0; i < (int) std::size (counts); ++i) { const int n = counts[i]; count[i].setButtonText (juce::String (n)); count[i].setTitle (juce::String (n) + (n > 1 ? " speakers" : " speaker")); count[i].onClick = [this, n] { setCount (n); }; addChildComponent (count[i]); }
    auto bar = [&] (std::vector<std::unique_ptr<juce::Component>>& v, const char* i, const char* n, const char* unit, const char* tip = "") { v.push_back (std::make_unique<BarSetting> (p, i, n, unit, tip)); addChildComponent (*v.back()); }; auto pick = [&] (std::vector<std::unique_ptr<juce::Component>>& v, const char* i, const char* n) { v.push_back (std::make_unique<PickSetting> (p, i, n)); addChildComponent (*v.back()); };
    pick (cabSettings, "cabSpeaker", "Speaker"); bar (cabSettings, "cabWidth", "Width", "cm"); bar (cabSettings, "cabHeight", "Height", "cm"); bar (cabSettings, "cabDepth", "Depth", "cm"); bar (cabSettings, "cabOpen", "Open back", "%", "How much of the back is missing. 0 is a closed cabinet.");
    for (int m = 0; m < 2; ++m) { const juce::String d (stripId[m]); auto& v = micSettings[m]; v.push_back (std::make_unique<BarSetting> (p, d + "dist", "Distance", "cm", "From the grille cloth")); v.push_back (std::make_unique<BarSetting> (p, d + "angle", "Angle", "deg", "0 is square to the cabinet")); for (auto& c : v) addChildComponent (*c); }
    bar (roomSettings, "roomWidth", "Width", "m"); bar (roomSettings, "roomLength", "Length", "m"); bar (roomSettings, "roomHeight", "Height", "m"); pick (roomSettings, "roomFloor", "Floor"); pick (roomSettings, "roomWalls", "Walls"); pick (roomSettings, "roomCeiling", "Ceiling"); bar (roomSettings, "roomPanels", "Panels", "%", "Share of the walls and ceiling covered with absorbing panels"); pick (roomSettings, "roomThickness", "Thickness"); bar (roomSettings, "roomDiffusers", "Diffusers", "%", "Share of the walls and ceiling with uneven surfaces that scatter sound"); bar (roomSettings, "roomMicHeight", "Mic height", "m");
    bar (youSettings, "youHeight", "Ear height", "m", "About 1.6 standing, 1.2 sitting"); bar (youSettings, "youTurn", "Turned", "deg", "0 faces the amp. Above 0 you've turned to the right, so the amp is on your left."); bar (youSettings, "youX", "Across", "%", "Your place across the room. You can also drag yourself on the floor plan."); bar (youSettings, "youY", "Along", "%", "Your place along the room, from the wall behind the amp");
    const char* ln[] = { "Through mics", "In the room" }; for (int i = 0; i < 2; ++i) { listen[i].setButtonText (ln[i]); listen[i].onClick = [this, i] { proc.set ("inRoom", (float) i); if (i == 1) showRoom (true); follow(); }; addAndMakeVisible (listen[i]); }
    listen[0].setTooltip ("Hear the amp through the microphones, as on a record"); listen[1].setTooltip ("For headphones: hear the amp as if you stood in the room with it");
    align.setTooltip ("Take out the time difference between microphones A and B, so they add up without cancelling"); traps.setTooltip ("Deep absorbers in the four corners, for low notes that ring on"); stereo.setTooltip ("Two room microphones, half a metre apart"); for (auto* c : std::initializer_list<juce::Component*> { &front, &above, &plan, &align, &traps, &stereo }) addChildComponent (c);
    front.onPick = above.onPick = [this] (int i) { pickMic (i); };
    for (int i = 0; i < Cabinet::numStrips; ++i) { strips.push_back (std::make_unique<Strip> (p, i)); addAndMakeVisible (*strips.back()); } auto& t = strips[Cabinet::ir]->type; t.onChange = [this] { pickIR(); };
    for (auto [s, n, u] : { std::tuple<juce::Slider*, const char*, const char*> { &level, "Level", "dB" }, { &low, "Low cut", "Hz" }, { &high, "High cut", "Hz" } }) { setupBar (*s, n, u); addAndMakeVisible (s); } level.setDoubleClickReturnValue (true, 0); low.setDoubleClickReturnValue (true, 20); high.setDoubleClickReturnValue (true, 19000);
    exporter.setTooltip ("Save this cabinet, its room or both as an impulse response"); exporter.onClick = [this] { exportMenu(); }; addAndMakeVisible (exporter);
    proc.cab.onNew = [this] { shown = proc.cab.shown(); repaint(); }; showRoom (false); showListening(); refresh(); startTimerHz (20);
}
void CabPage::showListening()
{
    inRoom = proc.cabSettings().inRoom; for (int i = 0; i < 2; ++i) listen[i].setToggleState ((i == 1) == inRoom, juce::dontSendNotification); for (auto& s : strips) s->setVisible (! inRoom); for (auto& s : youSettings) s->setVisible (inRoom); if (plan.selected != 0) plan.selected = inRoom ? RoomPlan::you : 1; repaint();
}
void CabPage::pickMic (int i) { mic = i; front.selected = above.selected = i; front.repaint(); above.repaint(); for (int m = 0; m < 2; ++m) for (auto& c : micSettings[m]) c->setVisible (! room && m == mic); repaint(); }
void CabPage::showRoom (bool r)
{
    room = r; for (int i = 0; i < 2; ++i) tabs[i].setToggleState ((i == 1) == r, juce::dontSendNotification); for (auto* c : std::initializer_list<juce::Component*> { &front, &above, &align, &preset }) c->setVisible (! r); for (auto& c : count) c.setVisible (! r); for (auto* c : std::initializer_list<juce::Component*> { &plan, &traps, &stereo }) c->setVisible (r);
    for (auto& c : cabSettings) c->setVisible (! r); for (auto& c : roomSettings) c->setVisible (r); if (r) plan.selected = inRoom ? RoomPlan::you : 1; pickMic (mic); resized(); repaint();
}
void CabPage::setCount (int n) { auto c = proc.cabSettings().cab; if (n == c.count) return; c.count = n; proc.setCabinet (c); }
void CabPage::fillIR()
{
    auto& t = strips[Cabinet::ir]->type; t.clear (juce::dontSendNotification); int id = 1; for (auto& n : Cabinet::curveNames()) t.addItem (n, id++); t.addSeparator(); if (proc.cab.curveIndex() < 0) { t.addItem (proc.cab.irName(), 100); t.setSelectedId (100, juce::dontSendNotification); } else t.setSelectedId (proc.cab.curveIndex() + 1, juce::dontSendNotification); t.addItem ("Load a file...", 200);
}
void CabPage::pickIR()
{
    const int i = strips[Cabinet::ir]->type.getSelectedId(); if (i >= 1 && i <= (int) Cabinet::curveNames().size()) { proc.cab.useCurve (i - 1); message.clear(); refresh(); return; } if (i != 200) return; fillIR();
    chooser = std::make_unique<juce::FileChooser> ("Choose a cabinet impulse response", juce::File(), "*.wav;*.aif;*.aiff;*.flac"); chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (auto& c) { if (c.getResult().existsAsFile()) load (c.getResult()); });
}
void CabPage::exportMenu()
{
    const auto s = proc.cabSettings(); const bool close = s.mics[0].on || s.mics[1].on; const juce::String none = close ? "" : " (switch mic A or B on first)"; juce::PopupMenu m;
    m.addSectionHeader ("Save as a WAV file"); m.addItem (1, "Cabinet" + none, close); m.addItem (2, "Room"); m.addItem (3, "Cabinet + room" + none, close); m.addSeparator(); m.addSectionHeader ("Sample rate");
    for (int r : { 44100, 48000, 88200, 96000 }) m.addItem (r, juce::String (r / 1000.0, r % 1000 ? 1 : 0) + " kHz", true, r == exportRate);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (exporter), [safe = juce::Component::SafePointer<CabPage> (this)] (int r) { if (safe == nullptr || r == 0) return; if (r > 3) { safe->exportRate = r; safe->exportMenu(); } else safe->exportIR ((Cabinet::Export) (r - 1)); });
}
void CabPage::exportIR (Cabinet::Export what)
{
    const char* names[] = { "cabinet", "room", "cabinet and room" }; const int p = proc.cabinetPreset(); const juce::String name = (p >= 0 ? juce::String (cabinetPresets()[(size_t) p].name) : juce::String ("Custom cabinet")) + " - " + (what == Cabinet::Export::close ? "mics" : what == Cabinet::Export::room ? "room" : "mics and room") + ".wav";
    chooser = std::make_unique<juce::FileChooser> ("Export the " + juce::String (names[(int) what]) + " impulse response", SolderProcessor::userFolder (CircuitSlot::ampKind).getParentDirectory().getChildFile (juce::File::createLegalFileName (name)), "*.wav");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting, [this, what] (auto& c)
    {
        auto f = c.getResult(); if (f == juce::File()) return; f = withEnding (f, "wav"); juce::MouseCursor::showWaitCursor();
        const auto r = proc.exportIR (what, f, exportRate); juce::MouseCursor::hideWaitCursor(); isError = r.failed(); message = isError ? r.getErrorMessage() : "Exported " + f.getFileName(); repaint();
    });
}
void CabPage::load (const juce::File& f) { const auto r = proc.loadIR (f); isError = r.failed(); message = isError ? r.getErrorMessage() : "Playing " + proc.cab.irName() + " on its own. Switch a mic on to blend it in."; refresh(); }
bool CabPage::isInterestedInFileDrag (const juce::StringArray& f) { return f.size() == 1 && juce::File (f[0]).hasFileExtension ("wav;aif;aiff;flac"); }
void CabPage::filesDropped (const juce::StringArray& f, int, int) { over = false; load (juce::File (f[0])); }
void CabPage::refresh() { fillIR(); shown = proc.cab.shown(); follow(); repaint(); }
void CabPage::timerCallback() { if (isShowing()) follow(); }
void CabPage::follow()
{
    for (auto& s : strips) s->tick(); const auto now = proc.cabSettings(); const int p = proc.cabinetPreset(); if (preset.getSelectedId() != p + 1) preset.setSelectedId (p + 1, juce::dontSendNotification); for (int i = 0; i < (int) std::size (counts); ++i) count[i].setToggleState (now.cab.count == counts[i], juce::dontSendNotification);
    if (now.inRoom != inRoom) showListening(); if (! (now == last)) { last = now; front.repaint(); above.repaint(); plan.repaint(); repaint (note); } repaint (plot);
}

void CabPage::resized()
{
    auto r = getLocalBounds().reduced (14, 10); auto top = r.removeFromTop (28); on.setBounds (top.removeFromLeft (130)); top.removeFromLeft (10); for (auto& t : tabs) { t.setBounds (top.removeFromLeft (130)); top.removeFromLeft (3); } exporter.setBounds (top.removeFromRight (104)); top.removeFromRight (10); for (int i : { 1, 0 }) { listen[i].setBounds (top.removeFromRight (104)); top.removeFromRight (3); } note = top.withTrimmedLeft (14).withTrimmedRight (10); r.removeFromTop (8);
    auto mix = r.removeFromBottom (140); r.removeFromBottom (8); const int w = (mix.getWidth() - 4 * 6) / 5; for (auto& s : strips) { s->setBounds (mix.removeFromLeft (w)); mix.removeFromLeft (6); } youArea = strips.front()->getBounds().getUnion (strips.back()->getBounds()); { auto y = youArea.reduced (12, 10); y = y.removeFromRight (juce::jmin (330, y.getWidth() / 2)); const int h = y.getHeight() / 4; for (auto& s : youSettings) s->setBounds (y.removeFromTop (h).reduced (0, 2)); } master = mix; auto m = mix.reduced (12, 8).withTrimmedTop (24); const int h = juce::jmin (26, m.getHeight() / 3); for (auto* s : { &level, &low, &high }) s->setBounds (m.removeFromTop (h).reduced (0, 2).withTrimmedLeft (60));
    auto side = r.removeFromRight (290); r.removeFromRight (8); const int rows = room ? 13 : 11, line = juce::jlimit (18, 29, side.getHeight() / rows); auto next = [&] { return side.removeFromTop (line).reduced (0, juce::jmax (1, (line - 24) / 2)); };
    if (! room)
    {
        cabHead = next(); preset.setBounds (cabHead.removeFromRight (198)); countRow = next(); auto c = countRow.withTrimmedLeft (92); const int q = c.getWidth() / (int) std::size (counts); for (auto& b : count) b.setBounds (c.removeFromLeft (q).reduced (1, 0)); for (auto& s : cabSettings) s->setBounds (next()); side.removeFromTop (line / 3); micHead = next();
        for (size_t i = 0; i < 2; ++i) { const auto b = next(); for (auto& v : micSettings) v[i]->setBounds (b); } align.setBounds (next());
        front.setBounds (r.removeFromLeft (r.getWidth() * 47 / 100)); r.removeFromLeft (8); above.setBounds (r.removeFromTop (r.getHeight() * 55 / 100)); r.removeFromTop (8); plot = r;
    }
    else { roomHead = next(); for (auto& s : roomSettings) s->setBounds (next()); traps.setBounds (next()); stereo.setBounds (next()); plan.setBounds (r.removeFromLeft (r.getWidth() * 47 / 100)); r.removeFromLeft (8); plot = r; }
}
void CabPage::paint (juce::Graphics& g)
{
    g.fillAll (theme::enamel); g.setFont (theme::font (16, 600)); g.setColour (theme::chalk);
    if (! room) { g.drawText ("Cabinet", cabHead, juce::Justification::centredLeft); g.setColour (stripColour[mic].brighter (0.6f)); g.drawText (juce::String (stripName[mic]) + ", " + micModels()[(size_t) juce::jlimit (0, (int) micModels().size() - 1, juce::roundToInt (proc.get (juce::String (stripId[mic]) + "type")))].name, micHead, juce::Justification::centredLeft); g.setColour (theme::chalkDim); g.setFont (theme::font (14)); g.drawText ("Speakers", countRow, juce::Justification::centredLeft); } else g.drawText ("Room", roomHead, juce::Justification::centredLeft);
    g.setColour (theme::enamelHi); g.fillRoundedRectangle (master.toFloat(), 4); g.setColour (theme::chalk); g.setFont (theme::font (15)); auto m = master.reduced (12, 8); g.drawText (inRoom ? "In the room" : "All mics", m.removeFromTop (22), juce::Justification::centredLeft); g.setFont (theme::font (14)); g.setColour (theme::chalkDim); for (auto [s, n] : { std::pair<juce::Slider*, const char*> { &level, "Level" }, { &low, "Low cut" }, { &high, "High cut" } }) g.drawText (n, m.getX(), s->getY(), 58, s->getHeight(), juce::Justification::centredLeft);
    g.setFont (theme::font (14)); g.setColour (isError && message.isNotEmpty() ? juce::Colour (0xffff8f72) : theme::chalkDim); juce::String t = message; if (t.isEmpty() && room && ! inRoom && ! proc.cabSettings().roomOn) t = "The room mic is off. Switch it on below to hear the room."; g.drawText (t, note, juce::Justification::centredLeft, true);
    if (inRoom)
    {
        g.setColour (theme::enamelHi); g.fillRoundedRectangle (youArea.toFloat(), 4); g.setColour (theme::amber); g.fillRoundedRectangle (youArea.toFloat().withWidth (5), 2); auto y = youArea.reduced (16, 8); y.removeFromRight (juce::jmin (330, y.getWidth() / 2) + 10);
        g.setColour (theme::chalk); g.setFont (theme::font (15, 600)); g.drawText ("You, in the room with the amp", y.removeFromTop (22), juce::Justification::centredLeft); g.setColour (theme::chalkDim); g.setFont (theme::font (14));
        g.drawFittedText ("For headphones only. Drag yourself on the Room tab's floor plan and turn by the nose. The mics aren't heard" + juce::String (proc.get ("iron") > 0.5f ? ", and neither is your impulse response: it already holds a microphone's sound." : "."), y, juce::Justification::topLeft, 5, 0.85f);
    }
    g.setColour (theme::paper); g.fillRect (plot); if (room) drawRoomFacts (g, plot); else drawResponse (g, plot);
}
void CabPage::paintOverChildren (juce::Graphics& g) { if (! over) return; g.setColour (theme::blue.withAlpha (0.3f)); g.fillAll(); g.setColour (theme::chalk); g.setFont (theme::font (20, 600)); g.drawText ("Drop to load this impulse response", getLocalBounds(), juce::Justification::centred); }

static juce::String hzText (double f) { return f >= 1000 ? juce::String (f / 1000, f < 10000 && std::fmod (f, 1000.0) > 1 ? 1 : 0) + "k" : juce::String (juce::roundToInt (f)); }
void CabPage::drawResponse (juce::Graphics& g, juce::Rectangle<int> area)
{
    auto r = area.toFloat().reduced (12, 6); auto head = r.removeFromTop (20); r.removeFromBottom (15); r.removeFromLeft (24); const float lo = -30, hi = 18;
    auto X = [&] (double f) { return r.getX() + r.getWidth() * (float) (std::log (f / 30) / std::log (600.0)); }; auto Y = [&] (float db) { return juce::jmap (db, lo, hi, r.getBottom(), r.getY()); };
    g.setFont (theme::mono (11)); for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 }) { g.setColour (theme::grid); g.drawVerticalLine ((int) X (f), r.getY(), r.getBottom()); g.setColour (theme::inkSoft); g.drawText (hzText (f), juce::Rectangle<float> (36, 14).withPosition (X (f) - 18, r.getBottom() + 1), juce::Justification::centred); } for (int db = -30; db <= 10; db += 10) { g.setColour (theme::grid); g.drawHorizontalLine ((int) Y ((float) db), r.getX(), r.getRight()); g.setColour (theme::inkSoft); g.drawText (juce::String (db), juce::Rectangle<float> (26, 14).withPosition (r.getX() - 29, Y ((float) db) - 7), juce::Justification::centredRight); }
    const auto n = (size_t) Cabinet::showPoints; std::vector<std::complex<float>> sum (n); std::vector<float> loose (n, 0.0f); int used = 0; bool solo = false, any = false; for (auto* id : stripId) any = any || proc.get (juce::String (id) + "on") > 0.5f; for (auto* id : stripId) solo = solo || (proc.get (juce::String (id) + "on") > 0.5f && proc.get (juce::String (id) + "solo") > 0.5f);
    auto line = [&] (auto&& db, juce::Colour c, float t) { juce::Path p; for (size_t i = 0; i < n; ++i) { const juce::Point<float> q (X (Cabinet::showHz ((int) i)), Y (juce::jlimit (lo - 20, hi + 20, db (i)))); if (i) p.lineTo (q); else p.startNewSubPath (q); } g.setColour (c); g.strokePath (p, juce::PathStrokeType (t)); };
    g.saveState(); g.reduceClipRegion (r.toNearestInt());
    if (inRoom)
    {
        const bool have = shown.ears[0].size() == n; if (have) for (size_t e = 0; e < 2; ++e) line ([&] (size_t i) { return juce::Decibels::gainToDecibels (std::abs (shown.ears[e][i]), -100.0f); }, stripColour[e], 1.6f);
        g.restoreState(); g.setColour (theme::ink); g.setFont (theme::font (15, 600)); g.drawText ("What your ears hear, dB", head, juce::Justification::centredLeft); g.setFont (theme::font (13)); g.setColour (theme::inkSoft); g.drawText (have ? "Blue: left ear. Orange: right ear" : "Calculating", head, juce::Justification::centredRight); return;
    }
    for (size_t s = 0; s < Cabinet::numStrips; ++s)
    {
        const juce::String id (stripId[s]); const auto& h = shown.response[s]; if (proc.get (id + "on") < 0.5f || (solo && proc.get (id + "solo") < 0.5f) || h.size() != n) continue; const float gain = juce::Decibels::decibelsToGain (proc.get (id + "level")) * (proc.get (id + "invert") > 0.5f ? -1.0f : 1.0f); ++used;
        for (size_t i = 0; i < n; ++i) if (s == Cabinet::room) loose[i] += std::norm (h[i] * gain); else sum[i] += h[i] * gain; line ([&] (size_t i) { return juce::Decibels::gainToDecibels (std::abs (h[i] * gain), -100.0f); }, stripColour[s], 1.4f);
    }
    if (used > 1) line ([&] (size_t i) { return 10 * std::log10 (std::norm (sum[i]) + loose[i] + 1e-10f); }, theme::ink, 2.2f); g.restoreState();
    g.setColour (theme::ink); g.setFont (theme::font (15, 600)); g.drawText ("Frequency response, dB", head, juce::Justification::centredLeft); g.setFont (theme::font (13)); g.setColour (theme::inkSoft); g.drawText (used == 0 ? (any ? "Calculating" : "No mic is on") : used > 1 ? "Black: all together" : "Box and speaker resonance " + juce::String (juce::roundToInt (shown.resonance)) + " Hz", head, juce::Justification::centredRight);
}
void CabPage::drawRoomFacts (juce::Graphics& g, juce::Rectangle<int> area)
{
    auto r = area.toFloat().reduced (14, 8); const auto& f = shown.facts; if (f.t60[0] <= 0) return; g.setColour (theme::ink); g.setFont (theme::font (15, 600)); g.drawText ("Reverberation time, seconds", r.removeFromTop (18), juce::Justification::centredLeft);
    auto text = r.removeFromBottom (juce::jmin (74.0f, r.getHeight() * 0.28f)); r.removeFromBottom (6); auto bars = r.removeFromTop (r.getHeight() * 0.48f); bars.removeFromTop (16); auto axis = bars.removeFromBottom (15); double most = 0.3; for (double t : f.t60) most = juce::jmax (most, t);
    for (size_t b = 0; b < numBands; ++b) { const float w = bars.getWidth() / numBands, x = bars.getX() + w * (float) b, h = bars.getHeight() * (float) (f.t60[b] / most); g.setColour (stripColour[2].withAlpha (0.85f)); g.fillRect (juce::Rectangle<float> (x + 4, bars.getBottom() - h, w - 8, h)); g.setColour (theme::ink); g.setFont (theme::mono (12)); g.drawText (juce::String (f.t60[b], f.t60[b] < 0.995 ? 2 : 1), juce::Rectangle<float> (x, bars.getBottom() - h - 15, w, 14), juce::Justification::centred); g.setColour (theme::inkSoft); g.drawText (hzText (b == 0 ? 63 : 125 << (b - 1)), juce::Rectangle<float> (x, axis.getY(), w, 15), juce::Justification::centred); }
    r.removeFromTop (8); g.setColour (theme::ink); g.setFont (theme::font (15, 600)); g.drawText ("How the sound dies away, dB", r.removeFromTop (18), juce::Justification::centredLeft); r.removeFromTop (6); auto axis2 = r.removeFromBottom (14); r.removeFromLeft (26); auto& d = inRoom ? shown.earDecay : shown.roomDecay; const bool have = (inRoom || proc.cabSettings().roomOn) && d.size() > 2;
    if (have)
    {
        size_t end = 0; while (end + 1 < d.size() && d[end] > -60) ++end; end = juce::jmax ((size_t) 10, end); g.setFont (theme::mono (11)); for (int db = 0; db >= -60; db -= 20) { const float y = r.getY() + r.getHeight() * (float) -db / 60; g.setColour (theme::grid); g.drawHorizontalLine ((int) y, r.getX(), r.getRight()); g.setColour (theme::inkSoft); g.drawText (juce::String (db), juce::Rectangle<float> (r.getX() - 30, y - 7, 26, 14), juce::Justification::centredRight); }
        juce::Path p; for (size_t i = 0; i <= end && i < d.size(); ++i) { const juce::Point<float> q (r.getX() + r.getWidth() * (float) i / (float) end, r.getY() + r.getHeight() * juce::jlimit (0.0f, 1.0f, -d[i] / 60)); if (i) p.lineTo (q); else p.startNewSubPath (q); } g.setColour (theme::ink); g.strokePath (p, juce::PathStrokeType (2)); g.setColour (theme::inkSoft); g.drawText ("0", axis2.withTrimmedLeft (26), juce::Justification::centredLeft); g.drawText (juce::String ((double) end * 0.01, 2) + " s", axis2, juce::Justification::centredRight);
    }
    else { g.setColour (theme::inkSoft); g.setFont (theme::font (14)); g.drawText (inRoom ? "Calculating" : "Switch the room mic on to calculate it.", r, juce::Justification::centred); }
    g.setFont (theme::font (13.5f)); g.setColour (theme::inkSoft); const juce::String t = (inRoom ? "You are " + juce::String (shown.away, 1) + " m from the cabinet. Beyond " + juce::String (f.criticalDistance, 1) + " m you hear more room than cabinet.\n" : "The mic is " + juce::String (f.distance, 1) + " m from the cabinet. Beyond " + juce::String (f.criticalDistance, 1) + " m it picks up more room than cabinet.\n") + "Below " + juce::String (juce::roundToInt (f.crossover)) + " Hz the room is calculated from its standing waves, above that from reflections."; g.drawFittedText (t, text.toNearestInt(), juce::Justification::topLeft, 4, 0.9f);
}
