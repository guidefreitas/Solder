// Turns makers' response charts into the speaker table in core/CabSim.cpp. Build it with core/CabSim.cpp and core/SpeakerLoad.cpp;
// it prints one table row per speaker.
//
// Charts: read off the images on celestion.com (Dec 2026) at six points an octave, and by hand off figure 1 of Electro-Voice's EVM12L
// data sheet F01U329439. From the maker: resonance, coil resistance, rated power, coil diameter, and for the EVM12L all Thiele-Small
// values. Electro-Voice gives the Black Label the same values as the Classic, whose chart this is.
// Jensen (reissues; data sheets of 2005 and 2006) and Eminence give all Thiele-Small values and a chart, on a baffle at 1 W and 1 m. The B810
// is a 32 ohm speaker made for 8x10 bass cabinets, worked out here as if wound for 8 ohm. Its forerunner, made by CTS, has no published data.
// Worked out: Bl / Mms, so also Qes, from the level around 250 Hz. Estimates: Mms, Qms, Le and cone travel of the Celestions.
#include "../core/CabSim.h"
#include <cstdio>
#include <functional>
using namespace solder;
struct Maker { const char* name; double fs, qms, qes, mms, re, le, watts, travel, radius, coil, depth, wave; std::vector<double> chart; std::vector<CurvePoint> points; double inches = 12, breakup = 700, loss = 2.9; };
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
        { "EV EVM12L Black Label (Zakk Wylde)", 55, 4.37, 0.245, 0.0358, 5.4, 1.27e-3, 300, 4.7, 0.126, 0.03175, 0.070, 760, {}, { {80,96.3},{96,97.5},{169,98.3},{341,99},{460,101},{546,102.1},{602,102.6},{684,102},{765,101.8},{874,102.5},{985,102.7},{1160,100.6},{1307,100.2},{1517,99},{1800,101.8},{2014,101.5},{2694,106.1},{2838,105.7},{3270,108},{3823,102.9},{3910,100.2},{4307,99.8},{4676,98.8},{5150,100.2},{5549,94.7},{6252,87.7},{6888,82.4},{8000,80.5},{10240,80} } },
        { "Celestion A-Type", 75, 7, 0, 0.030, 6.2, 0.65e-3, 50, 2.2, 0.130, 0.0222, 0.062, 700, {84.8,86.5,88.7,90.4,92,92.3,92.8,93.9,95.4,96,96.6,96.7,97.4,97.5,97.9,98.2,98.2,98.1,97.7,97.4,97.1,98.3,99.2,99.5,99.9,99.9,98,97.7,97.4,97.2,97.5,101.8,100.7,101.8,102.9,103.4,102.3,103.4,103.8,101.4,100.1,97,84.4,81.8,77.6,77.9,80.7,80.4,74.7}, {} },
        { "Jensen P12R (alnico)", 80, 13.07, 2.50, 0.0252, 6.05, 0.50e-3, 25, 2.0, 0.125, 0.0127, 0.048, 720, {78.7,81.4,84.8,87.9,92.1,95.1,96.8,97.1,97.7,97.5,97.7,97.8,97.3,96.5,94.7,94.9,93.9,93.2,93,91.4,90.1,91.4,92.8,94.6,94.8,97,96.9,93.3,96,99.9,100.1,103.4,103.7,107.9,109.6,107.1,105.7,105.4,104.3,104.2,101.4,99.2,93.9,93.3,91.6,89.1,88,87,73}, {}, 12, 700, 3.4 },
        { "Jensen C12N", 112, 7.01, 1.05, 0.0252, 6.5, 0.90e-3, 50, 2.2, 0.125, 0.0190, 0.055, 740, {74.3,76.9,79.4,82.1,85.5,89.5,93.1,95.9,98.6,100.4,101.7,102.2,101.9,101.3,99.7,99.9,99,98.1,97.9,96.6,95.4,96.3,97.5,98.5,98.6,100.2,99.6,100.5,102.5,105.2,104.9,101.1,98.5,107.2,110.1,108.8,106.7,104.8,105.6,107.2,104,102.5,97,99.2,96.8,89,86,82,73}, {}, 12, 700, 3.4 },
        { "Jensen C15N", 73, 7.34, 1.24, 0.0406, 6.5, 0.93e-3, 50, 2.4, 0.155, 0.0190, 0.064, 740, {80.8,83.6,86.2,88.9,91.8,94.7,96.4,97.7,98.7,99.1,99.6,99.5,99.3,98.7,96.9,97.4,96.5,95.7,95.4,94.4,93.1,94.3,95.5,97,97.9,98.6,99,100.7,100.3,105.2,104,104.5,107.3,109.9,108.7,106.6,107.4,103.5,98.3,93.4,82.5,85.3,84.5,86.4,91.7,87.4,70,75,75}, {}, 15, 560, 3.4 },
        { "Eminence B810 (10-inch bass)", 52, 13.91, 0.68, 0.0240, 6.875, 0.68e-3, 150, 6.1, 0.1056, 0.0254, 0.050, 760, {77.4,79.4,81.4,83.5,85.4,87.3,88.9,90.2,91.2,91.9,92.4,92.7,93,93,92.9,92.9,93.2,92.3,92.3,92.6,93.8,93.2,90.1,89,90.3,91.1,91.8,92.3,93.6,93.5,93.4,91.8,91.9,91.9,89,94.7,98.7,94.5,93.6,93.4,94.4,93.8,92.1,82.7,74,70.4,73.4,73.9,68.3}, {}, 10, 900 } };
    for (auto& m : all)
    {
        auto chart = m.points; for (size_t i = 0; i < m.chart.size(); ++i) chart.push_back ({ 40 * std::pow (2, (double) i / 6), m.chart[i] });
        // All three Jensen charts dip by the same 3 dB at 400 Hz: that is their test baffle, not the speakers. Their loss is set so that the sound gets duller from the middle of the cone to its edge
        const bool jensen = std::string (m.name).starts_with ("Jensen"); double level = 0; for (double f : { 200.0, 224.0, 252.0, 283.0, 317.0 }) level += curveAt (chart, f) / 5;
        // On axis in half space the pressure at 1 m is density x area x cone acceleration / 2 pi, and well above resonance that is Bl V / (Re Mms)
        const double area = pi * m.radius * m.radius, drive = 2e-5 * std::pow (10, level / 20) * 2 * pi / (airDensity * area) * m.re / 2.83, qes = m.qes > 0 ? m.qes : 2 * pi * m.fs * m.re / (drive * drive * m.mms);
        SpeakerModel best; double least = 1e9; std::vector<double> at; for (int i = 0; i <= 32; ++i) at.push_back (252 * std::pow (2, i / 6.0));
        for (double joint = 3000; joint <= 6000; joint += 250) for (double q : { 1.4, 1.8, 2.2, 2.6 })
        {
            SpeakerModel s { m.name, m.inches, m.fs, m.qms, qes, m.mms, m.re, m.le, m.radius, m.coil, m.depth, m.breakup, m.wave, m.loss, 0.10, joint, q, 0.05, m.travel, m.watts, 1, {} };
            const int size = 4096; const CabinetModel c ({ 0, 1, 1.65, 1.35, 0.6, 0 }, 48000, size, &s); const auto h = c.at ({ 0, 0, 1 }, nullptr, {}, c.arrival ({ 0, 0, 1 }), false);
            auto model = [&] (double f) { double e = 0; int n = 0; for (int k = (int) (f * 0.944 / c.binHz()); k <= (int) (f * 1.059 / c.binHz()) + 1; ++k) { e += std::norm (h[(size_t) k]); ++n; } return 10 * std::log10 (e / n); };
            const double off = level - (model (225) + model (252) + model (283)) / 3; double cost = 0; for (double f : at) { double d = curveAt (chart, f) - model (f) - off; if (jensen && f > 330 && f < 520) d = std::max (d, 0.0); s.voicing.push_back ({ f, d }); if (f < 7000) cost += d * d; }
            if (cost < least) { least = cost; best = s; }
        }
        double most = 0; for (auto& p : best.voicing) if (p.hz < 7000) most = std::max (most, std::abs (p.db));
        std::printf ("        { \"%s\", %g, %g, %.2f, %.2f, %.4f, %g, %.2fe-3, %g, %g, %g, %g, %g, %.2f, 0.10, %g, %g, 0.05, %g, %g, %g, { ", m.name, m.inches, m.fs, m.qms, qes, m.mms, m.re, m.le * 1e3, m.radius, m.coil, m.depth, m.breakup, m.wave, m.loss, best.joint, best.jointQ, m.travel, m.watts, std::string (m.name).starts_with ("EV") ? 0.6 : 1.0);
        for (size_t i = 0; i < best.voicing.size(); ++i) std::printf ("%s{%.0f,%.1f}", i ? "," : "", best.voicing[i].hz, best.voicing[i].db); std::printf (" } },\n");
        std::fprintf (stderr, "%-36s level %.1f Qes %.2f Bl %.1f  largest correction below 7 kHz %.1f dB, rms %.1f\n", m.name, level, qes, std::sqrt (2 * pi * m.fs * m.mms * m.re / qes), most, std::sqrt (least / 29));
    }
}
