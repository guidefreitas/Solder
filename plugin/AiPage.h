#pragma once
#include "PluginProcessor.h"
#include "AiWriter.h"
#include "Theme.h"

/** Describe a pedal, an amp or a piece of studio gear in words, and a language model designs its circuit. */
class AiPage : public juce::Component, private juce::Timer
{
public:
    explicit AiPage (SolderProcessor&); ~AiPage() override;
    void paint (juce::Graphics&) override; void resized() override; void visibilityChanged() override;
    void refresh();
    void setKind (CircuitSlot::Kind);
    void setRequest (const juce::String& t) { request.setText (t); }
    void send();
    std::function<void (const solder::Schematic&, CircuitSlot::Kind)> onPlay;
private:
    struct Talk; struct Card;
    void timerCallback() override; void showChoice(); void saveChoice(); void saveKey(); void checkKey (bool saved); const CircuitSlot* loaded() const; juce::String askText() const;
    SolderProcessor& proc; CircuitSlot::Kind kind = CircuitSlot::pedalKind; AiChoice choice; int seen = -1; bool wasBusy = false, hasKey = false; juce::String progress, keyNote; bool keyBad = false;
    juce::TextButton kinds[3], go, over { "Start over" }, keep { "Save key" }, forget { "Forget key" }; struct Request : public juce::TextEditor        // JUCE's own hint is cut off after one line
    { juce::String hint; void paintOverChildren (juce::Graphics& g) override { juce::TextEditor::paintOverChildren (g); if (! isEmpty()) return; juce::AttributedString a; a.append (hint, theme::font (16), theme::chalkDim); a.draw (g, getLocalBounds().toFloat().reduced (6, 5)); } } request; juce::TextEditor key, address; juce::ToggleButton from; juce::ComboBox provider, model; juce::HyperlinkButton getKey;
    std::unique_ptr<Talk> talk; std::unique_ptr<Card> card; juce::Viewport vp; juce::Rectangle<int> titleArea, setupArea, noteArea, statusArea, emptyArea; juce::String privacy() const;
};
