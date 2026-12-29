#pragma once
#include "SchematicView.h"

/** The ready-made mods for the amp that is loaded: put them in and take them out, and compare the sound with and without them. */
class ModsPanel : public juce::Component
{
public:
    ModsPanel (SolderProcessor&, SchematicView&); ~ModsPanel() override;
    void refresh(); void paint (juce::Graphics&) override; void resized() override;
    /** Plays the amp without its mods, or as it is. */
    void compare (bool without);
    void toggle (const solder::Mod&);
private:
    struct Card; struct Content;
    SolderProcessor& proc; SchematicView& view; juce::TextButton before { "Before" }, after { "After" }; std::unique_ptr<Content> content; juce::Viewport vp; juce::String note; std::string shown;
};
