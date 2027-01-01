#include "AiPage.h"
#include "KeyStore.h"
using namespace solder;

static juce::String utf (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }
static const juce::Colour bad { 0xffff8f72 };
static const char* word (CircuitSlot::Kind k) { return k == CircuitSlot::ampKind ? "amp" : k == CircuitSlot::pedalKind ? "pedal" : "studio unit"; }
static juce::TextLayout layout (const juce::AttributedString& a, int w) { juce::TextLayout l; l.createLayout (a, (float) juce::jmax (40, w)); return l; }

/** What was said so far, newest at the bottom. */
struct AiPage::Talk : public juce::Component
{
    void set (const std::vector<AiWriter::Line>& l) { lines = l; place (getWidth()); repaint(); }
    juce::AttributedString words (const AiWriter::Line& l) const
    {
        juce::AttributedString a; a.setLineSpacing (1.5f); using W = AiWriter::Line; if (l.who == W::player || l.who == W::model) a.append ((l.who == W::player ? juce::String ("You") : l.name) + "\n", theme::font (13.5f, 600), l.who == W::player ? theme::amber : theme::chalkDim.brighter (0.3f));
        a.append (l.text, theme::font (l.who == W::app ? 14.0f : 15.5f), l.who == W::app ? theme::chalkDim : l.who == W::trouble ? bad : theme::chalk); return a;
    }
    void place (int w) { at.clear(); int y = 4; for (auto& l : lines) { const int h = (int) std::ceil (layout (words (l), w - 16).getHeight()); at.push_back ({ 4, y, w - 16, h }); y += h + 12; } setSize (w, juce::jmax (1, y)); }
    void paint (juce::Graphics& g) override { for (size_t i = 0; i < at.size() && i < lines.size(); ++i) layout (words (lines[i]), at[i].getWidth()).draw (g, at[i].toFloat()); }
    std::vector<AiWriter::Line> lines; std::vector<juce::Rectangle<int>> at;
};

/** The circuit that came out of it. */
struct AiPage::Card : public juce::Component
{
    Card() { addAndMakeVisible (play); setTitle ("Result"); }
    void set (const AiWriter::Result& r)
    {
        result = r; play.setButtonText ("Play it"); play.setTooltip (r.kind == CircuitSlot::ampKind ? "Plays this amp instead of the one that is loaded, and opens its panel" : r.kind == CircuitSlot::pedalKind ? "Puts the pedal on your board and opens the Pedals page" : "Puts the unit in the compressor's place in the effects rack"); repaint();
    }
    juce::AttributedString words() const
    {
        juce::AttributedString a; a.setLineSpacing (1.5f); juce::StringArray f; for (auto& x : result.check.facts) f.add (utf (x)); a.append (f.joinIntoString (". ") + ".", theme::font (14.5f), theme::chalk.withAlpha (0.88f));
        juce::StringArray k; for (auto& p : result.circuit.parts) if (isPanelControl (p.type) && ! p.get ("knob").empty()) k.addIfNotAlreadyThere (utf (p.get ("knob"))); if (! k.isEmpty()) a.append ("\nKnobs: " + k.joinIntoString (", "), theme::font (14.5f), theme::chalk.withAlpha (0.88f));
        for (size_t i = 0; i < result.check.remarks.size() && i < 2; ++i) a.append ("\nNote: " + utf (result.check.remarks[i]), theme::font (13.5f), theme::chalkDim); return a;
    }
    int heightFor (int w) const { return 12 + 34 + (int) std::ceil (layout (words(), w - 28).getHeight()) + 14; }
    void resized() override { play.setBounds (getLocalBounds().reduced (12, 10).removeFromTop (30).removeFromRight (104)); }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (0.5f); g.setColour (theme::enamelHi); g.fillRoundedRectangle (r, 4); g.setColour (theme::ok.withAlpha (0.8f)); g.drawRoundedRectangle (r, 4, 1); auto t = getLocalBounds().reduced (14, 10); g.setColour (theme::chalk); g.setFont (theme::font (20, 600));
        g.drawText (utf (result.circuit.title), t.removeFromTop (28).withTrimmedRight (116), juce::Justification::centredLeft, true); t.removeFromTop (6); layout (words(), t.getWidth()).draw (g, t.toFloat());
    }
    AiWriter::Result result; juce::TextButton play;
};

AiPage::AiPage (SolderProcessor& p) : proc (p), talk (std::make_unique<Talk>()), card (std::make_unique<Card>())
{
    const char* names[] = { "Amp", "Pedal", "Studio" }; const char* tips[] = { "A whole amplifier, from the guitar to the speaker", "A stompbox in front of the amp", "Gear for the effects rack, after the cabinet" };
    for (int i = 0; i < 3; ++i) { kinds[i].setButtonText (names[i]); kinds[i].setTooltip (tips[i]); kinds[i].onClick = [this, i] { setKind ((CircuitSlot::Kind) i); }; addAndMakeVisible (kinds[i]); } kinds[0].setConnectedEdges (juce::Button::ConnectedOnRight); kinds[1].setConnectedEdges (juce::Button::ConnectedOnLeft | juce::Button::ConnectedOnRight); kinds[2].setConnectedEdges (juce::Button::ConnectedOnLeft);
    request.setMultiLine (true); request.setReturnKeyStartsNewLine (false); request.setFont (theme::font (16)); request.setTitle ("What to design"); request.setInputRestrictions (4000); request.onReturnKey = [this] { send(); }; request.onTextChange = [this] { refresh(); }; addAndMakeVisible (request);
    for (auto* b : std::initializer_list<juce::Component*> { &go, &over, &from, &provider, &model, &key, &keep, &forget, &address, &getKey }) addAndMakeVisible (b); go.onClick = [this] { if (proc.ai.busy()) proc.ai.stop(); else send(); }; over.onClick = [this] { proc.ai.startOver(); refresh(); }; over.setTooltip ("Forgets this conversation, so the next request starts from nothing"); from.onClick = [this] { refresh(); };
    for (auto& a : AiProvider::all()) provider.addItem (a.name, provider.getNumItems() + 1); provider.setTitle ("Provider"); provider.onChange = [this] { choice = AiChoice::load (provider.getSelectedId() - 1); choice.save(); keyNote.clear(); showChoice(); };
    model.setEditableText (true); model.setTitle ("Model"); model.setTooltip ("Any model this provider offers. You can also type a name."); model.onChange = [this] { saveChoice(); };
    key.setPasswordCharacter ((juce::juce_wchar) 0x2022); key.setFont (theme::font (15)); key.setTitle ("API key"); key.onReturnKey = [this] { saveKey(); }; address.setFont (theme::font (15)); address.setTitle ("Address"); address.onFocusLost = address.onReturnKey = [this] { saveChoice(); checkKey (false); };
    keep.onClick = [this] { saveKey(); }; forget.onClick = [this] { keys::forget (choice.who().id); keyNote.clear(); showChoice(); }; forget.setTooltip ("Deletes the key from this computer");
    getKey.setFont (theme::font (14), false, juce::Justification::centredLeft); getKey.setColour (juce::HyperlinkButton::textColourId, theme::amber); vp.setViewedComponent (talk.get(), false); vp.setScrollBarsShown (true, false); vp.setScrollBarThickness (9); addAndMakeVisible (vp); addChildComponent (*card); card->play.onClick = [this] { if (onPlay && card->result.valid()) onPlay (card->result.circuit, card->result.kind); };
    choice = AiChoice::load(); showChoice(); const auto s = proc.ai.state(); setKind (s.lines.empty() ? CircuitSlot::pedalKind : s.kind); startTimerHz (5);
}
AiPage::~AiPage() = default;

#if JUCE_MAC
static const char* const keyPlace = "its keychain.";
#elif JUCE_WINDOWS
static const char* const keyPlace = "the Credential Manager.";
#else
static const char* const keyPlace = "a file that only you can read.";
#endif
juce::String AiPage::privacy() const { if (choice.program()) return "Your descriptions and the circuits go to Anthropic through Claude Code on this computer, with the sign-in it already has. With a Claude plan they count towards its usage limits. Solder never sees the sign-in."; return choice.custom() ? "Your descriptions and the circuits are sent to this address, and nowhere else." : "Your descriptions and the circuits are sent to " + juce::String (choice.who().company) + " and billed to your account there. " + (choice.who().claude ? "If Claude's safety filter stops a request by mistake, Anthropic may answer with another Claude model. " : "") + "The key stays on this computer, in " + keyPlace; }
const CircuitSlot* AiPage::loaded() const
{
    if (kind == CircuitSlot::ampKind) return &proc.amp(); if (kind == CircuitSlot::rackKind) return proc.compressor().loaded() ? &proc.compressor() : nullptr;
    if (const auto& f = proc.edit(); f.isPedal() && f.loaded()) return &f; for (int i = SolderProcessor::numPedals; --i >= 0;) if (proc.pedal (i).loaded()) return &proc.pedal (i); return nullptr;
}
void AiPage::setKind (CircuitSlot::Kind k) { if (proc.ai.busy()) k = proc.ai.state().kind; kind = k; for (int i = 0; i < 3; ++i) kinds[i].setToggleState (i == (int) k, juce::dontSendNotification); from.setToggleState (false, juce::dontSendNotification); refresh(); }
void AiPage::visibilityChanged() { if (isVisible()) { choice = AiChoice::load(); showChoice(); refresh(); } }
juce::String AiPage::askText() const { const auto n = choice.name(); return "Ask " + (n.length() > 22 ? juce::String (choice.who().claude ? "Claude" : "the model") : n); }

void AiPage::showChoice()
{
    provider.setSelectedId (choice.provider + 1, juce::dontSendNotification); model.clear (juce::dontSendNotification); int id = 0; for (auto* m : choice.who().models) model.addItem (m, ++id); model.setText (choice.model, juce::dontSendNotification); hasKey = choice.hasKey();
    key.clear(); key.setTextToShowWhenEmpty (hasKey ? "A key is saved. Paste a new one to change it" : choice.custom() ? "Key, if it needs one" : "Paste your API key", theme::chalkDim); address.setText (choice.url, false); address.setVisible (choice.custom() || choice.program()); getKey.setVisible (! choice.custom() && ! hasKey); getKey.setButtonText ("Get a key from " + juce::String (choice.who().company)); getKey.setURL (juce::URL (choice.who().keyPage)); forget.setVisible (! choice.program() && keys::has (choice.who().id));
    key.setVisible (! choice.program()); keep.setButtonText (choice.program() ? "Check again" : "Save key"); address.setTextToShowWhenEmpty (choice.program() ? "Path of the claude program, if it isn't found" : "", theme::chalkDim); if (choice.program()) { getKey.setVisible (choice.programPath().isEmpty()); getKey.setButtonText ("Install Claude Code"); } resized(); refresh(); if (choice.program() && isShowing()) checkKey (false);
}
void AiPage::saveChoice() { choice.model = model.getText().trim(); if (choice.custom() || choice.program()) choice.url = address.getText().trim(); choice.save(); refresh(); }
void AiPage::saveKey()
{
    if (choice.program()) { saveChoice(); checkKey (false); return; } const auto k = key.getText().trim(); if (k.isEmpty()) return; saveChoice(); if (! keys::save (choice.who().id, k.toStdString())) { keyNote = "This computer refused to store the key."; keyBad = true; refresh(); return; } showChoice(); checkKey (true);
}
void AiPage::checkKey (bool saved)
{
    if (choice.program())
    {
        keyNote = "Looking for Claude Code..."; keyBad = false; refresh(); juce::Component::SafePointer<AiPage> me (this);
        juce::Thread::launch ([me, c = choice] { AiClient client; bool ready = false; const auto t = client.programState (c, ready); const bool there = c.programPath().isNotEmpty(); juce::MessageManager::callAsync ([me, c, t, ready, there] { if (me == nullptr || me->choice.provider != c.provider) return; me->keyNote = t; me->keyBad = ! ready; me->getKey.setVisible (! there); me->refresh(); }); }); return;
    }
    keyNote = saved ? "Key saved. Checking it..." : "Looking for models..."; keyBad = false; refresh(); juce::Component::SafePointer<AiPage> safe (this);
    juce::Thread::launch ([safe, c = choice] { AiClient client; juce::String e; const auto m = client.models (c, c.key(), e); juce::MessageManager::callAsync ([safe, c, m, e]
    {
        if (safe == nullptr || safe->choice.provider != c.provider) return; auto& p = *safe; p.keyBad = e.isNotEmpty(); p.keyNote = e.isNotEmpty() ? e : c.custom() ? juce::String (m.size()) + (m.size() == 1 ? " model found." : " models found.") : "The key works.";
        if (! m.isEmpty()) { const auto was = p.model.getText(); juce::StringArray all; for (auto* k : c.who().models) if (m.contains (k)) all.add (k); for (auto& k : m) all.addIfNotAlreadyThere (k); p.model.clear (juce::dontSendNotification); p.model.addItemList (all, 1); p.model.setText (m.contains (was) ? was : all[0], juce::dontSendNotification); p.saveChoice(); } p.refresh();
    }); });
}

void AiPage::send()
{
    if (proc.ai.busy() || request.getText().trim().isEmpty()) return; saveChoice(); if (choice.needsKey() && ! choice.hasKey()) { keyNote = key.getText().trim().isEmpty() ? "Add your key first." : "Press \"Save key\" first."; keyBad = true; key.grabKeyboardFocus(); refresh(); return; }
    const auto* base = from.getToggleState() ? loaded() : nullptr; Schematic s; if (base != nullptr) s = base->schematicWithKnobs(); if (proc.ai.ask (request.getText(), kind, base != nullptr ? &s : nullptr)) { request.setText ({}, false); from.setToggleState (false, juce::dontSendNotification); } refresh();
}

void AiPage::refresh()
{
    const auto s = proc.ai.state(); seen = proc.ai.version(); const bool more = ! s.lines.empty() && s.kind == kind && ! from.getToggleState(); go.setButtonText (s.busy ? "Stop" : askText()); go.setEnabled (s.busy || request.getText().trim().isNotEmpty()); over.setVisible (! s.busy && ! s.lines.empty()); for (auto& k : kinds) k.setEnabled (! s.busy);
    request.hint = more ? "What should be different? For example: more bass, less noise, a knob for the mids" : kind == CircuitSlot::ampKind ? "For example: a small 5 watt tube amp that stays clean until 6, with a tone knob and a warm, soft breakup" : kind == CircuitSlot::pedalKind ? "For example: a fuzz that cleans up when I turn the guitar down, with a mid boost and a gate that cuts the noise" : "For example: a gentle tube preamp for warmth, with drive, low shelf and output";
    const auto* base = loaded(); if (from.isVisible() != (base != nullptr)) { from.setVisible (base != nullptr); resized(); } from.setEnabled (! s.busy); from.setButtonText (base != nullptr ? "Start from " + base->title() : juce::String());
    const int w = juce::jmax (100, vp.getWidth() - 12); if (talk->getWidth() != w || talk->lines.size() != s.lines.size()) { talk->setSize (w, 1); talk->set (s.lines); vp.setViewPosition (0, juce::jmax (0, talk->getHeight() - vp.getHeight())); } vp.setVisible (! s.lines.empty());
    const bool was = card->isVisible(); const auto shownNumber = card->result.number; const auto shownTitle = card->result.circuit.title; if (s.result.valid()) card->set (s.result); else card->result = {}; card->setVisible (s.result.valid()); card->play.setEnabled (s.result.valid());
    progress = s.busy ? s.doing + (s.doing.isEmpty() ? juce::String() : "...") + "  " + juce::String ((int) s.seconds / 60) + ":" + juce::String ((int) s.seconds % 60).paddedLeft ('0', 2) : s.read + s.written > 0 ? juce::String (s.read + s.written) + " tokens used in this conversation" : juce::String(); if (was != card->isVisible() || shownNumber != card->result.number || shownTitle != card->result.circuit.title) resized(); repaint();
}
void AiPage::timerCallback() { const bool b = proc.ai.busy(); if (isShowing() && (proc.ai.version() != seen || b || b != wasBusy)) refresh(); wasBusy = b; }

void AiPage::resized()
{
    auto r = getLocalBounds().reduced (24, 16); auto left = r.removeFromLeft (juce::jlimit (300, 400, getWidth() * 34 / 100)); r.removeFromLeft (26);
    titleArea = left.removeFromTop (28); left.removeFromTop (6); auto k = left.removeFromTop (30); for (int i = 0; i < 3; ++i) kinds[i].setBounds (k.removeFromLeft (k.getWidth() / (3 - i))); left.removeFromTop (8);
    auto setup = left.removeFromBottom (choice.custom() ? 262 : choice.program() ? 250 : 230); request.setBounds (left.removeFromTop (juce::jlimit (70, 190, left.getHeight() - 84))); left.removeFromTop (6); if (from.isVisible()) { from.setBounds (left.removeFromTop (26)); left.removeFromTop (6); } auto b = left.removeFromTop (34); go.setBounds (b.removeFromLeft (juce::jmin (210, b.getWidth() * 6 / 10))); b.removeFromLeft (8); over.setBounds (b.removeFromLeft (100));
    setupArea = setup.removeFromTop (26); auto row = setup.removeFromTop (28); provider.setBounds (row.removeFromLeft (row.getWidth() * 4 / 10)); row.removeFromLeft (6); model.setBounds (row); setup.removeFromTop (6); if (address.isVisible()) { address.setBounds (setup.removeFromTop (28)); setup.removeFromTop (4); } row = setup.removeFromTop (28); keep.setBounds (row.removeFromRight (choice.program() ? 104 : 78)); row.removeFromRight (6); key.setBounds (row); setup.removeFromTop (4);
    row = setup.removeFromTop (22); forget.setBounds (row.removeFromRight (78)); getKey.setBounds (row.withWidth (juce::jmin (row.getWidth(), 220))); noteArea = setup.withTrimmedTop (4);
    emptyArea = r; statusArea = r.removeFromBottom (24); if (card->isVisible()) { const int h = juce::jmin (r.getHeight() * 6 / 10, card->heightFor (r.getWidth())); card->setBounds (r.removeFromBottom (h)); r.removeFromBottom (10); } vp.setBounds (r); const int w = juce::jmax (100, r.getWidth() - 12); if (talk->getWidth() != w) { talk->setSize (w, 1); talk->place (w); } vp.setViewPosition (0, juce::jmax (0, talk->getHeight() - vp.getHeight()));
}
void AiPage::paint (juce::Graphics& g)
{
    g.fillAll (theme::enamel); g.setColour (theme::chalk); g.setFont (theme::font (20, 600)); g.drawText ("Design a circuit with AI", titleArea, juce::Justification::centredLeft); g.setFont (theme::font (15, 600)); g.setColour (theme::chalkDim); g.drawText ("Model and key", setupArea, juce::Justification::centredLeft);
    juce::AttributedString a; if (keyNote.isNotEmpty()) a.append (keyNote + "\n", theme::font (14), keyBad ? bad : theme::ok); a.append (privacy(), theme::font (13.5f), theme::chalkDim); layout (a, noteArea.getWidth()).draw (g, noteArea.toFloat());
    g.setColour (theme::line); g.fillRect (vp.getX() - 14, 16, 1, getHeight() - 32); g.setColour (proc.ai.busy() ? theme::amber : theme::chalkDim); g.setFont (theme::font (14.5f)); g.drawText (progress, statusArea, juce::Justification::centredLeft, true);
    if (! vp.isVisible())
    {
        juce::AttributedString t; t.setLineSpacing (3); t.append ("How it works\n", theme::font (17, 600), theme::chalk);
        t.append ("Describe the sound, a circuit you know, or both. The model writes a parts list. Solder draws the schematic, simulates it and measures voltages, gain, distortion, tone and every knob. If something is wrong, the model gets the measurements and repairs its circuit, so an answer takes a few minutes.\n\nNothing you have loaded changes until you press Play it. After that it's a circuit like any other: turn its knobs, open its schematic, change parts and save it.\n\nThe values are the model's. A circuit named after a real one is its recollection of that circuit, not a checked copy.", theme::font (15.5f), theme::chalkDim); layout (t, juce::jmin (620, emptyArea.getWidth())).draw (g, emptyArea.toFloat());
    }
}
