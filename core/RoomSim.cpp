#include "RoomSim.h"
#include "HeadSim.h"
#include <algorithm>
#include <random>

namespace solder
{
// Absorption at 125 Hz to 8 kHz from published tables (as collected in Vorlaender, Auralization, and the pyroomacoustics material
// database). Tables start at 125 Hz, so 63 Hz repeats that value; a missing 8 kHz repeats 4 kHz.
static Bands table (double a, double b, double c, double d, double e, double f, double g = -1) { return { a, a, b, c, d, e, f, g < 0 ? f : g }; }
const std::vector<Material>& floorMaterials()
{
    static const std::vector<Material> m { { "Concrete", table (0.01, 0.03, 0.05, 0.02, 0.02, 0.02, 0.02) }, { "Wood boards", table (0.10, 0.07, 0.06, 0.06, 0.06, 0.06) }, { "Ceramic tile", table (0.01, 0.01, 0.01, 0.02, 0.02, 0.02, 0.02) },
        { "Linoleum", table (0.02, 0.03, 0.03, 0.03, 0.03, 0.02) }, { "Thin carpet", table (0.02, 0.04, 0.08, 0.20, 0.35, 0.40) }, { "Thick carpet", table (0.08, 0.24, 0.57, 0.69, 0.71, 0.73) } };
    return m;
}
const std::vector<Material>& wallMaterials()
{
    static const std::vector<Material> m { { "Concrete", table (0.02, 0.03, 0.03, 0.03, 0.04, 0.07, 0.07) }, { "Brick", table (0.03, 0.03, 0.03, 0.04, 0.05, 0.07, 0.07) }, { "Stone", table (0.02, 0.02, 0.03, 0.04, 0.05, 0.05, 0.05) },
        { "Drywall", table (0.15, 0.10, 0.06, 0.04, 0.04, 0.05, 0.05) }, { "Wood panelling", table (0.18, 0.12, 0.10, 0.09, 0.08, 0.07, 0.07) } };
    return m;
}
const std::vector<Material>& ceilingMaterials()
{
    static const std::vector<Material> m { { "Drywall", table (0.20, 0.15, 0.10, 0.08, 0.04, 0.02) }, { "Concrete", table (0.02, 0.03, 0.03, 0.03, 0.04, 0.07, 0.07) }, { "Wood", table (0.18, 0.12, 0.10, 0.09, 0.08, 0.07, 0.07) }, { "Acoustic tile", table (0.49, 0.53, 0.53, 0.75, 0.92, 0.99) } };
    return m;
}

Bands panelAbsorption (double d, double flow)
{
    Bands r {}; const double z0 = airDensity * airSpeed;
    for (int b = 0; b < numBands; ++b)
    {
        double sum = 0; int cnt = 0;
        for (double f : { bandHz (b) * 0.794, bandHz (b), bandHz (b) * 1.26 })
        {
            const double x = f / flow, p = std::pow (x, -0.632), q = std::pow (x, -0.618), k0 = 2 * pi * f / airSpeed;
            const Cpx zc = z0 * Cpx (1 + 0.070 * p, -0.107 * p), k = k0 * Cpx (1 + 0.109 * q, -0.160 * q), zs = Cpx (0, -1) * zc * std::cos (k * d) / std::sin (k * d);
            for (int i = 0; i < 45; ++i) { const double t = (i + 0.5) * pi / 90, c = std::cos (t); sum += (1 - std::norm ((zs * c - z0) / (zs * c + z0))) * std::sin (2 * t) * pi / 90; } ++cnt;
        }
        r[(size_t) b] = std::clamp (sum / cnt, 0.0, 0.98);
    }
    return r;
}

double airLoss (double f, double celsius, double humidity)
{
    const double T = celsius + 273.15, t = T / 293.15, sat = std::pow (10, -6.8346 * std::pow (273.16 / T, 1.261) + 4.6151), h = humidity * sat;
    const double fo = 24 + 4.04e4 * h * (0.02 + h) / (0.391 + h), fn = std::pow (t, -0.5) * (9 + 280 * h * std::exp (-4.170 * (std::pow (t, -1.0 / 3) - 1)));
    return 8.686 * f * f * (1.84e-11 * std::sqrt (t) + std::pow (t, -2.5) * (0.01275 * std::exp (-2239.1 / T) / (fo + f * f / fo) + 0.1068 * std::exp (-3352.0 / T) / (fn + f * f / fn)));
}

Vec3 cabinetInRoom (const RoomSpec& r, const CabinetSpec& c)
{
    const double x = c.width / 2 + 0.02, y = c.depth + 0.03; return { std::clamp (r.cabX * r.width, std::min (x, r.width / 2), std::max (r.width - x, r.width / 2)), std::clamp (r.cabY * r.length, y, std::max (y, r.length - 0.3)), std::min (c.height / 2 + 0.02, r.height / 2) };
}
Vec3 micInRoom (const RoomSpec& r) { const double m = 0.1; return { std::clamp (r.micX * r.width, m, r.width - m), std::clamp (r.micY * r.length, m, r.length - m), std::clamp (r.micHeight, m, r.height - m) }; }

Vec3 listenerInRoom (const RoomSpec& r, const CabinetSpec& c, const Listener& you)
{
    const double m = 0.2, gap = 0.35; const auto cab = cabinetInRoom (r, c); Vec3 p { std::clamp (you.x * r.width, m, r.width - m), std::clamp (you.y * r.length, m, r.length - m), std::clamp (you.height, m, r.height - 0.1) };
    if (std::abs (p.x - cab.x) < c.width / 2 + gap && p.y < cab.y + gap && p.y > cab.y - c.depth - gap && p.z < cab.z + c.height / 2 + gap) p.y = cab.y + gap;       // room for a head in front of it
    return p;
}
Vec3 listenerFacing (const RoomSpec& r, const CabinetSpec& c, const Listener& you)
{
    // Seen from above with the cabinet at the top: x to the right, y down
    const auto d = cabinetInRoom (r, c) - listenerInRoom (r, c, you); const double n = std::max (0.01, std::hypot (d.x, d.y)), a = you.turn * pi / 180, s = std::sin (a), k = std::cos (a); return { (d.x * k - d.y * s) / n, (d.x * s + d.y * k) / n, 0 };
}

RoomFacts roomFacts (const RoomSpec& r, const CabinetSpec& cab)
{
    RoomFacts f; const auto panel = panelAbsorption (std::max (0.01, r.thickness), 12000), trap = panelAbsorption (0.40, 6000);
    const double wallArea = 2 * r.height * (r.width + r.length), flat = r.width * r.length, share = std::clamp (r.panels, 0.0, 0.95), corners = r.traps ? std::min (0.5, 4 * 0.85 * r.height / wallArea) : 0.0;
    static const Bands uneven { 0.02, 0.04, 0.08, 0.12, 0.16, 0.20, 0.25, 0.30 }, diffuser { 0.03, 0.06, 0.15, 0.45, 0.95, 0.88, 0.91, 0.90 };       // stands, cables and gear in any room; a quadratic residue diffuser
    double total = 0;
    for (size_t b = 0; b < numBands; ++b)
    {
        f.floor[b] = floorMaterials()[(size_t) r.floor].absorption[b];
        f.walls[b] = (1 - share) * wallMaterials()[(size_t) r.walls].absorption[b] + share * panel[b]; f.walls[b] = (1 - corners) * f.walls[b] + corners * trap[b];
        f.ceiling[b] = (1 - share) * ceilingMaterials()[(size_t) r.ceiling].absorption[b] + share * panel[b];
        f.scatter[b] = uneven[b] + (1 - uneven[b]) * std::clamp (r.diffusers, 0.0, 1.0) * diffuser[b];
        const double mean = (f.floor[b] * flat + f.ceiling[b] * flat + f.walls[b] * wallArea) / r.surface();
        f.t60[b] = 24 * std::log (10.0) / airSpeed * r.volume() / (-r.surface() * std::log (1 - mean) + 4 * airLoss (bandHz ((int) b)) / 4.343 * r.volume());
        if (b >= 2 && b <= 5) total += f.t60[b] / 4;
    }
    f.crossover = std::clamp (2000 * std::sqrt (f.t60[2] / r.volume()), 60.0, 300.0);
    f.criticalDistance = 0.057 * std::sqrt (r.volume() / total); const auto a = cabinetInRoom (r, cab), b = micInRoom (r); f.distance = (b - a).length(); f.arrival = f.distance / airSpeed; return f;
}

// ------------------------------------------------------------------------------------------- Response
static double between (const Bands& b, double hz) { const double x = std::clamp (std::log2 (hz / 62.5), 0.0, numBands - 1.0); const int i = std::min (numBands - 2, (int) x); return b[(size_t) i] + (b[(size_t) i + 1] - b[(size_t) i]) * (x - i); }

/** A microphone's signal, or with `you` what two ears hear. */
static std::vector<std::vector<float>> respond (const RoomSpec& room, const CabinetModel& cab, double rate, double delay, const Listener* you, int side)
{
    const auto& cs = cab.spec(); const auto facts = roomFacts (room, cs); const double L[] = { room.width, room.length, room.height }, V = room.volume(), S = room.surface(), c = airSpeed;
    const Vec3 middle = cabinetInRoom (room, cs), mid = you ? listenerInRoom (room, cs, *you) : micInRoom (room); const auto& mic = micModels()[(size_t) room.mic]; const double B = you ? 0.0 : mic.gradient, A = 1 - B;
    // One side of the cabinet: half of it, a little off the middle
    Vec3 src = middle; const double part = side == 0 ? 1.0 : 0.5; if (side != 0) { double off = 0; for (auto& s : cs.speakers()) off += std::abs (s.x) / cs.count; src.x += side * off; }
    Vec3 look = src - mid; { const double d = std::max (0.01, look.length()); look = { look.x / d, look.y / d, look.z / d }; }
    struct Ear { Vec3 at, aim; }; std::vector<Ear> ears { { mid, look } };
    const Vec3 ahead = you ? listenerFacing (room, cs, *you) : Vec3(), toRight { -ahead.y, ahead.x, 0 };
    if (you)               // for the standing waves. Low notes bend around a head, which delays them as if the ears were half as far apart again
    {
        ears.clear(); for (double s : { -0.13, 0.13 }) ears.push_back ({ { mid.x + s * toRight.x, mid.y + s * toRight.y, mid.z }, {} });
    }
    else if (room.stereo)       // two of the same microphone, half a metre apart and turned 25 degrees outwards. Left first, as seen facing the cabinet
    {
        const double h = std::max (0.01, std::hypot (look.x, look.y)); const Vec3 side { -look.y / h, look.x / h, 0 }; ears.clear();
        for (double s : { room.swapped ? 1.0 : -1.0, room.swapped ? -1.0 : 1.0 }) { Ear e { { std::clamp (mid.x + s * 0.25 * side.x, 0.05, L[0] - 0.05), std::clamp (mid.y + s * 0.25 * side.y, 0.05, L[1] - 0.05), mid.z }, {} }; const double p = std::cos (0.436), q = std::sin (0.436) * s; e.aim = { look.x * p + side.x * q, look.y * p + side.y * q, look.z }; const double n = e.aim.length(); e.aim = { e.aim.x / n, e.aim.y / n, e.aim.z / n }; ears.push_back (e); }
    }

    // How long, and a transform that holds it
    double longest = 0; for (double t : facts.t60) longest = std::max (longest, t); const double seconds = std::clamp (longest * 1.05 + 0.05, 0.25, 5.0);
    const int length = (int) (seconds * rate); int size = 1024; while (size < length + (int) (0.1 * rate)) size *= 2;
    const Fourier fft (size); const double hz = rate / size;

    // The cabinet: how it sounds straight ahead, as a filter, and how much less it sends elsewhere, per octave
    const int small = 1024; const CabinetModel coarse (cs, 48000, small); constexpr int angles = 13; const double far = 3; std::array<Bands, angles> towards {}; Bands all {}, straight {};
    for (int a = 0; a < angles; ++a)
    {
        const double t = a * pi / (angles - 1); std::array<Cpx, numBands> same {}; Bands e {};
        static thread_local std::vector<std::vector<Cpx>> ahead; if (a == 0) ahead.clear();
        for (int plane = 0; plane < 2; ++plane)
        {
            const Vec3 p { plane == 0 ? far * std::sin (t) : 0.0, plane == 1 ? far * std::sin (t) : 0.0, far * std::cos (t) }; auto x = coarse.at (p, nullptr, { 0, 0, -1 }, far / c, false); if (a == 0) ahead.push_back (x);
            for (int k = 1; k <= small / 2; ++k) { const double f = k * 48000.0 / small; const int b = (int) std::lround (std::log2 (f / 62.5)); if (b >= 0 && b < numBands) { e[(size_t) b] += std::norm (x[(size_t) k]); same[(size_t) b] += x[(size_t) k] * std::conj (ahead[(size_t) plane][(size_t) k]); } }
        }
        for (size_t b = 0; b < numBands; ++b)
        {
            if (a == 0) straight[b] = std::max (1e-30, e[b]);
            const double g = std::sqrt (e[b] / straight[b]); towards[(size_t) a][b] = b <= 2 && same[b].real() < 0 ? -g : g;       // the back of an open cabinet pushes when the front pulls
            all[b] += g * g * std::sin (t) * (pi / (angles - 1)) / 2;
        }
    }
    const int cabSize = 2 * (cab.bins() - 1); const Fourier cabFft (cabSize); const auto micH = you ? std::vector<Cpx> ((size_t) cabSize / 2 + 1, 1.0) : micFilter (mic, rate, cabSize);
    auto widen = [&] (std::vector<Cpx> h)          // the same response on this transform's finer grid
    {
        for (size_t k = 0; k < h.size(); ++k) h[k] *= micH[k];
        const auto t = cabFft.toTime (h); std::vector<Cpx> x ((size_t) size, 0.0); const int early = cabSize / 8;
        for (int i = 0; i < cabSize; ++i) x[(size_t) (i < cabSize - early ? i : size - cabSize + i)] = t[(size_t) i];
        fft.run (x, false); x.resize ((size_t) size / 2 + 1); return x;
    };
    auto onAxis = cab.at ({ 0, 0, far }, nullptr, { 0, 0, -1 }, far / c, false); for (auto& v : onAxis) v *= 4 * pi * far;
    auto back = cab.frontStrength(); for (size_t k = 0; k < back.size(); ++k) back[k] *= cab.rearRatio()[k];
    const auto H = widen (onAxis), front = widen (cab.frontStrength()), behind = widen (back);

    // ---- Standing waves. p = c^2 sum psi(source) psi(mic) / (V norm (wn^2 - w^2 + 2 j w damping))
    const double fx = facts.crossover, limit = 3 * fx; const int lowBins = std::min (size / 2, (int) (4 * fx / hz));
    struct Low { std::vector<Cpx> fp, fg, bp, bg; }; std::vector<Low> low (ears.size()); for (auto& l : low) for (auto* v : { &l.fp, &l.fg, &l.bp, &l.bg }) v->assign ((size_t) lowBins + 1, 0.0);
    const double srcBack = std::max (0.01, src.y - cs.depth), wallArea[] = { L[1] * L[2], L[0] * L[2], L[0] * L[1] };
    for (int nx = 0; nx * c / (2 * L[0]) <= limit; ++nx) for (int ny = 0; ny * c / (2 * L[1]) <= limit; ++ny) for (int nz = 0; nz * c / (2 * L[2]) <= limit; ++nz)
    {
        const double k[] = { nx * pi / L[0], ny * pi / L[1], nz * pi / L[2] }, wn = c * std::sqrt (k[0] * k[0] + k[1] * k[1] + k[2] * k[2]), fn = wn / (2 * pi); if (fn > limit) continue;
        const double ex = nx ? 2 : 1, ey = ny ? 2 : 1, ez = nz ? 2 : 1, at = std::max (fn, 31.0); auto loss = [&] (const Bands& b) { return -std::log (1 - between (b, at)); };
        // A wave running along a surface loses half as much to it as one that hits it
        const double damping = c / (16 * V) * (2 * ex * wallArea[0] * loss (facts.walls) + 2 * ey * wallArea[1] * loss (facts.walls) + ez * wallArea[2] * (loss (facts.floor) + loss (facts.ceiling))) + c * airLoss (at) / 8.686;
        const double g = part * c * c * ex * ey * ez / V * std::cos (k[0] * src.x) * std::cos (k[2] * src.z), sf = g * std::cos (k[1] * src.y), sb = g * std::cos (k[1] * srcBack);
        std::array<double, 2> ps {}, gr {};
        for (size_t e = 0; e < ears.size(); ++e) { const auto& q = ears[e]; const double cx = std::cos (k[0] * q.at.x), cy = std::cos (k[1] * q.at.y), cz = std::cos (k[2] * q.at.z); ps[e] = cx * cy * cz; gr[e] = -(q.aim.x * k[0] * std::sin (k[0] * q.at.x) * cy * cz + q.aim.y * k[1] * cx * std::sin (k[1] * q.at.y) * cz + q.aim.z * k[2] * cx * cy * std::sin (k[2] * q.at.z)); }
        for (int i = 1; i <= lowBins; ++i)
        {
            const double w = 2 * pi * hz * i, re = wn * wn - w * w, im = 2 * w * damping, d = 1 / (re * re + im * im), vr = re * d, vi = -im * d;
            for (size_t e = 0; e < ears.size(); ++e) { auto& l = low[e]; auto put = [&] (std::vector<Cpx>& v, double a) { v[(size_t) i] += Cpx (a * vr, a * vi); }; put (l.fp, sf * ps[e]); put (l.fg, sf * gr[e]); put (l.bp, sb * ps[e]); put (l.bg, sb * gr[e]); }
        }
    }

    // ---- Image sources, then noise
    const double mixing = std::clamp (2.5 * (0.020 * V / S + 0.012), 0.040, 0.250), fadeFrom = mixing * 0.6; std::vector<std::vector<float>> out;
    std::array<Bands, 6> beta {}; Bands decay {}, spread {}, airNeper {}; const double hits = c * S / (4 * V);      // reflections per second
    for (size_t b = 0; b < numBands; ++b)
    {
        const double keep = std::log (1 - facts.scatter[b]); for (size_t w = 0; w < 6; ++w) beta[w][b] = 0.5 * (std::log (1 - (w < 4 ? facts.walls[b] : w == 4 ? facts.floor[b] : facts.ceiling[b])) + keep);
        decay[b] = 6 * std::log (10.0) / facts.t60[b]; spread[b] = keep; airNeper[b] = airLoss (bandHz ((int) b)) / 8.686;
    }
    std::vector<float> weight ((size_t) numBands * (size_t) (size / 2 + 1)); for (int k = 0; k <= size / 2; ++k) { const double x = std::clamp (std::log2 (std::max (1.0, k * hz) / 62.5), 0.0, numBands - 1.0); const int b = std::min (numBands - 2, (int) x); const double u = x - b, s = u * u * (3 - 2 * u); weight[(size_t) (b * (size / 2 + 1) + k)] = (float) (1 - s); weight[(size_t) ((b + 1) * (size / 2 + 1) + k)] = (float) s; }
    // Calls f (from the listening point to the image, how far, hits per surface, which axes are mirrored) for all images within reach
    const double reach = c * mixing; auto images = [&] (const Vec3& at, auto&& f)
    {
        const int mx = (int) (reach / (2 * L[0])) + 1, my = (int) (reach / (2 * L[1])) + 1, mz = (int) (reach / (2 * L[2])) + 1;
        for (int ix = -mx; ix <= mx; ++ix) for (int ux = 0; ux < 2; ++ux) for (int iy = -my; iy <= my; ++iy) for (int uy = 0; uy < 2; ++uy) for (int iz = -mz; iz <= mz; ++iz) for (int uz = 0; uz < 2; ++uz)
        {
            const Vec3 image { (1 - 2 * ux) * src.x + 2 * ix * L[0], (1 - 2 * uy) * src.y + 2 * iy * L[1], (1 - 2 * uz) * src.z + 2 * iz * L[2] }, to = image - at; const double r = std::max (0.05, to.length()); if (r > reach) continue;
            const std::array<int, 6> n { std::abs (ix - ux), std::abs (ix), std::abs (iy - uy), std::abs (iy), std::abs (iz - uz), std::abs (iz) }; f (to, r, n, Vec3 { 1.0 - 2 * ux, 1.0 - 2 * uy, 1.0 - 2 * uz });
        }
    };
    auto fadeAt = [&] (double t) { return t < fadeFrom ? 1 : 0.5 + 0.5 * std::cos (pi * (t - fadeFrom) / (mixing - fadeFrom)); };

    // For ears, each image goes through a filter of its own: what the walls and air took, times what the head does from there
    std::array<std::vector<Cpx>, 2> heard;
    if (you)
    {
        std::array<std::vector<double>, 2> usual, exact; for (auto* v : { &usual, &exact }) for (auto& x : *v) x.assign ((size_t) size, 0.0);
        int few = 512; while (few < rate / 100) few *= 2; const Fourier fine (few);
        images (mid, [&] (const Vec3& to, double r, const std::array<int, 6>& n, const Vec3& flip)
        {
            const double t = r / c, gain = fadeAt (t); if (gain < 1e-6) return; int hits6 = 0; for (int q : n) hits6 += q; const bool first = hits6 <= 1;
            Bands lost; for (size_t b = 0; b < numBands; ++b) { lost[b] = -airNeper[b] * r; for (size_t w = 0; w < 6; ++w) lost[b] += n[w] * beta[w][b]; }
            const auto& f = first ? cabFft : fine; const int N = f.size(); std::vector<Cpx> x;
            if (first)          // the cabinet itself, from where the listener is in this mirror image of the room
            {
                const Vec3 centre = to + Vec3 { (middle.x - src.x) * flip.x, 0, 0 }; x = cab.at ({ -centre.x * flip.x, -centre.z * flip.z, -centre.y * flip.y }, nullptr, { 0, 0, -1 }, t, false, side); for (auto& v : x) v *= gain;
            }
            else
            {
                const double angle = std::acos (std::clamp (-to.y * flip.y / r, -1.0, 1.0)) / pi * (angles - 1); const int ai = std::min (angles - 2, (int) angle); const double af = angle - ai;
                for (size_t b = 0; b < numBands; ++b) lost[b] += std::log (std::max (1e-4, std::abs (towards[(size_t) ai][b] * (1 - af) + towards[(size_t) ai + 1][b] * af)));
                x.assign ((size_t) N / 2 + 1, part * gain / (4 * pi * r));
            }
            const Vec3 from { to.dot (toRight), to.z, to.dot (ahead) }; std::vector<double> db (x.size());
            for (size_t e = 0; e < 2; ++e)
            {
                const auto ear = e ? Head::right (from) : Head::left (from); for (size_t k = 0; k < db.size(); ++k) { const double h = (double) k * rate / N; db[k] = ear.db (h) + 8.686 * between (lost, std::max (1.0, h)); }
                auto y = f.minimumPhase (db); const double pos = (t + ear.late) * rate; const int i0 = (int) std::floor (pos); const double frac = pos - i0;
                for (size_t k = 0; k < y.size(); ++k) y[k] *= x[k] * std::polar (1.0, -2 * pi * (double) k * frac / N);
                const auto h = f.toTime (y); auto& d = first ? exact[e] : usual[e]; const int before = N / 8; for (int i = 0; i < N; ++i) if (const int q = i0 + (i < N - before ? i : i - N); q >= 0 && q < size) d[(size_t) q] += h[(size_t) i];
            }
        });
        for (size_t e = 0; e < 2; ++e)
        {
            std::vector<Cpx> pair ((size_t) size); for (size_t i = 0; i < pair.size(); ++i) pair[i] = { usual[e][i], exact[e][i] }; fft.run (pair, false); heard[e].resize ((size_t) size / 2 + 1);
            for (int k = 0; k <= size / 2; ++k) { const Cpx p = pair[(size_t) k], q = std::conj (pair[(size_t) ((size - k) & (size - 1))]); heard[e][(size_t) k] = 0.5 * (p + q) * H[(size_t) k] + Cpx (0, -0.5) * (p - q); }
        }
    }

    std::vector<Cpx> firstTail;
    for (size_t e = 0; e < ears.size(); ++e)
    {
        const auto& ear = ears[e]; std::array<std::vector<double>, numBands> band; for (auto& v : band) v.assign ((size_t) size, 0.0);
        if (! you) images (ear.at, [&] (const Vec3& to, double r, const std::array<int, 6>& n, const Vec3& flip)
        {
            const double angle = std::acos (std::clamp (-to.y * flip.y / r, -1.0, 1.0)) / pi * (angles - 1); const int ai = std::min (angles - 2, (int) angle); const double af = angle - ai;
            const double t = r / c, fade = fadeAt (t), g = fade * (A + B * to.dot (ear.aim) / r) / (4 * pi * r);
            const double pos = t * rate; const int i0 = (int) pos; const double frac = pos - i0; double tap[16]; const double sn = std::sin (pi * frac) / pi;
            for (int q = 0; q < 16; ++q) { const double x = q - 7 - frac; tap[q] = (std::abs (x) < 1e-9 ? 1.0 : (q & 1 ? -1 : 1) * sn / x) * (0.5 + 0.5 * std::cos (pi * x / 8.5)); }
            if (frac < 1e-9) for (int q = 0; q < 16; ++q) tap[q] = q == 7 ? 1 : 0;
            for (size_t b = 0; b < numBands; ++b)
            {
                double lg = -airNeper[b] * r; for (size_t w = 0; w < 6; ++w) lg += n[w] * beta[w][b];
                const double a = g * std::exp (lg) * (towards[(size_t) ai][b] * (1 - af) + towards[(size_t) ai + 1][b] * af); auto* d = band[b].data();
                for (int q = 0; q < 16; ++q) if (const int i = i0 + q - 7; i >= 0 && i < size) d[i] += a * tap[q];
            }
        });
        // The two sides of a stereo amp ring differently
        std::mt19937 rnd ((unsigned) (71 + (int) e + 10 * (side == 0 ? 0 : side + 2))); std::normal_distribution<double> gauss; const int start = (int) ((src - ear.at).length() / c * rate); Bands level {}, step {}, off {}, offStep {};
        for (size_t b = 0; b < numBands; ++b) { const double t0 = start / rate; level[b] = part * c / (4 * pi * V) / rate * all[b] * (A * A + B * B / 3) * std::exp (-decay[b] * t0); step[b] = std::exp (-decay[b] / rate); off[b] = std::exp (spread[b] * hits * t0); offStep[b] = std::exp (spread[b] * hits / rate); }
        for (int i = start; i < length; ++i)
        {
            const double t = i / rate, w = t < fadeFrom ? 1 : t < mixing ? 0.5 + 0.5 * std::cos (pi * (t - fadeFrom) / (mixing - fadeFrom)) : 0, n = gauss (rnd);
            for (size_t b = 0; b < numBands; ++b) { band[b][(size_t) i] += n * std::sqrt (std::max (0.0, level[b] * (1 - off[b] * w * w))); level[b] *= step[b]; off[b] *= offStep[b]; }
        }
        // Put the octaves together, two at a time, and join the low end
        std::vector<Cpx> sum ((size_t) size / 2 + 1, 0.0), pair ((size_t) size);
        for (int b = 0; b < numBands; b += 2)
        {
            for (size_t i = 0; i < (size_t) size; ++i) pair[i] = { band[(size_t) b][i], band[(size_t) b + 1][i] };
            fft.run (pair, false); const float *w0 = &weight[(size_t) (b * (size / 2 + 1))], *w1 = w0 + size / 2 + 1;
            for (int k = 0; k <= size / 2; ++k) { const Cpx p = pair[(size_t) k], q = std::conj (pair[(size_t) ((size - k) & (size - 1))]); sum[(size_t) k] += 0.5 * (p + q) * (double) w0[k] + Cpx (0, -0.5) * (p - q) * (double) w1[k]; }
        }
        if (you)           // the late sound reaches both ears from everywhere: much the same in the lows, unrelated higher up
        {
            if (e == 0) firstTail = sum; else for (int k = 0; k <= size / 2; ++k) { const double same = Head::likeness (k * hz); sum[(size_t) k] = same * firstTail[(size_t) k] + std::sqrt (std::max (0.0, 1 - same * same)) * sum[(size_t) k]; }
        }
        for (int k = 0; k <= size / 2; ++k)
        {
            const Cpx s (0, k * hz / fx), d = s * s + std::sqrt (2.0) * s + 1.0, lp = 1.0 / (d * d); Cpx x = (sum[(size_t) k] * H[(size_t) k] + (you ? heard[e][(size_t) k] : Cpx())) * (s * s * s * s * lp);        // fourth-order Linkwitz-Riley pair
            if (k >= 1 && k <= lowBins) { const Cpx grad = B / Cpx (0, 2 * pi * k * hz / c); const auto& l = low[e]; const size_t i = (size_t) k; const double end = k > lowBins * 0.8 ? 5.0 * (lowBins - k) / lowBins : 1.0; x += lp * end * (front[i] * (A * l.fp[i] + grad * l.fg[i]) + behind[i] * (A * l.bp[i] + grad * l.bg[i])); }
            sum[(size_t) k] = x;
        }
        const auto t = fft.toTime (sum); const int skip = std::max (0, (int) (delay * rate)), n = length - skip, tail = n / 6; std::vector<float> ir ((size_t) std::max (16, n), 0.0f);
        for (int i = 0; i < n; ++i) ir[(size_t) i] = (float) (t[(size_t) (i + skip)] * (i < n - tail ? 1.0 : 0.5 + 0.5 * std::cos (pi * (i - n + tail) / tail)));
        out.push_back (std::move (ir));
    }
    return out;
}

std::vector<std::vector<float>> roomResponse (const RoomSpec& room, const CabinetModel& cab, double rate, double delay) { return respond (room, cab, rate, delay, nullptr, 0); }
std::vector<std::vector<float>> earResponse (const RoomSpec& room, const Listener& you, const CabinetModel& cab, double rate, double delay, int side) { return respond (room, cab, rate, delay, &you, side); }
}
