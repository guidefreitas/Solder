#include "PluginEditor.h"
#include "../core/Spice.h"
using namespace solder;

static const char* const inputTip = "Input trim. At 0 dB, a signal peaking at full scale hits the amp with 2 V, like a hot humbucker.";

void LoadView::refresh()
{
    const int now = juce::roundToInt (juce::jmin (9.99f, proc.slowestBlock()) * 100), n = proc.dropouts().count; if (now == percent && n == lost) return; percent = now; lost = n;
    setTooltip ("How much of the time available the slowest audio block of the last three seconds needed. At 100% the sound drops out." + (n > 0 ? "\n\nLast dropout: " + proc.dropouts().reason + "\n\nClick to reset the count." : juce::String())); repaint();
}
void LoadView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().reduced (0, 3); g.setFont (theme::font (14)); g.setColour (theme::chalkDim); g.drawText ("Load", r.removeFromLeft (32), juce::Justification::centredLeft);
    auto bar = r.removeFromLeft (52).withSizeKeepingCentre (52, 8).toFloat(); g.setColour (theme::enamelHi); g.fillRoundedRectangle (bar, 2); g.setColour (percent >= 100 ? theme::pencil : percent > 75 ? theme::amber : theme::ok); g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * (float) juce::jmin (100, percent) * 0.01f), 2);
    r.removeFromLeft (6); g.setColour (theme::chalkDim); g.drawText (juce::String (percent) + "%", r.removeFromLeft (38), juce::Justification::centredLeft); if (lost > 0) { g.setColour (theme::amber); g.drawText (juce::String (lost) + (lost == 1 ? " dropout" : " dropouts"), r, juce::Justification::centredLeft, true); }
}

SolderEditor::SolderEditor (SolderProcessor& p) : juce::AudioProcessorEditor (p), proc (p), inA (p.params, "input", inK), outA (p.params, "output", outK), load (p), amp (p), view (p), palette ([this] (PartType t) { view.beginPlacing (t); }), inspector (p, view), parts (p, view), mods (p, view), scope (p, view), cab (p), equalizer (p), effects (p), waveScope (p), wear (p), nam (p), pedals (p), guitar (p), rigs (p), tuner (p), ai (p)
{
    setLookAndFeel (&look); setWantsKeyboardFocus (true);
    const char* names[] = { "Rigs", "Guitar", "Pedals", "Amp", "Circuit", "Parts", "Cabinet", "EQ", "Effects", "NAM", "AI" };
    for (int i = 0; i < numPages; ++i) { tabs[i].setButtonText (names[i]); tabs[i].onClick = [this, i] { showPage (i); }; if (i != circuitPage) addAndMakeVisible (tabs[i]); }      // schematics open from the amp and pedals themselves
    amp.onEdit = [this] { focusOn (0); showPage (circuitPage); }; tBack.onClick = [this] { showPage (homePage()); }; tBack.setTooltip ("Back to the knobs");
    addAndMakeVisible (scopeButton); scopeButton.onClick = [this] { showScope (! waveScope.isVisible()); }; scopeButton.setTooltip ("Show the input and output waves"); addChildComponent (waveScope);
    addAndMakeVisible (tunerButton); tunerButton.onClick = [this] { showTuner (! tuner.isVisible()); }; tunerButton.setTooltip ("Tune your guitar with the sound muted (T)"); addChildComponent (tuner); tuner.onClose = [this] { showTuner (false); };
    addAndMakeVisible (ampButton); addAndMakeVisible (saveButton); addAndMakeVisible (prev); addAndMakeVisible (next);
    ampButton.onClick = [this] { if (page == rigsPage) rigMenu(); else menu (target(), &ampButton); }; saveButton.onClick = [this] { if (page == rigsPage) rigs.save (false); else save (target(), false); }; prev.onClick = [this] { if (page == rigsPage) rigs.step (-1); else step (-1); }; next.onClick = [this] { if (page == rigsPage) rigs.step (1); else step (1); };
    rigs.onPick = [this] (const RigPreset& r) { loadRig (r); }; rigs.onBack = [this] { confirmDiscardAll ([this] { proc.goBack(); view.schematicChanged (true); }); }; rigs.onMessage = [this] (const juce::String& t, bool bad) { message (t, bad); }; prev.setTooltip ("Previous"); next.setTooltip ("Next"); prev.setTitle ("Previous"); next.setTitle ("Next");
    for (auto pr : { std::tuple<juce::Slider*, juce::Label*, const char*> { &inK, &inL, "Input" }, { &outK, &outL, "Output" } }) { auto [s, l, t] = pr; s->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag); s->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0); s->setPopupDisplayEnabled (true, true, this); s->setTextValueSuffix (" dB"); s->setDoubleClickReturnValue (true, 0); s->setTitle (t); l->setText (t, juce::dontSendNotification); l->setFont (theme::font (14)); l->setColour (juce::Label::textColourId, theme::chalkDim); l->setJustificationType (juce::Justification::centredRight); addAndMakeVisible (s); addAndMakeVisible (l); }
    inK.setTooltip (inputTip); outK.setTooltip ("Output level after the cabinet.");
    quality.addItemList ({ "About 96 kHz", "2x oversampling", "4x oversampling", "8x oversampling" }, 1); quality.setTitle ("Oversampling"); quality.setTooltip ("How finely the circuit is simulated at best, saved with the project. Higher is cleaner at extreme gain and costs more CPU. Unless the quality is set to Best, Solder may use less while you play."); addAndMakeVisible (quality); qA = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.params, "quality", quality);
    { juce::StringArray m; for (auto& n : QualityMode::names()) m.add ("Quality: " + n); mode.addItemList (m, 1); } mode.setTitle ("Quality"); mode.setSelectedId (proc.qualityMode() + 1, juce::dontSendNotification); mode.onChange = [this] { proc.setQualityMode (mode.getSelectedId() - 1); };
    mode.setTooltip ("For this computer, not saved with the project. Files are always rendered at Best.\n\nAuto: the best this computer can keep up with. Uses a lighter simulation when the load gets close to the limit.\nEco: always the lightest. For Low Power Mode or many tracks.\nNormal: about 96 kHz at most, with split simulation where the amp has it.\nBest: always the full simulation the project asks for."); addAndMakeVisible (mode); addAndMakeVisible (load);
    addAndMakeVisible (amp); addChildComponent (circuit); addChildComponent (cab); addChildComponent (equalizer); addChildComponent (effects); addChildComponent (parts2); parts2.addAndMakeVisible (wear); addChildComponent (nam); addChildComponent (pedals); addChildComponent (guitar); addChildComponent (rigs); addChildComponent (ai); ai.onPlay = [this] (const Schematic& s, CircuitSlot::Kind k) { playDesigned (s, k); };
    for (auto* c : { &focusC, &focusP }) { c->setTitle ("Circuit to show"); c->setTooltip ("Which circuit to show: the amp, one of the pedals or a unit in the effects rack"); c->onChange = [this, c] { if (c->getSelectedId() > 0) focusOn (c->getSelectedId() - 1); }; } circuit.addAndMakeVisible (focusC); parts2.addAndMakeVisible (focusP);
    for (int i = 0; i < SolderProcessor::numPedals; ++i) { auto& b = pedals.box (i); b.onMenu = [this] (int n, juce::Component* c) { menu (proc.pedal (n), c); }; b.onEdit = [this] (int n) { focusOn (n + 1); showPage (circuitPage); }; b.onMove = [this] (int n) { proc.swapPedals (n, n + 1); }; b.onRemove = [this] (int n) { confirmDiscard (proc.pedal (n), [this, n] { if (proc.focused() == n + 1) focusOn (0); proc.pedal (n).clear(); }); }; }
    effects.onMenu = [this] (int fx, juce::Component* c) { menu (proc.gear (fx), c); }; effects.onEdit = [this] (int fx) { focusOn (SolderProcessor::slotOf (fx)); showPage (circuitPage); }; effects.onRemove = [this] (int fx) { confirmDiscard (proc.gear (fx), [this, fx] { if (proc.focused() == SolderProcessor::slotOf (fx)) focusOn (0); proc.takeFromRack (fx); }); };
    effects.onChoose = [this] (int fx, int i) { auto& t = proc.gear (fx); confirmDiscard (t, [this, &t, i] { put (t, SolderProcessor::factoryFor (t)[(size_t) i].amp, false); }); };
    wear.onShowPart = [this] (const juce::String& n) { const int i = proc.edit().schematic().findPart (n.toStdString()); if (i >= 0) { showPage (circuitPage); view.selectPart (i, true); } };
    const char* ln[] = { "Circuit", "NAM", "Difference" }; for (int i = 0; i < 3; ++i) { listenB[i].setButtonText (ln[i]); listenB[i].onClick = [this, i] { nam.setListen (i); }; addChildComponent (listenB[i]); } nam.onChange = [this] { const bool was = listenB[0].isVisible(); for (int i = 0; i < 3; ++i) { listenB[i].setVisible (proc.nam.loaded()); listenB[i].setToggleState (proc.nam.listen.load() == i, juce::dontSendNotification); } if (was != proc.nam.loaded()) resized(); }; nam.onChange();
    for (auto* c : std::initializer_list<juce::Component*> { &view, &palette, &inspector, &parts, &mods, &scope, &tBack, &tWire, &tUndo, &tRedo, &tFit, &tVolts, &problems }) circuit.addAndMakeVisible (c);
    const char* sn[] = { "Details", "Parts list", "Mods" }; for (int i = 0; i < 3; ++i) { sideTabs[i].setButtonText (sn[i]); sideTabs[i].onClick = [this, i] { showSide (i); }; circuit.addAndMakeVisible (sideTabs[i]); } showSide (details); amp.onMods = [this] { focusOn (0); showPage (circuitPage); showSide (modsSide); };
    tWire.setTooltip ("Draw wires (W). Click to start, click to turn a corner, finish on a pin or wire."); tUndo.setTooltip ("Undo (Cmd/Ctrl-Z)"); tRedo.setTooltip ("Redo (Cmd/Ctrl-Shift-Z)"); tFit.setTooltip ("Fit the drawing in the window (0)"); tVolts.setTooltip ("Show the live average voltage of every net");
    tWire.onClick = [this] { view.setWireTool (! view.wireTool()); }; tUndo.onClick = [this] { if (proc.edit().undo()) view.sync(); }; tRedo.onClick = [this] { if (proc.edit().redo()) view.sync(); }; tFit.onClick = [this] { view.zoomToFit(); }; tVolts.setToggleState (true, juce::dontSendNotification); tVolts.onClick = [this] { view.showVoltages = ! view.showVoltages; tVolts.setToggleState (view.showVoltages, juce::dontSendNotification); view.repaint(); };
    view.onToolChange = [this] { tWire.setToggleState (view.wireTool(), juce::dontSendNotification); }; view.onSelection = [this] { inspector.refresh(); if (side == 1) parts.refresh(); const bool s = view.selectedNet() > 0; if (s != scope.isVisible()) { scope.setVisible (s); resized(); } }; scope.setVisible (false);
    problems.setMultiLine (true); problems.setReadOnly (true); problems.setCaretVisible (false); problems.setFont (theme::font (14)); problems.setColour (juce::TextEditor::backgroundColourId, theme::enamelLo); problems.setTitle ("Problems");
    proc.addChangeListener (this); showPage (ampPage); changeListenerCallback (nullptr); startTimerHz (20);
    setResizable (true, true); setResizeLimits (900, 560, 2400, 1600); setSize (1180, 740);
}
SolderEditor::~SolderEditor() { for (int fx = SolderProcessor::plugin1Fx; fx < SolderProcessor::numEffects; ++fx) proc.plugin (fx).showWindow (false); proc.amp().audition (nullptr); proc.edit().engine.probeNode = 0; proc.removeChangeListener (this); setLookAndFeel (nullptr); }

void SolderEditor::showPage (int i) { showTuner (false); page = i; if (i != circuitPage) proc.amp().audition (nullptr); juce::Component* pages[] = { &rigs, &guitar, &pedals, &amp, &circuit, &parts2, &cab, &equalizer, &effects, &nam, &ai }; for (int k = 0; k < numPages; ++k) { pages[k]->setVisible (k == i); } if (i == rigsPage) rigs.refresh(); refreshFocus(); if (i == circuitPage) view.grabKeyboardFocus(); }
int SolderEditor::homePage() const { return proc.focused() >= SolderProcessor::rackSlot ? (int) effectsPage : proc.focused() > 0 ? (int) pedalsPage : (int) ampPage; }        // where a circuit's knobs are
CircuitSlot& SolderEditor::target() { return page == circuitPage || page == partsPage ? proc.edit() : proc.amp(); }
void SolderEditor::showSide (int i)
{
    side = i; for (int k = 0; k < 3; ++k) sideTabs[k].setToggleState (k == i, juce::dontSendNotification); inspector.setVisible (i == details); parts.setVisible (i == partsList); mods.setVisible (i == modsSide);
    if (i != modsSide) proc.amp().audition (nullptr); if (i == partsList) parts.refresh(); if (i == modsSide) mods.refresh();
}
void SolderEditor::focusOn (int s) { if (s > 0) proc.amp().audition (nullptr); proc.setFocus (s); refreshFocus(); }
void SolderEditor::refreshFocus()
{
    const int lit = page != circuitPage ? page : homePage(); for (int k = 0; k < numPages; ++k) tabs[k].setToggleState (k == lit, juce::dontSendNotification);        // a schematic belongs to the page it opened from
    tBack.setButtonText (homePage() == effectsPage ? "< Effects" : homePage() == pedalsPage ? "< Pedals" : "< Amp");
    // The name at the top is always the circuit, or on its page the rig, that Save, the arrows and the menu act on
    ampButton.setButtonText (page == rigsPage ? (proc.rigId().isEmpty() ? juce::String ("Choose a rig") : proc.rigTitle()) : target().title() + (target().modified ? " (edited)" : ""));
    juce::StringArray names; names.add ("Amp: " + proc.amp().title()); for (int i = 0; i < SolderProcessor::numPedals; ++i) names.add (proc.pedal (i).loaded() ? "Pedal " + juce::String (i + 1) + ": " + proc.pedal (i).title() : juce::String()); for (int i = SolderProcessor::rackSlot; i < SolderProcessor::numSlots; ++i) names.add (proc.slot (i).loaded() ? "Effects rack: " + proc.slot (i).title() : juce::String());
    for (auto* c : { &focusC, &focusP }) { juce::StringArray have; for (int k = 0; k < c->getNumItems(); ++k) have.add (juce::String (c->getItemId (k)) + c->getItemText (k)); juce::StringArray want; for (int k = 0; k < names.size(); ++k) if (names[k].isNotEmpty()) want.add (juce::String (k + 1) + names[k]); if (have != want) { c->clear (juce::dontSendNotification); for (int k = 0; k < names.size(); ++k) if (names[k].isNotEmpty()) c->addItem (names[k], k + 1); } c->setSelectedId (proc.focused() + 1, juce::dontSendNotification); }
    if (proc.focused() != lastFocus) { lastFocus = proc.focused(); view.schematicChanged (true); }
}
void SolderEditor::showTuner (bool on) { if (on == tuner.isVisible()) return; tuner.open (on); tunerButton.setToggleState (on, juce::dontSendNotification); if (! on && isShowing()) { if (page == circuitPage) view.grabKeyboardFocus(); else grabKeyboardFocus(); } }
void SolderEditor::showScope (bool on) { waveScope.setVisible (on); scopeButton.setToggleState (on, juce::dontSendNotification); resized(); repaint(); }
void SolderEditor::message (const juce::String& m, bool err) { status = m; statusError = err; statusTicks = err ? 160 : 70; repaint (statusArea); }

void SolderEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    refreshFocus(); view.sync(); pedals.refresh(); guitar.refresh(); if (rigs.isVisible()) rigs.refresh(); amp.rebuild(); inspector.refresh(); cab.refresh(); equalizer.refresh(); effects.refresh(); wear.refresh(); nam.refresh(); nam.onChange(); if (side == partsList) parts.refresh(); if (side == modsSide) mods.refresh(); tUndo.setEnabled (proc.edit().canUndo()); tRedo.setEnabled (proc.edit().canRedo());
    juce::String t; int errs = 0, warns = 0; auto list = proc.edit().engine.diagnostics(); std::stable_sort (list.begin(), list.end(), [] (auto& a, auto& b) { return a.error && ! b.error; }); for (auto& d : list) { if (d.error) ++errs; else ++warns; t << (d.error ? "Problem" : "Note") << (d.part.empty() ? juce::String() : " with " + juce::String::fromUTF8 (d.part.c_str())) << ": " << juce::String::fromUTF8 (d.message.c_str()) << "\n"; }
    if (errs) t = "You're still hearing the last working version.\n" + t; if (t.isEmpty()) t = "No problems found."; if (problems.getText() != t) { problems.setColour (juce::TextEditor::textColourId, errs ? juce::Colour (0xffff8f72) : theme::chalkDim); problems.setText (t, false); problems.applyColourToAllText (errs ? juce::Colour (0xffff8f72) : theme::chalkDim); }
    juce::ignoreUnused (warns);
}
void SolderEditor::timerCallback()
{
    auto fall = [] (float& l, std::atomic<float>& p) { l = juce::jmax (l * 0.86f, p.exchange (0.0f)); }; const float in = proc.inPeak.load(); fall (inLevel, proc.inPeak); fall (outLevel, proc.outPeak); const float raw = proc.rawPeak.exchange (0.0f); if (pedals.isShowing()) pedals.setGuitar (in * SolderProcessor::inputVolts, raw);
    if (const bool manual = ! proc.autoLevelOn(); manual != inK.isEnabled()) { inK.setEnabled (manual); inL.setEnabled (manual); inK.setTooltip (manual ? inputTip : "The automatic input level on the Pedals page is setting this. Switch it off there to use this knob."); }
    repaint (meterIn); repaint (meterOut); repaint (statusArea); load.refresh(); if (mode.getSelectedId() != proc.qualityMode() + 1 && ! mode.isPopupActive()) mode.setSelectedId (proc.qualityMode() + 1, juce::dontSendNotification);
    if (statusTicks > 0 && --statusTicks == 0) status.clear();
}
bool SolderEditor::keyPressed (const juce::KeyPress& k)
{
    if (k.getModifiers().isCommandDown()) { const int c = juce::CharacterFunctions::toLowerCase ((juce::juce_wchar) k.getKeyCode()); if (c == 's' && page == rigsPage) { rigs.save (k.getModifiers().isShiftDown()); return true; } if (c == 'r' && ! k.getModifiers().isShiftDown()) { showPage (rigsPage); return true; } if (c == 's') { save (target(), k.getModifiers().isShiftDown()); return true; } if (c == 'e') { if (page == ampPage) focusOn (0); if (page == effectsPage && proc.compressor().loaded()) focusOn (SolderProcessor::rackSlot); showPage (page == circuitPage ? homePage() : circuitPage); return true; } if (c >= '1' && c <= '8') { const int p[] = { pedalsPage, ampPage, partsPage, cabPage, eqPage, effectsPage, namPageIndex, guitarPage }; showPage (p[c - '1']); return true; } }
    if (k == juce::KeyPress::escapeKey && tuner.isVisible()) { showTuner (false); return true; }
    if (! k.getModifiers().isAnyModifierKeyDown() && juce::CharacterFunctions::toLowerCase ((juce::juce_wchar) k.getKeyCode()) == 't') { showTuner (! tuner.isVisible()); return true; }
    if (k.getModifiers().isAnyModifierKeyDown() == false && juce::CharacterFunctions::toLowerCase ((juce::juce_wchar) k.getKeyCode()) == 'b' && proc.nam.loaded()) { nam.setListen (proc.nam.listen.load() == NamPlayer::circuit ? NamPlayer::model : NamPlayer::circuit); return true; }
    return false;
}
void SolderEditor::put (CircuitSlot& t, const Schematic& s, bool isNew) { t.setSchematic (s, CircuitSlot::newAmp); t.file = juce::File(); t.modified = isNew; if (t.on != nullptr) t.on->setValueNotifyingHost (1.0f); if (&t == &proc.edit()) view.schematicChanged (true); changeListenerCallback (nullptr); }
void SolderEditor::loadPedal (int n, const Schematic& s, bool isNew) { put (proc.pedal (n), s, isNew); }
void SolderEditor::confirmDiscard (CircuitSlot& t, std::function<void()> go)
{
    if (! t.loaded() || ! t.modified) { go(); return; }
    juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle ("Discard your changes?").withMessage ("\"" + t.title() + "\" has edits that haven't been saved.").withButton ("Discard", 1).withButton ("Keep editing", 0).withAssociatedComponent (this).withIconType (juce::MessageBoxIconType::NoIcon), [go, s = juce::Component::SafePointer<SolderEditor> (this)] (int r) { if (r == 1 && s) go(); });
}
void SolderEditor::open (CircuitSlot& t, const juce::File& f) { confirmDiscard (t, [this, &t, f] { const auto r = t.load (f); if (r.failed()) message (r.getErrorMessage(), true); else if (t.on != nullptr) t.on->setValueNotifyingHost (1.0f); if (&t == &proc.edit()) view.schematicChanged (true); changeListenerCallback (nullptr); }); }
void SolderEditor::confirmDiscardAll (std::function<void()> go)
{
    juce::StringArray names; for (int i = 0; i < SolderProcessor::numSlots; ++i) if (auto& t = proc.slot (i); t.loaded() && t.modified) names.add ("\"" + t.title() + "\""); if (names.isEmpty()) { go(); return; }
    juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle ("Leave your changed circuit?").withMessage (names.joinIntoString (" and ") + (names.size() == 1 ? " has edits" : " have edits") + " that haven't been saved.").withButton ("Leave it", 1).withButton ("Stay here", 0).withAssociatedComponent (this).withIconType (juce::MessageBoxIconType::NoIcon), [go, s = juce::Component::SafePointer<SolderEditor> (this)] (int r) { if (r == 1 && s) go(); });
}
void SolderEditor::loadRig (const RigPreset& r) { confirmDiscardAll ([this, r] { const auto e = proc.loadRig (r); if (e.failed()) message (e.getErrorMessage(), true); view.schematicChanged (true); changeListenerCallback (nullptr); }); }
void SolderEditor::rigMenu()
{
    juce::PopupMenu m; const auto all = rigs.library().all(); for (auto& g : RigPreset::groups()) { bool any = false; for (size_t i = 0; i < all.size(); ++i) if (all[i].readyMade() && all[i].group == g) { if (! std::exchange (any, true)) m.addSectionHeader (g); m.addItem ((int) i + 1, all[i].name, true, all[i].id() == proc.rigId()); } }
    if (! rigs.library().saved().empty()) { m.addSectionHeader ("Yours"); for (size_t i = 0; i < all.size(); ++i) if (! all[i].readyMade()) m.addItem ((int) i + 1, all[i].name, true, all[i].id() == proc.rigId()); }
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (ampButton), [this, all] (int r) { if (r > 0) loadRig (all[(size_t) r - 1]); });
}
void SolderEditor::openFile (const juce::File& f)
{
    if (f.hasFileExtension (RigPreset::ending)) { RigPreset r; if (const auto e = RigPreset::read (f, r); e.failed()) message (e.getErrorMessage(), true); else { showPage (rigsPage); loadRig (r); } return; }
    Schematic s; const auto r = CircuitSlot::read (f, s); if (r.failed()) { message (r.getErrorMessage(), true); return; }
    if (s.rack) { showPage (effectsPage); const int fx = SolderProcessor::effectFor (s); if (! proc.inRack (fx)) proc.addToRack (fx, 0); open (proc.gear (fx), f); return; }
    if (! s.pedal) { open (proc.amp(), f); return; }
    int n = target().isPedal() ? target().index - 1 : -1; for (int i = 0; n < 0 && i < SolderProcessor::numPedals; ++i) if (! proc.pedal (i).loaded()) n = i;
    if (n < 0) { message ("All three pedal positions are in use. Remove one first.", true); showPage (pedalsPage); return; }
    open (proc.pedal (n), f); if (page != circuitPage && page != partsPage) showPage (pedalsPage);
}
static std::vector<juce::File> userFiles (CircuitSlot::Kind k) { std::vector<juce::File> v; for (auto& f : SolderProcessor::userFolder (k).findChildFiles (juce::File::findFiles, false, "*.solder")) v.push_back (f); std::sort (v.begin(), v.end(), [] (auto& a, auto& b) { return a.getFileName().compareNatural (b.getFileName()) < 0; }); return v; }
static const std::vector<SolderProcessor::Factory>& factory (const CircuitSlot& t) { return SolderProcessor::factoryFor (t); }
static juce::String kindName (const CircuitSlot& t) { static const char* const units[] = { "compressor", "delay", "reverb", "leveler", "tube EQ", "limiter", "tape echo" }; return t.isPedal() ? "pedal" : t.isRack() ? units[SolderProcessor::effectIn (t.index)] : "amp"; }
void SolderEditor::step (int d)
{
    auto& t = target(); auto& f = factory (t); const auto u = userFiles (t.kind); const int n = (int) (f.size() + u.size()); int cur = 0; for (size_t i = 0; i < f.size(); ++i) if (f[i].amp.title == t.schematic().title) cur = (int) i; for (size_t i = 0; i < u.size(); ++i) if (u[i] == t.file) cur = (int) (f.size() + i);
    const int i = (cur + d + n) % n; if (i < (int) f.size()) confirmDiscard (t, [this, i, &t, &f] { put (t, f[(size_t) i].amp, false); }); else open (t, u[(size_t) i - f.size()]);
}
void SolderEditor::menu (CircuitSlot& t, juce::Component* at)
{
    const bool ped = t.isPedal(), there = t.loaded(); const juce::String kind = kindName (t); juce::PopupMenu m; auto& f = factory (t); m.addSectionHeader (ped ? "Pedals" : t.isRack() ? (t.index == SolderProcessor::slotOf (SolderProcessor::tapeFx) ? "Tape echoes" : t.index == SolderProcessor::slotOf (SolderProcessor::equalizerFx) ? "Equalizers" : "Compressors") : "Amps");
    for (size_t i = 0; i < f.size(); ++i) if (! (ped && i + 1 == f.size())) m.addItem (100 + (int) i, f[i].name, true, there && f[i].amp.title == t.schematic().title && t.file == juce::File());
    const auto u = userFiles (t.kind); if (! u.empty()) { m.addSectionHeader (t.isRack() ? "Your studio gear" : "Your " + kind + "s"); for (size_t i = 0; i < u.size() && i < 500; ++i) m.addItem (1000 + (int) i, u[i].getFileNameWithoutExtension(), true, u[i] == t.file); }
    m.addSeparator(); if (ped) m.addItem (6, "New pedal from the starter circuit"); m.addItem (1, "New empty " + kind); m.addItem (7, "Design a new " + juce::String (t.isRack() ? "unit" : kind) + " with AI..."); m.addItem (2, "Open " + kind + " file..."); m.addItem (3, "Save", there); m.addItem (4, "Save as...", there); m.addItem (5, "Export SPICE netlist...", there);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (at), [this, u, &t, kind] (int r) {
        auto fresh = [this, &t] (const Schematic& s) { confirmDiscard (t, [this, &t, s] { put (t, s, true); focusOn (t.index); showPage (circuitPage); }); };
        if (r >= 1000) open (t, u[(size_t) r - 1000]); else if (r >= 100) confirmDiscard (t, [this, r, &t] { put (t, factory (t)[(size_t) r - 100].amp, false); });
        else if (r == 6) { auto s = SolderProcessor::factoryPedals().back().amp; s.title = "My pedal"; fresh (s); }
        else if (r == 1) { Schematic s; s.title = ("My " + kind).toStdString(); s.pedal = t.isPedal(); s.rack = t.isRack(); fresh (s); }
        else if (r == 2) { chooser = std::make_unique<juce::FileChooser> ("Open " + kind, SolderProcessor::userFolder (t.kind), "*.solder"); chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this, &t] (auto& c) { if (c.getResult().existsAsFile()) open (t, c.getResult()); }); }
        else if (r == 7) { ai.setKind (t.kind); showPage (aiPage); }
        else if (r == 3) save (t, false); else if (r == 4) save (t, true); else if (r == 5) exportSpiceFile (t); });
}
void SolderEditor::playDesigned (const Schematic& s, CircuitSlot::Kind k)
{
    auto into = [this, s] (CircuitSlot& t, int p) { confirmDiscard (t, [this, s, &t, p] { put (t, s, true); focusOn (t.index); showPage (p); message ("Save it if you want to keep it", false); }); };
    if (k == CircuitSlot::ampKind) { into (proc.amp(), ampPage); return; } if (k == CircuitSlot::rackKind) { if (! proc.inRack (SolderProcessor::compressorFx)) proc.addToRack (SolderProcessor::compressorFx, 0); into (proc.compressor(), effectsPage); return; }
    for (int i = 0; i < SolderProcessor::numPedals; ++i) if (! proc.pedal (i).loaded() || proc.pedal (i).schematic().title == s.title) { into (proc.pedal (i), pedalsPage); return; }       // a free place, or where an earlier version of it is
    juce::PopupMenu m; m.addSectionHeader ("Replace which pedal?"); for (int i = 0; i < SolderProcessor::numPedals; ++i) m.addItem (i + 1, juce::String (i + 1) + ": " + proc.pedal (i).title()); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (ai), [this, into] (int r) { if (r > 0) into (proc.pedal (r - 1), pedalsPage); });
}
void SolderEditor::save (CircuitSlot& t, bool as)
{
    if (! t.loaded()) return;
    if (! as && t.file != juce::File()) { const auto r = proc.saveSlot (t, t.file); message (r.wasOk() ? "Saved " + t.file.getFileName() : r.getErrorMessage(), r.failed()); return; }
    const auto folder = SolderProcessor::userFolder (t.kind); folder.createDirectory(); auto nm = juce::File::createLegalFileName (t.title()); if (nm.isEmpty()) nm = "My " + kindName (t);
    chooser = std::make_unique<juce::FileChooser> ("Save " + kindName (t), folder.getChildFile (nm + ".solder"), "*.solder"); chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting, [this, &t] (auto& c) { auto f = c.getResult(); if (f == juce::File()) return; f = withEnding (f, "solder"); const auto r = proc.saveSlot (t, f); message (r.wasOk() ? "Saved " + f.getFileName() : r.getErrorMessage(), r.failed()); });
}
void SolderEditor::exportSpiceFile (CircuitSlot& t)
{
    chooser = std::make_unique<juce::FileChooser> ("Export SPICE netlist", SolderProcessor::userFolder (CircuitSlot::ampKind).getParentDirectory().getChildFile (juce::File::createLegalFileName (t.title()) + ".cir"), "*.cir");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting, [this, &t] (auto& c) { const auto f = c.getResult(); if (f == juce::File()) return; SpiceOptions o; o.analysis = ".tran 10u 3 2.9 10u"; const bool ok = f.replaceWithText (juce::String::fromUTF8 (exportSpice (applyUnit (t.schematicWithKnobs()), o).c_str()), false, false, "\n"); message (ok ? "Exported " + f.getFileName() : "Couldn't write " + f.getFullPathName(), ! ok); });
}

void SolderEditor::resized()
{
    auto r = getLocalBounds(); auto top = r.removeFromTop (52).reduced (12, 10); top.removeFromLeft (84);
    const int W = getWidth(); const bool narrow = W < 1130;
    prev.setBounds (top.removeFromLeft (26)); top.removeFromLeft (4); ampButton.setBounds (top.removeFromLeft (juce::jlimit (130, 300, W / 7))); top.removeFromLeft (4); next.setBounds (top.removeFromLeft (26)); top.removeFromLeft (6); saveButton.setBounds (top.removeFromLeft (48)); top.removeFromLeft (10);
    auto meterBox = [&] { return narrow ? juce::Rectangle<int>() : top.removeFromRight (48).withSizeKeepingCentre (44, 8); }; for (auto* l : { &inL, &outL }) l->setVisible (! narrow);       // the knobs' tips say which is which
    meterOut = meterBox(); outK.setBounds (top.removeFromRight (40).expanded (0, 5)); outL.setBounds (narrow ? juce::Rectangle<int>() : top.removeFromRight (52)); top.removeFromRight (4); meterIn = meterBox(); inK.setBounds (top.removeFromRight (40).expanded (0, 5)); inL.setBounds (narrow ? juce::Rectangle<int>() : top.removeFromRight (44)); top.removeFromRight (6);
    // The pages share what's left, by the length of their names
    int letters = 0, pages = 0; for (int i = 0; i < numPages; ++i) if (i != circuitPage) { letters += tabs[i].getButtonText().length() + 3; ++pages; }
    const float each = juce::jmin (9.5f, (float) (top.getWidth() - 2 * pages) / (float) letters); for (int i = 0; i < numPages; ++i) if (i != circuitPage) { tabs[i].setBounds (top.removeFromLeft ((int) (each * (float) (tabs[i].getButtonText().length() + 3)))); top.removeFromLeft (2); }
    auto bot = r.removeFromBottom (26); quality.setBounds (bot.removeFromRight (150).reduced (2)); mode.setBounds (bot.removeFromRight (136).reduced (2)); scopeButton.setBounds (bot.removeFromRight (70).reduced (2)); tunerButton.setBounds (bot.removeFromRight (64).reduced (2)); bot.removeFromRight (10); load.setBounds (bot.removeFromRight (proc.nam.loaded() && narrow ? 132 : 204)); bot.removeFromRight (6); if (proc.nam.loaded()) for (int k = 2; k >= 0; --k) listenB[k].setBounds (bot.removeFromRight (74).reduced (1, 3)); statusArea = bot; if (waveScope.isVisible()) waveScope.setBounds (r.removeFromBottom (juce::jlimit (150, 260, getHeight() * 26 / 100))); amp.setBounds (r); cab.setBounds (r); equalizer.setBounds (r); effects.setBounds (r); circuit.setBounds (r); parts2.setBounds (r); nam.setBounds (r); pedals.setBounds (r); guitar.setBounds (r); rigs.setBounds (r); ai.setBounds (r); tuner.setBounds (r); wear.setBounds (parts2.getLocalBounds()); focusP.setBounds (24, 14, 300, 26);
    auto c = circuit.getLocalBounds(); palette.setBounds (c.removeFromLeft (150).withTrimmedLeft (8).withTrimmedTop (4)); auto right = c.removeFromRight (290); auto st = right.removeFromTop (32).reduced (8, 3); for (int k = 0; k < 3; ++k) { sideTabs[k].setBounds (st.removeFromLeft ((st.getWidth() - 2 * (2 - k)) / (3 - k))); st.removeFromLeft (2); } auto pr = right.removeFromBottom (96); problems.setBounds (pr.reduced (8, 6)); inspector.setBounds (right); parts.setBounds (right.reduced (8, 4)); mods.setBounds (right);
    auto bar = c.removeFromTop (32).reduced (4, 3); for (auto* b : { &tBack, &tWire, &tUndo, &tRedo, &tFit, &tVolts }) { b->setBounds (bar.removeFromLeft (b == &tVolts || b == &tBack ? 74 : c.getWidth() < 600 ? 44 : 60)); bar.removeFromLeft (b == &tBack ? 12 : 4); } focusC.setBounds (bar.removeFromRight (juce::jmin (260, bar.getWidth())));
    if (scope.isVisible()) { scope.setBounds (c.removeFromBottom (juce::jlimit (100, 170, getHeight() / 5))); c.removeFromBottom (4); } view.setBounds (c);
}
void SolderEditor::paint (juce::Graphics& g)
{
    g.fillAll (theme::enamel); g.setColour (theme::enamelLo); g.fillRect (0, 0, getWidth(), 52); g.setColour (theme::line); g.drawHorizontalLine (52, 0, (float) getWidth());
    g.setColour (theme::chalk); g.setFont (theme::font (26, 600)); g.drawText ("Solder", 16, 10, 80, 32, juce::Justification::centredLeft);
    auto meter = [&] (juce::Rectangle<int> b, float l) { if (b.isEmpty()) return; const float db = juce::Decibels::gainToDecibels (l, -60.0f), f = juce::jlimit (0.0f, 1.0f, (db + 60) / 60); g.setColour (theme::enamelHi); g.fillRoundedRectangle (b.toFloat(), 2); g.setColour (l >= 1.0f ? theme::pencil : (db > -6 ? theme::amber : theme::ok)); g.fillRoundedRectangle (b.toFloat().withWidth ((float) b.getWidth() * f), 2); };
    meter (meterIn, inLevel); meter (meterOut, outLevel);
    g.setFont (theme::font (14)); auto s = statusArea.reduced (14, 0); juce::String t = status; g.setColour (statusError && status.isNotEmpty() ? juce::Colour (0xffff8f72) : theme::chalkDim);
    if (const auto& d = proc.dropouts(); t.isEmpty() && d.count > 0 && juce::Time::getMillisecondCounter() - d.last < 12000) { t = d.reason; g.setColour (theme::amber); }
    if (t.isEmpty()) { auto r = proc.amp().engine.current(); auto& e = target(); const auto& un = e.schematic().unit; bool building = false; float cpu = 0; for (int i = 0; i < SolderProcessor::numSlots; ++i) { auto& q = proc.slot (i); building |= q.loaded() && q.engine.isBuilding(); if (q.loaded()) cpu += q.engine.cpuLoad.load(); }
        const juce::String who = un.active() ? "Unit " + juce::String (un.number) + ", " : juce::String(); if (building) t = "Warming up..."; else if (r != nullptr) t = who + (who.isEmpty() ? "Simulating at " : "simulating at ") + juce::String (r->internalRate() / 1000.0, 1) + " kHz" + (r->isSplit() ? " in two halves" : "") + (proc.stepsDown() > 0 ? " (reduced by Auto), " : ", ") + juce::String (juce::roundToInt (cpu * 100)) + "% of one CPU core"; else t = "Audio is stopped"; }
    g.drawFittedText (t, s, juce::Justification::centredLeft, 1, 0.8f);
}
