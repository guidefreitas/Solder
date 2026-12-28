// Runs a simulation at half or a quarter of the host's rate: filters the input down, and the result back up. Works sample by
// sample, so the load is spread evenly and blocks may have any length.
#pragma once
#include <juce_dsp/juce_dsp.h>

class HalfRate
{
public:
    static constexpr int maxStages = 2;
    HalfRate (int numStages, int channels) : stages (juce::jlimit (1, maxStages, numStages)), chans (channels)
    {
        const auto d = juce::dsp::FilterDesign<double>::designIIRLowpassHalfBandPolyphaseAllpassMethod (0.05f, -80.0f);
        for (int i = 0; i < d.directPath.size() && even.count < maxSections; ++i) even.a[(size_t) even.count++] = d.directPath.getObjectPointer (i)->coefficients[0];
        for (int i = 1; i < d.delayedPath.size() && odd.count < maxSections; ++i) odd.a[(size_t) odd.count++] = d.delayedPath.getObjectPointer (i)->coefficients[0];
    }

    /** simulate (in, out): one step at the low rate, out has one value per channel. y: one value per channel. */
    template <class F> void tick (double x, double* y, F&& simulate) noexcept { step (0, x, y, simulate); }

    /** The delay for low frequencies in samples of the host's rate, measured with a ramp. */
    static int latency (int numStages)
    {
        HalfRate h (numStages, 1); double y = 0; int i = 0; for (; i < 4000; ++i) h.tick ((double) i, &y, [] (double x, double* o) { o[0] = x; });
        return juce::roundToInt ((double) (i - 1) - y);
    }

private:
    static constexpr int maxSections = 12;
    struct Sections { std::array<double, maxSections> a {}; int count = 0; } even, odd;       // the two halves of the filter, chains of all-passes
    using Memory = std::array<double, maxSections>;
    static double pass (const Sections& s, Memory& z, double x) noexcept { for (int i = 0; i < s.count; ++i) { const auto k = (size_t) i; const double y = s.a[k] * x + z[k]; z[k] = x - s.a[k] * y; x = y; } return x; }
    struct Stage { Memory downEven {}, downOdd {}; std::array<Memory, 2> upEven {}, upOdd {}; double late = 0, first = 0; std::array<double, 2> next {}; bool second = false; };

    template <class F> void step (int n, double x, double* y, F& simulate) noexcept
    {
        auto& s = stage[(size_t) n];
        if (! s.second) { s.first = x; s.second = true; for (int c = 0; c < chans; ++c) y[c] = s.next[(size_t) c]; return; }
        s.second = false;
        const double low = 0.5 * (pass (even, s.downEven, s.first) + s.late); s.late = pass (odd, s.downOdd, x);
        double out[2] = {}; if (n + 1 < stages) step (n + 1, low, out, simulate); else simulate (low, out);
        for (int c = 0; c < chans; ++c) { const auto k = (size_t) c; y[c] = pass (even, s.upEven[k], out[c]); s.next[k] = pass (odd, s.upOdd[k], out[c]); }
    }
    std::array<Stage, maxStages> stage {}; int stages, chans;
};
