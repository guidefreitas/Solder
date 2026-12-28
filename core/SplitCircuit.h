// An amp simulated as one circuit, or as two smaller ones: the preamp and the power amp. Two small systems of equations
// are quicker to solve than one big one. The Mark IIC+ takes about a third less time.
//
// The drawing says where it can be cut ("split C66 R85"): at a coupling capacitor or resistor that a low impedance drives,
// and at the resistor that feeds the preamp's supply from the power amp's. The capacitor stays with the power amp. The
// preamp sees the power amp's supply voltage through the resistor, and the power amp sees the current the preamp draws.
// Both run sample by sample, so the sound isn't delayed. Two things are approximated: the supply voltage reaches the preamp
// one sample late, and the power amp doesn't load the preamp's output.
#pragma once
#include "Circuit.h"

namespace solder {

/** Whether this drawing names two places to cut, and cutting there really separates its input from its output. */
bool canSplit (const Schematic&);

/** Used like a Circuit. Net numbers and controls are those of the whole drawing either way. */
class SplitCircuit
{
public:
    /** With split off, or when the drawing can't be split, this is the full simulation. */
    static std::unique_ptr<SplitCircuit> build (const Schematic&, bool split, std::vector<Diagnostic>&);
    bool isSplit() const { return pre != nullptr; }

    void prepare (double sampleRate);
    void warmUp (double seconds = 8.0);

    // Real-time safe from here on.
    double process (double inputVolts) noexcept
    {
        if (pre == nullptr) return main->process (inputVolts);
        pre->setDcCurrent (preSupply, supply * conductance);
        const double x = pre->process (inputVolts);
        const double amps = (supply - keep (preVolts, pre->capacitorVolts (preSense))) * conductance;
        main->setDcCurrent (mainSupply, -amps);
        const double y = main->process (x);
        keep (supply, main->capacitorVolts (mainSense));
        return y;
    }
    bool stereo() const { return main->stereo(); }
    double right() const noexcept { return main->right(); }      // after process(): the second output
    void setControl (int index, double value01) noexcept { const auto& w = where[(size_t) index]; w.circuit->setControl (w.index, value01); }
    void applyControls() noexcept { if (pre) pre->applyControls(); main->applyControls(); }
    const std::vector<ControlInfo>& controls() const { return infos; }

    int numNodes() const { return nodes; }
    void nodeVoltages (double* out) noexcept;
    double probe (int node) const noexcept;
    void tubeReadings (std::vector<TubeReading>& out);
    long failedSamples() const { return main->failedSamples() + (pre ? pre->failedSamples() : 0); }
    double outputFullScale() const { return main->outputFullScale(); }

private:
    SplitCircuit() = default;
    /** A half that has just been reset can read nonsense for a sample: the other one mustn't get it. */
    static double keep (double& last, double now) noexcept { if (now > -1e5 && now < 1e5) last = now; return last; }

    struct Place { Circuit* circuit = nullptr; int index = 0; };
    std::unique_ptr<Circuit> pre, main;           // main: the power amp, or everything
    std::vector<ControlInfo> infos; std::vector<Place> where, nodeAt;
    std::vector<double> preNodes, mainNodes; std::vector<TubeReading> preTubes, mainTubes;
    int nodes = 0, preSupply = -1, mainSupply = -1, preSense = -1, mainSense = -1;
    double conductance = 0, supply = 0, preVolts = 0;
};

} // namespace solder
