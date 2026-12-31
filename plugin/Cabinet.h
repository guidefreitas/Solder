// Cabinet section: two close microphones on a modelled cabinet, a room microphone, and an impulse response, each a mixer strip.
// The acoustics (core/CabSim.h, core/RoomSim.h) run on a background thread and hand over impulse responses; playing them is plain convolution.
#pragma once
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_events/juce_events.h>
#include "../core/RoomSim.h"
#include "LongConvolver.h"
#include "Delay.h"

/** Everything the impulse responses depend on. */
struct CabSettings
{
    struct Mic { bool on = false; solder::MicPlacement place; bool operator== (const Mic& o) const { return on == o.on && place.model == o.place.model && place.at.x == o.place.at.x && place.at.y == o.place.at.y && place.at.z == o.place.at.z && place.angle == o.place.angle; } };
    solder::CabinetSpec cab; std::array<Mic, 2> mics; bool align = false, roomOn = false, stereo = false; solder::RoomSpec room;       // stereo: the amp drives the left and the right speakers separately
    bool inRoom = false; solder::Listener you;             // for headphones: two ears in the room instead of the microphones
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
    void process (const float* in, const float* right, juce::AudioBuffer<float>& out, int n, const Mix&, float lowCutHz, float highCutHz, bool inRoom = false) noexcept;       // inRoom: the ears instead of the strips, as soon as their response is there
    void rest() noexcept { for (auto& p : players) p.playing = false; earsPlaying = false; lo.fresh = hi.fresh = true; }       // audio thread: not played for a while, so what was ringing is forgotten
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
    struct Shown { std::array<std::vector<std::complex<float>>, numStrips> response; std::vector<float> roomDecay; std::array<std::vector<std::complex<float>>, 2> ears; std::vector<float> earDecay; double away = 0; solder::RoomFacts facts; double litres = 0, resonance = 0; };       // roomDecay: energy left in dB, every 10 ms. ears, earDecay: the same for the listener, away: metres to the cabinet
    Shown shown() const { const juce::ScopedLock l (showLock); return show; }

private:
    using Buffer = juce::AudioBuffer<float>;
    void run() override; void handleAsyncUpdate() override { if (onNew) onNew(); }
    struct Close { std::shared_ptr<const solder::CabinetModel> model; double start = 0; std::array<Buffer, 2> mics; };      // a microphone that's off has no samples. Two channels for a stereo amp: twice what comes from the left and from the right speakers
    static Close closeMics (const CabSettings&, double rate); static Buffer roomMic (const CabSettings&, const solder::CabinetModel&, double start, double rate);
    void buildClose (const CabSettings&, double rate); void buildRoom (const CabSettings&, double rate); void buildEars (const CabSettings&, double rate);
    void hand (int strip, Buffer, double rate); void applyIR (Buffer, double rate); void collect();
    static float normalise (Buffer&, double rate); static std::vector<std::complex<float>> responseOf (const Buffer&, double rate); static std::vector<std::complex<float>> smoothResponse (const Buffer&, int channel, double rate); static std::vector<float> decayOf (const Buffer&, double rate);

    struct Ready { Buffer ir; double rate; };
    struct Player { std::unique_ptr<juce::dsp::Convolution> conv; std::atomic<Ready*> next { nullptr }, done { nullptr }; std::array<float, 2> gain {}; bool playing = false, fresh = true; };
    /** Responses that last seconds have their own convolution. A new one fades in over the one before. */
    template <class T> struct Changing { std::unique_ptr<T> now, before; std::atomic<T*> next { nullptr }, done { nullptr }; float fade = 1; };
    /** What two ears hear of the amp, or of its left and its right speakers. */
    struct Ears
    {
        Ears (const Buffer& all, double sr) : rate (sr), left (all, sr) {} Ears (const Buffer& l, const Buffer& r, double sr) : rate (sr), left (l, sr), right (std::make_unique<LongConvolver> (r, sr)) { right->reset (true); }
        void reset() noexcept { left.reset(); if (right) right->reset (true); }
        const double rate; LongConvolver left; std::unique_ptr<LongConvolver> right;
    };
    Changing<LongConvolver> hall; Changing<Ears> ears; float earGain = 0; bool earsPlaying = false, earsFresh = true; Buffer fading, sum, extra; bool lastBoth = false;
    template <class T, class F> void playChanging (Changing<T>&, int n, F&& play) noexcept; void playEars (const float* in, const float* right, Buffer& out, int n, float gain) noexcept;
    juce::dsp::ConvolutionMessageQueue queue { 64 }; std::array<Player, numStrips> players; Buffer wet;
    double rate = 48000;
    /** The low or high cut. Turning it glides, and passing the end of its range, where it's off, fades: neither clicks. */
    struct Cut { CutFilter f; double hz = 0; float mix = 0; bool fresh = true; void process (Buffer&, int n, double want, bool on, bool highPass, double rate) noexcept; } lo, hi;

    juce::CriticalSection buildLock, lock, showLock;                 // the audio thread takes none of them
    CabSettings wanted, builtClose, builtRoom, builtEars; double closeRate = 0, roomRate = 0, earRate = 0; bool pending = false, asked = false; std::atomic<bool> working { false };
    std::shared_ptr<const solder::CabinetModel> model; double start = 0, roomStart = 0;       // start: when the first enabled microphone hears the cabinet; roomStart: the same when the room was last built
    Shown show; juce::String title; int curve = 0; juce::MemoryBlock bytes;
};
