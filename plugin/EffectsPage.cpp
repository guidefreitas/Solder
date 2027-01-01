#include "EffectsPage.h"
using namespace solder;

static juce::String timeText (double s) { return s < 1 ? juce::String (juce::roundToInt (s * 1000)) + " ms" : juce::String (s, 2) + " s"; }
static void drawSheet (juce::Graphics& g, juce::Component& c, juce::Rectangle<float> r, double seconds, const juce::String& title, const juce::String& fact)
{
    g.fillAll (theme::paper); g.setFont (theme::mono (12)); static const double steps[] = { 0.05, 0.1, 0.2, 0.5, 1, 2, 5 }; double step = 5; for (double s : steps) if (r.getWidth() * s / seconds > 54) { step = s; break; }
    for (int i = 0; i * step <= seconds + 1e-6; ++i) { const double t = i * step; const float x = r.getX() + r.getWidth() * (float) (t / seconds); g.setColour (theme::grid); g.drawVerticalLine (juce::roundToInt (x), r.getY(), r.getBottom()); g.setColour (theme::inkSoft); g.drawText (seconds < 1 ? juce::String (juce::roundToInt (t * 1000)) + (i == 0 ? "" : " ms") : juce::String (t, step < 1 && i > 0 ? 1 : 0) + (i == 0 ? "" : " s"), juce::Rectangle<float> (58, 16).withCentre ({ x, r.getBottom() + 11 }), juce::Justification::centred); }
    auto head = c.getLocalBounds().reduced (10, 6).removeFromTop (18); g.setColour (theme::ink); g.setFont (theme::font (15, 600)); g.drawText (title, head, juce::Justification::centredLeft); g.setColour (theme::inkSoft); g.setFont (theme::mono (12)); g.drawText (fact, head, juce::Justification::centredRight);
}

// ------------------------------------------------------------------------------------------- Repeats
juce::Rectangle<float> DelayView::plot() const { return getLocalBounds().toFloat().reduced (26, 0).withTrimmedTop (30).withTrimmedBottom (24); }
float DelayView::span() const { if (dragging) return scale; const double t = proc.delaySettings().seconds * 5.5; for (float s : { 0.5f, 1.0f, 2.0f, 4.0f, 8.0f, 16.0f }) if (t <= s) return s; return 24; }
void DelayView::mouseDown (const juce::MouseEvent& e) { if (proc.get ("delaySync") > 0.5f) return; scale = span(); from = (float) proc.delaySettings().seconds; dragging = true; proc.params.getParameter ("delayTime")->beginChangeGesture(); mouseDrag (e); }
void DelayView::mouseDrag (const juce::MouseEvent& e) { if (! dragging) return; auto* p = proc.params.getParameter ("delayTime"); p->setValueNotifyingHost (p->convertTo0to1 (juce::jlimit (20.0f, 2000.0f, 1000 * (from + (float) e.getDistanceFromDragStartX() / plot().getWidth() * scale)))); repaint(); }
void DelayView::mouseUp (const juce::MouseEvent&) { if (! dragging) return; dragging = false; proc.params.getParameter ("delayTime")->endChangeGesture(); repaint(); }
void DelayView::paint (juce::Graphics& g)
{
    const auto s = proc.delaySettings(); const auto r = plot(); const double all = span(); drawSheet (g, *this, r, all, "Repeats", timeText (s.seconds) + (proc.get ("delaySync") > 0.5f ? " at " + juce::String (proc.tempo(), 1) + " BPM" : juce::String()));
    const float mid = r.getCentreY(), half = r.getHeight() / 2 - 4, a = s.on ? 1.0f : 0.35f; g.setColour (theme::inkSoft); g.drawHorizontalLine (juce::roundToInt (mid), r.getX(), r.getRight()); g.setFont (theme::font (14, 500)); g.drawText ("L", juce::Rectangle<float> (4, mid - half, 18, half), juce::Justification::centred); g.drawText ("R", juce::Rectangle<float> (4, mid, 18, half), juce::Justification::centred);
    auto bar = [&] (double t, float l, float rr, juce::Colour c) { const float x = r.getX() + r.getWidth() * (float) (t / all); g.setColour (c.withAlpha (a)); g.fillRect (x - 3, mid - half * l, 6.0f, half * l); g.fillRect (x - 3, mid, 6.0f, half * rr); };
    const float dry = (float) MixLaw::dry (s.mix); bar (0, dry, dry, theme::ink); float v = (float) MixLaw::wet (s.mix); for (int k = 1; k * s.seconds <= all && v > 0.004f && k < 400; ++k) { bar (k * s.seconds, s.ping && k % 2 == 0 ? 0 : v, s.ping && k % 2 == 1 ? 0 : v, theme::blue); v *= (float) s.feedback; }
    if (hasKeyboardFocus (true)) { g.setColour (theme::amber); g.drawRect (getLocalBounds(), 2); }
}

// ------------------------------------------------------------------------------------------- Decay
void ReverbView::paint (juce::Graphics& g)
{
    const auto s = proc.reverbSettings(); const bool ir = s.type == ReverbSettings::impulse; const double length = ir ? proc.reverb.impulseSeconds() : s.decay; double all = 1; for (double t : { 1.0, 2.0, 3.0, 5.0, 8.0, 14.0 }) { all = t; if (s.pre + length <= t) break; }
    const auto r = getLocalBounds().toFloat().withTrimmedLeft (38).withTrimmedRight (20).withTrimmedTop (30).withTrimmedBottom (24); drawSheet (g, *this, r, all, "Decay, dB", ir ? (shape.empty() ? juce::String ("No file loaded") : timeText (length) + (proc.reverb.impulseChannels() == 4 ? ", true stereo" : proc.reverb.impulseChannels() == 2 ? ", stereo" : ", mono")) : timeText (s.decay) + " to -60 dB");
    auto y = [&] (double db) { return r.getY() + r.getHeight() * (float) juce::jlimit (0.0, 1.0, db / -60); }; auto x = [&] (double t) { return r.getX() + r.getWidth() * (float) (t / all); }; const float a = s.on ? 1.0f : 0.35f;
    g.setFont (theme::mono (12)); for (int d = 0; d >= -60; d -= 20) { g.setColour (theme::grid); g.drawHorizontalLine (juce::roundToInt (y (d)), r.getX(), r.getRight()); g.setColour (theme::inkSoft); g.drawText (juce::String (d), juce::Rectangle<float> (0, y (d) - 8, 33, 16), juce::Justification::centredRight); }
    g.saveState(); g.reduceClipRegion (r.expanded (1).toNearestInt());
    if (ir && shape.empty()) { g.setColour (theme::inkSoft); g.setFont (theme::font (15)); g.drawFittedText ("Drop a WAV, AIFF or FLAC file here, or choose Load file.", r.reduced (10).toNearestInt(), juce::Justification::centred, 3); }
    else if (ir) { juce::Path p; p.startNewSubPath (x (s.pre), r.getBottom()); for (size_t i = 0; i < shape.size(); ++i) p.lineTo (x (s.pre + length * (double) i / (double) shape.size()), y (shape[i])); p.lineTo (x (s.pre + length), r.getBottom()); p.closeSubPath(); g.setColour (theme::blue.withAlpha (0.3f * a)); g.fillPath (p); g.setColour (theme::blue.withAlpha (a)); g.strokePath (p, juce::PathStrokeType (1.4f)); }
    else
    {
        auto fall = [&] (double t60, juce::Colour c, bool fill) { juce::Path p; p.startNewSubPath (x (s.pre), r.getBottom()); p.lineTo (x (s.pre), r.getY()); p.lineTo (x (s.pre + t60), r.getBottom()); if (fill) { auto q = p; q.closeSubPath(); g.setColour (c.withAlpha (0.18f * a)); g.fillPath (q); } g.setColour (c.withAlpha (a)); g.strokePath (p, juce::PathStrokeType (2)); };
        fall (s.decay, theme::blue, true); fall (s.highDecay(), theme::pencil, false); g.setFont (theme::font (14, 500)); auto k = r.reduced (8, 6).removeFromTop (18); auto key = [&] (const juce::String& t, juce::Colour c, float w) { auto q = k.removeFromRight (w); g.setColour (c); g.fillRect (q.removeFromLeft (14).withSizeKeepingCentre (14, 3)); q.removeFromLeft (6); g.drawText (t, q, juce::Justification::centredLeft); }; key ("Highs", theme::pencil, 58); key ("Mids", theme::blue, 56);
    }
    g.restoreState();
}

// ------------------------------------------------------------------------------------------- Parts of a unit
KnobSetting::KnobSetting (SolderProcessor& p, const juce::String& id, const juce::String& n, const juce::String& unit, const juce::String& tip) : name (n)
{
    knob.setTextValueSuffix (unit.isEmpty() ? juce::String() : " " + unit); knob.setTitle (n); knob.setTooltip (tip); knob.setWantsKeyboardFocus (true); addAndMakeVisible (knob); setInterceptsMouseClicks (false, true);        // around the knob, the faceplate can be dragged
    link = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.params, id, knob); if (auto* q = p.params.getParameter (id)) knob.setDoubleClickReturnValue (true, q->convertFrom0to1 (q->getDefaultValue()));
}
void KnobSetting::resized() { auto r = getLocalBounds().withTrimmedTop (17); knob.setTextBoxStyle (juce::Slider::TextBoxBelow, false, r.getWidth(), 17); knob.setBounds (r.withSizeKeepingCentre (r.getWidth(), juce::jmin (r.getHeight(), r.getWidth() + 17, 110))); }
void KnobSetting::paint (juce::Graphics& g) { g.setColour (theme::chalk.withAlpha (0.85f)); g.setFont (theme::font (14, 500)); g.drawFittedText (name, 0, knob.getY() - 17, getWidth(), 17, juce::Justification::centred, 1, 0.8f); }

void RackUnit::Lamp::paintButton (juce::Graphics& g, bool over, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (2); const bool on = getToggleState(); if (on) { g.setColour (theme::amber.withAlpha (0.22f)); g.fillRoundedRectangle (r.expanded (2), 5); }
    g.setGradientFill ({ on ? juce::Colour (0xffffd27a) : juce::Colour (0xff4a3a22), r.getCentreX(), r.getY(), on ? theme::amber : juce::Colour (0xff2e2518), r.getCentreX(), r.getBottom(), false }); g.fillRoundedRectangle (down ? r.reduced (1) : r, 3);
    g.setColour (hasKeyboardFocus (true) ? theme::blue.brighter (0.6f) : over ? theme::chalk : juce::Colour (0xff101214)); g.drawRoundedRectangle (r, 3, hasKeyboardFocus (true) ? 2.0f : 1.2f); g.setColour (on ? theme::enamelLo : theme::chalkDim); g.setFont (theme::font (14, 600)); g.drawText ("IN", r, juce::Justification::centred);
}
void RackUnit::Cross::paintButton (juce::Graphics& g, bool over, bool) { auto r = getLocalBounds().toFloat().withSizeKeepingCentre (10, 10); g.setColour (over || hasKeyboardFocus (true) ? theme::chalk : theme::chalkDim); g.drawLine ({ r.getTopLeft(), r.getBottomRight() }, 1.8f); g.drawLine ({ r.getBottomLeft(), r.getTopRight() }, 1.8f); if (hasKeyboardFocus (true)) { g.setColour (theme::amber); g.drawRect (getLocalBounds()); } }

static void screw (juce::Graphics& g, juce::Point<float> c, float turn)
{
    auto r = juce::Rectangle<float> (12, 12).withCentre (c); g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillEllipse (r.expanded (1.5f).translated (0, 0.7f)); g.setGradientFill ({ juce::Colour (0xffc3c7c8), r.getX(), r.getY(), juce::Colour (0xff666c70), r.getRight(), r.getBottom(), false }); g.fillEllipse (r);
    g.setColour (juce::Colour (0xff2b2f32)); for (int k = 0; k < 2; ++k) { const float a = turn + (float) k * juce::MathConstants<float>::halfPi; const juce::Point<float> d (std::cos (a) * 4, std::sin (a) * 4); g.drawLine ({ c - d, c + d }, 1.5f); }
}
RackUnit::RackUnit (SolderProcessor& p, int fx, const juce::String& n, juce::Colour c) : effect (fx), name (n), proc (p), colour (c), inA (p.params, SolderProcessor::effectNames[fx], in)
{
    setTitle (n); in.setTitle (n + " in"); remove.setTitle ("Remove the " + n.toLowerCase()); up.setTitle ("Move the " + n.toLowerCase() + " up"); down.setTitle ("Move the " + n.toLowerCase() + " down"); up.setTooltip ("Move up: earlier in the chain"); down.setTooltip ("Move down: later in the chain"); remove.setTooltip ("Take it out of the rack");
    up.onClick = [this] { if (onMove) onMove (effect, -1); }; down.onClick = [this] { if (onMove) onMove (effect, 1); }; remove.onClick = [this] { if (onRemove) onRemove (effect); }; for (auto* b : std::initializer_list<juce::Component*> { &in, &up, &down, &remove }) addAndMakeVisible (b); setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}
void RackUnit::resized()
{
    auto r = getLocalBounds(); auto a = r.removeFromLeft (ear), b = r.removeFromRight (ear).withSizeKeepingCentre (26, 78); in.setBounds (a.withSizeKeepingCentre (34, 30)); up.setBounds (b.removeFromTop (26).reduced (7, 7)); down.setBounds (b.removeFromTop (26).reduced (7, 7)); remove.setBounds (b.reduced (3)); layout (r.reduced (10, 8));
}
void RackUnit::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat(); g.setGradientFill ({ colour.brighter (0.13f), 0, 0, colour.darker (0.2f), 0, r.getBottom(), false }); g.fillRoundedRectangle (r, 2);
    g.setColour (juce::Colours::white.withAlpha (0.018f)); juce::Random grain (effect + 5); for (int y = 1; y < getHeight(); y += 2) if (grain.nextBool()) g.drawHorizontalLine (y, 1, r.getRight() - 1);          // brushed metal
    g.setColour (juce::Colours::white.withAlpha (0.16f)); g.drawHorizontalLine (0, 1, r.getRight() - 1); g.setColour (juce::Colours::black.withAlpha (0.55f)); g.drawHorizontalLine (getHeight() - 1, 1, r.getRight() - 1);
    g.setColour (juce::Colours::black.withAlpha (0.35f)); for (float x : { (float) ear, r.getRight() - ear }) g.drawVerticalLine (juce::roundToInt (x), 6, r.getBottom() - 6);
    for (float x : { 15.0f, r.getRight() - 15 }) for (float y : { 17.0f, r.getBottom() - 17 }) screw (g, { x, y }, x * 0.7f + y); face (g);
}
void RackUnit::paintOverChildren (juce::Graphics& g) { if (lifted) { g.setColour (theme::amber); g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1), 2, 2); } }

// ------------------------------------------------------------------------------------------- Compressor
/** The needle rests at 0 and falls to the left by as much as the compressor turns the sound down. */
class ReductionMeter : public juce::Component, public juce::SettableTooltipClient
{
public:
    ReductionMeter() { setTitle ("Gain reduction"); setTooltip ("How many dB it is turning the sound down"); }
    void show (float db, bool lamp) { shown += (db - shown) * 0.35f; if (std::abs (shown - drawn) > 0.03f || lamp != lit) { drawn = shown; lit = lamp; repaint(); } }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (1); g.setColour (juce::Colour (0xff0b0c0d)); g.fillRoundedRectangle (r, 4); r = r.reduced (5); g.setGradientFill ({ lit ? juce::Colour (0xfffbeec2) : juce::Colour (0xff8d8874), r.getCentreX(), r.getBottom(), lit ? juce::Colour (0xffe9d392) : juce::Colour (0xff6f6b5b), r.getCentreX(), r.getY(), false }); g.fillRect (r);
        g.saveState(); g.reduceClipRegion (r.toNearestInt()); const float R = juce::jmin (r.getWidth() * 0.56f, r.getHeight() * 0.95f); const juce::Point<float> c (r.getCentreX(), r.getY() + R + r.getHeight() * 0.2f); auto at = [&] (float a, float q) { return juce::Point<float> (c.x + std::sin (a) * q, c.y - std::cos (a) * q); };
        auto angle = [] (float db) { return -0.82f + 1.64f * juce::jlimit (0.0f, 1.06f, std::pow (10.0f, db / 20) * 0.7079f); };         // a VU meter moves with the voltage; +3 is the end of its scale
        juce::Path a; a.addCentredArc (c.x, c.y, R, R, 0, angle (-40), angle (0), true); g.setColour (theme::ink); g.strokePath (a, juce::PathStrokeType (1.4f)); juce::Path b; b.addCentredArc (c.x, c.y, R, R, 0, angle (0), angle (3), true); g.setColour (theme::pencil); g.strokePath (b, juce::PathStrokeType (3)); g.setFont (theme::font (juce::jlimit (10.0f, 13.0f, r.getHeight() * 0.13f), 500));
        for (int d : { -20, -10, -7, -5, -3, -2, -1, 0, 1, 2, 3 }) { const float q = angle ((float) d); g.setColour (d > 0 ? theme::pencil : theme::ink); g.drawLine ({ at (q, R), at (q, R + 5) }, 1.2f); if (d != -2 && d != 1 && d != 2 && d != -1) g.drawText (juce::String (std::abs (d)), juce::Rectangle<float> (26, 14).withCentre (at (q, R + 13)), juce::Justification::centred); }
        g.setColour (theme::inkSoft); g.drawText ("GR dB", r.withTrimmedTop (r.getHeight() * 0.62f).withHeight (16), juce::Justification::centred); const float q = angle (-drawn); g.setColour (theme::ink); g.drawLine ({ at (q, R * 0.2f), at (q, R + 3) }, 1.6f); g.restoreState();
    }
private:
    float shown = 0, drawn = 0; bool lit = false;
};

/** A unit that is a circuit: its knobs and buttons are the ones in its drawing. */
class CircuitUnit : public RackUnit
{
public:
    CircuitUnit (SolderProcessor& p, EffectsPage& e, int fx, juce::uint32 colour) : RackUnit (p, fx, SolderProcessor::effectTitles[fx], juce::Colour (colour)), page (e)
    {
        circuit.onClick = [this] { if (page.onEdit) page.onEdit (effect); }; circuit.setTooltip ("See and change its schematic"); more.onClick = [this] { if (page.onMenu) page.onMenu (effect, &more); }; more.setTooltip ("Open, save, or choose another circuit"); more.setTitle (name + " menu"); all.setTooltip ("Press all four at once: it pumps, distorts and gets out of the way"); all.onClick = [this] { for (auto* c : ratios()) c->ta->setValueAsCompleteGesture (1); follow(); }; for (auto* c : std::initializer_list<juce::Component*> { &circuit, &more, &all, &meter }) addAndMakeVisible (c);
        if (effect == SolderProcessor::tapeFx) { const char* const names[][2] = { { "EP-3", "Maestro Echoplex EP-3: one head that slides along the tape" }, { "Echorec", "Binson Echorec T7E: a magnetic drum with four heads" }, { "RE-201", "Roland Space Echo: three heads, tone knobs and a spring reverb" } }; for (size_t i = 0; i < SolderProcessor::factoryUnits (effect).size() && i < 3; ++i) { auto b = std::make_unique<juce::TextButton> (names[i][0]); b->setTooltip (names[i][1]); b->setTitle (SolderProcessor::factoryUnits (effect)[i].name); b->onClick = [this, i] { if (page.onChoose && proc.gear (effect).title() != SolderProcessor::factoryUnits (effect)[i].name) page.onChoose (effect, (int) i); }; addAndMakeVisible (*b); machines.push_back (std::move (b)); } }
        refresh();
    }
    void refresh() override
    {
        struct E { double order; juce::String part, label; bool sw; int steps; juce::String names; }; std::vector<E> e; juce::String sig; auto& s = proc.gear (effect); for (size_t i = 0; i < machines.size(); ++i) machines[i]->setToggleState (s.title() == SolderProcessor::factoryUnits (effect)[i].name, juce::dontSendNotification); for (auto& q : s.schematic().parts) if (isPanelControl (q.type) && ! q.get ("knob").empty()) e.push_back ({ juce::String (q.get ("order")).getDoubleValue(), juce::String (q.name), juce::String::fromUTF8 (q.get ("knob").c_str()), q.type == PartType::Switch, q.type == PartType::Pot ? 0 : SwitchSetting (q).steps, juce::String::fromUTF8 (q.get ("names").c_str()) });
        std::stable_sort (e.begin(), e.end(), [] (auto& a, auto& b) { return a.order < b.order; }); dropGanged (e); reduces = ! s.schematic().control.empty(); sig << (int) reduces; if (e.size() > s.knobs.size()) e.resize (s.knobs.size()); for (auto& x : e) sig << x.label << (int) x.sw << x.steps << x.names << ";"; repaint(); if (sig == signature) return; signature = sig; controls.clear();
        const char* tips[][2] = { { "Input", "How hard the sound hits the compressor. Its threshold stays where it is, so more input is more compression. 12 o'clock is 24 on the real one." }, { "Output", "The loudness after it. 12 o'clock is 24 on the real one." }, { "Attack", "Faster clockwise, from about 330 to 20 millionths of a second" }, { "Release", "Faster clockwise, from about 1.3 s to 50 ms" },
            { "Peak Reduction", "How much it evens out the loudness" }, { "Emphasis", "Turned down, it listens mostly to the treble" }, { "Threshold", "Further up, quieter sounds are turned down too" }, { "DC Threshold", "Down: it starts early and gently. Up: it starts late and holds tightly." }, { "Time Constant", "How long it takes to let go. The last two get slower the longer it is loud." },
            { "Low Boost", "Together with Low Atten it lifts the lows and thins out what is just above them" }, { "Low Atten", "Takes the lows away, a little higher up than Low Boost adds them" }, { "High Boost", "Lifts the treble around High Freq, more widely with Bandwidth up" }, { "High Atten", "Takes the treble away from Atten Freq on" },
            { "Echo Delay", "Slides the record head along the tape. What is on the tape bends in pitch meanwhile." }, { "Echo Sustain", "How many repeats. Near the top they feed themselves." }, { "Intensity", "How many repeats. From about 6 they feed themselves." }, { "Swell", "How many repeats, in the modes Repeat and Swell" }, { "Repeat Rate", "The speed of the tape: faster clockwise" }, { "Motor", "The speed of the drum. The middle is the original's only one." }, { "Mode", "Which heads play, and how" }, { "Heads", "Which of the four playback heads are heard" } };
        for (size_t i = 0; i < e.size(); ++i)
        {
            Control c; c.name = e[i].label; c.positions = juce::StringArray::fromTokens (e[i].names, "|", ""); auto& prm = *s.knobs[i];
            if (e[i].sw && e[i].steps == 2)
            {
                const bool ratio = c.name.endsWith (":1"); c.button = std::make_unique<juce::TextButton> (ratio ? c.name.upToFirstOccurrenceOf (":", false, false) : c.name); auto* t = c.button.get(); t->setClickingTogglesState (false); t->setTitle (ratio ? "Ratio " + c.name : c.name); if (ratio) t->setTooltip ("Ratio " + c.name.replace (":", " to ") + ". Hold Shift to press or release it without the others.");
                c.ta = std::make_unique<juce::ParameterAttachment> (prm, [t] (float v) { t->setToggleState (v > 0.5f, juce::dontSendNotification); }); auto* a = c.ta.get(); t->onClick = [this, t, a, ratio] { if (ratio && ! juce::ModifierKeys::currentModifiers.isShiftDown()) for (auto* o : ratios()) o->ta->setValueAsCompleteGesture (o->button.get() == t ? 1.0f : 0.0f); else a->setValueAsCompleteGesture (t->getToggleState() ? 0.0f : 1.0f); follow(); }; a->sendInitialUpdate(); addAndMakeVisible (*t);
            }
            else
            {
                c.knob = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox); auto& k = *c.knob; k.getProperties().set ("panel", c.name != "Attack" && c.name != "Release"); k.setTitle (c.name); k.setPopupDisplayEnabled (true, true, &page); k.setWantsKeyboardFocus (true); for (auto& t : tips) if (c.name == t[0]) k.setTooltip (t[1]);
                if (e[i].steps > 2) { k.getProperties().set ("steps", e[i].steps); c.ta = attachRotary (prm, k, e[i].steps); if (c.positions.size() == e[i].steps) k.textFromValueFunction = [names = c.positions] (double v) { return names[juce::roundToInt (v) - 1]; }; else c.positions.clear(); } else { c.ka = std::make_unique<juce::SliderParameterAttachment> (prm, k); k.setDoubleClickReturnValue (true, 0.5); } addAndMakeVisible (k);
            }
            controls.push_back (std::move (c));
        }
        resized(); follow();
    }
    void follow() override
    {
        auto& s = proc.gear (effect); const auto now = s.engine.current(); const bool on = s.loaded() && s.isOn(); meter.show (on && now != nullptr ? now->reduction.load (std::memory_order_relaxed) : 0.0f, on); bool every = true; for (auto* c : ratios()) every &= c->button->getToggleState(); all.setToggleState (every, juce::dontSendNotification); juce::String at; for (auto& c : controls) if (c.knob && ! c.positions.isEmpty()) at << c.place() << "|"; if (at != places) { places = at; repaint(); }
    }
    void layout (juce::Rectangle<int> r) override
    {
        const auto q = ratios(); auto find = [this] (const char* n) -> juce::Slider* { for (auto& c : controls) if (c.knob && c.name == n) return c.knob.get(); return nullptr; }; juce::Slider* k[] = { find ("Input"), find ("Output"), find ("Attack"), find ("Release") }; classic = q.size() == 4 && controls.size() == 8 && k[0] && k[1] && k[2] && k[3]; all.setVisible (classic);
        auto side = r.removeFromRight (juce::jlimit (machines.empty() ? 112 : 170, 190, r.getWidth() / 5)); if (! machines.empty()) { auto row = side.removeFromTop (26).withTrimmedLeft (8); int i = 0; for (auto& b : machines) { b->setBounds (row.withTrimmedLeft (row.getWidth() * i / 3).withWidth (row.getWidth() / 3).reduced (1, 1)); ++i; } side.removeFromTop (4); } plate = side.removeFromTop (side.getHeight() - 32); side.removeFromTop (4); const int half = (side.getWidth() - 14) / 2; side.removeFromLeft (10); circuit.setBounds (side.removeFromLeft (juce::jmin (74, half + 14))); side.removeFromLeft (4); more.setBounds (side.removeFromLeft (30)); meter.setVisible (reduces); auto m = reduces ? r.removeFromRight (juce::jmin (230, r.getWidth() * 34 / 100)) : juce::Rectangle<int>(); meter.setBounds (m.withSizeKeepingCentre (m.getWidth(), juce::jmin (m.getHeight(), m.getWidth() * 66 / 100))); r.removeFromRight (12);
        if (classic)
        {
            auto col = r.removeFromRight (56); ratioName = col.removeFromTop (17); const int h = juce::jmin (26, col.getHeight() / 5); for (int i = 3; i >= 0; --i) q[(size_t) i]->button->setBounds (col.removeFromTop (h).reduced (0, 1)); all.setBounds (col.removeFromTop (h).reduced (0, 1)); r.removeFromRight (8);
            auto small = r.removeFromRight (juce::jlimit (62, 92, r.getWidth() / 4)); for (int i = 2; i < 4; ++i) { auto c = small.removeFromTop (i == 2 ? small.getHeight() / 2 : small.getHeight()); c.removeFromBottom (16); const int d = juce::jmin (c.getWidth(), c.getHeight()); k[i]->setBounds (c.withSizeKeepingCentre (d, d)); }
            for (int i = 0; i < 2; ++i) { auto c = r.removeFromLeft (i == 0 ? r.getWidth() / 2 : r.getWidth()); c.removeFromBottom (18); const int d = juce::jmin (c.getWidth(), c.getHeight()); k[i]->setBounds (c.withSizeKeepingCentre (d, d)); }
        }
        else for (size_t i = 0; i < controls.size(); ++i) { bool named = false; for (auto& q2 : controls) named = named || ! q2.positions.isEmpty(); auto c = r.withTrimmedLeft (r.getWidth() * (int) i / (int) controls.size()).withWidth (r.getWidth() / (int) controls.size()); c.removeFromBottom (named ? 34 : 18); const int d = juce::jmin (c.getWidth(), c.getHeight(), 100); if (controls[i].knob) controls[i].knob->setBounds (c.withSizeKeepingCentre (d, d)); else controls[i].button->setBounds (c.withSizeKeepingCentre (juce::jmin (54, c.getWidth() - 4), 26)); }
    }
    void face (juce::Graphics& g) override
    {
        g.setColour (theme::chalk); for (auto& c : controls) if (c.knob) { auto b = c.knob->getBounds(); const bool large = b.getWidth() > 90; g.setFont (theme::font (large ? 17.0f : 14.0f, 600)); g.drawText (c.name, juce::Rectangle<int> (110, 18).withCentre ({ b.getCentreX(), b.getBottom() + (large ? 6 : 5) }), juce::Justification::centred); if (! c.positions.isEmpty()) { g.setFont (theme::font (14)); g.setColour (theme::amber); g.drawText (c.place(), juce::Rectangle<int> (110, 17).withCentre ({ b.getCentreX(), b.getBottom() + 21 }), juce::Justification::centred); g.setColour (theme::chalk); } }
        if (classic) { g.setFont (theme::font (14, 600)); g.drawText ("Ratio", ratioName, juce::Justification::centredTop); } auto p = plate.withTrimmedLeft (10); g.setFont (theme::font (20, 600)); g.drawFittedText (proc.gear (effect).title() + (proc.gear (effect).modified ? " (edited)" : ""), p.removeFromTop (juce::jmin (46, p.getHeight() / 2)), juce::Justification::topLeft, 2, 0.8f); g.setColour (theme::chalkDim); g.setFont (theme::font (14)); g.drawFittedText (reduces ? name + ". Left and right are linked." : effect == SolderProcessor::compressorFx ? juce::String ("Studio unit, one for each side.") : name + ", one for each side.", p, juce::Justification::topLeft, 3, 0.9f);
    }
private:
    struct Control { std::unique_ptr<juce::Slider> knob; std::unique_ptr<juce::TextButton> button; std::unique_ptr<juce::SliderParameterAttachment> ka; std::unique_ptr<juce::ParameterAttachment> ta; juce::String name; juce::StringArray positions; juce::String place() const { return positions[juce::roundToInt (knob->getValue()) - 1]; } };       // positions: the names of a rotary switch's
    std::vector<Control*> ratios() { std::vector<Control*> v; for (auto& c : controls) if (c.button && c.name.endsWith (":1")) v.push_back (&c); return v; }
    EffectsPage& page; std::vector<Control> controls; std::vector<std::unique_ptr<juce::TextButton>> machines; juce::String signature, places; juce::TextButton circuit { "Circuit" }, more { "..." }, all { "All" }; ReductionMeter meter; juce::Rectangle<int> plate, ratioName; bool classic = false, reduces = true;        // reduces: it has a control voltage to show on the meter
};

// ------------------------------------------------------------------------------------------- Delay and reverb
static void inRow (juce::Rectangle<int> r, std::initializer_list<juce::Component*> list) { const int n = (int) list.size(); int i = 0; for (auto* c : list) { if (c != nullptr) c->setBounds (r.withTrimmedLeft (r.getWidth() * i / n).withWidth (r.getWidth() / n)); ++i; } }
static void use (juce::Component& c, bool yes) { c.setEnabled (yes); c.setAlpha (yes ? 1.0f : 0.4f); }
static void unitName (juce::Graphics& g, const juce::String& n, juce::Rectangle<int> r) { g.setColour (theme::chalk); g.setFont (theme::font (20, 600)); g.drawText (n, r, juce::Justification::centredLeft); }

class DelayUnit : public RackUnit
{
public:
    explicit DelayUnit (SolderProcessor& p) : RackUnit (p, SolderProcessor::delayFx, "Delay", juce::Colour (0xff2a3a47)), repeats (p), sA (p.params, "delaySync", sync), pA (p.params, "delayPing", ping),
        note (p, "delayNote", ""), time (p, "delayTime", "Time", "ms"), bpm (p, "delayBpm", "Tempo", "BPM", "Used when your music software gives no tempo"), feedback (p, "delayFeedback", "Feedback", "%", "How much of each repeat goes around again. At the top it goes on for a very long time, and a tape starts to howl."), mix (p, "delayMix", "Mix", "%", "Up to 50% the repeats come in under the full direct sound; above that the direct sound goes away"), wow (p, "delayWow", "Wow, flutter", "%", "How unevenly the tape runs"), low (p, "delayLow", "Low cut", "Hz", "Every repeat loses a little more below this"), high (p, "delayHigh", "High cut", "Hz", "Every repeat loses a little more above this")
    {
        for (auto* c : std::initializer_list<juce::Component*> { &repeats, &sync, &ping, &tapB, &note, &time, &bpm, &feedback, &mix, &wow, &low, &high }) addAndMakeVisible (c); note.labelWidth = 0; note.box.setTitle ("Note"); const char *dn[] = { "Digital", "Tape" }, *dt[] = { "Clean repeats", "Repeats that saturate, lose highs and waver, and bend in pitch while you change the time" };
        for (int i = 0; i < 2; ++i) { type[i].setButtonText (dn[i]); type[i].setTooltip (dt[i]); type[i].onClick = [this, i] { proc.set ("delayType", (float) i); follow(); }; addAndMakeVisible (type[i]); }
        in.setTooltip ("Switch the delay in or out. The last repeats ring out."); sync.setTooltip ("Set the time as a note at the tempo of your music software"); ping.setTooltip ("Repeats alternate between left and right"); tapB.setTooltip ("Tap along with the music to set the time"); tapB.onClick = [this] { tap (juce::Time::getMillisecondCounter()); };
    }
    void tap (juce::uint32 now)
    {
        if (! taps.empty() && now - taps.back() > 2200) taps.clear(); taps.push_back (now); if (taps.size() > 6) taps.erase (taps.begin()); if (taps.size() < 2) return; const double ms = (double) (taps.back() - taps.front()) / (double) (taps.size() - 1); if (ms < 20) return;
        if (proc.get ("delaySync") > 0.5f) proc.set ("delayBpm", (float) juce::jlimit (40.0, 240.0, 60000 / ms)); else proc.set ("delayTime", (float) juce::jlimit (20.0, 2000.0, ms)); follow();
    }
    void refresh() override { seen.clear(); follow(); }
    void follow() override
    {
        const auto d = proc.delaySettings(); const bool synced = proc.get ("delaySync") > 0.5f, host = proc.tempoFromHost(); juce::String now; for (double v : { (double) d.on, (double) d.type, d.seconds, d.feedback, d.mix, (double) d.ping, (double) synced, proc.tempo(), (double) host }) now << v << " "; if (now == seen) return; seen = now;
        for (int i = 0; i < 2; ++i) type[i].setToggleState (d.type == i, juce::dontSendNotification); use (wow, d.type == DelaySettings::tape); use (tapB, ! (synced && host)); note.setVisible (synced); time.setVisible (! synced); use (bpm, synced); bpm.setVisible (! (synced && host)); repeats.setMouseCursor (synced ? juce::MouseCursor::NormalCursor : juce::MouseCursor::LeftRightResizeCursor); repaint();
    }
    void layout (juce::Rectangle<int> r) override
    {
        repeats.setBounds (r.removeFromLeft (r.getWidth() * 31 / 100)); r.removeFromLeft (12); auto top = r.removeFromTop (28).reduced (0, 1); title = top.removeFromLeft (54); type[0].setBounds (top.removeFromLeft (56)); top.removeFromLeft (3); type[1].setBounds (top.removeFromLeft (46)); tapB.setBounds (top.removeFromRight (44)); top.removeFromRight (6); ping.setBounds (top.removeFromRight (104)); top.removeFromRight (4); sync.setBounds (top.removeFromRight (juce::jmin (150, top.getWidth() - 4))); r.removeFromTop (6);
        inRow (r, { &time, &bpm, &feedback, &mix, &low, &high, &wow }); tempo = bpm.getBounds(); first = time.getBounds(); note.setBounds (first.reduced (3, 0).withSizeKeepingCentre (first.getWidth() - 6, 26));
    }
    void face (juce::Graphics& g) override
    {
        unitName (g, name, title); if (proc.get ("delaySync") < 0.5f) return; g.setFont (theme::font (14, 500)); g.setColour (theme::chalk.withAlpha (0.85f)); g.drawText ("Note", first.withHeight (17).withBottomY (note.getY() - 3), juce::Justification::centred); if (proc.tempoFromHost()) g.drawFittedText (juce::String (proc.tempo(), 1) + " BPM from your music software", tempo.reduced (3), juce::Justification::centred, 4);
    }
private:
    DelayView repeats; juce::ToggleButton sync { "Follow the tempo" }, ping { "Ping-pong" }; juce::TextButton type[2], tapB { "Tap" }; juce::AudioProcessorValueTreeState::ButtonAttachment sA, pA; PickSetting note; KnobSetting time, bpm, feedback, mix, wow, low, high; juce::Rectangle<int> title, tempo, first; std::vector<juce::uint32> taps; juce::String seen;
};

class ReverbUnit : public RackUnit
{
public:
    ReverbUnit (SolderProcessor& p, EffectsPage& e) : RackUnit (p, SolderProcessor::reverbFx, "Reverb", juce::Colour (0xff3b2f3a)), page (e), decayView (p),
        decay (p, "reverbDecay", "Decay", "s", "Time to fall by 60 dB"), pre (p, "reverbPre", "Pre-delay", "ms", "Time before the reverb starts, which keeps the notes clear"), damp (p, "reverbDamp", "Damping", "%", "How much sooner the highs die away"), low (p, "reverbLow", "Low cut", "Hz"), high (p, "reverbHigh", "High cut", "Hz"), width (p, "reverbWidth", "Width", "%", "0% is mono"), mix (p, "reverbMix", "Mix", "%", "Up to 50% the reverb comes in under the full direct sound; above that the direct sound goes away")
    {
        for (auto* c : std::initializer_list<juce::Component*> { &decayView, &load, &unload, &decay, &pre, &damp, &low, &high, &width, &mix }) addAndMakeVisible (c); const char *rn[] = { "Plate", "Hall", "Impulse response" }, *rt[] = { "Dense and bright from the first moment", "Large and slower to build, with separate early reflections", "A room, hall or device recorded in a file" };
        for (int i = 0; i < 3; ++i) { type[i].setButtonText (rn[i]); type[i].setTooltip (rt[i]); type[i].onClick = [this, i] { proc.set ("reverbType", (float) i); if (i == ReverbSettings::impulse && ! proc.reverb.loaded()) choose(); follow(); }; addAndMakeVisible (type[i]); }
        in.setTooltip ("Switch the reverb in or out. It rings out."); load.setTooltip ("Load an impulse response: WAV, AIFF or FLAC, up to 10 seconds, with one, two or four channels"); load.onClick = [this] { choose(); }; unload.setTitle ("Remove the impulse response"); unload.onClick = [this] { proc.reverb.unload(); page.refresh(); };
    }
    void choose() { chooser = std::make_unique<juce::FileChooser> ("Choose a reverb impulse response", juce::File(), StudioReverb::fileTypes); chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (auto& c) { if (c.getResult().existsAsFile()) page.loadIR (c.getResult()); }); }
    void refresh() override { decayView.refresh(); seen.clear(); follow(); }
    void follow() override
    {
        const auto r = proc.reverbSettings(); const bool ir = r.type == ReverbSettings::impulse; juce::String now; for (double v : { (double) r.on, (double) r.type, r.decay, r.pre, r.damp }) now << v << " "; now << proc.reverb.name(); if (now == seen) return; seen = now;
        for (int i = 0; i < 3; ++i) type[i].setToggleState (r.type == i, juce::dontSendNotification); decay.setVisible (! ir); damp.setVisible (! ir); load.setVisible (ir); unload.setVisible (ir && proc.reverb.loaded()); repaint();
    }
    void layout (juce::Rectangle<int> r) override
    {
        decayView.setBounds (r.removeFromLeft (r.getWidth() * 31 / 100)); r.removeFromLeft (12); auto top = r.removeFromTop (28).reduced (0, 1); title = top.removeFromLeft (64); for (int i = 0; i < 3; ++i) { type[i].setBounds (top.removeFromLeft (i == 2 ? 124 : 56)); top.removeFromLeft (3); } r.removeFromTop (6);
        inRow (r, { &decay, &damp, &pre, &width, &low, &high, &mix }); file = decay.getBounds().getUnion (damp.getBounds()).reduced (2, 6); auto b = file.removeFromBottom (24); load.setBounds (b.removeFromLeft (juce::jmin (84, b.getWidth() * 6 / 10))); b.removeFromLeft (3); unload.setBounds (b.removeFromLeft (62)); file.removeFromBottom (4);
    }
    void face (juce::Graphics& g) override { unitName (g, name, title); if (proc.reverbSettings().type != ReverbSettings::impulse) return; g.setFont (theme::font (14)); g.setColour (theme::chalk.withAlpha (0.85f)); g.drawFittedText (proc.reverb.loaded() ? proc.reverb.name() : juce::String ("No impulse response loaded"), file, juce::Justification::centredLeft, 4, 0.8f); }
private:
    EffectsPage& page; ReverbView decayView; juce::TextButton type[3], load { "Load file..." }, unload { "Remove" }; KnobSetting decay, pre, damp, low, high, width, mix; juce::Rectangle<int> title, file; std::unique_ptr<juce::FileChooser> chooser; juce::String seen;
};

// ------------------------------------------------------------------------------------------- Plugins
/** What is installed, with a search field. */
class PluginPicker : public juce::Component, private juce::ListBoxModel
{
public:
    PluginPicker() : all (RackPlugin::installed())
    {
        search.setTextToShowWhenEmpty ("Search " + juce::String ((int) all.size()) + " plugins", theme::chalkDim); search.setTitle ("Search plugins"); search.setFont (theme::font (16)); search.onTextChange = [this] { filter(); }; search.onReturnKey = [this] { pick (juce::jmax (0, list.getSelectedRow())); }; search.onEscapeKey = [this] { close(); };
        list.setModel (this); list.setRowHeight (26); list.setTitle ("Installed plugins"); other.setTooltip ("A VST3 that isn't in the usual folder"); other.onClick = [this] { auto f = onOther; close(); if (f) f(); }; for (auto* c : std::initializer_list<juce::Component*> { &search, &list, &other }) addAndMakeVisible (c); filter(); setSize (330, 400);
    }
    void resized() override { auto r = getLocalBounds().reduced (8); search.setBounds (r.removeFromTop (30)); r.removeFromTop (6); other.setBounds (r.removeFromBottom (28)); r.removeFromBottom (6); list.setBounds (r); }
    void paint (juce::Graphics& g) override { if (! shown.empty()) return; g.setColour (theme::chalkDim); g.setFont (theme::font (15)); g.drawFittedText (all.empty() ? "No VST3 plugins found in " + RackPlugin::folders().toStringWithSeparator (" or ") + "." : juce::String ("No plugin with that name."), list.getBounds().reduced (12), juce::Justification::centred, 5); }
    void parentHierarchyChanged() override { if (isShowing()) search.grabKeyboardFocus(); }
    std::function<void (juce::File)> onPick; std::function<void()> onOther;
private:
    int getNumRows() override { return (int) shown.size(); }
    void paintListBoxItem (int i, juce::Graphics& g, int w, int h, bool sel) override { if (i >= (int) shown.size()) return; if (sel) { g.setColour (theme::blue); g.fillRect (0, 0, w, h); } g.setColour (theme::chalk); g.setFont (theme::font (16)); g.drawText (shown[(size_t) i].getFileNameWithoutExtension(), 8, 0, w - 12, h, juce::Justification::centredLeft, true); }
    juce::String getNameForRow (int i) override { return i < (int) shown.size() ? shown[(size_t) i].getFileNameWithoutExtension() : juce::String(); }
    void listBoxItemClicked (int i, const juce::MouseEvent&) override { pick (i); } void returnKeyPressed (int i) override { pick (i); }
    void filter() { shown.clear(); const auto words = juce::StringArray::fromTokens (search.getText(), " ", ""); for (auto& f : all) { bool yes = true; for (auto& w : words) yes = yes && (w.isEmpty() || f.getFileNameWithoutExtension().containsIgnoreCase (w)); if (yes) shown.push_back (f); } list.setVisible (! shown.empty()); list.updateContent(); list.deselectAllRows(); if (! shown.empty() && search.getText().isNotEmpty()) list.selectRow (0); repaint(); }
    void pick (int i) { if (i < 0 || i >= (int) shown.size()) return; auto f = onPick; const auto file = shown[(size_t) i]; close(); if (f) f (file); }
    void close() { if (auto* box = findParentComponentOfClass<juce::CallOutBox>()) box->dismiss(); }
    const std::vector<juce::File> all; std::vector<juce::File> shown; juce::TextEditor search; juce::ListBox list; juce::TextButton other { "Choose a file..." };
};

/** A plugin by somebody else. Its own knobs are in its own window. */
class PluginUnit : public RackUnit
{
public:
    PluginUnit (SolderProcessor& p, EffectsPage& e, int fx) : RackUnit (p, fx, SolderProcessor::effectTitles[fx], juce::Colour (0xff2c3038)), page (e), mix (p, juce::String (SolderProcessor::effectNames[fx]) + "Mix", "Mix", "%", "0% is the sound without the plugin")
    {
        open.onClick = [this] { auto& q = plug(); if (q.state() == RackPlugin::ready) q.showWindow (! q.windowOpen()); else page.tell (proc.retryPlugin (effect)); follow(); }; change.setTooltip ("Put another plugin in its place"); change.onClick = [this] { page.choosePlugin (change, effect); }; in.setTooltip ("Switch the plugin in or out");
        for (auto* c : std::initializer_list<juce::Component*> { &open, &change, &mix }) addAndMakeVisible (c);
    }
    void refresh() override { seen.clear(); follow(); }
    void follow() override
    {
        auto& q = plug(); juce::String text; text << q.name() << "|" << q.maker() << "|" << (int) q.state() << "|" << q.latency() << "|" << (int) q.windowOpen() << "|" << (int) q.isMono(); if (text == seen) return; seen = text;
        const bool good = q.state() == RackPlugin::ready; open.setButtonText (! good ? "Try again" : q.windowOpen() ? "Close window" : "Open"); open.setTooltip (good ? "The plugin's own window, with all its knobs" : "Look for it and start it again"); open.setEnabled (q.state() != RackPlugin::waiting); use (mix, good); setTitle (q.name()); remove.setTitle ("Remove " + q.name()); in.setTitle (q.name() + " in"); repaint();
    }
    void layout (juce::Rectangle<int> r) override
    {
        mix.setBounds (r.removeFromRight (96)); r.removeFromRight (16); auto b = r.removeFromRight (132).withSizeKeepingCentre (132, 70); open.setBounds (b.removeFromTop (32)); b.removeFromTop (6); change.setBounds (b); r.removeFromRight (16); text = r.withTrimmedLeft (8);
    }
    void face (juce::Graphics& g) override
    {
        auto& q = plug(); auto r = text.withSizeKeepingCentre (text.getWidth(), 84); g.setColour (theme::chalk); g.setFont (theme::font (27, 600)); g.drawFittedText (q.name(), r.removeFromTop (34), juce::Justification::centredLeft, 1, 0.7f);
        g.setColour (theme::chalkDim); g.setFont (theme::font (15)); juce::String facts = q.maker(); if (facts.isNotEmpty()) facts << ", "; facts << "VST3"; if (q.isMono()) facts << ", mono"; g.drawText (facts, r.removeFromTop (20), juce::Justification::centredLeft, true); const auto why = q.problem(); const double ms = 1000.0 * q.latency() / juce::jmax (1.0, proc.getSampleRate());
        if (why.isNotEmpty()) { g.setColour (juce::Colour (0xffff8f72)); g.drawFittedText (why, r.withHeight (36), juce::Justification::topLeft, 2, 0.9f); } else if (ms >= 1) { g.setColour (ms >= 6 ? theme::amber : theme::chalkDim); g.drawFittedText ("Delays everything you play by " + juce::String (ms, ms < 10 ? 1 : 0) + " ms, also while it is switched out.", r.withHeight (36), juce::Justification::topLeft, 2, 0.9f); }
    }
private:
    RackPlugin& plug() { return proc.plugin (effect); }
    EffectsPage& page; KnobSetting mix; juce::TextButton open { "Open" }, change { "Change..." }; juce::Rectangle<int> text; juce::String seen;
};

void EffectsPage::choosePlugin (juce::Component& from, int fx)
{
    auto picker = std::make_unique<PluginPicker>(); juce::Component::SafePointer<EffectsPage> safe (this); picker->onPick = [safe, fx] (juce::File f) { if (safe) safe->usePlugin (f, fx); };
    picker->onOther = [safe, fx] { if (! safe) return; safe->chooser = std::make_unique<juce::FileChooser> ("Choose a VST3 plugin", juce::File(), "*.vst3"); safe->chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe, fx] (auto& c) { if (safe && c.getResult().exists()) { RackPlugin::trust (c.getResult()); safe->usePlugin (c.getResult(), fx); } }); };
    auto* top = getTopLevelComponent(); picker->setLookAndFeel (&getLookAndFeel()); auto& box = juce::CallOutBox::launchAsynchronously (std::move (picker), top->getLocalArea (&from, from.getLocalBounds()), top); box.setLookAndFeel (&getLookAndFeel());
}
void EffectsPage::usePlugin (const juce::File& f, int fx)
{
    message = "Starting " + f.getFileNameWithoutExtension() + "..."; repaint(); juce::Component::SafePointer<EffectsPage> safe (this);
    juce::Timer::callAfterDelay (30, [safe, f, fx]       // after that has been drawn: some take seconds
    {
        if (! safe) return; std::vector<juce::PluginDescription> v; if (const auto r = RackPlugin::effectsIn (f, v); r.failed()) { safe->tell (r); return; } auto use = [safe, fx] (const juce::PluginDescription& d) { if (! safe) return; const auto r = safe->proc.usePlugin (d, fx); if (safe) { safe->tell (r); safe->place (false); } }; if (v.size() == 1) { use (v[0]); return; }
        safe->tell (juce::Result::ok()); juce::PopupMenu m; for (size_t i = 0; i < v.size(); ++i) m.addItem ((int) i + 1, v[i].name); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (safe->scroll).withParentComponent (safe->getTopLevelComponent()), [v, use] (int k) { if (k > 0) use (v[(size_t) k - 1]); });
    });
}

// ------------------------------------------------------------------------------------------- The rack
static constexpr int rail = 18, headline = 34, crack = 3;         // crack: between two units

EffectsPage::EffectsPage (SolderProcessor& p) : proc (p), rack (*this)
{
    for (auto [fx, colour] : std::initializer_list<std::pair<int, juce::uint32>> { { SolderProcessor::compressorFx, 0xff17191b }, { SolderProcessor::levelerFx, 0xff43484b }, { SolderProcessor::equalizerFx, 0xff1f3d5c }, { SolderProcessor::limiterFx, 0xff32302b }, { SolderProcessor::tapeFx, 0xff24463a } }) units[(size_t) fx] = std::make_unique<CircuitUnit> (p, *this, fx, colour);
    units[SolderProcessor::delayFx] = std::make_unique<DelayUnit> (p); units[SolderProcessor::reverbFx] = std::make_unique<ReverbUnit> (p, *this); for (int fx = SolderProcessor::plugin1Fx; fx < SolderProcessor::numEffects; ++fx) units[(size_t) fx] = std::make_unique<PluginUnit> (p, *this, fx); addAndMakeVisible (scroll); scroll.setViewedComponent (&rack, false); scroll.setScrollBarsShown (true, false); scroll.setScrollBarThickness (10);
    for (auto& u : units)
    {
        rack.addChildComponent (*u); auto& b = add[u->effect]; b.setButtonText ("+ " + u->name); b.setTooltip ("Put it in the rack, below the others"); b.onClick = [this, fx = u->effect] { proc.addToRack (fx, SolderProcessor::numEffects); place (false); }; if (SolderProcessor::isPlugin (u->effect)) { b.setButtonText ("+ VST plugin"); b.setTooltip ("Put a VST3 effect from this computer in the rack"); b.onClick = [this, &b] { choosePlugin (b); }; } rack.addChildComponent (b);
        u->onMove = [this] (int fx, int d) { const auto v = proc.rack(); const int at = (int) (std::find (v.begin(), v.end(), fx) - v.begin()) + d; if (at < 0 || at >= (int) v.size()) return; proc.moveInRack (fx, at); place (true); };
        u->onRemove = [this] (int fx) { if (SolderProcessor::slotOf (fx) >= 0 && onRemove) onRemove (fx); else proc.takeFromRack (fx); place (true); };
        u->onDrag = [this] (RackUnit& q, const juce::MouseEvent& e, int phase) { if (phase == 0) return; if (phase == 1 && held == nullptr && ! e.mouseWasDraggedSinceMouseDown()) return; const auto in = e.getEventRelativeTo (&scroll); if (phase == 1) scroll.autoScroll (in.x, in.y, 40, 8); const auto now = e.getEventRelativeTo (&rack); if (held == nullptr && phase == 1) grab = e.getMouseDownY(); if (held != nullptr || phase == 1) drag (q, now.y - grab - (held != nullptr ? heldFrom : q.getY()), phase == 2); };
    }
    refresh(); startTimerHz (30);
}
EffectsPage::~EffectsPage() { glider.cancelAllAnimations (false); }
void EffectsPage::tap (juce::uint32 now) { static_cast<DelayUnit&> (unit (SolderProcessor::delayFx)).tap (now); }
void EffectsPage::loadIR (const juce::File& f) { const auto r = proc.loadReverbIR (f); message = r.failed() ? r.getErrorMessage() : juce::String(); refresh(); repaint(); }
void EffectsPage::refresh() { for (auto& u : units) u->refresh(); if (held == nullptr && shown != proc.rack()) place (false); }
void EffectsPage::timerCallback() { if (isShowing()) for (auto& u : units) if (u->isVisible()) u->follow(); }

juce::Rectangle<int> EffectsPage::spot (int i) const { return { rail, 10 + i * (height + crack), rack.getWidth() - 2 * rail, height }; }
void EffectsPage::place (bool glide)
{
    shown = proc.rack(); const int n = (int) shown.size(); const bool room = n < SolderProcessor::numEffects; const int need = 10 + n * (height + crack) + (room ? 58 : 0) + 10, w = scroll.getWidth() - (need > scroll.getHeight() ? 12 : 0); if (w <= 0) return; rack.setSize (juce::jmin (w, 1120), juce::jmax (need, scroll.getHeight())); for (auto& u : units) if (! proc.inRack (u->effect)) u->setVisible (false);
    for (int i = 0; i < n; ++i) { auto& u = unit (shown[(size_t) i]); const bool was = u.isVisible(); u.setVisible (true); u.setExplicitFocusOrder (i + 1); u.up.setEnabled (i > 0); u.down.setEnabled (i + 1 < n); u.up.setAlpha (i > 0 ? 1.0f : 0.3f); u.down.setAlpha (i + 1 < n ? 1.0f : 0.3f); if (glide && was && isShowing()) glider.animateComponent (&u, spot (i), 1, 160, false, 1, 0.4); else { glider.cancelAnimation (&u, false); u.setBounds (spot (i)); } }
    blank = room ? spot (n).withHeight (54) : juce::Rectangle<int>(); auto b = blank.reduced (RackUnit::ear + 10, 12); const int next = proc.freePlugin(); int spare = next >= 0 ? 1 : 0; for (int fx = 0; fx < SolderProcessor::numOwn; ++fx) spare += proc.inRack (fx) ? 0 : 1; const int wide = spare > 0 ? juce::jmin (130, (b.getWidth() + 8) / spare - 8) : 0; for (int fx = 0; fx < SolderProcessor::numEffects; ++fx) { const bool missing = ! proc.inRack (fx) && (! SolderProcessor::isPlugin (fx) || fx == next); add[fx].setVisible (missing); add[fx].setExplicitFocusOrder (10 + fx); if (missing) { add[fx].setBounds (b.removeFromLeft (wide)); b.removeFromLeft (8); } } rack.repaint(); repaint();
}
void EffectsPage::drag (RackUnit& u, int distance, bool drop)
{
    const auto order = proc.rack(); const int n = (int) order.size(), from = (int) (std::find (order.begin(), order.end(), u.effect) - order.begin()); if (from >= n) { held = nullptr; return; }
    if (held == nullptr) { held = &u; glider.cancelAnimation (&u, false); heldFrom = spot (from).getY(); dropAt = from; u.lifted = true; u.toFront (false); u.repaint(); }
    const int y = juce::jlimit (0, juce::jmax (0, spot (n - 1).getY() + 10), heldFrom + distance); u.setTopLeftPosition (rail, y); int to = 0; for (int i = 0; i < n; ++i) if (i != from && spot (i).getCentreY() < y + (i < from ? 0 : height)) ++to;        // changes places once it covers half of a neighbour
    if (to != dropAt || drop) { dropAt = to; auto next = order; next.erase (next.begin() + from); next.insert (next.begin() + to, u.effect); for (int i = 0; i < n; ++i) if (auto& o = unit (next[(size_t) i]); &o != &u) { if (isShowing()) glider.animateComponent (&o, spot (i), 1, 140, false, 1, 0.4); else o.setBounds (spot (i)); } }
    if (drop) { held = nullptr; u.lifted = false; u.repaint(); proc.moveInRack (u.effect, dropAt); place (true); }
}
void EffectsPage::resized()
{
    auto r = getLocalBounds().withTrimmedTop (headline).withTrimmedBottom (8); scroll.setBounds (r.withSizeKeepingCentre (juce::jmin (1120, r.getWidth() - 20), r.getHeight())); height = juce::jlimit (166, 200, (r.getHeight() - 20 - 3 * crack) / 3); glider.cancelAllAnimations (false); place (false);
}
void EffectsPage::Rack::paint (juce::Graphics& g)
{
    auto r = getLocalBounds(); g.fillAll (juce::Colour (0xff0d0e0f)); const float H = (float) getHeight();        // the open rack: dark inside, a rail with threaded holes on each side
    for (int side = 0; side < 2; ++side)
    {
        auto post = side == 0 ? r.removeFromLeft (rail) : r.removeFromRight (rail); g.setGradientFill ({ juce::Colour (0xff4a5055), (float) post.getX(), 0, juce::Colour (0xff25292c), (float) post.getRight(), 0, false }); g.fillRect (post); auto holes = side == 0 ? r.withWidth (30) : r.withLeft (r.getRight() - 30); g.setColour (juce::Colour (0xff33383b)); g.fillRect (holes);
        g.setColour (juce::Colour (0xff0b0c0d)); for (float y = 27; y < H; y += 24) g.fillEllipse (juce::Rectangle<float> (7, 7).withCentre ({ (float) holes.getCentreX(), y }));
    }
    if (page.held != nullptr) { g.setColour (theme::amber.withAlpha (0.16f)); g.fillRect (page.spot (page.dropAt)); g.setColour (theme::amber.withAlpha (0.6f)); g.drawRect (page.spot (page.dropAt), 1); }
    if (! page.blank.isEmpty()) { auto b = page.blank.toFloat(); g.setGradientFill ({ juce::Colour (0xff24282b), 0, b.getY(), juce::Colour (0xff1a1d1f), 0, b.getBottom(), false }); g.fillRoundedRectangle (b, 2); g.setColour (juce::Colours::white.withAlpha (0.1f)); g.drawHorizontalLine ((int) b.getY(), b.getX() + 1, b.getRight() - 1); for (float x : { b.getX() + 15, b.getRight() - 15 }) screw (g, { x, b.getCentreY() }, x); }
}
void EffectsPage::paint (juce::Graphics& g)
{
    g.fillAll (theme::enamel); auto r = getLocalBounds().removeFromTop (headline).withX (scroll.getX() + 4).withWidth (scroll.getWidth() - 8); const auto v = proc.rack(); g.setFont (theme::font (15)); g.setColour (message.isEmpty() ? theme::chalkDim : juce::Colour (0xffff8f72));
    g.drawText (message.isNotEmpty() ? message : v.empty() ? juce::String ("The rack is empty, so the sound goes from the cabinet and EQ straight to the output.") : juce::String ("The sound comes from the cabinet and EQ and runs through the rack from top to bottom. Drag a unit to change the order."), r, juce::Justification::centredLeft, true);
}
void EffectsPage::paintOverChildren (juce::Graphics& g) { if (! over) return; auto& u = unit (SolderProcessor::reverbFx); g.setColour (theme::blue); g.drawRect (u.isVisible() ? getLocalArea (&u, u.getLocalBounds()).getIntersection (scroll.getBounds()) : scroll.getBounds(), 3); }
