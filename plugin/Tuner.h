// The audio side of the tuner: keeps the guitar as it comes in for the page to look at, and mutes the output while the page is open.
#pragma once
#include <juce_audio_basics/juce_audio_basics.h>

class Tuner
{
public:
    std::atomic<bool> on { false };                          // while the tuner is open. Not a parameter and not saved: a project must never open silent

    /** The input as it arrives, before any gain. Always listening, so the first reading is there at once. */
    void listen (const juce::AudioBuffer<float>& b, int inputs, int n) noexcept
    {
        const int w = write.load (std::memory_order_relaxed); const float* l = b.getReadPointer (0); const float* r = b.getReadPointer (juce::jmax (0, juce::jmin (1, inputs - 1)));
        for (int i = 0; i < n; ++i) { const float x = 0.5f * (l[i] + r[i]); heard[(size_t) ((w + i) & (size - 1))].store (std::isfinite (x) ? x : 0.0f, std::memory_order_relaxed); }
        write.store ((w + n) & (size - 1), std::memory_order_release);
    }
    /** The very last step: fades the output down or back up in a hundredth of a second. Files are never muted. Returns how loud it is now. */
    float mute (juce::AudioBuffer<float>& b, int outputs, int n, double rate, bool offline) noexcept
    {
        const float want = on.load() && ! offline ? 0.0f : 1.0f; if (offline) gain = 1; if (gain == 1.0f && want == 1.0f) return 1;
        const float step = (float) (1 / (0.01 * rate)), from = gain;
        for (int c = 0; c < outputs; ++c) { gain = from; float* d = b.getWritePointer (c); for (int i = 0; i < n; ++i) { gain += juce::jlimit (-step, step, want - gain); d[i] *= gain; } }
        return gain;
    }
    /** The latest n samples, and a number that changes when there are new ones. Message thread. */
    int latest (std::vector<float>& to, int n) const
    {
        n = juce::jmin (n, size / 2 + size / 4); to.resize ((size_t) n); const int w = write.load (std::memory_order_acquire); for (int i = 0; i < n; ++i) to[(size_t) i] = heard[(size_t) ((w - n + i + size) & (size - 1))].load (std::memory_order_relaxed); return w;
    }
private:
    static constexpr int size = 1 << 17; std::vector<std::atomic<float>> heard = std::vector<std::atomic<float>> ((size_t) size);      // not inside the object: renders keep a processor on the stack
    std::atomic<int> write { 0 }; float gain = 1;
};
