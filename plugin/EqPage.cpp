#include "EqPage.h"

static juce::String hzText (double f) { return f >= 1000 ? juce::String (f / 1000, f < 9995 ? 2 : 1) + " kHz" : (f < 100 ? juce::String (f, 1) : juce::String (juce::roundToInt (f))) + " Hz"; }
static juce::String gainText (double g) { return (g > 0.05 ? "+" : "") + juce::String (g, 1) + " dB"; }

// ------------------------------------------------------------------------------------------- Plot
juce::Rectangle<float> EqGraph::plot() const { return getLocalBounds().toFloat().withTrimmedLeft (38).withTrimmedRight (40).withTrimmedTop (30).withTrimmedBottom (24); }
float EqGraph::xOf (double hz) const { const auto p = plot(); return p.getX() + p.getWidth() * (float) (std::log (hz / lowest) / std::log (highest / lowest)); }
double EqGraph::hzAt (float x) const { const auto p = plot(); return lowest * std::pow (highest / lowest, juce::jlimit (0.0, 1.0, (double) (x - p.getX()) / p.getWidth())); }
float EqGraph::yOf (double db) const { const auto p = plot(); return p.getCentreY() - (float) (db / gainSpan) * p.getHeight() / 2; }
double EqGraph::dbAt (float y) const { const auto p = plot(); return (double) (p.getCentreY() - y) / (p.getHeight() / 2) * gainSpan; }

std::vector<DragSheet::Handle> EqGraph::handles()
{
    std::vector<Handle> h; const auto all = proc.eqBands(); for (size_t i = 0; i < all.size(); ++i) if (const auto& b = all[i]; b.type != EqBand::unused) h.push_back ({ (int) i, { xOf (b.hz), yOf (EqBand::hasGain (b.type) ? b.gain : 0) } }); return h;
}
std::vector<juce::String> EqGraph::idsOf (int i) { return { SolderProcessor::eqId (i, "freq"), SolderProcessor::eqId (i, "gain") }; }
void EqGraph::moveTo (int i, juce::Point<float> p) { put (SolderProcessor::eqId (i, "freq"), hzAt (p.x)); if (EqBand::hasGain (proc.eqBands()[(size_t) i].type)) put (SolderProcessor::eqId (i, "gain"), juce::jlimit (-18.0, 18.0, dbAt (p.y))); }
void EqGraph::nudge (int i, float dx, float dy)
{
    const auto b = proc.eqBands()[(size_t) i]; if (dx != 0) put (SolderProcessor::eqId (i, "freq"), juce::jlimit (lowest, highest, b.hz * std::pow (2.0, dx / 24))); if (dy != 0 && EqBand::hasGain (b.type)) put (SolderProcessor::eqId (i, "gain"), juce::jlimit (-18.0, 18.0, b.gain - dy * 0.5));
}
void EqGraph::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu()) { DragSheet::mouseDown (e); return; }
    const int i = hit (e.position); if (i < 0) return; selected = i; if (onPick) onPick (i); const auto b = proc.eqBands()[(size_t) i]; juce::PopupMenu m; for (int t = 1; t < EqBand::numTypes; ++t) m.addItem (t, EqBand::names[t], true, t == b.type); m.addSeparator(); m.addItem (100, "On", true, b.on); m.addItem (101, "Remove");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [s = juce::Component::SafePointer<EqGraph> (this), i, b] (int r) { if (s == nullptr || r == 0) return; if (r == 101) { if (s->onRemove) s->onRemove (i); } else if (r == 100) s->proc.set (SolderProcessor::eqId (i, "on"), b.on ? 0.0f : 1.0f); else s->proc.set (SolderProcessor::eqId (i, "type"), (float) r); });
}
void EqGraph::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() || ! plot().contains (e.position)) return; if (const int i = hit (e.position); i >= 0) { proc.set (SolderProcessor::eqId (i, "gain"), 0); return; }
    if (onAdd) onAdd (EqBand::peak, hzAt (e.position.x), juce::jlimit (-18.0, 18.0, dbAt (e.position.y)));
}
void EqGraph::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    int i = hit (e.position); if (i < 0) i = selected; if (i < 0 || proc.eqBands()[(size_t) i].type == EqBand::unused || w.isInertial) return; const float d = (std::abs (w.deltaY) > std::abs (w.deltaX) ? w.deltaY : -w.deltaX) * (w.isReversed ? -1.0f : 1.0f);
    const auto id = SolderProcessor::eqId (i, "q"); if (dragging >= 0) { auto* p = proc.params.getParameter (id); p->beginChangeGesture(); p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, p->getValue() + d * 0.25f)); p->endChangeGesture(); } else proc.set (id, juce::jlimit (0.1f, 18.0f, proc.get (id) * std::pow (3.7f, d)));
}
bool EqGraph::keyPressed (const juce::KeyPress& k)
{
    if (selected < 0) return false; if (k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey) { if (onRemove) onRemove (selected); return true; } return DragSheet::keyPressed (k);
}

void EqGraph::analyse()
{
    auto& t = proc.eqWaves; const int N = WaveTap::size, w = t.write.load (std::memory_order_acquire); const double sr = proc.getSampleRate();
    if (window.empty()) { window.resize ((size_t) heard); for (int i = 0; i < heard; ++i) window[(size_t) i] = (float) ((1 - std::cos (2 * juce::MathConstants<double>::pi * i / heard)) * 2 / heard); }      // a full-scale sine reads 0 dB
    if (sr <= 0 || w == lastWrite) { if (++stale > 8) { sounding = false; for (auto* x : { &before, &after }) for (auto& v : *x) v = juce::jmax ((float) floorDb, v - 3); } return; } lastWrite = w; stale = 0; sounding = true;
    for (int k = 0; k < 2; ++k)
    {
        power.assign ((size_t) fftSize / 2 + 1, 0); auto& show = k ? after : before;
        for (int c = 0; c < 2; ++c)
        {
            work.assign ((size_t) fftSize * 2, 0); for (int i = 0; i < heard; ++i) work[(size_t) i] = t.data[(size_t) (2 * k + c)][(size_t) ((w - heard + i + N) % N)].load (std::memory_order_relaxed) * window[(size_t) i];
            fft.performRealOnlyForwardTransform (work.data(), true); for (size_t i = 0; i < power.size(); ++i) power[i] += 0.5f * (juce::square (work[2 * i]) + juce::square (work[2 * i + 1]));       // of left and right, so that opposite phases don't cancel
        }
        for (int i = 0; i < points; ++i)
        {
            const double at = showHz (i) * fftSize / sr, half = at * 0.029; float e = 0; const int last = fftSize / 2;       // a twelfth of an octave wide
            if (at >= last) e = 0; else if (half < 1) { const int a = (int) at; const float f = (float) (at - a); e = power[(size_t) a] * (1 - f) + power[(size_t) juce::jmin (last, a + 1)] * f; } else for (int b = juce::jmax (1, juce::roundToInt (at - half)); b <= juce::jmin (last, juce::roundToInt (at + half)); ++b) e = juce::jmax (e, power[(size_t) b]);
            const float db = juce::jmax ((float) floorDb, 10 * std::log10 (e + 1e-20f)); auto& v = show[(size_t) i]; v += (db - v) * (db > v ? 0.55f : 0.16f);
        }
    }
}
float EqGraph::levelAt (bool out, double hz) const { return (out ? after : before)[(size_t) juce::jlimit (0, points - 1, juce::roundToInt (std::log (hz / lowest) / std::log (highest / lowest) * (points - 1)))]; }

void EqGraph::drawTrace (juce::Graphics& g, const Trace& t, juce::Colour c, bool fill)
{
    const auto r = plot(); juce::Path p; for (int i = 0; i < points; ++i) { const juce::Point<float> q (r.getX() + r.getWidth() * (float) i / (points - 1), r.getY() + r.getHeight() * juce::jlimit (0.0f, 1.02f, (float) (t[(size_t) i] / floorDb))); if (i) p.lineTo (q); else p.startNewSubPath (q); }
    if (fill) { auto a = p; a.lineTo (r.getRight(), r.getBottom() + 4); a.lineTo (r.getX(), r.getBottom() + 4); a.closeSubPath(); g.setColour (c.withAlpha (0.22f)); g.fillPath (a); } g.setColour (c); g.strokePath (p, juce::PathStrokeType (1.5f));
}
void EqGraph::paint (juce::Graphics& g)
{
    const auto r = plot(); const double sr = proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000; const bool on = proc.eqOn(); const auto all = proc.eqBands(); const juce::Colour was = theme::inkSoft, is = theme::pencil;
    g.fillAll (theme::paper); g.setFont (theme::mono (12));
    for (double d : { 1.0, 10.0, 100.0, 1000.0, 10000.0 }) for (int k = 1; k < 10; ++k) { const double f = d * k; if (f < lowest || f > highest) continue; const bool main = k == 1 || k == 2 || k == 5; g.setColour (theme::grid.withAlpha (main ? 1.0f : 0.5f)); g.drawVerticalLine (juce::roundToInt (xOf (f)), r.getY(), r.getBottom()); if (main) { g.setColour (theme::inkSoft); g.drawText (f >= 1000 ? juce::String (juce::roundToInt (f / 1000)) + "k" : juce::String (juce::roundToInt (f)), juce::Rectangle<float> (40, 16).withCentre ({ xOf (f), r.getBottom() + 11 }), juce::Justification::centred); } }
    for (int d = -18; d <= 18; d += 6) { g.setColour (d == 0 ? theme::inkSoft : theme::grid); g.drawHorizontalLine (juce::roundToInt (yOf (d)), r.getX(), r.getRight()); g.setColour (theme::ink); g.drawText ((d > 0 ? "+" : "") + juce::String (d), juce::Rectangle<float> (0, yOf (d) - 8, 33, 16), juce::Justification::centredRight); }
    g.setColour (theme::inkSoft); for (int d = -12; d > floorDb; d -= 12) g.drawText (juce::String (d), juce::Rectangle<float> (r.getRight() + 5, r.getY() + r.getHeight() * (float) (d / floorDb) - 8, 34, 16), juce::Justification::centredLeft);
    g.saveState(); g.reduceClipRegion (r.toNearestInt()); drawTrace (g, before, was, true); drawTrace (g, after, is, false);
    std::array<Equalizer::Design, Equalizer::numBands> d; for (size_t i = 0; i < d.size(); ++i) if (all[i].on) d[i] = Equalizer::design (all[i], sr);
    auto curve = [&] (int only) { juce::Path p; const int W = (int) r.getWidth(); for (int x = 0; x <= W; x += 1) { const double f = hzAt (r.getX() + (float) x); double db = 0; for (size_t i = 0; i < d.size(); ++i) if (d[i].stages > 0 && (only < 0 || only == (int) i)) db += 20 * std::log10 (std::abs (Equalizer::response (d[i], f, sr)) + 1e-9); const float y = juce::jlimit (r.getY() - 20, r.getBottom() + 20, yOf (db)); if (x) p.lineTo (r.getX() + (float) x, y); else p.startNewSubPath (r.getX(), y); } return p; };
    if (selected >= 0 && all[(size_t) selected].type != EqBand::unused && all[(size_t) selected].on) { auto p = curve (selected); auto a = p; a.lineTo (r.getRight(), yOf (0)); a.lineTo (r.getX(), yOf (0)); a.closeSubPath(); g.setColour (theme::blue.withAlpha (on ? 0.16f : 0.07f)); g.fillPath (a); }
    const bool any = std::any_of (all.begin(), all.end(), [] (auto& b) { return b.type != EqBand::unused; }); if (any) { g.setColour (theme::ink.withAlpha (on ? 1.0f : 0.35f)); g.strokePath (curve (-1), juce::PathStrokeType (2.4f)); } g.restoreState();
    for (int pass = 0; pass < 2; ++pass) for (auto& h : handles())
    {
        const bool sel = h.item == selected; if (sel != (pass == 1)) continue; const auto& b = all[(size_t) h.item]; const auto c = sel ? theme::blue : theme::ink; const bool lit = b.on && on; if (sel) { g.setColour (c.withAlpha (0.25f)); g.fillEllipse (juce::Rectangle<float> (31, 31).withCentre (h.at)); }
        const auto dot = juce::Rectangle<float> (22, 22).withCentre (h.at); g.setColour (lit ? c : theme::paper); g.fillEllipse (dot); g.setColour (c); g.drawEllipse (dot, 1.6f); g.setColour (lit ? juce::Colours::white : c); g.setFont (theme::font (14, 600)); g.drawText (juce::String (h.item + 1), dot, juce::Justification::centred);
    }
    auto head = getLocalBounds().toFloat().withTrimmedLeft (38).withTrimmedRight (40).withHeight (30); g.setFont (theme::font (15, 600)); g.setColour (theme::ink); g.drawText ("EQ curve, dB", head, juce::Justification::centredLeft);
    g.setFont (theme::font (14, 500)); auto key = [&] (const juce::String& t, juce::Colour c, float w) { auto a = head.removeFromRight (w); g.setColour (c); g.fillRect (a.removeFromLeft (16).withSizeKeepingCentre (16, 3)); a.removeFromLeft (6); g.drawText (t, a, juce::Justification::centredLeft); }; g.setColour (theme::inkSoft); g.drawText ("dBFS", getLocalBounds().toFloat().withHeight (30).withTrimmedRight (6), juce::Justification::centredRight); key ("After EQ", is, 84); key ("Original", was, 84);
    g.setColour (theme::inkSoft); g.setFont (theme::font (15)); if (! any) g.drawText ("Double-click to add a peak, or choose a filter above.", r.withTop (r.getCentreY() + 8).withHeight (22), juce::Justification::centred); if (! sounding) g.drawText ("No audio is running.", r.withTop (r.getBottom() - 30), juce::Justification::centredTop);
    if (hasKeyboardFocus (true)) { g.setColour (theme::amber); g.drawRect (getLocalBounds(), 2); }
}

// ------------------------------------------------------------------------------------------- Page
void EqPage::Chip::paintButton (juce::Graphics& g, bool over, bool)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f); const bool used = band.type != EqBand::unused; g.setColour (chosen ? theme::blue : over && used ? theme::enamelHi.brighter (0.12f) : used ? theme::enamelHi : theme::enamelLo); g.fillRoundedRectangle (r, 3); g.setColour (hasKeyboardFocus (true) ? theme::amber : theme::line); g.drawRoundedRectangle (r, 3, 1);
    r.reduce (7, 4); const float a = band.on ? 1.0f : 0.45f; const auto dim = chosen ? juce::Colours::white : theme::chalkDim; g.setFont (theme::font (14, 600)); g.setColour ((used ? theme::chalk : theme::chalkDim).withAlpha (used ? a : 0.6f)); auto top = r.removeFromTop (r.getHeight() / 2); g.drawText (juce::String (index + 1) + (used ? juce::String ("  ") + EqBand::names[band.type] : juce::String()), top, juce::Justification::centredLeft, true);
    if (used) { g.setFont (theme::font (13)); g.setColour (dim.withAlpha (a)); g.drawFittedText (hzText (band.hz) + (EqBand::hasGain (band.type) ? "  " + gainText (band.gain) : juce::String()), r.toNearestInt(), juce::Justification::centredLeft, 1, 0.75f); }
}

EqPage::EqPage (SolderProcessor& p) : proc (p), graph (p), level (p, "eqLevel", "Level", "dB", "Volume after the equalizer. Use it to compare on and off at the same loudness."), onA (p.params, "eq", on)
{
    addAndMakeVisible (graph); addAndMakeVisible (on); on.setTooltip ("Switch the whole equalizer in or out to compare"); level.labelWidth = 40; addAndMakeVisible (level);
    static const char* tips[] = { "Raise or lower the sound around one frequency", "Raise or lower everything below a frequency", "Raise or lower everything above a frequency", "Take away everything below a frequency (low cut)", "Take away everything above a frequency (high cut)", "Keep only the sound around one frequency", "Take one frequency out" };
    for (int i = 0; i < EqBand::numTypes - 1; ++i) { adds[i].setButtonText (juce::String ("+ ") + EqBand::names[i + 1]); adds[i].setTitle (juce::String ("Add ") + EqBand::names[i + 1]); adds[i].setTooltip (tips[i]); adds[i].onClick = [this, i] { add (i + 1); }; addAndMakeVisible (adds[i]); }
    for (int i = 0; i < Equalizer::numBands; ++i) { chips.push_back (std::make_unique<Chip> (i)); chips.back()->onClick = [this, i] { if (shown[(size_t) i].type != EqBand::unused) select (i); }; addAndMakeVisible (*chips.back()); }
    removeB.onClick = [this] { remove (graph.selected); }; addChildComponent (removeB); addChildComponent (pointOn);
    graph.onPick = [this] (int i) { select (i); }; graph.onAdd = [this] (int t, double f, double g) { add (t, f, g); }; graph.onRemove = [this] (int i) { remove (i); }; refresh(); startTimerHz (30);
}
void EqPage::add (int t, double hz, double g)
{
    if (hz <= 0)
    {
        static const double start[] = { 1000, 1000, 120, 4000, 80, 8000, 1000, 1000 }; hz = start[t]; const auto all = proc.eqBands();      // not on top of another point
        for (int k = 0; k < 12; ++k) { if (std::none_of (all.begin(), all.end(), [&] (auto& b) { return b.type != EqBand::unused && std::abs (std::log2 (b.hz / hz)) < 0.3; })) break; hz = hz * 1.6 > 16000 ? hz * 1.6 / 400 : hz * 1.6; }
    }
    const int i = proc.addEqBand (t, hz, g); if (i >= 0) select (i); refresh();
}
void EqPage::remove (int i) { if (i < 0) return; proc.set (SolderProcessor::eqId (i, "type"), 0); refresh(); }
void EqPage::select (int i) { graph.selected = i; refresh(); }
void EqPage::build()
{
    // The settings of the selected point
    const int i = built = graph.selected; pointA = nullptr; type.reset(); slope.reset(); freq.reset(); gain.reset(); q.reset(); removeB.setVisible (i >= 0); pointOn.setVisible (i >= 0); if (i < 0) { resized(); return; }
    auto id = [i] (const char* w) { return SolderProcessor::eqId (i, w); }; type = std::make_unique<PickSetting> (proc, id ("type"), "Type"); slope = std::make_unique<PickSetting> (proc, id ("slope"), "Slope"); type->labelWidth = slope->labelWidth = 42;
    freq = std::make_unique<BarSetting> (proc, id ("freq"), "Frequency", "Hz"); gain = std::make_unique<BarSetting> (proc, id ("gain"), "Gain", "dB"); q = std::make_unique<BarSetting> (proc, id ("q"), "Q", "", "How narrow the point is, or how sharply a pass filter turns. On the plot: scroll."); freq->labelWidth = 68; gain->labelWidth = 38; q->labelWidth = 20;
    for (auto* c : std::initializer_list<juce::Component*> { type.get(), slope.get(), freq.get(), gain.get(), q.get() }) addAndMakeVisible (c); pointA = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.params, id ("on"), pointOn); resized();
}
void EqPage::refresh()
{
    shown = proc.eqBands(); full = 0; for (auto& b : shown) full += b.type != EqBand::unused; auto used = [this] (int i) { return i >= 0 && shown[(size_t) i].type != EqBand::unused; };
    if (! used (graph.selected)) { int next = -1; for (int i = 0; i < Equalizer::numBands; ++i) if (used (i) && (next < 0 || i <= graph.selected)) next = i; graph.selected = next; }
    if (built != graph.selected) build();
    if (built >= 0) { const int t = shown[(size_t) built].type; gain->setEnabled (EqBand::hasGain (t)); gain->setAlpha (EqBand::hasGain (t) ? 1.0f : 0.4f); slope->setVisible (EqBand::hasSlope (t)); }
    for (auto& a : adds) a.setEnabled (full < Equalizer::numBands);
    for (int i = 0; i < Equalizer::numBands; ++i) { auto& c = *chips[(size_t) i]; const auto& b = shown[(size_t) i]; const bool now = i == graph.selected; if (c.chosen != now || c.band.type != b.type || c.band.on != b.on || c.band.hz != b.hz || c.band.gain != b.gain) { c.chosen = now; c.band = b; c.setTitle ("Point " + juce::String (i + 1) + ", " + EqBand::names[b.type]); c.repaint(); } c.setEnabled (b.type != EqBand::unused); }
    repaint (heading); repaint (hint); graph.repaint();
}
void EqPage::timerCallback() { if (! isShowing()) return; graph.analyse(); refresh(); }
void EqPage::resized()
{
    auto r = getLocalBounds().reduced (14, 10); auto top = r.removeFromTop (28); on.setBounds (top.removeFromLeft (124)); level.setBounds (top.removeFromRight (juce::jlimit (130, 190, getWidth() / 6)).reduced (0, 2)); top.removeFromRight (12); top.removeFromLeft (8); const int w = juce::jmin (106, (top.getWidth() - 6 * 3) / 7); for (auto& a : adds) { a.setBounds (top.removeFromLeft (w)); top.removeFromLeft (3); }
    r.removeFromTop (8); auto low = r.removeFromBottom (62); r.removeFromBottom (8); auto row = r.removeFromBottom (42); r.removeFromBottom (8); graph.setBounds (r); const int cw = (row.getWidth() - 9 * 4) / 10; for (auto& c : chips) { c->setBounds (row.removeFromLeft (cw)); row.removeFromLeft (4); }
    hint = low; auto a = low.removeFromTop (28); low.removeFromTop (4); heading = a.removeFromLeft (70); pointOn.setBounds (a.removeFromLeft (70)); a.removeFromLeft (8); if (built < 0) return; type->setBounds (a.removeFromLeft (180)); a.removeFromLeft (16); slope->setBounds (a.removeFromLeft (190)); removeB.setBounds (a.removeFromRight (90));
    const int third = (low.getWidth() - 32) / 3; freq->setBounds (low.removeFromLeft (third + 30)); low.removeFromLeft (16); gain->setBounds (low.removeFromLeft (third)); low.removeFromLeft (16); q->setBounds (low);
}
void EqPage::paint (juce::Graphics& g)
{
    g.fillAll (theme::enamel);
    if (built >= 0) { g.setColour (theme::chalk); g.setFont (theme::font (16, 600)); g.drawText ("Point " + juce::String (built + 1), heading, juce::Justification::centredLeft); return; }
    g.setColour (theme::chalkDim); g.setFont (theme::font (14.5f)); g.drawFittedText ("Up to ten points. Drag them for frequency and gain, scroll for Q, and right-click for more. The equalizer plays after the cabinet and room, and over a NAM model too. NAM training and exported impulse responses leave it out.", hint, juce::Justification::centredLeft, 2);
}
