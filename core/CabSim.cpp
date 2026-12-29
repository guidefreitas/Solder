#include "CabSim.h"
#include <algorithm>

namespace solder
{
static const Cpx j (0, 1);

// Resonance and voice coil size come from the makers' data sheets where they give them; the C10R is complete. The other Thiele-Small
// figures are typical for the type, and the cone figures are estimates. A cone in breakup is louder on axis than this simple wave
// model says, so `voicing` makes up the difference to the usual shape of a published far-field curve: level to about 1 kHz, a rise
// between 2 and 4 kHz, a steep fall above 5 kHz. How the sound changes with microphone position comes from the model alone.
const std::vector<SpeakerModel>& speakerModels()
{
    static const std::vector<SpeakerModel> m {
        //  name                     in   fs    Qms  Qes   Mms     Re   Le       radius  coil    depth  breakup speed loss  edge  joint  Q    core  travel watts rough
        { "10\" American ceramic",   10,  96.6, 9.0, 1.76, 0.0176, 6.7, 0.53e-3, 0.1025, 0.0159, 0.050, 900,    760,  2.70, 0.10, 4300,  2.4, 0.06, 1.8, 25, 1, { {250,0},{500,1.2},{800,4.1},{1000,3.7},{1250,3.9},{1600,5.8},{2000,8.5},{2500,10.0},{3150,10.4},{4000,8.0},{5000,8.3},{6300,6.1},{8000,2.1} } },
        { "12\" American ceramic",   12,  95,   8.0, 1.10, 0.0270, 6.4, 0.60e-3, 0.1300, 0.0190, 0.060, 700,    740,  2.90, 0.10, 4000,  2.4, 0.05, 2.0, 50, 1, { {250,0},{500,1.2},{800,4.0},{1000,3.8},{1250,4.2},{1600,6.2},{2000,8.6},{2500,9.5},{3150,8.6},{4000,7.3},{5000,8.7},{6300,5.6},{8000,2.0} } },
        { "12\" British 25 W",       12,  75,   7.0, 0.80, 0.0280, 6.6, 0.70e-3, 0.1300, 0.0222, 0.062, 650,    700,  3.10, 0.08, 3600,  2.2, 0.06, 2.0, 25, 1, { {250,0},{500,1.2},{800,4.1},{1000,4.9},{1250,4.7},{1600,5.6},{2000,6.9},{2500,8.1},{3150,7.5},{4000,7.5},{5000,8.6},{6300,4.2},{8000,-0.3} } },
        { "12\" British 60 W",       12,  75,   7.0, 0.48, 0.0320, 7.3, 0.65e-3, 0.1300, 0.0222, 0.064, 700,    730,  2.80, 0.12, 3900,  2.6, 0.05, 2.2, 60, 1, { {250,0},{500,1.2},{800,3.9},{1000,4.7},{1250,4.9},{1600,7.3},{2000,9.5},{2500,10.2},{3150,7.4},{4000,6.1},{5000,9.0},{6300,4.4},{8000,-0.4} } },
        // Fitted to the makers' charts by tools/fit_speakers.cpp, which says where each figure comes from
        { "Celestion Vintage 30", 12, 75, 7.00, 0.63, 0.0300, 7.3, 0.65e-3, 0.13, 0.0222, 0.064, 700, 730, 2.90, 0.10, 4000, 2.6, 0.05, 2.2, 60, 1, { {252,0.4},{283,1.0},{318,0.2},{356,-0.4},{400,-0.6},{449,0.4},{504,1.4},{566,2.2},{635,2.7},{713,3.1},{800,3.0},{898,3.5},{1008,3.9},{1131,2.6},{1270,2.1},{1426,4.0},{1600,4.9},{1796,5.0},{2016,7.8},{2263,9.4},{2540,6.8},{2851,6.0},{3200,7.4},{3592,5.4},{4032,4.5},{4526,6.0},{5080,4.9},{5702,0.7},{6400,1.2},{7184,0.8},{8064,0.8},{9052,3.5},{10160,6.2} } },
        { "Celestion G12M Greenback", 12, 75, 7.00, 1.07, 0.0260, 6.7, 0.70e-3, 0.13, 0.0222, 0.062, 700, 700, 2.90, 0.10, 4250, 2.6, 0.05, 2, 25, 1, { {252,0.2},{283,0.8},{318,0.5},{356,-0.5},{400,-0.9},{449,0.4},{504,1.4},{566,2.1},{635,2.8},{713,3.8},{800,4.4},{898,4.9},{1008,3.2},{1131,3.5},{1270,3.4},{1426,1.9},{1600,2.4},{1796,6.7},{2016,9.6},{2263,11.4},{2540,9.9},{2851,7.4},{3200,11.4},{3592,9.4},{4032,8.2},{4526,6.5},{5080,8.2},{5702,6.5},{6400,4.2},{7184,-1.3},{8064,2.2},{9052,4.5},{10160,7.2} } },
        { "Celestion G12M-65 Creamback", 12, 75, 7.00, 0.89, 0.0290, 6.7, 0.70e-3, 0.13, 0.0222, 0.062, 700, 700, 2.90, 0.10, 4500, 2.6, 0.05, 2.2, 65, 1, { {252,0.3},{283,0.9},{318,0.6},{356,-0.3},{400,-1.0},{449,0.5},{504,1.5},{566,2.2},{635,2.9},{713,3.6},{800,3.8},{898,3.2},{1008,2.5},{1131,1.7},{1270,-0.1},{1426,-2.4},{1600,2.3},{1796,6.2},{2016,7.8},{2263,10.5},{2540,10.1},{2851,7.5},{3200,8.2},{3592,7.9},{4032,6.5},{4526,3.9},{5080,4.9},{5702,5.2},{6400,5.6},{7184,-1.8},{8064,-5.8},{9052,-0.5},{10160,2.4} } },
        { "Celestion G12H-75 Creamback", 12, 75, 7.00, 0.72, 0.0300, 6.37, 0.70e-3, 0.13, 0.0222, 0.062, 700, 700, 2.90, 0.10, 4750, 2.6, 0.05, 2.2, 75, 1, { {252,0.4},{283,0.8},{318,0.7},{356,-0.1},{400,-0.4},{449,0.5},{504,1.8},{566,2.4},{635,3.1},{713,3.9},{800,4.2},{898,4.8},{1008,4.4},{1131,3.7},{1270,1.8},{1426,-0.9},{1600,4.8},{1796,7.0},{2016,8.7},{2263,11.9},{2540,11.8},{2851,9.2},{3200,9.0},{3592,10.4},{4032,7.2},{4526,5.8},{5080,5.3},{5702,6.7},{6400,5.6},{7184,-2.8},{8064,-1.6},{9052,0.8},{10160,2.3} } },
        { "Celestion G12H Anniversary", 12, 85, 7.00, 0.87, 0.0270, 6.7, 0.70e-3, 0.13, 0.0222, 0.062, 700, 700, 2.90, 0.10, 4500, 2.6, 0.05, 2, 30, 1, { {252,0.3},{283,1.2},{318,0.9},{356,-0.2},{400,-0.8},{449,0.3},{504,1.6},{566,2.5},{635,3.1},{713,3.3},{800,2.4},{898,3.1},{1008,2.9},{1131,3.5},{1270,3.2},{1426,1.2},{1600,0.3},{1796,5.0},{2016,8.9},{2263,11.8},{2540,12.8},{2851,10.2},{3200,11.5},{3592,10.4},{4032,7.2},{4526,5.9},{5080,7.2},{5702,7.2},{6400,4.7},{7184,-0.4},{8064,-1.6},{9052,1.0},{10160,3.9} } },
        { "Celestion G12T-75", 12, 85, 7.00, 0.90, 0.0300, 6.77, 0.65e-3, 0.13, 0.0222, 0.062, 700, 730, 2.90, 0.10, 3750, 2.6, 0.05, 2.2, 75, 1, { {252,0.3},{283,0.9},{318,0.6},{356,-0.4},{400,-0.7},{449,0.3},{504,1.2},{566,1.9},{635,2.4},{713,2.9},{800,3.3},{898,4.0},{1008,3.3},{1131,2.0},{1270,0.6},{1426,2.0},{1600,5.3},{1796,4.4},{2016,8.3},{2263,11.4},{2540,9.0},{2851,6.8},{3200,6.1},{3592,1.5},{4032,0.7},{4526,5.6},{5080,7.0},{5702,2.5},{6400,-2.0},{7184,1.9},{8064,4.6},{9052,-0.7},{10160,0.9} } },
        { "Celestion G12-65 Heritage", 12, 85, 7.00, 0.95, 0.0290, 6.9, 0.70e-3, 0.13, 0.0222, 0.062, 700, 700, 2.90, 0.10, 4000, 2.6, 0.05, 2.2, 65, 1, { {252,0.1},{283,0.8},{318,0.7},{356,-0.4},{400,-1.1},{449,0.0},{504,1.0},{566,1.8},{635,2.5},{713,3.1},{800,3.6},{898,4.1},{1008,2.8},{1131,1.9},{1270,0.0},{1426,-1.8},{1600,3.8},{1796,2.9},{2016,6.4},{2263,11.3},{2540,9.0},{2851,7.2},{3200,8.4},{3592,3.9},{4032,2.1},{4526,0.9},{5080,8.5},{5702,7.3},{6400,0.4},{7184,4.7},{8064,3.7},{9052,4.5},{10160,4.8} } },
        { "Celestion Blue (alnico)", 12, 75, 7.00, 0.80, 0.0260, 6.4, 0.65e-3, 0.13, 0.0222, 0.062, 700, 700, 2.90, 0.10, 4500, 2.6, 0.05, 1.8, 15, 1, { {252,0.4},{283,0.8},{318,0.5},{356,-0.3},{400,-0.8},{449,0.1},{504,1.8},{566,2.4},{635,3.1},{713,3.8},{800,4.2},{898,5.5},{1008,3.8},{1131,2.7},{1270,2.0},{1426,-0.4},{1600,2.1},{1796,7.2},{2016,9.2},{2263,11.9},{2540,12.2},{2851,7.8},{3200,8.7},{3592,8.4},{4032,7.1},{4526,5.6},{5080,6.6},{5702,6.7},{6400,4.8},{7184,-2.4},{8064,2.6},{9052,5.1},{10160,3.6} } },
        { "Celestion Gold (alnico)", 12, 75, 7.00, 0.80, 0.0280, 6.4, 0.65e-3, 0.13, 0.0222, 0.062, 700, 700, 2.90, 0.10, 4500, 2.6, 0.05, 2.2, 50, 1, { {252,0.2},{283,0.8},{318,0.5},{356,-0.4},{400,-1.3},{449,0.2},{504,1.4},{566,2.0},{635,2.4},{713,3.0},{800,3.5},{898,4.9},{1008,4.1},{1131,2.5},{1270,1.6},{1426,-1.4},{1600,2.7},{1796,6.6},{2016,8.2},{2263,10.9},{2540,8.8},{2851,6.0},{3200,6.8},{3592,7.3},{4032,6.5},{4526,4.7},{5080,6.2},{5702,5.3},{6400,0.7},{7184,-1.8},{8064,-0.5},{9052,2.5},{10160,6.4} } },
        { "Celestion Seventy 80", 12, 85, 7.00, 0.93, 0.0290, 6.1, 0.65e-3, 0.13, 0.0222, 0.062, 700, 730, 2.90, 0.10, 4500, 2.6, 0.05, 2.2, 80, 1, { {252,0.2},{283,0.8},{318,0.6},{356,-0.2},{400,-0.5},{449,0.2},{504,1.3},{566,2.0},{635,2.8},{713,3.4},{800,3.8},{898,4.6},{1008,3.3},{1131,2.6},{1270,1.5},{1426,-0.8},{1600,4.8},{1796,7.5},{2016,7.7},{2263,8.5},{2540,12.8},{2851,10.7},{3200,11.4},{3592,9.4},{4032,5.3},{4526,3.7},{5080,5.8},{5702,8.2},{6400,3.5},{7184,3.3},{8064,7.7},{9052,5.1},{10160,1.9} } },
        { "EV EVM12L Black Label (Zakk Wylde)", 12, 55, 4.37, 0.24, 0.0358, 5.4, 1.27e-3, 0.126, 0.03175, 0.07, 700, 760, 2.90, 0.10, 3750, 2.6, 0.05, 4.7, 300, 0.6, { {252,-0.0},{283,0.7},{318,0.9},{356,0.6},{400,1.1},{449,2.0},{504,3.1},{566,4.4},{635,5.0},{713,5.1},{800,5.7},{898,6.4},{1008,6.6},{1131,4.8},{1270,4.7},{1426,3.4},{1600,3.8},{1796,5.5},{2016,5.0},{2263,5.9},{2540,7.6},{2851,6.6},{3200,7.4},{3592,3.6},{4032,0.5},{4526,2.9},{5080,7.7},{5702,4.7},{6400,0.9},{7184,-1.2},{8064,-0.1},{9052,2.0},{10160,4.1} } },
        { "Celestion A-Type", 12, 75, 7.00, 0.83, 0.0300, 6.2, 0.65e-3, 0.13, 0.0222, 0.062, 700, 700, 2.90, 0.10, 3500, 2.6, 0.05, 2.2, 50, 1, { {252,0.2},{283,0.9},{318,0.6},{356,-0.1},{400,-0.8},{449,0.2},{504,1.5},{566,2.2},{635,2.9},{713,3.3},{800,1.8},{898,1.6},{1008,1.5},{1131,1.4},{1270,2.2},{1426,6.1},{1600,5.3},{1796,6.1},{2016,7.1},{2263,7.1},{2540,5.5},{2851,5.7},{3200,5.4},{3592,4.1},{4032,6.2},{4526,7.4},{5080,-1.0},{5702,-0.1},{6400,-1.2},{7184,1.8},{8064,7.0},{9052,9.0},{10160,5.5} } },
        { "Jensen P12R (alnico)", 12, 80, 13.07, 2.50, 0.0252, 6.05, 0.50e-3, 0.125, 0.0127, 0.048, 700, 720, 3.40, 0.10, 4750, 2.6, 0.05, 2, 25, 1, { {252,-0.0},{283,0.2},{318,0.2},{356,0.0},{400,0.0},{449,0.0},{504,0.0},{566,1.6},{635,2.0},{713,4.6},{800,4.8},{898,1.4},{1008,4.2},{1131,8.4},{1270,9.2},{1426,12.3},{1600,13.2},{1796,17.5},{2016,19.7},{2263,17.3},{2540,16.2},{2851,16.1},{3200,14.9},{3592,14.6},{4032,11.4},{4526,9.5},{5080,6.7},{5702,10.5},{6400,13.6},{7184,15.4},{8064,17.9},{9052,19.8},{10160,8.3} } },
        { "Jensen C12N", 12, 112, 7.01, 1.05, 0.0252, 6.5, 0.90e-3, 0.125, 0.019, 0.055, 700, 740, 3.40, 0.10, 4500, 2.6, 0.05, 2.2, 50, 1, { {252,0.1},{283,0.1},{318,0.2},{356,0.0},{400,0.0},{449,0.0},{504,0.0},{566,1.4},{635,1.9},{713,4.1},{800,4.1},{898,5.2},{1008,7.5},{1131,10.5},{1270,10.9},{1426,7.0},{1600,4.9},{1796,13.4},{2016,16.7},{2263,15.3},{2540,13.2},{2851,11.1},{3200,11.3},{3592,12.1},{4032,8.2},{4526,7.1},{5080,4.5},{5702,10.5},{6400,11.9},{7184,7.5},{8064,7.3},{9052,5.8},{10160,-0.7} } },
        { "Jensen C15N", 15, 73, 7.34, 1.24, 0.0406, 6.5, 0.93e-3, 0.155, 0.019, 0.064, 560, 740, 3.40, 0.10, 3250, 2.6, 0.05, 2.4, 50, 1, { {252,0.1},{283,0.2},{318,0.1},{356,0.0},{400,0.0},{449,0.0},{504,0.1},{566,2.2},{635,3.4},{713,4.5},{800,5.3},{898,7.2},{1008,6.9},{1131,11.9},{1270,11.1},{1426,11.2},{1600,14.1},{1796,16.4},{2016,15.1},{2263,12.4},{2540,12.5},{2851,8.0},{3200,3.3},{3592,1.4},{4032,-4.8},{4526,2.6},{5080,6.4},{5702,12.1},{6400,20.6},{7184,19.0},{8064,3.8},{9052,10.3},{10160,12.0} } },
        { "Eminence B810 (10-inch bass)", 10, 52, 13.91, 0.68, 0.0240, 6.875, 0.68e-3, 0.1056, 0.0254, 0.05, 900, 760, 2.90, 0.10, 4000, 2.6, 0.05, 6.1, 150, 1, { {252,0.5},{283,0.3},{318,0.5},{356,0.4},{400,1.0},{449,0.3},{504,-2.5},{566,-3.3},{635,-1.8},{713,-0.5},{800,0.5},{898,1.1},{1008,2.7},{1131,2.8},{1270,3.3},{1426,1.4},{1600,2.0},{1796,1.8},{2016,-0.9},{2263,4.3},{2540,8.0},{2851,3.2},{3200,1.1},{3592,-0.1},{4032,1.1},{4526,3.1},{5080,5.3},{5702,-0.3},{6400,-5.7},{7184,-6.4},{8064,-0.8},{9052,2.3},{10160,-0.8} } } };
    return m;
}

// On-axis responses drawn by hand after the makers' published charts. Real microphones of one type differ by a few dB.
const std::vector<MicModel>& micModels()
{
    static const std::vector<MicModel> m {
        { "Shure SM57", "dynamic cardioid", 0.5, 0.0125, { {20,-24},{40,-13},{60,-8.5},{100,-4},{150,-1.8},{200,-0.6},{400,0},{1000,0},{1500,0.2},{2000,1},{3000,2.8},{4000,4.2},{5000,5.6},{6000,6.4},{7000,5.2},{8000,3.6},{9500,4.4},{11000,2.5},{13000,-2.5},{15000,-9},{20000,-20} } },
        { "Sennheiser MD 421", "dynamic cardioid", 0.5, 0.0150, { {20,-9},{30,-5},{50,-1.5},{80,0},{200,0},{800,0},{1200,0.3},{2000,1.5},{3000,3.2},{4000,4.6},{5000,5},{7000,4.6},{9000,4},{11000,3},{13000,1},{15000,-2},{17000,-5},{20000,-12} } },
        { "Sennheiser e 906", "dynamic supercardioid", 0.63, 0.0125, { {20,-22},{40,-11},{80,-4.5},{120,-2.2},{200,-0.5},{400,0},{1500,0},{2500,1},{3300,3.6},{4200,5},{5200,4},{6500,2.4},{8000,2.6},{10000,1},{12500,-4},{15000,-10},{20000,-20} } },
        { "Royer R-121", "ribbon figure-8", 1.0, 0.0060, { {20,-3},{30,-0.5},{50,0.8},{100,0.6},{200,0},{1000,0},{2000,0.3},{3500,1},{5000,0.8},{7000,-0.8},{10000,-2.2},{13000,-3.2},{15000,-4.5},{17000,-8},{20000,-14} } },
        { "Neumann U 87", "condenser cardioid", 0.5, 0.0130, { {20,-4.5},{30,-2.5},{50,-1},{100,-0.2},{200,0},{1500,0},{2500,-0.3},{4000,0.2},{6000,1.3},{8000,2.4},{10000,2.6},{12500,1.8},{15000,-0.5},{20000,-7} } },
        { "Omni condenser", "flat, for rooms", 0.0, 0.0035, { {20,-0.5},{50,0},{5000,0},{10000,0.6},{16000,0.8},{20000,0} } } };
    return m;
}

const std::vector<CabinetPreset>& cabinetPresets()
{
    static const std::vector<CabinetPreset> p {
        { "1x10 open back combo",  { 0, 1, 0.50, 0.42, 0.24, 0.45 } },
        { "1x12 open back combo",  { 1, 1, 0.56, 0.46, 0.26, 0.45 } },
        { "4x12 closed back",      { 2, 4, 0.76, 0.75, 0.36, 0.0 } },
        { "2x12 open back combo",  { 2, 2, 0.70, 0.52, 0.26, 0.40 } },
        { "2x12 closed back",      { 3, 2, 0.75, 0.52, 0.30, 0.0 } },
        { "1x12 closed back",      { 3, 1, 0.50, 0.46, 0.28, 0.0 } },
        { "3x10 open back combo",  { 0, 3, 0.62, 0.62, 0.27, 0.45 } },
        { "4x10 open back combo",  { 0, 4, 0.62, 0.62, 0.27, 0.45 } },
        { "4x12 closed, Vintage 30",       { 4, 4, 0.76, 0.75, 0.36, 0.0 } },
        { "4x12 closed, G12M Greenback",   { 5, 4, 0.76, 0.75, 0.36, 0.0 } },
        { "4x12 closed, G12T-75",          { 9, 4, 0.76, 0.75, 0.36, 0.0 } },
        { "2x12 open, Celestion Blue",     { 11, 2, 0.70, 0.52, 0.26, 0.40 } },
        { "4x12 closed, EVM12L Black Label", { 14, 4, 0.76, 0.75, 0.36, 0.0 } },
        { "1x12 closed, EVM12L Black Label", { 14, 1, 0.50, 0.46, 0.32, 0.0 } },
        // Usual with: Fender Deluxe 5E3; Fender Blues Junior, now and before; Ampeg SVT (48 inches high, here 1.20 m); Vox AC15; Supro Thunderbolt; Laney Supergroup; Sunn Model T
        { "1x12 open, Jensen P12R",        { 16, 1, 0.51, 0.425, 0.24, 0.45 } },
        { "1x12 open, Celestion A-Type",   { 15, 1, 0.46, 0.41, 0.23, 0.45 } },
        { "1x12 open, Jensen C12N",        { 17, 1, 0.46, 0.41, 0.23, 0.45 } },
        { "8x10 closed, bass",             { 19, 8, 0.66, 1.20, 0.41, 0.0 } },
        { "1x12 open, Celestion Blue",     { 11, 1, 0.60, 0.54, 0.26, 0.40 } },
        { "1x15 open, Jensen C15N",        { 18, 1, 0.61, 0.51, 0.25, 0.45 } },
        { "4x12 closed, G12H Anniversary", { 8, 4, 0.76, 0.75, 0.36, 0.0 } },
        { "4x12 closed, Jensen C12N",      { 17, 4, 0.76, 0.75, 0.36, 0.0 } },
        // Two-Rock's upright 2x12, 21.5 x 29 x 12 inches. How big the port in its back is, is a guess
        { "2x12 ported, Celestion G12-65", { 10, 2, 0.546, 0.737, 0.305, 0.12 } } };
    return p;
}

// ------------------------------------------------------------------------------------------- Cabinet geometry
double CabinetSpec::litres() const
{
    const double in = speakerModels()[(size_t) speaker].inches, magnetAndCone = 0.0022 * std::pow (in / 12, 3);
    return 1000 * std::max (0.004, (width - 2 * wall) * (height - 2 * wall) * (depth - 2 * wall) - count * magnetAndCone);
}
CabinetSpec CabinetSpec::fitted() const
{
    CabinetSpec s = *this; s.speaker = std::clamp (s.speaker, 0, (int) speakerModels().size() - 1); s.count = std::clamp (s.count, 1, maxCount); if (s.count > 4) s.count += s.count % 2; s.open = std::clamp (s.open, 0.0, 1.0);
    const double d = speakerModels()[(size_t) s.speaker].inches * 0.0254 + 0.02, one = d + 2 * wall + 0.01, two = 2 * d + 2 * wall + 0.01;
    s.depth = std::max (s.depth, minDepth); s.width = std::max (s.width, one); s.height = std::max (s.height, one);
    if (s.count >= 3) { s.width = std::max (s.width, two); s.height = std::max (s.height, s.count == 4 ? two : d * 1.87 + 2 * wall + 0.01); }
    if (s.count > 4) s.height = std::max (s.height, s.count / 2 * d + 2 * wall + 0.01);
    else if (s.count == 2 && s.width < two && s.height < two) (s.width >= s.height ? s.width : s.height) = two;
    return s;
}
std::vector<Vec3> CabinetSpec::speakers() const
{
    const double d = speakerModels()[(size_t) speaker].inches * 0.0254 + 0.02, x = std::max (d / 2, (width - 2 * wall) / 4), y = std::max (d / 2, (height - 2 * wall) / 4);
    if (count == 1) return { {} };
    if (count == 2) return width >= height ? std::vector<Vec3> { { -x, 0, 0 }, { x, 0, 0 } } : std::vector<Vec3> { { 0, y, 0 }, { 0, -y, 0 } };
    if (count == 3) { const double up = std::max (d * 0.433, (height - 2 * wall - d) / 2); return { { 0, up, 0 }, { -x, -up, 0 }, { x, -up, 0 } }; }
    if (count == 4) return { { -x, y, 0 }, { x, y, 0 }, { -x, -y, 0 }, { x, -y, 0 } };
    const int rows = count / 2; const double step = std::max (d, (height - 2 * wall) / rows); std::vector<Vec3> all; for (int i = 0; i < rows; ++i) for (double side : { -x, x }) all.push_back ({ side, ((rows - 1) / 2.0 - i) * step, 0 }); return all;
}

// ------------------------------------------------------------------------------------------- Cone and box
static constexpr double grille = 0.02;             // from the grille cloth back to the edge of the cone

CabinetModel::Box::Box (const CabinetSpec& cab) : count (cab.count)
{
    const double iw = cab.width - 2 * CabinetSpec::wall, ih = cab.height - 2 * CabinetSpec::wall;
    len = cab.depth - 2 * CabinetSpec::wall; const double area = cab.litres() * 0.001 / len / count; z0 = airDensity * airSpeed / area;
    hole = cab.open * iw * ih; holeRadius = std::sqrt (hole / pi); neck = CabinetSpec::wall + 0.85 * holeRadius * (1 + std::max (0.0, 1 - 1.25 * std::sqrt (cab.open)));
}

Cpx CabinetModel::Box::load (double f, Cpx& through) const
{
    const double w = 2 * pi * f, kr = w / airSpeed * holeRadius; const Cpx phase = Cpx (w / airSpeed, -(0.12 + 0.45 * std::sqrt (f / 1000))) * len, c = std::cos (phase), sn = std::sin (phase);
    if (hole < 0.002) { through = 0; return -j * z0 * c / sn; }
    const Cpx end = count * (airDensity / hole) * (airSpeed * kr * kr / (2 + kr * kr) + j * w * neck / (1 + kr * kr / 4));
    through = 1.0 / (c + j * end / z0 * sn); return z0 * (end * c + j * z0 * sn) / (z0 * c + j * end * sn);
}

CabinetModel::CabinetModel (const CabinetSpec& s, double sr, int n, const SpeakerModel* instead) : cab (s.fitted()), spk (instead ? *instead : speakerModels()[(size_t) cab.speaker]), rate (sr), size (n)
{
    const size_t N = (size_t) bins(); top = std::min (size / 2, (int) (16000.0 / binHz()));
    motion.assign (N, 0); total.assign (N, 0); strength.assign (N, 0); rear.assign (N, 0); box.assign (N, 0); sideways.assign (N, 0);
    const double count = cab.count; const Box air (cab);
    const double sd = pi * spk.radius * spk.radius, w0 = 2 * pi * spk.fs, cms = 1 / (w0 * w0 * spk.mms), rms = w0 * spk.mms / spk.qms, bl = std::sqrt (w0 * spk.mms * spk.re / spk.qes);
    coneWave();
    std::vector<double> db (N, 0.0); if (! spk.voicing.empty()) for (size_t i = 1; i < N; ++i) db[i] = curveAt (spk.voicing, (double) i * binHz()); const auto voice = Fourier (size).minimumPhase (db);
    for (int k = 1; k <= top; ++k)
    {
        const size_t i = (size_t) k; const double f = k * binHz(), w = 2 * pi * f;
        const Cpx load = air.load (f, box[i]);                                 // acoustic impedance seen by the back of one cone
        const Cpx coil = spk.re + j * w * spk.le / (1.0 + j * w * spk.le / (1.2 * spk.re));        // eddy currents stop the coil's impedance rising for ever
        // Where the outer cone lags or stands still it adds less mass, so the coil moves more easily: the usual rise at 2 to 4 kHz
        Cpx moving; double all = 0; for (auto& q : rings) { moving += q.v[i] * q.area; all += q.area; }
        const Cpx mass = spk.mms * (spk.core + (1 - spk.core) * moving / all);
        const Cpx mech = rms + j * w * mass + 1.0 / (j * w * cms) + sd * sd * load + bl * bl / coil;
        const double r = f / spk.joint; const Cpx joint = 1.0 / (1 - r * r + j * r / spk.jointQ);
        const double fade = f < 14000 ? 1.0 : 0.5 + 0.5 * std::cos (pi * (f - 14000) / 2000);
        motion[i] = j * w * bl / coil / mech * joint * voice[i] * fade;
        for (auto& q : rings) total[i] += q.v[i] * q.area;
        strength[i] = motion[i] * total[i] * count * airDensity;
        rear[i] = -box[i] / (1 + (f / 2500) * (f / 2500));                     // the basket and magnet shade the back of the cone
        const double ka = w / airSpeed * spk.radius; sideways[i] = 1 / (1 + ka * ka / 8);
    }
}

void CabinetModel::coneWave()
{
    const double cap = spk.coil * 1.7, length = std::hypot (spk.radius - spk.coil, spk.depth); const int cones = 9;
    auto add = [&] (double r0, double r1, double z)
    {
        Ring q; q.radius = r0 <= 0 ? r1 * 0.6 : (r0 + r1) / 2; q.z = z; q.area = pi * (r1 * r1 - r0 * r0); q.v.assign ((size_t) bins(), 0);
        const double x = std::max (0.0, (q.radius - spk.coil) / (spk.radius - spk.coil)) * length;
        for (int k = 0; k <= top; ++k)
        {
            const double f = k * binHz(), rigid = std::pow (f / spk.breakup, 4), loose = rigid / (1 + rigid), speed = spk.waveSpeed * std::sqrt (std::max (f, 50.0) / 2000);
            const Cpx g = (Cpx (spk.loss * f / 2000 / length, 2 * pi * f / speed)) * loose;
            q.v[(size_t) k] = (std::exp (-g * x) + spk.surround * std::exp (-g * (2 * length - x))) / (1.0 + spk.surround * std::exp (-2.0 * g * length));
        }
        rings.push_back (std::move (q));
    };
    add (0, cap, -grille - spk.depth * 0.62);                                  // the dust cap bulges forward a little
    for (int i = 0; i < cones; ++i) { const double r0 = cap + (spk.radius - cap) * i / cones, r1 = cap + (spk.radius - cap) * (i + 1) / cones; add (r0, r1, -grille - spk.depth * (1 - ((r0 + r1) / 2 - spk.coil) / (spk.radius - spk.coil))); }
}

double CabinetModel::boxResonance() const
{
    int best = 1; double most = 0; for (int k = 1; k <= top && k * binHz() < 600; ++k) { const double v = std::abs (motion[(size_t) k]) / k; if (v > most) { most = v; best = k; } } return best * binHz();
}

// ------------------------------------------------------------------------------------------- Radiation
namespace
{
struct Ear { double gradient, capsule; Vec3 aim; };
/** Adds weight x exp(-jkr) / (2 pi r) as this microphone hears it from one small source, on every bin. */
void hear (std::vector<Cpx>& sum, int top, double hz, Vec3 toSource, double extra, double weight, double delay, const Ear& m)
{
    const double r = std::max (0.004, toSource.length()), path = r + extra, cosA = toSource.dot (m.aim) / r, sin2 = std::max (0.0, 1 - cosA * cosA);
    const double g = weight / (2 * pi * path), flat = g * (1 - m.gradient + m.gradient * cosA), near = -g * m.gradient * cosA * airSpeed / (2 * pi * hz * path);        // near / k is the imaginary part of the gradient's 1/jkr
    const Cpx turn = std::polar (1.0, -2 * pi * hz * (path / airSpeed - delay)); double pr = 1, pim = 0;
    const double b = std::pow (2 * pi * hz / airSpeed * m.capsule, 2) * sin2 / 8; double wide = 1, q = std::exp (-b); const double q2 = q * q;         // a capsule of some size averages out short waves from the side
    for (int k = 1; k <= top; ++k)
    {
        const double t = pr * turn.real() - pim * turn.imag(); pim = pr * turn.imag() + pim * turn.real(); pr = t;
        wide *= q; q *= q2; const double a = flat * wide, c = near * wide / k;
        sum[(size_t) k] += Cpx (a * pr - c * pim, a * pim + c * pr);
    }
}
/** Points along the outline of a panel, each with the share of the full circle it takes up as seen from `from`. */
template <class F> void outline (const CabinetSpec& c, Vec3 from, int perSide, F&& f)
{
    const double x = c.width / 2, y = c.height / 2; const Vec3 k[] = { { -x, -y, 0 }, { x, -y, 0 }, { x, y, 0 }, { -x, y, 0 } };
    for (int s = 0; s < 4; ++s) for (int i = 0; i < perSide; ++i)
    {
        auto on = [&] (double t) { return Vec3 { k[s].x + (k[(s + 1) % 4].x - k[s].x) * t, k[s].y + (k[(s + 1) % 4].y - k[s].y) * t, 0 }; };
        const Vec3 a = on ((double) i / perSide), b = on ((i + 1.0) / perSide), p = on ((i + 0.5) / perSide); const double ax = a.x - from.x, ay = a.y - from.y, bx = b.x - from.x, by = b.y - from.y;
        f (p, std::abs (std::atan2 (ax * by - ay * bx, ax * bx + ay * by)) / (2 * pi), std::hypot (p.x - from.x, p.y - from.y));
    }
}
}

double CabinetModel::arrival (Vec3 p) const
{
    double r = 1e9; for (auto& s : cab.speakers()) { const double across = std::max (0.0, std::hypot (p.x - s.x, p.y - s.y) - spk.radius); r = std::min (r, std::hypot (across, p.z + grille)); } return r / airSpeed;
}

std::vector<Cpx> CabinetModel::at (Vec3 p, const MicModel* mic, Vec3 aim, double delay, bool fine, int side) const
{
    const size_t N = (size_t) bins(); std::vector<Cpx> out (N, 0), g (N), edge (N, 0); const double hz = binHz(); const Ear ear { mic ? mic->gradient : 0.0, mic ? mic->capsule : 0.0, aim };
    const bool front = p.z > -grille; const auto places = cab.speakers(); const int sides = fine ? 12 : 6;
    std::vector<std::vector<Cpx>> perRing (front ? rings.size() : 0, std::vector<Cpx> (N, 0));
    auto weight = [side] (const Vec3& s) { return side == 0 ? 1.0 : std::abs (s.x) < 0.005 ? 0.5 : (s.x > 0) == (side > 0) ? 1.0 : 0.0; }; double share = 0; for (auto& s : places) share += weight (s) / (double) places.size();
    for (auto& s : places)
    {
        const double part = weight (s); if (part == 0) continue;
        const bool close = fine && std::hypot (p.x - s.x, p.y - s.y, p.z) < 0.35;
        if (front) for (size_t i = 0; i < rings.size(); ++i)
        {
            const auto& q = rings[i]; const int m = close ? std::clamp ((int) (2 * pi * q.radius / 0.014), 8, 56) : i == 0 ? 6 : 12;
            for (int a = 0; a < m; ++a) { const double t = 2 * pi * (a + 0.5 * (double) (i & 1)) / m; hear (perRing[i], top, hz, Vec3 { s.x + q.radius * std::cos (t), s.y + q.radius * std::sin (t), q.z } - p, 0, part * q.area / m, delay, ear); }
        }
        // The edge of the panel sends out a wave that takes half of the sound in front and gives it to the space behind
        outline (cab, s, sides, [&] (Vec3 e, double piece, double r) { if (! front) e.z = -cab.depth; hear (edge, top, hz, e - p, front ? r : r + cab.depth, part * (front ? -0.5 : 0.5) * piece, delay, ear); });
    }
    if (front) for (size_t i = 0; i < rings.size(); ++i) for (int k = 1; k <= top; ++k) out[(size_t) k] += perRing[i][(size_t) k] * rings[i].v[(size_t) k];
    for (int k = 1; k <= top; ++k) out[(size_t) k] = (out[(size_t) k] + edge[(size_t) k] * total[(size_t) k] * sideways[(size_t) k]) * motion[(size_t) k] * airDensity;
    if (cab.open > 0.005)
    {
        std::fill (g.begin(), g.end(), 0.0);
        if (! front) hear (g, top, hz, Vec3 { 0, 0, -cab.depth } - p, 0, share, delay, ear);
        outline (cab, {}, sides, [&] (Vec3 e, double piece, double r) { if (! front) e.z = -cab.depth; hear (g, top, hz, e - p, front ? r + cab.depth : r, share * (front ? 0.5 : -0.5) * piece, delay, ear); });
        for (int k = 1; k <= top; ++k) out[(size_t) k] += g[(size_t) k] * strength[(size_t) k] * rear[(size_t) k];
    }
    return out;
}

std::vector<Cpx> micFilter (const MicModel& m, double rate, int size)
{
    std::vector<double> db ((size_t) size / 2 + 1); for (size_t k = 0; k < db.size(); ++k) db[k] = curveAt (m.response, std::max (1.0, (double) k * rate / size)); return Fourier (size).minimumPhase (db);
}

std::vector<Cpx> CabinetModel::micSignal (const MicPlacement& p, double delay, int side) const
{
    const auto& m = micModels()[(size_t) p.model]; const double a = p.angle * pi / 180;
    auto x = at (p.at, &m, { std::sin (a), 0, -std::cos (a) }, delay, true, side); const auto h = micFilter (m, rate, size); for (size_t k = 0; k < x.size(); ++k) x[k] *= h[k]; return x;
}
}
