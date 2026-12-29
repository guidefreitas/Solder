// The tuner: covers the page while it's open, and the sound is muted.
#pragma once
#include "CabPage.h"
#include "../core/PitchFinder.h"

class TunerPage : public juce::Component, private juce::Timer
{
public:
    explicit TunerPage (SolderProcessor&); ~TunerPage() override { proc.tuner.on = false; }
    void open (bool); void paint (juce::Graphics&) override; void resized() override;
    void listen (double dt);                                 // takes a reading, dt seconds after the last one. The page does this while it's open
    const solder::TunerReading& shown() const { return reading; }
    double a4() const { return reference.getValue(); } void setA4 (double hz) { reference.setValue (hz); }
    std::function<void()> onClose;
    static constexpr double inTune = 2;                      // cents either way
private:
    void timerCallback() override;
    SolderProcessor& proc; solder::PitchFinder finder; solder::TunerReading reading; std::vector<float> heard; int lastWrite = -1; double silent = 0; bool running = true; juce::uint32 lastTick = 0;
    juce::Slider reference { juce::Slider::LinearBar, juce::Slider::TextBoxLeft }; juce::TextButton close { "Close" }; juce::Rectangle<int> heading, refLabel, sheet;
};
