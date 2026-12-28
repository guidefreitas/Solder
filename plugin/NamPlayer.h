// Plays a .nam file next to the live circuit, at matched volume, so the two can be switched or subtracted.
#pragma once
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <memory>

class NamPlayer
{
public:
    enum Listen { circuit = 0, model = 1, difference = 2 };
    NamPlayer(); ~NamPlayer();

    // Message thread
    juce::Result load (const juce::File&);
    juce::Result loadData (const juce::String& json, const juce::String& name, const juce::File& from);
    void clear();
    void prepare (double rate, int maxBlock);
    bool loaded() const { return info.name.isNotEmpty(); }
    struct Info { juce::String name, gear, architecture, trained; double sampleRate = 0, inputDbu = 0, esr = -1; bool hasInput = false, hasCab = false, sizes = false; juce::File file; } info;
    const juce::String& json() const { return text; }
    void setLite (bool); bool isLite() const { return lite; }
    int lagSamples() const { return lag.load(); }
    double cpu() const { return load_.load(); }
    bool converting() const { return loaded() && rate > 0 && std::abs (rate - info.sampleRate) > 0.5; }      // different sample rate: fine to listen to, but not lined up well enough to subtract

    // Audio thread: in = the amp's input after the trim, 1.0 = fullScaleVolts. Returns false when there's nothing to play.
    bool process (const float* in, float* out, int n, double fullScaleVolts, int delaySamples) noexcept;
    /** Follows both signals to find the gain that matches them. reference = the circuit. */
    void match (const float* reference, const float* modelOut, int n) noexcept;
    float gain (int listen) const noexcept { return listen == difference ? (float) exact.load() : (float) loud.load(); }

    struct Match { int listen = circuit, lag = 0; double loud = 1, exact = 1; };       // what is heard and how it was lined up, for a render that sounds the same from its first note
    Match matched() const { return { listen.load(), lag.load(), loud.load(), exact.load() }; }
    void setMatch (const Match& m) { listen = m.listen; lag = m.lag; loud = m.loud; exact = m.exact; }

    enum Region { ampOnly = 0, pedals = 1, rig = 2 };
    std::atomic<int> region { ampOnly };        // which part of the chain the model stands in for
    std::atomic<int> listen { circuit };
    std::atomic<bool> ready { false };          // a model is loaded and can play
    std::atomic<bool> cabInside { false };      // the model includes a cabinet
    std::atomic<float> liveError { -1 };        // energy of circuit - model, relative to the circuit
private:
    struct Engine; std::unique_ptr<Engine> make (const juce::String&, juce::String& error);
    std::unique_ptr<Engine> eng; juce::SpinLock lock; juce::String text; double rate = 0; int block = 0; bool lite = false;
    std::atomic<double> loud { 1 }, exact { 1 }, load_ { 0 }; double cc = 0, mm = 0; juce::int64 heard = 0;
    // Some models come out a few samples early or late (their training capture wasn't trimmed exactly): find the lag and take it out
    static constexpr int maxLag = 16; std::atomic<int> lag { 0 }; double cm[2 * maxLag + 1] = {}; float hc[256] = {}, hm[256] = {}; int hp = 0; int sinceLag = 0, lastDelay = 0;
    void restart() { cc = mm = 0; for (auto& v : cm) v = 0; heard = 0; sinceLag = 0; }
};
