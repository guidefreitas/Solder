// Cabinet section: two close microphones on a modelled cabinet, a room microphone, and an impulse response, each a mixer strip.
// The acoustics (core/CabSim.h, core/RoomSim.h) run on a background thread and hand over impulse responses; playing them is plain convolution.
#pragma once
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_events/juce_events.h>
#include "../core/RoomSim.h"
#include "LongConvolver.h"

/** Everything the impulse responses depend on. */
struct CabSettings
{
    struct Mic { bool on = false; solder::MicPlacement place; bool operator== (const Mic& o) const { return on == o.on && place.model == o.place.model && place.at.x == o.place.at.x && place.at.y == o.place.at.y && place.at.z == o.place.at.z && place.angle == o.place.angle; } };
    solder::CabinetSpec cab; std::array<Mic, 2> mics; bool align = false, roomOn = false, stereo = false; solder::RoomSpec room;       // stereo: the amp drives the left and the right speakers separately
    bool operator== (const CabSettings&) const = default;
};

class Cabinet : private juce::Thread, private juce::AsyncUpdater
{
public:
    enum Strip { micA, micB, room, ir, numStrips };
    struct Channel { bool on = false, solo = false, invert = false; float level = 0, pan = 0; };       // dB, -1..1
    using Mix = std::array<Channel, numStrips>;

    Cabinet(); ~Cabinet() override;
    /** Not while process() runs. Builds what's missing right away, so the first block already has it. */
    void prepare (const juce::dsp::ProcessSpec&, const CabSettings&);
    /** in: one channel, or the left speakers' with the right ones' in `right`. out: stereo, replaced. */
    void process (const float* in, const float* right, juce::AudioBuffer<float>& out, int n, const Mix&, float lowCutHz, float highCutHz) noexcept;
    void rest() noexcept { for (auto& p : players) p.playing = false; }       // audio thread: not played for a while, so what was ringing is forgotten
    std::array<std::atomic<float>, numStrips> peaks {};

    // Message thread
    void update (const CabSettings&);                                // starts a new calculation if anything changed, also before audio runs
    bool busy() const { return working.load(); }
    std::function<void()> onNew;                                     // new responses are ready to show

    // The impulse response strip: a file, or one of three older hand-drawn curves
    static const std::vector<juce::String>& curveNames();
    static juce::AudioBuffer<float> makeCurve (int index, double sampleRate);      // minimum phase; synthesised, not a measurement
    void useCurve (int index);
    juce::Result loadFile (const juce::File&);
    juce::Result loadMemory (const juce::MemoryBlock& fileBytes, const juce::String& name);
    juce::String irName() const { return title; }
    int curveIndex() const { return curve; }                         // -1 when a file is loaded
    const juce::MemoryBlock& fileData() const { return bytes; }

    /** What the strips play as one impulse response, for use elsewhere: levels, pans, polarity and the cuts included, solo and the impulse response strip not.
        The room microphone counts as on even when its strip is off. Room keeps its delay after the close microphones, so Close and Room played together equal All.
        One channel if left and right are the same. Takes up to a second or so; any thread. */
    enum class Export { close, room, all };
    static juce::AudioBuffer<float> render (Export, CabSettings, const Mix&, float lowCutHz, float highCutHz, double sampleRate);
    static juce::Result writeWav (const juce::File&, const juce::AudioBuffer<float>&, double sampleRate);      // 24 bit

    /** What the page draws. Responses are at showHz(i); the room's is averaged over a sixth of an octave. */
    static constexpr int showPoints = 240; static double showHz (int i) { return 30.0 * std::pow (600.0, i / (showPoints - 1.0)); }
    struct Shown { std::array<std::vector<std::complex<float>>, numStrips> response; std::vector<float> roomDecay; solder::RoomFacts facts; double litres = 0, resonance = 0; };       // roomDecay: energy left in dB, every 10 ms
    Shown shown() const { const juce::ScopedLock l (showLock); return show; }

private:
    using Buffer = juce::AudioBuffer<float>;
    void run() override; void handleAsyncUpdate() override { if (onNew) onNew(); }
    struct Close { std::shared_ptr<const solder::CabinetModel> model; double start = 0; std::array<Buffer, 2> mics; };      // a microphone that's off has no samples. Two channels for a stereo amp: twice what comes from the left and from the right speakers
    static Close closeMics (const CabSettings&, double rate); static Buffer roomMic (const CabSettings&, const solder::CabinetModel&, double start, double rate);
    void buildClose (const CabSettings&, double rate); void buildRoom (const CabSettings&, double rate);
    void hand (int strip, Buffer, double rate); void applyIR (Buffer, double rate); void collect();
    static float normalise (Buffer&, double rate); static std::vector<std::complex<float>> responseOf (const Buffer&, double rate);

    struct Ready { Buffer ir; double rate; };
    struct Player { std::unique_ptr<juce::dsp::Convolution> conv; std::atomic<Ready*> next { nullptr }, done { nullptr }; std::array<float, 2> gain {}; bool playing = false, fresh = true; };
    /** The room microphone has its own convolution: its response lasts seconds. A new one fades in over the one before. */
    struct RoomPlayer { std::unique_ptr<LongConvolver> now, before; std::atomic<LongConvolver*> next { nullptr }, done { nullptr }; float fade = 1; } hall; Buffer fading, sum;
    void playRoom (const float* in, int n) noexcept;
    juce::dsp::ConvolutionMessageQueue queue { 64 }; std::array<Player, numStrips> players; Buffer wet;
    juce::dsp::IIR::Filter<float> lo[2], hi[2]; float lastLo = 0, lastHi = 0; double rate = 48000;

    juce::CriticalSection buildLock, lock, showLock;                 // the audio thread takes none of them
    CabSettings wanted, builtClose, builtRoom; double closeRate = 0, roomRate = 0; bool pending = false, asked = false; std::atomic<bool> working { false };
    std::shared_ptr<const solder::CabinetModel> model; double start = 0, roomStart = 0;       // start: when the first enabled microphone hears the cabinet; roomStart: the same when the room was last built
    Shown show; juce::String title; int curve = 0; juce::MemoryBlock bytes;
};
