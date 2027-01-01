#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <BinaryData.h>

using namespace solder;

static constexpr float voltsAtFullScale = SolderProcessor::inputVolts;    // a guitar peaking at 0 dBFS drives the amp with 2 V

juce::AudioProcessorValueTreeState::ParameterLayout SolderProcessor::layout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    using F = juce::AudioParameterFloat; using R = juce::NormalisableRange<float>;
    auto db = juce::AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1); });
    auto hz = juce::AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)); });
    for (int i = 0; i < 16; ++i) { auto p = std::make_unique<KnobParameter> ("knob" + juce::String (i + 1), "Knob " + juce::String (i + 1)); knobParams[(size_t) i] = p.get(); l.add (std::move (p)); }
    l.add (std::make_unique<F> (juce::ParameterID ("input", 1), "Input", R (-24, 24, 0.1f), 0.0f, db));
    l.add (std::make_unique<F> (juce::ParameterID ("output", 1), "Output", R (-48, 18, 0.1f, 1.6f), 0.0f, db));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID ("cab", 1), "Cabinet", true));
    l.add (std::make_unique<F> (juce::ParameterID ("cabLevel", 1), "Cabinet level", R (-18, 18, 0.1f), 0.0f, db));
    l.add (std::make_unique<F> (juce::ParameterID ("lowCut", 1), "Low cut", R (20, 500, 1, 0.4f), 20.0f, hz));
    l.add (std::make_unique<F> (juce::ParameterID ("highCut", 1), "High cut", R (2000, 19000, 1, 0.5f), 19000.0f, hz));
    l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID ("quality", 1), "Oversampling", juce::StringArray { "About 96 kHz", "2x", "4x", "8x" }, 0, juce::AudioParameterChoiceAttributes().withAutomatable (false)));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID ("bypass", 1), "Bypass", false));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID ("splitSim", 1), "Split simulation", false, juce::AudioParameterBoolAttributes().withAutomatable (false)));      // rebuilds the circuit, so not for automation
    for (int d = 0; d < numPedals; ++d)
    {
        const juce::String n (d + 1); auto o = std::make_unique<juce::AudioParameterBool> (juce::ParameterID ("pedal" + n + "on", 1), "Pedal " + n + " on", true); pedalOn[(size_t) d] = o.get(); l.add (std::move (o));
        for (int i = 0; i < pedalKnobs; ++i) { auto p = std::make_unique<KnobParameter> ("pedal" + n + "knob" + juce::String (i + 1), "Pedal " + n + " knob " + juce::String (i + 1), "Pedal " + n + " "); pedalParams[(size_t) (d * pedalKnobs + i)] = p.get(); l.add (std::move (p)); }
    }
    addCabinetParameters (l);
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID ("autoLevel", 1), "Automatic input level", false));
    addEqParameters (l); addEffectParameters (l);
    {
        auto ten = juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1); }); const auto metres = ten.withLabel ("m");
        juce::StringArray same { "Same as yours" }, kinds, inputs; for (auto& p : pickupModels()) { kinds.add (p.name); if (&p != &pickupModels().back()) same.add (p.name); } for (auto& i : interfaceInputs()) inputs.add (i.name);
        l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID ("guitar", 1), "Guitar and cable", false)); l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID ("guitarPickup", 1), "Guitar pickup", same, 0));
        l.add (std::make_unique<F> (juce::ParameterID ("guitarVolume", 1), "Guitar volume", R (0, 10, 0.01f), 10.0f, ten)); l.add (std::make_unique<F> (juce::ParameterID ("guitarTone", 1), "Guitar tone", R (0, 10, 0.01f), 10.0f, ten)); l.add (std::make_unique<F> (juce::ParameterID ("guitarCable", 1), "Guitar cable", R (0.5f, 20, 0.1f), 5.0f, metres));
        l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID ("myPickup", 1), "Your pickup", kinds, 0)); l.add (std::make_unique<F> (juce::ParameterID ("myCable", 1), "Your cable", R (0.5f, 20, 0.1f), 5.0f, metres)); l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID ("myInput", 1), "Your interface's input", inputs, 0));
    }
    // The Variac's value is for an amp wired for 120 V. On a 240 V line it reads twice that, and the circuit gets the same, as with a real transformer's voltage selector
    l.add (std::make_unique<F> (juce::ParameterID ("variac", 1), "Variac", R (60, 140, 0.5f), (float) AmpEngine::nominalMains, juce::AudioParameterFloatAttributes().withLabel ("V").withStringFromValueFunction ([this] (float v, int) { return juce::String (juce::roundToInt (v * lineScale())); }).withValueFromStringFunction ([this] (const juce::String& s) { return s.getFloatValue() / lineScale(); })));
    { auto p = std::make_unique<juce::AudioParameterChoice> (juce::ParameterID ("lineVoltage", 1), "Line voltage", juce::StringArray { "120 V", "240 V" }, 0); lineVoltage = p.get(); l.add (std::move (p)); } l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID ("lineFrequency", 1), "Line frequency", juce::StringArray { "50 Hz", "60 Hz" }, 1));
    addListenerParameters (l);
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID ("ampFeedback", 1), "Amp feedback", false));
    l.add (std::make_unique<F> (juce::ParameterID ("ampFeedbackDistance", 1), "Distance to the amp", R ((float) AmpFeedback::nearest, (float) AmpFeedback::furthest, 0.01f, 0.5f), 1.5f, juce::AudioParameterFloatAttributes().withLabel ("m").withStringFromValueFunction ([] (float v, int) { return juce::String (v, 2); })));
    l.add (std::make_unique<F> (juce::ParameterID ("ampFeedbackAmount", 1), "Amp feedback amount", R (0, 100, 1), 50.0f, juce::AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)); })));
    for (int g = 0; g < numGear; ++g)        // the compressor's were here first: what comes later goes below it, so the numbers of the others stay
    {
        const int fx = effectIn (rackSlot + g); const juce::String id (effectNames[fx]), n (effectTitles[fx]); auto o = std::make_unique<juce::AudioParameterBool> (juce::ParameterID (id, 1), n, false); gearOn[(size_t) g] = o.get(); l.add (std::move (o));
        for (int i = 0; i < pedalKnobs; ++i) { auto p = std::make_unique<KnobParameter> (id + "Knob" + juce::String (i + 1), n + " knob " + juce::String (i + 1), n + " "); gearParams[(size_t) g][(size_t) i] = p.get(); l.add (std::move (p)); }
    }
    for (int fx = plugin1Fx; fx < numEffects; ++fx)
    {
        const juce::String id (effectNames[fx]), name (effectTitles[fx]); l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID (id, 1), name + " on", true));
        l.add (std::make_unique<F> (juce::ParameterID (id + "Mix", 1), name + " mix", R (0, 100, 1), 100.0f, juce::AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)); })));
    }
    return l;
}

// Ids and ranges of everything on the Cabinet page. Lengths of the cabinet and close microphones are in cm, of the room in m.
static const char* const stripId[] = { "micA", "micB", "room", "ir" };
static const double panelThickness[] = { 0.025, 0.05, 0.10, 0.20 };
void SolderProcessor::addCabinetParameters (juce::AudioProcessorValueTreeState::ParameterLayout& l)
{
    using R = juce::NormalisableRange<float>;
    auto num = [&l] (const juce::String& id, const juce::String& name, R r, float def, const juce::String& unit, int places) { l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID (id, 1), name, r, def, juce::AudioParameterFloatAttributes().withLabel (unit).withStringFromValueFunction ([places] (float v, int) { return places == 0 ? juce::String (juce::roundToInt (v)) : juce::String (v, places); }))); };
    auto pick = [&l] (const juce::String& id, const juce::String& name, const juce::StringArray& c, int def) { l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID (id, 1), name, c, def)); };
    auto flag = [&l] (const juce::String& id, const juce::String& name, bool def) { l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID (id, 1), name, def)); };
    auto names = [] (auto& list) { juce::StringArray a; for (auto& x : list) a.add (x.name); return a; };
    const auto c = cabinetPresets()[1].spec;
    pick ("cabSpeaker", "Speaker", names (speakerModels()), c.speaker); l.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID ("cabCount", 1), "Speakers", 1, CabinetSpec::maxCount, c.count));
    num ("cabWidth", "Cabinet width", R (35, 120, 0.5f), (float) c.width * 100, "cm", 1); num ("cabHeight", "Cabinet height", R (35, 120, 0.5f), (float) c.height * 100, "cm", 1); num ("cabDepth", "Cabinet depth", R (18, 60, 0.5f), (float) c.depth * 100, "cm", 1); num ("cabOpen", "Open back", R (0, 100, 1), (float) c.open * 100, "%", 0);
    const char* title[] = { "Mic A", "Mic B", "Room mic", "IR" };
    for (int i = 0; i < 2; ++i) { const juce::String d (stripId[i]), n (title[i]); pick (d + "type", n + " type", names (micModels()), i == 0 ? 0 : 3); num (d + "x", n + " across", R (-60, 60, 0.1f), i == 0 ? 3.0f : -4.0f, "cm", 1); num (d + "y", n + " up", R (-60, 60, 0.1f), 0, "cm", 1); num (d + "dist", n + " distance", R (0.5f, 100, 0.1f, 0.4f), i == 0 ? 3.0f : 10.0f, "cm", 1); num (d + "angle", n + " angle", R (-75, 75, 1), 0, "deg", 0); }
    for (int i = 0; i < Cabinet::numStrips; ++i) { const juce::String d (stripId[i]), n (title[i]); flag (d + "on", n + " on", i == 0); num (d + "level", n + " level", R (-60, 12, 0.1f, 2.5f), i == Cabinet::room ? -9.0f : 0.0f, "dB", 1); num (d + "pan", n + " pan", R (-100, 100, 1), 0, "", 0); flag (d + "solo", n + " solo", false); flag (d + "invert", n + " polarity", false); }
    flag ("micAlign", "Line up close mics", false);
    const RoomSpec r; juce::StringArray thick; for (double t : panelThickness) thick.add (juce::String (t * 100, t < 0.03 ? 1 : 0) + " cm");
    num ("roomWidth", "Room width", R (1.5f, 15, 0.1f, 0.6f), (float) r.width, "m", 1); num ("roomLength", "Room length", R (2, 25, 0.1f, 0.6f), (float) r.length, "m", 1); num ("roomHeight", "Room height", R (2, 9, 0.1f, 0.6f), (float) r.height, "m", 1);
    pick ("roomFloor", "Floor", names (floorMaterials()), r.floor); pick ("roomWalls", "Walls", names (wallMaterials()), r.walls); pick ("roomCeiling", "Ceiling", names (ceilingMaterials()), r.ceiling);
    num ("roomPanels", "Absorbing panels", R (0, 80, 1), (float) r.panels * 100, "%", 0); pick ("roomThickness", "Panel thickness", thick, 1); flag ("roomTraps", "Corner bass traps", r.traps); num ("roomDiffusers", "Diffusers", R (0, 80, 1), 0, "%", 0);
    num ("roomCabX", "Cabinet across room", R (0, 100, 0.1f), (float) r.cabX * 100, "%", 1); num ("roomCabY", "Cabinet along room", R (0, 100, 0.1f), (float) r.cabY * 100, "%", 1); num ("roomMicX", "Room mic across", R (0, 100, 0.1f), (float) r.micX * 100, "%", 1); num ("roomMicY", "Room mic along", R (0, 100, 0.1f), (float) r.micY * 100, "%", 1); num ("roomMicHeight", "Room mic height", R (0.1f, 8, 0.01f, 0.6f), (float) r.micHeight, "m", 2);
    pick ("roomMicType", "Room mic type", names (micModels()), r.mic); flag ("roomStereo", "Room mic stereo pair", r.stereo);
}

// Someone in the room with the amp, for headphones. Added after the rest of the page, so the order of the older parameters stays
void SolderProcessor::addListenerParameters (juce::AudioProcessorValueTreeState::ParameterLayout& l)
{
    using R = juce::NormalisableRange<float>; const Listener y; l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID ("inRoom", 1), "Listen in the room", false));
    auto num = [&l] (const char* id, const char* name, R r, double def, const char* unit, int places) { l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID (id, 1), name, r, (float) def, juce::AudioParameterFloatAttributes().withLabel (unit).withStringFromValueFunction ([places] (float v, int) { return places == 0 ? juce::String (juce::roundToInt (v)) : juce::String (v, places); }))); };
    num ("youX", "You across room", R (0, 100, 0.1f), y.x * 100, "%", 1); num ("youY", "You along room", R (0, 100, 0.1f), y.y * 100, "%", 1); num ("youHeight", "Your ear height", R (0.3f, 2.2f, 0.01f), y.height, "m", 2); num ("youTurn", "You turned", R (-180, 180, 1), y.turn, "deg", 0);
}

void SolderProcessor::addEqParameters (juce::AudioProcessorValueTreeState::ParameterLayout& l)
{
    using F = juce::AudioParameterFloat; using R = juce::NormalisableRange<float>; using A = juce::AudioParameterFloatAttributes;
    auto log = [] (float lo, float hi) { return R (lo, hi, [] (float a, float b, float x) { return juce::jlimit (a, b, a * std::pow (b / a, x)); }, [] (float a, float b, float v) { return std::log (v / a) / std::log (b / a); }, [] (float a, float b, float v) { return juce::jlimit (a, b, v); }); };
    const auto db = A().withLabel ("dB").withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1); });
    const auto hz = A().withLabel ("Hz").withStringFromValueFunction ([] (float v, int) { return v < 100 ? juce::String (v, 1) : juce::String (juce::roundToInt (v)); }).withValueFromStringFunction ([] (const juce::String& t) { return t.getFloatValue() * (t.containsIgnoreCase ("k") ? 1000.0f : 1.0f); });
    const auto plain = A().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 2); }); juce::StringArray kinds; for (auto* n : EqBand::names) kinds.add (n);
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID ("eq", 1), "Equalizer", true)); l.add (std::make_unique<F> (juce::ParameterID ("eqLevel", 1), "EQ level", R (-18, 18, 0.1f), 0.0f, db));
    for (int i = 0; i < Equalizer::numBands; ++i)
    {
        const juce::String n = "EQ " + juce::String (i + 1) + " "; auto id = [i] (const char* what) { return juce::ParameterID (eqId (i, what), 1); };
        l.add (std::make_unique<juce::AudioParameterChoice> (id ("type"), n + "type", kinds, 0)); l.add (std::make_unique<juce::AudioParameterBool> (id ("on"), n + "on", true));
        l.add (std::make_unique<F> (id ("freq"), n + "frequency", log (20, 20000), 1000.0f, hz)); l.add (std::make_unique<F> (id ("gain"), n + "gain", R (-18, 18, 0.1f), 0.0f, db)); l.add (std::make_unique<F> (id ("q"), n + "Q", log (0.1f, 18), 0.71f, plain));
        l.add (std::make_unique<juce::AudioParameterChoice> (id ("slope"), n + "slope", juce::StringArray { "12 dB/octave", "24 dB/octave", "48 dB/octave" }, 0));
    }
}

void SolderProcessor::addEffectParameters (juce::AudioProcessorValueTreeState::ParameterLayout& l)
{
    using F = juce::AudioParameterFloat; using R = juce::NormalisableRange<float>; using A = juce::AudioParameterFloatAttributes;
    auto num = [&l] (const char* id, const char* name, R r, float def, const char* unit, int places) { l.add (std::make_unique<F> (juce::ParameterID (id, 1), name, r, def, A().withLabel (unit).withStringFromValueFunction ([places] (float v, int) { return places == 0 ? juce::String (juce::roundToInt (v)) : juce::String (v, places); }))); };
    auto flag = [&l] (const char* id, const char* name, bool def) { l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID (id, 1), name, def)); };
    auto pick = [&l] (const char* id, const char* name, const juce::StringArray& c, int def) { l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID (id, 1), name, c, def)); };
    juce::StringArray notes; for (auto* n : DelaySettings::noteNames) notes.add (n);
    flag ("delay", "Delay", false); pick ("delayType", "Delay type", { "Digital", "Tape" }, 0); flag ("delaySync", "Delay follows tempo", false); pick ("delayNote", "Delay note", notes, 6); num ("delayTime", "Delay time", R (20, 2000, 1, 0.5f), 380, "ms", 0); num ("delayBpm", "Delay tempo", R (40, 240, 0.1f), 120, "BPM", 1);
    num ("delayFeedback", "Delay feedback", R (0, 100, 1), 35, "%", 0); num ("delayMix", "Delay mix", R (0, 100, 1), 25, "%", 0); flag ("delayPing", "Delay ping-pong", false); num ("delayWow", "Tape wow and flutter", R (0, 100, 1), 40, "%", 0); num ("delayLow", "Delay low cut", R (20, 1000, 1, 0.4f), 120, "Hz", 0); num ("delayHigh", "Delay high cut", R (1000, 19000, 1, 0.5f), 6000, "Hz", 0);
    flag ("reverb", "Reverb", false); pick ("reverbType", "Reverb type", { "Plate", "Hall", "Impulse response" }, 0); num ("reverbDecay", "Reverb decay", R (0.3f, 12, 0.01f, 0.4f), 1.8f, "s", 2); num ("reverbPre", "Reverb pre-delay", R (0, 250, 1, 0.6f), 20, "ms", 0); num ("reverbDamp", "Reverb damping", R (0, 100, 1), 40, "%", 0);
    num ("reverbLow", "Reverb low cut", R (20, 1000, 1, 0.4f), 150, "Hz", 0); num ("reverbHigh", "Reverb high cut", R (1000, 19000, 1, 0.5f), 9000, "Hz", 0); num ("reverbWidth", "Reverb width", R (0, 100, 1), 100, "%", 0); num ("reverbMix", "Reverb mix", R (0, 100, 1), 20, "%", 0);
}

solder::AmpFeedback::Settings SolderProcessor::feedbackSettings() const noexcept { return { pf.on->load() > 0.5f, pf.distance->load(), pf.amount->load() * 0.01 }; }
DelaySettings SolderProcessor::delaySettings() const noexcept
{
    DelaySettings s; s.on = pd.on->load() > 0.5f && inRack (delayFx); s.type = juce::roundToInt (pd.type->load()); s.seconds = pd.sync->load() > 0.5f ? DelaySettings::noteSeconds (juce::roundToInt (pd.note->load()), tempo()) : pd.time->load() * 0.001; s.feedback = pd.feedback->load() * 0.01; s.mix = pd.mix->load() * 0.01; s.ping = pd.ping->load() > 0.5f; s.wow = pd.wow->load() * 0.01; s.lowCut = pd.low->load(); s.highCut = pd.high->load(); return s;
}
ReverbSettings SolderProcessor::reverbSettings() const noexcept
{
    ReverbSettings s; s.on = pv.on->load() > 0.5f && inRack (reverbFx); s.type = juce::roundToInt (pv.type->load()); s.decay = pv.decay->load(); s.pre = pv.pre->load() * 0.001; s.damp = pv.damp->load() * 0.01; s.lowCut = pv.low->load(); s.highCut = pv.high->load(); s.width = pv.width->load() * 0.01; s.mix = pv.mix->load() * 0.01; return s;
}
double SolderProcessor::effectsTail() const { const auto r = reverbSettings(); double others = 0; for (int i = 0; i < numPlugins; ++i) if (pluginPlaying (i)) others += plugins[(size_t) i].tail() * juce::jmin (1.0f, pluginMix[(size_t) i]->load()); return others + delaySettings().tail() + (! r.on ? 0.0 : r.pre + (r.type == ReverbSettings::impulse ? reverb.impulseSeconds() : r.decay)); }
juce::Result SolderProcessor::loadReverbIR (const juce::File& f) { const auto r = reverb.loadFile (f); if (r.wasOk()) { set ("reverbType", ReverbSettings::impulse); if (! inRack (reverbFx)) addToRack (reverbFx, numEffects); set ("reverb", 1); } return r; }

Equalizer::Bands SolderProcessor::eqBands() const noexcept
{
    Equalizer::Bands b; for (size_t i = 0; i < b.size(); ++i) { const auto& p = pe[i]; b[i] = { juce::roundToInt (p.type->load()), p.on->load() > 0.5f, p.freq->load(), p.gain->load(), p.q->load(), juce::roundToInt (p.slope->load()) }; } return b;
}

int SolderProcessor::addEqBand (int type, double hz, double gain)
{
    const auto all = eqBands(); int i = 0; while (i < Equalizer::numBands && all[(size_t) i].type != EqBand::unused) ++i; if (i == Equalizer::numBands) return -1;
    set (eqId (i, "freq"), (float) hz); set (eqId (i, "gain"), EqBand::hasGain (type) ? (float) gain : 0.0f); set (eqId (i, "q"), type == EqBand::peak ? 1.0f : type == EqBand::notch ? 4.0f : 0.71f); set (eqId (i, "slope"), 0); set (eqId (i, "on"), 1);
    set (eqId (i, "type"), (float) type); return i;       // the kind last: until then the point isn't heard
}

CabSettings SolderProcessor::cabSettings() const
{
    CabSettings s; auto i = [] (std::atomic<float>* p) { return juce::roundToInt (p->load()); }; auto b = [] (std::atomic<float>* p) { return p->load() > 0.5f; }; auto cm = [] (std::atomic<float>* p) { return (double) p->load() * 0.01; };
    s.cab = CabinetSpec { i (pc.speaker), i (pc.count), cm (pc.width), cm (pc.height), cm (pc.depth), cm (pc.open) }.fitted();
    for (size_t m = 0; m < 2; ++m) { auto& p = pc.mic[m]; s.mics[m] = { b (pc.strip[m].on), { i (p.type), { cm (p.x), cm (p.y), cm (p.dist) }, (double) p.angle->load() } }; } s.align = b (pc.align); s.roomOn = b (pc.strip[Cabinet::room].on);
    s.stereo = slots[0]->schematic().stereo(); auto& r = s.room; r.width = pc.rw->load(); r.length = pc.rl->load(); r.height = pc.rh->load(); r.floor = i (pc.floor); r.walls = i (pc.walls); r.ceiling = i (pc.ceiling); r.panels = cm (pc.panels); r.thickness = panelThickness[juce::jlimit (0, 3, i (pc.thickness))]; r.traps = b (pc.traps); r.diffusers = cm (pc.diffusers);
    r.cabX = cm (pc.cabX); r.cabY = cm (pc.cabY); r.micX = cm (pc.micX); r.micY = cm (pc.micY); r.micHeight = pc.micH->load(); r.mic = i (pc.mic3); r.stereo = b (pc.stereo); r.swapped = r.stereo && swappedPair.load(); s.inRoom = b (pc.inRoom); s.you = { cm (pc.youX), cm (pc.youY), pc.youH->load(), pc.youTurn->load() }; return s;
}

Cabinet::Mix SolderProcessor::mix() const noexcept
{
    Cabinet::Mix m; for (size_t i = 0; i < m.size(); ++i) { auto& s = pc.strip[i]; m[i] = { s.on->load() > 0.5f, s.solo->load() > 0.5f, s.invert->load() > 0.5f, s.level->load(), s.pan->load() * 0.01f }; } return m;
}

void SolderProcessor::set (const juce::String& id, float v) { auto* p = params.getParameter (id); jassert (p != nullptr); if (const float x = p->convertTo0to1 (v); p->getValue() != x) { p->beginChangeGesture(); p->setValueNotifyingHost (x); p->endChangeGesture(); } }

int SolderProcessor::cabinetPreset() const
{
    const auto c = cabSettings().cab; auto near = [] (double a, double b) { return std::abs (a - b) < 0.004; }; auto& p = cabinetPresets();
    for (size_t i = 0; i < p.size(); ++i) { const auto q = p[i].spec.fitted(); if (q.speaker == c.speaker && q.count == c.count && near (q.width, c.width) && near (q.height, c.height) && near (q.depth, c.depth) && near (q.open, c.open)) return (int) i; } return -1;
}

void SolderProcessor::setCabinet (const CabinetSpec& wanted)
{
    const auto old = cabSettings(); const auto from = old.cab.speakers(), to = wanted.fitted().speakers(); const auto c = wanted.fitted();
    set ("cabSpeaker", (float) c.speaker); set ("cabCount", (float) c.count); set ("cabWidth", (float) c.width * 100); set ("cabHeight", (float) c.height * 100); set ("cabDepth", (float) c.depth * 100); set ("cabOpen", (float) c.open * 100);
    for (int m = 0; m < 2; ++m)
    {
        const auto at = old.mics[(size_t) m].place.at; size_t k = 0; auto away = [&] (size_t i) { return std::hypot (at.x - from[i].x, at.y - from[i].y); }; for (size_t i = 1; i < from.size(); ++i) if (away (i) < away (k)) k = i;
        const auto& a = from[k]; const auto& b = to[juce::jmin (k, to.size() - 1)]; const juce::String id (stripId[m]); set (id + "x", (float) (at.x - a.x + b.x) * 100); set (id + "y", (float) (at.y - a.y + b.y) * 100);
    }
}

// One microphone in front of one speaker of a stereo amp would mostly hear that side: give each side its own, until a one-output amp comes back.
// Only from the plain set-up with one centred microphone. Whatever you set up yourself stays.
static const char* const micIds[] = { "type", "x", "y", "dist", "angle", "on", "pan", "level", "invert" };
static constexpr float splitPan = 80;
void SolderProcessor::splitMics()
{
    const auto c = cabSettings(); const auto m = mix(); const auto at = c.cab.speakers(); if (! beforeSplit.empty() || c.cab.count < 2 || ! m[0].on || m[1].on || m[0].pan != 0) return;
    size_t l = 0, r = 0; for (size_t i = 1; i < at.size(); ++i) { if (at[i].x < at[l].x) l = i; if (at[i].x > at[r].x) r = i; }
    if (at[r].x - at[l].x < 0.01) return;       // one above the other
    const auto place = c.mics[0].place; size_t near = 0; auto away = [&] (size_t i) { return std::hypot (place.at.x - at[i].x, place.at.y - at[i].y); }; for (size_t i = 1; i < at.size(); ++i) if (away (i) < away (near)) near = i;
    for (auto* k : micIds) for (auto* d : { "micA", "micB" }) beforeSplit.push_back (params.getRawParameterValue (juce::String (d) + k)->load());
    const double dx = std::abs (place.at.x - at[near].x), dy = place.at.y - at[near].y;
    for (auto* k : { "type", "dist", "angle", "level", "invert" }) set (juce::String ("micB") + k, params.getRawParameterValue (juce::String ("micA") + k)->load());
    set ("micAx", (float) (at[l].x - dx) * 100); set ("micAy", (float) (at[l].y + dy) * 100); set ("micApan", -splitPan);
    set ("micBx", (float) (at[r].x + dx) * 100); set ("micBy", (float) (at[r].y + dy) * 100); set ("micBpan", splitPan); set ("micBon", 1);
}
void SolderProcessor::joinMics()
{
    if (beforeSplit.empty()) return; const auto old = std::exchange (beforeSplit, {}); const auto m = mix();
    if (! m[0].on || ! m[1].on || std::abs (m[0].pan * 100 + splitPan) > 0.5f || std::abs (m[1].pan * 100 - splitPan) > 0.5f) return;      // rearranged since
    size_t i = 0; for (auto* k : micIds) for (auto* d : { "micA", "micB" }) set (juce::String (d) + k, old[i++]);
}

juce::Result SolderProcessor::exportIR (Cabinet::Export what, const juce::File& f, double rate) const { return Cabinet::writeWav (f, Cabinet::render (what, cabSettings(), mix(), pLow->load(), pHigh->load(), rate), rate); }

juce::Result SolderProcessor::loadIR (const juce::File& f)
{
    const auto r = cab.loadFile (f); if (r.wasOk()) { set ("iron", 1); for (auto* q : { "micAon", "micBon", "roomon" }) set (q, 0); } return r;
}

SolderProcessor::SolderProcessor()
    : juce::AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::mono(), true).withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      params (*this, nullptr, "solder", layout())
{
    pIn = params.getRawParameterValue ("input"); pOut = params.getRawParameterValue ("output"); pCab = params.getRawParameterValue ("cab"); pCabLevel = params.getRawParameterValue ("cabLevel");
    pLow = params.getRawParameterValue ("lowCut"); pHigh = params.getRawParameterValue ("highCut"); pQuality = params.getRawParameterValue ("quality"); pBypass = params.getRawParameterValue ("bypass"); pSplit = params.getRawParameterValue ("splitSim"); pAuto = params.getRawParameterValue ("autoLevel");
    auto raw = [this] (const juce::String& id) { auto* p = params.getRawParameterValue (id); jassert (p != nullptr); return p; };
    pc.speaker = raw ("cabSpeaker"); pc.count = raw ("cabCount"); pc.width = raw ("cabWidth"); pc.height = raw ("cabHeight"); pc.depth = raw ("cabDepth"); pc.open = raw ("cabOpen"); pc.align = raw ("micAlign");
    for (int i = 0; i < 2; ++i) { const juce::String d (stripId[i]); pc.mic[i] = { raw (d + "type"), raw (d + "x"), raw (d + "y"), raw (d + "dist"), raw (d + "angle") }; }
    for (int i = 0; i < Cabinet::numStrips; ++i) { const juce::String d (stripId[i]); pc.strip[i] = { raw (d + "on"), raw (d + "level"), raw (d + "pan"), raw (d + "solo"), raw (d + "invert") }; }
    pc.rw = raw ("roomWidth"); pc.rl = raw ("roomLength"); pc.rh = raw ("roomHeight"); pc.floor = raw ("roomFloor"); pc.walls = raw ("roomWalls"); pc.ceiling = raw ("roomCeiling"); pc.panels = raw ("roomPanels"); pc.thickness = raw ("roomThickness"); pc.traps = raw ("roomTraps"); pc.diffusers = raw ("roomDiffusers");
    pc.cabX = raw ("roomCabX"); pc.cabY = raw ("roomCabY"); pc.micX = raw ("roomMicX"); pc.micY = raw ("roomMicY"); pc.micH = raw ("roomMicHeight"); pc.mic3 = raw ("roomMicType"); pc.stereo = raw ("roomStereo"); pc.inRoom = raw ("inRoom"); pc.youX = raw ("youX"); pc.youY = raw ("youY"); pc.youH = raw ("youHeight"); pc.youTurn = raw ("youTurn");
    pEq = raw ("eq"); pEqLevel = raw ("eqLevel"); for (int i = 0; i < Equalizer::numBands; ++i) pe[(size_t) i] = { raw (eqId (i, "type")), raw (eqId (i, "on")), raw (eqId (i, "freq")), raw (eqId (i, "gain")), raw (eqId (i, "q")), raw (eqId (i, "slope")) };
    pd = { raw ("delay"), raw ("delayType"), raw ("delaySync"), raw ("delayNote"), raw ("delayTime"), raw ("delayBpm"), raw ("delayFeedback"), raw ("delayMix"), raw ("delayPing"), raw ("delayWow"), raw ("delayLow"), raw ("delayHigh") };
    pv = { raw ("reverb"), raw ("reverbType"), raw ("reverbDecay"), raw ("reverbPre"), raw ("reverbDamp"), raw ("reverbLow"), raw ("reverbHigh"), raw ("reverbWidth"), raw ("reverbMix") };
    pg.on = raw ("guitar"); pg.pickup = raw ("guitarPickup"); pg.volume = raw ("guitarVolume"); pg.tone = raw ("guitarTone"); pg.cable = raw ("guitarCable"); pg.mine = raw ("myPickup"); pg.myCable = raw ("myCable"); pg.input = raw ("myInput"); recallSetup();
    slots[0] = std::make_unique<CircuitSlot> (0, CircuitSlot::ampKind, std::vector<KnobParameter*> (knobParams.begin(), knobParams.end()), nullptr);
    for (int d = 0; d < numPedals; ++d) { auto b = pedalParams.begin() + d * pedalKnobs; slots[(size_t) d + 1] = std::make_unique<CircuitSlot> (d + 1, CircuitSlot::pedalKind, std::vector<KnobParameter*> (b, b + pedalKnobs), pedalOn[(size_t) d]); }
    for (int g = 0; g < numGear; ++g) { auto& k = gearParams[(size_t) g]; slots[(size_t) (rackSlot + g)] = std::make_unique<CircuitSlot> (rackSlot + g, CircuitSlot::rackKind, std::vector<KnobParameter*> (k.begin(), k.end()), gearOn[(size_t) g]); }
    for (auto& q : slots) { q->onChange = [this] { sendChangeMessage(); }; q->onLatency = [this] { tellLatency(); }; q->onRename = [this] { updateHostDisplay (ChangeDetails().withParameterInfoChanged (true)); }; }
    for (int i = 0; i < numPlugins; ++i) { const juce::String id (effectNames[plugin1Fx + i]); pluginOn[(size_t) i] = raw (id); pluginMix[(size_t) i] = raw (id + "Mix"); }
    pf = { raw ("ampFeedback"), raw ("ampFeedbackDistance"), raw ("ampFeedbackAmount") };
    amp().engine.lineFrequency = params.getRawParameterValue ("lineFrequency");
    amp().engine.variac = params.getRawParameterValue ("variac");
    amp().onNew = [this] (const Schematic& s) { if (! s.stereo()) joinMics(); if (s.cab >= 0 && s.cab < (int) cabinetPresets().size() && cabinetPreset() >= 0) setCabinet (cabinetPresets()[(size_t) s.cab].spec); if (s.stereo()) splitMics(); amp().engine.setCabinet (cabSettings().cab); };        // never replaces a cabinet of your own
    amp().cabinetNow = [this] { return cabinetPreset(); };
    cab.useCurve (0);
    startTimerHz (30);
    amp().setSchematic (factoryAmps().front().amp, CircuitSlot::newAmp); compressor().setSchematic (factoryUnit (compressorFx), CircuitSlot::newAmp);
}

const std::vector<SolderProcessor::Factory>& SolderProcessor::library (CircuitSlot::Kind kind)
{
    auto collect = [] (CircuitSlot::Kind wanted)
    {
        std::vector<std::pair<juce::String, Factory>> v;
        for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
        {
            const juce::String file (BinaryData::getNamedResourceOriginalFilename (BinaryData::namedResourceList[i]));
            if (! file.endsWith (".solder")) continue;
            int size = 0; const char* d = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size);
            Factory a; std::string err;
            if (Schematic::fromText (std::string (d, (size_t) size), a.amp, err)) { if ((a.amp.pedal ? CircuitSlot::pedalKind : a.amp.rack ? CircuitSlot::rackKind : CircuitSlot::ampKind) != wanted) continue; a.name = juce::String::fromUTF8 (a.amp.title.c_str()); v.push_back ({ file, a }); }
            else jassertfalse;
        }
        std::sort (v.begin(), v.end(), [] (auto& a, auto& b) { return a.first < b.first; });
        if (wanted == CircuitSlot::pedalKind) std::stable_partition (v.begin(), v.end(), [] (auto& p) { return p.second.name != "Starter pedal"; });      // last, where the pedal menu expects it: new pedals start from it, and it isn't listed
        std::vector<Factory> r; for (auto& p : v) r.push_back (p.second);
        return r;
    };
    static const auto amps = collect (CircuitSlot::ampKind), boxes = collect (CircuitSlot::pedalKind), gear = collect (CircuitSlot::rackKind);
    return kind == CircuitSlot::pedalKind ? boxes : kind == CircuitSlot::rackKind ? gear : amps;
}
const std::vector<SolderProcessor::Factory>& SolderProcessor::factoryAmps() { return library (CircuitSlot::ampKind); }
const std::vector<const Schematic*>& SolderProcessor::originals() { static const auto all = [] { std::vector<const Schematic*> v; for (auto& f : factoryAmps()) v.push_back (&f.amp); return v; }(); return all; }
const std::vector<Mod>& SolderProcessor::mods() { static const auto all = [] { std::vector<Mod> v; std::string err; if (! parseMods (std::string (BinaryData::mods_txt, (size_t) BinaryData::mods_txtSize), v, err)) jassertfalse; return v; }(); return all; }
const std::vector<SolderProcessor::Factory>& SolderProcessor::factoryPedals() { return library (CircuitSlot::pedalKind); }
const std::vector<SolderProcessor::Factory>& SolderProcessor::factoryRack() { return library (CircuitSlot::rackKind); }
int SolderProcessor::effectFor (const Schematic& s)
{
    static const std::pair<const char*, int> names[] = { { "1176", compressorFx }, { "LA-2A", levelerFx }, { "EQP-1", equalizerFx }, { "Fairchild", limiterFx } }; for (auto& [n, fx] : names) if (s.title.find (n) != std::string::npos) return fx;
    for (auto& p : s.parts) if (p.type == PartType::Tape) return tapeFx; return compressorFx;
}
const std::vector<SolderProcessor::Factory>& SolderProcessor::factoryUnits (int effect)
{
    static const auto lists = [] { std::array<std::vector<Factory>, 3> v; for (auto& f : factoryRack()) { const int fx = effectFor (f.amp); v[fx == tapeFx ? 2 : fx == equalizerFx ? 1 : 0].push_back (f); } return v; }();
    return lists[effect == tapeFx ? 2 : effect == equalizerFx ? 1 : 0];
}
const Schematic& SolderProcessor::factoryUnit (int effect) { auto& all = factoryUnits (effect); for (auto& f : all) if (effectFor (f.amp) == effect) return f.amp; return all.front().amp; }

juce::File SolderProcessor::userFolder (CircuitSlot::Kind k) { return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (k == CircuitSlot::pedalKind ? "Solder Pedals" : k == CircuitSlot::rackKind ? "Solder Rack" : "Solder Amps"); }
int SolderProcessor::chainLatency() { int l = pedalsOnly ? 0 : amp().latency(); for (int i = 0; i < numPedals; ++i) l += pedal (i).latency(); if (! pedalsOnly) for (int fx = plugin1Fx; fx < numEffects; ++fx) if (inRack (fx)) l += plugin (fx).latency(); return l; }

void SolderProcessor::setFocus (int i)
{
    i = juce::jlimit (0, numSlots - 1, i); if (! slot (i).loaded()) i = 0; if (i == focus) return;
    edit().engine.probeNode = 0; focus = i; sendChangeMessage();
}

void SolderProcessor::swapPedals (int a, int b)
{
    struct Copy { bool there; Schematic s; juce::File f; bool m, on; }; auto take = [this] (int i) { auto& p = pedal (i); return Copy { p.loaded(), p.loaded() ? p.schematicWithKnobs() : Schematic(), p.file, p.modified, p.isOn() }; };
    auto put = [this] (int i, const Copy& c) { auto& p = pedal (i); if (! c.there) { p.clear(); return; } p.setSchematic (c.s, CircuitSlot::newAmp); p.clearHistory(); p.file = c.f; p.modified = c.m; p.on->setValueNotifyingHost (c.on ? 1.0f : 0.0f); };
    const auto x = take (a), y = take (b); put (a, y); put (b, x); if (focus == a + 1) focus = b + 1; else if (focus == b + 1) focus = a + 1; sendChangeMessage();
}

bool SolderProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    const auto m = juce::AudioChannelSet::mono(), s = juce::AudioChannelSet::stereo();
    return (in == m && (out == m || out == s)) || (in == s && out == s);
}

void SolderProcessor::prepareToPlay (double rate, int block)
{
    amp().engine.setCabinet (cabSettings().cab); hostRate = rate; hostBlock = block; offline = isNonRealtime(); for (auto& q : slots) q->prepare (rate, block, qualityFor (*q)); meter.reset(); preparedAt = juce::Time::getMillisecondCounter();
    work.setSize (2, block); side.setSize (3, block); dry.setSize (2, block); for (auto& q : past) std::fill (q.begin(), q.end(), 0.0f); bypassed = pBypass->load() > 0.5f ? 1.0f : 0.0f; nam.prepare (rate, block);
    cab.prepare ({ rate, (juce::uint32) block, 2 }, cabSettings()); eq.prepare (rate); for (auto& q : plugins) q.prepare (rate, block, offline); samplesPlayed = 0; feedback.prepare (rate); delay.prepare (rate); reverb.prepare (rate);
    hush = false; silent = false; hushGain = 1;        // everything has just been built
    guitarStage.prepare (rate, guitarSpec(), guitarOn()); level.prepare (rate); inGain.reset (rate, 0.02); outGain.reset (rate, 0.02); cabGain.reset (rate, 0.02); cabGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pCabLevel->load())); cabMix = pCab->load() > 0.5f ? 1.0f : 0.0f;
    inGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pIn->load())); outGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOut->load() - 6.0f));
    if (juce::MessageManager::existsAndIsCurrentThread()) for (auto& q : slots) q->engine.finishNow();        // so the delay reported below is this circuit's, also for the first render
    tellLatency(); if (offline) threads.stop(); else threads.prepare (rate, block);
}

std::vector<SolderProcessor::Step> SolderProcessor::steps() const
{
    // The least audible first: two halves of the amp, then a lower rate for the amp, which takes most of the time, then for the pedals too
    std::vector<Step> v { {} }; const int choice = (int) pQuality->load(), halvings = hostRate > 0 ? AmpEngine::maxHalvings (choice, hostRate) : 0;
    auto next = [&v] (float cost) -> Step& { v.back().cost = cost; Step s = v.back(); s.cost = 1; v.push_back (s); return v.back(); };
    if (pSplit->load() < 0.5f && slots[0]->canSplit()) next (1.5f).split = true;
    bool boxes = false; for (int i = 1; i <= numPedals; ++i) boxes = boxes || (slots[(size_t) i]->loaded() && slots[(size_t) i]->isOn());
    for (int h = 1; h <= halvings; ++h) { next (1.8f).amp = h; if (boxes) next (1.3f).pedals = h; else v.back().pedals = h; }
    return v;
}

SimQuality SolderProcessor::qualityFor (const CircuitSlot& c) const
{
    if (c.isRack()) return { SimQuality::hostRate, false, 0, false };
    if (forced && ! c.isPedal()) { auto q = *forced; q.guitar = guitarOn(); return q; }
    SimQuality q { (int) pQuality->load(), pSplit->load() > 0.5f && ! c.isPedal(), 0, guitarOn() }; const int mode = modes->get(); if (mode == QualityMode::best || isNonRealtime() || hostRate <= 0) return q;
    if (mode == QualityMode::normal)
    {
        if (! c.isPedal()) q.split = true; const double top = hostRate * AmpEngine::factorFor (q.oversampling, hostRate);
        while (q.halvings < AmpEngine::maxHalvings (q.oversampling, hostRate) && top / (2 << q.halvings) >= 88000) ++q.halvings; return q;
    }
    if (mode == QualityMode::automatic && autoQuality.current() == 0) return q;
    const auto all = steps(); const auto& s = mode == QualityMode::eco ? all.back() : all[juce::jmin (all.size() - 1, (size_t) autoQuality.current())];
    if (! c.isPedal()) q.split = q.split || s.split; q.halvings = c.isPedal() ? s.pedals : s.amp; return q;
}

void SolderProcessor::setQualityMode (int m) { modes->set (m); autoQuality.restart(); for (auto& s : slots) s->engine.setQuality (qualityFor (*s)); }
float SolderProcessor::slowestBlock() const noexcept { return *std::max_element (recent.begin(), recent.end()); }

void SolderProcessor::followLoad()
{
    if (const auto box = cabSettings().cab; box == lastBox) amp().engine.setCabinet (box); else lastBox = box;        // once it holds still: dragging a size doesn't rebuild the amp at every step
    modes->refresh(); const auto now = juce::Time::getMillisecondCounter(); const double dt = juce::jlimit (0.0, 1.0, (now - std::exchange (lastTick, now)) * 0.001);
    auto r = meter.taken(); recent[recentPos] = r.slowest; recentPos = (recentPos + 1) % recent.size();
    const bool sound = playing.exchange (0) > 0.003f, starting = now - preparedAt.load() < 1500; bool busy = now - preparedAt.load() < 500; for (auto& s : slots) busy = busy || (s->loaded() && s->engine.isBuilding());
    if (amp().drawing != playedWith) { playedWith = amp().drawing; autoQuality.restart(); r.high = r.blocks = 0; r.slowest = 0; }        // another amp starts at its best: these blocks were the old one's
    const auto all = steps(); std::vector<float> costs; for (size_t i = 0; i + 1 < all.size(); ++i) costs.push_back (all[i].cost);
    if (qualityMode() == QualityMode::automatic) autoQuality.update (dt, r, sound, busy, costs); else autoQuality.restart();
    for (auto& s : slots) if (s->loaded()) s->engine.setQuality (qualityFor (*s));

    int lost = r.late; if (deviceDropouts) { const int d = deviceDropouts(); if (d >= 0) { lost = lastDevice < 0 ? 0 : juce::jmax (0, d - lastDevice); lastDevice = d; } }
    if (lost == 0 || starting || isNonRealtime()) return;
    const bool ours = slowestBlock() > LoadMeter::limit;
    DropoutCause c; c.lowPower = inLowPowerMode(); c.interrupted = r.late > 0 ? r.interrupted * 2 > r.late : ! ours; c.mode = qualityMode(); c.buffer = hostBlock; c.rate = hostRate; c.ownBuffer = deviceDropouts != nullptr;
    c.reducible = ! (qualityFor (amp()) == [&] { SimQuality q = qualityFor (amp()); q.split = q.split || all.back().split; q.halvings = all.back().amp; return q; }());
    if (drops.count == 0 || now - drops.last > 3000 || ! c.interrupted) drops.reason = c.text();
    drops.count += lost; drops.last = now;
}

bool SolderProcessor::compare (const float* in, float* m, float* mod, int n, int delay) noexcept
{
    // A NAM model playing next to the circuit: one, the other, or what's left when they're subtracted
    const int listen = nam.listen.load(); const bool have = nam.process (in, mod, n, voltsAtFullScale, delay), ownCab = nam.cabInside.load();
    if (have && ! ownCab) nam.match (m, mod, n);
    const float wantC = have && listen == NamPlayer::model ? 0.0f : 1.0f, wantN = ! have || listen == NamPlayer::circuit ? 0.0f : listen == NamPlayer::model ? nam.gain (listen) : -nam.gain (listen), ramp = 1.0f / (float) (getSampleRate() * 0.008);
    if (! have && mixC == 1 && mixN == 0) return false;
    for (int i = 0; i < n; ++i) { mixC += juce::jlimit (-ramp, ramp, wantC - mixC); mixN += (wantN - mixN) * juce::jmin (1.0f, ramp * 3); const float c = m[i] * mixC, x = have ? mod[i] * mixN : 0.0f; m[i] = ownCab ? c : c + x; mod[i] = ownCab ? x : 0.0f; }
    return have && ownCab;          // then the model's part is still in mod, to be added after our cabinet
}

GuitarSpec SolderProcessor::guitarSpec() const noexcept
{
    GuitarSpec g; g.mine = juce::roundToInt (pg.mine->load()); g.input = juce::roundToInt (pg.input->load()); g.myCable = pg.myCable->load(); g.pickup = juce::roundToInt (pg.pickup->load()); g.cable = pg.cable->load(); g.volume = pg.volume->load() * 0.1; g.tone = pg.tone->load() * 0.1; return g;
}
int SolderProcessor::pluggedInto() const { for (int i = 1; i <= numPedals; ++i) if (slots[(size_t) i]->loaded() && slots[(size_t) i]->isOn()) return i; return 0; }

static juce::PropertiesFile::Options plainFile() { juce::PropertiesFile::Options o; o.millisecondsBeforeSaving = -1; return o; }
void SolderProcessor::rememberSetup() { QualityMode::file().getParentDirectory().createDirectory(); juce::PropertiesFile f (QualityMode::file(), plainFile()); for (auto* id : { "myPickup", "myCable", "myInput" }) f.setValue (id, get (id)); f.save(); }
void SolderProcessor::recallSetup() { if (! QualityMode::file().existsAsFile()) return; juce::PropertiesFile f (QualityMode::file(), plainFile()); for (auto* id : { "myPickup", "myCable", "myInput" }) if (f.containsKey (id)) set (id, (float) f.getDoubleValue (id)); }

static int delayOf (CircuitSlot& q) noexcept { const auto* now = q.engine.live(); return q.loaded() && now != nullptr ? now->latencySamples() : 0; }       // only for the thread that plays it
static constexpr int smallestPiece = 16;

/** The guitar through the cable and the pedals, ending at the amp's input. */
void SolderProcessor::playPedals (float* x, int at, int n, GuitarPlug& ampPlug) noexcept
{
    // Up to here this is what the strings do. From here on it's the voltage at the end of the cable
    guitarStage.process (x, n, guitarSpec(), guitarOn()); const int first = guitarOn() ? pluggedInto() : -1; auto plug = [&] (int i) { return GuitarPlug { guitarStage.spec(), guitarStage.version(), i == first }; };
    ampPlug = plug (0); for (int i = 1; i <= numPedals; ++i) slots[(size_t) i]->engine.plug = plug (i);
    float *guitar = side.getWritePointer (0, at), *mod = side.getWritePointer (1, at), *ampIn = side.getWritePointer (2, at); juce::FloatVectorOperations::copy (guitar, x, n);
    for (int i = 0; i < numPedals; ++i) pedal (i).processPedal (x, n, voltsAtFullScale);
    if (passage.region == NamPlayer::pedals) compare (guitar, x, mod, n, passage.late);
    for (int i = 0; i < n; ++i) { x[i] = juce::jlimit (-100.0f, 100.0f, x[i]); waves.put (3, at + i, x[i] * voltsAtFullScale); }
    juce::FloatVectorOperations::copy (ampIn, x, n);
}

/** In place. An amp with two outputs keeps them apart up to the speakers, except next to a NAM model of it, which has only one. Returns whether it did. */
bool SolderProcessor::playAmp (float* x, float* right, int n) noexcept { return amp().engine.process (x, x, n, voltsAtFullScale, mixAmp || (passage.region != NamPlayer::pedals && nam.ready.load()) ? nullptr : right); }

void SolderProcessor::playFront (int k) noexcept
{
    if (auto& w = passage; ! w.ring) playPedals (work.getWritePointer (0, w.from (k)), w.from (k), w.size (k), w.pieces[(size_t) k].plug);
}

void SolderProcessor::playMiddle (int k) noexcept
{
    auto& w = passage; auto& p = w.pieces[(size_t) k]; const int at = w.from (k), n = w.size (k); float *m = work.getWritePointer (0, at), *r = work.getWritePointer (1, at); p.two = false;
    if (! w.ring) { amp().engine.plug = p.plug; p.two = playAmp (m, r, n); }
    else for (int from = 0, some = 0; from < n; from += some)
    {
        // With amp feedback the pedals and the amp take turns, in even shorter pieces: the amp's sound has to be back at the guitar for the next one
        some = juce::jmin (n - from, AmpFeedback::piece); float *x = m + from, *y = r + from; if (const auto* now = amp().engine.live(); now != nullptr && (now->drawing != rang || amp().engine.swapping())) { rang = now->drawing; feedback.letGo(); }
        feedback.add (x, some, w.near, w.late + delayOf (amp()), w.free); playPedals (x, at + from, some, amp().engine.plug);
        const bool apart = playAmp (x, y, some); if (apart && ! p.two && from > 0) juce::FloatVectorOperations::copy (r, m, from); else if (p.two && ! apart) juce::FloatVectorOperations::copy (y, x, some);
        p.two = p.two || apart; const auto* now = amp().engine.live(); feedback.hear (x, apart ? y : nullptr, some, now != nullptr ? 1 / now->outputGain() : 1.0f);      // the level is for the listener: the amp in the room is as loud as ever
    }
    float* mod = side.getWritePointer (1, at); p.ownCab = w.region != NamPlayer::pedals && compare (side.getReadPointer (w.region == NamPlayer::rig ? 0 : 2, at), m, mod, n, delayOf (amp()) + (w.region == NamPlayer::rig ? w.late : 0));
    for (int i = 0; i < n; ++i) waves.put (1, at + i, m[i] + (p.ownCab ? mod[i] : 0.0f));
    if (! p.two) juce::FloatVectorOperations::copy (r, m, n);
}

void SolderProcessor::playRest (int k) noexcept
{
    auto& w = passage; const auto& p = w.pieces[(size_t) k]; const int at = w.from (k), n = w.size (k); float *left = work.getWritePointer (0, at), *right = work.getWritePointer (1, at), *mod = side.getWritePointer (1, at); juce::AudioBuffer<float> out (work.getArrayOfWritePointers(), 2, at, n);
    cabGain.setTargetValue (juce::Decibels::decibelsToGain (pCabLevel->load()));
    if (const bool on = pCab->load() > 0.5f; on || cabMix > 0)
    {
        float *a = side.getWritePointer (2, at), *c = side.getWritePointer (0, at); juce::FloatVectorOperations::copy (a, left, n); juce::FloatVectorOperations::copy (c, right, n); cab.process (a, p.two ? c : nullptr, out, n, mix(), pLow->load(), pHigh->load(), pc.inRoom->load() > 0.5f);
        // Switching it fades between the speaker's sound and the amp's own, still in a and c
        const float step = (float) (1.0 / (0.01 * getSampleRate()));
        for (int i = 0; i < n; ++i) { const float g = cabGain.getNextValue(); cabMix = juce::jlimit (0.0f, 1.0f, cabMix + (on ? step : -step)); left[i] = a[i] + cabMix * (left[i] * g - a[i]); right[i] = c[i] + cabMix * (right[i] * g - c[i]); }
    }
    else { cab.rest(); cabGain.setCurrentAndTargetValue (cabGain.getTargetValue()); }
    if (p.ownCab)                        // the model already has a cabinet in it: matched and mixed after ours
    {
        if (w.match && nam.listen.load() == NamPlayer::circuit) nam.match (left, mod, n);
        for (auto* d : { left, right }) juce::FloatVectorOperations::add (d, mod, n);
    }
    auto tap = [&] (int ch) { for (int c = 0; c < 2; ++c) { const float* d = out.getReadPointer (c); for (int i = 0; i < n; ++i) eqWaves.put (ch + c, at + i, d[i]); } };
    tap (0); eq.process (left, right, n, w.points, eqOn(), pEqLevel->load()); tap (2);
    if (hushGain == 0 && hush.load (std::memory_order_relaxed)) { restGear(); delay.rest(); reverb.rest(); rackPlaying = rackOrder.load(); }       // the last rig's echoes don't ring on into the next one
    else playRack (left, right, n, w.echo, w.space, w.start + at);
    for (int i = 0; i < n; ++i)
    {
        hushGain = juce::jlimit (0.0f, 1.0f, hushGain + (hush.load (std::memory_order_relaxed) ? -w.hushStep : w.hushStep)); const float g = outGain.getNextValue() * hushGain;
        for (auto* d : { left, right }) { d[i] *= g; w.top = juce::jmax (w.top, std::abs (d[i])); }
        waves.put (2, at + i, 0.5f * (left[i] + right[i]));
    }
}

bool SolderProcessor::rackBusy (const DelaySettings& echo, const ReverbSettings& space) noexcept { return gearPlaying() || anyPluginPlaying() || echo.on || space.on || delay.isRinging() || reverb.isRinging(); }

void SolderProcessor::processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    const int total = b.getNumSamples(), inCh = getTotalNumInputChannels(), outCh = getTotalNumOutputChannels();
    if (total == 0 || work.getNumSamples() == 0) return;
    if (isNonRealtime() != offline)        // a render starts or ends without the host preparing us again. Offline there's time to wait for the full simulation
    {
        offline = isNonRealtime();
        if (offline) for (auto& q : slots) if (q->loaded()) { q->pullKnobs(); q->engine.prepare (hostRate, hostBlock, qualityFor (*q)); }
    }
    meter.begin(); const juce::ScopeGuard timed { [&] { if (offline) return; bool switching = false; for (auto& q : slots) switching = switching || q->engine.changing(); meter.end (total, hostRate, switching); } };
    const float wantBypass = pBypass->load() > 0.5f ? 1.0f : 0.0f, bypassStep = (float) (1.0 / (0.01 * getSampleRate())); const int late0 = juce::jlimit (0, longestDelay - 1, told.load());
    for (auto& q : slots) q->pullKnobs();
    inGain.setTargetValue (juce::Decibels::decibelsToGain (pIn->load())); outGain.setTargetValue (juce::Decibels::decibelsToGain (pOut->load() - 6.0f));

    if (autoLevelOn() != levelling) { levelling = ! levelling; if (levelling) level.start (inGain.getCurrentValue()); else { inGain.setCurrentAndTargetValue (level.gain()); inGain.setTargetValue (juce::Decibels::decibelsToGain (pIn->load())); } }      // no jump either way

    tuner.listen (b, inCh, total);
    passage.hushStep = (float) (1.0 / (0.012 * getSampleRate())); const juce::ScopeGuard faded { [&] { silent = hushGain == 0 || (hush.load() && bypassed == 1.0f); } };
    float pkIn = 0, pkOut = 0, pkRaw = 0; passage.points = eqBands(); passage.top = 0;
    { double bpm = 0; juce::Optional<juce::AudioPlayHead::PositionInfo> there; if (auto* h = getPlayHead()) if (there = h->getPosition(); there) if (const auto t = there->getBpm(); t && std::isfinite (*t) && *t > 1) bpm = *t; hostTempo = bpm;
      // Without a host, plugins that follow the song get one that just runs, at the delay's tempo
      auto& c = passage.clock; c.rate = hostRate > 0 ? hostRate : 48000; if (there) c.at = *there; else { const double s = (double) samplesPlayed / c.rate; c.at = {}; c.at.setTimeInSamples (samplesPlayed); c.at.setTimeInSeconds (s); c.at.setPpqPosition (s * tempo() / 60); c.at.setTimeSignature (juce::AudioPlayHead::TimeSignature()); c.at.setIsPlaying (true); } if (bpm == 0) c.at.setBpm (tempo()); samplesPlayed += total; } passage.echo = delaySettings(); passage.space = reverbSettings();
    for (int pos = 0; pos < total;)
    {
        const int n = juce::jmin (total - pos, work.getNumSamples());
        float* m = work.getWritePointer (0);
        for (int c = 0; c < 2; ++c) { const float* x = b.getReadPointer (juce::jmin (c, inCh - 1), pos); float* d = dry.getWritePointer (c); auto& q = past[(size_t) c]; for (int i = 0; i < n; ++i) { const int at = (pastPos + i) & (longestDelay - 1); q[(size_t) at] = x[i]; d[i] = q[(size_t) ((at - late0) & (longestDelay - 1))]; } } pastPos = (pastPos + n) & (longestDelay - 1);
        if (wantBypass == 1.0f && bypassed == 1.0f) { feedback.rest(); cab.rest(); eq.rest(); restGear(); delay.rest(); reverb.rest(); for (int c = 0; c < outCh; ++c) b.copyFrom (c, pos, dry, juce::jmin (c, 1), 0, n); pos += n; continue; }
        juce::FloatVectorOperations::copy (m, b.getReadPointer (0, pos), n);
        if (inCh > 1) { juce::FloatVectorOperations::add (m, b.getReadPointer (1, pos), n); juce::FloatVectorOperations::multiply (m, 0.5f, n); }
        for (int i = 0; i < n; ++i) { const float x = std::isfinite (m[i]) ? m[i] : 0.0f; pkRaw = juce::jmax (pkRaw, std::abs (x)); m[i] = levelling ? level.process (juce::jlimit (-16.0f, 16.0f, x), autoVolts / voltsAtFullScale) : juce::jlimit (-16.0f, 16.0f, x * inGain.getNextValue()); pkIn = juce::jmax (pkIn, std::abs (m[i])); waves.put (0, i, m[i] * voltsAtFullScale); }
        auto& w = passage; w.n = n; w.start = pos; w.region = nam.region.load(); w.late = 0; for (int i = 0; i < numPedals; ++i) w.late += delayOf (pedal (i));
        w.near = feedbackSettings(); w.ring = ! pedalsOnly && feedback.active (w.near); w.free = wantBypass == 0 && ! hush.load (std::memory_order_relaxed) && (offline || ! tuner.on.load());
        // On three cores when there's something to share out. Not in a render, which has the time and should never change, and not with a NAM model that has
        // a cabinet in it: what it's matched to is known only after our cabinet
        bool boxes = false; for (int i = 0; i < numPedals; ++i) boxes = boxes || (pedal (i).loaded() && pedal (i).playing()); w.match = w.region != NamPlayer::pedals && nam.ready.load() && nam.cabInside.load();
        const int least = anyPluginPlaying() ? 2 * smallestPiece : smallestPiece;        // plugins aren't made for blocks as short as that
        const bool share = threads.ready() && ! offline && ! pedalsOnly && sharing.load() != whole && ! w.match && n >= 2 * least && ((boxes && ! w.ring) || rackBusy (w.echo, w.space));
        w.piece = share ? juce::jmax (least, (n + 16 * StageThreads::mostPieces - 1) / (16 * StageThreads::mostPieces) * 16) : n; const int pieces = (n + w.piece - 1) / w.piece; for (auto& q : slots) q->engine.whole = n;
        if (pedalsOnly) { playFront (0); for (int i = 0; i < n; ++i) pkOut = juce::jmax (pkOut, std::abs (m[i])); for (int c = 0; c < outCh; ++c) b.copyFrom (c, pos, m, n); pos += n; continue; }
        auto stage = [this] (int which, int k) { if (which == StageThreads::pedals) playFront (k); else if (which == StageThreads::amp) playMiddle (k); else playRest (k); };
        if (pieces > 1 && sharing.load() == cores) threads.play (pieces, boxes && ! w.ring, stage); else for (int k = 0; k < pieces; ++k) for (int i = 0; i < StageThreads::numStages; ++i) stage (i, k);
        eqWaves.advance (n);
        waves.advance (n);
        if (outCh == 1) { b.copyFrom (0, pos, work.getReadPointer (0), n, 0.5f); b.addFrom (0, pos, work.getReadPointer (1), n, 0.5f); }
        else for (int c = 0; c < outCh; ++c) b.copyFrom (c, pos, work, juce::jmin (c, 1), 0, n);
        if (wantBypass > 0 || bypassed > 0) for (int i = 0; i < n; ++i) { bypassed += juce::jlimit (-bypassStep, bypassStep, wantBypass - bypassed); for (int c = 0; c < outCh; ++c) { auto* o = b.getWritePointer (c, pos); o[i] += bypassed * (dry.getSample (juce::jmin (c, 1), i) - o[i]); } }
        pos += n;
    }
    pkOut = juce::jmax (pkOut, passage.top) * tuner.mute (b, outCh, total, hostRate, offline);        // after everything, bypass included
    auto hold = [] (std::atomic<float>& a, float v) { if (v > a.load (std::memory_order_relaxed)) a.store (v, std::memory_order_relaxed); };
    feedbackNow = feedback.strength(); hold (playing, pkIn); hold (inPeak, pkIn); hold (rawPeak, pkRaw); autoGain = level.gain(); autoLearning = levelling && level.learning(); hold (outPeak, pkOut);
}

// The effects rack
juce::uint64 SolderProcessor::pack (const std::vector<int>& v) { juce::uint64 r = 0; for (size_t i = v.size(); i-- > 0;) r = r << 4 | (juce::uint64) (v[i] + 1); return r; }
std::vector<int> SolderProcessor::unpack (juce::uint64 r) { std::vector<int> v; for (; r != 0; r >>= 4) v.push_back ((int) (r & 15) - 1); return v; }
juce::String SolderProcessor::rackText() const { juce::StringArray a; for (int fx : rack()) a.add (effectNames[fx]); return a.isEmpty() ? juce::String ("empty") : a.joinIntoString (" "); }
void SolderProcessor::setRack (const std::vector<int>& v) { rackOrder = pack (v); sendChangeMessage(); }
void SolderProcessor::addToRack (int fx, int at)
{
    auto v = rack(); if (inRack (fx) || (isPlugin (fx) && ! plugin (fx).loaded())) return; v.insert (v.begin() + juce::jlimit (0, (int) v.size(), at), fx);
    if (slotOf (fx) >= 0 && ! gear (fx).loaded()) { auto& was = putAside[(size_t) fx]; gear (fx).setSchematic (was.parts.empty() ? factoryUnit (fx) : was, CircuitSlot::newAmp); gear (fx).clearHistory(); }
    set (effectNames[fx], 1); setRack (v);
}
void SolderProcessor::takeFromRack (int fx)
{
    auto v = rack(); if (! inRack (fx)) return; v.erase (std::find (v.begin(), v.end(), fx)); setRack (v); if (! isPlugin (fx)) set (effectNames[fx], 0); else { pluginAside = plugin (fx).saved(); plugin (fx).clear(); tellLatency(); }
    if (slotOf (fx) >= 0) { if (focus == slotOf (fx)) setFocus (0); putAside[(size_t) fx] = gear (fx).schematicWithKnobs(); gear (fx).clear(); }
}
juce::Result SolderProcessor::usePlugin (const juce::PluginDescription& d, int fx)
{
    const bool fresh = ! isPlugin (fx) || ! inRack (fx); if (fresh && ! isPlugin (fx)) fx = freePlugin(); if (fx < 0) return juce::Result::fail ("The rack has room for " + juce::String ((int) numPlugins) + " plugins. Take one out first.");
    auto& p = plugin (fx); if (const auto r = p.load (d); r.failed()) return r;
    if (const auto x = juce::parseXML (pluginAside.about); x != nullptr) if (juce::PluginDescription was; was.loadFromXml (*x) && was.uniqueId == d.uniqueId && was.name == d.name) p.restore (std::exchange (pluginAside, {}));        // the one taken out last comes back as it was
    if (fresh) { set (juce::String (effectNames[fx]) + "Mix", 100); set (effectNames[fx], 1); addToRack (fx, numEffects); } tellLatency(); sendChangeMessage(); return juce::Result::ok();
}
/** What a plugin changes by itself: its settings, which the host should know are worth saving, and how late it is. */
void SolderProcessor::followPlugins()
{
    bool changed = false; for (auto& p : plugins) changed = p.follow() || changed; if (changed) updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
    if (int l = 0; pluginLag != (l = [this] { int n = 0; for (int fx = plugin1Fx; fx < numEffects; ++fx) if (inRack (fx)) n += plugin (fx).latency(); return n; }())) { pluginLag = l; tellLatency(); }
}
void SolderProcessor::moveInRack (int fx, int to) { auto v = rack(); const auto was = v; const auto it = std::find (v.begin(), v.end(), fx); if (it == v.end()) return; v.erase (it); v.insert (v.begin() + juce::jlimit (0, (int) v.size(), to), fx); if (v != was) setRack (v); }

void SolderProcessor::playRack (float* l, float* r, int n, const DelaySettings& echo, const ReverbSettings& space, int at) noexcept
{
    // Another order comes in while nothing is heard for a moment, unless nothing in the rack is making a sound anyway
    const auto wanted = rackOrder.load (std::memory_order_relaxed); auto has = [] (juce::uint64 q, int fx) { for (; q != 0; q >>= 4) if ((int) (q & 15) == fx + 1) return true; return false; };
    if (rackPlaying != wanted && (rackGain == 0 || ! rackBusy (echo, space)))
    {
        for (int i = rackSlot; i < numSlots; ++i) if (! has (wanted, effectIn (i))) slot (i).restRack(); if (! has (wanted, delayFx)) delay.rest(); if (! has (wanted, reverbFx)) reverb.rest(); rackPlaying = wanted;
    }
    // The fade is in front of every unit too: a jump there would come back as a click in the next echo
    const float want = rackPlaying == wanted ? 1.0f : 0.0f, from = rackGain, step = (float) (1.0 / (0.012 * getSampleRate())) * (want > 0 ? 1.0f : -1.0f);
    auto fade = [&] { if (from == 1 && want == 1) return; float k = from; for (int i = 0; i < n; ++i) { k = juce::jlimit (0.0f, 1.0f, k + step); l[i] *= k; r[i] *= k; } rackGain = k; };
    for (auto q = rackPlaying; q != 0; q >>= 4) { fade(); switch (const int fx = (int) (q & 15) - 1) { case delayFx: delay.process (l, r, n, echo); break; case reverbFx: reverb.process (l, r, n, space); break; case plugin1Fx: case plugin1Fx + 1: case plugin1Fx + 2: case plugin1Fx + 3: { const auto i = (size_t) (fx - plugin1Fx); plugins[i].process (l, r, n, pluginOn[i]->load() > 0.5f, pluginMix[i]->load() * 0.01f, passage.clock, at, offline); break; }
        default: gear (fx).processRack (l, r, n, rackVolts); break; } }
    fade();
}

void SolderProcessor::getStateInformation (juce::MemoryBlock& mb)
{
    auto t = stateTree(); if (rig.isNotEmpty()) { t.setProperty ("rig", rig, nullptr); t.setProperty ("rigName", rigName, nullptr); t.setProperty ("rigEdited", rigChanged(), nullptr); }
    if (auto xml = t.createXml()) copyXmlToBinary (*xml, mb);
}

/** The parameters, and as properties everything else that makes the sound. */
juce::ValueTree SolderProcessor::stateTree()
{
    auto t = params.copyState(); for (auto* p : { "rig", "rigName", "rigEdited" }) t.removeProperty (p, nullptr);
    t.setProperty ("amp", juce::String::fromUTF8 (amp().schematicWithKnobs().toText().c_str()), nullptr);
    t.setProperty ("ampFile", amp().file.getFullPathName(), nullptr); t.setProperty ("ampModified", amp().modified, nullptr);
    for (int i = 0; i < numPedals; ++i) if (pedal (i).loaded()) { const juce::String k = "pedal" + juce::String (i + 1); t.setProperty (k, juce::String::fromUTF8 (pedal (i).schematicWithKnobs().toText().c_str()), nullptr); t.setProperty (k + "File", pedal (i).file.getFullPathName(), nullptr); t.setProperty (k + "Modified", pedal (i).modified, nullptr); }
    t.setProperty ("cabBuiltIn", cab.curveIndex(), nullptr); t.setProperty ("roomPair", swappedPair.load() ? "right first" : "left first", nullptr);
    if (nam.loaded()) { juce::MemoryOutputStream z; { juce::GZIPCompressorOutputStream gz (z, 9); gz << nam.json(); } t.setProperty ("namName", nam.info.name, nullptr); t.setProperty ("namFile", nam.info.file.getFullPathName(), nullptr); t.setProperty ("namData", juce::Base64::toBase64 (z.getData(), z.getDataSize()), nullptr); t.setProperty ("namLite", nam.isLite(), nullptr); t.setProperty ("namRegion", nam.region.load(), nullptr); }
    if (cab.curveIndex() < 0) { t.setProperty ("cabName", cab.irName(), nullptr); t.setProperty ("cabData", juce::Base64::toBase64 (cab.fileData().getData(), cab.fileData().getSize()), nullptr); }
    t.setProperty ("rack", rackText(), nullptr); for (int i = rackSlot; i < numSlots; ++i) if (auto& c = slot (i); c.loaded()) { const juce::String k (effectNames[effectIn (i)]); t.setProperty (k, juce::String::fromUTF8 (c.schematicWithKnobs().toText().c_str()), nullptr); t.setProperty (k + "File", c.file.getFullPathName(), nullptr); t.setProperty (k + "Modified", c.modified, nullptr); }
    for (int fx = plugin1Fx; fx < numEffects; ++fx) if (inRack (fx)) { const juce::String k (effectNames[fx]); const auto q = plugin (fx).saved(); t.setProperty (k, q.about, nullptr); t.setProperty (k + "Settings", q.settings, nullptr); }
    if (reverb.loaded()) { t.setProperty ("reverbIRName", reverb.name(), nullptr); t.setProperty ("reverbIRData", reverb.savedText(), nullptr); }
    return t;
}

void SolderProcessor::setStateInformation (const void* d, int size)
{
    auto xml = getXmlFromBinary (d, size);
    if (xml == nullptr) return;
    auto t = juce::ValueTree::fromXml (*xml);
    if (! t.hasType (params.state.getType())) return;
    const juce::String id = t["rig"], name = t["rigName"]; const bool edited = t["rigEdited"]; for (auto* p : { "rig", "rigName", "rigEdited" }) t.removeProperty (p, nullptr);
    restoreState (t); rig = id; rigName = name; rigEdited = edited; rigSound = sound(); before = {}; sendChangeMessage();
}

void SolderProcessor::restoreState (juce::ValueTree t)
{
    const juce::String ampText = t["amp"], cabData = t["cabData"], cabName = t["cabName"], namData = t["namData"], namName = t["namName"], namFile = t["namFile"], verbData = t["reverbIRData"], verbName = t["reverbIRName"]; const bool namLite = t["namLite"]; const int namRegion = t.getProperty ("namRegion", -1); const int bi = t.getProperty ("cabBuiltIn", 0);
    auto asFile = [&t] (const juce::String& k) { const auto p = t[juce::Identifier (k)].toString(); return juce::File::isAbsolutePath (p) ? juce::File (p) : juce::File(); };
    bool edited[numSlots] = { t["ampModified"] }; const juce::String order = t["rack"]; juce::String gearText[numGear]; juce::File gearPath[numGear]; for (int g = 0; g < numGear; ++g) { const juce::String k (effectNames[effectIn (rackSlot + g)]); gearText[g] = t[juce::Identifier (k)].toString(); gearPath[g] = asFile (k + "File"); edited[rackSlot + g] = t[juce::Identifier (k + "Modified")]; for (auto* e : { "", "File", "Modified" }) t.removeProperty (k + e, nullptr); } const auto ampPath = asFile ("ampFile"); juce::String text[numPedals]; juce::File path[numPedals]; for (int i = 0; i < numPedals; ++i) { const juce::String k = "pedal" + juce::String (i + 1); text[i] = t[juce::Identifier (k)].toString(); path[i] = asFile (k + "File"); t.removeProperty (k, nullptr); t.removeProperty (k + "File", nullptr); edited[i + 1] = t[juce::Identifier (k + "Modified")]; t.removeProperty (k + "Modified", nullptr); }
    RackPlugin::Saved others[numPlugins]; for (int i = 0; i < numPlugins; ++i) { const juce::String k (effectNames[plugin1Fx + i]); others[i] = { t[juce::Identifier (k)].toString(), t[juce::Identifier (k + "Settings")].toString() }; for (auto* e : { "", "Settings" }) t.removeProperty (k + e, nullptr); }
    // Up to 1.6.1 the room's stereo pair had left and right the wrong way round. A sound that was saved with it keeps it, until the pair is switched off
    { const auto pair = t.getChildWithProperty ("id", "roomStereo"); swappedPair = t["roomPair"].toString() != "left first" && pair.isValid() && (float) pair["value"] > 0.5f; }
    for (auto* p : { "amp", "ampFile", "ampModified", "cabBuiltIn", "roomPair", "cabName", "cabData", "reverbIRName", "reverbIRData", "rack", "namName", "namFile", "namData", "namLite", "namRegion" }) t.removeProperty (p, nullptr);
    Schematic s; std::string err;
    if (Schematic::fromText (ampText.toStdString(), s, err)) { for (auto& f : factoryAmps()) if (s.splitSignal.empty() && f.amp.title == s.title) { s.splitSignal = f.amp.splitSignal; s.splitSupply = f.amp.splitSupply; }        // saved before amps could be split
        amp().setSchematic (s, CircuitSlot::newAmp); amp().clearHistory(); } amp().file = ampPath;
    focus = 0; for (int i = 0; i < numPedals; ++i) { pedal (i).clear(); Schematic q; if (text[i].isNotEmpty() && Schematic::fromText (text[i].toStdString(), q, err)) { pedal (i).setSchematic (q, CircuitSlot::newAmp); pedal (i).clearHistory(); pedal (i).file = path[i]; } }
    // Before there was a rack, the delay came before the reverb: the same as the full rack with the compressor switched out
    {
        std::vector<int> v; for (auto& n : juce::StringArray::fromTokens (order, " ", "")) for (int fx = 0; fx < numEffects; ++fx) if (n == effectNames[fx] && std::find (v.begin(), v.end(), fx) == v.end()) v.push_back (fx); if (order.isEmpty()) v = unpack (wholeRack); putAside = {};
        for (int g = 1; g < numGear; ++g)
        {
            auto& c = slot (rackSlot + g); const int fx = effectIn (rackSlot + g); if (std::find (v.begin(), v.end(), fx) == v.end()) { c.clear(); continue; }
            Schematic q; const bool own = gearText[g].isNotEmpty() && Schematic::fromText (gearText[g].toStdString(), q, err); c.setSchematic (own ? q : factoryUnit (fx), CircuitSlot::newAmp); c.clearHistory(); c.file = own ? gearPath[g] : juce::File();
        }
        Schematic q; if (std::find (v.begin(), v.end(), (int) compressorFx) == v.end()) compressor().clear(); else { const bool own = gearText[0].isNotEmpty() && Schematic::fromText (gearText[0].toStdString(), q, err);
            // The first version's Input and Output opened up far too early. Where nobody changed its circuit, the corrected one takes its place, with both knobs moved to where they do the same as before
            bool early = false; if (own && ! edited[rackSlot] && gearPath[0] == juce::File()) if (const int i = q.findPart ("R5"); i >= 0) early = q.title == factoryRack().front().amp.title && q.parts[(size_t) i].get ("mid") == "15"; const bool keep = own && ! early;
            compressor().setSchematic (keep ? q : factoryRack().front().amp, CircuitSlot::newAmp); compressor().clearHistory(); compressor().file = keep ? gearPath[0] : juce::File();
            if (early) for (int k = 0; k < 2; ++k) if (auto c = t.getChildWithProperty ("id", compressor().knobs[(size_t) k]->paramID); c.isValid())
            {
                auto base = [] (double mid) { return std::pow ((1 - mid) / mid, 2); }; const double was = base (0.15), now = base (0.08);
                c.setProperty ("value", std::log1p ((std::pow (was, juce::jlimit (0.0, 1.0, (double) c["value"])) - 1) / (was - 1) * (now - 1)) / std::log (now), nullptr);
            } }
        for (int i = 0; i < numPlugins; ++i)
        {
            const auto at = std::find (v.begin(), v.end(), plugin1Fx + i); if (at != v.end() && others[i].about.isEmpty()) v.erase (at); else if (at == v.end()) others[i] = {};
        }
        rackOrder = pack (v); for (int i = 0; i < numPlugins; ++i) plugins[(size_t) i].restore (others[i]); pluginAside = {};
    }
    const bool beforeLine = ! t.getChildWithProperty ("id", "lineFrequency").isValid(), beforeVariac = ! t.getChildWithProperty ("id", "variac").isValid(), beforeMics = ! t.getChildWithProperty ("id", "micAon").isValid(), beforeGuitar = ! t.getChildWithProperty ("id", "myPickup").isValid();
    // Settings this state doesn't know yet get their defaults, not whatever was set before. Knobs keep what they have just taken from their circuits
    for (auto* q : getParameters()) if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (q); p != nullptr && ! t.getChildWithProperty ("id", p->paramID).isValid()) { juce::ValueTree c ("PARAM"); c.setProperty ("id", p->paramID, nullptr); c.setProperty ("value", p->convertFrom0to1 (dynamic_cast<KnobParameter*> (q) != nullptr ? p->getValue() : p->getDefaultValue()), nullptr); t.appendChild (c, nullptr); }
    params.replaceState (t); beforeSplit.clear(); amp().engine.setCabinet (cabSettings().cab);
    if (beforeGuitar) recallSetup();
    if (beforeVariac) set ("variac", (float) AmpEngine::nominalMains);
    if (beforeLine) { bool fifty = false; for (auto& q : amp().schematic().parts) fifty = fifty || ((q.type == PartType::VAC || q.type == PartType::PowerTransformer) && q.get ("freq") == "50"); set ("lineFrequency", fifty ? 0.0f : 1.0f); }       // an amp somebody drew for 50 Hz stays there
    if (beforeMics) { set ("micAon", 0); set ("iron", 1); }       // saved when an impulse response was all there was: keep its sound
    for (auto& q : slots) { q->pullKnobs(); q->keepKnobs(); }
    juce::MemoryOutputStream mo;
    if (bi < 0 && juce::Base64::convertFromBase64 (mo, cabData)) { if (cab.loadMemory (mo.getMemoryBlock(), cabName).failed()) cab.useCurve (0); }
    else cab.useCurve (juce::jmax (0, bi));
    if (verbData.isEmpty() || reverb.loadText (verbData, verbName).failed()) reverb.unload();
    nam.clear(); nam.setLite (namLite); juce::MemoryOutputStream zo;
    if (namData.isNotEmpty() && juce::Base64::convertFromBase64 (zo, namData)) { juce::MemoryInputStream mi (zo.getMemoryBlock(), false); juce::GZIPDecompressorInputStream gz (mi); nam.loadData (gz.readEntireStreamAsString(), namName, juce::File::isAbsolutePath (namFile) ? juce::File (namFile) : juce::File()); if (namRegion >= 0) nam.region = namRegion; }
    for (auto& q : slots) q->modified = q->loaded() && edited[q->index];       // so choosing another amp still asks first
    sendChangeMessage();
}

// ------------------------------------------------------------------------------------------- Rigs
bool SolderProcessor::Sound::operator== (const Sound& o) const
{
    if (texts != o.texts || values.size() != o.values.size()) return false; for (size_t i = 0; i < values.size(); ++i) if (std::abs (values[i] - o.values[i]) > 1e-4f) return false; return true;
}
SolderProcessor::Sound SolderProcessor::sound() const
{
    Sound s; for (auto& q : slots) s.texts.add (q->loaded() ? juce::String::fromUTF8 (q->schematicWithKnobs().toText().c_str()) : juce::String()); s.texts.addArray ({ cab.irName(), juce::String (cab.curveIndex()), nam.loaded() ? nam.info.name : juce::String(), reverb.name(), rackText() }); for (auto& q : plugins) s.texts.add (q.identity());
    for (auto* q : getParameters()) if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (q); p != nullptr && dynamic_cast<KnobParameter*> (q) == nullptr && ! RigPreset::leavesAlone (p->paramID))
    { bool empty = false; for (int i = 0; i < numPedals; ++i) empty = empty || (p == pedalOn[(size_t) i] && ! slots[(size_t) i + 1]->loaded()); for (int g = 0; g < numGear; ++g) empty = empty || (p == gearOn[(size_t) g] && ! inRack (effectIn (rackSlot + g))); for (int fx = plugin1Fx; fx < numEffects; ++fx) empty = empty || (! inRack (fx) && p->paramID.startsWith (effectNames[fx])); s.values.push_back (empty ? 0.0f : p->getValue()); } return s;
}

/** Another whole sound, but this player's own levels and this project's own quality. */
void SolderProcessor::changeSound (juce::ValueTree t)
{
    for (auto* q : getParameters()) if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (q); p != nullptr && RigPreset::leavesAlone (p->paramID))
    { auto c = t.getChildWithProperty ("id", p->paramID); if (! c.isValid()) { c = juce::ValueTree ("PARAM"); c.setProperty ("id", p->paramID, nullptr); t.appendChild (c, nullptr); } c.setProperty ("value", p->convertFrom0to1 (p->getValue()), nullptr); }
    // Fades out first: pedals, amp and cabinet don't change at the same instant, and half of one rig with half of another can be very loud
    hush = true; hushedAt = juce::Time::getMillisecondCounter(); quiet = 0; while (! silent.load() && ! isNonRealtime() && juce::Time::getMillisecondCounter() - hushedAt < 40) juce::Thread::sleep (1);        // the wait ends early once it's quiet; without running audio it's 40 ms
    restoreState (t);
}
void SolderProcessor::endHush()
{
    if (! hush.load()) return; bool busy = cab.busy(); for (auto& q : slots) busy = busy || (q->loaded() && q->engine.isBuilding()); quiet = busy ? 0 : quiet + 1;
    if (quiet > 2 || juce::Time::getMillisecondCounter() - hushedAt > 10000) hush = false;        // two more ticks for the new circuits to fade in
}

juce::Result SolderProcessor::loadRig (const RigPreset& r)
{
    juce::ValueTree t; if (const auto e = r.state (params, t); e.failed()) return e;
    auto was = stateTree(); was.setProperty ("rig", rig, nullptr); was.setProperty ("rigName", rigName, nullptr); was.setProperty ("rigEdited", rigChanged(), nullptr);
    changeSound (t); before = was; rig = r.id(); rigName = r.name; rigEdited = false; rigSound = sound(); sendChangeMessage(); return juce::Result::ok();
}
void SolderProcessor::goBack()
{
    if (! before.isValid()) return; auto t = before; const juce::String id = t["rig"], name = t["rigName"]; const bool edited = t["rigEdited"]; for (auto* p : { "rig", "rigName", "rigEdited" }) t.removeProperty (p, nullptr);
    auto was = stateTree(); was.setProperty ("rig", rig, nullptr); was.setProperty ("rigName", rigName, nullptr); was.setProperty ("rigEdited", rigChanged(), nullptr);
    changeSound (t); before = was; rig = id; rigName = name; rigEdited = edited; rigSound = sound(); sendChangeMessage();
}
juce::Result SolderProcessor::saveRig (const juce::File& f, const juce::String& name, const juce::String& group, const juce::String& about)
{
    auto t = stateTree(); for (int i = t.getNumChildren(); --i >= 0;) if (RigPreset::leavesAlone (t.getChild (i)["id"].toString())) t.removeChild (i, nullptr);
    juce::StringArray own { "ampFile", "ampModified", "namFile" }; for (int i = rackSlot; i < numSlots; ++i) own.addArray ({ juce::String (effectNames[effectIn (i)]) + "File", juce::String (effectNames[effectIn (i)]) + "Modified" }); for (int i = 1; i <= numPedals; ++i) own.addArray ({ "pedal" + juce::String (i) + "File", "pedal" + juce::String (i) + "Modified" }); for (auto& p : own) t.removeProperty (p, nullptr);       // paths on this computer: no use to anyone else
    juce::XmlElement x ("rig"); x.setAttribute ("version", 1); x.setAttribute ("name", name); x.setAttribute ("group", group); if (about.isNotEmpty()) x.createNewChildElement ("about")->addTextElement (about);
    x.createNewChildElement ("amp")->setAttribute ("name", amp().title()); for (int i = 0; i < numPedals; ++i) if (pedal (i).loaded()) x.createNewChildElement ("pedal")->setAttribute ("name", pedal (i).title()); x.addChildElement (t.createXml().release());
    f.getParentDirectory().createDirectory(); juce::TemporaryFile tmp (f); if (! x.writeTo (tmp.getFile()) || ! tmp.overwriteTargetFileWithTemporary()) return juce::Result::fail ("Couldn't write to " + f.getFullPathName() + ".");
    RigPreset r; r.file = f; rig = r.id(); rigName = name; rigEdited = false; rigSound = sound(); sendChangeMessage(); return juce::Result::ok();
}

juce::AudioProcessorEditor* SolderProcessor::createEditor() { return new SolderEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SolderProcessor(); }
