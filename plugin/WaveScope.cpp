#include "WaveScope.h"
#include "../core/Units.h"

static const juce::Colour screen { 0xff14211c }, gridLine { 0xff274036 }, inColour { 0xfff0c25a }, outColour { 0xff9fe8b5 };
static const double timeSteps[] = { 0, 0.0001, 0.0002, 0.0005, 0.001, 0.002, 0.005, 0.01, 0.02 };   // seconds per division, 0 = follow the signal

WaveScope::WaveScope (SolderProcessor& p) : proc (p)
{
    for (int i = 0; i < juce::numElementsInArray (timeSteps); ++i) time.addItem (i == 0 ? juce::String ("Auto time") : juce::String (timeSteps[i] * 1000) + " ms/div", i + 1);
    time.setSelectedId (1, juce::dontSendNotification); time.setTitle ("Time per division");
    source.addItemList ({ "Amp output (volts)", "After cabinet (what you hear)", "Amp input, after pedals (volts)" }, 1); source.setSelectedId (1, juce::dontSendNotification); source.setTitle ("Output trace"); source.setTooltip ("Amp output is the voltage at the circuit's output probe, usually the speaker terminals.");
    overlay.setTooltip ("Draw both waves on one screen, each scaled to fit"); hold.setTooltip ("Freeze the picture");
    time.onChange = source.onChange = overlay.onClick = [this] { capture(); repaint(); };
    for (auto* c : std::initializer_list<juce::Component*> { &time, &source, &overlay, &hold }) addAndMakeVisible (c);
    startTimerHz (30);
}
void WaveScope::resized() { auto r = getLocalBounds().reduced (10, 4).removeFromTop (24); hold.setBounds (r.removeFromRight (74)); overlay.setBounds (r.removeFromRight (90)); r.removeFromRight (6); source.setBounds (r.removeFromRight (230)); r.removeFromRight (6); time.setBounds (r.removeFromRight (110)); }
void WaveScope::timerCallback() { if (isShowing() && ! hold.getToggleState()) { capture(); repaint(); } }

float WaveScope::at (const Trace& t, double x) const
{
    const int n = (int) t.d.size(), i = (int) std::floor (x); if (i < 1 || i + 2 >= n) return t.d.empty() ? 0.0f : t.d[(size_t) juce::jlimit (0, n - 1, i)];
    const float f = (float) (x - i), a = t.d[(size_t) i - 1], b = t.d[(size_t) i], c = t.d[(size_t) i + 1], d = t.d[(size_t) i + 2];
    return b + 0.5f * f * (c - a + f * (2 * a - 5 * b + 4 * c - d + f * (3 * (b - c) + d - a)));      // Catmull-Rom
}

void WaveScope::capture()
{
    auto& s = proc.waves; const int N = WaveTap::size, w = s.write.load (std::memory_order_acquire); const double sr = proc.getSampleRate();
    if (sr <= 0) return;
    if (w == lastWrite) { if (++stale == 8) { in = {}; out = {}; } return; }      // audio has stopped
    lastWrite = w; stale = 0;
    auto r = proc.amp().engine.current(); const int pick = source.getSelectedId(); int lat = 0; for (int i = 0; i < SolderProcessor::numPedals; ++i) lat += proc.pedal (i).latency(); if (pick != 3) lat += proc.amp().latency(); const float volts = r && pick == 1 ? r->outputVolts() : 1.0f; const size_t ch = pick == 2 ? 2 : pick == 3 ? 3 : 1;
    const int count = N - 2048;                                                    // leave room for what is being written meanwhile
    in.d.resize ((size_t) (count - lat)); out.d.resize (in.d.size());
    for (int i = 0; i < count - lat; ++i)                                          // the output is moved back by the oversampling delay, so the waves line up
    {
        const int base = w - count + i + 2 * N;
        in.d[(size_t) i] = s.data[0][(size_t) (base % N)].load (std::memory_order_relaxed);
        out.d[(size_t) i] = s.data[ch][(size_t) ((base + lat) % N)].load (std::memory_order_relaxed) * volts;
    }
    const int n = (int) in.d.size();
    auto measure = [&] (Trace& t, int from)
    {
        double m = 0, q = 0; t.lo = 1e9f; t.hi = -1e9f; for (int i = from; i < n; ++i) { const float v = t.d[(size_t) i]; m += v; q += (double) v * v; t.lo = juce::jmin (t.lo, v); t.hi = juce::jmax (t.hi, v); }
        const double k = juce::jmax (1, n - from); t.mean = (float) (m / k); t.rms = (float) std::sqrt (q / k);
    };
    measure (in, n / 2);
    // Trigger on the input rising through its middle, with some hysteresis, and count periods for the frequency.
    const float mid = 0.5f * (in.lo + in.hi), band = 0.15f * (in.hi - in.lo); std::vector<double> edges; bool armed = false;
    if (in.hi - in.lo > 1e-5f) for (int i = 1; i < n; ++i)
    {
        const float a = in.d[(size_t) i - 1] - mid, b = in.d[(size_t) i] - mid; if (a < -band) armed = true;
        if (armed && b >= 0) { int k = i; while (k > 1 && in.d[(size_t) k - 1] - mid >= 0) --k; const float p = in.d[(size_t) k - 1] - mid, q = in.d[(size_t) k] - mid; edges.push_back (k - 1 + (q > p ? -p / (q - p) : 0)); armed = false; }
    }
    freq = 0;
    if (edges.size() >= 3)
    {
        const double per = (edges.back() - edges.front()) / (double) (edges.size() - 1); double dev = 0; for (size_t i = 1; i < edges.size(); ++i) dev = juce::jmax (dev, std::abs (edges[i] - edges[i-1] - per));
        if (dev < juce::jmax (1.0, per * 0.02)) freq = sr / per;                   // only a steady tone gets a frequency readout
    }
    const int sel = time.getSelectedId() - 1; perDiv = timeSteps[juce::jlimit (0, juce::numElementsInArray (timeSteps) - 1, sel)];
    if (perDiv <= 0) { perDiv = 0.002; if (freq > 0) { const double want = 3.0 / freq / 10; perDiv = timeSteps[1]; for (int i = 1; i < juce::numElementsInArray (timeSteps); ++i) if (timeSteps[i] <= want * 1.3) perDiv = timeSteps[i]; } }
    const double len = juce::jmin ((double) n - 4, perDiv * 10 * sr); start = n - len - 2;
    for (auto e = edges.rbegin(); e != edges.rend(); ++e) if (*e + len < n - 2) { start = *e; break; }
    const int from = juce::jmax (0, juce::jmin ((int) start, n - (int) (freq > 0 ? sr / freq * juce::jmax (1.0, std::floor (n / 2 * freq / sr)) : n / 2)));
    measure (in, from); measure (out, from);
    for (auto* t : { &in, &out })
    {
        const float need = juce::jmax (1e-4f, juce::jmax (std::abs (t->lo), std::abs (t->hi))); auto nice = [] (float x) { const float e = std::pow (10.0f, std::floor (std::log10 (x))); const float m = x / e; return (m <= 1.001f ? 1 : m <= 2 ? 2 : m <= 5 ? 5 : 10) * e; };
        if (need > t->span || need < t->span * 0.35f) t->span = nice (need * 1.02f);   // screen is +/- span; holds still for small changes
    }
}

void WaveScope::grid (juce::Graphics& g, juce::Rectangle<float> p)
{
    g.setColour (gridLine); for (int i = 0; i <= 10; ++i) g.drawVerticalLine (juce::roundToInt (p.getX() + p.getWidth() * (float) i / 10), p.getY(), p.getBottom());
    for (int i = 0; i <= 4; ++i) g.drawHorizontalLine (juce::roundToInt (p.getY() + p.getHeight() * (float) i / 4), p.getX(), p.getRight());
    g.setColour (gridLine.brighter (0.5f)); g.drawHorizontalLine (juce::roundToInt (p.getCentreY()), p.getX(), p.getRight());
}
void WaveScope::drawTrace (juce::Graphics& g, juce::Rectangle<float> p, const Trace& t, juce::Colour c)
{
    if (t.d.empty() || t.span <= 0) return;
    const double len = perDiv * 10 * proc.getSampleRate(), step = len / p.getWidth(); auto Y = [&] (float v) { return p.getCentreY() - juce::jlimit (-1.0f, 1.0f, v / t.span) * p.getHeight() / 2; };
    juce::Path path; bool first = true; const int W = (int) p.getWidth();
    for (int x = 0; x <= W; ++x)
    {
        const double pos = start + x * step; const float px = p.getX() + (float) x;
        auto add = [&] (float v) { if (first) path.startNewSubPath (px, Y (v)); else path.lineTo (px, Y (v)); first = false; };
        if (step <= 2.5) add (at (t, pos));
        else { float lo = 1e9f, hi = -1e9f, a = 0, b = 0; for (int i = (int) pos; i < (int) (pos + step) + 1 && i < (int) t.d.size(); ++i) { const float v = t.d[(size_t) i]; if (v < lo) { lo = v; a = (float) i; } if (v > hi) { hi = v; b = (float) i; } } if (hi >= lo) { add (a < b ? lo : hi); add (a < b ? hi : lo); } }   // several samples per pixel: keep the peaks
    }
    g.setColour (c); g.strokePath (path, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved));
}
void WaveScope::paint (juce::Graphics& g)
{
    g.fillAll (theme::enamelLo); g.setColour (theme::line); g.drawHorizontalLine (0, 0, (float) getWidth());
    auto r = getLocalBounds().reduced (10, 4); auto head = r.removeFromTop (24); r.removeFromTop (4);
    g.setColour (theme::chalk); g.setFont (theme::font (15, 600)); g.drawText ("Scope", head.removeFromLeft (50), juce::Justification::centredLeft);
    g.setFont (theme::mono (12.5f)); g.setColour (theme::chalkDim); g.drawText (juce::String (juce::roundToInt (perDiv * 1e6) / 1000.0) + " ms/div" + (freq > 0 ? "   " + (freq < 1000 ? juce::String (freq, 1) + " Hz" : juce::String (freq / 1000, 2) + " kHz") : juce::String()), head.withTrimmedRight (500), juce::Justification::centredLeft, true);
    const bool cab = source.getSelectedId() == 2; auto unit = [&] (float v, bool db) { return db ? juce::String (juce::Decibels::gainToDecibels (v), 1) + " dBFS" : juce::String (solder::formatValue (v, 3)) + "V"; };
    auto text = [&] (juce::Graphics& gg, juce::Rectangle<float> a, const juce::String& name, const Trace& t, juce::Colour c, bool db, juce::Justification j) { gg.setColour (c); gg.setFont (theme::font (13.5f, 500)); gg.drawText (t.d.empty() ? name : name + "   " + (db ? "peak " + unit (juce::jmax (std::abs (t.lo), std::abs (t.hi)), true) : unit (t.hi - t.lo, false) + " p-p") + "   " + unit (t.rms, db) + " rms   " + (db ? juce::String (t.span / 2, 2) : unit (t.span / 2, false)) + "/div", a, j, true); };
    const juce::String oName = cab ? "Output after cabinet" : source.getSelectedId() == 3 ? "Amp input" : "Amp output";
    auto area = r.toFloat(); g.setColour (screen);
    if (overlay.getToggleState())
    {
        g.fillRect (area); auto cap = area.reduced (8, 2).removeFromTop (18); auto p = area.reduced (8, 6).withTrimmedTop (16); grid (g, p); drawTrace (g, p, out, outColour); drawTrace (g, p, in, inColour);
        text (g, cap, "Input", in, inColour, false, juce::Justification::centredLeft); text (g, cap, oName, out, outColour, cab, juce::Justification::centredRight);
    }
    else
    {
        auto a = area.removeFromLeft (area.getWidth() / 2 - 4); area.removeFromLeft (8);
        for (int k = 0; k < 2; ++k) { auto b = k ? area : a; g.setColour (screen); g.fillRect (b); auto cap = b.reduced (8, 2).removeFromTop (18); auto p = b.reduced (8, 6).withTrimmedTop (16); grid (g, p); drawTrace (g, p, k ? out : in, k ? outColour : inColour); text (g, cap, k ? oName : juce::String ("Input"), k ? out : in, k ? outColour : inColour, k && cab, juce::Justification::centredLeft); }
    }
    if (in.d.empty()) { g.setColour (theme::chalkDim); g.setFont (theme::font (14)); g.drawText ("No audio is running.", r, juce::Justification::centred); }
}
