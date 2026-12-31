// Lets a held note grow into feedback, as near a loud amp: the amp's sound travels to the guitar and drives the strings that are still ringing.
// No dependencies beyond Fourier.h, no allocation after prepare().
#pragma once
#include "Fourier.h"
#include <algorithm>
#include <array>

namespace solder
{
/** Up to eight partials of what the guitar is playing, each a lightly damped resonance like the string's own. They are driven by the amp's sound, late by the distance
    to it, and what they do is added to the guitar. Which partial wins follows from the distance, the amp and how it saturates; nothing is triggered.

    What keeps it in bounds: guitar and feedback together never pass the peak of your own picking (limit()), whatever the amp does in between.
    Only partials the guitar itself is playing can ring, so silence, hum and a damped string end it. */
class AmpFeedback
{
public:
    struct Settings { bool on = false; double metres = 1.5, amount = 0.5; };      // amount: 0 to 1, how strongly the sound moves the strings
    static constexpr int piece = 32;                          // the guitar has to go through the amp in pieces of at most this many samples
    static constexpr double nearest = 0.5, furthest = 6;      // metres
    static constexpr int numModes = 8;

    void prepare (double sampleRate)
    {
        rate = sampleRate; step = std::max (1, (int) std::lround (rate / 12000)); slow = rate / step;
        taps.resize ((size_t) (12 * step + 1)); double sum = 0; const int len = (int) taps.size();
        for (int i = 0; i < len; ++i) { const double t = i - (len - 1) / 2.0, cut = 0.18 / step, w = 0.5 - 0.5 * std::cos (2 * pi * (i + 1) / (len + 1)); sum += taps[(size_t) i] = w * (t == 0 ? 2 * cut : std::sin (2 * pi * cut * t) / (pi * t)); }
        for (double& v : taps) v /= sum;
        recent.assign ((size_t) len, 0.0); heard.assign ((size_t) size, 0.0); window.resize ((size_t) size); for (int i = 0; i < size; ++i) window[(size_t) i] = 0.5 - 0.5 * std::cos (2 * pi * i / size); spectrum.assign ((size_t) size, {}); power.assign ((size_t) size / 2, 0.0); hum = power;
        int n = 64; while (n < (int) (furthest / speed * rate) + 4 * piece) n *= 2; air.assign ((size_t) n, 0.0f); lowCut = 1 - std::exp (-2 * pi * 90 / rate); highCut = 1 - std::exp (-2 * pi * 3000 / rate);
        envFall = std::exp (-1 / (0.03 * rate)); bodyFall = std::exp (-1 / (0.15 * rate)); phaseIn = 1 - std::exp (-2 * pi * 8 / rate); rest();
    }
    /** Silence at once, and everything forgotten. */
    void rest() noexcept
    {
        if (asleep) return;
        std::fill (recent.begin(), recent.end(), 0.0); std::fill (heard.begin(), heard.end(), 0.0); std::fill (hum.begin(), hum.end(), 0.0); std::fill (air.begin(), air.end(), 0.0f);
        for (auto& m : modes) m = {}; recentPos = heardPos = airPos = tick = hop = steadyFor = 0; env = body = peak = low = high = away = steady = steadyBefore = steadyTime = 0; floor = 0.0001; before.fill (0); sinceOnset = 1000; mutedFrom = mutedFor = 0; fade = 1; open = muted = false; closedFor = 0; gain = 1; asleep = true; now = 0;
    }
    /** Lets go of the strings quickly without a click: the amp has been swapped for another. */
    void letGo() noexcept { held = 0.12; }
    /** Whether add() and hear() have anything to do: also for a moment after switching off, while it fades. */
    bool active (const Settings& s) const noexcept { return s.on || ! asleep; }
    /** The strength of the feedback now, from 0 to 1, 1 being as loud as it gets. For the display. */
    float strength() const noexcept { return (float) now; }

    /** The guitar, with the feedback added in place. n: at most piece. late: samples the pedals and the amp delay the sound, which count as part of the way. free false: fades out and stays out. */
    void add (float* m, int n, const Settings& s, int late, bool free) noexcept
    {
        const bool on = s.on && free; if (! on && asleep) return; asleep = false; const double want = std::clamp (std::clamp (s.metres, nearest, furthest) / speed * rate - late, (double) piece, (double) air.size() - 2 * piece);
        if (away == 0) away = want; const int mask = (int) air.size() - 1; const double push = strengthOf (s) / rate; bool sane = true;
        for (int i = 0; i < n; ++i)
        {
            const double x = m[i]; env = std::max (std::abs (x), env * envFall); body = std::max (env, body * bodyFall);
            away += std::clamp ((want - away) * 0.0005, -0.1, 0.1);                         // walking, not jumping
            const double at = away - i; const int k = (int) at; const double f = at - k, a = air[(size_t) ((airPos - k) & mask)], b = air[(size_t) ((airPos - k - 1) & mask)], drive = (a + f * (b - a)) * push;
            double sum = 0; for (auto& q : modes) if (q.used) { const double d = drive * q.reach; q.s = { q.s.real() * q.turn.real() - q.s.imag() * q.turn.imag() + d * q.way.real(), q.s.real() * q.turn.imag() + q.s.imag() * q.turn.real() + d * q.way.imag() }; sum += q.s.real(); }
            const double top = limit(); gain += (gainTo - gain) * 0.02; sum = std::clamp (sum * gain, -top, top); sane = sane && std::isfinite (sum); const double out = x + (sane ? sum : 0.0); m[i] = (float) out;
            for (auto& q : modes) if (q.used) { q.own = { q.own.real() * q.spin.real() - q.own.imag() * q.spin.imag(), q.own.real() * q.spin.imag() + q.own.imag() * q.spin.real() }; q.heard += (drive * std::conj (q.own) - q.heard) * phaseIn; q.played += (out * std::conj (q.own) - q.played) * phaseIn; }
            recent[(size_t) recentPos] = x; if (++recentPos == (int) recent.size()) recentPos = 0;
            if (++tick >= step) { tick = 0; double v = 0; const size_t len = taps.size(); size_t p = (size_t) recentPos; for (size_t t = 0; t < len; ++t) { v += taps[t] * recent[p]; if (++p == len) p = 0; } listen (v, on); }
        }
        if (! sane) rest(); else if (! on && ! ringing()) rest();
    }
    /** What the amp made of it: one or two outputs, 1 = full scale. Follows every add(), with the same n. scale: undoes a level set on the output. */
    void hear (const float* left, const float* right, int n, float scale = 1) noexcept
    {
        if (asleep) return; const int mask = (int) air.size() - 1;
        for (int i = 0; i < n; ++i) { double x = scale * (right != nullptr ? 0.5 * (left[i] + right[i]) : left[i]); if (! (std::abs (x) < 1e3)) x = 0; low += (x - low) * lowCut; high += (x - low - high) * highCut; airPos = (airPos + 1) & mask; air[(size_t) airPos] = (float) std::clamp (high, -2.0, 2.0); }
    }

private:
    struct Mode
    {
        bool used = false, sure = false; double w = 0, seen = 0, level = 0, ratio = 0, reach = 0; int parent = -1, missed = 0, age = 0, seenFor = 0; std::array<double, 8> levels {};       // w: radians per slow sample. seen: the same from the last spectrum. ratio: to its parent, once it's too weak to follow by itself
        Cpx s, turn, osc { 1, 0 }, a, b, last, own { 1, 0 }, spin { 1, 0 }, heard, played, way { 1, 0 };        // own: the partial's own clock, at full rate. heard, played: the sound at the strings and the guitar with its feedback, against that clock. way: how the push is turned
    };
    static constexpr double speed = 343, share = 0.45; static constexpr double fadeOut = 4; static constexpr int size = 2048, hopSize = 256, beat = 24;       // beat: slow samples between control steps, 2 ms

    /** As much feedback as there may be now: less than the pick's own peak, together with what the guitar still does. So it can only come up as the note dies down. */
    double limit() const noexcept { return std::max (0.0, share * (std::min (peak, 1.0) - 1.3 * body)) * fade; }
    static double strengthOf (const Settings& s) noexcept { const double a = std::clamp (s.amount, 0.0, 1.0); return 14 * a * a * a / std::clamp (s.metres, nearest, furthest); }
    bool ringing() const noexcept { for (auto& q : modes) if (q.used && std::norm (q.s) > 1e-12) return true; return false; }

    void listen (double v, bool on) noexcept
    {
        heard[(size_t) heardPos] = v; heardPos = (heardPos + 1) & (size - 1);
        for (auto& q : modes) if (q.used) { q.osc *= Cpx (std::cos (q.w), -std::sin (q.w)); const double c = 1 - std::exp (-2 * pi * 18 / slow); q.a += (v * q.osc - q.a) * c; q.b += (q.a - q.b) * c; }
        if (++hop >= hopSize) { hop = 0; analyse(); }
        if (hop % beat == 0) control (beat / slow, on);
    }

    /** Every 2 ms: is the guitar still playing, where are its partials, and how much is each string damped. */
    void control (double dt, bool on) noexcept
    {
        // The pick: the level doubles within a twentieth of a second or less, and not only because two strings beat. Its peak then sets how loud feedback may get
        sinceOnset += dt; mutedFor = muted ? mutedFor + dt : 0;
        if (muted && open && mutedFor < 0.25 && env > 0.6 * mutedFrom && env < 1.2 * mutedFrom) { muted = false; before.fill (env); }       // two strings that beat: the level is back where it was
        const bool beating = muted && open && mutedFor < 0.25 && env < 1.2 * mutedFrom;
        if (! beating && env > 2.2 * std::min (before[0], before[1]) && env > std::max (0.002, 4 * floor) && (! open || muted || env > 0.25 * peak)) { if (sinceOnset > 0.08) { peak = env; for (auto& q : modes) q.sure = false; } sinceOnset = 0; muted = false; open = true; closedFor = 0; }
        peak = sinceOnset < 0.08 ? std::max (peak, env) : std::max (env, peak * std::exp (-dt / 25));
        // A damped string falls much faster than one that rings
        if ((pastTime += dt) >= 0.025) { pastTime = 0; for (size_t i = before.size() - 1; i > 0; --i) before[i] = before[i - 1]; before[0] = env; }
        if (! muted) { muted = sinceOnset > 0.15 && env < 0.2 * before[4]; quietest = env; if (muted) mutedFrom = before[4]; } else { quietest = std::min (quietest, env); if (env > 2.5 * quietest + 0.0002) muted = false; }        // stays damped until something is played again
        if (muted) ringingOut = 0;
        if (open && env < std::max ({ 0.0002, 0.001 * peak, 2.5 * floor })) { open = false; ringingOut = muted ? 0.0 : fadeOut; }
        if (! open) { ringingOut = std::max (0.0, ringingOut - dt); closedFor += dt; if (closedFor > 1.5) floor += (std::min (env, 0.01) - floor) * dt / 0.5; }
        // Hum and hiss: quiet and not dying away, as every string does. From then on the guitar has to be clearly above that to count as playing
        steady += (env - steady) * dt / 0.2; if ((steadyTime += dt) >= 1) { steadyTime = 0; steadyFor = sinceOnset > 1.5 && steady < 0.02 && steady > 0.97 * steadyBefore ? steadyFor + 1 : 0; if (steadyFor >= (open ? 3 : 1)) floor = steady; steadyBefore = steady; } if (steady < floor) floor = std::max (0.0, steady);
        held = std::max (0.0, held - dt); if (open) fade = 1; else if (ringingOut > 0) fade = std::pow (10.0, -3 * (1 - ringingOut / fadeOut));       // 60 dB in all: an amp with a lot of gain hides the first half
        const bool stop = ! on || held > 0 || muted || (! open && ringingOut == 0);

        double total = 0, most = 0; for (auto& q : modes) if (q.used) { const double a = std::abs (q.s); total += a; most = std::max (most, a); }
        const double top = limit(), full = top > 1e-9 ? total / top : total > 0 ? 10.0 : 0.0; gainTo = full > 1 ? 1 / full : 1; now += (std::min (1.0, peak > 1e-6 ? std::min (total, top) / (share * peak) : 0.0) - now) * 0.05;
        for (auto& q : modes)
        {
            if (! q.used) continue; const double hz = q.w * slow / (2 * pi);
            // Follows bends and vibrato by how fast the partial turns against the last guess
            if (q.missed == 0) { if (++q.age > 30) q.w += 0.06 * std::clamp (std::arg (q.b * std::conj (q.last)), -0.3, 0.3) / beat; q.w = std::clamp (q.w, q.seen * 0.94, q.seen * 1.06); }
            else if (q.parent >= 0 && modes[(size_t) q.parent].used && modes[(size_t) q.parent].missed == 0) q.w += (modes[(size_t) q.parent].w * q.ratio - q.w) * 0.1;
            q.last = q.b;
            double loss = 1.0 + std::pow (hz / 500, 1.5); const double part = most > 0 ? std::abs (q.s) / most : 1;
            if (full > 0.5) loss += 12 * (full - 0.5) * std::min (full, 4.0) + 3 * (1 - part) * std::min (1.0, full);        // the string can't swing further, and the strongest partial takes over
            const bool gone = q.missed > 4; if (gone) loss += 45; else if (! q.sure) loss += 30; if (stop) loss = std::max (loss, held > 0 || ! on ? 90.0 : 35.0);       // about as fast as a hand stops a string
            q.reach = stop || gone ? 0.0 : hz / (hz + 150) / (1 + hz * hz / 360000);       // sound moves the strings and the guitar's wood best in the middle
            const double r = std::exp (-loss / rate), w = q.w / step; q.spin = { std::cos (w), std::sin (w) }; q.turn = r * q.spin;
            // Where the sound arrives against the string's swing, it would hold a note back for seconds, and a player takes half a step. So does this: never more than an eighth of a turn from where it helps most
            const Cpx round = q.heard * std::conj (q.played); if (std::abs (round) > 1e-14) { const double late = std::arg (round), most = pi / 4; q.way += (std::polar (1.0, std::clamp (late, -most, most) - late) - q.way) * 0.1; if (const double o = std::abs (q.way); o > 0.01) q.way /= o; }
            if (const double o = std::abs (q.own); o > 0) q.own /= o;
            if (const double o = std::abs (q.osc); o > 0) q.osc /= o;
            if ((gone || stop) && std::norm (q.s) < 1e-10) q = {};
        }
    }

    /** Every 21 ms: the partials of the last sixth of a second. */
    void analyse() noexcept
    {
        const int len = std::clamp ((int) (sinceOnset * slow), size / 2, size); const bool brief = len < size;       // after a pick, only what came since
        for (int i = 0; i < size; ++i) { const int k = i - (size - len); spectrum[(size_t) i] = k < 0 ? 0.0 : heard[(size_t) ((heardPos + i) & (size - 1))] * (brief ? 0.5 - 0.5 * std::cos (2 * pi * k / len) : window[(size_t) i]); } fourier.run (spectrum, false);
        const double bin = 2 * pi / size; const int from = std::max (3, (int) (72 / slow * size)), to = std::min (size / 2 - 2, (int) (1700 / slow * size)); double top = 0;
        for (int k = from - 1; k <= to + 1; ++k) { power[(size_t) k] = std::abs (spectrum[(size_t) k]) * 4 / len; if (k >= from && k <= to) top = std::max (top, power[(size_t) k]); }
        if (! open && closedFor > 0.5) for (size_t k = 0; k < hum.size(); ++k) hum[k] += (power[k] - hum[k]) * 0.1;       // what is there while nobody plays
        struct Peak { double w, level; }; std::array<Peak, 24> found {}; int count = 0; const double weakest = std::max ({ top * 0.003, 0.00002, 0.3 * floor });
        for (int k = from; k <= to; ++k)
        {
            const double a = power[(size_t) k - 1], b = power[(size_t) k], c = power[(size_t) k + 1]; if (b < weakest || b < a || b <= c || b < 2 * std::max ({ hum[(size_t) k - 1], hum[(size_t) k], hum[(size_t) k + 1] })) continue;
            const double la = std::log (a + 1e-12), lb = std::log (b), lc = std::log (c + 1e-12), bend = la - 2 * lb + lc, off = bend < 0 ? std::clamp (0.5 * (la - lc) / bend, -0.5, 0.5) : 0.0; const Peak p { (k + off) * bin, b };
            int at = count < (int) found.size() ? count++ : (int) found.size() - 1; if (at == (int) found.size() - 1 && found[(size_t) at].level >= p.level) continue;
            while (at > 0 && found[(size_t) at - 1].level < p.level) { found[(size_t) at] = found[(size_t) at - 1]; --at; } found[(size_t) at] = p;
        }
        std::array<bool, 24> taken {}; const bool settled = sinceOnset > size / 2 / slow;
        if (! open)
        {
            // Below the noise there is nothing to follow, and the fade ends it. Unless a partial drops out while it can still be told from the noise: that string was damped, and with the loudest one go those that are hidden
            double loudest = 0; bool damped = false; std::array<bool, numModes> hidden {};
            for (size_t j = 0; j < modes.size(); ++j) if (auto& q = modes[j]; q.used) { const size_t k = (size_t) std::clamp ((int) std::lround (q.w / bin), from, to); const double level = std::max ({ power[k - 1], power[k], power[k + 1] }), noise = std::max ({ 0.00002, 0.1 * floor, hum[k - 1], hum[k], hum[k + 1] }); double& before = q.levels[(size_t) (q.seenFor % 8)]; const bool plain = ++q.seenFor > 8 && before > 3 * noise, drop = plain && level < 0.25 * before; if (drop) q.missed = 99; if (plain && before > loudest) { loudest = before; damped = drop; } hidden[j] = ! plain; before = level; }
            if (damped) for (size_t j = 0; j < modes.size(); ++j) if (hidden[j]) modes[j].missed = 99;
            return;
        }
        for (auto& q : modes)
        {
            if (! q.used) continue; int best = -1; double miss = std::max (0.03 * q.w, 1.2 * bin); for (int i = 0; i < count; ++i) if (const double d = std::abs (found[(size_t) i].w - q.w); ! taken[(size_t) i] && d < miss) { miss = d; best = i; }
            if (best >= 0) { taken[(size_t) best] = true; q.seen = found[(size_t) best].w; q.level = found[(size_t) best].level; q.missed = 0;
                // One string damped among others, or a quiet one: its partial falls by 12 dB in a sixth of a second, more than any that rings
                double& before = q.levels[(size_t) (q.seenFor % 8)]; const bool falling = ++q.seenFor > 8 && q.level < 0.25 * before; before = q.level; if (settled) q.sure = ! falling; }
            else { ++q.missed; const bool led = q.parent >= 0 && modes[(size_t) q.parent].used && modes[(size_t) q.parent].missed == 0 && modes[(size_t) q.parent].sure && settled; if (! led) { if (q.missed > 2) q.sure = false; } else { q.missed = 1; q.sure = true; } }
        }
        if (! open || ! settled || muted) return;
        for (int i = 0; i < count; ++i)
        {
            const auto& p = found[(size_t) i]; if (taken[(size_t) i] || p.level < (brief ? 0.05 : 0.02) * top) continue; bool close = false; Mode* spare = nullptr;
            for (auto& q : modes) { if (q.used && std::abs (q.w - p.w) < 2 * bin) close = true; if (! q.used && spare == nullptr) spare = &q; } if (close) continue; if (spare == nullptr) break;
            *spare = {}; spare->used = spare->sure = true; spare->w = spare->seen = p.w; spare->level = p.level;
        }
        // Overtones die sooner than the note itself. Then they follow it, by the ratio they had
        for (auto& q : modes) if (q.used && q.missed == 0) { q.parent = -1; for (int i = 0; i < numModes; ++i) { const auto& o = modes[(size_t) i]; if (&o == &q || ! o.used || o.missed > 0 || o.w >= 0.75 * q.w || o.level < 0.03 * q.level) continue; const double r = q.w / o.w; if (std::abs (r - std::round (r)) < 0.012 * r && (q.parent < 0 || o.level > modes[(size_t) q.parent].level)) { q.parent = i; q.ratio = r; } } }
    }

    Fourier fourier { size }; std::vector<double> taps { 1.0 }, recent { 0.0 }, heard, window, power, hum; std::vector<Cpx> spectrum; std::vector<float> air = std::vector<float> (64); std::array<Mode, numModes> modes; std::array<double, 5> before {};
    double rate = 48000, slow = 12000, lowCut = 0, highCut = 0, envFall = 0, bodyFall = 0, phaseIn = 0, fade = 1, mutedFrom = 0, mutedFor = 0, env = 0, body = 0, peak = 0, floor = 0, steady = 0, steadyBefore = 0, steadyTime = 0, quietest = 0, low = 0, high = 0, away = 0, sinceOnset = 1000, pastTime = 0, closedFor = 0, ringingOut = 0, held = 0, gain = 1, gainTo = 1, now = 0;
    int step = 4, recentPos = 0, heardPos = 0, airPos = 0, tick = 0, hop = 0, steadyFor = 0; bool open = false, muted = false, asleep = false;
};
}
