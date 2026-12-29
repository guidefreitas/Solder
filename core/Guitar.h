// What sits between the strings and the first input: the pickup's coil, the volume and tone controls, and the cable.
//
// A pickup isn't a stiff source. Its coil resonates with the capacitance of the cable, and the controls, the cable and whatever it is
// plugged into decide how high that peak is and where. The signal that arrives here has been through all of that once already: your
// own guitar and cable into an audio interface. So the two are solved together, the guitar you have backwards and the guitar you want
// forwards, and what they have in common cancels. The same guitar and cable on both sides leave the signal as it is.
//
// The result is worked out for a 1 megohm input. How the real input differs from that, a Fuzz Face for instance or a tube that
// draws grid current, is solved sample by sample together with the circuit it's plugged into (Runner in Engine.cpp).
#pragma once
#include "Schematic.h"
#include <array>

namespace solder {

struct PickupModel { const char* name; double henries, ohms, farads, loss, pot, toneCap, output; };      // loss: eddy currents, as a resistance across the coil. output: relative to the single coil
const std::vector<PickupModel>& pickupModels();            // the last one is active: only for the guitar you have
struct InputModel { const char* name; double ohms; };
const std::vector<InputModel>& interfaceInputs();
constexpr double cableFarads = 100e-12, pickupLoad = 1e6;  // per metre; and the input that the result is worked out for

struct GuitarSpec
{
    int mine = 0, input = 0; double myCable = 5;           // the guitar that is really being played, its cable in metres, and the interface's input
    int pickup = 0; double cable = 5, volume = 1, tone = 1;       // the one to play instead. pickup 0: the same, then pickupModels(). volume and tone: 0..1
    bool operator== (const GuitarSpec& o) const { return mine == o.mine && input == o.input && myCable == o.myCable && pickup == o.pickup && cable == o.cable && volume == o.volume && tone == o.tone; }
};

/** How loud a frequency gets from the strings to the end of the cable, 1 = untouched. */
double guitarResponse (const GuitarSpec&, double hz);      // the guitar to be played, into 1 megohm
double ownResponse (const GuitarSpec&, double hz);         // the one being played, into the interface

/** The guitar as a circuit, one step at a time. Real-time safe. */
class GuitarNetwork
{
public:
    /** Changes the values and carries on from the same currents and voltages. */
    void set (const GuitarSpec&, double sampleRate) noexcept;
    void reset() noexcept { s = {}; f = {}; known = {}; next = {}; u = du = drawn = 0; }
    /** One step: the voltage at the end of the cable with nothing connected, from what the interface recorded. */
    double open (double recorded) noexcept;
    double ohms() const noexcept { return port; }          // the voltage falls by this much per ampere drawn within the step
    void close (double amps) noexcept;                     // what was drawn: ends the step
    /** Both, into pickupLoad. */
    double process (double recorded) noexcept { const double e = open (recorded), i = e / (pickupLoad + port); close (i); return e - port * i; }
    void takeOver (const GuitarNetwork& o) noexcept;       // the same guitar at another rate
private:
    using Four = std::array<double, 4>;                    // coil current and pickup charge, less what the recording already accounts for; then the volts of the tone capacitor and the cable
    Four slope (double recorded, double amps) const noexcept;
    std::array<Four, 4> a {}, m {}; Four b {}, s {}, f {}, known {}, next {}, out {};
    double h = 0, port = 0, u = 0, du = 0, drawn = 0, share = 0, beta = 0, henries = 1, farads = 1, before = 0, leak = 0, cable = 1;
};

/** The Fuzz Face and Rangemaster drawings have a pickup and a volume control of their own: LP, RP and the pot whose knob is called Guitar. Returns that pot, or -1. */
int drawnGuitar (const Schematic&);
/** For playing through the guitar model: the input can take its source resistance from outside, and a drawn guitar is passed by. Its knob stays, without effect. */
Schematic plugIn (const Schematic&);

} // namespace solder
