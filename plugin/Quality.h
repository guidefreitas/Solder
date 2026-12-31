// How finely the amp and pedals are simulated, and what decides it: the project's own settings, the quality mode chosen on
// this computer, and in Auto how close the slowest audio blocks come to their deadline.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <vector>

/** How one circuit is simulated. */
struct SimQuality
{
    int oversampling = 0;       // the project's setting: about 96 kHz, 2x, 4x, 8x. hostRate: none
    static constexpr int hostRate = 4;       // for the effects rack: its circuits hardly distort, and there are two of each
    bool split = false;         // preamp and power amp apart, on amps that allow it
    int halvings = 0;           // how often the rate that oversampling gives is halved
    bool guitar = false;        // ready for the guitar model, see core/Guitar.h
    bool operator== (const SimQuality& o) const { return oversampling == o.oversampling && split == o.split && halvings == o.halvings && guitar == o.guitar; }
};

/** The mode belongs to the computer, not to the project. All Solder windows and plugins on it share one. */
class QualityMode
{
public:
    enum Mode { automatic = 0, eco, normal, best, numModes };
    static juce::StringArray names() { return { "Auto", "Eco", "Normal", "Best" }; }
    QualityMode() { read(); }
    int get() const noexcept { return mode.load (std::memory_order_relaxed); }
    void set (int);
    void refresh();                                      // looks whether another program has changed it. Message thread, any number of times a second
    static juce::File& file();                           // tests point this somewhere else
private:
    void read();
    std::atomic<int> mode { automatic }; juce::Time seen; juce::uint32 looked = 0;
};

/** Times audio blocks against their deadline. The audio thread writes, the message thread takes. */
class LoadMeter
{
public:
    void begin() noexcept { wall = juce::Time::getHighResolutionTicks(); cpu = threadSeconds(); }
    /** switching: two versions of a circuit were playing, so this block says nothing about either. */
    void end (int samples, double rate, bool switching) noexcept;
    void reset() noexcept { taken(); samplesSoFar = 0; wallSoFar = cpuSoFar = 0; }
    struct Reading { float slowest = 0; int high = 0, late = 0, interrupted = 0, blocks = 0; };   // slowest: 1 = the deadline. high: above the limit where Auto acts. interrupted: late, but mostly not by Solder's own work
    Reading taken() noexcept { return { slowest.exchange (0), high.exchange (0), late.exchange (0), interrupted.exchange (0), blocks.exchange (0) }; }
    void add (double wallLoad, double cpuLoad, bool switching) noexcept;
    static constexpr float limit = 0.75f;
private:
    static double threadSeconds() noexcept;              // processor time of this thread, or negative where that can't be read
    std::atomic<float> slowest { 0 }; std::atomic<int> high { 0 }, late { 0 }, interrupted { 0 }, blocks { 0 };
    juce::int64 wall = 0; double cpu = 0, wallSoFar = 0, cpuSoFar = 0; int samplesSoFar = 0; bool switchingSoFar = false;
};

/** Decides in Auto how far to step down. Level 0 is the project's own settings; each step has a cost relative to the one below it. */
class AutoQuality
{
public:
    /** Call regularly. costs[i]: how much more level i takes than level i + 1, so there are costs.size() + 1 levels. playing: there is a signal. busy: a change is still under way. */
    int update (double seconds, const LoadMeter::Reading&, bool playing, bool busy, const std::vector<float>& costs);
    void restart() { level = 0; pressure = quiet = settle = 0; peak = 0; wait = firstWait; sinceUp = 1e9; }
    int current() const { return level; }
    static constexpr double firstWait = 30, longestWait = 600; static constexpr float room = 0.6f;
private:
    int level = 0; double pressure = 0, quiet = 0, settle = 0, wait = firstWait, sinceUp = 1e9; float peak = 0;
};

/** Why the sound dropped out, and what to do about it. */
struct DropoutCause
{
    bool lowPower = false, interrupted = false, reducible = false; int mode = QualityMode::automatic, buffer = 0; double rate = 0; bool ownBuffer = false;      // ownBuffer: the buffer is set in this app and not in a host
    juce::String text() const;
};

bool inLowPowerMode();         // macOS only, false elsewhere
