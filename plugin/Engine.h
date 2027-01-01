// Runs a Circuit inside an audio callback: oversampling, knob smoothing, glitch-free hot swapping while the
// schematic is being edited, and the taps the editor reads (node voltages, tube readings, scope).
#pragma once
#include <juce_dsp/juce_dsp.h>
#include <juce_events/juce_events.h>
#include "../core/SplitCircuit.h"
#include "../core/Variation.h"
#include "../core/SpeakerLoad.h"
#include "../core/Guitar.h"
#include "../core/Mods.h"
#include "../core/Rack.h"
#include "HalfRate.h"
#include "Quality.h"

struct ScopeBuffer
{
    static constexpr int size = 16384;
    std::array<std::atomic<float>, size> data {};
    std::atomic<int> write { 0 };
    void push (float x) noexcept { const int w = write.load (std::memory_order_relaxed); data[(size_t) w].store (x, std::memory_order_relaxed); write.store ((w + 1) % size, std::memory_order_release); }
};

/** What the two-channel scope shows: amp input in volts, amp output and final output in units of full scale, and the amp's input after the pedals in volts. */
struct WaveTap
{
    static constexpr int size = 16384;
    std::array<std::array<std::atomic<float>, size>, 4> data {};
    std::atomic<int> write { 0 };
    void put (int ch, int offset, float x) noexcept { data[(size_t) ch][(size_t) ((write.load (std::memory_order_relaxed) + offset) % size)].store (x, std::memory_order_relaxed); }
    void advance (int n) noexcept { write.store ((write.load (std::memory_order_relaxed) + n) % size, std::memory_order_release); }
};

/** Keeps one panel control per name: same-kind parts that share a name are ganged. Expects entries with label and sw, in panel order. */
template <class Entries> void dropGanged (Entries& e)
{
    for (size_t i = 0; i < e.size(); ++i)
        for (size_t j = 0; j < i; ++j) if (e[i].label == e[j].label && e[i].sw == e[j].sw) { e.erase (e.begin() + (std::ptrdiff_t) i--); break; }
}

/** The guitar, as far as a circuit is concerned. The voltage it gets already has the pickup and cable in it, into 1 megohm. */
struct GuitarPlug { solder::GuitarSpec spec; int version = 0; bool here = false; };       // here: it's plugged into this circuit. version: changes with spec

/** What the amp is plugged into. volts: 1 = what it's wired for. hz: 0 = as drawn. */
struct PowerLine { double volts = 1, hz = 0; };

/** One playable build of a schematic: circuit + matching oversampler. */
class Runner
{
public:
    static std::shared_ptr<Runner> create (const solder::Schematic&, double hostRate, const SimQuality&, std::vector<solder::Diagnostic>&, PowerLine line = {});

    /** One input; output in units of full scale. right: where the second output goes; without it, out gets both sides mixed. Amps with one output give the same on both. */
    void process (const float* in, float* out, float* right, int n, const std::array<std::atomic<float>, 16>& knobs, double inputVolts, ScopeBuffer* scope, int probeNode, const GuitarPlug& plug, const std::atomic<int>* knobsFrom = nullptr, const float* inRight = nullptr) noexcept;        // knobsFrom: the first drawing that the knobs belong to, see AmpEngine::leaveKnobs()
    void snapControls (const std::array<std::atomic<float>, 16>& knobs) noexcept;
    void eraseTapes() noexcept { circuit->eraseTapes(); if (twin) twin->eraseTapes(); }
    void setLine (PowerLine l) noexcept { circuit->setMains (l.volts); circuit->setMainsHz (l.hz); }
    /** Carries on mid-note where another build of the same drawing is. */
    void takeOver (Runner&) noexcept;
    int drawing = 0;                                  // which drawing this plays: builds with the same number can take over from each other. 0: none of them
    int load = 0;                                     // which cabinet it drives
    int which = 0;                                    // which amp or pedal, however it was edited since

    struct Slot { juce::String part, label; float def = 0.5f; bool isSwitch = false; int control = -1; std::vector<int> ganged; };   // ganged: other parts with the same panel name
    std::vector<Slot> slots;                          // panel controls in order, at most 16

    int latencySamples() const { return latency; }              // the same at every quality, so that changing it doesn't move the sound or upset the host
    bool isSplit() const { return circuit->isSplit(); }
    double internalRate() const { return rate; }
    bool isStereo() const { return stereo; }                    // two outputs, one per speaker
    float outputGain() const { return (float) gain; }          // the output probe's level
    float outputVolts() const { return (float) fullScale; }     // volts at the probe for an output of 1.0
    enum { queued = 0, live = 1, retired = 2 };
    std::atomic<int> stage { queued };

    // Display taps
    std::vector<std::atomic<float>> nodeVolts;
    struct Tube { std::atomic<float> volts { 0 }, amps { 0 }, screen { 0 }, watts { 0 }; float maxWatts = 1; juce::String part; std::string model; };
    std::vector<std::unique_ptr<Tube>> tubes;
    std::string title;                                          // of the schematic it was built from
    std::atomic<int> failures { 0 };
    std::atomic<float> reduction { 0 };                         // of a compressor: dB it is turning down now

private:
    void setSlot (size_t) noexcept;
    std::unique_ptr<solder::SplitCircuit> circuit;
    std::unique_ptr<solder::SplitCircuit> twin; solder::StereoPair pair;       // studio gear comes in twos: this one plays the right channel
    bool same = true; int alike = 0;                                            // same: both channels have been equal so far, and one circuit does for both
    std::unique_ptr<juce::dsp::Oversampling<double>> os; std::unique_ptr<HalfRate> reducer;      // above the host's rate, or below it
    std::array<float, 128> heard {}; int heardPos = 0;                                              // the last of the input, in volts, for the filters of whoever takes over
    std::array<std::array<float, 64>, 2> past {}; int pastPos = 0, wait = 0;                      // evens out the delay between qualities
    juce::AudioBuffer<double> buf;
    std::array<float, 16> smooth {};
    std::vector<double> nodeTmp, nodeAcc;
    std::vector<solder::TubeReading> readTmp;
    int factor = 2, latency = 0, tapCount = 0, tapAcc = 0; bool stereo = false;
    double rate = 96000, hostRate = 48000, fullScale = 25, gain = 1;
    bool guitar = false; solder::GuitarNetwork pickup; int pickupVersion = -1; double plugged = 0;       // plugged: 0..1, how much of the input's load the guitar feels
};

class AmpEngine : private juce::Thread, private juce::AsyncUpdater
{
public:
    AmpEngine();
    ~AmpEngine() override;

    /** Queue a rebuild on the background thread. */
    void setSchematic (const solder::Schematic&);
    /** The cabinet that loads the amp, for speakers that follow the Cabinet page. A change of load goes on mid-note. */
    void setCabinet (const solder::CabinetSpec&);
    solder::Schematic withCabinet (const solder::Schematic& s) const { const juce::ScopedLock sl (lock); return hasCabinet ? solder::applyCabinet (s, cabinet) : s; }
    /** Build right now, on the calling thread (used when the host prepares playback). */
    void prepare (double hostRate, int maxBlock, const SimQuality&);
    /** Changes to another quality without interrupting the sound, as soon as that version is built. */
    void setQuality (const SimQuality&);
    SimQuality quality() const { const juce::ScopedLock sl (lock); return wanted; }
    static int factorFor (int oversampling, double hostRate);
    static int maxHalvings (int oversampling, double hostRate);       // before the simulation's rate drops below 44.1 kHz
    static int latencyFor (int oversampling, double hostRate);
    bool changing() const noexcept { return prev != nullptr; }        // audio thread: two versions are playing
    bool swapping() const noexcept { return swap != noSwap; }         // audio thread: another circuit is on its way in, and nothing useful comes out

    /** Returns true when out and right differ, false for one signal (then right, if given, is a copy). Without right, both sides are mixed into out. */
    bool process (const float* in, float* out, int n, double inputVolts, float* right = nullptr, const float* inRight = nullptr) noexcept;       // inRight: for studio gear, which plays both channels

    std::array<std::atomic<float>, 16> knobs {};      // written from host parameters, 0..1
    // Where the amp has a Variac: its voltage for an amp wired for 120 V (one wired for 240 V has twice that on its Variac and the same in its circuit), and
    // the line's frequency, 0 = 50 Hz, 1 = 60 Hz. A new build starts warmed up on this line
    const std::atomic<float> *variac = nullptr, *lineFrequency = nullptr;
    static constexpr double nominalMains = 120;
    PowerLine line() const noexcept { PowerLine l; if (variac != nullptr) l.volts = variac->load (std::memory_order_relaxed) / nominalMains; if (lineFrequency != nullptr) l.hz = lineFrequency->load (std::memory_order_relaxed) > 0.5f ? 60 : 50; return l; }
    /** Call before giving the knobs to another circuit: until it plays, the one playing keeps the positions it had, as its knobs mean something else. */
    void leaveKnobs() { const juce::ScopedLock sl (lock); knobsFrom = drawing + 1; ++circuit; }
    void leaveKnobsOf (const Runner& r) { if (r.drawing > knobsFrom.load()) knobsFrom = r.drawing; }
    std::atomic<int> probeNode { 0 };
    GuitarPlug plug;                                  // audio thread: set before process()
    int whole = 0;                                    // audio thread: how long the host's block is, when process() gets it in pieces
    ScopeBuffer scope;
    std::atomic<float> cpuLoad { 0 };

    // Message thread
    std::shared_ptr<Runner> current() const { return shown; }
    const Runner* live() const noexcept { return cur; }        // audio thread only
    void eraseTapes() noexcept { for (auto* r : { cur, prev, incoming }) if (r != nullptr) r->eraseTapes(); }        // audio thread only
    const std::vector<solder::Diagnostic>& diagnostics() const { return diags; }
    bool isBuilding() const { return building.load(); }
    void finishNow() { handleUpdateNowIfNeeded(); }            // message thread: take over a circuit that's already built, without waiting for the message loop
    std::function<void (Runner&)> onNewRunner;        // called just before a new build goes live, to line knobs up
    std::function<void()> onBuildFinished;

private:
    void run() override;
    void handleAsyncUpdate() override;
    void publish (std::shared_ptr<Runner>);
    void collect();

    struct Request { solder::Schematic s; double rate = 0; SimQuality quality; int id = 0, drawing = 0, load = 0, circuit = 0; };
    void request();
    struct Result { std::shared_ptr<Runner> r; std::vector<solder::Diagnostic> d; int id = 0; };
    juce::CriticalSection lock;                       // never taken by the audio thread's process()
    Request pending; bool hasPending = false;
    Result finished; bool hasFinished = false;
    solder::Schematic drawn; solder::CabinetSpec cabinet; bool hasCabinet = false;       // schematic: the drawing with its load and its unit applied
    solder::Schematic schematic, good;                 // good: the last one that could be built
    double hostRate = 0; int maxBlock = 512, drawing = 0, load = 0, circuit = 0; SimQuality wanted; std::atomic<int> requestId { 0 };
    std::atomic<bool> building { false };

    std::atomic<Runner*> next { nullptr };
    Runner *cur = nullptr, *prev = nullptr;           // audio thread only
    int fadePos = 0, fadeLen = 1024, longFade = 1024, settle = 0;
    // Another amp or pedal isn't faded over the old one: both together can take more time than there is, and one that starts in the middle of a note makes a
    // thump. The old one fades out, the new one listens for a moment unheard, and then fades in
    enum Swap { noSwap, goingOut, listening }; Swap swap = noSwap; int swapPos = 0; bool wide = false; Runner* incoming = nullptr; std::atomic<int> knobsFrom { 0 };
    static constexpr double outSeconds = 0.005, listenSeconds = 0.04, inSeconds = 0.015;
    std::vector<float> fadeBuf, fadeRight;
    std::vector<std::shared_ptr<Runner>> alive;
    std::shared_ptr<Runner> shown;
    std::vector<solder::Diagnostic> diags;
};
