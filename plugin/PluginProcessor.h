#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "CircuitSlot.h"
#include "Stages.h"
#include "AiWriter.h"
#include "Cabinet.h"
#include "NamPlayer.h"
#include "AutoLevel.h"
#include "GuitarStage.h"
#include "Equalizer.h"
#include "Rigs.h"
#include "Delay.h"
#include "Reverb.h"
#include "RackPlugin.h"
#include "Tuner.h"
#include "../core/AmpFeedback.h"

class SolderProcessor : public juce::AudioProcessor, public juce::ChangeBroadcaster, private juce::Timer
{
public:
    static constexpr float inputVolts = 2.0f;      // amp input volts for a full-scale input at 0 dB trim
    static constexpr float autoVolts = 0.5f;       // where the automatic input level puts the loudest peaks

    SolderProcessor();
    ~SolderProcessor() override { stopTimer(); threads.stop(); }

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void audioWorkgroupContextChanged (const juce::AudioWorkgroup& g) override { threads.setWorkgroup (g); }
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Solder"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return juce::jmax (5.0, effectsTail() + 2); }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}
    juce::AudioProcessorParameter* getBypassParameter() const override { return params.getParameter ("bypass"); }
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // --- The signal chain: up to three pedals, then the amp ---------------------------------------
    static constexpr int numPedals = 3, pedalKnobs = 8;
    static constexpr int numGear = 5, rackSlot = numPedals + 1, numSlots = numPedals + 1 + numGear;       // the circuits in the effects rack come after the pedals, the compressor first
    CircuitSlot& amp() { return *slots[0]; }
    CircuitSlot& compressor() { return *slots[(size_t) rackSlot]; }
    /** A unit of the rack that is a circuit. */
    CircuitSlot& gear (int effect) { return *slots[(size_t) slotOf (effect)]; }
    CircuitSlot& pedal (int i) { return *slots[(size_t) i + 1]; }
    CircuitSlot& slot (int i) { return *slots[(size_t) i]; }
    /** The circuit being edited: what the Circuit and Parts pages show. 0 = amp, 1.. = pedals, from rackSlot on the effects rack. */
    CircuitSlot& edit() { return *slots[(size_t) focus]; }
    int focused() const { return focus; }
    void setFocus (int);
    void swapPedals (int a, int b);
    bool anyPedalOn() { for (int i = 0; i < numPedals; ++i) if (pedal (i).loaded() && pedal (i).isOn()) return true; return false; }
    bool pedalsOnly = false;                // offline capture: stop after the pedals
    bool mixAmp = false;                    // offline capture: a model has one output, so mix the two of a stereo amp

    struct Factory { juce::String name; solder::Schematic amp; };
    static const std::vector<Factory>& factoryAmps();
    static const std::vector<const solder::Schematic*>& originals();        // the same amps' schematics
    static const std::vector<solder::Mod>& mods();
    static const std::vector<Factory>& factoryPedals();
    static const std::vector<Factory>& factoryRack();
    static const std::vector<Factory>& factoryUnits (int effect);           // what fits in this unit: a compressor in any of the three that turn the sound down
    static const solder::Schematic& factoryUnit (int effect);               // the one it comes with
    static const std::vector<Factory>& factoryFor (const CircuitSlot& s) { return s.isPedal() ? factoryPedals() : s.isRack() ? factoryUnits (effectIn (s.index)) : factoryAmps(); }
    static juce::File userFolder (CircuitSlot::Kind);
    juce::Result saveSlot (CircuitSlot& s, const juce::File& f) { return s.save (f, cabinetPreset()); }
    int chainLatency();
    std::atomic<bool> swappedPair { false };                    // a sound from 1.6.1 or before, see restoreState()
    std::atomic<int> told { 0 };                                // the delay the host knows of, for the audio thread: JUCE keeps its copy in a plain int
    void tellLatency() { const int n = chainLatency(); told = n; setLatencySamples (n); }

    // --- Rigs: the whole sound under one name ---------------------------------------------------------
    /** Plays a rig, with a short silence while its circuits and cabinet are worked out. On failure nothing changes. */
    juce::Result loadRig (const RigPreset&);
    juce::Result saveRig (const juce::File&, const juce::String& name, const juce::String& group, const juce::String& about);
    const juce::String& rigId() const { return rig; }           // the one loaded or saved last, see RigPreset::id(), even if it was changed since. Empty: none
    const juce::String& rigTitle() const { return rigName; }
    bool rigChanged() const { return rig.isNotEmpty() && (rigEdited || ! (sound() == rigSound)); }
    void rigMoved (const juce::String& id, const juce::String& name) { rig = id; rigName = name; }       // renamed or, with no id, deleted
    bool canGoBack() const { return before.isValid(); }
    void goBack();                                              // to the sound before the last rig; once more returns to the rig

    // --- Cabinet: the parameters behind the Cabinet page ---------------------------------------------
    CabSettings cabSettings() const;
    /** Changes the cabinet and keeps each microphone at the same spot in front of its speaker. */
    void setCabinet (const solder::CabinetSpec&);
    int cabinetPreset() const;                                 // which preset the cabinet is, or -1
    juce::Result loadIR (const juce::File&);                   // plays it alone: the modelled microphones go off
    juce::Result exportIR (Cabinet::Export, const juce::File&, double sampleRate) const;        // from the cabinet, room and mixer settings as they are now
    void set (const juce::String& id, float value);            // a parameter, in its own units
    float get (const juce::String& id) const { return params.getRawParameterValue (id)->load(); }

    // --- Equalizer: after the cabinet, and over a NAM model just the same --------------------------------
    float lineScale() const noexcept { return lineVoltage != nullptr && lineVoltage->getIndex() == 1 ? 2.0f : 1.0f; }        // volts on the Variac for each volt of its parameter
    static juce::String eqId (int band, const char* what) { return "eq" + juce::String (band + 1) + what; }        // what: type, on, freq, gain, q or slope
    Equalizer::Bands eqBands() const noexcept;
    bool eqOn() const noexcept { return pEq->load() > 0.5f; }
    /** Uses the first free point and returns its number, or -1 when all ten are taken. */
    int addEqBand (int type, double hz, double gain);
    WaveTap eqWaves;                                           // left and right before the equalizer, then left and right after it

    // --- Amp feedback: the amp's sound shakes the strings of the guitar in front of it -------------------
    solder::AmpFeedback::Settings feedbackSettings() const noexcept;
    std::atomic<float> feedbackNow { 0 };                       // how strongly it rings, 0 to 1

    // --- The effects rack: after the equalizer, and over a NAM model just the same -----------------------
    // Units play from top to bottom. Each kind fits in once; one that's taken out keeps its settings for when it comes back
    enum Effect { compressorFx, delayFx, reverbFx, levelerFx, equalizerFx, limiterFx, tapeFx, plugin1Fx, numOwn = plugin1Fx, numPlugins = 4, numEffects = numOwn + numPlugins };       // the order of their numbers is in saved projects' parameters only: new ones go last
    static constexpr const char *effectNames[numEffects] = { "compressor", "delay", "reverb", "leveler", "tubeEq", "limiter", "tapeEcho", "plugin1", "plugin2", "plugin3", "plugin4" };       // in saved projects, and the parameter that switches each one in
    static constexpr const char *effectTitles[numEffects] = { "Compressor", "Delay", "Reverb", "Leveler", "Tube EQ", "Limiter", "Tape echo", "Plugin 1", "Plugin 2", "Plugin 3", "Plugin 4" };
    /** The slot with this unit's circuit, or -1 for the delay, the reverb and plugins. */
    static constexpr int slotOf (int effect) { return effect == compressorFx ? rackSlot : effect >= levelerFx && effect < numOwn ? rackSlot + 1 + effect - levelerFx : -1; }
    static constexpr int effectIn (int slot) { return slot == rackSlot ? (int) compressorFx : slot > rackSlot && slot < numSlots ? levelerFx + slot - rackSlot - 1 : -1; }
    /** The unit that a drawing of studio gear belongs to. */
    static int effectFor (const solder::Schematic&);
    std::vector<int> rack() const { return unpack (rackOrder.load()); }
    bool inRack (int effect) const noexcept { for (auto r = rackOrder.load(); r != 0; r >>= 4) if ((int) (r & 15) == effect + 1) return true; return false; }
    // Plugins by others: the last four units. One is in the rack only with a plugin in it
    static constexpr bool isPlugin (int effect) { return effect >= plugin1Fx && effect < numEffects; }
    RackPlugin& plugin (int effect) { return plugins[(size_t) (effect - plugin1Fx)]; }
    int freePlugin() const noexcept { for (int fx = plugin1Fx; fx < numEffects; ++fx) if (! inRack (fx)) return fx; return -1; }
    /** Loads it into this unit, or the first free one and then the bottom of the rack. On failure nothing changes. Message thread. */
    juce::Result usePlugin (const juce::PluginDescription&, int effect = -1);
    juce::Result retryPlugin (int effect) { const auto r = plugin (effect).tryAgain(); tellLatency(); sendChangeMessage(); return r; }
    /** Puts a unit in at this position, 0 being the top, and switches it in. */
    void addToRack (int effect, int position);
    void takeFromRack (int effect);
    void moveInRack (int effect, int position);                 // position: where it ends up
    static constexpr float rackVolts = 8.7f;                    // at full scale: -18 dBFS is 0 dBu, as EBU R 68 has it
    DelaySettings delaySettings() const noexcept;               // with the time worked out from the tempo, if it follows that
    ReverbSettings reverbSettings() const noexcept;
    double tempo() const noexcept { const double t = hostTempo.load(); return t > 0 ? t : (double) pd.bpm->load(); }
    bool tempoFromHost() const noexcept { return hostTempo.load() > 0; }
    double effectsTail() const;                                 // seconds until both have rung out
    juce::Result loadReverbIR (const juce::File&);              // and switches the reverb to it
    StudioReverb reverb;

    Cabinet cab;
    NamPlayer nam;
    AiWriter ai;                                              // designs new circuits. Here and not in the window, because it goes on when that is closed
    std::array<KnobParameter*, 16> knobParams {};     // filled while params is constructed: keep this order
    std::array<std::array<KnobParameter*, (size_t) pedalKnobs>, (size_t) numGear> gearParams {}; std::array<juce::AudioParameterBool*, (size_t) numGear> gearOn {};
    std::array<KnobParameter*, (size_t) (numPedals * pedalKnobs)> pedalParams {}; std::array<juce::AudioParameterBool*, (size_t) numPedals> pedalOn {};
    juce::AudioParameterChoice* lineVoltage = nullptr;       // before params, whose texts read it
    juce::AudioProcessorValueTreeState params;
    std::atomic<float> inPeak { 0 }, outPeak { 0 }, rawPeak { 0 }, autoGain { 1 };       // rawPeak: before any gain, 1 = the interface's full scale
    std::atomic<bool> autoLearning { false };
    bool autoLevelOn() const { return pAuto->load() > 0.5f; }
    WaveTap waves;
    Tuner tuner;

    // --- The guitar: pickup, cable, volume and tone, in front of whatever it's plugged into ------------------
    bool guitarOn() const noexcept { return pg.on->load() > 0.5f; }
    solder::GuitarSpec guitarSpec() const noexcept;
    int pluggedInto() const;                                  // the slot: the first pedal that's on, or the amp
    void rememberSetup();                                     // the player's own guitar, cable and interface: how new projects on this computer start
    void recallSetup();

    // --- Quality: the project's own settings, or something lighter ---------------------------------
    int qualityMode() const noexcept { return modes->get(); }
    void setQualityMode (int);                                // for this computer
    /** How a circuit should be simulated now. While rendering faster or slower than real time: always as the project says. */
    SimQuality qualityFor (const CircuitSlot&) const;
    int stepsDown() const noexcept { return autoQuality.current(); }        // in Auto
    float slowestBlock() const noexcept;                      // of the last three seconds, 1 = its deadline
    struct Dropouts { int count = 0; juce::uint32 last = 0; juce::String reason; };
    const Dropouts& dropouts() const { return drops; }
    void clearDropouts() { drops = {}; }
    std::function<int()> deviceDropouts;                      // the app sets this: what the audio device has counted. Without it, blocks that took too long count
    LoadMeter meter;
    StageThreads threads; enum Sharing { cores, pieces, whole }; std::atomic<int> sharing { cores };       // for tests and timing, everything on the audio thread: in the same pieces, or each block whole
    std::optional<SimQuality> forced;                         // for tests: the amp's quality, whatever the mode says

private:
    void timerCallback() override { if (params.getRawParameterValue ("roomStereo")->load() < 0.5f) swappedPair = false; cab.update (cabSettings()); reverb.collect(); followLoad(); endHush(); followPlugins(); }
    void followPlugins();
    juce::ValueTree stateTree(); void restoreState (juce::ValueTree); void changeSound (juce::ValueTree); void endHush();
    /** Everything a rig holds, to tell whether it was changed. */
    struct Sound { std::vector<float> values; juce::StringArray texts; bool operator== (const Sound&) const; }; Sound sound() const;
    juce::String rig, rigName; bool rigEdited = false; Sound rigSound; juce::ValueTree before;
    std::atomic<bool> hush { false }, silent { false }; float hushGain = 1; int quiet = 0; juce::uint32 hushedAt = 0;       // the output fades out while a rig comes in
    void followLoad();
    struct Step { bool split = false; int amp = 0, pedals = 0; float cost = 1; };        // cost: relative to the step after it
    std::vector<Step> steps() const;                          // from the project's own settings down to the lightest
    juce::SharedResourcePointer<QualityMode> modes; AutoQuality autoQuality; Dropouts drops; std::array<float, 90> recent {}; size_t recentPos = 0; int lastDevice = -1, playedWith = 0; juce::uint32 lastTick = 0; std::atomic<juce::uint32> preparedAt { 0 }; std::atomic<float> playing { 0 }; bool offline = false;
    juce::AudioProcessorValueTreeState::ParameterLayout layout(); static void addCabinetParameters (juce::AudioProcessorValueTreeState::ParameterLayout&); static void addListenerParameters (juce::AudioProcessorValueTreeState::ParameterLayout&); static void addEqParameters (juce::AudioProcessorValueTreeState::ParameterLayout&); static void addEffectParameters (juce::AudioProcessorValueTreeState::ParameterLayout&);
    static const std::vector<Factory>& library (CircuitSlot::Kind);
    static constexpr juce::uint64 wholeRack = (compressorFx + 1) | (delayFx + 1) << 4 | (reverbFx + 1) << 8;
    static juce::uint64 pack (const std::vector<int>&); static std::vector<int> unpack (juce::uint64); juce::String rackText() const; void setRack (const std::vector<int>&);
    void playRack (float* left, float* right, int n, const DelaySettings&, const ReverbSettings&, int at) noexcept;      // at: where in the block
    /** Whether anything in the rack is at work, so that a core of its own pays. */
    bool rackBusy (const DelaySettings&, const ReverbSettings&) noexcept;
    std::atomic<juce::uint64> rackOrder { wholeRack }; juce::uint64 rackPlaying = wholeRack; float rackGain = 1; std::array<solder::Schematic, (size_t) numEffects> putAside;      // putAside: the circuits that were taken out
    std::array<RackPlugin, (size_t) numPlugins> plugins; std::array<std::atomic<float>*, (size_t) numPlugins> pluginOn {}, pluginMix {}; RackPlugin::Saved pluginAside; juce::int64 samplesPlayed = 0; int pluginLag = 0;
    bool pluginPlaying (int i) const noexcept { return plugins[(size_t) i].state() == RackPlugin::ready && (plugins[(size_t) i].sounding() || (inRack (plugin1Fx + i) && pluginOn[(size_t) i]->load() > 0.5f)); }        // one that was just taken out still has to fade
    bool anyPluginPlaying() const noexcept { for (int i = 0; i < numPlugins; ++i) if (pluginPlaying (i)) return true; return false; }
    void restGear() noexcept { for (int i = rackSlot; i < numSlots; ++i) slot (i).restRack(); }
    bool gearPlaying() noexcept { for (int i = rackSlot; i < numSlots; ++i) if (slot (i).playing()) return true; return false; }
    /** One block, or as much of it as fits in the buffers, on its way through the chain. Each stage has its own thread (see Stages.h) and may only touch what is its
        own: playPedals the guitar, the pedals and the feedback, playAmp the amp and a NAM model of it, playRest the cabinet, the equalizer, the rack and the output. */
    struct Passage
    {
        float *const *work = nullptr, *const *side = nullptr;          // the buffers themselves: asking an AudioBuffer for them writes to it, and that's for one thread only
        int n = 0, piece = 0, region = 0, late = 0, start = 0; bool ring = false, free = false, match = false; solder::AmpFeedback::Settings near; DelaySettings echo; ReverbSettings space; RackPlugin::Clock clock; Equalizer::Bands points; float hushStep = 0, top = 0;
        struct Piece { GuitarPlug plug; bool two = false, ownCab = false; }; std::array<Piece, StageThreads::mostPieces> pieces;        // what one stage tells the next
        int from (int k) const noexcept { return k * piece; } int size (int k) const noexcept { return juce::jmin (piece, n - k * piece); }
    } passage;
    void playPedals (float* x, int at, int n, GuitarPlug& ampPlug) noexcept; bool playAmp (float* x, float* right, int n) noexcept;
    void playFront (int k) noexcept; void playMiddle (int k) noexcept; void playRest (int k) noexcept;
    /** Mixes a NAM model with the part of the chain it stands in for. */
    bool compare (const float* in, float* circuit, float* scratch, int n, int delay) noexcept;

    void splitMics(); void joinMics(); solder::CabinetSpec lastBox; std::vector<float> beforeSplit;       // the close microphones as they were before a stereo amp got one per side
    std::array<std::unique_ptr<CircuitSlot>, (size_t) numSlots> slots; int focus = 0;
    std::atomic<float>*pIn, *pOut, *pCab, *pCabLevel, *pLow, *pHigh, *pQuality, *pBypass, *pSplit, *pAuto, *pEq, *pEqLevel; struct EqPointers { std::atomic<float> *type, *on, *freq, *gain, *q, *slope; }; std::array<EqPointers, Equalizer::numBands> pe {}; Equalizer eq;
    struct { std::atomic<float> *on, *pickup, *volume, *tone, *cable, *mine, *myCable, *input; } pg {}; GuitarStage guitarStage;
    struct DelayPointers { std::atomic<float> *on, *type, *sync, *note, *time, *bpm, *feedback, *mix, *ping, *wow, *low, *high; } pd {}; struct ReverbPointers { std::atomic<float> *on, *type, *decay, *pre, *damp, *low, *high, *width, *mix; } pv {}; StereoDelay delay; std::atomic<double> hostTempo { 0 };
    struct FeedbackPointers { std::atomic<float> *on, *distance, *amount; } pf {}; solder::AmpFeedback feedback; int rang = 0;       // rang: the drawing of the amp it last heard
    struct CabPointers { std::atomic<float> *speaker, *count, *width, *height, *depth, *open, *align; struct Mic { std::atomic<float> *type, *x, *y, *dist, *angle; } mic[2]; struct Strip { std::atomic<float> *on, *level, *pan, *solo, *invert; } strip[Cabinet::numStrips];
        std::atomic<float> *rw, *rl, *rh, *floor, *walls, *ceiling, *panels, *thickness, *traps, *diffusers, *cabX, *cabY, *micX, *micY, *micH, *mic3, *stereo, *inRoom, *youX, *youY, *youH, *youTurn; } pc {}; Cabinet::Mix mix() const noexcept;
    juce::AudioBuffer<float> work, side; double hostRate = 0; int hostBlock = 0; float mixC = 1, mixN = 0;
    static constexpr int longestDelay = 1 << 18; std::array<std::vector<float>, 2> past { std::vector<float> ((size_t) longestDelay), std::vector<float> ((size_t) longestDelay) }; int pastPos = 0; float bypassed = 0; juce::AudioBuffer<float> dry;       // the untouched input, as late as the chain
    juce::SmoothedValue<float> inGain, outGain, cabGain; float cabMix = 1; AutoLevel level; bool levelling = false;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SolderProcessor)
};
