// The editable circuit: parts placed on a grid, wires, net labels. Also the .solder file format.
#pragma once
#include <string>
#include <vector>
#include <map>
#include "Models.h"

namespace solder {

enum class PartType { Resistor, Capacitor, Inductor, Pot, Switch, VDC, VAC, Input, Output, Triode, Pentode, Rectifier,
                      Diode, BJT, JFET, OpAmp, OutputTransformer, Transformer, PowerTransformer, Speaker, SpringTank, Optocoupler, Rotary, BucketBrigade, VCA, UltralinearTransformer, Tape, LightCell,
                      Ground, Label, NumTypes };
inline bool isPanelControl (PartType t) { return t == PartType::Pot || t == PartType::Switch || t == PartType::Rotary; }

struct PinDef   { const char* name; int x, y; };
struct ParamDef
{
    enum Kind { Number, Text, Choice, Model } kind;
    const char *key, *label, *unit, *def;
    std::vector<std::string> choices;
    ModelKind modelKind = ModelKind::Triode;
};
struct PartDef
{
    PartType type;
    const char *id, *title, *prefix, *group, *help;
    std::vector<PinDef> pins;
    std::vector<ParamDef> params;
    int x0, y0, x1, y1;        // body bounds in grid units at rotation 0
};

const PartDef& partDef (PartType);
const PartDef* partDefById (const std::string& id);

struct Point { int x = 0, y = 0; bool operator== (const Point& o) const { return x == o.x && y == o.y; } bool operator< (const Point& o) const { return x < o.x || (x == o.x && y < o.y); } };

struct Part
{
    PartType type = PartType::Resistor;
    std::string name;
    int x = 0, y = 0, rot = 0;   // rot: quarter turns clockwise
    bool mirror = false;         // flips left/right before rotating
    std::map<std::string, std::string> params;

    std::string get (const std::string& key) const;     // falls back to the part's default
    Point transform (int px, int py) const;
    Point pin (int index) const;
};

struct Wire { int x1 = 0, y1 = 0, x2 = 0, y2 = 0; };

/** A switch on the panel: plain on/off, one contact of a rotary switch that is on from position `from` of `steps`, or a whole Rotary part. */
struct SwitchSetting
{
    int steps = 2; double threshold = 0.5, value = 0;   // value: the saved setting, 0..1
    unsigned at = 0;             // of a rotary switch: bit k for every position, from 0, in which this contact is closed. 0: from the threshold up
    bool closed (double x) const;      // at this setting of the knob
    explicit SwitchSetting (const Part&);
};

struct Netlist
{
    // pinNet[part][pin] = net index; net 0 is ground
    std::vector<std::vector<int>> pinNet;
    std::vector<std::string> netNames;
    std::vector<int> wireNet;
    std::map<Point, int> pointNet;
    std::vector<Point> junctions;
};

/** Which physical amp this is: 0/0 is the drawing itself. See Variation.h. */
struct Unit
{
    int number = 1; double tolerance = 0, wear = 0;      // tolerance 5 = as printed on the parts, wear 10 = very old
    bool on = true;
    bool set() const { return tolerance > 0 || wear > 0; }
    bool active() const { return on && set(); }
};

struct Schematic
{
    std::string title = "Untitled amp", notes;
    int cab = -1;                // suggested built-in cabinet, -1 = none
    bool pedal = false;          // a stompbox: goes in front of the amp
    bool rack = false;           // studio gear: goes in the effects rack, after the cabinet. Two of them play side by side, one per channel
    std::string control, controlFet, controlFeed;      // of a compressor: the capacitor that holds the control voltage, the FET it steers, and the resistor that feeds that. For the meter and for linking left and right
    Unit unit;
    bool guitar = false;         // simulation only, never saved: see plugIn() in Guitar.h
    std::string splitSignal, splitSupply;       // parts where the simulation may be cut in two, see SplitCircuit.h. Empty: nowhere
    std::vector<Part> parts;
    std::vector<Wire> wires;

    Netlist extractNets() const;
    std::string uniqueName (PartType) const;
    Part makePart (PartType, int x, int y) const;

    std::string toText() const;
    static bool fromText (const std::string&, Schematic& out, std::string& err);

    int findPart (const std::string& name) const;
    bool stereo() const;         // has an output for the right speaker
};

} // namespace solder
