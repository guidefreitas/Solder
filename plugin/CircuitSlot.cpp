#include "CircuitSlot.h"
using namespace solder;

CircuitSlot::CircuitSlot (int i, Kind what, std::vector<KnobParameter*> k, juce::AudioParameterBool* o) : index (i), kind (what), knobs (std::move (k)), on (o)
{
    engine.onNewRunner = [this] (Runner& r) { if (filled) alignKnobs (r); };        // a pedal taken off while it was being built mustn't name the empty place's knobs
    engine.onBuildFinished = [this] { if (onLatency) onLatency(); if (onChange) onChange(); };
}

// Knob slots follow the parts they belong to, so adding or removing a pot doesn't scramble the others.
static std::vector<std::pair<juce::String, float>> panelDefaults (const Schematic& s, std::vector<juce::String>& labels, size_t most)
{
    struct E { double order; juce::String part, label; float def; bool sw; };
    std::vector<E> e;
    for (auto& p : s.parts)
        if (isPanelControl (p.type) && ! p.get ("knob").empty())
        {
            const float set = p.type == PartType::Pot ? juce::jlimit (0.0f, 1.0f, juce::String (p.get ("set")).getFloatValue() / 10.0f)
                                                      : (float) SwitchSetting (p).value;
            e.push_back ({ juce::String (p.get ("order")).getDoubleValue(), juce::String::fromUTF8 (p.name.c_str()), juce::String::fromUTF8 (p.get ("knob").c_str()), set, p.type == PartType::Switch });
        }
    std::stable_sort (e.begin(), e.end(), [] (auto& a, auto& b) { return a.order < b.order; });
    dropGanged (e);
    if (e.size() > most) e.resize (most);
    std::vector<std::pair<juce::String, float>> r; for (auto& x : e) { r.push_back ({ x.part, x.def }); labels.push_back (x.label); }
    return r;
}

void CircuitSlot::alignKnobs (Runner& r)
{
    engine.leaveKnobsOf (r); const size_t N = knobs.size(); std::vector<float> old (N); for (size_t i = 0; i < N; ++i) old[i] = knobs[i]->get();
    std::vector<juce::String> parts;
    bool renamed = juce::jmin (N, r.slots.size()) != slotParts.size();
    for (size_t i = 0; i < 16; ++i)
    {
        const bool used = i < r.slots.size();
        if (i >= N) { if (used) engine.knobs[i].store (r.slots[i].def); continue; }        // more knobs than the host sees: they stay as drawn
        knobs[i]->setLabel (used ? r.slots[i].label : juce::String());
        if (! used) continue;
        parts.push_back (r.slots[i].part);
        float v = r.slots[i].def;
        if (! useDefaults)
        {
            const auto it = std::find (slotParts.begin(), slotParts.end(), r.slots[i].part);
            if (it != slotParts.end()) v = old[(size_t) (it - slotParts.begin())];
        }
        if (i >= slotParts.size() || slotParts[i] != parts.back()) renamed = true;
        if (std::abs (knobs[i]->get() - v) > 1e-6f) knobs[i]->setValueNotifyingHost (v);
    }
    slotParts = parts; useDefaults = false;
    pullKnobs();
    if (renamed && onRename) onRename();
}

void CircuitSlot::setSchematic (const Schematic& s, Edit e)
{
    if (! restoring && ! sch.parts.empty())
    {
        undoStack.push_back (now (e == newAmp));
        if (undoStack.size() > 200) undoStack.erase (undoStack.begin());
        redoStack.clear();
    }
    if (e == sameAmp)                       // a renamed pot or switch keeps its knob where it is
        for (auto& n : slotParts) if (const auto name = n.toStdString(); s.findPart (name) < 0) if (const int k = sch.findPart (name); k >= 0 && k < (int) s.parts.size() && s.parts[(size_t) k].type == sch.parts[(size_t) k].type && sch.findPart (s.parts[(size_t) k].name) < 0) n = juce::String::fromUTF8 (s.parts[(size_t) k].name.c_str());
    sch = s; sch.pedal = isPedal(); sch.rack = isRack(); if (kind != ampKind) sch.cab = -1;
    if (e == newAmp)
    {
        ++drawing; if (onNew) onNew (s);
        useDefaults = true; engine.leaveKnobs();
        std::vector<juce::String> labels; const auto d = panelDefaults (s, labels, knobs.size());
        slotParts.clear();
        for (size_t i = 0; i < knobs.size(); ++i) { knobs[i]->setLabel (i < labels.size() ? labels[i] : juce::String()); if (i < d.size()) { slotParts.push_back (d[i].first); knobs[i]->setValueNotifyingHost (d[i].second); } }
        pullKnobs(); useDefaults = false;       // the knobs are set: whatever moves them from here on counts, even before the circuit has finished building
    }
    else modified = true;
    other = false; filled = true; splittable = kind == ampKind && solder::canSplit (sch);
    engine.setSchematic (sch);
    if (onChange) onChange();
}

void CircuitSlot::audition (const Schematic* s)
{
    if (s == nullptr && ! other) return;
    other = s != nullptr; engine.setSchematic (s ? *s : sch); if (onChange) onChange();
}

void CircuitSlot::clear()
{
    other = false;     filled = false; ++drawing; removed = engine.current().get(); sch = {}; sch.title.clear(); file = juce::File(); modified = false; clearHistory(); slotParts.clear(); for (auto* k : knobs) k->setLabel ({});
    if (onLatency) onLatency(); if (onRename) onRename(); if (onChange) onChange();
}

CircuitSlot::Step CircuitSlot::now (bool other) const { return { (other ? schematicWithKnobs() : sch).toText(), file, modified, other, other && cabinetNow ? cabinetNow() : -1 }; }

bool CircuitSlot::restore (std::vector<Step>& from, std::vector<Step>& to)
{
    if (from.empty()) return false;
    const auto step = from.back(); Schematic s; std::string err; if (! Schematic::fromText (step.text, s, err)) return false;
    to.push_back (now (step.other)); from.pop_back(); if (step.other) s.cab = step.cab;
    restoring = true; setSchematic (s, step.other ? newAmp : sameAmp); restoring = false;
    if (step.other) { file = step.file; modified = step.modified; }
    return true;
}
bool CircuitSlot::undo() { return restore (undoStack, redoStack); }
bool CircuitSlot::redo() { return restore (redoStack, undoStack); }

Schematic CircuitSlot::schematicWithKnobs() const
{
    Schematic s = sch;
    for (size_t i = 0; i < slotParts.size() && i < knobs.size(); ++i)
    {
        const int k = s.findPart (slotParts[i].toStdString());
        if (k < 0) continue;
        const auto type = s.parts[(size_t) k].type; const auto name = s.parts[(size_t) k].get ("knob"); const float v = knobs[i]->get();
        for (auto& p : s.parts)     // the part itself and any ganged with it
        {
            if (p.type != type || p.get ("knob") != name) continue;
            if (type == PartType::Pot) p.params["set"] = juce::String (v * 10.0f, 2).toStdString();
            else if (const int steps = SwitchSetting (p).steps; steps > 2 || type == PartType::Rotary) p.params[type == PartType::Rotary ? "set" : "pos"] = std::to_string (1 + juce::roundToInt (v * (float) (steps - 1)));
            else if (type == PartType::Switch) p.params["set"] = ((v > 0.5f) != (p.get ("on") == "open")) ? "closed" : "open";
        }
    }
    return s;
}

juce::Result CircuitSlot::read (const juce::File& f, Schematic& s)
{
    if (f.getSize() > 4 * 1024 * 1024) return juce::Result::fail (f.getFileName() + " is too big to be a Solder file.");
    std::string err;
    if (! Schematic::fromText (f.loadFileAsString().toStdString(), s, err)) return juce::Result::fail (f.getFileName() + ": " + juce::String (err));
    return juce::Result::ok();
}
juce::Result CircuitSlot::load (const juce::File& f)
{
    Schematic s; const auto r = read (f, s); if (r.failed()) return r;
    if (s.pedal != isPedal() || s.rack != isRack()) return juce::Result::fail (f.getFileName() + (s.pedal ? " is a pedal. Open it from the Pedals page." : s.rack ? " is studio gear. Open it from the Effects page." : " is an amp. Open it from the amp's menu."));
    setSchematic (s, newAmp); file = f; modified = false; if (onChange) onChange();
    return juce::Result::ok();
}
juce::Result CircuitSlot::save (const juce::File& f, int cabinet)
{
    f.getParentDirectory().createDirectory();
    auto s = schematicWithKnobs(); if (kind == ampKind) s.cab = cabinet;
    if (! f.replaceWithText (juce::String::fromUTF8 (s.toText().c_str()), false, false, "\n")) return juce::Result::fail ("Couldn't write to " + f.getFullPathName() + ".");
    sch = s; file = f; modified = false; if (onChange) onChange();
    return juce::Result::ok();
}

void CircuitSlot::prepare (double rate, int block, const SimQuality& quality)
{
    pullKnobs(); wet.assign ((size_t) juce::jmax (64, block), 0.0f); wetRight = wet; past.fill (0); step = (float) (1.0 / (0.006 * rate)); mix = send = isOn() ? 1.0f : 0.0f; settle = heard = (int) (0.025 * rate); calm = calmFor = (int) (1.5 * rate);
    engine.prepare (rate, block, quality); if (const auto* r = engine.live(); r != nullptr && filled) lag = (float) juce::jmin (62, r->latencySamples()); else mix = lag = 0;
    if (removed.load() != engine.live()) removed = nullptr;       // it's gone, and a later circuit may get the same address
}

void CircuitSlot::processPedal (float* x, int n, float volts) noexcept
{
    const bool there = filled.load (std::memory_order_relaxed);
    if ((! there && mix == 0 && lag == 0) || n > (int) wet.size()) { engine.cpuLoad.store (0, std::memory_order_relaxed); return; }
    if (const auto* gone = removed.load(); gone != nullptr && gone != engine.live()) removed = nullptr;        // a pedal just taken off isn't heard again while its successor is being built
    const bool on1 = there && isOn() && removed.load() == nullptr, run = on1 || mix > 0 || (there && removed.load() != nullptr);
    if (run) engine.process (x, wet.data(), n, volts); else engine.cpuLoad.store (0, std::memory_order_relaxed);
    // While one pedal takes the place of another, or a new one is still settling, the sound passes by
    const float want = on1 && ! engine.swapping() ? 1.0f : 0.0f; const auto* r = engine.live(); const float g = r != nullptr ? r->outputVolts() / volts : 0.0f, late = r != nullptr && there ? (float) juce::jmin (62, r->latencySamples()) : 0.0f;
    if (r == nullptr) { mix = 0; if (lag == 0) return; }
    for (int i = 0; i < n; ++i)
    {
        // The sound that passes by is as late as the pedal. When one comes or goes, the delay glides there: a jump would be a click
        past[(size_t) pp] = x[i]; if (lag != late) lag = juce::jlimit (lag - 0.01f, lag + 0.01f, late); const int d = (int) lag; const float f = lag - (float) d, a = past[(size_t) ((pp - d) & 63)], dry = f > 0 ? a + f * (past[(size_t) ((pp - d - 1) & 63)] - a) : a; pp = (pp + 1) & 63;
        if (mix != want) mix = want > mix ? juce::jmin (want, mix + step) : juce::jmax (want, mix - step);
        x[i] = run ? dry + mix * (wet[(size_t) i] * g - dry) : dry;
    }
}

void CircuitSlot::processRack (float* l, float* r, int n, float volts) noexcept
{
    const bool there = filled.load (std::memory_order_relaxed), on1 = there && isOn(), fed = mix > 0 || send > 0; if (n > (int) wet.size() || (! on1 && ! fed && (! there || calm >= calmFor))) { engine.cpuLoad.store (0, std::memory_order_relaxed); return; }
    // Between two notes it has to come to rest, with a blank tape: what was in it when it stopped would be a thump and an old echo when it starts again. That
    // happens right after it's switched off, or before it starts if it was stopped at once
    if (! fed && calm < (on1 ? calmFor / 15 : calmFor))
    {
        if (calm == 0) engine.eraseTapes(); std::fill (wet.begin(), wet.begin() + n, 0.0f); std::copy (wet.begin(), wet.begin() + n, wetRight.begin()); engine.process (wet.data(), wet.data(), n, volts, wetRight.data(), wetRight.data()); calm += n; return;
    }
    // The unit is fed first and heard after that, and the other way round on the way out. Starting in the middle of a note would be a click on a tape echo's
    // tape, which comes back with every repeat, and a compressor needs a moment to get hold of the sound
    const float *inL = l, *inR = r;
    if (on1 ? send < 1 : mix == 0)
    {
        for (int i = 0; i < n; ++i) { send = juce::jlimit (0.0f, 1.0f, send + (on1 ? 0.5f : -0.5f) * step); const float k = send * send * (3 - 2 * send); wet[(size_t) i] = l[i] * k; wetRight[(size_t) i] = r[i] * k; } inL = wet.data(); inR = wetRight.data();
    }
    calm = 0; heard = send < 1 ? 0 : juce::jmin (settle, heard + n);
    engine.process (inL, wet.data(), n, volts, wetRight.data(), inR); const auto* now = engine.live(); if (now == nullptr) { mix = 0; return; }
    const float want = on1 && ! engine.swapping() && heard >= settle ? 1.0f : 0.0f, g = now->outputVolts() * now->outputGain() / volts;        // volts at OUT, and its level
    for (int i = 0; i < n; ++i) { if (mix != want) mix = want > mix ? juce::jmin (want, mix + step) : juce::jmax (want, mix - step); l[i] += mix * (wet[(size_t) i] * g - l[i]); r[i] += mix * (wetRight[(size_t) i] * g - r[i]); }
}
