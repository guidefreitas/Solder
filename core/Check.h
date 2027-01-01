// Plays a circuit without anybody listening and says what is wrong with it: for circuits that nobody has tried yet, such as the
// ones a language model writes. It measures voltages, hum, gain, distortion, frequency response, loudness, what every knob does
// and how much of the processor it takes.
#pragma once
#include <atomic>
#include <functional>
#include "Schematic.h"

namespace solder {

struct CircuitCheck
{
    std::vector<std::string> problems;      // it doesn't work until these are solved
    std::vector<std::string> remarks;       // worth a look, and sometimes intended
    std::string report;                     // every measurement, in words
    std::vector<std::string> facts;         // the few that a player wants to know
    bool played = false;                    // it could be simulated at all
    double level = 0;                       // dB for an amp's output probe that makes it as loud as the factory amps
    double load = 0;                        // share of one processor core at 96 kHz (48 kHz for studio gear), measured here
    bool works() const { return played && problems.empty(); }
};

/** Takes about as long as the circuit needs for 15 s of sound. stop: gives up early when it becomes true. */
CircuitCheck check (const Schematic&, const std::atomic<bool>* stop = nullptr);

constexpr int pedalControls = 8, rackControls = 8, ampControls = 16;      // what fits on the panel

} // namespace solder
