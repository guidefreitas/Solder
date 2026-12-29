#include "GuitarPage.h"
using namespace solder;

void GuitarPlot::paint (juce::Graphics& g)
{
    const auto s = proc.guitarSpec(); const bool on = proc.guitarOn(); constexpr double lo = 60, hi = 15000, top = 12, bottom = -36;
    const auto r = getLocalBounds().toFloat().withTrimmedLeft (38).withTrimmedRight (16).withTrimmedTop (30).withTrimmedBottom (24); g.fillAll (theme::paper);
    auto x = [&] (double hz) { return r.getX() + r.getWidth() * (float) (std::log (hz / lo) / std::log (hi / lo)); }; auto y = [&] (double db) { return r.getY() + r.getHeight() * (float) ((top - db) / (top - bottom)); };
    g.setFont (theme::mono (12)); for (int d = (int) top; d >= bottom; d -= 12) { g.setColour (theme::grid); g.drawHorizontalLine (juce::roundToInt (y (d)), r.getX(), r.getRight()); g.setColour (theme::inkSoft); g.drawText (juce::String (d), juce::Rectangle<float> (0, y (d) - 8, 33, 16), juce::Justification::centredRight); }
    for (auto [hz, t] : { std::pair { 100, "100" }, { 200, "200" }, { 500, "500" }, { 1000, "1k" }, { 2000, "2k" }, { 5000, "5k" }, { 10000, "10k" } }) { g.setColour (theme::grid); g.drawVerticalLine (juce::roundToInt (x (hz)), r.getY(), r.getBottom()); g.setColour (theme::inkSoft); g.drawText (t, juce::Rectangle<float> (40, 16).withCentre ({ x (hz), r.getBottom() + 11 }), juce::Justification::centred); }
    const double zero = ownResponse (s, 100); auto curve = [&] (auto f) { juce::Path p; for (float q = r.getX(); q <= r.getRight(); q += 2) { const double v = 20 * std::log10 (std::max (1e-9, f (s, lo * std::pow (hi / lo, (q - r.getX()) / r.getWidth())) / zero)); if (q == r.getX()) p.startNewSubPath (q, y (v)); else p.lineTo (q, y (v)); } return p; };
    g.saveState(); g.reduceClipRegion (r.toNearestInt()); g.setColour (theme::inkSoft); g.strokePath (curve (ownResponse), juce::PathStrokeType (1.6f)); g.setColour (theme::blue.withAlpha (on ? 1.0f : 0.35f)); g.strokePath (curve (guitarResponse), juce::PathStrokeType (2.4f)); g.restoreState();
    auto head = getLocalBounds().reduced (10, 6).removeFromTop (18); g.setFont (theme::font (14, 500));
    auto key = [&] (const juce::String& t, juce::Colour c, int w) { auto q = head.removeFromRight (w); g.setColour (c); g.fillRect (q.removeFromLeft (14).withSizeKeepingCentre (14, 3)); q.removeFromLeft (6); g.drawText (t, q, juce::Justification::centredLeft); };
    key ("The one you hear", theme::blue.withAlpha (on ? 1.0f : 0.5f), 122); head.removeFromRight (10); key ("Yours", theme::inkSoft, 60); g.setColour (theme::ink); g.setFont (theme::font (15, 600)); g.drawText ("From the strings to the end of the cable, dB", head, juce::Justification::centredLeft, true);
}

GuitarPage::GuitarPage (SolderProcessor& p) : proc (p), plot (p), onA (p.params, "guitar", on), myPickup (p, "myPickup", "Pickup"), myInput (p, "myInput", "Plugged into"), pickup (p, "guitarPickup", "Pickup"),
    myCable (p, "myCable", "Cable", "m", "The cable from your guitar to the audio interface. A common one has about 100 pF per metre. With a wireless system, set it to the shortest."), cable (p, "guitarCable", "Cable", "m", "The cable you hear. A longer one moves the pickup's peak down and takes off treble."),
    volumeA (p.params, "guitarVolume", volume), toneA (p.params, "guitarTone", tone)
{
    for (auto* c : std::initializer_list<juce::Component*> { &plot, &on, &myPickup, &myInput, &pickup, &myCable, &cable, &volume, &tone, &keep }) addAndMakeVisible (c);
    for (auto* k : { &volume, &tone }) { k->getProperties().set ("panel", true); k->setPopupDisplayEnabled (true, true, this); k->setWantsKeyboardFocus (true); k->setDoubleClickReturnValue (true, 10); } volume.setTitle ("Guitar volume"); tone.setTitle ("Guitar tone");
    on.setTooltip ("Plays through a simulated pickup, volume, tone and cable, connected to the first pedal that's on, or to the amp"); keep.setTooltip ("Remembers your pickup, cable and input on this computer");
    keep.onClick = [this] { proc.rememberSetup(); kept = 40; keep.setButtonText ("Saved"); }; refresh(); startTimerHz (20);
}
void GuitarPage::follow()
{
    if (kept > 0 && --kept == 0) keep.setButtonText ("Use this for new projects");
    const int slot = proc.pluggedInto(); const auto g = proc.guitarSpec(); juce::String now = proc.slot (slot).title(); for (double v : { (double) slot, (double) proc.guitarOn(), (double) g.mine, (double) g.input, g.myCable, (double) g.pickup, g.cable, g.volume, g.tone }) now << " " << v;
    if (now == seen) return; seen = now; target = proc.slot (slot).title(); const bool yes = proc.guitarOn(); for (auto* c : std::initializer_list<juce::Component*> { &pickup, &cable, &volume, &tone }) { c->setEnabled (yes); c->setAlpha (yes ? 1.0f : 0.45f); } repaint();
}
void GuitarPage::resized()
{
    auto r = getLocalBounds().reduced (14, 10); auto cards = r.removeFromTop (juce::jlimit (200, 214, r.getHeight() * 45 / 100)); r.removeFromTop (10); plot.setBounds (r);
    left = cards.removeFromLeft ((cards.getWidth() - 10) * 45 / 100); cards.removeFromLeft (10); right = cards; auto l = left.reduced (14, 10), q = right.reduced (14, 10);
    leftHead = l.removeFromTop (28); keep.setBounds (leftHead.removeFromRight (168)); l.removeFromTop (6); for (auto* c : std::initializer_list<juce::Component*> { &myPickup, &myCable, &myInput }) { c->setBounds (l.removeFromTop (26)); l.removeFromTop (5); } mineText = l;
    auto top = q.removeFromTop (28); on.setBounds (top.removeFromLeft (150)); into = top; q.removeFromTop (6); auto knobs = q.removeFromRight (juce::jmin (240, q.getWidth() / 2)); q.removeFromRight (14); for (auto* c : std::initializer_list<juce::Component*> { &pickup, &cable }) { c->setBounds (q.removeFromTop (26)); q.removeFromTop (5); }
    knobs.removeFromBottom (18); const int k = juce::jmin (118, knobs.getWidth() / 2, knobs.getHeight()); volume.setBounds (knobs.removeFromLeft (knobs.getWidth() / 2).withSizeKeepingCentre (k, k)); tone.setBounds (knobs.withSizeKeepingCentre (k, k));
}
void GuitarPage::paint (juce::Graphics& g)
{
    g.fillAll (theme::enamel); g.setColour (theme::enamelHi); g.fillRoundedRectangle (left.toFloat(), 4); g.fillRoundedRectangle (right.toFloat(), 4);
    g.setColour (theme::chalk); g.setFont (theme::font (15, 600)); g.drawText ("The guitar in your hands", leftHead, juce::Justification::centredLeft, true); g.setFont (theme::font (14)); g.setColour (theme::chalkDim);
    g.drawFittedText ("Your pickup, cable and interface already color the signal. Solder takes that out before it adds the guitar on the right. Leave your guitar's own volume and tone all the way up and use the knobs here.", mineText, juce::Justification::topLeft, 4, 0.85f);
    g.drawText ("Connected to " + target, into, juce::Justification::centredRight, true);
    g.setColour (theme::chalk); g.setFont (theme::font (15, 600)); for (auto* k : { &volume, &tone }) g.drawText (k == &volume ? "Volume" : "Tone", juce::Rectangle<int> (100, 18).withCentre ({ k->getBounds().getCentreX(), k->getBottom() + 8 }), juce::Justification::centred);
}
