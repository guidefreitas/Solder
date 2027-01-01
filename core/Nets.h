// A circuit in words: every part with what each of its pins is connected to, and nothing about where it is on the drawing. This is
// what a language model reads and writes, because it knows circuits but can't see a grid. Reading one draws its schematic.
//
//   title "Green Fuzz"
//   kind pedal                           amp, pedal or rack
//   notes "What it is and how it works"
//   cab 2                                an amp's cabinet preset
//   part R R4 1=B+ 2=plate value=100k    type, name, pin=net ..., setting=value ...
//
// Types, pins and settings are those of partDef(). Spaces in a pin's name are written as underscores. Net 0 is ground. Parts stand in
// the order of the signal, and the drawing follows it.
#pragma once
#include "Schematic.h"

namespace solder {

std::string toNets (const Schematic&);

/** What a pin is called in this format. */
std::string pinName (const PartDef&, size_t pin);

/** Reads and draws a circuit. problems: everything that is wrong with it, one sentence each, with line numbers. */
bool fromNets (const std::string& text, Schematic& out, std::vector<std::string>& problems);

/** A part list as it is before it's drawn: nets[part][pin] is a net's name, "0" for ground, or empty for a pin that is left open. */
struct NetCircuit { Schematic s; std::vector<std::vector<std::string>> nets; };

/** Places the parts and wires them up: signal from left to right, ground down, supplies up and by name. The result always has exactly the connections asked for. */
Schematic draw (const NetCircuit&);

} // namespace solder
