// A tape echo's transport: a record head, up to four playback heads behind it, and the tape or drum that passes them.
// The tape is kept as what was recorded and where on the tape it was. A playback head hears the spot that lies under it, so when
// the motor changes speed the sound already on the tape bends in pitch, and when the record head slides (as in the Echoplex)
// only what is being recorded does.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace solder {

struct TapeSpec
{
    bool headSlides = false;            // the control moves the record head, not the motor
    double at0 = 1, at1 = 1;            // speed at 0 V and 1 V on the control, 1 = nominal. When the head slides: the delay in seconds
    double delay[4] = {};               // of each playback head at nominal speed
    double lag = 0.15;                  // seconds the motor or the hand takes
    double wow = 0, wowHz = 1, flutter = 0;      // as fractions: the slow wave's peak, the irregular part's rms
    double top = 8000;                  // where the treble falls off at nominal speed: gap, spacing and the tape's own losses
    double slowest() const { return std::max (0.05, std::min (at0, at1)); }
    double longest() const { return headSlides ? std::max (at0, at1) : std::max ({ delay[0], delay[1], delay[2], delay[3] }) / slowest(); }
};

class TapeLoop
{
public:
    void prepare (double sampleRate, const TapeSpec& s)
    {
        spec = s; h = 1 / sampleRate; int n = 16; while (n < (int) (s.longest() * 1.15 * sampleRate) + 16) n *= 2;
        x.assign ((size_t) n, 0.0); place.assign ((size_t) n, 0.0); mask = (size_t) n - 1; primed = false; phase = 0; now0 = now1 = soft = 0; between = 1; seed = 0x2545F491u;
    }

    /** level: what the record head writes, 1 = the tape is full. control: volts, 0 to 1. out: each playback head's voltage, 1 = the
        peak of a full tape at 1 kHz and nominal speed. A head answers to the change of the field: 6 dB more for every octave. */
    void process (double level, double control, double* out) noexcept
    {
        if (! std::isfinite (level) || ! std::isfinite (control)) level = control = 0;
        const double want = spec.at0 + (spec.at1 - spec.at0) * std::clamp (control, 0.0, 1.0);
        if (! primed) { pos = want; for (size_t i = 0; i < x.size(); ++i) { x[i] = 0; place[i] = ((double) i - (double) x.size()) * h * (spec.headSlides ? 1 : want) + (spec.headSlides ? want : 0); } primed = true; count = x.size(); ticks = 0; for (auto& k : heads) k = {}; }
        const double steady = 1 + wobble(); double move = (want - pos) * std::min (1.0, h / spec.lag);
        if (spec.headSlides) move = std::clamp (move, -0.7 * h, 2.0 * h);       // the head can't run away from the tape
        pos += move; const double speed = (spec.headSlides ? 1 : pos) * steady, reach = spec.headSlides ? pos : 0;
        const size_t at = count & mask; x[at] = std::tanh (level); place[at] = ticks + reach;
        const size_t oldest = count + 1 >= x.size() ? count + 1 - x.size() : 0; const double g = 3.141592653589793 * spec.top * speed * h, a = g / (1 + g), rate = spec.top * 1e-3 * speed;        // trapezoidal filters, which are right at every sample rate: otherwise the echoes are louder at a low one
        for (int k = 0; k < 4; ++k)
        {
            auto& q = heads[k]; if (k > 0 && (spec.headSlides || spec.delay[k] <= 0)) { out[k] = 0; continue; }
            const double spot = ticks - (spec.headSlides ? 0 : spec.delay[k]); q.read = std::max (q.read, oldest + 1);
            while (q.read + 2 < count && place[(q.read + 1) & mask] <= spot) ++q.read;
            const double p0 = place[q.read & mask], p1 = place[(q.read + 1) & mask], f = std::clamp ((spot - p0) / (p1 - p0), 0.0, 1.0);
            const double i = x[(q.read - 1) & mask], j = x[q.read & mask], m = x[(q.read + 1) & mask], n = x[(q.read + 2) & mask];
            const double field = j + 0.5 * f * (m - i + f * (2 * i - 5 * j + 4 * m - n + f * (3 * (j - m) + n - i)));
            const double v = a * (field - q.lp1), low = q.lp1 + v; q.lp1 = low + v; const double change = (field - low) * rate, u = a * (change - q.lp2); out[k] = q.lp2 + u; q.lp2 = out[k] + u;
        }
        ++count; ticks += h * speed;
    }

    /** Blank tape. What was on it before the unit was switched off shouldn't come back with it. No allocation. */
    void erase() noexcept { std::fill (x.begin(), x.end(), 0.0); for (auto& q : heads) q.lp1 = q.lp2 = 0; }

    /** Carries on with another one's tape, which may have been written at another rate. No allocation. */
    void takeOver (const TapeLoop& o) noexcept
    {
        if (! o.primed || x.empty()) return;
        const size_t n = x.size(); const double back = h / o.h, last = (double) std::min (o.count, o.x.size()) - 2;
        for (size_t i = 0; i < n; ++i)          // i: how long ago, in samples of this one
        {
            const double ago = std::min ((double) (i + 1) * back, last); const size_t a = (o.count - 1) & o.mask, b = (o.count - 2) & o.mask;
            if (ago < 1) { const double f = 1 - ago; x[n - 1 - i] = o.x[a] + f * (o.x[a] - o.x[b]); place[n - 1 - i] = o.place[a] + f * (o.place[a] - o.place[b]); continue; }
            const size_t k = (size_t) ago; const double f = ago - (double) k; const size_t c = (o.count - k) & o.mask, d = (o.count - k - 1) & o.mask;
            x[n - 1 - i] = o.x[c] + f * (o.x[d] - o.x[c]); place[n - 1 - i] = (double) (i + 1) * back > last ? place[n - i] - 1e-9 : o.place[c] + f * (o.place[d] - o.place[c]);
        }
        count = n; ticks = o.ticks; pos = o.pos; primed = true; for (int k = 0; k < 4; ++k) { heads[k] = o.heads[k]; heads[k].read = 2; }
        phase = o.phase; now0 = o.now0; now1 = o.now1; soft = o.soft; between = o.between; seed = o.seed;
    }

private:
    /** The same for every unit, so that left and right stay together: one tape passes both. */
    double wobble() noexcept
    {
        phase += spec.wowHz * h; if (phase >= 1) phase -= 1;
        between += h * 60; if (between >= 1) { between -= std::floor (between); seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; now0 = now1; soft += 0.35 * ((double) seed / 4294967296.0 - 0.5 - soft); now1 = soft * 7.5; }      // rms 1
        return spec.wow * std::sin (6.283185307179586 * phase) + spec.flutter * (now0 + between * (now1 - now0));
    }
    struct Head { size_t read = 2; double lp1 = 0, lp2 = 0; };
    TapeSpec spec; std::vector<double> x, place; size_t mask = 0, count = 0; Head heads[4]; double h = 0, ticks = 0, pos = 1; bool primed = false;
    double phase = 0, now0 = 0, now1 = 0, soft = 0, between = 1; std::uint32_t seed = 0x2545F491u;
};

} // namespace solder
