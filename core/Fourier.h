// A small radix-2 FFT, so the acoustics code has no dependencies.
#pragma once
#include <cmath>
#include <complex>
#include <vector>

namespace solder
{
using Cpx = std::complex<double>;
constexpr double pi = 3.14159265358979323846;

class Fourier
{
public:
    explicit Fourier (int size) : n (size), twiddle ((size_t) size / 2) { for (int i = 0; i < n / 2; ++i) twiddle[(size_t) i] = std::polar (1.0, -2 * pi * i / n); }
    int size() const { return n; }

    /** In place. The inverse includes the 1/n. */
    void run (std::vector<Cpx>& x, bool inverse) const
    {
        for (int i = 1, j = 0; i < n; ++i) { int bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap (x[(size_t) i], x[(size_t) j]); }
        const double sign = inverse ? -1.0 : 1.0;
        for (int len = 2; len <= n; len <<= 1)
        {
            const int half = len / 2, step = n / len;
            for (int i = 0; i < n; i += len)
                for (int k = 0; k < half; ++k)
                {
                    const Cpx& t = twiddle[(size_t) (k * step)]; const double wr = t.real(), wi = t.imag() * sign;
                    Cpx &a = x[(size_t) (i + k)], &b = x[(size_t) (i + k + half)];
                    const double br = b.real() * wr - b.imag() * wi, bi = b.real() * wi + b.imag() * wr;
                    b = { a.real() - br, a.imag() - bi }; a = { a.real() + br, a.imag() + bi };
                }
        }
        if (inverse) for (auto& v : x) v /= n;
    }

    /** Real signal from the lower half of its spectrum (n/2 + 1 bins). */
    std::vector<double> toTime (const std::vector<Cpx>& half) const
    {
        std::vector<Cpx> x ((size_t) n); for (int k = 0; k <= n / 2 && k < (int) half.size(); ++k) { x[(size_t) k] = half[(size_t) k]; if (k > 0 && k < n / 2) x[(size_t) (n - k)] = std::conj (half[(size_t) k]); }
        x[0] = x[0].real(); x[(size_t) n / 2] = x[(size_t) n / 2].real();
        run (x, true); std::vector<double> r ((size_t) n); for (int i = 0; i < n; ++i) r[(size_t) i] = x[(size_t) i].real(); return r;
    }

    /** Minimum-phase response with the given magnitudes in dB (n/2 + 1 bins), through the real cepstrum. */
    std::vector<Cpx> minimumPhase (const std::vector<double>& db) const
    {
        std::vector<Cpx> x ((size_t) n); for (int k = 0; k <= n / 2; ++k) { x[(size_t) k] = db[(size_t) k] * std::log (10.0) / 20; if (k > 0 && k < n / 2) x[(size_t) (n - k)] = x[(size_t) k]; }
        run (x, true); for (int i = 1; i < n / 2; ++i) { x[(size_t) i] *= 2.0; x[(size_t) (n - i)] = 0; }
        run (x, false); std::vector<Cpx> r ((size_t) n / 2 + 1); for (size_t k = 0; k < r.size(); ++k) r[k] = std::exp (x[k]); return r;
    }

private:
    int n; std::vector<Cpx> twiddle;
};

/** Straight lines between points on a log-frequency axis, flat beyond the ends. */
struct CurvePoint { double hz, db; };
inline double curveAt (const std::vector<CurvePoint>& c, double f)
{
    if (f <= c.front().hz) return c.front().db;
    if (f >= c.back().hz) return c.back().db;
    size_t i = 0; while (c[i + 1].hz < f) ++i;
    const double t = std::log (f / c[i].hz) / std::log (c[i + 1].hz / c[i].hz), s = t * t * (3 - 2 * t); return c[i].db + (c[i + 1].db - c[i].db) * s;
}
}
