// An amp simulated as one circuit, or as two smaller ones: the preamp and the power amp. Two small systems of equations
// are quicker to solve than one big one. The Mark IIC+ takes about a third less time.
//
// The drawing says where it can be cut ("split C66 R85"): at a coupling capacitor or resistor that a low impedance drives,
// and at the resistor that feeds the preamp's supply from the power amp's. The capacitor stays with the power amp. The
// preamp sees the power amp's supply voltage through the resistor, and the power amp sees the current the preamp draws.
// Both run sample by sample, so the sound isn't delayed. Two things are approximated: the supply voltage reaches the preamp
// one sample late, and so does the current the power amp draws from the preamp's output. That current is extrapolated from the
// last two samples when the cut is at a resistor. At a capacitor it could make the two halves oscillate, so there it is left
// out, which is why a capacitor needs a low impedance in front of it.
#pragma once
#include "Circuit.h"

namespace solder {

/** Whether this drawing names two places to cut, and cutting there really separates its input from its output. */
bool canSplit (const Schematic&);

constexpr double inputOhms = 0.1;      // of the source that stands in for the preamp

/** Used like a Circuit. Net numbers and controls are those of the whole drawing either way. */
class SplitCircuit
{
public:
    /** With split off, or when the drawing can't be split, this is the full simulation. */
    static std::unique_ptr<SplitCircuit> build (const Schematic&, bool split, std::vector<Diagnostic>&);
    bool isSplit() const { return pre != nullptr; }
    /** After warmUp(): false when the halves of this amp influence each other too much to run a sample apart. Then use the full simulation. */
    bool isStable() const { return stable; }

    void prepare (double sampleRate);
    void warmUp (double seconds = 8.0);

    // Real-time safe from here on.
    double process (double inputVolts) noexcept
    {
        if (pre == nullptr) return main->process (inputVolts);
        pre->setDcCurrent (preSupply, supply * conductance);
        if (loads) pre->setDcCurrent (preLoad, loadBefore - 2 * load);
        const double x = pre->process (inputVolts);
        const double amps = (supply - keep (preVolts, pre->capacitorVolts (preSense))) * conductance;
        main->setDcCurrent (mainSupply, -amps);
        const double y = main->process (x);
        if (loads) { loadBefore = load; load = drawnFrom (x); }
        keep (supply, main->capacitorVolts (mainSense));
        return y;
    }
    void setMains (double fraction, bool now = false) noexcept { if (pre) pre->setMains (fraction, now); main->setMains (fraction, now); }      // see Circuit
    void setMainsHz (double hz) noexcept { if (pre) pre->setMainsHz (hz); main->setMainsHz (hz); }
    bool stereo() const { return main->stereo(); }
    double right() const noexcept { return main->right(); }      // after process(): the second output
    void setControl (int index, double value01) noexcept { const auto& w = where[(size_t) index]; w.circuit->setControl (w.index, value01); }
    void setSourceOhms (double ohms) noexcept { (pre ? pre : main)->setSourceOhms (ohms); }      // see Circuit
    double inputAmps (double inputVolts) const noexcept { return (pre ? pre : main)->inputAmps (inputVolts); }
    void applyControls() noexcept { if (pre) pre->applyControls(); main->applyControls(); }
    const std::vector<ControlInfo>& controls() const { return infos; }
    // For StereoPair, in a circuit that isn't split: see Circuit
    int dcSource (const std::string& part) const { return main->dcSource (part); }
    void setDcCurrent (int source, double amps) noexcept { main->setDcCurrent (source, amps); }
    int capacitor (const std::string& part) const { return main->capacitor (part); }
    double capacitorVolts (int state) const noexcept { return main->capacitorVolts (state); }
    void eraseTapes() noexcept { main->eraseTapes(); if (pre) pre->eraseTapes(); }
    int lightCell (const std::string& part) const { return main->lightCell (part); }
    void cellState (int cell, double* to) const noexcept { main->cellState (cell, to); }
    void setCellState (int cell, const double* from) noexcept { main->setCellState (cell, from); }
    int remoteTube (const std::string& part) const { return main->remoteTube (part); }
    double steepness (int tube, double grid, double plate) noexcept { return main->steepness (tube, grid, plate); }

    int numNodes() const { return nodes; }
    void nodeVoltages (double* out) noexcept;
    double probe (int node) const noexcept;
    void tubeReadings (std::vector<TubeReading>& out);
    /** Carries on where another simulation of the same drawing is now, whatever its rate and whether either of them is split. */
    void takeOver (SplitCircuit& from) noexcept;
    long failedSamples() const { return main->failedSamples() + (pre ? pre->failedSamples() : 0); }
    double outputFullScale() const { return main->outputFullScale(); }
    double outputGain() const { return main->outputGain(); }

private:
    SplitCircuit() = default;
    /** A half that has just been reset can read nonsense for a sample: the other one mustn't get it. */
    static double keep (double& last, double now) noexcept { if (now > -1e5 && now < 1e5) last = now; return last; }

    double drawnFrom (double x) const noexcept { const double amps = (x - main->capacitorVolts (drawn)) / inputOhms; return amps > -0.1 && amps < 0.1 ? amps : 0; }

    struct Place { Circuit* circuit = nullptr; int index = 0; };
    std::unique_ptr<Circuit> pre, main;           // main: the power amp, or everything
    std::vector<ControlInfo> infos; std::vector<Place> where, nodeAt;
    std::vector<double> preNodes, mainNodes; std::vector<TubeReading> preTubes, mainTubes;
    int nodes = 0, preSupply = -1, mainSupply = -1, preSense = -1, mainSense = -1;
    int above = 0, below = 0, preLoad = -1, drawn = -1; bool loads = false, stable = true; double load = 0, loadBefore = 0;
    Circuit::Snapshot snap; std::vector<double> volts;         // for takeOver()
    double conductance = 0, supply = 0, preVolts = 0;
};

} // namespace solder
