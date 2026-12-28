#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"
#include "Cabinet.h"
#include "NamPlayer.h"

/** A host parameter whose name follows whatever knob the loaded amp puts in that slot. */
class KnobParameter : public juce::AudioParameterFloat
{
public:
    KnobParameter (int slot) : juce::AudioParameterFloat (juce::ParameterID ("knob" + juce::String (slot + 1), 1), "Knob " + juce::String (slot + 1),
                               juce::NormalisableRange<float> (0, 1), 0.5f,
                               juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (v * 10.0f, 1); })
                                                                    .withValueFromStringFunction ([] (const juce::String& t) { return t.getFloatValue() / 10.0f; })), index (slot) {}
    juce::String getName (int maxLen) const override { const juce::ScopedLock sl (lock); return (label.isEmpty() ? "(unused " + juce::String (index + 1) + ")" : label).substring (0, maxLen); }
    void setLabel (const juce::String& s) { const juce::ScopedLock sl (lock); label = s; }
private:
    int index; juce::String label; juce::CriticalSection lock;
};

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

    // --- Amp (message thread) ---------------------------------------------------------------------
    const solder::Schematic& schematic() const { return sch; }
    enum class Edit { newAmp, sameAmp };
    /** newAmp resets the knobs to the amp's own settings; sameAmp keeps them where they are. */
    void setSchematic (const solder::Schematic&, Edit);
    bool undo(); bool redo();
    bool canUndo() const { return ! undoStack.empty(); }
    bool canRedo() const { return ! redoStack.empty(); }

    struct FactoryAmp { juce::String name; solder::Schematic amp; };
    static const std::vector<FactoryAmp>& factoryAmps();
    static juce::File userAmpFolder();
    juce::Result loadAmpFile (const juce::File&);
    juce::Result saveAmpFile (const juce::File&);
    juce::File ampFile;                     // last opened or saved file
    bool modified = false;

    /** Stores the current knob positions into the schematic (so saved amps recall them). */
    solder::Schematic schematicWithKnobs() const;

    AmpEngine engine;
    Cabinet cab;
    NamPlayer nam;
    std::array<KnobParameter*, 16> knobParams {};     // filled while params is constructed: keep this order
    juce::AudioProcessorValueTreeState params;
    std::atomic<float> inPeak { 0 }, outPeak { 0 };
    WaveTap waves;

private:
    void timerCallback() override { engine.setOversampling ((int) pQuality->load()); }
    static juce::AudioProcessorValueTreeState::ParameterLayout layout (std::array<KnobParameter*, 16>&);
    void alignKnobs (Runner&);
    void pullKnobs() noexcept { for (size_t i = 0; i < 16; ++i) engine.knobs[i].store (knobParams[i]->get(), std::memory_order_relaxed); }

    solder::Schematic sch;
    std::vector<std::string> undoStack, redoStack;
    std::vector<juce::String> slotParts;    // which part each knob slot belonged to
    bool useDefaults = true, restoring = false;
    std::atomic<float>*pIn, *pOut, *pCab, *pCabLevel, *pLow, *pHigh, *pQuality, *pBypass;
    juce::AudioBuffer<float> work, side; float mixC = 1, mixN = 0;
    juce::SmoothedValue<float> inGain, outGain;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SolderProcessor)
};
