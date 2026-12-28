// "EQ" page: the equalizer's points on a frequency plot, over live spectra of the sound before and after it.
#pragma once
#include "CabPage.h"

/** Up to ten points to drag, and the two spectra behind them. */
class EqGraph : public DragSheet
{
public:
    explicit EqGraph (SolderProcessor& p) : DragSheet (p, "Equalizer curve") { selected = -1; before.fill ((float) floorDb); after = before; setDescription ("Drag a point to change its frequency and gain. Arrow keys move the selected one, Delete removes it."); }
    void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override; void mouseDoubleClick (const juce::MouseEvent&) override; void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override; bool keyPressed (const juce::KeyPress&) override;
    void analyse();                                          // takes a new picture of the sound; the page does this while it's on screen
    float levelAt (bool after, double hz) const;             // what the spectrum shows, in dB below a full-scale sine
    std::function<void (int type, double hz, double gain)> onAdd; std::function<void (int)> onRemove;
    static constexpr double lowest = 20, highest = 20000, gainSpan = 24, floorDb = -96;
private:
    juce::Rectangle<float> plot() const; float xOf (double hz) const, yOf (double db) const; double hzAt (float x) const, dbAt (float y) const;
    std::vector<Handle> handles() override; std::vector<juce::String> idsOf (int) override; void moveTo (int, juce::Point<float>) override; void nudge (int, float, float) override;
    /* The last half of the transform stays empty, for a finer reading between its lines. */ static constexpr int order = 14, fftSize = 1 << order, heard = fftSize / 2, points = 320; static double showHz (int i) { return lowest * std::pow (highest / lowest, i / (points - 1.0)); }
    using Trace = std::array<float, (size_t) points>; void drawTrace (juce::Graphics&, const Trace&, juce::Colour, bool fill);
    juce::dsp::FFT fft { order }; std::vector<float> window, work, power; Trace before, after; int lastWrite = -1, stale = 0; bool sounding = false;
};

class EqPage : public juce::Component, private juce::Timer
{
public:
    explicit EqPage (SolderProcessor&); void refresh(); void paint (juce::Graphics&) override; void resized() override;
    EqGraph& curve() { return graph; } void add (int type, double hz = 0, double gain = 0); void remove (int); void select (int);
private:
    /** One of the ten points in the row under the plot. */
    struct Chip : public juce::Button { Chip (int i) : juce::Button ("Point " + juce::String (i + 1)), index (i) {} void paintButton (juce::Graphics&, bool, bool) override; int index; EqBand band; bool chosen = false; };
    void timerCallback() override; void build();
    SolderProcessor& proc; EqGraph graph; juce::ToggleButton on { "Equalizer on" }, pointOn { "On" }; juce::TextButton adds[EqBand::numTypes - 1], removeB { "Remove" }; BarSetting level; std::vector<std::unique_ptr<Chip>> chips; juce::AudioProcessorValueTreeState::ButtonAttachment onA; std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> pointA;
    std::unique_ptr<PickSetting> type, slope; std::unique_ptr<BarSetting> freq, gain, q; Equalizer::Bands shown {}; int built = -1, full = 0; bool wasOn = true; juce::Rectangle<int> heading, addLabel, hint;
};
