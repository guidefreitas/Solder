#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <BinaryData.h>

using namespace solder;

static constexpr float voltsAtFullScale = SolderProcessor::inputVolts;    // a guitar peaking at 0 dBFS drives the amp with 2 V

juce::AudioProcessorValueTreeState::ParameterLayout SolderProcessor::layout (std::array<KnobParameter*, 16>& k)
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    using F = juce::AudioParameterFloat; using R = juce::NormalisableRange<float>;
    auto db = juce::AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1); });
    auto hz = juce::AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)); });
    for (int i = 0; i < 16; ++i) { auto p = std::make_unique<KnobParameter> (i); k[(size_t) i] = p.get(); l.add (std::move (p)); }
    l.add (std::make_unique<F> (juce::ParameterID ("input", 1), "Input", R (-24, 24, 0.1f), 0.0f, db));
    l.add (std::make_unique<F> (juce::ParameterID ("output", 1), "Output", R (-48, 18, 0.1f, 1.6f), 0.0f, db));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID ("cab", 1), "Cabinet", true));
    l.add (std::make_unique<F> (juce::ParameterID ("cabLevel", 1), "Cabinet level", R (-18, 18, 0.1f), 0.0f, db));
    l.add (std::make_unique<F> (juce::ParameterID ("lowCut", 1), "Low cut", R (20, 500, 1, 0.4f), 20.0f, hz));
    l.add (std::make_unique<F> (juce::ParameterID ("highCut", 1), "High cut", R (2000, 19000, 1, 0.5f), 19000.0f, hz));
    l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID ("quality", 1), "Oversampling", juce::StringArray { "Auto (about 96 kHz)", "2x", "4x", "8x" }, 0, juce::AudioParameterChoiceAttributes().withAutomatable (false)));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID ("bypass", 1), "Bypass", false));
    return l;
}

SolderProcessor::SolderProcessor()
    : juce::AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::mono(), true).withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      params (*this, nullptr, "solder", layout (knobParams))
{
    pIn = params.getRawParameterValue ("input"); pOut = params.getRawParameterValue ("output"); pCab = params.getRawParameterValue ("cab"); pCabLevel = params.getRawParameterValue ("cabLevel");
    pLow = params.getRawParameterValue ("lowCut"); pHigh = params.getRawParameterValue ("highCut"); pQuality = params.getRawParameterValue ("quality"); pBypass = params.getRawParameterValue ("bypass");
    engine.onNewRunner = [this] (Runner& r) { alignKnobs (r); };
    engine.onBuildFinished = [this] { setLatencySamples (engine.current() ? engine.current()->latencySamples() : 0); sendChangeMessage(); };
    cab.useBuiltIn (0);
    startTimerHz (4);
    setSchematic (factoryAmps().front().amp, Edit::newAmp);
}

const std::vector<SolderProcessor::FactoryAmp>& SolderProcessor::factoryAmps()
{
    static const auto amps = []
    {
        std::vector<std::pair<juce::String, FactoryAmp>> v;
        for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
        {
            const juce::String file (BinaryData::getNamedResourceOriginalFilename (BinaryData::namedResourceList[i]));
            if (! file.endsWith (".solder")) continue;
            int size = 0; const char* d = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size);
            FactoryAmp a; std::string err;
            if (Schematic::fromText (std::string (d, (size_t) size), a.amp, err)) { a.name = juce::String::fromUTF8 (a.amp.title.c_str()); v.push_back ({ file, a }); }
            else jassertfalse;
        }
        std::sort (v.begin(), v.end(), [] (auto& a, auto& b) { return a.first < b.first; });
        std::vector<FactoryAmp> r; for (auto& p : v) r.push_back (p.second);
        return r;
    }();
    return amps;
}

juce::File SolderProcessor::userAmpFolder() { return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Solder Amps"); }

// Knob slots follow the parts they belong to, so adding or removing a pot doesn't scramble the others.
static std::vector<std::pair<juce::String, float>> panelDefaults (const Schematic& s, std::vector<juce::String>& labels)
{
    struct E { double order; juce::String part, label; float def; bool sw; };
    std::vector<E> e;
    for (auto& p : s.parts)
        if ((p.type == PartType::Pot || p.type == PartType::Switch) && ! p.get ("knob").empty())
        {
            const float set = p.type == PartType::Pot ? juce::jlimit (0.0f, 1.0f, juce::String (p.get ("set")).getFloatValue() / 10.0f)
                                                      : (((p.get ("set") == "closed") != (p.get ("on") == "open")) ? 1.0f : 0.0f);
            e.push_back ({ juce::String (p.get ("order")).getDoubleValue(), juce::String::fromUTF8 (p.name.c_str()), juce::String::fromUTF8 (p.get ("knob").c_str()), set, p.type == PartType::Switch });
        }
    std::stable_sort (e.begin(), e.end(), [] (auto& a, auto& b) { return a.order < b.order; });
    dropGanged (e);
    if (e.size() > 16) e.resize (16);
    std::vector<std::pair<juce::String, float>> r; for (auto& x : e) { r.push_back ({ x.part, x.def }); labels.push_back (x.label); }
    return r;
}

void SolderProcessor::alignKnobs (Runner& r)
{
    std::array<float, 16> old; for (size_t i = 0; i < 16; ++i) old[i] = knobParams[i]->get();
    std::vector<juce::String> parts;
    bool renamed = r.slots.size() != slotParts.size();
    for (size_t i = 0; i < 16; ++i)
    {
        const bool used = i < r.slots.size();
        knobParams[i]->setLabel (used ? r.slots[i].label : juce::String());
        if (! used) continue;
        parts.push_back (r.slots[i].part);
        float v = r.slots[i].def;
        if (! useDefaults)
        {
            const auto it = std::find (slotParts.begin(), slotParts.end(), r.slots[i].part);
            if (it != slotParts.end()) v = old[(size_t) (it - slotParts.begin())];
        }
        if (i >= slotParts.size() || slotParts[i] != parts.back()) renamed = true;
        if (std::abs (knobParams[i]->get() - v) > 1e-6f) knobParams[i]->setValueNotifyingHost (v);
    }
    slotParts = parts; useDefaults = false;
    pullKnobs();
    if (renamed) updateHostDisplay (ChangeDetails().withParameterInfoChanged (true));
}

void SolderProcessor::setSchematic (const Schematic& s, Edit e)
{
    if (! restoring && ! sch.parts.empty())
    {
        undoStack.push_back ((e == Edit::newAmp ? schematicWithKnobs() : sch).toText());
        if (undoStack.size() > 200) undoStack.erase (undoStack.begin());
        redoStack.clear();
    }
    sch = s;
    if (e == Edit::newAmp)
    {
        if (s.cab >= 0 && s.cab != cab.builtInIndex() && cab.builtInIndex() >= 0) cab.useBuiltIn (s.cab);   // never replaces a loaded IR
        useDefaults = true;
        std::vector<juce::String> labels; const auto d = panelDefaults (s, labels);
        slotParts.clear();
        for (size_t i = 0; i < 16; ++i) { knobParams[i]->setLabel (i < labels.size() ? labels[i] : juce::String()); if (i < d.size()) { slotParts.push_back (d[i].first); knobParams[i]->setValueNotifyingHost (d[i].second); } }
        pullKnobs();
    }
    else modified = true;
    engine.setSchematic (s);
    sendChangeMessage();
}

bool SolderProcessor::undo()
{
    if (undoStack.empty()) return false;
    Schematic s; std::string err; if (! Schematic::fromText (undoStack.back(), s, err)) return false;
    redoStack.push_back (sch.toText()); undoStack.pop_back();
    restoring = true; setSchematic (s, Edit::sameAmp); restoring = false;
    return true;
}
bool SolderProcessor::redo()
{
    if (redoStack.empty()) return false;
    Schematic s; std::string err; if (! Schematic::fromText (redoStack.back(), s, err)) return false;
    undoStack.push_back (sch.toText()); redoStack.pop_back();
    restoring = true; setSchematic (s, Edit::sameAmp); restoring = false;
    return true;
}

Schematic SolderProcessor::schematicWithKnobs() const
{
    Schematic s = sch;
    for (size_t i = 0; i < slotParts.size() && i < 16; ++i)
    {
        const int k = s.findPart (slotParts[i].toStdString());
        if (k < 0) continue;
        const auto type = s.parts[(size_t) k].type; const auto name = s.parts[(size_t) k].get ("knob"); const float v = knobParams[i]->get();
        for (auto& p : s.parts)     // the part itself and any ganged with it
        {
            if (p.type != type || p.get ("knob") != name) continue;
            if (type == PartType::Pot) p.params["set"] = juce::String (v * 10.0f, 2).toStdString();
            else if (type == PartType::Switch) p.params["set"] = ((v > 0.5f) != (p.get ("on") == "open")) ? "closed" : "open";
        }
    }
    return s;
}

juce::Result SolderProcessor::loadAmpFile (const juce::File& f)
{
    if (f.getSize() > 4 * 1024 * 1024) return juce::Result::fail (f.getFileName() + " is too big to be an amp file.");
    Schematic s; std::string err;
    if (! Schematic::fromText (f.loadFileAsString().toStdString(), s, err)) return juce::Result::fail (f.getFileName() + ": " + juce::String (err));
    setSchematic (s, Edit::newAmp); ampFile = f; modified = false; sendChangeMessage();
    return juce::Result::ok();
}
juce::Result SolderProcessor::saveAmpFile (const juce::File& f)
{
    f.getParentDirectory().createDirectory();
    auto s = schematicWithKnobs(); s.cab = cab.builtInIndex();
    if (! f.replaceWithText (juce::String::fromUTF8 (s.toText().c_str()), false, false, "\n")) return juce::Result::fail ("Couldn't write to " + f.getFullPathName() + ".");
    sch = s; ampFile = f; modified = false; sendChangeMessage();
    return juce::Result::ok();
}

bool SolderProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    const auto m = juce::AudioChannelSet::mono(), s = juce::AudioChannelSet::stereo();
    return (in == m && (out == m || out == s)) || (in == s && out == s);
}

void SolderProcessor::prepareToPlay (double rate, int block)
{
    pullKnobs();
    engine.prepare (rate, block, (int) pQuality->load());
    work.setSize (2, block); side.setSize (2, block); nam.prepare (rate, block);
    cab.prepare ({ rate, (juce::uint32) block, 2 });
    inGain.reset (rate, 0.02); outGain.reset (rate, 0.02);
    inGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pIn->load())); outGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    if (juce::MessageManager::existsAndIsCurrentThread()) engine.finishNow();        // so the delay reported below is this circuit's, also for the first render
    if (auto r = engine.current()) setLatencySamples (r->latencySamples());
}

void SolderProcessor::processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    const int total = b.getNumSamples(), inCh = getTotalNumInputChannels(), outCh = getTotalNumOutputChannels();
    if (total == 0 || work.getNumSamples() == 0) return;
    if (pBypass->load() > 0.5f) { for (int c = inCh; c < outCh; ++c) b.copyFrom (c, 0, b, 0, 0, total); return; }
    pullKnobs();
    inGain.setTargetValue (juce::Decibels::decibelsToGain (pIn->load())); outGain.setTargetValue (juce::Decibels::decibelsToGain (pOut->load() - 6.0f));

    float pkIn = 0, pkOut = 0;
    for (int pos = 0; pos < total;)
    {
        const int n = juce::jmin (total - pos, work.getNumSamples());
        float* m = work.getWritePointer (0);
        juce::FloatVectorOperations::copy (m, b.getReadPointer (0, pos), n);
        if (inCh > 1) { juce::FloatVectorOperations::add (m, b.getReadPointer (1, pos), n); juce::FloatVectorOperations::multiply (m, 0.5f, n); }
        for (int i = 0; i < n; ++i) { m[i] = juce::jlimit (-16.0f, 16.0f, std::isfinite (m[i]) ? m[i] * inGain.getNextValue() : 0.0f); pkIn = juce::jmax (pkIn, std::abs (m[i])); waves.put (0, i, m[i] * voltsAtFullScale); }
        float *dry = side.getWritePointer (0), *mod = side.getWritePointer (1); juce::FloatVectorOperations::copy (dry, m, n);
        engine.process (m, m, n, voltsAtFullScale);
        // A NAM model playing next to the circuit: one, the other, or what's left when they're subtracted
        const int listen = nam.listen.load(); const auto* now = engine.live(); const bool have = nam.process (dry, mod, n, voltsAtFullScale, now != nullptr ? now->latencySamples() : 0); const bool ownCab = nam.cabInside.load();
        if (have && ! ownCab) nam.match (m, mod, n);
        const float wantC = have && listen == NamPlayer::model ? 0.0f : 1.0f, wantN = ! have || listen == NamPlayer::circuit ? 0.0f : listen == NamPlayer::model ? nam.gain (listen) : -nam.gain (listen), ramp = 1.0f / (float) (getSampleRate() * 0.008);
        const bool idle = ! have && mixC == 1 && mixN == 0;
        if (! idle) for (int i = 0; i < n; ++i) { mixC += juce::jlimit (-ramp, ramp, wantC - mixC); mixN += (wantN - mixN) * juce::jmin (1.0f, ramp * 3); const float c = m[i] * mixC, x = have ? mod[i] * mixN : 0.0f; m[i] = ownCab ? c : c + x; mod[i] = ownCab ? x : 0.0f; }
        for (int i = 0; i < n; ++i) waves.put (1, i, m[i] + (ownCab && ! idle ? mod[i] : 0.0f));
        work.copyFrom (1, 0, work, 0, 0, n);
        if (pCab->load() > 0.5f)
        {
            cab.process (work, n, pLow->load(), pHigh->load());
            work.applyGain (0, n, juce::Decibels::decibelsToGain (pCabLevel->load()));
        }
        if (have && ownCab)              // the model already has a cabinet in it: matched and mixed after ours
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
    t.setProperty ("amp", juce::String::fromUTF8 (schematicWithKnobs().toText().c_str()), nullptr);
    t.setProperty ("ampFile", ampFile.getFullPathName(), nullptr);
    t.setProperty ("cabBuiltIn", cab.builtInIndex(), nullptr);
    if (nam.loaded()) { juce::MemoryOutputStream z; { juce::GZIPCompressorOutputStream gz (z, 9); gz << nam.json(); } t.setProperty ("namName", nam.info.name, nullptr); t.setProperty ("namFile", nam.info.file.getFullPathName(), nullptr); t.setProperty ("namData", juce::Base64::toBase64 (z.getData(), z.getDataSize()), nullptr); t.setProperty ("namLite", nam.isLite(), nullptr); }
    if (cab.builtInIndex() < 0) { t.setProperty ("cabName", cab.name(), nullptr); t.setProperty ("cabData", juce::Base64::toBase64 (cab.fileData().getData(), cab.fileData().getSize()), nullptr); }
    if (auto xml = t.createXml()) copyXmlToBinary (*xml, mb);
}

void SolderProcessor::setStateInformation (const void* d, int size)
{
    auto xml = getXmlFromBinary (d, size);
    if (xml == nullptr) return;
    auto t = juce::ValueTree::fromXml (*xml);
    if (! t.hasType (params.state.getType())) return;
    const juce::String amp = t["amp"], cabData = t["cabData"], cabName = t["cabName"], namData = t["namData"], namName = t["namName"], namFile = t["namFile"]; const bool namLite = t["namLite"]; const int bi = t.getProperty ("cabBuiltIn", 0);
    ampFile = t["ampFile"].toString().isNotEmpty() ? juce::File (t["ampFile"].toString()) : juce::File();
    for (auto* p : { "amp", "ampFile", "cabBuiltIn", "cabName", "cabData", "namName", "namFile", "namData", "namLite" }) t.removeProperty (p, nullptr);
    Schematic s; std::string err;
    if (Schematic::fromText (amp.toStdString(), s, err)) { setSchematic (s, Edit::newAmp); undoStack.clear(); redoStack.clear(); }
    params.replaceState (t);
    pullKnobs();
    useDefaults = false;
    juce::MemoryOutputStream mo;
    if (bi < 0 && juce::Base64::convertFromBase64 (mo, cabData)) { if (cab.loadMemory (mo.getMemoryBlock(), cabName).failed()) cab.useBuiltIn (0); }
    else cab.useBuiltIn (juce::jmax (0, bi));
    nam.clear(); nam.setLite (namLite); juce::MemoryOutputStream zo;
    if (namData.isNotEmpty() && juce::Base64::convertFromBase64 (zo, namData)) { juce::MemoryInputStream mi (zo.getMemoryBlock(), false); juce::GZIPDecompressorInputStream gz (mi); nam.loadData (gz.readEntireStreamAsString(), namName, juce::File (namFile)); }
    modified = false;
    sendChangeMessage();
}

juce::AudioProcessorEditor* SolderProcessor::createEditor() { return new SolderEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SolderProcessor(); }
