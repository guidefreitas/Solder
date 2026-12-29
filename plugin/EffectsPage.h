// "Effects" page: the delay on the left, the reverb on the right, each with a drawing of what it does.
#pragma once
#include "CabPage.h"

/** The repeats on a time axis. Drag the first one to set the time. */
class DelayView : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit DelayView (SolderProcessor& p) : proc (p) { setTitle ("Repeats"); setTooltip ("Drag sideways to set the delay time"); }
    void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override;
private:
    float span() const; juce::Rectangle<float> plot() const; SolderProcessor& proc; bool dragging = false; float from = 0, scale = 2;
};

/** How the reverb dies away, or the loaded impulse response. */
class ReverbView : public juce::Component
{
public:
    explicit ReverbView (SolderProcessor& p) : proc (p) { setTitle ("Decay"); } void paint (juce::Graphics&) override; void refresh() { shape = proc.reverb.shape (300); repaint(); }
private:
    SolderProcessor& proc; std::vector<float> shape;
};

class EffectsPage : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit EffectsPage (SolderProcessor&); void refresh(); void paint (juce::Graphics&) override; void paintOverChildren (juce::Graphics&) override; void resized() override;
    void loadIR (const juce::File&); void tap (juce::uint32 milliseconds);        // one press of the Tap button
    bool isInterestedInFileDrag (const juce::StringArray& f) override { return f.size() == 1 && juce::File (f[0]).hasFileExtension ("wav;aif;aiff;flac"); } void filesDropped (const juce::StringArray& f, int, int) override { over = false; loadIR (juce::File (f[0])); repaint(); }
    void fileDragEnter (const juce::StringArray&, int, int) override { over = true; repaint(); } void fileDragExit (const juce::StringArray&) override { over = false; repaint(); }
private:
    void timerCallback() override; void follow(); void choose();
    SolderProcessor& proc; DelayView repeats; ReverbView decayView; juce::ToggleButton delayOn { "Delay" }, reverbOn { "Reverb" }, sync { "Follow the tempo" }, ping { "Ping-pong" }; juce::TextButton delayType[2], reverbType[3], tapB { "Tap" }, load { "Load file..." }, removeB { "Remove" }; juce::AudioProcessorValueTreeState::ButtonAttachment dA, rA, sA, pA;
    PickSetting note; BarSetting time, bpm, feedback, delayMix, wow, delayLow, delayHigh, decay, pre, damp, reverbLow, reverbHigh, width, reverbMix;
    juce::Rectangle<int> left, right, fileRow, tempoRow; std::vector<juce::uint32> taps; std::unique_ptr<juce::FileChooser> chooser; juce::String message, seen; bool isError = false, over = false;
};
