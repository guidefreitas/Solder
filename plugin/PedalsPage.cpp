#include "PedalsPage.h"
using namespace solder;

void Footswitch::paintButton (juce::Graphics& g, bool over, bool down)
{
    auto b = getLocalBounds().toFloat().reduced (2); const float d = juce::jmin (b.getWidth(), b.getHeight()); b = b.withSizeKeepingCentre (d, d);
    juce::Path nut; nut.addPolygon (b.getCentre(), 6, d / 2, 0.26f); g.setColour (juce::Colour (0xff6d7377)); g.fillPath (nut); g.setColour (juce::Colour (0xff2a2e31)); g.strokePath (nut, juce::PathStrokeType (1.2f));
    auto c = b.reduced (d * (down ? 0.2f : 0.17f)); g.setGradientFill ({ juce::Colour (over ? 0xfff2f3f1 : 0xffdfe2e2), c.getX() + d * 0.2f, c.getY(), juce::Colour (0xff8a9094), c.getRight(), c.getBottom(), false }); g.fillEllipse (c); g.setColour (juce::Colour (0xff3a3f42)); g.drawEllipse (c, 1);
    if (hasKeyboardFocus (true)) { g.setColour (theme::blue); g.drawEllipse (b.expanded (1), 1.6f); }
}

PedalBox::PedalBox (SolderProcessor& p, int n) : proc (p), number (n)
{
    choose.onClick = [this] { if (onMenu) onMenu (number, &choose); }; circuit.onClick = [this] { if (onEdit) onEdit (number); }; left.onClick = [this] { if (onMove) onMove (number - 1); }; right.onClick = [this] { if (onMove) onMove (number); }; remove.onClick = [this] { if (onRemove) onRemove (number); };
    circuit.setTooltip ("See and change this pedal's schematic"); left.setTooltip ("Move earlier in the chain"); right.setTooltip ("Move later in the chain"); left.setTitle ("Move earlier"); right.setTitle ("Move later"); foot.setTitle ("Pedal " + juce::String (n + 1) + " on");
    footA = std::make_unique<juce::ParameterAttachment> (*slot().on, [this] (float v) { foot.setToggleState (v > 0.5f, juce::dontSendNotification); repaint(); }); foot.onClick = [this] { footA->setValueAsCompleteGesture (foot.getToggleState() ? 1.0f : 0.0f); }; footA->sendInitialUpdate();
    for (auto* c : std::initializer_list<juce::Component*> { &choose, &circuit, &left, &right, &remove, &foot }) addAndMakeVisible (c); refresh();
}
void PedalBox::refresh()
{
    const bool on = slot().loaded(); struct E { double order; juce::String part, label; bool sw; int steps; }; std::vector<E> e; juce::String sig ((int) on);
    for (auto& q : slot().schematic().parts) if (isPanelControl (q.type) && ! q.get ("knob").empty()) e.push_back ({ juce::String (q.get ("order")).getDoubleValue(), juce::String (q.name), juce::String::fromUTF8 (q.get ("knob").c_str()), q.type == PartType::Switch, q.type == PartType::Pot ? 0 : SwitchSetting (q).steps });
    std::stable_sort (e.begin(), e.end(), [] (auto& a, auto& b) { return a.order < b.order; }); dropGanged (e); if (e.size() > (size_t) SolderProcessor::pedalKnobs) e.resize ((size_t) SolderProcessor::pedalKnobs); for (auto& x : e) sig << x.part << x.label << (int) x.sw << x.steps << ";";
    choose.setButtonText (on ? slot().title() + (slot().modified ? " (edited)" : "") : "Add a pedal..."); for (auto* c : std::initializer_list<juce::Component*> { &circuit, &remove, &foot, &left, &right }) c->setVisible (on); left.setEnabled (number > 0); right.setEnabled (number + 1 < SolderProcessor::numPedals); repaint();
    if (sig == signature) { followGuitar(); return; } signature = sig; controls.clear();
    for (size_t i = 0; i < e.size(); ++i)
    {
        Control c; c.name = e[i].label; c.part = e[i].part; auto& prm = *slot().knobs[i];
        if (e[i].sw && e[i].steps == 2) { c.toggle = std::make_unique<juce::ToggleButton> (""); c.toggle->setTitle (c.name); auto* t = c.toggle.get(); c.ta = std::make_unique<juce::ParameterAttachment> (prm, [t] (float v) { t->setToggleState (v > 0.5f, juce::dontSendNotification); }); auto* a = c.ta.get(); t->onClick = [t, a] { a->setValueAsCompleteGesture (t->getToggleState() ? 1.0f : 0.0f); }; c.ta->sendInitialUpdate(); addAndMakeVisible (*c.toggle); }
        else { c.knob = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox); c.knob->getProperties().set ("panel", true); c.knob->setTitle (c.name); c.knob->setPopupDisplayEnabled (true, true, this); c.knob->setWantsKeyboardFocus (true); if (e[i].steps > 2) { c.knob->getProperties().set ("steps", e[i].steps); c.ta = attachRotary (prm, *c.knob, e[i].steps); } else { c.ka = std::make_unique<juce::SliderParameterAttachment> (prm, *c.knob); c.knob->setDoubleClickReturnValue (true, 0.5); } addAndMakeVisible (*c.knob); }
        controls.push_back (std::move (c));
    }
    followGuitar(); resized();
}
void PedalBox::followGuitar()       // the Fuzz Face and Rangemaster have a guitar in their drawing. With the one from the Guitar page connected, that one's knob does nothing
{
    const int pot = drawnGuitar (slot().schematic()); const bool idle = pot >= 0 && proc.guitarOn();
    for (auto& c : controls) if (c.knob) { const bool use = ! (idle && c.part == juce::String (slot().schematic().parts[(size_t) pot].name)); if (c.knob->isEnabled() != use) { c.knob->setEnabled (use); c.knob->setAlpha (use ? 1.0f : 0.4f); c.knob->setTooltip (use ? "" : "The Volume knob on the Guitar page does this now"); } }
}
void PedalBox::resized()
{
    auto r = getLocalBounds(); auto tools = r.removeFromBottom (30); r.removeFromBottom (10); box = r;
    remove.setBounds (tools.removeFromRight (70)); tools.removeFromRight (6); circuit.setBounds (tools.removeFromLeft (76)); tools.removeFromLeft (6); left.setBounds (tools.removeFromLeft (28)); tools.removeFromLeft (3); right.setBounds (tools.removeFromLeft (28));
    auto b = box.reduced (18, 16); if (! slot().loaded()) { choose.setBounds (box.withSizeKeepingCentre (juce::jmin (170, b.getWidth()), 34)); return; }
    choose.setBounds (b.removeFromTop (30)); b.removeFromTop (12); auto low = b.removeFromBottom (juce::jlimit (54, 84, b.getHeight() / 3)); const int d = juce::jmin (60, low.getHeight() - 6); foot.setBounds (low.withSizeKeepingCentre (d, d).withBottomY (low.getBottom())); led = { low.getCentreX(), foot.getY() - 14 }; b.removeFromBottom (16);
    const int n = (int) controls.size(); if (n == 0) return; const int perRow = n <= 3 ? n : n == 4 ? 2 : n <= 6 ? 3 : 4, rows = (n + perRow - 1) / perRow, rh = b.getHeight() / rows;
    for (int i = 0; i < n; ++i)
    {
        const int row = i / perRow, inRow = juce::jmin (perRow, n - row * perRow), w = b.getWidth() / inRow; juce::Rectangle<int> c (b.getX() + w * (i - row * perRow), b.getY() + row * rh, w, rh); c.removeFromBottom (20);
        if (controls[(size_t) i].knob) { const int k = juce::jmin (96, c.getWidth(), c.getHeight()); controls[(size_t) i].knob->setBounds (c.withSizeKeepingCentre (k, k)); } else controls[(size_t) i].toggle->setBounds (c.withSizeKeepingCentre (36, 30));
    }
}
void PedalBox::paint (juce::Graphics& g)
{
    auto b = box.toFloat().reduced (1);
    if (! slot().loaded()) { juce::Path p, d; p.addRoundedRectangle (b, 10); const float dash[] = { 6, 5 }; juce::PathStrokeType (1.3f).createDashedStroke (d, p, dash, 2); g.setColour (theme::chalkDim.withAlpha (0.5f)); g.fillPath (d); return; }
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (b.translated (0, 3), 10); g.setGradientFill ({ juce::Colour (0xff474e53), b.getTopLeft(), juce::Colour (0xff33393d), b.getBottomLeft(), false }); g.fillRoundedRectangle (b, 10); g.setColour (juce::Colour (0xff7d8489)); g.drawRoundedRectangle (b.reduced (0.7f), 10, 1.2f);
    const bool lit = slot().isOn(); auto l = juce::Rectangle<float> (11, 11).withCentre (led.toFloat()); if (lit) { g.setColour (theme::jewel.withAlpha (0.28f)); g.fillEllipse (l.expanded (5)); } g.setColour (lit ? juce::Colour (0xffff7a5a) : juce::Colour (0xff3b2220)); g.fillEllipse (l); g.setColour (juce::Colour (0xff1b1e20)); g.drawEllipse (l, 1.2f);
    g.setColour (theme::chalk); g.setFont (theme::font (15, 600)); for (auto& c : controls) { auto k = c.knob ? c.knob->getBounds() : c.toggle->getBounds(); g.drawText (c.name, juce::Rectangle<int> (110, 18).withCentre ({ k.getCentreX(), k.getBottom() + 10 }), juce::Justification::centred, true); }
    if (controls.empty()) { g.setColour (theme::chalkDim); g.setFont (theme::font (14.5f)); g.drawFittedText ("No controls yet. Give a pot or switch a knob name on the Circuit page.", box.reduced (30).withTrimmedBottom (80), juce::Justification::centred, 3); }
}

PedalsPage::PedalsPage (SolderProcessor& p) : proc (p), autoA (p.params, "autoLevel", autoLevel)
{
    autoLevel.setTooltip ("Learns how loud your guitar is and sets the input so its loudest peaks reach 0.5 V and never pass it. Soft notes stay soft. Replaces the Input knob."); addAndMakeVisible (autoLevel);
    for (int i = 0; i < SolderProcessor::numPedals; ++i) { boxes[(size_t) i] = std::make_unique<PedalBox> (p, i); addAndMakeVisible (*boxes[(size_t) i]); }
}
void PedalsPage::refresh() { for (auto& b : boxes) b->refresh(); repaint(); }
void PedalsPage::resized()
{
    auto r = getLocalBounds().reduced (70, 14); levelArea = r.removeFromBottom (22).expanded (60, 0); autoLevel.setBounds (levelArea.removeFromLeft (170)); levelArea.removeFromLeft (14); r.removeFromBottom (6); const int gap = 44, w = juce::jmin (290, (r.getWidth() - 2 * gap) / 3), h = juce::jmin (470, r.getHeight()); r = r.withSizeKeepingCentre (3 * w + 2 * gap, h); for (auto& b : boxes) { b->setBounds (r.removeFromLeft (w)); r.removeFromLeft (gap); }
}
void PedalsPage::paint (juce::Graphics& g)
{
    g.fillAll (theme::enamel); const auto a = boxes.front()->getBounds(), z = boxes.back()->getBounds(); const float y = (float) a.getY() + (float) (a.getHeight() - 40) * 0.5f; g.setColour (theme::chalkDim.withAlpha (0.7f));
    auto cable = [&] (int x0, int x1) { g.fillRect ((float) x0, y - 1.5f, (float) (x1 - x0), 3.0f); juce::Path p; const float x = (float) (x0 + x1) / 2 + 5; p.addTriangle (x - 9, y - 6, x - 9, y + 6, x + 2, y); g.fillPath (p); };
    cable (a.getX() - 44, a.getX()); for (size_t i = 0; i + 1 < boxes.size(); ++i) cable (boxes[i]->getRight(), boxes[i + 1]->getX()); cable (z.getRight(), z.getRight() + 44);
    g.setFont (theme::font (14)); g.drawText ("Guitar", a.getX() - 66, (int) y - 28, 60, 18, juce::Justification::centredRight); g.drawText ("Amp", z.getRight() + 6, (int) y - 28, 60, 18, juce::Justification::centredLeft);
    g.drawText (level, levelArea, juce::Justification::centred, true);
}
void PedalsPage::setGuitar (float v, float raw)
{
    for (auto& b : boxes) b->followGuitar();
    clipped = raw >= 0.99f ? 60 : juce::jmax (0, clipped - 1); const bool on = proc.autoLevelOn();
    if (v >= peak || ++held > 60) { peak = v; held = 0; }          // holds a peak for about 3 s
    const auto size = peak < 0.9995f ? juce::String (juce::roundToInt (peak * 100) * 10) + " mV" : juce::String (peak, 1) + " V";
    const float db = juce::Decibels::gainToDecibels (proc.autoGain.load());
    const auto now = on && clipped > 0 ? juce::String ("The signal is clipping before it reaches Solder. Turn down the gain on your audio interface.")
        : on && peak >= 0.002f ? "Guitar: " + size + " peak after " + (db >= 0 ? "+" : "") + juce::String (db, 1) + " dB. " + (proc.autoLearning.load() ? "Learning your level: play as hard as you will." : db > 23.9f ? "That's as far as it goes. Turn up the gain on your audio interface." : "The loudest notes reach 0.5 V.")
        : peak < 0.002f ? juce::String ("Play to see how strong your guitar's signal is.") : "Guitar: " + size + " peak. " + (peak > 1.1f ? "That's hotter than most pickups. If the pedals distort too much, turn Input down." : peak < 0.06f ? "That's weak for a guitar. If the pedals barely distort, turn Input up." : "A real guitar peaks at roughly 0.1 to 1 V, so the pedals should react as they would to one.");
    if (now != level) { level = now; repaint (levelArea); }
}
