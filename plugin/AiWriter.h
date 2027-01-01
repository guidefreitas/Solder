// Has a language model design a circuit: asks it, draws and tests what comes back, returns the faults for repair, and keeps the
// best version that works. One conversation at a time. It goes on while the window is closed.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "AiClient.h"
#include "CircuitSlot.h"
#include "../core/Check.h"

class AiWriter : private juce::Thread
{
public:
    AiWriter() : juce::Thread ("Solder AI") {}
    ~AiWriter() override;

    struct Line { enum Who { player, model, app, trouble } who = app; juce::String text, name; };
    struct Result { solder::Schematic circuit; solder::CircuitCheck check; juce::String about, model; CircuitSlot::Kind kind = CircuitSlot::pedalKind; int number = 0; bool valid() const { return number > 0; } };
    struct State { std::vector<Line> lines; Result result; bool busy = false; juce::String doing; CircuitSlot::Kind kind = CircuitSlot::pedalKind; int read = 0, written = 0; double seconds = 0; };

    // Message thread
    /** A new request or, when the conversation is about the same kind of circuit, a change to the last one. from: a circuit to start from. False when it's still busy. */
    bool ask (const juce::String& request, CircuitSlot::Kind, const solder::Schematic* from = nullptr);
    void stop();
    void startOver();                                    // forgets the conversation and its circuit
    State state() const;
    int version() const { return changes.load(); }       // another number when state() has changed
    bool busy() const { return working; }
    bool talking() const;                                // there's something to follow up on

    static constexpr int mostRounds = 7;
    static const juce::String& instructions();           // what every conversation begins with
    static juce::String circuitIn (const juce::String& reply, juce::String* rest = nullptr);

private:
    void run() override; void note (Line::Who, const juce::String&, const juce::String& name = {}); void doing (const juce::String&); void finish();
    /** Draws and tests it. Returns what the model should know; works: whether the circuit is fit for playing. */
    juce::String test (const juce::String& parts, const juce::String& about, bool& works);
    mutable juce::CriticalSection lock; State now; std::atomic<int> changes { 0 }; std::atomic<bool> working { false }, cancelled { false }; juce::uint32 began = 0;
    std::vector<AiMessage> talk; size_t asked = 0; juce::String wish, firstWish, designer; CircuitSlot::Kind kind = CircuitSlot::pedalKind; AiChoice choice; AiClient client;
};
