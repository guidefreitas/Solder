// One circuit in the signal chain, the amp or a pedal: its schematic, the engine playing it, its knobs, file and undo history.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"

/** A host parameter whose name follows whatever knob the loaded circuit puts in that slot. */
class KnobParameter : public juce::AudioParameterFloat
{
public:
    KnobParameter (const juce::String& id, const juce::String& fallback, const juce::String& pre = {})
        : juce::AudioParameterFloat (juce::ParameterID (id, 1), fallback, juce::NormalisableRange<float> (0, 1), 0.5f,
                                     juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (v * 10.0f, 1); })
                                                                          .withValueFromStringFunction ([] (const juce::String& t) { return t.getFloatValue() / 10.0f; })), unused ("(unused " + fallback.toLowerCase() + ")"), prefix (pre) {}
    juce::String getName (int maxLen) const override { const juce::ScopedLock sl (lock); return (label.isEmpty() ? unused : prefix + label).substring (0, maxLen); }
    void setLabel (const juce::String& s) { const juce::ScopedLock sl (lock); label = s; }
    juce::String getLabelOnly() const { const juce::ScopedLock sl (lock); return label; }
private:
    juce::String unused, prefix, label; juce::CriticalSection lock;
};

/** Ties a slider to a panel parameter as a rotary switch: whole positions from 1 to steps. */
inline std::unique_ptr<juce::ParameterAttachment> attachRotary (juce::RangedAudioParameter& prm, juce::Slider& s, int steps)
{
    s.setRange (1, steps, 1); s.setNumDecimalPlacesToDisplay (0);
    auto a = std::make_unique<juce::ParameterAttachment> (prm, [&s, steps] (float v) { s.setValue (1 + v * (float) (steps - 1), juce::dontSendNotification); });
    auto* p = a.get();
    s.onDragStart = [p] { p->beginGesture(); }; s.onDragEnd = [p] { p->endGesture(); };
    s.onValueChange = [p, &s, steps] { const auto v = (float) ((s.getValue() - 1) / (steps - 1)); if (s.isMouseButtonDown()) p->setValueAsPartOfGesture (v); else p->setValueAsCompleteGesture (v); };
    a->sendInitialUpdate(); return a;
}

class CircuitSlot
{
public:
    enum Edit { newAmp, sameAmp };
    enum Kind { ampKind, pedalKind, rackKind };
    CircuitSlot (int index, Kind, std::vector<KnobParameter*> knobs, juce::AudioParameterBool* onSwitch);

    const int index; const Kind kind;       // index: 0 = the amp, 1.. = pedals, in signal order, then the effects rack
    bool isPedal() const { return kind == pedalKind; }
    bool isRack() const { return kind == rackKind; }          // studio gear after the cabinet: two of the same, for left and right
    bool loaded() const { return filled.load(); }
    bool isOn() const { return on == nullptr || on->get(); }
    juce::String title() const { return juce::String::fromUTF8 (sch.title.c_str()); }

    // Message thread
    const solder::Schematic& schematic() const { return sch; }
    /** newAmp resets the knobs to the circuit's own settings; sameAmp keeps them where they are. */
    void setSchematic (const solder::Schematic&, Edit);
    void clear();                           // not for the amp: takes it off the board or out of the rack
    /** Plays another version of this circuit for comparing, without changing anything else; null, or any edit, brings the circuit itself back. */
    void audition (const solder::Schematic*);
    bool auditioning() const { return other; }
    bool undo(); bool redo();
    bool canUndo() const { return ! undoStack.empty(); }
    bool canRedo() const { return ! redoStack.empty(); }
    void clearHistory() { undoStack.clear(); redoStack.clear(); }
    /** Stores the current knob positions into the schematic (so saved files recall them). */
    solder::Schematic schematicWithKnobs() const;
    static juce::Result read (const juce::File&, solder::Schematic&);
    juce::Result load (const juce::File&);
    juce::Result save (const juce::File&, int cabinet = -1);
    juce::File file;                        // last opened or saved file
    bool modified = false;
    int drawing = 0;                        // changes when a different circuit comes in, not when this one is edited
    bool canSplit() const { return splittable.load(); }
    void keepKnobs() { useDefaults = false; }
    int latency() const { auto r = engine.current(); return loaded() && r ? r->latencySamples() : 0; }

    std::vector<KnobParameter*> knobs; juce::AudioParameterBool* on;
    AmpEngine engine;
    std::function<void()> onChange, onLatency, onRename; std::function<void (const solder::Schematic&)> onNew; std::function<int()> cabinetNow;      // which cabinet preset is in use, or -1

    // Audio thread
    void pullKnobs() noexcept { for (size_t i = 0; i < knobs.size(); ++i) engine.knobs[i].store (knobs[i]->get(), std::memory_order_release); }
    void prepare (double rate, int block, const SimQuality&);
    /** A pedal in line: 1.0 = volts, in and out. Switched off it passes the signal straight through, delayed to match. */
    void processPedal (float* x, int n, float volts) noexcept;
    /** The same for studio gear, which plays both channels. Its circuits run at the host's rate, so nothing is delayed. */
    void processRack (float* left, float* right, int n, float volts) noexcept;
    bool playing() const noexcept { return mix > 0 || send > 0 || (loaded() && (isOn() || (isRack() && calm < calmFor))); }
    void restRack() noexcept { mix = send = 0; heard = calm = 0; }   // out of the rack: comes back with a fade

private:
    void alignKnobs (Runner&);
    solder::Schematic sch; std::atomic<bool> filled { false }, splittable { false };
    struct Step { std::string text; juce::File file; bool modified = false, other = false; int cab = -1; };      // other: a different circuit, so its knobs, file and cabinet come back as well
    Step now (bool other) const;
    bool restore (std::vector<Step>& from, std::vector<Step>& to);
    std::vector<Step> undoStack, redoStack;
    std::vector<juce::String> slotParts;    // which part each knob slot belonged to
    bool useDefaults = true, restoring = false, other = false;
    std::vector<float> wet, wetRight; std::array<float, 64> past {}; std::atomic<const Runner*> removed { nullptr }; int pp = 0; float mix = 0, step = 0.004f, lag = 0, send = 0; int heard = 0, settle = 1200, calm = 0, calmFor = 0;       // for studio gear. send, heard: how much of the sound goes in, and for how long it has had all of it. calm: for how long it has had silence
};
