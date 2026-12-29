// The pedalboard: up to three pedals in front of the amp, each with its own circuit, knobs and footswitch.
#pragma once
#include "PluginProcessor.h"
#include "Theme.h"

/** Round metal footswitch. */
class Footswitch : public juce::Button
{
public:
    Footswitch() : juce::Button ("Footswitch") { setClickingTogglesState (true); }
    void paintButton (juce::Graphics&, bool over, bool down) override;
};

class PedalBox : public juce::Component
{
public:
    PedalBox (SolderProcessor&, int number);
    void refresh(); void followGuitar(); void paint (juce::Graphics&) override; void resized() override;
    std::function<void (int, juce::Component*)> onMenu; std::function<void (int)> onEdit, onMove, onRemove;       // pedal number, or for onMove the left one of the two to swap
private:
    struct Control { std::unique_ptr<juce::Slider> knob; std::unique_ptr<juce::ToggleButton> toggle; std::unique_ptr<juce::SliderParameterAttachment> ka; std::unique_ptr<juce::ParameterAttachment> ta; juce::String name, part; };
    CircuitSlot& slot() { return proc.pedal (number); }
    SolderProcessor& proc; const int number; std::vector<Control> controls; juce::String signature; juce::TextButton choose, circuit { "Circuit" }, left { "<" }, right { ">" }, remove { "Remove" }; Footswitch foot; std::unique_ptr<juce::ParameterAttachment> footA; juce::Rectangle<int> box; juce::Point<int> led;
};

class PedalsPage : public juce::Component
{
public:
    explicit PedalsPage (SolderProcessor&);
    void refresh(); void paint (juce::Graphics&) override; void resized() override;
    /** Loudest recent guitar peak: at the first pedal in volts, and as it came in, where 1 is the interface's full scale. */
    void setGuitar (float volts, float raw);
    PedalBox& box (int i) { return *boxes[(size_t) i]; }
private:
    SolderProcessor& proc; std::array<std::unique_ptr<PedalBox>, (size_t) SolderProcessor::numPedals> boxes; float peak = 0; int held = 0, clipped = 0; juce::String level; juce::Rectangle<int> levelArea; juce::ToggleButton autoLevel { "Auto level to 0.5 V" }; juce::AudioProcessorValueTreeState::ButtonAttachment autoA;
};
