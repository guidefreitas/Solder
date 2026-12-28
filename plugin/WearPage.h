// "Parts" page: turns the amp on the drawing into one particular amp, with real tolerances and age, and finds out which parts matter.
#pragma once
#include "PluginProcessor.h"
#include "Theme.h"
#include "../core/Variation.h"

class WearPage : public juce::Component, private juce::Timer
{
public:
    explicit WearPage (SolderProcessor&);
    ~WearPage() override;
    void refresh();                                         // the amp changed
    void paint (juce::Graphics&) override; void resized() override;
    std::function<void (const juce::String&)> onShowPart;    // click on a row
    void measureNow();                                      // blocks; for the screenshot tool
private:
    struct Row { solder::Change c; double esr = -1, level = 0; };
    struct List : public juce::Component { WearPage& o; explicit List (WearPage& w) : o (w) { setMouseCursor (juce::MouseCursor::PointingHandCursor); } void paint (juce::Graphics&) override; void mouseUp (const juce::MouseEvent&) override; };
    struct Job; struct Work { std::atomic<bool> cancel { false }; std::atomic<int> done { 0 }; int total = 0; juce::CriticalSection lock; std::map<std::string, solder::Difference> found; solder::Difference all; std::vector<float> reference; };
    void timerCallback() override; void apply (std::function<void (solder::Unit&)>); void rebuildRows(); void sortRows(); void measure();
    SolderProcessor& proc; juce::Slider tol, wear; juce::Label tolL, wearL, numL; juce::TextButton roll { "Roll another" }, prev { "<" }, next { ">" }, find { "Find what matters" }; juce::ToggleButton on { "Use this unit" };
    juce::Viewport vp; List list { *this }; std::vector<Row> rows; std::string shown; std::shared_ptr<Work> work; std::unique_ptr<juce::ThreadPool> pool; solder::Difference overall { -1, 0 }; juce::Rectangle<int> card, text; bool refreshing = false;
};
