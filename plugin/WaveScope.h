// Two-channel oscilloscope: what goes into the amp and what comes out, on the same time base.
#pragma once
#include "PluginProcessor.h"
#include "Theme.h"

class WaveScope : public juce::Component, private juce::Timer
{
public:
    explicit WaveScope (SolderProcessor&);
    void paint (juce::Graphics&) override; void resized() override;
    void capture();                         // takes a new picture; the timer does this while the scope is on screen
    void setOverlay (bool b) { overlay.setToggleState (b, juce::sendNotificationSync); }
private:
    struct Trace { std::vector<float> d; float lo = 0, hi = 0, mean = 0, rms = 0, span = 0; };
    void timerCallback() override; void drawTrace (juce::Graphics&, juce::Rectangle<float>, const Trace&, juce::Colour); void grid (juce::Graphics&, juce::Rectangle<float>);
    float at (const Trace&, double) const;
    SolderProcessor& proc; Trace in, out; double start = 0, perDiv = 0.002, freq = 0; int lastWrite = -1, stale = 0;
    juce::ComboBox time, source; juce::ToggleButton overlay { "Overlay" }, hold { "Hold" };
};
