// The last thing before a sound card or a 24-bit file, which both cut off everything above full scale: turns down what would be
// cut off instead. Below the limit nothing is touched. In a host the plugin leaves this to the host, whose mixer has the room.
#pragma once
#include <algorithm>
#include <cmath>

class OutputGuard
{
public:
    static constexpr float limit = 0.977f;        // -0.2 dBFS
    void prepare (double rate) noexcept { back = (float) (1 - std::exp (-1 / (0.2 * rate))); gain = 1; }
    /** In place, both channels by the same amount so nothing moves sideways. At once on the way down, a fifth of a second on the way back, and no delay. */
    void process (float* left, float* right, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            const float top = std::max (std::abs (left[i]), std::abs (right[i])); if (gain == 1 && top <= limit) continue;
            gain += (1 - gain) * back; if (gain > 0.9999f) gain = 1; if (top * gain > limit) gain = limit / top;
            left[i] = std::clamp (left[i] * gain, -limit, limit); right[i] = std::clamp (right[i] * gain, -limit, limit);
        }
    }
private:
    float gain = 1, back = 0;
};
