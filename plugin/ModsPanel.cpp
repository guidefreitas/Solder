#include "ModsPanel.h"
using namespace solder;

static juce::String utf (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }
static juce::String inWords (const Mod& m, const Schematic& original)
{
    juce::StringArray t; for (auto& l : m.lines (original)) t.add (l.part == "Wiring" ? juce::String ("wiring changed") : l.from.empty() ? utf (l.part) + " added, " + utf (l.to) : l.to.empty() ? utf (l.part) + " removed" : utf (l.part) + " " + utf (l.from) + " to " + utf (l.to));
    return t.joinIntoString ("\n");
}

/** Where a mod comes from, on as many lines as it takes: JUCE's own link draws only one. */
struct SourceLink : public juce::HyperlinkButton
{
    explicit SourceLink (const Mod& m) : HyperlinkButton (sentence (utf (m.source)), juce::URL (utf (m.link))) {}
    static juce::String sentence (const juce::String& s) { return s.startsWith ("Described ") || s.startsWith ("The same ") ? s : "From " + s; }
    juce::TextLayout layout (int w) const { juce::AttributedString a; a.append (getButtonText(), theme::font (13), theme::chalkDim.brighter (isOver() ? 0.4f : 0.0f)); juce::TextLayout l; l.createLayout (a, (float) w); return l; }
    void paintButton (juce::Graphics& g, bool, bool) override { layout (getWidth()).draw (g, getLocalBounds().toFloat()); }
};

struct ModsPanel::Card : public juce::Component
{
    Card (ModsPanel& p, const Mod& m, const Schematic& original, bool in, const juce::String& problem) : panel (p), mod (m), from (original), changes (inWords (m, original)), wrong (problem), on (in), link (m)
    {
        tick.setButtonText (utf (m.name)); tick.setToggleState (in, juce::dontSendNotification); tick.setEnabled (wrong.isEmpty()); tick.onClick = [this] { auto& to = panel; const auto& which = mod; juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<ModsPanel> (&to), &which] { if (safe) safe->toggle (which); }); };       // this card is replaced by a new one meanwhile
        link.setTooltip (utf (m.link)); addAndMakeVisible (tick); addAndMakeVisible (link); setTitle (utf (m.name)); setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }
    juce::AttributedString words() const { juce::AttributedString a; a.append (utf (mod.about) + "\n", theme::font (14.5f), theme::chalk.withAlpha (0.88f)); a.append (changes, theme::font (14.5f, 600), on ? theme::amber : theme::chalkDim); if (wrong.isNotEmpty()) a.append ("\nCan't be put in: " + wrong, theme::font (14), juce::Colour (0xffff8f72)); a.setLineSpacing (1.5f); return a; }
    static int textHeight (const juce::AttributedString& a, int w) { juce::TextLayout l; l.createLayout (a, (float) w); return (int) std::ceil (l.getHeight()); }
    int heightFor (int w) { linkHeight = juce::jmax (18, (int) std::ceil (link.layout (w - 24).getHeight()) + 2); return 8 + 26 + 4 + textHeight (words(), w - 24) + 5 + linkHeight + 7; }
    void resized() override { auto r = getLocalBounds().reduced (12, 8); tick.setBounds (r.removeFromTop (26)); link.setBounds (r.removeFromBottom (linkHeight)); r.removeFromTop (4); text = r.toFloat(); }
    void paint (juce::Graphics& g) override { auto r = getLocalBounds().toFloat().reduced (0.5f); g.setColour (theme::enamelHi); g.fillRoundedRectangle (r, 4); g.setColour (on ? theme::amber.withAlpha (0.8f) : theme::line); g.drawRoundedRectangle (r, 4, 1); words().draw (g, text); }
    void mouseUp (const juce::MouseEvent& e) override { if (e.mouseWasClicked()) panel.view.showMod (mod, from); }
    ModsPanel& panel; const Mod& mod; const Schematic& from; juce::String changes, wrong; bool on; juce::ToggleButton tick; SourceLink link; juce::Rectangle<float> text; int linkHeight = 18;
};
struct ModsPanel::Content : public juce::Component { std::vector<std::unique_ptr<Card>> cards; };

ModsPanel::ModsPanel (SolderProcessor& p, SchematicView& v) : proc (p), view (v), content (std::make_unique<Content>())
{
    for (auto* b : { &before, &after }) { b->onClick = [this, b] { compare (b == &before); }; addAndMakeVisible (b); } before.setConnectedEdges (juce::Button::ConnectedOnRight); after.setConnectedEdges (juce::Button::ConnectedOnLeft);
    before.setTooltip ("Hear the amp without its mods. Your other changes and the knobs stay."); after.setTooltip ("Hear the amp with its mods");
    vp.setViewedComponent (content.get(), false); vp.setScrollBarsShown (true, false); vp.setScrollBarThickness (9); addAndMakeVisible (vp);
}
ModsPanel::~ModsPanel() = default;

void ModsPanel::compare (bool without)
{
    auto& amp = proc.amp(); const auto* original = findOriginal (amp.schematic(), SolderProcessor::originals());
    if (without && original != nullptr) { const auto bare = withoutMods (SolderProcessor::mods(), amp.schematic(), *original); amp.audition (&bare); } else amp.audition (nullptr);
}

void ModsPanel::toggle (const Mod& m)
{
    auto& amp = proc.amp(); const auto* original = findOriginal (amp.schematic(), SolderProcessor::originals()); if (original == nullptr || proc.focused() > 0) return;
    auto s = amp.schematic(); std::string why; const bool ok = m.isIn (s, *original) ? m.takeOut (s, *original, why) : putIn (m, SolderProcessor::mods(), s, *original, why); if (! ok) { shown.clear(); refresh(); return; }
    view.commit (s); refresh(); view.showMod (m, *original);
}

void ModsPanel::refresh()
{
    auto& amp = proc.amp(); const auto& s = amp.schematic(); const bool pedal = proc.focused() > 0; const auto* original = pedal ? nullptr : findOriginal (s, SolderProcessor::originals()); int in = 0, all = 0;
    if (const auto now = (pedal ? "pedal " : "amp ") + s.toText(); now != shown)
    {
        shown = now; content->cards.clear();
        if (original != nullptr) for (auto& m : SolderProcessor::mods()) if (m.isFor (*original))
        {
            const bool on = m.isIn (s, *original); std::string why; if (! on) { auto t = s; if (putIn (m, SolderProcessor::mods(), t, *original, why)) why.clear(); }
            content->cards.push_back (std::make_unique<Card> (*this, m, *original, on, utf (why))); content->addAndMakeVisible (*content->cards.back());
        }
        note = pedal ? "The ready-made mods are for amps. Choose the amp above the schematic to see its mods." : original == nullptr ? "Ready-made mods are for the amps that come with Solder. This one is your own, so change its parts on the schematic." : "There are no ready-made mods for this amp yet. You can still change any part on the schematic.";
        resized(); repaint();
    }
    for (auto& c : content->cards) { ++all; in += c->on; }
    before.setVisible (all > 0); after.setVisible (all > 0); before.setEnabled (in > 0); after.setEnabled (in > 0); before.setToggleState (amp.auditioning(), juce::dontSendNotification); after.setToggleState (in > 0 && ! amp.auditioning(), juce::dontSendNotification);
}

void ModsPanel::resized()
{
    auto r = getLocalBounds().reduced (8, 4); auto top = r.removeFromTop (28); before.setBounds (top.removeFromLeft (top.getWidth() / 2)); after.setBounds (top); r.removeFromTop (8); vp.setBounds (r);
    const int w = r.getWidth() - 12; int y = 0; for (auto& c : content->cards) { const int h = c->heightFor (w); c->setBounds (0, y, w, h); y += h + 6; } content->setSize (w, juce::jmax (1, y));
}

void ModsPanel::paint (juce::Graphics& g)
{
    if (! content->cards.empty()) return; juce::AttributedString a; a.append (note, theme::font (15), theme::chalkDim); a.setLineSpacing (2); a.draw (g, getLocalBounds().reduced (14, 10).toFloat());
}
