#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "CircuitSlot.h"
#include "Cabinet.h"
#include "NamPlayer.h"

class SolderProcessor : public juce::AudioProcessor, public juce::ChangeBroadcaster, private juce::Timer
{
public:
    static constexpr float inputVolts = 2.0f;      // amp input volts for a full-scale input at 0 dB trim

    SolderProcessor();
    ~SolderProcessor() override { stopTimer(); }

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Solder"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // --- The signal chain: up to three pedals, then the amp ---------------------------------------
    static constexpr int numPedals = 3, pedalKnobs = 8;
    CircuitSlot& amp() { return *slots[0]; }
    CircuitSlot& pedal (int i) { return *slots[(size_t) i + 1]; }
    CircuitSlot& slot (int i) { return *slots[(size_t) i]; }
    /** The circuit being edited: what the Circuit and Parts pages show. 0 = amp, 1.. = pedals. */
    CircuitSlot& edit() { return *slots[(size_t) focus]; }
    int focused() const { return focus; }
    void setFocus (int);
    void swapPedals (int a, int b);
    bool anyPedalOn() { for (int i = 0; i < numPedals; ++i) if (pedal (i).loaded() && pedal (i).isOn()) return true; return false; }
    bool pedalsOnly = false;                // offline capture: stop after the pedals

    struct Factory { juce::String name; solder::Schematic amp; };
    static const std::vector<Factory>& factoryAmps();
    static const std::vector<Factory>& factoryPedals();
    static juce::File userFolder (bool pedals);
    juce::Result saveSlot (CircuitSlot& s, const juce::File& f) { return s.save (f, cab.builtInIndex()); }
    int chainLatency();

    Cabinet cab;
    NamPlayer nam;
    std::array<KnobParameter*, 16> knobParams {};     // filled while params is constructed: keep this order
    std::array<KnobParameter*, (size_t) (numPedals * pedalKnobs)> pedalParams {}; std::array<juce::AudioParameterBool*, (size_t) numPedals> pedalOn {};
    juce::AudioProcessorValueTreeState params;
    std::atomic<float> inPeak { 0 }, outPeak { 0 };
    WaveTap waves;

private:
    void timerCallback() override { for (auto& s : slots) if (s->loaded()) s->engine.setOversampling ((int) pQuality->load()); }
    juce::AudioProcessorValueTreeState::ParameterLayout layout();
    static const std::vector<Factory>& library (bool pedals);
    /** Mixes a NAM model with the part of the chain it stands in for. */
    bool compare (const float* in, float* circuit, float* scratch, int n, int delay) noexcept;

    std::array<std::unique_ptr<CircuitSlot>, (size_t) numPedals + 1> slots; int focus = 0;
    std::atomic<float>*pIn, *pOut, *pCab, *pCabLevel, *pLow, *pHigh, *pQuality, *pBypass;
    juce::AudioBuffer<float> work, side; double hostRate = 0; int hostBlock = 0; float mixC = 1, mixN = 0;
    juce::SmoothedValue<float> inGain, outGain;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SolderProcessor)
};
