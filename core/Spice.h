// Exports a schematic as an ngspice netlist using the same device equations as the real-time engine.
#pragma once
#include <string>
#include <map>
#include "Schematic.h"
namespace solder {
struct SpiceOptions
{
    std::string inputSource = "SIN(0 0.1 440)";          // drives the guitar input
    std::string analysis = ".tran 5u 100m 0 5u";
    const std::map<std::string, double>* initialState = nullptr;   // capacitor volts / inductor amps by element name
    const std::map<std::string, double>* controls = nullptr;       // part name -> 0..1, overrides the stored setting
    double mainsPhase = 0;                                         // 0..1
};
std::string exportSpice (const Schematic&, const SpiceOptions&);
}
