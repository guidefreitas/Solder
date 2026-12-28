// One particular amp instead of the ideal one on the drawing: every part lands somewhere inside its tolerance, and old
// parts drift, dry out and lose emission. Entirely decided by the unit number, so unit 37 is always the same amp.
#pragma once
#include "Schematic.h"

namespace solder {

struct Change
{
    std::string part;            // part name, or "Wall voltage", which moves all mains windings together
    std::string what;            // "Resistance", "Emission", ...
    std::string drawn, actual;
    double percent = 0;          // change of the main value
    std::string note;            // anything else that changed
};

/** The schematic with this unit's real values filled in (its own unit setting is cleared). only = vary just that part. */
Schematic applyUnit (const Schematic&, std::vector<Change>* changes = nullptr, const std::string& only = {});

/** Plays a short guitar phrase and returns the output, for comparing two versions of an amp. Empty if it can't be built. */
std::vector<float> testPhrase (const Schematic&);

struct Difference { double esr = 0, levelDb = 0; };
Difference compareSound (const std::vector<float>& reference, const std::vector<float>& other);

} // namespace solder
