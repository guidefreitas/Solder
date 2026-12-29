#include "EffectsPage.h"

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
    if (ir && shape.empty()) { g.setColour (theme::inkSoft); g.setFont (theme::font (15)); g.drawText ("Drop a WAV, AIFF or FLAC file here, or choose Load file.", r, juce::Justification::centred); }
    else if (ir) { juce::Path p; p.startNewSubPath (x (s.pre), r.getBottom()); for (size_t i = 0; i < shape.size(); ++i) p.lineTo (x (s.pre + length * (double) i / (double) shape.size()), y (shape[i])); p.lineTo (x (s.pre + length), r.getBottom()); p.closeSubPath(); g.setColour (theme::blue.withAlpha (0.3f * a)); g.fillPath (p); g.setColour (theme::blue.withAlpha (a)); g.strokePath (p, juce::PathStrokeType (1.4f)); }
    else
    {
        auto fall = [&] (double t60, juce::Colour c, bool fill) { juce::Path p; p.startNewSubPath (x (s.pre), r.getBottom()); p.lineTo (x (s.pre), r.getY()); p.lineTo (x (s.pre + t60), r.getBottom()); if (fill) { auto q = p; q.closeSubPath(); g.setColour (c.withAlpha (0.18f * a)); g.fillPath (q); } g.setColour (c.withAlpha (a)); g.strokePath (p, juce::PathStrokeType (2)); };
        fall (s.decay, theme::blue, true); fall (s.highDecay(), theme::pencil, false); g.setFont (theme::font (14, 500)); auto k = r.reduced (8, 6).removeFromTop (18); auto key = [&] (const juce::String& t, juce::Colour c, float w) { auto q = k.removeFromRight (w); g.setColour (c); g.fillRect (q.removeFromLeft (14).withSizeKeepingCentre (14, 3)); q.removeFromLeft (6); g.drawText (t, q, juce::Justification::centredLeft); }; key ("Highs", theme::pencil, 58); key ("Mids", theme::blue, 56);
    }
    g.restoreState();
}

// ------------------------------------------------------------------------------------------- Page
EffectsPage::EffectsPage (SolderProcessor& p) : proc (p), repeats (p), decayView (p), dA (p.params, "delay", delayOn), rA (p.params, "reverb", reverbOn), sA (p.params, "delaySync", sync), pA (p.params, "delayPing", ping),
    note (p, "delayNote", "Note"), time (p, "delayTime", "Time", "ms"), bpm (p, "delayBpm", "Tempo", "BPM", "Used when your music software gives no tempo"), feedback (p, "delayFeedback", "Feedback", "%", "How much of each repeat goes around again. At the top it goes on for a very long time, and a tape starts to howl."), delayMix (p, "delayMix", "Mix", "%", "Up to 50% the repeats come in under the full direct sound; above that the direct sound goes away"), wow (p, "delayWow", "Wow, flutter", "%", "How unevenly the tape runs"), delayLow (p, "delayLow", "Low cut", "Hz", "Every repeat loses a little more below this"), delayHigh (p, "delayHigh", "High cut", "Hz", "Every repeat loses a little more above this"),
    decay (p, "reverbDecay", "Decay", "s", "Time to fall by 60 dB"), pre (p, "reverbPre", "Pre-delay", "ms", "Time before the reverb starts, which keeps the notes clear"), damp (p, "reverbDamp", "Damping", "%", "How much sooner the highs die away"), reverbLow (p, "reverbLow", "Low cut", "Hz"), reverbHigh (p, "reverbHigh", "High cut", "Hz"), width (p, "reverbWidth", "Width", "%", "0% is mono"), reverbMix (p, "reverbMix", "Mix", "%", "Up to 50% the reverb comes in under the full direct sound; above that the direct sound goes away")
{
    for (auto* c : std::initializer_list<juce::Component*> { &repeats, &decayView, &delayOn, &reverbOn, &sync, &ping, &tapB, &load, &removeB, &note, &time, &bpm, &feedback, &delayMix, &wow, &delayLow, &delayHigh, &decay, &pre, &damp, &reverbLow, &reverbHigh, &width, &reverbMix }) addAndMakeVisible (c);
    const char *dn[] = { "Digital", "Tape" }, *rn[] = { "Plate", "Hall", "Impulse response" }, *dt[] = { "Clean repeats", "Repeats that saturate, lose highs and waver, and bend in pitch while you change the time" }, *rt[] = { "Dense and bright from the first moment", "Large and slower to build, with separate early reflections", "A room, hall or device recorded in a file" };
    for (int i = 0; i < 2; ++i) { delayType[i].setButtonText (dn[i]); delayType[i].setTooltip (dt[i]); delayType[i].onClick = [this, i] { proc.set ("delayType", (float) i); follow(); }; addAndMakeVisible (delayType[i]); }
    for (int i = 0; i < 3; ++i) { reverbType[i].setButtonText (rn[i]); reverbType[i].setTooltip (rt[i]); reverbType[i].onClick = [this, i] { proc.set ("reverbType", (float) i); if (i == ReverbSettings::impulse && ! proc.reverb.loaded()) choose(); follow(); }; addAndMakeVisible (reverbType[i]); }
    delayOn.setTooltip ("Switch the delay in or out. The last repeats ring out."); reverbOn.setTooltip ("Switch the reverb in or out. It rings out."); sync.setTooltip ("Set the time as a note at the tempo of your music software"); ping.setTooltip ("Repeats alternate between left and right"); tapB.setTooltip ("Tap along with the music to set the time");
    tapB.onClick = [this] { tap (juce::Time::getMillisecondCounter()); }; load.setTooltip ("Load an impulse response: WAV, AIFF or FLAC, up to 10 seconds, with one, two or four channels"); load.onClick = [this] { choose(); }; removeB.onClick = [this] { proc.reverb.unload(); message.clear(); isError = false; refresh(); };
    refresh(); startTimerHz (20);
}
void EffectsPage::tap (juce::uint32 now)
{
    if (! taps.empty() && now - taps.back() > 2200) taps.clear(); taps.push_back (now); if (taps.size() > 6) taps.erase (taps.begin()); if (taps.size() < 2) return; const double ms = (double) (taps.back() - taps.front()) / (double) (taps.size() - 1); if (ms < 20) return;
    if (proc.get ("delaySync") > 0.5f) proc.set ("delayBpm", (float) juce::jlimit (40.0, 240.0, 60000 / ms)); else proc.set ("delayTime", (float) juce::jlimit (20.0, 2000.0, ms)); follow();
}
void EffectsPage::choose()
{
    chooser = std::make_unique<juce::FileChooser> ("Choose a reverb impulse response", juce::File(), StudioReverb::fileTypes); chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (auto& c) { if (c.getResult().existsAsFile()) loadIR (c.getResult()); });
}
void EffectsPage::loadIR (const juce::File& f) { const auto r = proc.loadReverbIR (f); isError = r.failed(); message = isError ? r.getErrorMessage() : juce::String(); refresh(); }
void EffectsPage::refresh() { decayView.refresh(); seen.clear(); follow(); }
void EffectsPage::timerCallback() { if (isShowing()) follow(); }
void EffectsPage::follow()
{
    const auto d = proc.delaySettings(); const auto r = proc.reverbSettings(); const bool synced = proc.get ("delaySync") > 0.5f, ir = r.type == ReverbSettings::impulse, tape = d.type == DelaySettings::tape;
    juce::String now; for (double v : { (double) d.on, (double) d.type, d.seconds, d.feedback, d.mix, (double) d.ping, (double) synced, proc.tempo(), (double) proc.tempoFromHost(), (double) r.on, (double) r.type, r.decay, r.pre, r.damp }) now << v << " "; now << proc.reverb.name(); if (now == seen) return; seen = now;
    for (int i = 0; i < 2; ++i) delayType[i].setToggleState (d.type == i, juce::dontSendNotification); for (int i = 0; i < 3; ++i) reverbType[i].setToggleState (r.type == i, juce::dontSendNotification);
    auto use = [] (juce::Component& c, bool yes) { c.setEnabled (yes); c.setAlpha (yes ? 1.0f : 0.4f); }; use (wow, tape); use (decay, ! ir); use (damp, ! ir); use (tapB, ! (synced && proc.tempoFromHost())); note.setVisible (synced); time.setVisible (! synced); bpm.setVisible (synced && ! proc.tempoFromHost()); load.setVisible (ir); removeB.setVisible (ir && proc.reverb.loaded()); repeats.setMouseCursor (synced ? juce::MouseCursor::NormalCursor : juce::MouseCursor::LeftRightResizeCursor); repaint();
}
void EffectsPage::resized()
{
    auto r = getLocalBounds().reduced (14, 10); left = r.removeFromLeft ((r.getWidth() - 10) / 2); r.removeFromLeft (10); right = r;
    const int rows = 5, line = juce::jlimit (22, 30, (getHeight() - 170) / rows), bars = line * rows; auto fit = [line] (juce::Rectangle<int> b) { return b.reduced (0, juce::jmax (1, (line - 24) / 2)); };
    auto l = left.reduced (12, 8), q = right.reduced (12, 8); auto top = l.removeFromTop (28); delayOn.setBounds (top.removeFromLeft (100)); for (int i = 1; i >= 0; --i) { delayType[i].setBounds (top.removeFromRight (76)); top.removeFromRight (3); }
    top = q.removeFromTop (28); reverbOn.setBounds (top.removeFromLeft (100)); for (int i = 2; i >= 0; --i) { reverbType[i].setBounds (top.removeFromRight (i == 2 ? 124 : 62)); top.removeFromRight (3); }
    auto lb = l.removeFromBottom (bars), rb = q.removeFromBottom (bars); l.removeFromTop (8); l.removeFromBottom (8); q.removeFromTop (8); q.removeFromBottom (8); repeats.setBounds (l); decayView.setBounds (q);
    auto pair = [&] (juce::Rectangle<int>& from, juce::Component* a, juce::Component* b) { auto row = from.removeFromTop (line); auto one = row.removeFromLeft ((row.getWidth() - 14) / 2); row.removeFromLeft (14); if (a) a->setBounds (fit (one)); if (b) b->setBounds (fit (row)); return std::pair { fit (one), fit (row) }; };
    auto row = pair (lb, &sync, nullptr).second; tapB.setBounds (row.removeFromRight (54)); row.removeFromRight (6); tempoRow = row; bpm.labelWidth = 48; bpm.setBounds (row); const auto first = pair (lb, &time, &feedback).first; note.setBounds (first); pair (lb, &delayMix, &ping); pair (lb, &delayLow, &delayHigh); pair (lb, &wow, nullptr);
    fileRow = fit (rb.removeFromTop (line)); auto fr = fileRow; load.setBounds (fr.removeFromRight (92)); fr.removeFromRight (4); removeB.setBounds (fr.removeFromRight (70)); fileRow = fr.withTrimmedRight (8); pair (rb, &decay, &pre); pair (rb, &reverbMix, &width); pair (rb, &reverbLow, &reverbHigh); pair (rb, &damp, nullptr);
}
void EffectsPage::paint (juce::Graphics& g)
{
    g.fillAll (theme::enamel); g.setColour (theme::enamelHi); g.fillRoundedRectangle (left.toFloat(), 4); g.fillRoundedRectangle (right.toFloat(), 4); g.setFont (theme::font (14)); g.setColour (theme::chalkDim);
    if (proc.get ("delaySync") > 0.5f && proc.tempoFromHost()) g.drawText (juce::String (proc.tempo(), 1) + " BPM from your music software", tempoRow, juce::Justification::centredLeft, true);
    const bool ir = proc.reverbSettings().type == ReverbSettings::impulse; if (isError && message.isNotEmpty()) g.setColour (juce::Colour (0xffff8f72)); const auto t = isError ? message : ! ir ? juce::String() : proc.reverb.loaded() ? proc.reverb.name() : juce::String ("No impulse response loaded"); g.drawFittedText (t, fileRow, juce::Justification::centredLeft, 1, 0.8f);
}
void EffectsPage::paintOverChildren (juce::Graphics& g) { if (over) { g.setColour (theme::blue); g.drawRect (right, 3); } }
