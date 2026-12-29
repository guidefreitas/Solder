#include "HeadSim.h"
#include "HeadData.inc"
#include <algorithm>

namespace solder
{
namespace
{
struct Directions
{
    std::array<Vec3, headDirections> at; std::array<double, headDirections> share {}; std::array<int, headDirections> mirror {};       // share: of all directions
    Directions()
    {
        std::array<int, 181> row {}; for (auto& d : headData) ++row[(size_t) (d[1] + 90)]; double all = 0;
        for (size_t i = 0; i < at.size(); ++i) { const auto* d = headData[i]; const double a = d[0] * pi / 180, e = d[1] * pi / 180; at[i] = { -std::sin (a) * std::cos (e), std::sin (e), std::cos (a) * std::cos (e) }; share[i] = std::max (0.004, std::cos (e)) / row[(size_t) (d[1] + 90)]; all += share[i]; }
        for (size_t i = 0; i < at.size(); ++i) { share[i] /= all; for (size_t k = 0; k < at.size(); ++k) if (headData[k][1] == headData[i][1] && headData[k][0] == (360 - headData[i][0]) % 360) mirror[i] = (int) k; }
    }
};
const Directions& directions() { static const Directions d; return d; }
}

double Head::Ear::db (double hz) const
{
    if (hz <= headHz[0]) return levels.front() * std::max (0.0, hz / headHz[0]);
    if (hz >= headHz[headLevels - 1]) return levels.back();
    const auto* above = std::upper_bound (headHz, headHz + headLevels, hz); const size_t i = (size_t) (above - headHz) - 1; const double t = (hz - headHz[i]) / (headHz[i + 1] - headHz[i]); return levels[i] + (levels[i + 1] - levels[i]) * t;
}

Head::Ear Head::left (Vec3 from)
{
    const double len = std::max (1e-9, from.length()); from = { from.x / len, from.y / len, from.z / len }; const auto& all = directions(); constexpr double width = 4 * pi / 180;
    std::array<double, headDirections> near; double most = -1; for (size_t i = 0; i < near.size(); ++i) { near[i] = all.at[i].dot (from); most = std::max (most, near[i]); }
    Ear e; e.levels.assign (headLevels, 0.0); double sum = 0;
    for (size_t i = 0; i < near.size(); ++i)
    {
        const double x = (most - near[i]) / (width * width); if (x > 12) continue;       // cos a is about 1 - a^2 / 2
        const double w = std::exp (-x); sum += w; e.late += w * headData[i][2] * 1e-6; for (int k = 0; k < headLevels; ++k) e.levels[(size_t) k] += w * headData[i][3 + k] * 0.25;
    }
    e.late /= sum; for (auto& v : e.levels) v /= sum; return e;
}

double Head::likeness (double hz)
{
    static const auto curve = [] {
        std::vector<double> v; const auto& all = directions();
        for (int f = 0; f <= 6000; f += 50)
        {
            double both = 0, one = 0; int k = 0; while (k + 1 < headLevels && headHz[k + 1] <= f) ++k;
            for (size_t i = 0; i < all.at.size(); ++i) { const auto *l = headData[i], *r = headData[(size_t) all.mirror[i]]; const double a = std::pow (10, l[3 + k] / 80.0), b = std::pow (10, r[3 + k] / 80.0); both += all.share[i] * a * b * std::cos (2 * pi * f * (l[2] - r[2]) * 1e-6); one += all.share[i] * a * a; }
            v.push_back (both / one);
        }
        return v; }();
    const double x = std::max (0.0, hz) / 50; const size_t i = (size_t) x; return i + 1 < curve.size() ? curve[i] + (curve[i + 1] - curve[i]) * (x - (double) i) : curve.back() * std::max (0.0, 1 - (hz - 6000) / 2000);
}
}
