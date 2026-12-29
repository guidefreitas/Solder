// Acoustic model of a guitar cabinet and the microphones in front of it: speaker terminal volts in, microphone signal out.
//
//   Cone motion      Thiele-Small circuit: voice coil, moving mass, suspension, and the air in the box.
//   Box              A lossy duct as deep as the cabinet, ended by the back panel. An open back is an air mass: it
//                    resonates with the box, and below that its opposite-phase output cancels the front (a dipole).
//   Cone breakup     Motion travels from the voice coil outwards as a damped wave, partly reflected at the surround.
//                    At low frequencies this becomes a rigid piston; higher up, only the middle keeps up with the coil.
//   Radiation        Rayleigh integral over the cone surface, so near-field and off-axis effects come from path lengths.
//   Baffle edges     Edge waves from the outline of the front panel: half space close by or high up, full space far away or low down.
//   Microphone       Pressure plus pressure-gradient pickup of each small source, (1-B) + B cos(a) (1 + 1/jkr), which gives
//                    the proximity effect, followed by the microphone's own on-axis response.
//
// Metres, seconds, Hz. Origin: middle of the front panel, x to the right as you face the cabinet, y up, z out towards the listener.
#pragma once
#include "Fourier.h"
#include <array>
#include <string>

namespace solder
{
constexpr double airSpeed = 343.2, airDensity = 1.204;     // 20 C
struct Vec3 { double x = 0, y = 0, z = 0; Vec3 operator+ (const Vec3& o) const { return { x + o.x, y + o.y, z + o.z }; } Vec3 operator- (const Vec3& o) const { return { x - o.x, y - o.y, z - o.z }; } double dot (const Vec3& o) const { return x * o.x + y * o.y + z * o.z; } double length() const { return std::sqrt (dot (*this)); } };

struct SpeakerModel
{
    const char* name; double inches;
    double fs, qms, qes, mms, re, le;                      // Thiele-Small: Hz, -, -, kg, ohm, H (8 ohm version)
    double radius, coil, depth;                            // effective radius, voice coil radius, cone depth, m
    double breakup, waveSpeed, loss, surround;             // where the cone stops moving as one; wave speed and loss (nepers to the edge) at 2 kHz; reflection at the edge
    double joint, jointQ;                                  // mass of the coil against the give of the cone neck: the top-end roll-off
    double core;                                           // share of the moving mass that always follows the coil
    double travel, watts;                                  // cone travel before it strains, mm one way (estimated); rated power
    double rough;                                          // how easily it breaks up under the same push, against a Vintage 30 (estimated)
    std::vector<CurvePoint> voicing;                       // what the above leaves out, against the usual shape of the maker's far-field curve
};
const std::vector<SpeakerModel>& speakerModels();

struct MicModel
{
    const char* name; const char* kind;
    double gradient;                                       // B: 0 omni, 0.5 cardioid, 0.63 supercardioid, 1 figure-8
    double capsule;                                        // radius, m
    std::vector<CurvePoint> response;                      // on axis, away from the source
};
const std::vector<MicModel>& micModels();

struct CabinetSpec
{
    int speaker = 1, count = 1; double width = 0.5, height = 0.45, depth = 0.26, open = 0.4;       // outside, m; open: part of the back that's missing, 0..1
    static constexpr double wall = 0.018, minDepth = 0.18; static constexpr int maxCount = 8;        // above four they stand in pairs: 6 or 8
    double litres() const;                                 // air inside
    /** The same cabinet made big enough for its speakers. */
    CabinetSpec fitted() const;
    std::vector<Vec3> speakers() const;                    // centres, on the front panel
    bool operator== (const CabinetSpec&) const = default;
};
struct CabinetPreset { const char* name; CabinetSpec spec; };
const std::vector<CabinetPreset>& cabinetPresets();        // the first three match the cabinet numbers in amp files

struct MicPlacement { int model = 0; Vec3 at { 0, 0, 0.03 }; double angle = 0; };     // angle: degrees turned sideways, 0 = square to the cabinet. at.z: distance from the grille cloth

class CabinetModel
{
public:
    /** The air behind one cone: its share of the box, as a duct closed by the back panel or its opening. */
    struct Box { explicit Box (const CabinetSpec&); Cpx load (double hz, Cpx& through) const; double count, len, z0, hole, holeRadius, neck; };        // load: acoustic impedance. through: what reaches the opening

    /** Bins are k * rate / size, k = 0 .. size / 2. */
    CabinetModel (const CabinetSpec&, double rate, int size, const SpeakerModel* instead = nullptr);        // instead: a speaker that isn't in the list

    /** Sound at a point per terminal volt (arbitrary but fixed scale), with `delay` seconds taken off. mic == nullptr: a perfect omni. fine: a dense grid on the cone, for close positions. side: -1 only the speakers left of the middle, 1 only those right of it, 0 all; one in the middle counts half for each. */
    std::vector<Cpx> at (Vec3 point, const MicModel* mic, Vec3 aim, double delay, bool fine, int side = 0) const;
    std::vector<Cpx> micSignal (const MicPlacement&, double delay, int side = 0) const;       // includes the microphone's response
    /** Seconds until the first sound reaches a point in front. */
    double arrival (Vec3 point) const;

    // For the room, which treats the cabinet as one source
    const std::vector<Cpx>& frontStrength() const { return strength; }          // volume acceleration of all cones: pressure x 4 pi r of a small source
    const std::vector<Cpx>& rearRatio() const { return rear; }                  // the back's output relative to that, with its sign
    const CabinetSpec& spec() const { return cab; }
    double binHz() const { return rate / size; }
    int bins() const { return size / 2 + 1; }

    double boxResonance() const;                           // Hz, where the cone moves most easily
    const std::vector<Cpx>& coneMotion() const { return motion; }               // acceleration at the voice coil per volt

private:
    void coneWave();
    CabinetSpec cab; SpeakerModel spk; double rate; int size; int top;          // top: last bin worth computing
    struct Ring { double radius, z, area; std::vector<Cpx> v; }; std::vector<Ring> rings; std::vector<double> sideways;
    std::vector<Cpx> motion, total, strength, rear, box;
};
/** The microphone's own response as a minimum-phase filter. */
std::vector<Cpx> micFilter (const MicModel&, double rate, int size);
}
