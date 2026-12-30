// Finds the pitch of one plucked string, for the tuner. No dependencies.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace solder
{
/** The normalised autocorrelation of McLeod and Wyvill (2005), measured over as many periods as fit for a fine reading. Allocates, so not for the audio thread. */
class PitchFinder
{
public:
    static constexpr double lowest = 27, highest = 1500;      // below a five-string bass's B0, above a guitar's 24th fret
    static constexpr double seconds = 0.15;                   // how much sound a reading looks at
    struct Pitch { double hz = 0, clarity = 0; };             // hz 0: no clear pitch. clarity 1: every period the same

    /** How many samples find() wants. */
    static int needed (double rate) { return (int) (seconds * rate) + taps (rate); }

    Pitch find (const float* x, int n, double rate)
    {
        // A slower copy without the highest overtones: they say little about the pitch, and a string's stiffness puts them sharp
        const int step = stepFor (rate), len = taps (rate); const double slow = rate / step; if (n < len + step * 64) return {};
        if (rate != madeFor) design (rate, step, len);
        y.clear(); for (int at = 0; at + len <= n; at += step) { double s = 0; for (int i = 0; i < len; ++i) s += h[(size_t) i] * x[at + i]; y.push_back (s); }
        double mean = 0; for (double v : y) mean += v; mean /= (double) y.size(); for (double& v : y) v -= mean;

        int last = std::min ((int) y.size() * 2 / 3, (int) (slow / lowest) * 4); const int one = std::min (last - 1, (int) (slow / lowest) + 1);
        if (! correlate (last)) return {};
        // The first peak nearly as high as the highest one is one period. Peaks count from where the curve first goes below zero
        int k = 1; while (k < one && c[(size_t) k] > 0) ++k;
        std::vector<Peak> peaks; double top = 0;
        while (k < one)
        {
            while (k < one && c[(size_t) k] <= 0) ++k;
            int best = 0; for (; k < one && c[(size_t) k] > 0; ++k) if (c[(size_t) k] >= c[(size_t) (k - 1)] && c[(size_t) k] >= c[(size_t) (k + 1)] && (best == 0 || c[(size_t) k] > c[(size_t) best])) best = k;
            if (best > 0) { peaks.push_back (peakAt (best)); top = std::max (top, peaks.back().height); }
        }
        const auto first = std::find_if (peaks.begin(), peaks.end(), [&] (const Peak& p) { return p.height >= 0.9 * top; }); if (first == peaks.end()) return {};
        // A thick string's overtones are sharp, by more the higher they are, and pull the reading up: listen again to mostly the fundamental
        if (const double hz = slow / first->at; hz < 350)
        {
            const double keep = std::exp (-2 * 3.14159265358979323846 * 1.5 * hz / slow); for (int pass = 0; pass < 3; ++pass) { double s = 0; for (double& v : y) v = s = v + keep * (s - v); }
            y.erase (y.begin(), y.begin() + std::min ((int) y.size() / 3, (int) first->at));       // while the filter settles
            last = std::min (last, (int) y.size() * 3 / 4);
            if (! correlate (last)) return {};
        }
        // Then the peak after two periods, after three and so on: the same small error, spread over more of them
        double period = first->at; const double clarity = std::min (1.0, first->height);
        for (int times = 1; times < last && period * times < last - 2; ++times)
        {
            // Only a real peak close by counts. After a cut-off note the second listen may have none there, and following the curve would lead back to no delay at all
            const int guess = (int) std::lround (period * times), reach = std::max (1, (int) (period * 0.1)), from = std::max (1, guess - reach), to = std::min (last - 1, guess + reach); if (from > to) break;
            int best = from; for (int i = from; i <= to; ++i) if (c[(size_t) i] > c[(size_t) best]) best = i;
            if (c[(size_t) best] < c[(size_t) best - 1] || c[(size_t) best] < c[(size_t) best + 1] || c[(size_t) best] < 0.8 * clarity) break;
            const double now = peakAt (best).at / times; if (std::abs (now - period) > 0.2 * period) break; period = now;
        }
        const double hz = slow / period; if (hz < lowest || hz > highest) return {}; return { hz, clarity };
    }

private:
    struct Peak { double at = 0, height = 0; };
    static int stepFor (double rate) { return std::max (1, (int) (rate / 11000)); }
    static int taps (double rate) { return stepFor (rate) * 12 + 1; }
    bool correlate (int last)
    {
        const int N = (int) y.size(); c.assign ((size_t) last + 1, 0); double m = 0; for (double v : y) m += 2 * v * v; if (m < 1e-12) return false;
        for (int k = 0; k <= last; ++k)
        {
            if (k > 0) m -= y[(size_t) (k - 1)] * y[(size_t) (k - 1)] + y[(size_t) (N - k)] * y[(size_t) (N - k)];
            double r = 0; for (int i = 0; i + k < N; ++i) r += y[(size_t) i] * y[(size_t) (i + k)]; c[(size_t) k] = m > 1e-15 ? 2 * r / m : 0;
        }
        return true;
    }
    Peak peakAt (int k) const
    {
        const double a = c[(size_t) (k - 1)], b = c[(size_t) k], d = c[(size_t) (k + 1)], bend = a - 2 * b + d; if (bend >= 0) return { (double) k, b };
        const double off = std::clamp (0.5 * (a - d) / bend, -0.5, 0.5); return { k + off, b - 0.25 * (a - d) * off };
    }
    void design (double rate, int step, int len)
    {
        h.resize ((size_t) len); const double pi = 3.14159265358979323846, cut = 0.18 / step; double sum = 0;       // about 2 kHz
        for (int i = 0; i < len; ++i) { const double t = i - (len - 1) / 2.0, w = 0.5 - 0.5 * std::cos (2 * pi * (i + 1) / (len + 1)); sum += h[(size_t) i] = w * (t == 0 ? 2 * cut : std::sin (2 * pi * cut * t) / (pi * t)); }
        for (double& v : h) v /= sum; madeFor = rate;
    }
    std::vector<double> h, y, c; double madeFor = 0;
};

/** The nearest note of the equal-tempered scale. */
struct Note
{
    int midi = 69; double cents = 0;                          // cents: how far the pitch is above it
    static double hzOf (int midi, double a4 = 440) { return a4 * std::pow (2.0, (midi - 69) / 12.0); }
    static double centsFrom (int midi, double hz, double a4 = 440) { return 1200 * std::log2 (hz / hzOf (midi, a4)); }
    static Note of (double hz, double a4 = 440) { const int m = (int) std::lround (69 + 12 * std::log2 (hz / a4)); return { m, centsFrom (m, hz, a4) }; }
    int octave() const { return midi / 12 - 1; }
    const char* sharp() const { static const char* const n[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }; return n[midi % 12]; }
    const char* flat() const { static const char* const n[] = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" }; return n[midi % 12]; }
};

/** Turns readings into a steady display: ignores hum and noise between notes, smooths, and holds the last note for a moment after it fades. */
class TunerReading
{
public:
    bool sounding = false; double hz = 0; Note note; double cents = 0;       // hz 0: nothing to show. sounding false: the last note, held
    void clear() { *this = {}; }
    /** dt: seconds since the last call. level: RMS of the sound looked at, 1 = full scale. */
    void add (const PitchFinder::Pitch& p, double level, double dt, double a4)
    {
        loudest = std::max (level, loudest * std::exp (-dt / 20)); const bool good = p.hz > 0 && p.clarity > 0.85 && level > 0.0005 && level > loudest * 0.01;
        if (! good) { quiet += dt; if (quiet > 0.15) { sounding = false; count = 0; } if (quiet > hold) hz = 0; return; }
        quiet = 0; if (count > 0 && std::abs (1200 * std::log2 (p.hz / recent[(size_t) ((next + 4) % 5)])) > 60) count = 0;       // another string
        recent[(size_t) next] = p.hz; next = (next + 1) % 5; count = std::min (5, count + 1); if (count < 2) return;
        std::array<double, 5> v {}; for (int i = 0; i < count; ++i) v[(size_t) i] = recent[(size_t) ((next + 4 - i) % 5)]; std::sort (v.begin(), v.begin() + count);
        const double now = count % 2 ? v[(size_t) (count / 2)] : 0.5 * (v[(size_t) (count / 2)] + v[(size_t) (count / 2 - 1)]);
        const bool same = sounding && std::abs (1200 * std::log2 (now / hz)) < 60; hz = same ? hz * std::pow (now / hz, 1 - std::exp (-dt / 0.08)) : now; sounding = true;
        if (! same || std::abs (Note::centsFrom (note.midi, hz, a4)) > 55) note = Note::of (hz, a4);        // half-way between two notes it doesn't flicker
        cents = Note::centsFrom (note.midi, hz, a4); note.cents = cents;
    }
    static constexpr double hold = 2;
private:
    std::array<double, 5> recent {}; int next = 0, count = 0; double quiet = 0, loudest = 0;
};
}
