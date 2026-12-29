// "Guitar" page: the guitar and cable you play, the ones you want to hear, and what the difference does to the sound.
#pragma once
#include "CabPage.h"

/** Response of both guitars up to the end of the cable. */
class GuitarPlot : public juce::Component
{
public:
    explicit GuitarPlot (SolderProcessor& p) : proc (p) { setTitle ("Frequency response"); setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics&) override;
private:
    SolderProcessor& proc;
};

class GuitarPage : public juce::Component, private juce::Timer
{
public:
    explicit GuitarPage (SolderProcessor&); void refresh() { seen.clear(); follow(); } void paint (juce::Graphics&) override; void resized() override;
private:
    void timerCallback() override { if (isShowing()) follow(); } void follow();
    SolderProcessor& proc; GuitarPlot plot; juce::ToggleButton on { "Guitar and cable" }; juce::AudioProcessorValueTreeState::ButtonAttachment onA; PickSetting myPickup, myInput, pickup; BarSetting myCable, cable;
    juce::Slider volume { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox }, tone { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox }; juce::AudioProcessorValueTreeState::SliderAttachment volumeA, toneA;
    juce::TextButton keep { "Use this for new projects" }; juce::Rectangle<int> left, right, mineText, leftHead, into; juce::String seen, target; int kept = 0;
};
