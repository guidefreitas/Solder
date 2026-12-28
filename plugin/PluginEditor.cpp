#include "PluginEditor.h"
#include "../core/Spice.h"
using namespace solder;

SolderEditor::SolderEditor (SolderProcessor& p) : juce::AudioProcessorEditor (p), proc (p), inA (p.params, "input", inK), outA (p.params, "output", outK), amp (p), view (p), palette ([this] (PartType t) { view.beginPlacing (t); }), inspector (p, view), parts (p, view), scope (p, view), cab (p), waveScope (p), wear (p), nam (p)
{
    setLookAndFeel (&look); setWantsKeyboardFocus (true);
    const char* names[] = { "Amp", "Circuit", "Parts", "Cabinet", "NAM" };
    for (int i = 0; i < 5; ++i) { tabs[i].setButtonText (names[i]); tabs[i].onClick = [this, i] { showPage (i); }; addAndMakeVisible (tabs[i]); }
    addAndMakeVisible (scopeButton); scopeButton.onClick = [this] { showScope (! waveScope.isVisible()); }; scopeButton.setTooltip ("Show the input and output waves"); addChildComponent (waveScope);
    addAndMakeVisible (ampButton); addAndMakeVisible (saveButton); addAndMakeVisible (prev); addAndMakeVisible (next);
    ampButton.onClick = [this] { ampMenu(); }; saveButton.onClick = [this] { save (false); }; prev.onClick = [this] { stepAmp (-1); }; next.onClick = [this] { stepAmp (1); }; prev.setTooltip ("Previous amp"); next.setTooltip ("Next amp"); prev.setTitle ("Previous amp"); next.setTitle ("Next amp");
    for (auto pr : { std::tuple<juce::Slider*, juce::Label*, const char*> { &inK, &inL, "Input" }, { &outK, &outL, "Output" } }) { auto [s, l, t] = pr; s->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag); s->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0); s->setPopupDisplayEnabled (true, true, this); s->setTextValueSuffix (" dB"); s->setDoubleClickReturnValue (true, 0); s->setTitle (t); l->setText (t, juce::dontSendNotification); l->setFont (theme::font (14)); l->setColour (juce::Label::textColourId, theme::chalkDim); l->setJustificationType (juce::Justification::centredRight); addAndMakeVisible (s); addAndMakeVisible (l); }
    inK.setTooltip ("Input trim. At 0 dB, a signal peaking at full scale hits the amp with 2 V, like a hot humbucker."); outK.setTooltip ("Output level after the cabinet.");
    quality.addItemList ({ "Auto (about 96 kHz)", "2x oversampling", "4x oversampling", "8x oversampling" }, 1); quality.setTitle ("Oversampling"); quality.setTooltip ("How finely the circuit is simulated. Higher is cleaner at extreme gain and costs more CPU."); addAndMakeVisible (quality); qA = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.params, "quality", quality);
    addAndMakeVisible (amp); addChildComponent (circuit); addChildComponent (cab); addChildComponent (wear); addChildComponent (nam);
    wear.onShowPart = [this] (const juce::String& n) { const int i = proc.schematic().findPart (n.toStdString()); if (i >= 0) { showPage (1); view.selectPart (i, true); } };
    const char* ln[] = { "Circuit", "NAM", "Difference" }; for (int i = 0; i < 3; ++i) { listenB[i].setButtonText (ln[i]); listenB[i].onClick = [this, i] { nam.setListen (i); }; addChildComponent (listenB[i]); } nam.onChange = [this] { for (int i = 0; i < 3; ++i) { listenB[i].setVisible (proc.nam.loaded()); listenB[i].setToggleState (proc.nam.listen.load() == i, juce::dontSendNotification); } }; nam.onChange();
    for (auto* c : std::initializer_list<juce::Component*> { &view, &palette, &inspector, &parts, &scope, &tWire, &tUndo, &tRedo, &tFit, &tVolts, &problems }) circuit.addAndMakeVisible (c);
    const char* sn[] = { "Details", "Parts list" }; for (int i = 0; i < 2; ++i) { sideTabs[i].setButtonText (sn[i]); sideTabs[i].onClick = [this, i] { side = i; sideTabs[0].setToggleState (i == 0, juce::dontSendNotification); sideTabs[1].setToggleState (i == 1, juce::dontSendNotification); inspector.setVisible (i == 0); parts.setVisible (i == 1); if (i == 1) parts.refresh(); }; circuit.addAndMakeVisible (sideTabs[i]); } sideTabs[0].setToggleState (true, juce::dontSendNotification); parts.setVisible (false);
    tWire.setTooltip ("Draw wires (W). Click to start, click to turn a corner, finish on a pin or wire."); tUndo.setTooltip ("Undo (Cmd/Ctrl-Z)"); tRedo.setTooltip ("Redo (Cmd/Ctrl-Shift-Z)"); tFit.setTooltip ("Fit the drawing in the window (0)"); tVolts.setTooltip ("Show the live average voltage of every net");
    tWire.onClick = [this] { view.setWireTool (! view.wireTool()); }; tUndo.onClick = [this] { if (proc.undo()) { view.schematicChanged (false); inspector.refresh(); } }; tRedo.onClick = [this] { if (proc.redo()) { view.schematicChanged (false); inspector.refresh(); } }; tFit.onClick = [this] { view.zoomToFit(); }; tVolts.setToggleState (true, juce::dontSendNotification); tVolts.onClick = [this] { view.showVoltages = ! view.showVoltages; tVolts.setToggleState (view.showVoltages, juce::dontSendNotification); view.repaint(); };
    view.onToolChange = [this] { tWire.setToggleState (view.wireTool(), juce::dontSendNotification); }; view.onSelection = [this] { inspector.refresh(); if (side == 1) parts.refresh(); const bool s = view.selectedNet() > 0; if (s != scope.isVisible()) { scope.setVisible (s); resized(); } }; scope.setVisible (false);
    problems.setMultiLine (true); problems.setReadOnly (true); problems.setCaretVisible (false); problems.setFont (theme::font (14)); problems.setColour (juce::TextEditor::backgroundColourId, theme::enamelLo); problems.setTitle ("Problems");
    proc.addChangeListener (this); lastTitle = proc.schematic().title; showPage (0); changeListenerCallback (nullptr); startTimerHz (20);
    setResizable (true, true); setResizeLimits (900, 560, 2400, 1600); setSize (1180, 740);
}
SolderEditor::~SolderEditor() { proc.engine.probeNode = 0; proc.removeChangeListener (this); setLookAndFeel (nullptr); }

void SolderEditor::showPage (int i) { page = i; juce::Component* pages[] = { &amp, &circuit, &wear, &cab, &nam }; for (int k = 0; k < 5; ++k) { tabs[k].setToggleState (k == i, juce::dontSendNotification); pages[k]->setVisible (k == i); } if (i == 1) view.grabKeyboardFocus(); }
void SolderEditor::showScope (bool on) { waveScope.setVisible (on); scopeButton.setToggleState (on, juce::dontSendNotification); resized(); repaint(); }
void SolderEditor::message (const juce::String& m, bool err) { status = m; statusError = err; statusTicks = err ? 160 : 70; repaint (statusArea); }

void SolderEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    ampButton.setButtonText (juce::String::fromUTF8 (proc.schematic().title.c_str()) + (proc.modified ? " (edited)" : "")); amp.rebuild(); inspector.refresh(); cab.refresh(); wear.refresh(); nam.refresh(); nam.onChange(); if (side == 1) parts.refresh(); tUndo.setEnabled (proc.canUndo()); tRedo.setEnabled (proc.canRedo());
    juce::String t; int errs = 0, warns = 0; auto list = proc.engine.diagnostics(); std::stable_sort (list.begin(), list.end(), [] (auto& a, auto& b) { return a.error && ! b.error; }); for (auto& d : list) { if (d.error) ++errs; else ++warns; t << (d.error ? "Problem" : "Note") << (d.part.empty() ? juce::String() : " with " + juce::String::fromUTF8 (d.part.c_str())) << ": " << juce::String::fromUTF8 (d.message.c_str()) << "\n"; }
    if (errs) t = "You're still hearing the last working version.\n" + t; if (t.isEmpty()) t = "No problems found."; if (problems.getText() != t) { problems.setColour (juce::TextEditor::textColourId, errs ? juce::Colour (0xffff8f72) : theme::chalkDim); problems.setText (t, false); problems.applyColourToAllText (errs ? juce::Colour (0xffff8f72) : theme::chalkDim); }
    juce::ignoreUnused (warns);
}
void SolderEditor::timerCallback()
{
    auto fall = [] (float& l, std::atomic<float>& p) { l = juce::jmax (l * 0.86f, p.exchange (0.0f)); }; fall (inLevel, proc.inPeak); fall (outLevel, proc.outPeak); repaint (meterIn); repaint (meterOut); repaint (statusArea);
    if (statusTicks > 0 && --statusTicks == 0) status.clear();
}
bool SolderEditor::keyPressed (const juce::KeyPress& k)
{
    if (k.getModifiers().isCommandDown()) { const int c = juce::CharacterFunctions::toLowerCase ((juce::juce_wchar) k.getKeyCode()); if (c == 's') { save (k.getModifiers().isShiftDown()); return true; } if (c >= '1' && c <= '5') { showPage (c - '1'); return true; } }
    if (k.getModifiers().isAnyModifierKeyDown() == false && juce::CharacterFunctions::toLowerCase ((juce::juce_wchar) k.getKeyCode()) == 'b' && proc.nam.loaded()) { nam.setListen (proc.nam.listen.load() == NamPlayer::circuit ? NamPlayer::model : NamPlayer::circuit); return true; }
    return false;
}
void SolderEditor::loadSchematic (const Schematic& s, bool isNew) { proc.setSchematic (s, SolderProcessor::Edit::newAmp); proc.ampFile = juce::File(); proc.modified = isNew; view.schematicChanged (true); changeListenerCallback (nullptr); }
void SolderEditor::confirmDiscard (std::function<void()> go)
{
    if (! proc.modified) { go(); return; }
    juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle ("Discard your changes?").withMessage ("\"" + juce::String::fromUTF8 (proc.schematic().title.c_str()) + "\" has edits that haven't been saved.").withButton ("Discard", 1).withButton ("Keep editing", 0).withAssociatedComponent (this).withIconType (juce::MessageBoxIconType::NoIcon), [go, s = juce::Component::SafePointer<SolderEditor> (this)] (int r) { if (r == 1 && s) go(); });
}
void SolderEditor::openAmp (const juce::File& f) { confirmDiscard ([this, f] { const auto r = proc.loadAmpFile (f); if (r.failed()) message (r.getErrorMessage(), true); view.schematicChanged (true); changeListenerCallback (nullptr); }); }
static std::vector<juce::File> userAmps() { std::vector<juce::File> v; for (auto& f : SolderProcessor::userAmpFolder().findChildFiles (juce::File::findFiles, false, "*.solder")) v.push_back (f); std::sort (v.begin(), v.end(), [] (auto& a, auto& b) { return a.getFileName().compareNatural (b.getFileName()) < 0; }); return v; }
void SolderEditor::stepAmp (int d)
{
    auto& f = SolderProcessor::factoryAmps(); const auto u = userAmps(); const int n = (int) (f.size() + u.size()); int cur = 0; for (size_t i = 0; i < f.size(); ++i) if (f[i].amp.title == proc.schematic().title) cur = (int) i; for (size_t i = 0; i < u.size(); ++i) if (u[i] == proc.ampFile) cur = (int) (f.size() + i);
    const int i = (cur + d + n) % n; if (i < (int) f.size()) confirmDiscard ([this, i] { loadSchematic (SolderProcessor::factoryAmps()[(size_t) i].amp, false); }); else openAmp (u[(size_t) i - f.size()]);
}
void SolderEditor::ampMenu()
{
    juce::PopupMenu m; m.addSectionHeader ("Amps"); auto& f = SolderProcessor::factoryAmps(); for (size_t i = 0; i < f.size(); ++i) m.addItem (100 + (int) i, f[i].name, true, f[i].amp.title == proc.schematic().title && proc.ampFile == juce::File());
    const auto u = userAmps(); if (! u.empty()) { m.addSectionHeader ("Your amps"); for (size_t i = 0; i < u.size() && i < 500; ++i) m.addItem (1000 + (int) i, u[i].getFileNameWithoutExtension(), true, u[i] == proc.ampFile); }
    m.addSeparator(); m.addItem (1, "New empty amp"); m.addItem (2, "Open amp file..."); m.addItem (3, "Save"); m.addItem (4, "Save as..."); m.addItem (5, "Export SPICE netlist...");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (ampButton), [this, u] (int r) {
        if (r >= 1000) openAmp (u[(size_t) r - 1000]); else if (r >= 100) confirmDiscard ([this, r] { loadSchematic (SolderProcessor::factoryAmps()[(size_t) r - 100].amp, false); });
        else if (r == 1) confirmDiscard ([this] { Schematic s; s.title = "My amp"; loadSchematic (s, true); showPage (1); });
        else if (r == 2) { chooser = std::make_unique<juce::FileChooser> ("Open amp", SolderProcessor::userAmpFolder(), "*.solder"); chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (auto& c) { if (c.getResult().existsAsFile()) openAmp (c.getResult()); }); }
        else if (r == 3) save (false); else if (r == 4) save (true); else if (r == 5) exportSpiceFile(); });
}
void SolderEditor::save (bool as)
{
    if (! as && proc.ampFile != juce::File()) { const auto r = proc.saveAmpFile (proc.ampFile); message (r.wasOk() ? "Saved " + proc.ampFile.getFileName() : r.getErrorMessage(), r.failed()); return; }
    SolderProcessor::userAmpFolder().createDirectory(); auto nm = juce::File::createLegalFileName (juce::String::fromUTF8 (proc.schematic().title.c_str())); if (nm.isEmpty()) nm = "My amp";
    chooser = std::make_unique<juce::FileChooser> ("Save amp", SolderProcessor::userAmpFolder().getChildFile (nm + ".solder"), "*.solder"); chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting, [this] (auto& c) { auto f = c.getResult(); if (f == juce::File()) return; f = f.withFileExtension ("solder"); const auto r = proc.saveAmpFile (f); message (r.wasOk() ? "Saved " + f.getFileName() : r.getErrorMessage(), r.failed()); });
}
void SolderEditor::exportSpiceFile()
{
    chooser = std::make_unique<juce::FileChooser> ("Export SPICE netlist", SolderProcessor::userAmpFolder().getParentDirectory().getChildFile (juce::File::createLegalFileName (juce::String::fromUTF8 (proc.schematic().title.c_str())) + ".cir"), "*.cir");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting, [this] (auto& c) { const auto f = c.getResult(); if (f == juce::File()) return; SpiceOptions o; o.analysis = ".tran 10u 3 2.9 10u"; const bool ok = f.replaceWithText (juce::String::fromUTF8 (exportSpice (applyUnit (proc.schematicWithKnobs()), o).c_str()), false, false, "\n"); message (ok ? "Exported " + f.getFileName() : "Couldn't write " + f.getFullPathName(), ! ok); });
}

void SolderEditor::resized()
{
    auto r = getLocalBounds(); auto top = r.removeFromTop (52).reduced (12, 10); top.removeFromLeft (84);
    const int W = getWidth(); const bool narrow = W < 1130;
    prev.setBounds (top.removeFromLeft (26)); top.removeFromLeft (4); ampButton.setBounds (top.removeFromLeft (juce::jlimit (150, 300, W / 6))); top.removeFromLeft (4); next.setBounds (top.removeFromLeft (26)); top.removeFromLeft (6); saveButton.setBounds (top.removeFromLeft (52)); top.removeFromLeft (12);
    for (auto& t : tabs) { t.setBounds (top.removeFromLeft (narrow ? 56 : juce::jlimit (62, 80, (W - 760) / 7))); top.removeFromLeft (2); }
    auto meterBox = [&] { return narrow ? juce::Rectangle<int>() : top.removeFromRight (60).withSizeKeepingCentre (56, 8); };
    meterOut = meterBox(); outK.setBounds (top.removeFromRight (40).expanded (0, 5)); outL.setBounds (top.removeFromRight (56)); top.removeFromRight (6); meterIn = meterBox(); inK.setBounds (top.removeFromRight (40).expanded (0, 5)); inL.setBounds (top.removeFromRight (48));
    auto bot = r.removeFromBottom (26); quality.setBounds (bot.removeFromRight (180).reduced (2)); scopeButton.setBounds (bot.removeFromRight (70).reduced (2)); bot.removeFromRight (16); for (int k = 2; k >= 0; --k) listenB[k].setBounds (bot.removeFromRight (74).reduced (1, 3)); statusArea = bot; if (waveScope.isVisible()) waveScope.setBounds (r.removeFromBottom (juce::jlimit (150, 260, getHeight() * 26 / 100))); amp.setBounds (r); cab.setBounds (r); circuit.setBounds (r); wear.setBounds (r); nam.setBounds (r);
    auto c = circuit.getLocalBounds(); palette.setBounds (c.removeFromLeft (150).withTrimmedLeft (8).withTrimmedTop (4)); auto right = c.removeFromRight (290); auto st = right.removeFromTop (32).reduced (8, 3); sideTabs[0].setBounds (st.removeFromLeft (st.getWidth() / 2 - 1)); st.removeFromLeft (2); sideTabs[1].setBounds (st); auto pr = right.removeFromBottom (96); problems.setBounds (pr.reduced (8, 6)); inspector.setBounds (right); parts.setBounds (right.reduced (8, 4));
    auto bar = c.removeFromTop (32).reduced (4, 3); for (auto* b : { &tWire, &tUndo, &tRedo, &tFit, &tVolts }) { b->setBounds (bar.removeFromLeft (b == &tVolts ? 84 : 62)); bar.removeFromLeft (4); }
    if (scope.isVisible()) { scope.setBounds (c.removeFromBottom (juce::jlimit (100, 170, getHeight() / 5))); c.removeFromBottom (4); } view.setBounds (c);
}
void SolderEditor::paint (juce::Graphics& g)
{
    g.fillAll (theme::enamel); g.setColour (theme::enamelLo); g.fillRect (0, 0, getWidth(), 52); g.setColour (theme::line); g.drawHorizontalLine (52, 0, (float) getWidth());
    g.setColour (theme::chalk); g.setFont (theme::font (26, 600)); g.drawText ("Solder", 16, 10, 80, 32, juce::Justification::centredLeft);
    auto meter = [&] (juce::Rectangle<int> b, float l) { if (b.isEmpty()) return; const float db = juce::Decibels::gainToDecibels (l, -60.0f), f = juce::jlimit (0.0f, 1.0f, (db + 60) / 60); g.setColour (theme::enamelHi); g.fillRoundedRectangle (b.toFloat(), 2); g.setColour (l >= 1.0f ? theme::pencil : (db > -6 ? theme::amber : theme::ok)); g.fillRoundedRectangle (b.toFloat().withWidth ((float) b.getWidth() * f), 2); };
    meter (meterIn, inLevel); meter (meterOut, outLevel);
    g.setFont (theme::font (14)); auto s = statusArea.reduced (14, 0); juce::String t = status; g.setColour (statusError && status.isNotEmpty() ? juce::Colour (0xffff8f72) : theme::chalkDim);
    if (t.isEmpty()) { auto r = proc.engine.current(); const auto& un = proc.schematic().unit; const juce::String who = un.active() ? "Unit " + juce::String (un.number) + ", " : juce::String(); if (proc.engine.isBuilding()) t = "Warming up the tubes..."; else if (r != nullptr) t = who + (who.isEmpty() ? "Simulating at " : "simulating at ") + juce::String (r->internalRate() / 1000.0, 1) + " kHz, " + juce::String (juce::roundToInt (proc.engine.cpuLoad.load() * 100)) + "% of one CPU core"; else t = "Audio is stopped"; }
    g.drawText (t, s, juce::Justification::centredLeft, true);
}
