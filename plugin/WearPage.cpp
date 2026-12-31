#include "WearPage.h"
using namespace solder;

struct WearPage::Job : public juce::ThreadPoolJob
{
    Job (std::shared_ptr<Work> w, const Schematic& s, std::string p) : ThreadPoolJob ("part"), work (std::move (w)), sch (s), part (std::move (p)) {}
    JobStatus runJob() override
    {
        if (work->cancel) return jobHasFinished;
        const auto d = compareSound (work->reference, testPhrase (applyUnit (sch, nullptr, part)));
        const juce::ScopedLock sl (work->lock); if (part.empty()) work->all = d; else work->found[part] = d; ++work->done; return jobHasFinished;
    }
    std::shared_ptr<Work> work; Schematic sch; std::string part;
};

WearPage::WearPage (SolderProcessor& p) : proc (p)
{
    for (auto pr : { std::tuple<juce::Slider*, juce::Label*, const char*> { &tol, &tolL, "Tolerance" }, { &wear, &wearL, "Wear" } })
    {
        auto [s, l, n] = pr; s->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag); s->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0); s->setRange (0, 10, 0.1); s->getProperties().set ("panel", true); s->setPopupDisplayEnabled (true, true, this); s->setTitle (n); s->setDoubleClickReturnValue (true, 0); l->setText (n, juce::dontSendNotification); l->setFont (theme::font (16, 600)); l->setJustificationType (juce::Justification::centred); addAndMakeVisible (s); addAndMakeVisible (l);
    }
    tol.setTooltip ("0 is exactly as drawn. 5 is the tolerance printed on the parts (10% resistors, 20% pots, and so on). 10 is twice that."); wear.setTooltip ("0 is new. 10 is decades of use: weak tubes, dried-out filter caps, leaky coupling caps, resistors that have crept up.");
    tol.onDragEnd = [this] { apply ([this] (Unit& u) { u.tolerance = tol.getValue(); }); }; wear.onDragEnd = [this] { apply ([this] (Unit& u) { u.wear = wear.getValue(); }); };
    tol.onValueChange = [this] { if (! refreshing && ! tol.isMouseButtonDown()) tol.onDragEnd(); }; wear.onValueChange = [this] { if (! refreshing && ! wear.isMouseButtonDown()) wear.onDragEnd(); };
    roll.onClick = [this] { apply ([] (Unit& u) { if (! u.set()) u.tolerance = 5; u.on = true; u.number = juce::Random::getSystemRandom().nextInt (9999) + 1; }); };
    prev.onClick = [this] { apply ([] (Unit& u) { u.number = juce::jmax (1, u.number - 1); }); }; next.onClick = [this] { apply ([] (Unit& u) { u.number = juce::jmin (9999, u.number + 1); }); }; prev.setTitle ("Previous unit"); next.setTitle ("Next unit");
    on.onClick = [this] { apply ([this] (Unit& u) { u.on = on.getToggleState(); }); }; on.setTooltip ("Off plays the circuit exactly as drawn, so you can compare");
    find.setTooltip ("Changes one part at a time and measures how much the sound moves"); find.onClick = [this] { if (work) { work->cancel = true; work = nullptr; stopTimer(); find.setButtonText ("Find what matters"); } else measure(); };
    numL.setFont (theme::font (17, 600)); numL.setJustificationType (juce::Justification::centred);
    for (auto* c : std::initializer_list<juce::Component*> { &roll, &prev, &next, &find, &on, &numL, &vp }) addAndMakeVisible (c); vp.setViewedComponent (&list, false); vp.setScrollBarsShown (true, false); refresh();
}
WearPage::~WearPage() { if (work) work->cancel = true; pool = nullptr; }

void WearPage::apply (std::function<void (Unit&)> f) { auto s = proc.edit().schematic(); f (s.unit); if (s.toText() != proc.edit().schematic().toText()) proc.edit().setSchematic (s, CircuitSlot::sameAmp); }
void WearPage::refresh()
{
    const auto t = proc.edit().schematicWithKnobs().toText(); const auto& u = proc.edit().schematic().unit; refreshing = true; tol.setValue (u.tolerance, juce::sendNotificationSync); wear.setValue (u.wear, juce::sendNotificationSync); refreshing = false; on.setToggleState (u.on, juce::dontSendNotification); on.setEnabled (u.set()); find.setEnabled (u.set()); numL.setText ("Unit " + juce::String (u.number), juce::dontSendNotification);
    if (t == shown) return; shown = t; if (work) { work->cancel = true; work = nullptr; stopTimer(); find.setButtonText ("Find what matters"); } overall.esr = -1; rebuildRows(); repaint();
}
void WearPage::rebuildRows() { auto s = proc.edit().engine.withCabinet (proc.edit().schematic()); s.unit.on = true; std::vector<Change> c; applyUnit (s, &c); rows.clear(); for (auto& x : c) rows.push_back ({ x, -1, 0 }); sortRows(); }
void WearPage::sortRows() { std::stable_sort (rows.begin(), rows.end(), [] (auto& a, auto& b) { if (a.esr != b.esr) return a.esr > b.esr; return std::abs (a.c.percent) > std::abs (b.c.percent); }); list.setSize (juce::jmax (100, vp.getMaximumVisibleWidth()), juce::jmax (vp.getHeight(), 24 * (int) rows.size())); list.repaint(); }
void WearPage::measure()
{
    auto s = proc.edit().engine.withCabinet (proc.edit().schematicWithKnobs()); s.unit.on = true; auto plain = s; plain.unit = {}; work = std::make_shared<Work>(); work->total = (int) rows.size() + 1; find.setButtonText ("Stop"); if (! pool) pool = std::make_unique<juce::ThreadPool> (juce::ThreadPoolOptions().withNumberOfThreads (juce::jlimit (1, 6, juce::SystemStats::getNumPhysicalCpus() - 2)).withDesiredThreadPriority (juce::Thread::Priority::low));
    pool->addJob ([w = work, pool = pool.get(), plain, s, list = rows] { w->reference = testPhrase (plain); if (w->reference.empty()) w->cancel = true; pool->addJob (new Job (w, s, {}), true); for (auto& r : list) pool->addJob (new Job (w, s, r.c.part), true); });
    startTimerHz (8);
}
void WearPage::measureNow() { measure(); while (work && work->done < work->total && ! work->cancel) juce::Thread::sleep (20); timerCallback(); }
void WearPage::timerCallback()
{
    if (! work) { stopTimer(); return; }
    { const juce::ScopedLock sl (work->lock); for (auto& r : rows) if (auto it = work->found.find (r.c.part); it != work->found.end()) { r.esr = it->second.esr; r.level = it->second.levelDb; } }
    if (work->cancel || work->done >= work->total) { overall = work->all; work = nullptr; stopTimer(); find.setButtonText ("Find what matters"); sortRows(); } else find.setButtonText ("Stop (" + juce::String (100 * work->done / work->total) + "%)");
    list.repaint(); repaint();
}
void WearPage::resized()
{
    auto r = getLocalBounds().reduced (24, 20); auto left = r.removeFromLeft (300); r.removeFromLeft (20); card = r; auto in = r.reduced (16, 12); in.removeFromTop (52); vp.setBounds (in); sortRows();
    left.removeFromTop (62); auto k = left.removeFromTop (juce::jmin (170, left.getHeight() / 3)); auto a = k.removeFromLeft (k.getWidth() / 2); tolL.setBounds (a.removeFromBottom (22)); wearL.setBounds (k.removeFromBottom (22)); const int d = juce::jmin (a.getWidth(), a.getHeight()); tol.setBounds (a.withSizeKeepingCentre (d, d)); wear.setBounds (k.withSizeKeepingCentre (d, d));
    left.removeFromTop (12); auto n = left.removeFromTop (30); prev.setBounds (n.removeFromLeft (34)); next.setBounds (n.removeFromRight (34)); numL.setBounds (n); left.removeFromTop (8); roll.setBounds (left.removeFromTop (32)); left.removeFromTop (8); find.setBounds (left.removeFromTop (32)); left.removeFromTop (8); on.setBounds (left.removeFromTop (28)); left.removeFromTop (12); text = left;
}
static juce::String pctText (double esr) { const double p = 100 * esr; return p < 0.01 ? juce::String ("none") : juce::String (p, p < 1 ? 2 : 1) + "%"; }
void WearPage::paint (juce::Graphics& g)
{
    g.fillAll (theme::enamel); g.setColour (theme::chalk); g.setFont (theme::font (20, 600)); g.drawText (proc.edit().isPedal() ? "One particular pedal" : proc.edit().isRack() ? "One particular compressor" : "One particular amp", 24, 46, 300, 26, juce::Justification::centredLeft);
    const auto& u = proc.edit().schematic().unit; juce::String t = ! u.set() ? "No two are the same: parts are only made to within 5 to 20 percent, and they change with age. Roll a unit to hear one, or turn the knobs." : "Every part has a fixed value for this unit number, so you can always come back to it. It's saved with the circuit.";
    if (overall.esr >= 0) t = "Played side by side, this unit differs from the drawing by " + pctText (overall.esr) + ", and is " + (std::abs (overall.levelDb) < 0.1 ? juce::String ("as loud") : juce::String (std::abs (overall.levelDb), 1) + " dB " + (overall.levelDb > 0 ? "louder" : "quieter")) + ".\n\n" + t;
    g.setColour (theme::chalkDim); g.setFont (theme::font (14.5f)); g.drawFittedText (t, text, juce::Justification::topLeft, 12);
    g.setColour (theme::paper); g.fillRect (card); auto h = card.reduced (16, 12); g.setColour (theme::ink); g.setFont (theme::font (16, 600)); g.drawText (rows.empty() ? "Every part is exactly as drawn" : "Parts in this unit", h.removeFromTop (24), juce::Justification::centredLeft);
    if (rows.empty()) return; auto c = h.removeFromTop (24); g.setFont (theme::font (13, 500)); g.setColour (theme::inkSoft); const int x = c.getX(), w = vp.getMaximumVisibleWidth(); g.drawText ("Part", x, c.getY(), 90, 24, juce::Justification::centredLeft); g.drawText ("Drawn", x + 210, c.getY(), 70, 24, juce::Justification::centredRight); g.drawText ("This unit", x + 288, c.getY(), 100, 24, juce::Justification::centredRight); g.drawText ("Change", x + 392, c.getY(), 62, 24, juce::Justification::centredRight); g.drawText ("Effect on the sound", x + w - 172, c.getY(), 168, 24, juce::Justification::centredRight);
    g.setColour (theme::ink.withAlpha (0.4f)); g.drawHorizontalLine (c.getBottom() - 1, (float) x, (float) (x + w));
}
void WearPage::List::paint (juce::Graphics& g)
{
    double top = 1e-9; for (auto& r : o.rows) top = std::max (top, r.esr); const auto clip = g.getClipBounds(); const int w = getWidth();
    for (int i = clip.getY() / 24; i < (int) o.rows.size() && i * 24 < clip.getBottom(); ++i)
    {
        auto& r = o.rows[(size_t) i]; const int y = i * 24; if (i & 1) { g.setColour (theme::grid.withAlpha (0.45f)); g.fillRect (0, y, w, 24); }
        g.setColour (theme::ink); g.setFont (theme::font (14.5f, 600)); g.drawText (juce::String (r.c.part), 4, y, 86, 24, juce::Justification::centredLeft, true); g.setFont (theme::font (14)); g.setColour (theme::inkSoft); g.drawText (juce::String (r.c.what), 92, y, 124, 24, juce::Justification::centredLeft, true);
        g.setFont (theme::mono (12.5f)); g.setColour (theme::ink); g.drawText (juce::String (r.c.drawn), 210, y, 70, 24, juce::Justification::centredRight, true); g.setColour (theme::pencil); g.drawText (juce::String (r.c.actual), 284, y, 104, 24, juce::Justification::centredRight, true); g.setColour (theme::ink); g.drawText ((r.c.percent >= 0 ? "+" : "") + juce::String (r.c.percent, 1) + "%", 392, y, 62, 24, juce::Justification::centredRight);
        const int ex = w - 172; g.setFont (theme::font (13)); g.setColour (theme::inkSoft); if (ex > 480) g.drawText (juce::String (r.c.note), 466, y, ex - 474, 24, juce::Justification::centredLeft, true);
        if (r.esr >= 0) { g.setColour (theme::blue); g.fillRoundedRectangle ((float) ex, (float) y + 8, juce::jmax (1.5f, 92.0f * (float) std::sqrt (r.esr / top)), 8, 2); g.setColour (theme::ink); g.setFont (theme::mono (12.5f)); g.drawText (pctText (r.esr), ex + 96, y, 72, 24, juce::Justification::centredRight); }
        else { g.setColour (theme::inkSoft); g.drawText ("-", ex + 96, y, 72, 24, juce::Justification::centredRight); }
    }
}
void WearPage::List::mouseUp (const juce::MouseEvent& e) { const int i = e.y / 24; if (i >= 0 && i < (int) o.rows.size() && ! e.mouseWasDraggedSinceMouseDown() && o.onShowPart) o.onShowPart (juce::String (o.rows[(size_t) i].c.part)); }
