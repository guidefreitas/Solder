// Real-time SPICE-style circuit simulation.
//
// The whole amp is one system: modified nodal analysis, trapezoidal-family integration, Newton-Raphson
// on the exact device equations every (oversampled) sample. What makes it real time is that the linear
// part is solved ahead of time: tubes, diodes and cores only "see" the rest of the circuit through a
// small port-impedance matrix, so each Newton step solves an N x N system with N = number of nonlinear
// ports (18 for a Princeton) instead of the full circuit. Knobs are low-rank updates of that matrix.
#pragma once
#include <memory>
#include <algorithm>
#include <string>
#include <vector>
#include <map>
#include "Schematic.h"
#include "SpringTank.h"
#include "BucketBrigade.h"
#include "TapeLoop.h"
#include "Cone.h"

namespace solder {

struct ControlInfo
{
    std::string partName, label;
    double defaultValue = 0.5;   // 0..1
    double order = 0;
    bool isSwitch = false;
    int steps = 2;               // positions of a rotary switch; 2 is plain on/off
};

struct Diagnostic { bool error = false; std::string part, message; };

struct TubeReading { std::string part; double plateVolts = 0, plateAmps = 0, screenAmps = 0, dissipation = 0, maxDissipation = 0; };

class Circuit
{
public:
    /** Builds from a schematic. Returns nullptr when there are errors (see diagnostics). Not real-time safe. */
    static std::unique_ptr<Circuit> build (const Schematic&, std::vector<Diagnostic>& diagnostics);

    /** Computes the matrices for this rate. Keeps the electrical state (capacitor voltages, inductor currents). */
    void prepare (double sampleRate, double theta = 0.505);

    /** Powers the amp up from cold and lets it settle at a coarse time step. */
    void warmUp (double seconds = 8.0);


    std::map<std::string, double> electricalState() const;   // capacitor volts, inductor amps by element name
    double mainsPhase() const;

    /** Everything that a running circuit remembers, laid out as in the circuit of a whole drawing. For moving a sound that is playing to another simulation of the drawing. */
    struct Snapshot
    {
        struct Element { double volts = 0, amps = 0; };                 // of a capacitor or inductor
        struct Port    { double v[3] = {}, i[3] = {}, st[2] = {}, avg[4] = {}, rail[2] = {}; };
        double mains = 1, heat = 1; std::vector<Element> elements; std::vector<Port> devices; std::vector<double> phases;
        std::vector<const SpringTank*> springs; std::vector<const BucketBrigade*> buckets; std::vector<double> springOut, bucketOut; std::vector<const TapeLoop*> tapes; std::vector<Cone::Memory> cones;
        std::vector<size_t> names;                                      // which element each one is. Another cabinet can have one more or less: an open back is a mass of air as well as a spring
        /** Takes on what another drawing's snapshot holds, element by element. False when the two are too different. No allocation. */
        bool take (const Snapshot&) noexcept;
    };
    Snapshot snapshot() const;                             // an empty one of the right size
    void alignWith (const Circuit& whole);                 // where this circuit's parts are in a snapshot of the whole drawing

    // Real-time safe from here on.
    void save (Snapshot&) const noexcept;                  // fills in the parts that this circuit has. Load it before this circuit runs again
    void load (const Snapshot&) noexcept;
    double process (double inputVolts) noexcept;
    /** The mains voltage, 1 = what the amp is made for (a Variac). The supplies follow at once, the tubes' heaters within seconds. now: as if it had been like that for a while. */
    void setMains (double fraction, bool now = false) noexcept;
    /** The power line's frequency. Every supply drawn at 50 or 60 Hz changes to it, without a jump in its wave. 0: as drawn. */
    void setMainsHz (double hz) noexcept;
    bool stereo() const { return outRight >= 0; }          // two power amps, each with its own speaker
    double right() const noexcept { return lastRight; }    // after process(): the second output
    void setControl (int index, double value01) noexcept;
    /** Of a drawing made ready by plugIn(): what the guitar puts in series with the input. applyControls() then makes it so. */
    void setSourceOhms (double ohms) noexcept { if (guitarSource >= 0 && ohms != guitarOhms) { guitarOhms = ohms; controlsDirty = true; } }
    double inputAmps (double inputVolts) const noexcept;   // after process (inputVolts): what the circuit drew from the guitar
    void applyControls() noexcept;                         // recomputes the reduced matrices if any control moved
    const std::vector<ControlInfo>& controls() const { return controlInfos; }

    // For joining two circuits (SplitCircuit): a DC source driven from outside, and a capacitor's voltage. -1 when there is no such part.
    int dcSource (const std::string& part) const { for (size_t i = 0; i < sources.size(); ++i) if (sources[i].kind == Src::DC && sources[i].part == part) return (int) i; return -1; }
    void setDcCurrent (int source, double amps) noexcept { sources[(size_t) source].amp = amps; }      // the source's voltage over its series resistance
    int capacitor (const std::string& part) const { for (size_t i = 0; i < states.size(); ++i) if (states[i].key == part) return (int) i; return -1; }
    double capacitorVolts (int state) const noexcept { return y[(size_t) (nn + state)]; }

    // For StereoPair: a light cell's conductance, and how much current a remote-cutoff tube's grid steers
    void eraseTapes() noexcept { for (auto& t : tapes) { t.dsp.erase(); for (auto& v : t.out) v = 0; } }
    int lightCell (const std::string& part) const { for (size_t i = 0; i < devices.size(); ++i) if (devices[i].kind == Dev::Opto && devices[i].k[6] > 0 && devices[i].part == part) return (int) i; return -1; }
    void cellState (int cell, double* to) const noexcept { to[0] = devices[(size_t) cell].st[0]; to[1] = devices[(size_t) cell].st[1]; }
    void setCellState (int cell, const double* from) noexcept { devices[(size_t) cell].st[0] = from[0]; devices[(size_t) cell].st[1] = from[1]; }
    int remoteTube (const std::string& part) const { for (size_t i = 0; i < devices.size(); ++i) if (devices[i].kind == Dev::Remote && devices[i].part == part) return (int) i; return -1; }
    double steepness (int tube, double grid, double plate) noexcept { const double v[2] = { grid, plate }; double i[2], d[6]; evalDevice (devices[(size_t) tube], v, i, d, 0); return d[3]; }

    int numNodes() const { return nNodes; }                // including ground (index 0)
    void nodeVoltages (double* out) const noexcept;        // numNodes() values
    double probe (int node) const noexcept;
    const Netlist& netlist() const { return nets; }
    void tubeReadings (std::vector<TubeReading>& out) const;    // averages; call from any thread for display only

    // Statistics
    int numPorts() const { return nn; }
    int numStates() const { return ns; }
    double averageIterations() const { return samples ? (double) iterations / (double) samples : 0; }
    long failedSamples() const { return failures; }
    const std::vector<Cone>& speakers() const { return cones; }      // the ones that strain or warm up
    double outputFullScale() const { return fullScale; }     // the volts that come out as 1.0, with the output probe's level in it
    double outputGain() const { return outGain; }            // that level alone

private:
    Circuit() = default;

    enum class Dev { Triode, Pentode, VacDiode, Diode, BJT, JFET, OpAmp, Core, Opto, VCA, Remote };
    struct Device { Device (Dev kd, int p) : kind (kd), port (p) {} Dev kind; int port = 0; double k[16] = {}; double st[2] = {}; double rail[2] = {}; bool follows = false; std::string part; std::vector<std::string> twins; double avgV = 0, avgI = 0, avgS = 0, avgP = 0, pmax = 0; };
    struct TriodeBatch { int port[4]; double k[40]; };          // four tubes, solved side by side: k[n * 4 + tube]
    struct Port   { int a, b; };
    struct State  { int a, b; bool inductor; double value; std::string key; double phys = 0; };
    struct VarR   { int a, b; int control; int role; double r, mid; int taper; double offR = 1e9; bool invert = false; double threshold = 0.5; int contact = 0, last = 0; };   // contact, last: rotary switch, from 0
    enum class Src { DC, AC, In, Spring, Bucket, Cone, Tape };
    struct Source { int a, b; Src kind; double amp; double freq; int index; std::string part; bool follows = false; double drawnHz = 0; };  // Norton current amp*x injected into a, out of b. drawnHz: the frequency of a supply on the power line, else 0
    struct Cond   { int a, b; double g; };
    struct Gain   { int out, plus, minus; double g; };           // an op-amp without limits: g times its input voltage, as a current into its output resistance
    struct Winding{ int a, b, core; double n, r; };
    struct Spring { int senseA, senseB; double senseR, decay, gain; SpringTank dsp; double out = 0; };
    struct Bucket { int in, control, ref; BucketClock clock; double bias, limit; BucketBrigade dsp; double out = 0; };
    struct Tape { int record, control, ref; double scale, gain; TapeSpec spec; TapeLoop dsp; double out[4] = {}; };     // scale: 1 over the volts that fill the tape

    int node() { return nTotal++; }
    void buildMatrices (double h, double theta);
    void savePhysical();
    void loadPhysical();
    void evalDevice (Device&, const double* v, double* i, double* D, int stride) noexcept;
    bool solve (const double* p) noexcept;
    double varConductance (const VarR&) const;
    void reset() noexcept;
    void followMains (double seconds) noexcept;
    void applyMains() noexcept;
    static void restRails (Device& d, double mains) noexcept { const double m = d.follows ? mains : 1; d.rail[0] = d.k[8] * m; d.rail[1] = d.k[9] * m; moveRails (d); }
    static void moveRails (Device& d) noexcept { d.k[3] = (d.rail[0] + d.rail[1]) / 2; d.k[4] = std::max (0.05, (d.rail[0] - d.rail[1]) / 2 - d.k[10]); }

    Netlist nets;
    std::vector<Device> devices;
    std::vector<TriodeBatch> triodeBatches;
    std::vector<Port> ports;
    std::vector<State> states;
    std::vector<VarR> vars;
    std::vector<Source> sources;
    std::vector<Cond> conds;
    std::vector<Gain> gains;
    std::vector<Winding> windings;
    std::vector<Spring> springs;
    std::vector<Bucket> buckets;
    std::vector<Tape> tapes;
    std::vector<Cone> cones;
    std::vector<ControlInfo> controlInfos;
    std::vector<double> controlValues;
    bool controlsDirty = true, hasOpAmp = false;
    int guitarSource = -1, guitarNode = 0; double guitarOhms = 0, inputOhms = 0; std::vector<double> guitarRow;      // guitarRow: the input's voltage per unit injection
    int outNode = 0, outRight = -1; double fullScale = 20, outGain = 1, lastRight = 0;

    int nNodes = 0, nTotal = 0, nn = 0, ns = 0, nu = 0, nv = 0, no = 0, nRows = 0, nCols = 0, stride = 0, nStride = 0;
    double h = 0, theta = 0.505, sampleRate = 0, supplyRamp = 1;
    double lineHz = 0, mainsWanted = 1, mains = 1, heat = 1; int sinceMains = 0;      // heat: how warm the heaters are, as the fraction of the mains voltage that keeps them there

    using Vec = std::vector<double>;
    Vec Xfull;                       // node voltages per unit injection: nTotal x (n|s|u|v)
    Vec Z0;                          // rows (n|s|o|w|v) x cols (n|s|u|v), column-major
    Vec Z;                           // rows (n|s|o|w) x cols (n|s|u), column-major, padded
    Vec Znn, ZnnCol, zMax;           // nn x nn, row- and column-major; diagonal magnitudes
    Vec alpha, beta, J, Jused, Jv, phase;   // state update coefficients, injections, var-port injections
    Vec v, vPrev, vPrev2, cur, D, A, rhs, y, varG, Kv, snapJ, tmpV, vBase, vStep, vGood, portWeight;
    Vec zAct;                        // Znn with only the active ports' columns
    std::vector<int> perm, active;
    int numActive = -1;
    struct { std::vector<int> states, devices, sources, springs, buckets, tapes, cones; } place;      // in a Snapshot, -1: not there
    long samples = 0, iterations = 0, failures = 0;
    int badStreak = 0;
};

} // namespace solder
