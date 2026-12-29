// Stereo delay, digital or tape style. Only standard C++, so that the page can draw exactly what is played.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

/** A memory of past samples. at (k): what was put k puts ago. */
class Line
{
public:
    void resize (int atLeast) { int n = 16; while (n < atLeast + 4) n *= 2; d.assign ((size_t) n, 0.0f); mask = n - 1; w = 0; }
    void clear() noexcept { std::fill (d.begin(), d.end(), 0.0f); }
    void put (float x) noexcept { d[(size_t) w] = x; w = (w + 1) & mask; }
    float at (int k) const noexcept { return d[(size_t) ((w - k) & mask)]; }
    /** Between samples, by a cubic curve through the four around it. k at least 2. */
    float between (double k) const noexcept
    {
        const int i = (int) k; const float f = (float) (k - i), a = at (i - 1), b = at (i), c = at (i + 1), e = at (i + 2);
        const float c1 = 0.5f * (c - a), c2 = a - 2.5f * b + 2 * c - 0.5f * e, c3 = 0.5f * (e - a) + 1.5f * (b - c); return ((c3 * f + c2) * f + c1) * f + b;
    }
private:
    std::vector<float> d = std::vector<float> (16, 0.0f); int mask = 15, w = 0;
};

/** Low cut or high cut, 12 dB per octave, for two channels (the same trapezoidal filter as the equalizer's). */
struct CutFilter
{
    void set (double hz, double rate, bool highPass) noexcept
    {
        if (hz == lastHz && rate == lastRate) return; lastHz = hz; lastRate = rate; high = highPass; const double g = std::tan (3.14159265358979 * std::clamp (hz, 5.0, rate * 0.49) / rate); a1 = 1 / (1 + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    void clear() noexcept { s = {}; }
    float process (int c, float x) noexcept
    {
        auto& z = s[(size_t) c]; const double v3 = x - z[1], v1 = a1 * z[0] + a2 * v3, v2 = z[1] + a2 * z[0] + a3 * v3; z[0] = 2 * v1 - z[0]; z[1] = 2 * v2 - z[1]; return (float) (high ? x - k * v1 - v2 : v2);
    }
private:
    static constexpr double k = 1.41421356; double a1 = 1, a2 = 0, a3 = 0, lastHz = 0, lastRate = 0; bool high = false; std::array<std::array<double, 2>, 2> s {};
};

/** How an effect's Mix divides: up to 50% the effect comes in under the full dry sound, from there the dry sound goes away. */
struct MixLaw { static double dry (double mix) { return std::min (1.0, 2 - 2 * mix); } static double wet (double mix) { return std::min (1.0, 2 * mix); } };

struct DelaySettings
{
    enum Type { digital, tape };
    bool on = false; int type = digital; double seconds = 0.38, feedback = 0.35, mix = 0.25; bool ping = false; double wow = 0.4, lowCut = 120, highCut = 6000;
    static constexpr double longest = 4.0, shortest = 0.02;
    /** Until the repeats are 60 dB down. */
    double tail() const { return ! on ? 0.0 : feedback < 0.01 ? seconds : std::min (30.0, seconds * (1 + std::log (0.001) / std::log (std::min (feedback, 0.98)))); }
    // Note values in quarter notes
    static constexpr int numNotes = 10;
    static constexpr const char* noteNames[numNotes] = { "1/16", "1/8 triplet", "1/16 dotted", "1/8", "1/4 triplet", "1/8 dotted", "1/4", "1/2 triplet", "1/4 dotted", "1/2" };
    static constexpr double noteQuarters[numNotes] = { 0.25, 1 / 3.0, 0.375, 0.5, 2 / 3.0, 0.75, 1, 4 / 3.0, 1.5, 2 };
    /** At very slow tempos, the note is halved until it fits: still on the beat. */
    static double noteSeconds (int note, double bpm) { double t = noteQuarters[std::clamp (note, 0, numNotes - 1)] * 60 / std::clamp (bpm, 10.0, 999.0); while (t > longest) t /= 2; return std::max (t, shortest); }
};

class StereoDelay
{
public:
    void prepare (double sampleRate) { rate = sampleRate; for (auto& l : lines) l.resize ((int) ((DelaySettings::longest + 0.02) * rate) + 8); ringing = true; rest(); }
    /** Not played for a while: starts again from silence, at the settings of that moment. */
    void rest() noexcept { fresh = true; if (ringing) forget(); }
    bool isRinging() const noexcept { return ringing; }

    /** In place. Switched off, the last repeats still ring out; after that the sound passes untouched. */
    void process (float* left, float* right, int n, const DelaySettings& s) noexcept
    {
        if (! s.on && ! ringing && dry == 1) { fresh = false; return; }
        const double wantDry = s.on ? MixLaw::dry (s.mix) : 1, wantWet = MixLaw::wet (s.mix), wantSend = s.on ? 1 : 0, wantBack = std::min (s.feedback, s.on ? s.type == DelaySettings::tape ? 1.05 : 0.985 : 0.8) * (s.type == DelaySettings::tape ? 1.02 : 1.0), wantPing = s.ping ? 1 : 0;
        const double target = std::clamp (s.seconds, DelaySettings::shortest, DelaySettings::longest) * rate, step = 1 / (0.015 * rate);
        if (fresh) { type = s.type; dry = wantDry; wet = wantWet; send = wantSend; back = wantBack; ping = wantPing; gate = 1; head = next = type == DelaySettings::tape ? target : std::round (target); fade = 1; wow = s.wow; fresh = false; }
        ringing = ringing || s.on;
        low.set (s.lowCut, rate, true); high.set (s.highCut, rate, false); const float heads = (float) (1 - std::exp (-2 * 3.14159265 * 7000 / rate)); const int longEnough = (int) (std::max ({ target, head, next }) + 0.1 * rate);
        auto to = [step] (double& v, double t) { v = std::clamp (t, v - step, v + step); };
        for (int i = 0; i < n; ++i)
        {
            to (dry, wantDry); to (wet, wantWet); to (send, wantSend); to (back, wantBack); to (ping, wantPing); to (gate, type == s.type ? 1 : 0);
            if (gate == 0) { type = s.type; head = next = type == DelaySettings::tape ? target : std::round (target); fade = 1; for (auto& t : tone) t = 0; }
            float y[2];
            if (type == DelaySettings::tape)
            {
                // The tape's speed follows the time setting, so repeats bend in pitch. Wow and flutter: up to 0.4 % at 0.6 Hz and 0.15 % at 6.3 Hz, and a slow drift
                head += std::clamp ((target - head) / (0.12 * rate), -0.5, 0.5); wow += (s.wow - wow) * step; if ((count++ & 15) == 0) turn();
                shake += (shakeTo - shake) / 16; const double at = std::max (2.0, head + shake); for (int c = 0; c < 2; ++c) { y[c] = lines[(size_t) c].between (at); tone[c] += (y[c] - tone[c]) * heads; y[c] = tone[c]; }
            }
            else
            {
                // Another time fades in over the one before, without a change in pitch
                if (fade == 1 && std::round (target) != head) { next = std::round (target); fade = 0; }
                for (int c = 0; c < 2; ++c) y[c] = lines[(size_t) c].at ((int) head); if (fade < 1) { fade = std::min (1.0, fade + step * 0.4); for (int c = 0; c < 2; ++c) y[c] += (float) fade * (lines[(size_t) c].at ((int) next) - y[c]); if (fade == 1) head = next; }
            }
            for (int c = 0; c < 2; ++c) y[c] = high.process (c, low.process (c, y[c]));
            // Ping-pong: both sides go into the left line, which feeds the right one, which feeds the left
            const float p = (float) ping, b = (float) back, g = (float) send, mid = 0.5f * (left[i] + right[i]);
            const float in[] = { g * (left[i] * (1 - p) + mid * p) + b * (y[0] * (1 - p) + y[1] * p), g * right[i] * (1 - p) + b * (y[1] * (1 - p) + y[0] * p) };
            for (int c = 0; c < 2; ++c) { const float x = hold (in[c]); lines[(size_t) c].put (x); quiet = std::abs (x) > 1e-5f ? 0 : std::min (quiet + 1, 1 << 30); }
            const float v = (float) (wet * gate), d = (float) dry; left[i] = left[i] * d + y[0] * v; right[i] = right[i] * d + y[1] * v;
        }
        if (! std::isfinite (tone[0] + tone[1] + left[n - 1] + right[n - 1])) forget();
        if (! s.on && send == 0 && quiet / 2 > longEnough) forget();
    }

private:
    /** Tape rounds off gradually, the digital memory only what goes over full scale. */
    float hold (float x) const noexcept
    {
        if (! (std::abs (x) < 1e6f)) return 0; if (type == DelaySettings::tape) return x / std::sqrt (1 + x * x); const float a = std::abs (x); return a <= 1 ? x : std::copysign (1 + std::tanh (a - 1), x);
    }
    void turn() noexcept
    {
        constexpr double tau = 6.28318530717959; const double dt = 16 / rate; auto go = [&] (double& p, double hz) { p += tau * hz * dt; if (p > tau) p -= tau; }; go (slow, 0.6); go (quick, 6.3); go (drift, 0.17);
        shakeTo = wow * rate * (0.00106 * std::sin (slow) + 0.000038 * std::sin (quick) + 0.0012 * std::sin (drift + 0.8 * std::sin (slow)));
    }
    void forget() noexcept { for (auto& l : lines) l.clear(); low.clear(); high.clear(); for (auto& t : tone) t = 0; ringing = false; quiet = 0; }

    std::array<Line, 2> lines; CutFilter low, high; double rate = 48000, dry = 1, wet = 0, send = 0, back = 0, ping = 0, gate = 1, head = 0, next = 0, fade = 1, wow = 0, shake = 0, shakeTo = 0, slow = 0, quick = 0, drift = 0;
    float tone[2] = {}; int type = 0, quiet = 0; unsigned count = 0; bool fresh = true, ringing = false;
};
