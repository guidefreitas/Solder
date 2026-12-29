// Turns makers' response charts into the speaker table in core/CabSim.cpp. Build it with core/CabSim.cpp and core/SpeakerLoad.cpp;
// it prints one table row per speaker.
//
// Charts: read off the images on celestion.com (Dec 2026) at six points an octave, and by hand off figure 1 of Electro-Voice's EVM12L
// data sheet F01U329439. From the maker: resonance, coil resistance, rated power, coil diameter, and for the EVM12L all Thiele-Small
// values. Electro-Voice gives the Black Label the same values as the Classic, whose chart this is.
// Worked out: Bl / Mms, so also Qes, from the level around 250 Hz. Estimates: Mms, Qms, Le and cone travel of the Celestions.
#include "../core/CabSim.h"
#include <cstdio>
#include <functional>
using namespace solder;
struct Maker { const char* name; double fs, qms, qes, mms, re, le, watts, travel, radius, coil, depth, wave; std::vector<double> chart; std::vector<CurvePoint> points; };
int main()
{
    const std::vector<Maker> all {
        { "Celestion Vintage 30", 75, 7, 0, 0.030, 7.3, 0.65e-3, 60, 2.2, 0.130, 0.0222, 0.064, 730, {85.2,85.9,88,89.8,90.9,91.6,92.2,93,94.5,95,95.6,96.6,97.3,97.3,98.1,98.7,98.9,98.8,97.9,97.8,98.1,99.3,100.1,100.4,100.7,100.7,100.2,100.6,100.8,99.3,98.3,100.5,101,101.2,103.9,105.8,103.3,103,105.2,103.8,102.2,100.7,95.3,87.1,84.2,80.8,78.2,78.5,79}, {} },
        { "Celestion G12M Greenback", 75, 7, 0, 0.026, 6.7, 0.70e-3, 25, 2.0, 0.130, 0.0222, 0.062, 700, {81.9,83.8,86.4,88.8,91,91.8,92.7,94,95.5,96,96.6,97,97.3,96.9,97.3,97.5,97.4,97.1,96.6,96,96,97.5,98.1,98.4,98.8,99.3,99.5,99.9,98,98.1,97.5,96.2,96.3,100.7,103.4,105.4,103.9,101.7,106.4,105.1,104.2,100.7,98.6,92.8,86.9,78.3,79.2,79,79.4}, {} },
        { "Celestion G12M-65 Creamback", 75, 7, 0, 0.029, 6.7, 0.70e-3, 65, 2.2, 0.130, 0.0222, 0.062, 700, {85,86.4,89,91,92.5,92.6,93.2,94.2,95.7,96,96.4,96.7,97.3,97.1,97.4,97.7,97.9,97.6,97.1,96.6,96.4,98,98.7,98.9,99.3,99.5,99.3,98.6,97.7,96.6,94.3,92.2,96.5,100.5,101.8,104.6,104.2,101.7,102.9,103.3,102.6,99.4,97.5,93.8,90.4,79.6,72.9,75.7,76.3}, {} },
        { "Celestion G12H-75 Creamback", 75, 7, 0, 0.030, 6.37, 0.70e-3, 75, 2.2, 0.130, 0.0222, 0.062, 700, {83.8,85.2,87.6,89.3,90.9,91.2,91.8,92.9,94.6,95.4,96,96.6,97.4,97.4,98.1,98.7,98.9,98.6,98.3,97.9,98.1,99.1,100.1,100.2,100.6,100.8,100.7,101.1,100.5,99.5,97,94.5,99.9,102.1,103.5,106.7,106.5,104,104.2,106.2,103.7,102.6,100.3,98.1,93.1,81.2,79.6,79.4,78.5}, {} },
        { "Celestion G12H Anniversary", 85, 7, 0, 0.027, 6.7, 0.70e-3, 30, 2.0, 0.130, 0.0222, 0.062, 700, {84.9,86.5,87.8,89.5,90.9,91.2,91.6,92.6,94.2,94.8,95.8,96.4,97.3,97.4,97.9,98.3,98.8,98.9,98.4,97.7,97.5,98.7,99.7,100.1,100.4,100.1,98.8,99.3,98.9,99.3,98.4,96.6,95.2,100.1,103.7,106.7,107.7,105.3,107.1,106.6,104.1,102.3,100.7,96.6,90.3,82,78,78.1,78.6}, {} },
        { "Celestion G12T-75", 85, 7, 0, 0.030, 6.77, 0.65e-3, 75, 2.2, 0.130, 0.0222, 0.062, 730, {84.5,86.2,87.8,89.8,91.3,91.8,92.2,93.3,94.9,95.4,96,96.7,97.3,97.3,97.7,97.9,98.1,97.9,97.4,96.8,97,98.1,98.7,99,99.2,99.3,99.3,99.9,99,97.5,95.6,97.4,100.3,99.6,103.5,106.9,104.8,103.3,103.5,99,96.2,97.2,94.3,85.9,78.1,79.3,79.4,71.7,71.2}, {} },
        { "Celestion G12-65 Heritage", 85, 7, 0, 0.029, 6.9, 0.70e-3, 65, 2.2, 0.130, 0.0222, 0.062, 700, {83.3,85.1,87.5,89.5,91.3,91.9,92.6,93.8,95.5,96,96.5,96.8,97.4,97.5,97.7,97.9,97.8,97.6,97.3,96.6,96.4,97.6,98.3,98.6,99,99.1,99.2,99.6,98.1,97,94.6,93.1,98.4,97.5,100.9,106.1,104,102.6,104.7,100.8,98.3,94.1,97.5,92.3,81.9,83.4,79.7,78.1,76.2}, {} },
        { "Celestion Blue (alnico)", 75, 7, 0, 0.026, 6.4, 0.65e-3, 15, 1.8, 0.130, 0.0222, 0.062, 700, {83.7,85.5,87.8,89.8,91.6,92.2,93,94.3,96.1,96.6,97.2,97.5,98.1,98.1,98.5,98.8,99.1,98.7,98.3,97.9,97.9,98.9,100.3,100.4,100.8,101,101,102.2,100.2,98.9,97.7,95.5,97.6,102.8,104.5,107.3,107.6,103.3,104.7,105.1,104.5,102.4,100.5,96.6,90.8,80.3,82.6,82.6,78.7}, {} },
        { "Celestion Gold (alnico)", 75, 7, 0, 0.028, 6.4, 0.65e-3, 50, 2.2, 0.130, 0.0222, 0.062, 700, {82.9,85.5,87.5,89.3,91.5,92.3,92.8,94,95.7,96.1,96.8,97.6,98.1,97.9,98.3,98.5,98.6,98.4,97.9,97.4,97,98.6,99.5,99.6,99.8,99.9,100,101.2,100.2,98.4,96.9,94.1,97.8,101.8,103.1,105.9,103.8,101.1,102.4,103.6,103.5,101.1,99.7,94.8,86.4,80.6,79.1,79.6,81.2}, {} },
        { "Celestion Seventy 80", 85, 7, 0, 0.029, 6.1, 0.65e-3, 80, 2.2, 0.130, 0.0222, 0.062, 730, {81.9,83.9,86.7,89,91.2,92.3,93.3,94.7,96.7,97.2,97.7,97.9,98.3,98,98.3,98.5,98.5,98.2,97.8,97.4,97.5,98.3,99.1,99.3,99.8,99.9,99.9,100.5,99,98,96.4,94.3,99.5,102.2,102.1,103.1,107.4,105.4,106.7,105.4,102,99.8,99,97.5,88.9,85.5,87.1,81.8,76.3}, {} },
        // Mms from Vas and fs. Travel: the maker's 3.3 mm plus the 1.4 mm over which a coil that leaves an 8 mm gap loses 18 % of its pull
        { "EV EVM12L Black Label (Zakk Wylde)", 55, 4.37, 0.245, 0.0358, 5.4, 1.27e-3, 300, 4.7, 0.126, 0.03175, 0.070, 760, {}, { {80,96.3},{96,97.5},{169,98.3},{341,99},{460,101},{546,102.1},{602,102.6},{684,102},{765,101.8},{874,102.5},{985,102.7},{1160,100.6},{1307,100.2},{1517,99},{1800,101.8},{2014,101.5},{2694,106.1},{2838,105.7},{3270,108},{3823,102.9},{3910,100.2},{4307,99.8},{4676,98.8},{5150,100.2},{5549,94.7},{6252,87.7},{6888,82.4},{8000,80.5},{10240,80} } } };
    for (auto& m : all)
    {
        auto chart = m.points; for (size_t i = 0; i < m.chart.size(); ++i) chart.push_back ({ 40 * std::pow (2, (double) i / 6), m.chart[i] });
        double level = 0; for (double f : { 200.0, 224.0, 252.0, 283.0, 317.0 }) level += curveAt (chart, f) / 5;
        // On axis in half space the pressure at 1 m is density x area x cone acceleration / 2 pi, and well above resonance that is Bl V / (Re Mms)
        const double area = pi * m.radius * m.radius, drive = 2e-5 * std::pow (10, level / 20) * 2 * pi / (airDensity * area) * m.re / 2.83, qes = m.qes > 0 ? m.qes : 2 * pi * m.fs * m.re / (drive * drive * m.mms);
        SpeakerModel best; double least = 1e9; std::vector<double> at; for (int i = 0; i <= 32; ++i) at.push_back (252 * std::pow (2, i / 6.0));
        for (double joint = 3000; joint <= 6000; joint += 250) for (double q : { 1.4, 1.8, 2.2, 2.6 })
        {
            SpeakerModel s { m.name, 12, m.fs, m.qms, qes, m.mms, m.re, m.le, m.radius, m.coil, m.depth, 700, m.wave, 2.9, 0.10, joint, q, 0.05, m.travel, m.watts, 1, {} };
            const int size = 4096; const CabinetModel c ({ 0, 1, 1.65, 1.35, 0.6, 0 }, 48000, size, &s); const auto h = c.at ({ 0, 0, 1 }, nullptr, {}, c.arrival ({ 0, 0, 1 }), false);
            auto model = [&] (double f) { double e = 0; int n = 0; for (int k = (int) (f * 0.944 / c.binHz()); k <= (int) (f * 1.059 / c.binHz()) + 1; ++k) { e += std::norm (h[(size_t) k]); ++n; } return 10 * std::log10 (e / n); };
            const double off = level - (model (225) + model (252) + model (283)) / 3; double cost = 0; for (double f : at) { double d = curveAt (chart, f) - model (f) - off; s.voicing.push_back ({ f, d }); if (f < 7000) cost += d * d; }
            if (cost < least) { least = cost; best = s; }
        }
        double most = 0; for (auto& p : best.voicing) if (p.hz < 7000) most = std::max (most, std::abs (p.db));
        std::printf ("        { \"%s\", 12, %g, %.2f, %.2f, %.4f, %g, %.2fe-3, %g, %g, %g, 700, %g, 2.90, 0.10, %g, %g, 0.05, %g, %g, %g, { ", m.name, m.fs, m.qms, qes, m.mms, m.re, m.le * 1e3, m.radius, m.coil, m.depth, m.wave, best.joint, best.jointQ, m.travel, m.watts, std::string (m.name).starts_with ("EV") ? 0.6 : 1.0);
        for (size_t i = 0; i < best.voicing.size(); ++i) std::printf ("%s{%.0f,%.1f}", i ? "," : "", best.voicing[i].hz, best.voicing[i].db); std::printf (" } },\n");
        std::fprintf (stderr, "%-36s level %.1f Qes %.2f Bl %.1f  largest correction below 7 kHz %.1f dB, rms %.1f\n", m.name, level, qes, std::sqrt (2 * pi * m.fs * m.mms * m.re / qes), most, std::sqrt (least / 29));
    }
}
