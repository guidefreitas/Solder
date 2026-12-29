// Studio reverb after the cabinet: a plate, a hall, or an impulse response from a file.
// The plate is Jon Dattorro's tank ("Effect Design, Part 1", J. Audio Eng. Soc. 45, 1997). The hall is a feedback delay network of 16 lines
// (Jot and Chaigne, 1991) with drawn-in early reflections. Neither is a copy of a particular unit.
#pragma once
#include "Delay.h"
#include "LongConvolver.h"
#include <juce_audio_formats/juce_audio_formats.h>

struct ReverbSettings
{
    enum Type { plate, hall, impulse };
    bool on = false; int type = plate; double decay = 1.8, pre = 0.02, damp = 0.4, lowCut = 150, highCut = 9000, width = 1, mix = 0.2;
    static constexpr double longestPre = 0.25, dampedAt = 6000;
    /** Decay time of the highs, at 6 kHz. */
    double highDecay() const { return decay * (1 - 0.85 * std::clamp (damp, 0.0, 1.0)); }
};

/** Takes highs away inside a reverb's loop. */
struct Damper
{
    /** gain: what is left at hz after one pass. */
    void set (double gain, double hz, double rate) noexcept { const double r = std::clamp (gain, 0.001, 1.0), r2 = r * r, c = std::cos (6.28318530717959 * std::min (hz, 0.45 * rate) / rate), q = 1 - r2 * c, p = 1 - r2; b = p < 1e-6 ? 0.0f : (float) ((q - std::sqrt (std::max (0.0, q * q - p * p))) / p); }
    float process (float x) noexcept { return z = x + b * (z - x); }
    float b = 0, z = 0;
};

class PlateTank
{
public:
    void prepare (double sampleRate);
    void clear() noexcept;
    void tune (double decay, double highDecay) noexcept;
    void process (const float* inL, const float* inR, float* outL, float* outR, int n) noexcept;       // the input is mixed: a plate has one driver
private:
    struct Allpass { Line l; int len = 1; float g = 0.5f; float process (float x) noexcept { const float d = l.at (len), w = x - g * d; l.put (w); return d + g * w; } };
    struct Half { Line first, a, second, b, end; int nFirst = 1, nA = 1, nSecond = 1, nB = 1; Damper damper; double phase = 0; float shake = 0, shakeTo = 0; };
    int at (double samples) const { return std::max (1, (int) std::lround (samples * scale)); }
    std::array<Allpass, 4> in; std::array<Half, 2> half; std::array<std::array<int, 7>, 2> taps {}; double rate = 48000, scale = 1; float g = 0.5f, g2 = 0.5f, level = 1; unsigned count = 0;
};

class HallTank
{
public:
    void prepare (double sampleRate);
    void clear() noexcept;
    void tune (double decay, double highDecay) noexcept;
    void process (const float* inL, const float* inR, float* outL, float* outR, int n) noexcept;
private:
    static constexpr int N = 16; struct Diffuser { Line l; int len = 1; };
    std::array<Line, N> lines; std::array<int, N> length {}; std::array<float, N> gain {}, shake {}, shakeTo {}; std::array<Damper, N> damper; std::array<double, N> phase {}; std::array<std::array<Diffuser, 4>, 2> in; std::array<Line, 2> early; std::array<std::array<int, 7>, 2> taps {};
    double rate = 48000; float level = 1; unsigned count = 0;
};

/** An impulse response ready to play at one sample rate. One or two channels: each side goes through its own. Four: left to left, left to right, right to left, right to right. */
class ImpulsePlayer
{
public:
    ImpulsePlayer (const juce::AudioBuffer<float>& ir, double sampleRate);
    void process (const float* inL, const float* inR, float* outL, float* outR, int n) noexcept;      // at most 64 samples
    void reset() noexcept { for (auto& c : conv) c->reset(); }
    const double rate, seconds;
private:
    std::vector<std::unique_ptr<LongConvolver>> conv; bool crossed = false; std::array<float, 64> spare {}, l {}, r {};
};

class StudioReverb
{
public:
    ~StudioReverb();
    void prepare (double sampleRate);                    // not while process() runs
    void rest() noexcept { fresh = true; if (ringing) forget(); }
    /** In place. Switched off, the reverb rings out; after that the sound passes untouched. */
    void process (float* left, float* right, int n, const ReverbSettings&) noexcept;
    bool isRinging() const noexcept { return ringing; }

    // The impulse response. Everything but the playing happens on the caller's thread, usually the message thread
    static constexpr double longestImpulse = 10; static constexpr const char* fileTypes = "*.wav;*.aif;*.aiff;*.flac";
    juce::Result loadFile (const juce::File&);
    juce::Result loadMemory (const juce::MemoryBlock& fileBytes, const juce::String& name) { return load (fileBytes, name, {}); }
    /** What a project saves: the response as heard, as a FLAC file in base64. */
    juce::Result loadText (const juce::String& base64, const juce::String& name);
    juce::String savedText() const { const juce::ScopedLock l (lock); return text; }
    void unload();
    bool loaded() const { const juce::ScopedLock l (lock); return source.getNumSamples() > 0; }
    juce::String name() const { const juce::ScopedLock l (lock); return title; }
    double impulseSeconds() const { const juce::ScopedLock l (lock); return sourceRate > 0 ? source.getNumSamples() / sourceRate : 0.0; }
    int impulseChannels() const { const juce::ScopedLock l (lock); return source.getNumChannels(); }
    std::vector<float> shape (int points) const;         // the loudest sample in each stretch, in dB below the loudest of all
    void collect() { delete done.exchange (nullptr); }   // call now and then
private:
    using Buffer = juce::AudioBuffer<float>; static constexpr int chunk = 64;
    juce::Result load (const juce::MemoryBlock&, const juce::String& name, const juce::String& saved); void hand(); static Buffer resampled (const Buffer&, double from, double to); static void normalise (Buffer&, double rate); void forget() noexcept; void clearTank() noexcept; void takeImpulse() noexcept;
    PlateTank plateTank; HallTank hallTank; std::unique_ptr<ImpulsePlayer> now; std::atomic<ImpulsePlayer*> next { nullptr }, done { nullptr }; std::array<Line, 2> before; CutFilter low, high;
    double rate = 48000, dry = 1, wet = 0, send = 0, gate = 1, pre = 0, width = 1, decay = 0, highDecay = 0; int type = 0, quiet = 0; bool fresh = true, ringing = false;
    juce::CriticalSection lock; Buffer source; double sourceRate = 0, playRate = 0; juce::String title, text;
};
