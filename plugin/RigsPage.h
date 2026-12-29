// "Rigs" page: every rig in one list to search and filter, and what the chosen one is made of.
#pragma once
#include "PluginProcessor.h"
#include "Theme.h"

class RigsPage : public juce::Component, private juce::ListBoxModel, private juce::Timer
{
public:
    explicit RigsPage (SolderProcessor&); ~RigsPage() override { list.setModel (nullptr); }
    void refresh(); void paint (juce::Graphics&) override; void paintOverChildren (juce::Graphics&) override; void resized() override;
    enum Filter { everything, favorites, group0, own = group0 + 4, numFilters };       // group0: RigPreset::groups() in order
    void setFilter (int); void setSearch (const juce::String&);
    const std::vector<RigPreset>& showing() const { return rows; }
    const RigPreset* current() const;                              // the one that's playing, if it's still in the library
    void step (int);                                         // the next or previous one in the list, as filtered
    void save (bool asNew);                                  // saves over your own rig, or asks for a name
    /** What Save in the panel does. False if it needs another name, or a second press to replace a rig. */
    bool store (const juce::String& name, const juce::String& group, const juce::String& about);
    RigLibrary& library() { return lib; }
    std::function<void (const RigPreset&)> onPick; std::function<void()> onBack; std::function<void (const juce::String&, bool)> onMessage;
private:
    class Row; class StarButton;
    int getNumRows() override { return (int) rows.size(); } void paintListBoxItem (int, juce::Graphics&, int, int, bool) override {} juce::Component* refreshComponentForRow (int, bool, juce::Component*) override; void returnKeyPressed (int) override; juce::String getNameForRow (int) override;
    void timerCallback() override; void rebuild(); void showForm (bool); void removeCurrent(); void fillText();
    SolderProcessor& proc; RigLibrary lib; std::vector<RigPreset> rows; int filter = everything; bool changed = false, form = false, renaming = false; juce::String shownId, replacing;
    juce::TextEditor search, text, name, about; juce::TextButton filters[numFilters], saveB { "Save" }, saveAs { "Save as new rig..." }, back { "Go back" }, rename { "Rename..." }, remove { "Delete" }, ok { "Save" }, cancel { "Cancel" }; juce::ComboBox group; juce::ListBox list; juce::Rectangle<int> card, title, subtitle, formLabels[3]; juce::String empty;
};
