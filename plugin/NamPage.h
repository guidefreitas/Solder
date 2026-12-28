// "NAM" page: load a .nam file, switch between it and the circuit, or hear only the difference.
#pragma once
#include "PluginProcessor.h"
#include "Theme.h"

class NamPage : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit NamPage (SolderProcessor&);
    void refresh(); void load (const juce::File&); void setListen (int);
    void paint (juce::Graphics&) override; void resized() override;
    bool isInterestedInFileDrag (const juce::StringArray& f) override { return f.size() == 1 && f[0].endsWithIgnoreCase (".nam"); }
    void filesDropped (const juce::StringArray& f, int, int) override { over = false; load (juce::File (f[0])); } void fileDragEnter (const juce::StringArray&, int, int) override { over = true; repaint(); } void fileDragExit (const juce::StringArray&) override { over = false; repaint(); }
    std::function<void()> onChange;
private:
    void timerCallback() override;
    SolderProcessor& proc; juce::TextButton open { "Load NAM file..." }, remove { "Remove" }, which[3]; juce::ComboBox part; juce::ToggleButton lite { "Use the lite network" }; std::unique_ptr<juce::FileChooser> chooser; juce::String error; juce::Rectangle<int> infoArea, liveArea; bool over = false; float shownError = -1;
};
