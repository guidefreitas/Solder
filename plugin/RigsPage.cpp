#include "RigsPage.h"

class RigsPage::StarButton : public juce::Button
{
public:
    StarButton() : juce::Button ("Favorite") { setClickingTogglesState (true); setTooltip ("Favorite"); }
    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        juce::Path p; p.addStar (getLocalBounds().toFloat().getCentre(), 5, 4.2f, 9.0f); const bool on = getToggleState(); g.setColour (on ? theme::amber : theme::chalkDim.withAlpha (over ? 1.0f : 0.55f)); if (on) g.fillPath (p); else g.strokePath (p, juce::PathStrokeType (1.2f));
        if (hasKeyboardFocus (true)) { g.setColour (theme::amber); g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1), 3, 1); }
    }
};

class RigsPage::Row : public juce::Component
{
public:
    explicit Row (RigsPage& p) : page (p) { addAndMakeVisible (star); star.onClick = [this] { if (index < page.rows.size()) { page.lib.setFavorite (page.rows[index], star.getToggleState()); if (page.filter == favorites) juce::MessageManager::callAsync ([s = juce::Component::SafePointer<RigsPage> (&page)] { if (s) s->rebuild(); }); } }; }
    void set (size_t i, bool sel) { index = i; selected = sel; const auto& r = page.rows[i]; star.setToggleState (page.lib.isFavorite (r), juce::dontSendNotification); star.setTitle ("Favorite: " + r.name); setTitle (r.name); repaint(); }
    void resized() override { star.setBounds (6, (getHeight() - 28) / 2, 28, 28); }
    void mouseUp (const juce::MouseEvent& e) override { if (e.mouseWasClicked() && index < page.rows.size()) { page.list.selectRow ((int) index); if (page.onPick) { const auto r = page.rows[index]; page.onPick (r); } } }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); } void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void paint (juce::Graphics& g) override
    {
        if (index >= page.rows.size()) return; const auto& r = page.rows[index]; const bool playing = r.id() == page.proc.rigId(); auto b = getLocalBounds(); g.setColour (playing ? theme::blue : isMouseOver (true) ? theme::enamelHi : theme::enamelLo); g.fillRect (b); g.setColour (theme::line.withAlpha (0.6f)); g.drawHorizontalLine (getHeight() - 1, 0, (float) getWidth());
        if (selected && page.list.hasKeyboardFocus (true)) { g.setColour (theme::amber); g.drawRect (b.withTrimmedBottom (1), 1); }
        b.removeFromLeft (42); b.removeFromRight (12); auto tag = b.removeFromRight (74); const auto dim = playing ? juce::Colours::white.withAlpha (0.85f) : theme::chalkDim; g.setFont (theme::font (14)); g.setColour (dim); g.drawText (r.group, tag, juce::Justification::centredRight);
        b.reduce (0, 6); g.setColour (playing ? juce::Colours::white : theme::chalk); g.setFont (theme::font (17, 600)); g.drawText (r.name + (playing && page.changed ? " (changed)" : ""), b.removeFromTop (b.getHeight() * 11 / 20), juce::Justification::centredLeft, true); g.setColour (dim); g.setFont (theme::font (14)); g.drawText (r.pedals.isEmpty() ? r.amp : r.pedals + " into " + r.amp, b, juce::Justification::centredLeft, true);
    }
private:
    RigsPage& page; size_t index = 0; bool selected = false; StarButton star;
};

RigsPage::RigsPage (SolderProcessor& p) : proc (p)
{
    search.setTextToShowWhenEmpty ("Search rigs, players, amps and pedals", theme::chalkDim); search.setTitle ("Search rigs"); search.setFont (theme::font (16)); search.setJustification (juce::Justification::centredLeft); search.onTextChange = [this] { rebuild(); }; search.onEscapeKey = [this] { search.clear(); rebuild(); };
    const juce::StringArray names { "All", "Favorites", RigPreset::groups()[0], RigPreset::groups()[1], RigPreset::groups()[2], RigPreset::groups()[3], "Yours" }; for (int i = 0; i < numFilters; ++i) { filters[i].setButtonText (names[i]); filters[i].onClick = [this, i] { setFilter (i); }; addAndMakeVisible (filters[i]); }
    list.setModel (this); list.setRowHeight (52); list.setTitle ("Rigs"); list.setOutlineThickness (1); list.setColour (juce::ListBox::outlineColourId, theme::line);
    for (auto* t : { &text, &about }) { t->setMultiLine (true); t->setFont (theme::font (16)); } text.setReadOnly (true); text.setCaretVisible (false); text.setTitle ("About this rig"); text.setColour (juce::TextEditor::backgroundColourId, theme::enamelHi); text.setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack); text.setColour (juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack); text.setLineSpacing (1.15f);
    name.setTitle ("Name"); name.setFont (theme::font (16)); about.setTitle ("Notes"); about.setReturnKeyStartsNewLine (true); group.setTitle ("Group"); group.addItemList (RigPreset::groups(), 1); group.setSelectedId (2); name.onReturnKey = [this] { ok.triggerClick(); }; name.onTextChange = [this] { replacing.clear(); ok.setButtonText ("Save"); };
    saveB.setTooltip ("Save your changes to this rig"); saveAs.setTooltip ("Save everything you hear now under a new name"); back.setTooltip ("Return to the sound you had before this rig"); remove.setTooltip ("Move this rig's file to the trash");
    saveB.onClick = [this] { save (false); }; saveAs.onClick = [this] { save (true); }; back.onClick = [this] { if (onBack) onBack(); }; remove.onClick = [this] { removeCurrent(); }; rename.onClick = [this] { if (const auto* r = current(); r != nullptr && ! r->readyMade()) { renaming = true; name.setText (r->name); about.setText (r->about); group.setSelectedId (RigPreset::groups().indexOf (r->group) + 1); showForm (true); } };
    ok.onClick = [this] { if (store (name.getText(), RigPreset::groups()[group.getSelectedId() - 1], about.getText())) showForm (false); }; cancel.onClick = [this] { showForm (false); };
    for (auto* c : std::initializer_list<juce::Component*> { &search, &list, &text, &saveB, &saveAs, &back, &rename, &remove }) addAndMakeVisible (c); for (auto* c : std::initializer_list<juce::Component*> { &name, &group, &about, &ok, &cancel }) addChildComponent (c);
    lib.refresh(); setFilter (everything); startTimerHz (2);
}

const RigPreset* RigsPage::current() const { if (proc.rigId().isEmpty()) return nullptr; for (auto* v : { &RigLibrary::readyMade(), &lib.saved() }) for (auto& r : *v) if (r.id() == proc.rigId()) return &r; return nullptr; }
void RigsPage::setFilter (int f) { filter = f; for (int i = 0; i < numFilters; ++i) filters[i].setToggleState (i == f, juce::dontSendNotification); rebuild(); }
void RigsPage::setSearch (const juce::String& s) { search.setText (s, false); rebuild(); }

void RigsPage::rebuild()
{
    rows.clear(); for (auto& r : lib.all()) if ((filter == everything || (filter == favorites && lib.isFavorite (r)) || (filter == own && ! r.readyMade()) || (filter >= group0 && filter < own && r.group == RigPreset::groups()[filter - group0])) && r.matches (search.getText())) rows.push_back (r);
    empty = ! rows.empty() ? juce::String() : search.getText().isNotEmpty() ? "No rig matches \"" + search.getText() + "\"." : filter == favorites ? juce::String ("Click a star to keep a rig here.") : filter == own ? juce::String ("You haven't saved a rig yet. Set up a sound you like, then choose Save as new rig.") : juce::String ("Nothing in this group yet.");
    list.updateContent(); int at = -1; for (size_t i = 0; i < rows.size(); ++i) if (rows[i].id() == proc.rigId()) at = (int) i; if (at >= 0) list.selectRow (at); else list.deselectAllRows(); list.repaint(); repaint();
}

void RigsPage::refresh()
{
    changed = proc.rigChanged(); if (shownId != proc.rigId()) { shownId = proc.rigId(); if (form) showForm (false); rebuild(); } fillText(); const auto* r = current(); const bool mine = r != nullptr && ! r->readyMade();
    saveB.setVisible (mine && ! form); saveB.setEnabled (changed); rename.setVisible (mine && ! form); remove.setVisible (mine && ! form); back.setEnabled (proc.canGoBack()); list.updateContent(); list.repaint(); resized(); repaint();
}
void RigsPage::timerCallback() { if (! isShowing()) return; if (lib.refresh()) { rebuild(); refresh(); } else if (proc.rigChanged() != changed) refresh(); }

void RigsPage::fillText()
{
    juce::String t; if (const auto* r = current())
    {
        if (r->about.isNotEmpty()) t << r->about << "\n\n"; juce::String chain = "Guitar"; for (int i = 0; i < SolderProcessor::numPedals; ++i) if (proc.pedal (i).loaded()) chain << " > " << proc.pedal (i).title() << (proc.pedal (i).isOn() ? "" : " (off)"); chain << " > " << proc.amp().title();
        const int c = proc.cabinetPreset(); chain << " > " << (proc.get ("cab") < 0.5f ? juce::String ("no cabinet") : c >= 0 ? juce::String (solder::cabinetPresets()[(size_t) c].name) + " cabinet" : juce::String ("your own cabinet")); if (const auto d = proc.delaySettings(); d.on) chain << " > " << (d.type == DelaySettings::tape ? "tape" : "digital") << " delay"; if (const auto v = proc.reverbSettings(); v.on) chain << " > " << (v.type == ReverbSettings::plate ? "plate" : v.type == ReverbSettings::hall ? "hall" : "impulse response") << " reverb"; t << "Playing now\n" << chain << "\n";
        if (! r->standIns.isEmpty()) { t << "\nWhere this differs from the real rig\n"; for (auto& s : r->standIns) t << juce::String::fromUTF8 ("\xe2\x80\xa2 ") << s << "\n"; }
    }
    else t = proc.rigId().isEmpty() ? "Click a rig to play it. It brings its own amp, pedals, cabinet, mics, room and equalizer. Your Input and Output levels stay as you set them.\n\nTo keep the sound you have now, choose Save as new rig." : "This rig's file isn't in your Solder Rigs folder. You're hearing its sound, and Save as new rig puts it in your list.";
    if (t != text.getText()) text.setText (t, false);
}

void RigsPage::step (int d) { if (rows.empty()) return; int at = -1; for (size_t i = 0; i < rows.size(); ++i) if (rows[i].id() == proc.rigId()) at = (int) i; const int n = (int) rows.size(); const RigPreset r = rows[(size_t) (at < 0 ? (d > 0 ? 0 : n - 1) : (at + d + n) % n)]; if (onPick) onPick (r); }

void RigsPage::save (bool asNew)
{
    const auto* r = current();
    if (! asNew && r != nullptr && ! r->readyMade()) { const auto e = proc.saveRig (r->file, r->name, r->group, r->about); if (onMessage) onMessage (e.wasOk() ? "Saved " + proc.rigTitle() : e.getErrorMessage(), e.failed()); lib.refresh(); rebuild(); refresh(); return; }
    renaming = false; name.setText (r != nullptr ? "My " + r->name : proc.amp().title()); about.clear(); if (r != nullptr) group.setSelectedId (RigPreset::groups().indexOf (r->group) + 1); showForm (true); name.selectAll(); if (name.isShowing()) name.grabKeyboardFocus();
}

bool RigsPage::store (const juce::String& wanted, const juce::String& g, const juce::String& notes)
{
    auto say = [this] (const juce::String& t, bool bad) { if (onMessage) onMessage (t, bad); }; const auto n = wanted.trim(); const auto f = RigLibrary::fileFor (n); if (juce::File::createLegalFileName (n).isEmpty()) { say ("Give the rig a name first.", true); return false; }
    const auto* was = renaming ? current() : nullptr; const bool same = was != nullptr && was->file == f;
    if (f.exists() && ! same && replacing != n) { replacing = n; ok.setButtonText ("Replace it"); say ("You already have a rig called " + n + ". Press Replace it, or choose another name.", true); return false; }
    replacing.clear(); ok.setButtonText ("Save");
    if (was != nullptr)       // the name, group and notes only: changes to the sound wait for Save
    {
        const RigPreset old = *was; juce::XmlElement x (*old.xml); x.setAttribute ("name", n); x.setAttribute ("group", g); x.deleteAllChildElementsWithTagName ("about"); if (notes.isNotEmpty()) x.createNewChildElement ("about")->addTextElement (notes);
        juce::TemporaryFile tmp (f); if (! x.writeTo (tmp.getFile()) || ! tmp.overwriteTargetFileWithTemporary()) { say ("Couldn't write to " + f.getFullPathName() + ".", true); return false; }
        if (! same) old.file.deleteFile(); RigPreset now = old; now.file = f; lib.renamed (old, now); proc.rigMoved (now.id(), n);
    }
    else if (const auto e = proc.saveRig (f, n, g, notes); e.failed()) { say (e.getErrorMessage(), true); return false; }
    lib.forget (f); lib.refresh(); if (filter != everything && filter != own) setFilter (everything); search.clear(); rebuild(); refresh(); say ("Saved " + n, false); return true;
}

void RigsPage::removeCurrent()
{
    const auto* r = current(); if (r == nullptr || r->readyMade()) return; const RigPreset gone = *r;
    juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle ("Delete this rig?").withMessage ("\"" + gone.name + "\" goes to the trash. The sound you hear stays until you choose another.").withButton ("Delete", 1).withButton ("Keep it", 0).withAssociatedComponent (this).withIconType (juce::MessageBoxIconType::NoIcon), [gone, s = juce::Component::SafePointer<RigsPage> (this)] (int k)
    {
        if (k != 1 || ! s) return; if (! gone.file.moveToTrash()) { if (s->onMessage) s->onMessage ("Couldn't delete " + gone.file.getFullPathName() + ".", true); return; } s->lib.setFavorite (gone, false); if (s->proc.rigId() == gone.id()) s->proc.rigMoved ({}, {}); s->lib.refresh(); s->rebuild(); s->refresh();
    });
}
void RigsPage::showForm (bool on) { form = on; replacing.clear(); ok.setButtonText ("Save"); for (auto* c : std::initializer_list<juce::Component*> { &name, &group, &about, &ok, &cancel }) c->setVisible (on); for (auto* c : std::initializer_list<juce::Component*> { &text, &saveAs, &back }) c->setVisible (! on); refresh(); }

juce::Component* RigsPage::refreshComponentForRow (int i, bool selected, juce::Component* old) { auto* row = dynamic_cast<Row*> (old); if (i < 0 || i >= (int) rows.size()) { delete old; return nullptr; } if (row == nullptr) { delete old; row = new Row (*this); } row->set ((size_t) i, selected); return row; }
void RigsPage::returnKeyPressed (int i) { if (i >= 0 && i < (int) rows.size() && onPick) { const RigPreset r = rows[(size_t) i]; onPick (r); } }
juce::String RigsPage::getNameForRow (int i) { return i >= 0 && i < (int) rows.size() ? rows[(size_t) i].name : juce::String(); }

void RigsPage::resized()
{
    auto r = getLocalBounds().reduced (16, 12); auto left = r.removeFromLeft (juce::jlimit (400, 620, r.getWidth() * 52 / 100)); r.removeFromLeft (16); search.setBounds (left.removeFromTop (30)); left.removeFromTop (8); auto f = left.removeFromTop (26); const int w[] = { 38, 70, 52, 56, 72, 46, 52 }; int sum = 0; for (int x : w) sum += x; const int extra = (f.getWidth() - sum - 6 * 4) / numFilters; for (int i = 0; i < numFilters; ++i) { filters[i].setBounds (i == numFilters - 1 ? f : f.removeFromLeft (w[i] + extra)); f.removeFromLeft (4); } left.removeFromTop (8); list.setBounds (left);
    card = r; auto c = r.reduced (20, 16); title = c.removeFromTop (30); subtitle = c.removeFromTop (22); c.removeFromTop (10); auto low = c.removeFromBottom (30);
    if (form)
    {
        cancel.setBounds (low.removeFromRight (90)); low.removeFromRight (8); ok.setBounds (low.removeFromRight (110)); c.removeFromBottom (12); juce::Component* fields[] = { &name, &group, &about };
        for (int i = 0; i < 3; ++i) { formLabels[i] = c.removeFromTop (22); fields[i]->setBounds (i < 2 ? c.removeFromTop (30) : c.withHeight (juce::jmin (160, c.getHeight()))); c.removeFromTop (10); } return;
    }
    saveAs.setBounds (low.removeFromLeft (142)); low.removeFromLeft (6); if (saveB.isVisible()) { saveB.setBounds (low.removeFromLeft (56)); low.removeFromLeft (6); } back.setBounds (low.removeFromRight (74)); low.removeFromRight (6); if (remove.isVisible()) { remove.setBounds (low.removeFromRight (60)); low.removeFromRight (6); rename.setBounds (low.removeFromRight (78)); } c.removeFromBottom (10); text.setBounds (c.expanded (4, 0));
}
void RigsPage::paint (juce::Graphics& g)
{
    g.fillAll (theme::enamel); g.setColour (theme::enamelHi); g.fillRoundedRectangle (card.toFloat(), 6); const auto* r = current(); g.setColour (theme::chalk); g.setFont (theme::font (24, 600));
    g.drawText (form ? juce::String (renaming ? "Rename this rig" : "Save as new rig") : proc.rigId().isEmpty() ? juce::String ("No rig loaded") : proc.rigTitle(), title, juce::Justification::centredLeft, true); g.setFont (theme::font (15)); g.setColour (theme::chalkDim);
    if (form) { const char* n[] = { "Name", "Group", "Notes (optional)" }; for (int i = 0; i < 3; ++i) g.drawText (n[i], formLabels[i], juce::Justification::centredLeft); }
    else if (r != nullptr) g.drawText (r->group + (r->readyMade() ? ", ready-made" : ", yours") + (changed ? ". Changed since you loaded it" : ""), subtitle, juce::Justification::centredLeft, true);
}
void RigsPage::paintOverChildren (juce::Graphics& g) { if (empty.isEmpty()) return; g.setColour (theme::chalkDim); g.setFont (theme::font (16)); g.drawFittedText (empty, list.getBounds().reduced (40).withHeight (80), juce::Justification::centred, 3); }
