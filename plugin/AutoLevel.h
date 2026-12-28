// Automatic input level: learns how loud the guitar is and sets the gain so its peaks reach a fixed level and never pass it.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>

/** One gain for the whole performance, not a compressor: the loudest peak of the last ten seconds of playing lands on the limit, so soft notes stay soft.
    Silence and hum teach it nothing. Without look-ahead, so it adds no delay: the first hit louder than any before it is flattened while it rises, and the next ones fit. */
class AutoLevel
{
public:
    static constexpr float maxGain = 15.85f, quietest = 0.005f;        // +24 dB; anything below 0.5 % of full scale counts as silence

    void prepare (double rate) noexcept
    {
        second = std::max (1, (int) rate); fall = (float) std::exp (-1.0 / (0.05 * rate)); learnUp = (float) std::pow (10.0, 12.0 / 20 / rate); slowUp = (float) std::pow (10.0, 2.0 / 20 / rate); count = std::min (count, second - 1);
    }
    /** Forgets the guitar and carries on from this gain. */
    void start (float from) noexcept { g = std::clamp (from, 0.0f, maxGain); loudest.fill (0); now = 0; count = heard = 0; older = env = 0; }
    float gain() const noexcept { return g; }
    bool learning() const noexcept { return heard < 3; }

    /** Returns the levelled sample, always within +-limit. */
    float process (float x, float limit) noexcept
    {
        const float a = std::abs (x); if (a * g > limit) g = limit / a;                       // at once, and without a step in the wave
        env = std::max (a, env * fall); const float peak = std::max (older, loudest[(size_t) now]);
        if (env > std::max (quietest, std::min (peak, 1.0f) / 64))         // playing: not silence, hum or the end of a ringing note
        {
            loudest[(size_t) now] = std::max (loudest[(size_t) now], a);
            if (++count >= second) { count = 0; if (heard < 1000) ++heard; now = (now + 1) % (int) loudest.size(); loudest[(size_t) now] = 0; older = *std::max_element (loudest.begin(), loudest.end()); }
            if (const float want = std::min (limit / std::max (peak, a), maxGain); g < want) g = std::min (want, g * (learning() ? learnUp : slowUp));
        }
        return std::clamp (x * g, -limit, limit);
    }
private:
    std::array<float, 10> loudest {}; int now = 0, second = 48000, count = 0, heard = 0; float g = 1, older = 0, env = 0, fall = 0, learnUp = 1, slowUp = 1;      // loudest peak in each second of playing
};
