// Bucket-brigade delay line (MN3007 and relatives): a chain of capacitors that hands the signal on by one cell per half clock cycle.
// What makes a chorus is that the clock moves while the signal is inside: a sample comes out when the clock has ticked often enough
// since it went in, not after a set time. So the line keeps count of clock cycles and looks up where the count was `stages / 2` ago.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace solder {

/** Delay against control voltage: a straight line through two points, levelling off gently at a shortest and a longest delay. */
struct BucketClock
{
    double v1 = 0, d1 = 5e-3, v2 = 5, d2 = 3e-3, shortest = 1e-3, longest = 10e-3;
    double delay (double v) const noexcept
    {
        const double w = 0.05 * (longest - shortest); auto soft = [w] (double x) { x /= w; return w * (x > 30 ? x : std::log1p (std::exp (std::max (-40.0, x)))); };
        const double line = d1 + (d2 - d1) * (v - v1) / (v2 - v1); return std::clamp (longest - soft (longest - (shortest + soft (line - shortest))), shortest, longest);
    }
};

class BucketBrigade
{
public:
    void prepare (double sampleRate, const BucketClock& c, double inputLimit)
    {
        clock = c; h = 1 / sampleRate; limit = inputLimit; int n = 16; while (n < (int) (c.longest * 1.3 * sampleRate) + 16) n *= 2;
        x.assign ((size_t) n, 0.0); count.assign ((size_t) n, 0.0); mask = (size_t) n - 1; now = 0; read = 0; ticks = 0; primed = false;
    }
    /** in: volts at the input, control: volts on the clock. Counts are in units of the whole line, so a sample is out after one. */
    double process (double in, double control) noexcept
    {
        if (! std::isfinite (in) || ! std::isfinite (control)) in = control = 0;
        const double step = h / clock.delay (control);
        if (! primed) { for (size_t i = 0; i < x.size(); ++i) { x[i] = 0; count[i] = ((double) i - (double) x.size()) * step; } primed = true; now = x.size(); read = now > 4 ? 2 : 0; ticks = 0; }        // as if it had been running for ever
        x[now & mask] = limit * std::tanh (in / limit); count[now & mask] = ticks; const double want = ticks - 1; const size_t oldest = now + 1 >= x.size() ? now + 1 - x.size() : 0; read = std::max (read, oldest + 1);
        while (read + 2 < now && count[(read + 1) & mask] <= want) ++read;
        const double c0 = count[read & mask], c1 = count[(read + 1) & mask], f = std::clamp ((want - c0) / (c1 - c0), 0.0, 1.0);
        const double a = x[(read - 1) & mask], b = x[read & mask], c = x[(read + 1) & mask], d = x[(read + 2) & mask];
        ++now; ticks += step;
        return b + 0.5 * f * (c - a + f * (2 * a - 5 * b + 4 * c - d + f * (3 * (b - c) + d - a)));          // cubic through the neighbours
    }
    /** Carries on with what is inside another line, which may be sampled at another rate. No allocation. */
    void takeOver (const BucketBrigade& o) noexcept
    {
        if (! o.primed || x.empty()) return;
        const size_t n = x.size(); const double back = h / o.h, last = (double) std::min (o.now, o.x.size()) - 2;
        for (size_t i = 0; i < n; ++i)          // i: how long ago, in samples of this one. The newest is ago = 1
        {
            if ((double) (i + 1) * back < 1)        // newer than the newest one there, which was one of its steps ago: goes on in a straight line, or the clock would stand still in between
            {
                const size_t a = (o.now - 1) & o.mask, b = (o.now - 2) & o.mask; const double f = 1 - (double) (i + 1) * back; x[n - 1 - i] = o.x[a] + f * (o.x[a] - o.x[b]); count[n - 1 - i] = o.count[a] + f * (o.ticks - o.count[a]); continue;
            }
            const double ago = std::min ((double) (i + 1) * back, last); const size_t k = (size_t) ago; const double f = ago - (double) k;
            const size_t a = (o.now - std::max<size_t> (k, 1)) & o.mask, b = (o.now - k - 1) & o.mask; x[n - 1 - i] = o.x[a] + f * (o.x[b] - o.x[a]);
            count[n - 1 - i] = (double) (i + 1) * back > last ? count[n - i] - 1e-9 : o.count[a] + f * (o.count[b] - o.count[a]);
        }
        now = n; read = 2; ticks = o.ticks; primed = true;
    }

private:
    BucketClock clock; std::vector<double> x, count; size_t mask = 0, now = 0, read = 0; double h = 0, limit = 3, ticks = 0; bool primed = false;
};

} // namespace solder
