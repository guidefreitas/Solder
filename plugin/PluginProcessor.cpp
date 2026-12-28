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
    l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID ("quality", 1), "Oversampling", juce::StringArray { "Auto (about 96 kHz)", "2x", "4x", "8x" }, 0, juce::AudioParameterChoiceAttributes().withAutomatable (false)));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID ("bypass", 1), "Bypass", false));
    for (int d = 0; d < numPedals; ++d)
    {
        const juce::String n (d + 1); auto o = std::make_unique<juce::AudioParameterBool> (juce::ParameterID ("pedal" + n + "on", 1), "Pedal " + n + " on", true); pedalOn[(size_t) d] = o.get(); l.add (std::move (o));
        for (int i = 0; i < pedalKnobs; ++i) { auto p = std::make_unique<KnobParameter> ("pedal" + n + "knob" + juce::String (i + 1), "Pedal " + n + " knob " + juce::String (i + 1), "Pedal " + n + " "); pedalParams[(size_t) (d * pedalKnobs + i)] = p.get(); l.add (std::move (p)); }
    }
    return l;
}

SolderProcessor::SolderProcessor()
    : juce::AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::mono(), true).withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      params (*this, nullptr, "solder", layout())
{
    pIn = params.getRawParameterValue ("input"); pOut = params.getRawParameterValue ("output"); pCab = params.getRawParameterValue ("cab"); pCabLevel = params.getRawParameterValue ("cabLevel");
    pLow = params.getRawParameterValue ("lowCut"); pHigh = params.getRawParameterValue ("highCut"); pQuality = params.getRawParameterValue ("quality"); pBypass = params.getRawParameterValue ("bypass");
    slots[0] = std::make_unique<CircuitSlot> (0, std::vector<KnobParameter*> (knobParams.begin(), knobParams.end()), nullptr);
    for (int d = 0; d < numPedals; ++d) { auto b = pedalParams.begin() + d * pedalKnobs; slots[(size_t) d + 1] = std::make_unique<CircuitSlot> (d + 1, std::vector<KnobParameter*> (b, b + pedalKnobs), pedalOn[(size_t) d]); }
    for (auto& q : slots) { q->onChange = [this] { sendChangeMessage(); }; q->onLatency = [this] { setLatencySamples (chainLatency()); }; q->onRename = [this] { updateHostDisplay (ChangeDetails().withParameterInfoChanged (true)); }; }
    amp().onNew = [this] (const Schematic& s) { if (s.cab >= 0 && s.cab != cab.builtInIndex() && cab.builtInIndex() >= 0) cab.useBuiltIn (s.cab); };        // never replaces a loaded IR
    cab.useBuiltIn (0);
    startTimerHz (4);
    amp().setSchematic (factoryAmps().front().amp, CircuitSlot::newAmp);
}

const std::vector<SolderProcessor::Factory>& SolderProcessor::library (bool pedals)
{
    auto collect = [] (bool wantPedals)
    {
        std::vector<std::pair<juce::String, Factory>> v;
        for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
        {
            const juce::String file (BinaryData::getNamedResourceOriginalFilename (BinaryData::namedResourceList[i]));
            if (! file.endsWith (".solder")) continue;
            int size = 0; const char* d = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size);
            Factory a; std::string err;
            if (Schematic::fromText (std::string (d, (size_t) size), a.amp, err)) { if (a.amp.pedal != wantPedals) continue; a.name = juce::String::fromUTF8 (a.amp.title.c_str()); v.push_back ({ file, a }); }
            else jassertfalse;
        }
        std::sort (v.begin(), v.end(), [] (auto& a, auto& b) { return a.first < b.first; });
        std::vector<Factory> r; for (auto& p : v) r.push_back (p.second);
        return r;
    };
    static const auto amps = collect (false), boxes = collect (true);
    return pedals ? boxes : amps;
}
const std::vector<SolderProcessor::Factory>& SolderProcessor::factoryAmps() { return library (false); }
const std::vector<SolderProcessor::Factory>& SolderProcessor::factoryPedals() { return library (true); }

juce::File SolderProcessor::userFolder (bool pedals) { return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (pedals ? "Solder Pedals" : "Solder Amps"); }
int SolderProcessor::chainLatency() { int l = pedalsOnly ? 0 : amp().latency(); for (int i = 0; i < numPedals; ++i) l += pedal (i).latency(); return l; }

void SolderProcessor::setFocus (int i)
{
    i = juce::jlimit (0, numPedals, i); if (! slot (i).loaded()) i = 0; if (i == focus) return;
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
    hostRate = rate; hostBlock = block; for (auto& q : slots) q->prepare (rate, block, (int) pQuality->load());
    work.setSize (2, block); side.setSize (3, block); nam.prepare (rate, block);
    cab.prepare ({ rate, (juce::uint32) block, 2 });
    inGain.reset (rate, 0.02); outGain.reset (rate, 0.02);
    inGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pIn->load())); outGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    if (juce::MessageManager::existsAndIsCurrentThread()) for (auto& q : slots) q->engine.finishNow();        // so the delay reported below is this circuit's, also for the first render
    setLatencySamples (chainLatency());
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

void SolderProcessor::processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    const int total = b.getNumSamples(), inCh = getTotalNumInputChannels(), outCh = getTotalNumOutputChannels();
    if (total == 0 || work.getNumSamples() == 0) return;
    if (pBypass->load() > 0.5f) { for (int c = inCh; c < outCh; ++c) b.copyFrom (c, 0, b, 0, 0, total); return; }
    for (auto& q : slots) q->pullKnobs();
    inGain.setTargetValue (juce::Decibels::decibelsToGain (pIn->load())); outGain.setTargetValue (juce::Decibels::decibelsToGain (pOut->load() - 6.0f));

    float pkIn = 0, pkOut = 0;
    for (int pos = 0; pos < total;)
    {
        const int n = juce::jmin (total - pos, work.getNumSamples());
        float* m = work.getWritePointer (0);
        juce::FloatVectorOperations::copy (m, b.getReadPointer (0, pos), n);
        if (inCh > 1) { juce::FloatVectorOperations::add (m, b.getReadPointer (1, pos), n); juce::FloatVectorOperations::multiply (m, 0.5f, n); }
        for (int i = 0; i < n; ++i) { m[i] = juce::jlimit (-16.0f, 16.0f, std::isfinite (m[i]) ? m[i] * inGain.getNextValue() : 0.0f); pkIn = juce::jmax (pkIn, std::abs (m[i])); waves.put (0, i, m[i] * voltsAtFullScale); }
        float *guitar = side.getWritePointer (0), *mod = side.getWritePointer (1), *ampIn = side.getWritePointer (2); juce::FloatVectorOperations::copy (guitar, m, n);
        const int region = nam.region.load(); int late = 0; auto lat = [] (CircuitSlot& q) { const auto* now = q.engine.live(); return q.loaded() && now != nullptr ? now->latencySamples() : 0; };
        for (int i = 0; i < numPedals; ++i) { pedal (i).processPedal (m, n, voltsAtFullScale); late += lat (pedal (i)); }
        if (region == NamPlayer::pedals) compare (guitar, m, mod, n, late);
        for (int i = 0; i < n; ++i) { m[i] = juce::jlimit (-100.0f, 100.0f, m[i]); waves.put (3, i, m[i] * voltsAtFullScale); }
        if (pedalsOnly) { for (int i = 0; i < n; ++i) pkOut = juce::jmax (pkOut, std::abs (m[i])); for (int c = 0; c < outCh; ++c) b.copyFrom (c, pos, m, n); pos += n; continue; }
        juce::FloatVectorOperations::copy (ampIn, m, n);
        amp().engine.process (m, m, n, voltsAtFullScale);
        const bool ownCab = region != NamPlayer::pedals && compare (region == NamPlayer::rig ? guitar : ampIn, m, mod, n, lat (amp()) + (region == NamPlayer::rig ? late : 0));
        const int listen = nam.listen.load();
        for (int i = 0; i < n; ++i) waves.put (1, i, m[i] + (ownCab ? mod[i] : 0.0f));
        work.copyFrom (1, 0, work, 0, 0, n);
        if (pCab->load() > 0.5f)
        {
            cab.process (work, n, pLow->load(), pHigh->load());
            work.applyGain (0, n, juce::Decibels::decibelsToGain (pCabLevel->load()));
        }
        if (ownCab)                      // the model already has a cabinet in it: matched and mixed after ours
        {
            if (listen == NamPlayer::circuit) nam.match (work.getReadPointer (0), mod, n);
            for (int c = 0; c < 2; ++c) work.addFrom (c, 0, side, 1, 0, n);
        }
        for (int i = 0; i < n; ++i)
        {
            const float g = outGain.getNextValue();
            for (int c = 0; c < 2; ++c) { float* d = work.getWritePointer (c); d[i] *= g; pkOut = juce::jmax (pkOut, std::abs (d[i])); }
            waves.put (2, i, 0.5f * (work.getSample (0, i) + work.getSample (1, i)));
        }
        waves.advance (n);
        if (outCh == 1) { b.copyFrom (0, pos, work.getReadPointer (0), n, 0.5f); b.addFrom (0, pos, work.getReadPointer (1), n, 0.5f); }
        else for (int c = 0; c < outCh; ++c) b.copyFrom (c, pos, work, juce::jmin (c, 1), 0, n);
        pos += n;
    }
    auto hold = [] (std::atomic<float>& a, float v) { if (v > a.load (std::memory_order_relaxed)) a.store (v, std::memory_order_relaxed); };
    hold (inPeak, pkIn); hold (outPeak, pkOut);
}

void SolderProcessor::getStateInformation (juce::MemoryBlock& mb)
{
    auto t = params.copyState();
    t.setProperty ("amp", juce::String::fromUTF8 (amp().schematicWithKnobs().toText().c_str()), nullptr);
    t.setProperty ("ampFile", amp().file.getFullPathName(), nullptr);
    for (int i = 0; i < numPedals; ++i) if (pedal (i).loaded()) { const juce::String k = "pedal" + juce::String (i + 1); t.setProperty (k, juce::String::fromUTF8 (pedal (i).schematicWithKnobs().toText().c_str()), nullptr); t.setProperty (k + "File", pedal (i).file.getFullPathName(), nullptr); }
    t.setProperty ("cabBuiltIn", cab.builtInIndex(), nullptr);
    if (nam.loaded()) { juce::MemoryOutputStream z; { juce::GZIPCompressorOutputStream gz (z, 9); gz << nam.json(); } t.setProperty ("namName", nam.info.name, nullptr); t.setProperty ("namFile", nam.info.file.getFullPathName(), nullptr); t.setProperty ("namData", juce::Base64::toBase64 (z.getData(), z.getDataSize()), nullptr); t.setProperty ("namLite", nam.isLite(), nullptr); t.setProperty ("namRegion", nam.region.load(), nullptr); }
    if (cab.builtInIndex() < 0) { t.setProperty ("cabName", cab.name(), nullptr); t.setProperty ("cabData", juce::Base64::toBase64 (cab.fileData().getData(), cab.fileData().getSize()), nullptr); }
    if (auto xml = t.createXml()) copyXmlToBinary (*xml, mb);
}

void SolderProcessor::setStateInformation (const void* d, int size)
{
    auto xml = getXmlFromBinary (d, size);
    if (xml == nullptr) return;
    auto t = juce::ValueTree::fromXml (*xml);
    if (! t.hasType (params.state.getType())) return;
    const juce::String ampText = t["amp"], cabData = t["cabData"], cabName = t["cabName"], namData = t["namData"], namName = t["namName"], namFile = t["namFile"]; const bool namLite = t["namLite"]; const int namRegion = t.getProperty ("namRegion", -1); const int bi = t.getProperty ("cabBuiltIn", 0);
    auto asFile = [&t] (const juce::String& k) { const auto p = t[juce::Identifier (k)].toString(); return juce::File::isAbsolutePath (p) ? juce::File (p) : juce::File(); };
    const auto ampPath = asFile ("ampFile"); juce::String text[numPedals]; juce::File path[numPedals]; for (int i = 0; i < numPedals; ++i) { const juce::String k = "pedal" + juce::String (i + 1); text[i] = t[juce::Identifier (k)].toString(); path[i] = asFile (k + "File"); t.removeProperty (k, nullptr); t.removeProperty (k + "File", nullptr); }
    for (auto* p : { "amp", "ampFile", "cabBuiltIn", "cabName", "cabData", "namName", "namFile", "namData", "namLite", "namRegion" }) t.removeProperty (p, nullptr);
    Schematic s; std::string err;
    if (Schematic::fromText (ampText.toStdString(), s, err)) { amp().setSchematic (s, CircuitSlot::newAmp); amp().clearHistory(); } amp().file = ampPath;
    focus = 0; for (int i = 0; i < numPedals; ++i) { pedal (i).clear(); Schematic q; if (text[i].isNotEmpty() && Schematic::fromText (text[i].toStdString(), q, err)) { pedal (i).setSchematic (q, CircuitSlot::newAmp); pedal (i).clearHistory(); pedal (i).file = path[i]; } }
    params.replaceState (t);
    for (auto& q : slots) { q->pullKnobs(); q->keepKnobs(); }
    juce::MemoryOutputStream mo;
    if (bi < 0 && juce::Base64::convertFromBase64 (mo, cabData)) { if (cab.loadMemory (mo.getMemoryBlock(), cabName).failed()) cab.useBuiltIn (0); }
    else cab.useBuiltIn (juce::jmax (0, bi));
    nam.clear(); nam.setLite (namLite); juce::MemoryOutputStream zo;
    if (namData.isNotEmpty() && juce::Base64::convertFromBase64 (zo, namData)) { juce::MemoryInputStream mi (zo.getMemoryBlock(), false); juce::GZIPDecompressorInputStream gz (mi); nam.loadData (gz.readEntireStreamAsString(), namName, juce::File::isAbsolutePath (namFile) ? juce::File (namFile) : juce::File()); if (namRegion >= 0) nam.region = namRegion; }
    for (auto& q : slots) q->modified = false;
    sendChangeMessage();
}

juce::AudioProcessorEditor* SolderProcessor::createEditor() { return new SolderEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SolderProcessor(); }
