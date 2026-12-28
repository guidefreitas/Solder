// Parametric equalizer: up to ten points, in stereo, without delay. Every point is a chain of state variable filters
// (A. Simper, "Solving the continuous SVF equations using trapezoidal integration"), which stay well behaved while they are moved.
// Only standard C++, so that the page can draw exactly what is played.
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <complex>

struct EqBand
{
    enum Type { unused, peak, lowShelf, highShelf, highPass, lowPass, bandPass, notch, numTypes };
    int type = unused; bool on = true; double hz = 1000, gain = 0, q = 0.71; int slope = 0;       // gain in dB; slope: 12, 24 or 48 dB per octave, for the high and low pass
    static constexpr const char* names[] = { "Unused", "Peak", "Low shelf", "High shelf", "High pass", "Low pass", "Band pass", "Notch" };
    static bool hasGain (int t) { return t == peak || t == lowShelf || t == highShelf; }
    static bool hasSlope (int t) { return t == highPass || t == lowPass; }
};

class Equalizer
{
public:
    static constexpr int numBands = 10, maxStages = 4; using Bands = std::array<EqBand, numBands>;

    /** One second-order section: g is the frequency, k the damping, m mixes input, band and low. */
    struct Section { double g = 0, k = 1, m0 = 1, m1 = 0, m2 = 0, a1 = 1, a2 = 0, a3 = 0; };
    struct Design { std::array<Section, maxStages> s; int stages = 0; };
    static Design design (const EqBand& b, double rate)
    {
        Design d; if (b.type <= EqBand::unused || b.type >= EqBand::numTypes) return d;
        const double w = std::tan (3.14159265358979323846 * std::clamp (b.hz, 5.0, rate * 0.49) / rate), q = std::clamp (b.q, 0.05, 50.0), A = std::pow (10.0, b.gain / 40);
        auto& s = d.s[0]; d.stages = 1; s.g = w; s.k = 1 / q;
        switch (b.type)
        {
            case EqBand::peak:      s.k = 1 / (q * A); s.m1 = s.k * (A * A - 1); break;
            case EqBand::lowShelf:  s.g = w / std::sqrt (A); s.m1 = s.k * (A - 1); s.m2 = A * A - 1; break;
            case EqBand::highShelf: s.g = w * std::sqrt (A); s.m0 = A * A; s.m1 = s.k * (1 - A) * A; s.m2 = 1 - A * A; break;
            case EqBand::bandPass:  s.m0 = 0; s.m1 = s.k; break;
            case EqBand::notch:     s.m1 = -s.k; break;
            default:
            {
                // Butterworth when Q is 0.71; Q then shapes the sharpest section only, so it means the same at every slope
                static constexpr double parts[3][maxStages] = { { 0.70710678 }, { 1.30656296, 0.54119610 }, { 2.56291545, 0.89997622, 0.60134489, 0.50979558 } };
                const int slope = std::clamp (b.slope, 0, 2); d.stages = 1 << slope;
                for (int i = 0; i < d.stages; ++i) { auto& t = d.s[(size_t) i]; t.g = w; t.k = 1 / (parts[slope][i] * (i == 0 ? q / 0.70710678 : 1.0)); if (b.type == EqBand::highPass) { t.m0 = 1; t.m1 = -t.k; t.m2 = -1; } else { t.m0 = 0; t.m1 = 0; t.m2 = 1; } }
            }
        }
        for (int i = 0; i < d.stages; ++i) { auto& t = d.s[(size_t) i]; t.a1 = 1 / (1 + t.g * (t.g + t.k)); t.a2 = t.g * t.a1; t.a3 = t.g * t.a2; }
        return d;
    }

    /** What a point does at a frequency, as played at this sample rate. */
    static std::complex<double> response (const Design& d, double hz, double rate)
    {
        const std::complex<double> jw (0, std::tan (3.14159265358979323846 * std::min (hz, rate * 0.4999) / rate)); std::complex<double> h = 1;
        for (int i = 0; i < d.stages; ++i) { const auto& s = d.s[(size_t) i]; const auto p = jw / s.g, n = p * p + s.k * p + 1.0; h *= s.m0 + (s.m1 * p + s.m2) / n; } return h;
    }
    static double responseDb (const EqBand& b, double hz, double rate) { return b.on ? 20 * std::log10 (std::abs (response (design (b, rate), hz, rate)) + 1e-9) : 0.0; }

    void prepare (double sampleRate) { rate = sampleRate; rest(); }
    /** Not played for a while: starts again from silence, at the settings of that moment. */
    void rest() noexcept { for (auto& b : bands) { b.mix = 0; b.clear(); } level = 1; fresh = true; }

    /** In place. Adding, removing, switching and changing the kind of a point fades over a few milliseconds; everything else glides. Without points, the sound passes untouched. */
    void process (float* left, float* right, int n, const Bands& want, bool on, double levelDb) noexcept
    {
        const double wantLevel = on && std::abs (levelDb) > 0.001 ? std::pow (10.0, levelDb / 20) : 1.0;       // a 0 dB setting can arrive as 0.0000003, depending on how the processor rounds
        bool idle = level == 1 && wantLevel == 1;
        for (size_t i = 0; i < bands.size(); ++i) idle = idle && bands[i].mix == 0 && ! (on && want[i].on && want[i].type != EqBand::unused); if (idle) { fresh = false; return; }
        const double glide = 1 - std::exp (-chunk / (0.012 * rate)), fade = 1 / (0.008 * rate), slew = 1 - std::exp (-1 / (0.012 * rate)); if (fresh) level = wantLevel;
        for (int pos = 0; pos < n; pos += chunk)
        {
            const int m = std::min (chunk, n - pos); float* x[] = { left + pos, right + pos };
            for (size_t i = 0; i < bands.size(); ++i)
            {
                auto& b = bands[i]; const auto& w = want[i]; const bool active = on && w.on && w.type != EqBand::unused, same = w.type == b.now.type && w.slope == b.now.slope;
                if (b.mix == 0) { if (! active) continue; b.now = w; b.clear(); b.d = design (b.now, rate); if (fresh) b.mix = 1; }
                else if (same && (b.now.hz != w.hz || b.now.gain != w.gain || b.now.q != w.q))
                {
                    auto to = [glide] (double& v, double t, double near) { v = std::abs (t - v) < near ? t : v + (t - v) * glide; }; double f = std::log (b.now.hz), q = std::log (b.now.q);
                    to (f, std::log (w.hz), 1e-4); to (q, std::log (w.q), 1e-4); to (b.now.gain, w.gain, 1e-3); b.now.hz = f == std::log (w.hz) ? w.hz : std::exp (f); b.now.q = q == std::log (w.q) ? w.q : std::exp (q); b.d = design (b.now, rate);
                }
                const double target = active && same ? 1 : 0; double mix = b.mix;
                for (int c = 0; c < 2; ++c) { mix = b.mix; for (int k = 0; k < m; ++k) { mix = std::clamp (target, mix - fade, mix + fade); const double in = x[c][k]; double y = in; for (int s = 0; s < b.d.stages; ++s) y = b.tick (c, s, y); x[c][k] = (float) (in + mix * (y - in)); } }
                b.mix = mix; for (auto& c : b.state) for (auto& s : c) if (! std::isfinite (s[0] + s[1])) { b.clear(); break; }
            }
            if (level != 1 || wantLevel != 1) for (int k = 0; k < m; ++k) { level = std::abs (wantLevel - level) < 1e-6 ? wantLevel : level + (wantLevel - level) * slew; x[0][k] = (float) (x[0][k] * level); x[1][k] = (float) (x[1][k] * level); }
        }
        fresh = false;
    }

private:
    static constexpr int chunk = 32;
    struct Band
    {
        EqBand now; Design d; double mix = 0; double state[2][maxStages][2] = {};
        void clear() noexcept { for (auto& c : state) for (auto& s : c) s[0] = s[1] = 0; }
        double tick (int c, int i, double x) noexcept
        {
            const auto& p = d.s[(size_t) i]; auto& z = state[c][i]; const double v3 = x - z[1], v1 = p.a1 * z[0] + p.a2 * v3, v2 = z[1] + p.a2 * z[0] + p.a3 * v3;
            z[0] = 2 * v1 - z[0]; z[1] = 2 * v2 - z[1]; return p.m0 * x + p.m1 * v1 + p.m2 * v2;
        }
    };
    std::array<Band, numBands> bands; double rate = 48000, level = 1; bool fresh = true;
};
