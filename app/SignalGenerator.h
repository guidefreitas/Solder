// Test signal source for the standalone app: band-limited basic waveforms, click-free level and frequency changes.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>

class SignalGenerator
{
public:
    enum Wave { sine, triangle, square, saw, pulse, sigmoid, noise, numWaves };
    static const char* waveName (int w) { static const char* n[] = { "Sine", "Triangle", "Square", "Saw", "Pulse (25%)", "Sigmoid", "White noise" }; return w >= 0 && w < numWaves ? n[w] : ""; }

    // Set from any thread
    std::atomic<int> wave { sine };
    std::atomic<float> frequency { 220.0f };      // Hz
    std::atomic<float> peak { 0.05f };            // peak level, in units of digital full scale
    std::atomic<bool> running { false };

    void prepare (double sampleRate)
    {
        rate = sampleRate; glide = 1 - std::exp (-1 / (0.005 * rate));
        double sum = 0;
        for (int i = 0; i < taps; ++i)      // Blackman-windowed low-pass for the 4x oversampled edges
        {
            const double t = i - (taps - 1) / 2.0, u = 2 * pi * i / (taps - 1), x = 2 * pi * 0.097 * t;
            fir[i] = std::sin (x) / x * (0.42 - 0.5 * std::cos (u) + 0.08 * std::cos (2 * u)); sum += fir[i];
        }
        for (auto& c : fir) c /= sum;
    }

    void process (float* out, int n) noexcept
    {
        const int w = wave.load (std::memory_order_relaxed);
        const double fT = std::min ((double) frequency.load (std::memory_order_relaxed), rate * 0.45), aT = running.load (std::memory_order_relaxed) ? (double) peak.load (std::memory_order_relaxed) : 0.0;
        if (w != current) { previous = current; current = w; morph = 0; }
        if (level < 1e-7) f = fT;                  // starting from silence: no glide
        for (int i = 0; i < n; ++i)
        {
            f += (fT - f) * glide; level += (aT - level) * glide;
            const double dt = f / rate; const bool mixing = morph < 1;
            double x = smooth (current) * (mixing ? morph : 1) + (mixing ? smooth (previous) * (1 - morph) : 0);
            if (hasEdges (current) || (mixing && hasEdges (previous))) tail = taps;
            if (tail > 0)                          // waves with jumps run at 4x and are filtered down
            {
                for (int k = 0; k < 4; ++k)
                {
                    const double p = wrap (phase + dt * k / 4);
                    line[at] = edges (current, p, dt / 4) * (mixing ? morph : 1) + (mixing ? edges (previous, p, dt / 4) * (1 - morph) : 0);
                    at = (at + 1) % taps;
                }
                for (int k = 0; k < taps; ++k) x += fir[k] * line[(at + k) % taps];
                tail -= 4;
            }
            if (mixing) morph += glide;
            out[i] = (float) (x * level);
            phase += dt; if (phase >= 1) phase -= 1;
        }
    }

private:
    // Rounds a step over the two samples around it, which removes most of the aliasing (PolyBLEP).
    static double blep (double t, double dt) noexcept
    {
        if (t < dt) { t /= dt; return t + t - t * t - 1; }
        if (t > 1 - dt) { t = (t - 1) / dt; return t * t + t + t + 1; }
        return 0;
    }
    static double wrap (double t) noexcept { return t - std::floor (t); }
    static double pulseWave (double p, double width, double dt) noexcept { return (p < width ? 1.0 : -1.0) + blep (p, dt) - blep (wrap (p - width), dt); }
    static bool hasEdges (int w) noexcept { return w == square || w == saw || w == pulse; }

    static double edges (int w, double p, double dt) noexcept
    {
        switch (w)
        {
            case square: return pulseWave (p, 0.5, dt);
            case pulse:  return pulseWave (p, 0.25, dt);
            case saw:    { const double t = wrap (p + 0.5); return 2 * t - 1 - blep (t, dt); }
            default:     return 0;
        }
    }
    double smooth (int w) noexcept
    {
        switch (w)
        {
            case sine:     return std::sin (2 * pi * phase);
            case triangle: { const double t = wrap (phase + 0.25); return t < 0.5 ? 4 * t - 1 : 3 - 4 * t; }
            case sigmoid:  return std::tanh (3 * std::sin (2 * pi * phase)) / 0.99505475368673;      // a square with S-curve edges
            case noise:    { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return (double) seed / 2147483648.0 - 1; }
            default:       return 0;
        }
    }
    static constexpr double pi = 3.14159265358979323846;
    double rate = 48000, glide = 0.004, phase = 0, f = 220, level = 0, morph = 1;
    static constexpr int taps = 96;
    double fir[taps] = {}, line[taps] = {};
    int current = sine, previous = sine, at = 0, tail = 0;
    std::uint32_t seed = 2463534242u;
};
