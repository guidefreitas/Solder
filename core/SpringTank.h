// Dispersive spring model used between the two transducer coils of a reverb tank.
// Each spring: a delay loop with a cascade of stretched all-pass sections (gives the falling "boing"
// chirp of a real spring), damping, and slight modulation. Runs decimated: springs carry < 5 kHz.
#pragma once
#include <vector>
#include <cmath>
#include <algorithm>

namespace solder {

class SpringTank
{
public:
    void prepare (double sampleRate, double decaySeconds)
    {
        decim = std::max (1, (int) std::floor (sampleRate / 12000.0));
        fs = sampleRate / decim;
        const double delays[2] = { 0.0331, 0.0411 };
        const double a[2] = { 0.62, 0.58 };
        for (int k = 0; k < 2; ++k)
        {
            auto& s = springs[k];
            s.a = a[k];
            s.ap.assign ((size_t) numAp * 2, 0.0);
            const int total = std::max (8, (int) (delays[k] * fs));
            s.delay.assign ((size_t) total, 0.0);
            s.pos = 0;
            const double groupDelay = delays[k] + numAp * (1 - s.a) / (1 + s.a) / fs;
            s.fb = -std::pow (10.0, -3.0 * 2 * groupDelay / std::max (0.1, decaySeconds));
            s.lp = 0; s.hpx = s.hpy = 0; s.out = 0;
        }
        // 8th-order Butterworth filters for decimation / interpolation at 4 kHz
        const double fc = std::min (4000.0, 0.35 * fs);
        const double q[4] = { 0.50980, 0.60134, 0.89998, 2.56292 };
        for (int i = 0; i < 4; ++i) { down[i].lowpass (fc, q[i], sampleRate); up[i].lowpass (fc, q[i], sampleRate); }
        count = 0; held = 0;
    }

    double process (double x) noexcept
    {
        for (auto& f : down) x = f.tick (x);
        double feed = 0;
        if (++count >= decim) { count = 0; held = step (x + 1e-20); feed = decim * held; }
        for (auto& f : up) feed = f.tick (feed);
        return feed;
    }

    /** Carries on with the echoes of another tank, which may run at another rate. No allocation. */
    void takeOver (const SpringTank& o) noexcept
    {
        for (int k = 0; k < 2; ++k)
        {
            auto& s = springs[k]; const auto& q = o.springs[k]; const size_t n = s.delay.size(), m = q.delay.size(); if (n == 0 || m == 0 || s.ap.size() != q.ap.size()) return;
            std::copy (q.ap.begin(), q.ap.end(), s.ap.begin()); s.lp = q.lp; s.hpx = q.hpx; s.hpy = q.hpy; s.out = q.out; s.pos = 0;
            for (size_t i = 0; i < n; ++i) { const double at = (double) i * (double) m / (double) n; const size_t j = (size_t) at; const double f = at - (double) j; s.delay[i] = (1 - f) * q.delay[((size_t) q.pos + j) % m] + f * q.delay[((size_t) q.pos + std::min (j + 1, m - 1)) % m]; }
        }
        if (decim == o.decim) { count = o.count; for (int i = 0; i < 4; ++i) { down[i] = o.down[i]; up[i] = o.up[i]; } }
        else
        {
            count = std::min (decim - 1, o.count * decim / o.decim); const double steps = fs > 0 ? (o.fs * o.decim) / (fs * decim) : 1;       // our sample is this many of the other's
            for (int i = 0; i < 4; ++i) { down[i].takeOver (o.down[i], steps, o.down[i].x, o.down[i].xp); const double in = i == 0 ? o.held : o.up[i].x; up[i].takeOver (o.up[i], steps, in, i == 0 ? in : o.up[i].xp); }
        }
    }

private:
    static constexpr int numAp = 80;
    struct Biquad
    {
        double b0=0,b1=0,b2=0,a1=0,a2=0,z1=0,z2=0, x=0,xp=0,y=0,yp=0;       // the last two in and out
        void lowpass (double f, double q, double sr)
        {
            const double w = 2 * 3.14159265358979 * f / sr, c = std::cos (w), al = std::sin (w) / (2 * q), a0 = 1 + al;
            b0 = (1 - c) / 2 / a0; b1 = (1 - c) / a0; b2 = b0; a1 = -2 * c / a0; a2 = (1 - al) / a0; z1 = z2 = x = xp = y = yp = 0;
        }
        /** From the last two values going in and coming out of the same filter at another rate, with a straight line through each. */
        void takeOver (const Biquad& o, double steps, double x0, double x1) noexcept
        {
            x = x0; y = o.y; xp = x0 - (x0 - x1) * steps; yp = o.y - (o.y - o.yp) * steps;
            z2 = b2 * x - a2 * y; z1 = b1 * x - a1 * y + b2 * xp - a2 * yp;
        }
        double tick (double in) noexcept { xp = x; yp = y; x = in; y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    };
    struct Spring { double a = 0, fb = 0, lp = 0, hpx = 0, hpy = 0, out = 0; std::vector<double> ap, delay; int pos = 0; } springs[2];

    double step (double in) noexcept
    {
        double sum = 0;
        for (auto& s : springs)
        {
            double y = in + s.fb * s.out;
            double* z = s.ap.data();
            for (int i = 0; i < numAp; ++i) { const double xn = y; y = s.a * xn + z[0]; z[0] = xn - s.a * y; ++z; }
            const double d = s.delay[(size_t) s.pos];
            s.delay[(size_t) s.pos] = y;
            if (++s.pos >= (int) s.delay.size()) s.pos = 0;
            s.lp += 0.62 * (d - s.lp);
            const double hp = s.lp - s.hpx + 0.965 * s.hpy; s.hpx = s.lp; s.hpy = hp;
            s.out = hp;
            sum += hp;
        }
        return sum;
    }

    Biquad down[4], up[4];
    int decim = 1, count = 0;
    double fs = 12000, held = 0;
};

} // namespace solder
