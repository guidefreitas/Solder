// Impulse response of a rectangular room, from a cabinet to a room microphone. Computed once per setting, then used by convolution.
//
//   Low frequencies  A sum of the room's standing waves, each with its own damping from the surfaces it touches.
//   Early sound      Image sources (Allen and Berkley 1979) with octave-band absorption, air loss, and the cabinet's own directivity.
//   Late sound       Noise whose level per band follows from the room's volume and Eyring's reverberation time, so nothing is matched
//                    by ear: energy density c / (4 pi V) exp(-t 13.8 / T60). Energy that uneven surfaces scatter out of the image
//                    sources moves here.
//   Crossover        Standing waves hand over to image sources at the Schroeder frequency, 2000 sqrt(T60 / V), limited to 60 - 300 Hz.
//   Absorbers        Porous panels: Miki's 1990 model of fibrous material on a hard wall, averaged over angles of incidence.
#pragma once
#include "CabSim.h"

namespace solder
{
constexpr int numBands = 8;
using Bands = std::array<double, numBands>;                // octaves, 63 Hz to 8 kHz
inline double bandHz (int b) { return 62.5 * (1 << b); }

struct Material { const char* name; Bands absorption; };
const std::vector<Material>& floorMaterials();
const std::vector<Material>& wallMaterials();
const std::vector<Material>& ceilingMaterials();

/** Random-incidence absorption of a fibrous panel. flow: resistivity in Pa s / m2. */
Bands panelAbsorption (double thickness, double flow);
/** Loss in dB per metre, ISO 9613-1. */
double airLoss (double hz, double celsius = 20, double humidity = 50);

struct RoomSpec
{
    double width = 4.2, length = 5.5, height = 2.6;        // m
    int floor = 1, walls = 3, ceiling = 0;
    double panels = 0.15, thickness = 0.05; bool traps = false; double diffusers = 0;       // panels and diffusers: share of the walls and ceiling
    double cabX = 0.5, cabY = 0.12;                        // cabinet front, as a share of the room; it stands on the floor and faces along the length
    double micX = 0.62, micY = 0.6, micHeight = 1.4; int mic = 5; bool stereo = false;
    bool swapped = false;                                  // the pair the wrong way round, right mic first: how it was up to version 1.6.1, for projects from then
    bool operator== (const RoomSpec&) const = default;
    double volume() const { return width * length * height; }
    double surface() const { return 2 * (width * length + width * height + length * height); }
};

/** Someone in the room with the amp. x and y: share of the room. turn: 0 faces the amp, above 0 turned to the right, so the amp is on the left; degrees. */
struct Listener { double x = 0.38, y = 0.55, height = 1.6, turn = 30; bool operator== (const Listener&) const = default; };

struct RoomFacts
{
    Bands floor {}, walls {}, ceiling {}, scatter {}, t60 {};   // average absorption of each surface with its treatment, and the reverberation time
    double crossover = 200, criticalDistance = 1, distance = 1, arrival = 0; double t60mid() const { return (t60[3] + t60[4]) / 2; }
};
RoomFacts roomFacts (const RoomSpec&, const CabinetSpec&);

/** One or two channels at the given rate. `delay` seconds are taken off the start; it must not be later than the first arrival. */
std::vector<std::vector<float>> roomResponse (const RoomSpec&, const CabinetModel&, double rate, double delay);

/** What each ear of someone in the room hears, for headphones: left and right. side: only the left (-1) or right (1) speakers, for a stereo amp;
    the two together are the whole cabinet. As above, but every reflection reaches the ears past a head (HeadSim.h), the first ones and the
    direct sound come from the cabinet as it sounds at that very angle and distance, and there's no microphone. */
std::vector<std::vector<float>> earResponse (const RoomSpec&, const Listener&, const CabinetModel&, double rate, double delay, int side = 0);

/** Where the cabinet's front and the microphone end up: x across, y along the room, z up. */
Vec3 cabinetInRoom (const RoomSpec&, const CabinetSpec&);
Vec3 micInRoom (const RoomSpec&);
Vec3 listenerInRoom (const RoomSpec&, const CabinetSpec&, const Listener&);        // the middle of the head, never inside the cabinet
/** Which way they look, along the floor. */
Vec3 listenerFacing (const RoomSpec&, const CabinetSpec&, const Listener&);
}
