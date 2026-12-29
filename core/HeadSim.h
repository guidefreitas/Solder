// What a head does to sound on its way to each ear: levels and arrival times measured around a dummy head (HeadData.inc says whose),
// about 10 degrees apart, with a smooth path between them. Phase is minimum phase plus the arrival time. The measurements are
// compensated for a diffuse field, so they suit headphones tuned to sound natural with ordinary recordings, without further correction.
#pragma once
#include "CabSim.h"

namespace solder
{
class Head
{
public:
    /** Lateness in seconds against the middle of the head, and the level in dB at any frequency. */
    struct Ear { double late = 0; std::vector<double> levels; double db (double hz) const; };
    /** Where a sound comes from, any length: x to the listener's right, y up, z ahead. */
    static Ear left (Vec3 from); static Ear right (Vec3 from) { from.x = -from.x; return left (from); }

    /** How alike the two ears hear sound that comes from everywhere: 1 the same, 0 unrelated, below 0 opposed. */
    static double likeness (double hz);
};
}
