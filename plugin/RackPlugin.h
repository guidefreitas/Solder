// Somebody else's VST3 effect as a unit of the effects rack: finding it, loading it, playing it, its window, and keeping its settings.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <vector>

class RackPlugin : private juce::AudioProcessorListener
{
public:
    // --- What is installed -----------------------------------------------------------------------------------
    static juce::FileSearchPath& folders();                     // the usual ones for VST3 on this system. Tests point this somewhere else
    /** Every VST3 in those folders, and the ones that were picked by hand. Only looks at file names, so nothing is started. */
    static std::vector<juce::File> installed();
    /** A file outside of the usual folders that the person chose: from now on projects may load it too. */
    static void trust (const juce::File&);
    /** The effects in a file: nearly always one. Starts it, unless it comes with a description. Message thread. */
    static juce::Result effectsIn (const juce::File&, std::vector<juce::PluginDescription>&);

    // --- One plugin ------------------------------------------------------------------------------------------
    RackPlugin();
    ~RackPlugin() override;

    enum State { empty, ready, missing, heldBack, failed, waiting };      // missing: not on this computer. heldBack: Solder crashed the last time this was loaded. waiting: for the message thread
    State state() const noexcept { return now.load(); }
    bool loaded() const noexcept { return now.load() != empty; }
    juce::String name() const { return about.name; } juce::String maker() const { return about.manufacturerName; }
    juce::String problem() const;                               // for a person to read, empty when it plays
    bool isMono() const noexcept { return mono; }

    /** Message thread. If it fails, what was here before stays. */
    juce::Result load (const juce::PluginDescription&);
    void clear();
    juce::Result tryAgain();                                    // after any of the problems above

    /** What a project or a rig keeps. Without the folder it's in, which may be another one elsewhere. */
    struct Saved { juce::String about, settings; bool operator== (const Saved& o) const { return about == o.about && settings == o.settings; } };
    Saved saved();
    /** Any thread. Away from the message thread it may take a moment longer than this call. */
    void restore (const Saved&);
    juce::String identity() const { return loaded() ? about.createIdentifierString() + " " + juce::String (touched.load()) : juce::String(); }      // changes when somebody changes the plugin's settings

    /** As AudioProcessor::prepareToPlay. Any thread, see restore(). */
    void prepare (double rate, int block, bool offline);
    /** How late the sound comes out, switched in or not, so that switching doesn't move anything. */
    int latency() const noexcept { return now.load() == ready ? lag.load() : 0; }
    double tail() const noexcept { return now.load() == ready ? ring.load() : 0.0; }
    static constexpr int longestLag = 1 << 16;

    /** Where the song is, for plugins that follow it. */
    struct Clock { juce::AudioPlayHead::PositionInfo at; double rate = 48000; };
    /** In place. on: in the chain, or past it. mix: 0 to 1. offset: how far into the block that the clock was read for. */
    void process (float* left, float* right, int n, bool on, float mix, const Clock&, int offset, bool offline) noexcept;
    bool sounding() const noexcept { return now.load() == ready && wet.load (std::memory_order_relaxed) > 0; }

    /** Message thread, many times a second. True when somebody has changed the plugin's settings since the last time. */
    bool follow();
    void showWindow (bool); bool windowOpen() const noexcept { return window != nullptr; }
    juce::AudioPluginInstance* instance() const noexcept { return plugin.get(); }

private:
    void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails& d) override { if (d.programChanged || d.nonParameterStateChanged) touch(); }
    void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int) override { touch(); }
    void touch() noexcept { if (juce::Time::getMillisecondCounter() - loadedAt.load() > 1000) ++touched; }        // what a plugin does to itself while it starts isn't a change

    struct PlayHead : juce::AudioPlayHead { juce::Optional<PositionInfo> getPosition() const override { return at; } PositionInfo at; };
    struct Window;
    juce::Result start (juce::PluginDescription, const juce::String& settings);
    void restoreNow (const Saved&); void prepareNow(); void setUp (juce::AudioPluginInstance&); void quieten(); void drop(); void remember();
    void onMessageThread (std::function<void (RackPlugin&)>);

    juce::VST3PluginFormat format; juce::PluginDescription about; juce::String settings, trouble; std::atomic<State> now { empty };
    std::unique_ptr<juce::AudioPluginInstance> plugin; std::unique_ptr<Window> window; juce::Point<int> windowAt; bool placed = false;
    juce::SpinLock lock;                                        // around the plugin, its buffer and the delay line. The audio thread only ever tries it, except in a render
    juce::CriticalSection waitingLock; Saved pending; double wantRate = 0; int wantBlock = 0; bool wantOffline = false;
    juce::AudioBuffer<float> io; PlayHead head; juce::MidiBuffer midi; std::array<std::vector<float>, 2> past; int pos = 0, ins = 2, outs = 2; bool mono = false; double rate = 48000; float blend = 1;
    std::atomic<int> lag { 0 }; std::atomic<double> ring { 0 }; std::atomic<float> wet { 0 }; std::atomic<bool> leaving { false }; std::atomic<juce::uint32> played { 0 }, loadedAt { 0 };
    std::atomic<int> touched { 0 }; int seen = 0; juce::uint32 seenAt = 0; bool stale = false, starting = false;
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);
    JUCE_DECLARE_NON_COPYABLE (RackPlugin)
};
