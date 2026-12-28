// The load that a cabinet puts on the amp, from the same speaker and box data as its sound.
#pragma once
#include "CabSim.h"
#include "Schematic.h"

namespace solder {

/** The air behind a cone as a spring, stiffness against the suspension's, and with an open back the mass it rests on (0: closed), against the cone's.
    damping, load: friction and mass that the box adds to the speaker's own, as factors. */
struct BoxAir { double stiffness = 0, mass = 0, q = 5, damping = 1, load = 1; };
BoxAir boxAir (const CabinetSpec&);

/** Impedance of one speaker in this box, from the full acoustic model. For checking the load built from the above. */
Cpx impedance (const CabinetSpec&, double hz);

/** Speakers set to follow the Cabinet page get its values. The voice coil's resistance stays as drawn: the cabinet is taken to be wired for the amp's output. */
Schematic applyCabinet (const Schematic&, const CabinetSpec&);

} // namespace solder
