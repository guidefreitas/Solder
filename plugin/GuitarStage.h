// The guitar model in the signal chain: turns what the interface recorded into the voltage at the end of the other guitar's cable.
#pragma once
#include <juce_core/juce_core.h>
#include "../core/Guitar.h"

class GuitarStage
{
public:
    void prepare (double hostRate, const solder::GuitarSpec& g, bool on) noexcept { rate = hostRate; now = g; ++changes; net = {}; net.set (now, rate); mix = on ? 1.0f : 0.0f; }

    /** In place, any number of samples. Switched off, the signal isn't touched. */
    void process (float* x, int n, const solder::GuitarSpec& want, bool on) noexcept
    {
        if (! on && mix == 0) return; if (mix == 0) net.reset();
        const float step = (float) (1 / (0.01 * rate));
        while (n > 0)
        {
            const int m = juce::jmin (n, 32);
            if (! (now == want))
            {
                const double most = m / (rate * 0.05); auto to = want;        // the knobs turn as fast as those of an amp
                to.volume = now.volume + juce::jlimit (-most, most, want.volume - now.volume); to.tone = now.tone + juce::jlimit (-most, most, want.tone - now.tone);
                now = to; ++changes; net.set (now, rate);
            }
            for (int i = 0; i < m; ++i) { const float y = (float) net.process (x[i]); mix = juce::jlimit (0.0f, 1.0f, mix + (on ? step : -step)); x[i] += mix * (y - x[i]); }
            x += m; n -= m;
        }
    }
    const solder::GuitarSpec& spec() const noexcept { return now; }
    int version() const noexcept { return changes; }        // changes when spec() does
private:
    solder::GuitarNetwork net; solder::GuitarSpec now; double rate = 48000; int changes = 0; float mix = 0;
};
