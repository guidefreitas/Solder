// Tests of the whole plugin: audio processing, saved state, undo and the drawing board. Runs without a window or an audio device.
//   solder_plugin_tests [part of a test name]
#include "../plugin/PluginEditor.h"
#include "../plugin/OutputGuard.h"
#include "../core/Units.h"
#include <iostream>
#include <mutex>
#include <thread>
using namespace solder;

static std::atomic<int> failed { 0 }, checks { 0 }; static juce::String testName;
static void check (bool ok, const juce::String& what) { ++checks; if (! ok) { ++failed; std::cout << "FAIL  " << testName << ": " << what << std::endl; } }

// The tests play audio on their own thread and do the rest on the message thread, as a host would.
static void ui (std::function<void()> f) { juce::MessageManager::callSync (std::move (f)); }

struct Rig
{
    std::unique_ptr<SolderProcessor> p; std::unique_ptr<SolderEditor> e; juce::MidiBuffer midi; double phase = 0, rate = 48000;
    Rig (int quality = QualityMode::best) { ui ([this, quality] { p = std::make_unique<SolderProcessor>(); p->setQualityMode (quality); }); }        // Best, so that a busy computer can't change what a test hears
    ~Rig() { ui ([this] { e = nullptr; p = nullptr; }); }
    void prepare (double r = 48000, int block = 256) { rate = r; ui ([&] { p->setRateAndBufferSizeDetails (r, block); p->prepareToPlay (r, block); }); }
    void open() { ui ([this] { e.reset (dynamic_cast<SolderEditor*> (p->createEditor())); }); }
    SchematicView& view() { return e->schematicView(); }
    void settle() { for (int i = 0; i < 3000; ++i) { bool busy = false; ui ([&] { for (int k = 0; k < SolderProcessor::numSlots; ++k) { auto& s = p->slot (k); busy |= s.loaded() && s.engine.isBuilding(); s.engine.finishNow(); } }); if (! busy) break; juce::Thread::sleep (10); } ui ([] {}); }
    /** Plays a sine and returns what came out. */
    juce::AudioBuffer<float> play (double seconds, float level = 0.1f, int block = 256, bool hostBypass = false)
    {
        const int total = (int) (seconds * rate), chans = juce::jmax (p->getTotalNumInputChannels(), p->getTotalNumOutputChannels()); juce::AudioBuffer<float> all (chans, total), b (chans, block);
        for (int pos = 0; pos < total;)
        {
            const int n = juce::jmin (block, total - pos); b.setSize (chans, n, false, false, true); b.clear();
            for (int i = 0; i < n; ++i) { const float x = level * (float) std::sin (phase); phase += juce::MathConstants<double>::twoPi * 220 / rate; for (int c = 0; c < p->getTotalNumInputChannels(); ++c) b.setSample (c, i, x); }
            if (hostBypass && p->getBypassParameter() == nullptr) p->processBlockBypassed (b, midi); else p->processBlock (b, midi);
            for (int c = 0; c < chans; ++c) all.copyFrom (c, pos, b, c, 0, n); pos += n;
        }
        return all;
    }
    juce::MemoryBlock state() { juce::MemoryBlock m; ui ([&] { p->getStateInformation (m); }); return m; }
    void restore (const juce::MemoryBlock& m) { ui ([&] { p->setStateInformation (m.getData(), (int) m.getSize()); }); }
};

static bool finite (const juce::AudioBuffer<float>& b) { for (int c = 0; c < b.getNumChannels(); ++c) for (int i = 0; i < b.getNumSamples(); ++i) if (! std::isfinite (b.getSample (c, i))) return false; return true; }
static const Schematic& factoryAmp (const juce::String& part) { for (auto& f : SolderProcessor::factoryAmps()) if (f.name.containsIgnoreCase (part)) return f.amp; check (false, "no factory amp called " + part); return SolderProcessor::factoryAmps().front().amp; }
static float knobAt (SolderProcessor& p, const juce::String& label) { for (auto* k : p.knobParams) if (k->getLabelOnly() == label) return k->get(); return -1; }
static void setKnob (SolderProcessor& p, const juce::String& label, float v) { for (auto* k : p.knobParams) if (k->getLabelOnly() == label) { k->setValueNotifyingHost (v); return; } check (false, "no knob named " + label); }
static std::string netsOf (const Schematic& s)
{
    // Which pins are joined, whatever the nets are called and wherever things are drawn
    const auto n = s.extractNets(); std::map<int, std::set<std::string>> by; for (size_t i = 0; i < s.parts.size(); ++i) for (size_t k = 0; k < n.pinNet[i].size(); ++k) by[n.pinNet[i][k]].insert (s.parts[i].name + "." + std::to_string (k));
    std::set<std::string> all; for (auto& [k, v] : by) { std::string t; for (auto& x : v) t += x + " "; all.insert (t); } std::string r; for (auto& x : all) r += x + "\n"; return r;
}

// ---------------------------------------------------------------------------------------------------
static void undoAcrossAmps()
{
    Rig r; r.prepare(); juce::File dir = juce::File::createTempFile ("solder"); dir.createDirectory(); const auto a = dir.getChildFile ("a.solder"), b = dir.getChildFile ("b.solder"); auto& p = *r.p;
    ui ([&] { auto s = factoryAmp ("JCM800"); s.title = "First"; p.amp().setSchematic (s, CircuitSlot::newAmp); });
    r.settle(); juce::String first; for (auto* k : p.knobParams) if (k->getLabelOnly().isNotEmpty()) { first = k->getLabelOnly(); break; }
    int cabA = 0, cabB = 0; ui ([&] { setKnob (p, first, 0.83f); cabA = p.cabinetPreset(); p.saveSlot (p.amp(), a); auto s = factoryAmp ("AC30"); s.title = "Second"; for (auto& q : s.parts) if (q.type == PartType::Pot) q.params["set"] = "2"; b.replaceWithText (juce::String::fromUTF8 (s.toText().c_str())); });
    ui ([&] { check (p.amp().load (b).wasOk(), "opens"); cabB = p.cabinetPreset(); }); r.settle(); check (cabA != cabB, "the two amps use different cabinets");
    ui ([&] { p.amp().undo(); }); r.settle();
    ui ([&] { check (p.amp().title() == "First", "undo brings the first amp back"); check (p.amp().file == a, "its file comes back too, so Save can't overwrite the other amp"); check (! p.amp().modified, "the first amp was saved, so it isn't marked as edited"); check (std::abs (knobAt (p, first) - 0.83f) < 0.01f, "knobs come back"); check (p.cabinetPreset() == cabA, "cabinet comes back"); p.amp().redo(); }); r.settle();
    ui ([&] { check (p.amp().title() == "Second" && p.amp().file == b, "redo"); check (p.cabinetPreset() == cabB, "redo brings its cabinet"); }); dir.deleteRecursively();
}

static void undoKeepsKnobsWithinOneAmp()
{
    Rig r; r.prepare(); auto& p = *r.p; r.settle(); juce::String first; for (auto* k : p.knobParams) if (k->getLabelOnly().isNotEmpty()) { first = k->getLabelOnly(); break; }
    ui ([&] { auto s = p.amp().schematic(); for (auto& q : s.parts) if (q.type == PartType::Resistor) { q.params["value"] = "1k"; break; } p.amp().setSchematic (s, CircuitSlot::sameAmp); setKnob (p, first, 0.31f); p.amp().undo(); }); r.settle();
    ui ([&] { check (std::abs (knobAt (p, first) - 0.31f) < 0.01f, "undoing an edit leaves the knobs alone"); });
}

static void renamedKnobPart()
{
    Rig r; r.prepare(); auto& p = *r.p; r.settle(); juce::String first; for (auto* k : p.knobParams) if (k->getLabelOnly().isNotEmpty()) { first = k->getLabelOnly(); break; }
    ui ([&] { setKnob (p, first, 0.83f); auto s = p.amp().schematic(); for (auto& q : s.parts) if (q.get ("knob") == first.toStdString()) { q.name = "Renamed"; break; } p.amp().setSchematic (s, CircuitSlot::sameAmp); }); r.settle();
    ui ([&] { check (std::abs (knobAt (p, first) - 0.83f) < 0.01f, "renaming a pot keeps its knob where it was"); });
}

static void editorFollowsProcessor()
{
    Rig r; r.prepare(); r.open(); auto& p = *r.p; r.settle();
    // A host restoring its state behind an open editor, then one nudge on the board
    Rig other; ui ([&] { auto s = factoryAmp ("AC30"); s.title = "Restored"; other.p->amp().setSchematic (s, CircuitSlot::newAmp); }); r.restore (other.state()); r.settle();
    ui ([&] { r.view().selectPart (0, false); r.view().keyPressed (juce::KeyPress (juce::KeyPress::rightKey)); }); r.settle();
    ui ([&] { check (p.amp().title() == "Restored", "an edit after the host restores a session keeps the restored amp"); });
    // Tolerance set on the Parts page, then an edit on the board
    ui ([&] { auto s = p.amp().schematic(); s.unit.tolerance = 5; s.unit.number = 77; p.amp().setSchematic (s, CircuitSlot::sameAmp); }); r.settle();
    ui ([&] { r.view().selectPart (0, false); r.view().keyPressed (juce::KeyPress (juce::KeyPress::rightKey)); }); r.settle();
    ui ([&] { check (p.amp().schematic().unit.tolerance == 5 && p.amp().schematic().unit.number == 77, "an edit on the board keeps the unit chosen on the Parts page"); });
}

static void movingWires()
{
    Rig r; r.prepare(); r.open(); auto& p = *r.p; auto key = [&] (int k) { r.view().keyPressed (juce::KeyPress (k)); };
    ui ([&] {
        r.e->showPage (SolderEditor::circuitPage);
        for (auto name : { "JCM800", "AC30", "Twin" })
        {
            p.amp().setSchematic (factoryAmp (name), CircuitSlot::newAmp); r.view().schematicChanged (true); const auto& original = p.amp().schematic(); const auto nets = netsOf (original); const auto where = original.parts;
            r.view().selectAll(); for (int i = 0; i < 3; ++i) key (juce::KeyPress::rightKey); for (int i = 0; i < 3; ++i) key (juce::KeyPress::leftKey); check (netsOf (p.amp().schematic()) == nets, juce::String (name) + ": moving everything there and back keeps the connections");
            // One wire at a time, nudged three times: it can end up merged with a neighbour, and then drawn the other way round
            int broken = 0; for (size_t w = 0; w < factoryAmp (name).wires.size(); w += 7)
            {
                p.amp().setSchematic (factoryAmp (name), CircuitSlot::newAmp); r.view().schematicChanged (true); const auto a = p.amp().schematic().wires[w];
                r.view().selectWire ((int) w); for (int k : { juce::KeyPress::upKey, juce::KeyPress::rightKey, juce::KeyPress::upKey }) key (k);
                bool found = false; for (auto q : p.amp().schematic().wires) for (int turn = 0; turn < 2; ++turn, std::swap (q.x1, q.x2), std::swap (q.y1, q.y2)) found |= q.x1 == a.x1 + 1 && q.y1 == a.y1 - 2 && q.x2 == a.x2 + 1 && q.y2 == a.y2 - 2; if (! found) ++broken;
            }
            check (broken == 0, juce::String (name) + ": " + juce::String (broken) + " wires didn't move with the arrow keys");
        }
    });
}

static void fitShowsTheWholeDrawing()
{
    Rig r; r.open(); ui ([&] { for (auto& f : SolderProcessor::factoryAmps()) { r.e->setSize (900, 560); r.p->amp().setSchematic (f.amp, CircuitSlot::newAmp); r.e->showPage (SolderEditor::circuitPage); r.view().sync(); r.view().zoomToFit(); check (r.view().showsEverything(), f.name + " fits in the smallest window"); } });
}

static void unsavedEditsSurviveReopening()
{
    Rig r; r.prepare(); auto& p = *r.p; r.settle();
    ui ([&] { auto s = p.amp().schematic(); s.title = "Edited"; p.amp().setSchematic (s, CircuitSlot::sameAmp); p.pedal (1).setSchematic (SolderProcessor::factoryPedals().front().amp, CircuitSlot::newAmp); p.pedal (1).modified = true; });
    Rig q; q.restore (r.state()); ui ([&] { check (q.p->amp().modified, "an edited amp is still marked as edited"); check (q.p->pedal (1).modified && ! q.p->pedal (0).modified, "an edited pedal too"); });
    Rig z; Rig y; y.restore (z.state()); ui ([&] { check (! y.p->amp().modified, "an untouched amp isn't"); });
}

static void stateRoundTrip()
{
    Rig r; r.prepare(); auto& p = *r.p; juce::Random rnd (5);
    ui ([&] { p.amp().setSchematic (factoryAmp ("AC30"), CircuitSlot::newAmp); p.pedal (0).setSchematic (SolderProcessor::factoryPedals()[0].amp, CircuitSlot::newAmp); p.pedal (2).setSchematic (SolderProcessor::factoryPedals()[1].amp, CircuitSlot::newAmp); }); r.settle();
    ui ([&] { for (auto* q : p.getParameters()) if (q->getName (64) != "Bypass") q->setValueNotifyingHost (rnd.nextFloat()); });
    Rig q; q.prepare(); q.restore (r.state()); q.settle();
    ui ([&] { int off = 0; auto& a = p.getParameters(); auto& b = q.p->getParameters(); for (int i = 0; i < a.size(); ++i) if (const bool sw = dynamic_cast<juce::AudioParameterBool*> (a[i]) != nullptr; sw ? (a[i]->getValue() > 0.5f) != (b[i]->getValue() > 0.5f) : std::abs (a[i]->getValue() - b[i]->getValue()) > 0.011f) { ++off; std::cout << "  " << a[i]->getName (64) << " " << a[i]->getValue() << " became " << b[i]->getValue() << "\n"; } check (off == 0, juce::String (off) + " parameters changed in a save and restore"); check (q.p->pedal (2).title() == p.pedal (2).title() && ! q.p->pedal (1).loaded(), "pedals return to their places"); });
    // Damaged state must never crash
    auto m = r.state(); for (int i = 0; i < 40; ++i) { auto d = m; for (int k = 0; k < 1 + i % 9; ++k) static_cast<char*> (d.getData())[8 + rnd.nextInt ((int) d.getSize() - 8)] = (char) rnd.nextInt (256); if (i % 5 == 0) d.setSize ((size_t) rnd.nextInt ((int) d.getSize())); q.restore (d); } q.restore (m); q.settle(); check (finite (q.play (0.05)), "still plays after damaged states");
}

static void variac()
{
    Rig r; r.prepare(); auto& p = *r.p; auto loud = [] (const juce::AudioBuffer<float>& b) { return b.getRMSLevel (0, b.getNumSamples() / 2, b.getNumSamples() / 2); };
    ui ([&] { p.set ("cab", 0); p.amp().setSchematic (factoryAmp ("1987"), CircuitSlot::newAmp); }); r.settle(); const float full = loud (r.play (1, 0.3f));
    auto ht = [&] { float top = 0; ui ([&] { for (auto& v : p.amp().engine.current()->nodeVolts) top = juce::jmax (top, v.load()); }); return top; }; r.play (3, 0); const float volts = ht();
    ui ([&] { p.set ("variac", 80); }); r.play (3, 0); check (std::abs (ht() / volts - 80 / 120.0f) < 0.03f, "at 80 V the high voltage is " + juce::String (ht()) + " instead of " + juce::String (volts)); const auto b = r.play (1, 0.3f); check (finite (b) && loud (b) < 0.8f * full && loud (b) > 0.2f * full, "at 80 V it plays at " + juce::String (loud (b) / full) + " of normal");
    // Another amp starts at this voltage, and a saved project brings it back. One from before there was a Variac plays at 120 V
    ui ([&] { p.amp().setSchematic (factoryAmp ("1987"), CircuitSlot::newAmp); }); r.settle(); r.play (0.6, 0); check (std::abs (ht() / volts - 80 / 120.0f) < 0.03f, "a new amp starts at the Variac's voltage");
    const auto m = r.state(); Rig q; q.prepare(); q.restore (m); check (q.p->params.getRawParameterValue ("variac")->load() == 80, "the setting is saved");
    auto old = juce::ValueTree::fromXml (*SolderProcessor::getXmlFromBinary (m.getData(), (int) m.getSize())); old.removeChild (old.getChildWithProperty ("id", "variac"), nullptr); juce::MemoryBlock before; SolderProcessor::copyXmlToBinary (*old.createXml(), before); q.restore (before); check (q.p->params.getRawParameterValue ("variac")->load() == 120, "older projects play at 120 V");
}

static double partOf (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b, double from, double to, double rate);
static void powerLine()
{
    Rig r; r.prepare(); auto& p = *r.p; auto at = [] (SolderProcessor& q, const char* id) { return q.params.getRawParameterValue (id)->load(); }; auto text = [&] (SolderProcessor& q) { return q.params.getParameter ("variac")->getCurrentValueAsText(); };
    ui ([&] { p.set ("cab", 0); p.amp().setSchematic (factoryAmp ("Champ"), CircuitSlot::newAmp); }); r.settle(); r.open();
    ui ([&] { p.set ("variac", 90); check (text (p) == "90", "90 V on a 120 V line"); p.set ("lineVoltage", 1); check (text (p) == "180", "the same on a 240 V line reads " + text (p)); auto* v = p.params.getParameter ("variac"); check (std::abs (v->convertFrom0to1 (v->getValueForText ("230")) - 115) < 0.01f, "230 V can be typed"); check (v->getText (0, 9) == "120" && v->getText (1, 9) == "280", "the range is 120 to 280 V"); });
    ui ([&] { std::function<juce::Slider* (juce::Component&)> find = [&] (juce::Component& c) -> juce::Slider* { for (auto* k : c.getChildren()) { if (auto* s = dynamic_cast<juce::Slider*> (k); s != nullptr && s->getTitle() == "Variac") return s; if (auto* s = find (*k)) return s; } return nullptr; };
        auto* s = find (*r.e); check (s != nullptr, "there is a Variac knob"); if (s == nullptr) return; auto snap = [&] (double v) { return s->snapValue (v, juce::Slider::absoluteDrag); }; check (s->getTextFromValue (s->getValue()) == "180", "the knob reads 180 V"); check (snap (90.3) == 90.5, "whole volts at 240 V"); p.set ("lineVoltage", 0); check (snap (90.6) == 91 && s->getTextFromValue (s->getValue()) == "90", "and at 120 V"); p.set ("lineVoltage", 1); check (snap (90.3) == 90.5, "right after changing over"); });
    // On either voltage the circuit gets the same. The frequency changes it
    auto twin = [&] (float volts, float hertz) { auto q = std::make_unique<Rig>(); ui ([&] { q->p->set ("cab", 0); q->p->set ("lineVoltage", volts); q->p->set ("lineFrequency", hertz); q->p->amp().setSchematic (factoryAmp ("Champ"), CircuitSlot::newAmp); }); q->prepare(); q->settle(); return q->play (0.5); };
    const auto us = twin (0, 1), eu = twin (1, 1), fifty = twin (1, 0); check (partOf (us, eu, 0, 0.5, 48000) < -150, "120 and 240 V sound the same"); const double d = partOf (us, fifty, 0.1, 0.5, 48000); check (d > -90 && d < -15, "50 Hz differs by " + juce::String (d) + " dB");
    // Saved with the project. Older ones play at 120 V and 60 Hz, or at 50 Hz if their amp was drawn for it. A rig leaves the line alone
    ui ([&] { p.set ("lineFrequency", 0); }); const auto m = r.state(); Rig q; q.prepare(); q.restore (m); check (at (*q.p, "lineVoltage") == 1 && at (*q.p, "lineFrequency") == 0 && at (*q.p, "variac") == 90, "the line is saved");
    auto older = [&] (bool drawnFor50) { auto t = juce::ValueTree::fromXml (*SolderProcessor::getXmlFromBinary (m.getData(), (int) m.getSize())); for (auto* id : { "lineVoltage", "lineFrequency" }) t.removeChild (t.getChildWithProperty ("id", id), nullptr); if (drawnFor50) t.setProperty ("amp", t["amp"].toString().replace ("freq=60", "freq=50"), nullptr); juce::MemoryBlock b; SolderProcessor::copyXmlToBinary (*t.createXml(), b); q.restore (b); return at (*q.p, "lineVoltage") == 0 && at (*q.p, "lineFrequency") == (drawnFor50 ? 0 : 1); };
    check (older (false), "older projects are on 120 V and 60 Hz"); check (older (true), "an older amp drawn for 50 Hz stays there");
    ui ([&] { for (auto& g : RigLibrary::readyMade()) if (g.name.contains ("brown sound")) check (p.loadRig (g).wasOk(), "rig loads"); check (at (p, "lineVoltage") == 1 && at (p, "lineFrequency") == 0 && text (p) == "180", "a rig keeps the line, and its 90 V are 180 V here"); });
}

// ------------------------------------------------------------------------------------------- Rigs
/** Rigs and favorites in a folder of their own, never the ones of the person at this computer. */
struct RigFolder
{
    juce::File dir = juce::File::createTempFile ("rigs"), folder = RigLibrary::folder(), stars = RigLibrary::favoritesFile();
    RigFolder() { dir.createDirectory(); RigLibrary::folder() = dir.getChildFile ("Solder Rigs"); RigLibrary::favoritesFile() = dir.getChildFile ("Favorites.txt"); }
    ~RigFolder() { RigLibrary::folder() = folder; RigLibrary::favoritesFile() = stars; dir.deleteRecursively(); }
};

static void readyMadeRigs()
{
    Rig r; r.prepare(); juce::StringArray names; check (RigLibrary::readyMade().size() >= 15, "there are ready-made rigs");
    for (auto& q : RigLibrary::readyMade()) ui ([&]
    {
        check (! names.contains (q.name), q.name + ": the name is taken"); names.add (q.name); check (q.about.isNotEmpty(), q.name + " says what it is");
        const auto e = r.p->loadRig (q); check (e.wasOk(), q.name + ": " + e.getErrorMessage()); if (e.failed()) return;
        check (r.p->rigTitle() == q.name && ! r.p->rigChanged(), q.name + ": loaded, unchanged"); check (r.p->amp().title() == q.amp, q.name + ": its amp"); check (r.p->cabinetPreset() >= 0, q.name + ": its cabinet");
        // Every knob it mentions is where it says
        auto knobs = [&] (const juce::XmlElement* x, CircuitSlot& s) { for (auto& item : juce::StringArray::fromTokens (x->getStringAttribute ("settings"), ",", "")) { const auto n = item.upToFirstOccurrenceOf ("=", false, false).trim(), v = item.fromFirstOccurrenceOf ("=", false, false).trim(); float at = -1; for (auto* k : s.knobs) if (k->getLabelOnly() == n) at = k->get(); check (std::abs (at - (v == "on" ? 1.0f : v == "off" ? 0.0f : v.getFloatValue() / 10)) < 0.01f, q.name + ": " + n + " is at " + juce::String (at * 10, 1) + ", not " + v); } };
        knobs (q.xml->getChildByName ("amp"), r.p->amp()); int n = 0; for (auto* x : q.xml->getChildWithTagNameIterator ("pedal")) { check (r.p->pedal (n).loaded() && r.p->pedal (n).isOn() && r.p->pedal (n).title() == x->getStringAttribute ("name"), q.name + ": pedal " + juce::String (n + 1)); knobs (x, r.p->pedal (n++)); } for (; n < SolderProcessor::numPedals; ++n) check (! r.p->pedal (n).loaded(), q.name + ": no other pedals");
    });
    RigPreset bad; ui ([&] { const auto was = r.p->rigTitle(); for (auto* t : { "<rig name='x' cabinet='4x12 closed back'><amp name='Nothing'/></rig>", "<rig name='x' cabinet='4x12 closed back'><amp name='Marshall JCM800 2203' settings='Volum=3'/></rig>", "<rig name='x' cabinet='nothing'><amp name='Marshall JCM800 2203'/></rig>", "<rig name='x' cabinet='4x12 closed back'><amp name='Marshall JCM800 2203'/><settings>nonsense=1</settings></rig>", "<rig name='x'><solder amp='rubbish'/></rig>" }) { check (RigPreset::parse (t, bad).wasOk() && r.p->loadRig (bad).failed(), "refuses " + juce::String (t)); check (r.p->rigTitle() == was && ! r.p->rigChanged(), "and leaves the sound alone"); } check (RigPreset::parse ("<rig version='2'/>", bad).failed() && RigPreset::parse ("solder 1", bad).failed(), "refuses files it can't know"); });
}

static void savedRigs()
{
    RigFolder folder; Rig r; r.prepare(); auto& p = *r.p; RigLibrary lib; const auto f = RigLibrary::fileFor ("Mine: AC/DC?"); juce::String title; auto at = [&p] (const juce::String& id) { return p.get (id); };
    ui ([&] { p.amp().setSchematic (factoryAmp ("AC30"), CircuitSlot::newAmp); setKnob (p, "Treble", 0.83f); for (auto& d : SolderProcessor::factoryPedals()) if (d.name.contains ("RAT")) p.pedal (1).setSchematic (d.amp, CircuitSlot::newAmp); p.pedal (1).on->setValueNotifyingHost (0); p.set ("roomon", 1); p.set ("variac", 100); p.set ("micAdist", 12); p.addEqBand (EqBand::peak, 800, -4); p.set ("input", 5); p.set ("quality", 1); p.amp().file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("private.solder"); }); r.settle();
    ui ([&] { check (! p.rigChanged(), "no rig, nothing to change"); check (p.saveRig (f, "Mine: AC/DC?", "Crunch", "Notes & <more>").wasOk(), "saves"); check (! p.rigChanged(), "saved, unchanged"); check (! f.loadFileAsString().contains ("private.solder"), "no paths of this computer in the file"); check (lib.refresh() && lib.saved().size() == 1 && lib.saved()[0].about == "Notes & <more>" && lib.saved()[0].name == "Mine: AC/DC?" && lib.saved()[0].amp.contains ("AC30") && lib.saved()[0].pedals == "ProCo RAT", "the library lists it"); });
    const auto original = r.play (0.3);
    ui ([&] { setKnob (p, "Treble", 0.4f); check (p.rigChanged(), "turning a knob counts as a change"); setKnob (p, "Treble", 0.83f); check (! p.rigChanged(), "turning it back doesn't"); p.set ("input", -3); p.set ("output", 2); p.set ("quality", 0); check (! p.rigChanged(), "the player's own levels don't either"); p.set ("roomon", 0); check (p.rigChanged(), "the room does"); check (p.loadRig (RigLibrary::readyMade().front()).wasOk(), "another rig"); }); r.settle();
    ui ([&] { check (p.pedal (1).loaded() == false && at ("variac") == 120 && ! p.eqBands()[0].type && at ("roomon") == 0, "nothing of the first one is left"); check (std::abs (at ("input") + 3) < 0.01f && std::abs (at ("output") - 2) < 0.01f && at ("quality") == 0, "input, output and quality stay"); check (p.loadRig (lib.saved()[0]).wasOk(), "and back"); }); r.settle();
    ui ([&] { check (p.amp().title().contains ("AC30") && std::abs (knobAt (p, "Treble") - 0.83f) < 0.01f, "amp and knobs"); check (p.pedal (1).loaded() && ! p.pedal (1).isOn() && ! p.pedal (0).loaded(), "the pedal, switched off, in its place"); check (at ("roomon") == 1 && at ("variac") == 100 && std::abs (at ("micAdist") - 12) < 0.05f && p.eqBands()[0].type == EqBand::peak, "room, mains, mic and equalizer"); check (std::abs (at ("input") + 3) < 0.01f, "input still the player's"); check (! p.rigChanged(), "unchanged after loading"); });
    // A session remembers the rig, and whether it was changed
    ui ([&] { p.set ("roomon", 0); }); const auto st = r.state(); Rig other; other.prepare(); other.restore (st); ui ([&] { check (other.p->rigTitle() == "Mine: AC/DC?" && other.p->rigChanged(), "a project remembers its rig"); check (std::abs (other.p->get ("input") + 3) < 0.01f, "and its input level"); });
    // Go back, and forth
    ui ([&] { check (p.loadRig (RigLibrary::readyMade()[4]).wasOk() && p.canGoBack(), "a third"); title = p.amp().title(); p.goBack(); check (p.amp().title().contains ("AC30") && at ("roomon") == 0 && p.rigTitle() == "Mine: AC/DC?" && p.rigChanged(), "back to the sound before, changes included"); p.goBack(); check (p.amp().title() == title && ! p.rigChanged(), "and forth"); });
    // Favorites live next to the rigs of this computer
    ui ([&] { lib.setFavorite (lib.saved()[0], true); lib.setFavorite (RigLibrary::readyMade()[2], true); RigLibrary two; two.refresh(); check (two.isFavorite (lib.saved()[0]) && two.isFavorite (RigLibrary::readyMade()[2]) && ! two.isFavorite (RigLibrary::readyMade()[0]), "another window sees the favorites"); });
}

static void rigsWhilePlaying()
{
    // Changing rigs in the middle of a note: silent in between, and never a bang
    Rig r; r.prepare(); auto& p = *r.p; const auto& all = RigLibrary::readyMade(); ui ([&] { p.loadRig (all[3]); }); r.settle(); juce::Thread::sleep (300); r.play (0.6); float normal = 0; std::atomic<bool> stop { false }; std::vector<float> peaks; juce::AudioBuffer<float> sound;
    for (int k : { 1, 12, 3 })
    {
        const auto was = r.play (0.4); std::thread audio ([&] { stop = false; peaks.clear(); while (! stop) { const auto b = r.play (0.02); check (finite (b), "no broken samples"); peaks.push_back (b.getMagnitude (0, b.getNumSamples())); juce::Thread::sleep (4); } });
        juce::Thread::sleep (100); ui ([&] { check (p.loadRig (all[(size_t) k]).wasOk(), "loads"); }); for (int i = 0; i < 800; ++i) { bool busy = false; ui ([&] { for (int s = 0; s < SolderProcessor::numSlots; ++s) busy |= p.slot (s).loaded() && p.slot (s).engine.isBuilding(); busy |= p.cab.busy(); }); if (! busy) break; juce::Thread::sleep (10); }
        juce::Thread::sleep (900); stop = true; audio.join(); const auto now = r.play (0.4); normal = juce::jmax (was.getMagnitude (0, was.getNumSamples()), now.getMagnitude (0, now.getNumSamples())); const float top = *std::max_element (peaks.begin(), peaks.end()), low = *std::min_element (peaks.begin(), peaks.end());
        check (low < 1e-4f, all[(size_t) k].name + ": quiet in between"); check (top < normal * 2.5f, all[(size_t) k].name + ": peak " + juce::String (top) + " while changing, " + juce::String (normal) + " in normal playing"); check (now.getMagnitude (0, now.getNumSamples()) > 0.01f, "and it plays again");
    }
}

static void rigsPage()
{
    RigFolder folder; Rig r; r.prepare(); r.open(); auto& p = *r.p;
    ui ([&]
    {
        auto& e = *r.e; auto& g = e.rigPage(); e.showPage (SolderEditor::rigsPage); const auto all = RigLibrary::readyMade().size(); check (g.showing().size() == all, "lists everything"); g.setSearch ("gilmour hiwatt"); check (g.showing().size() == 2, "search looks at names and amps"); g.setSearch ("xyzzy"); check (g.showing().empty(), "nothing found"); g.setSearch ({});
        size_t sum = 0; for (int f = 0; f < 4; ++f) { g.setFilter (RigsPage::group0 + f); check (! g.showing().empty(), "every group has something"); sum += g.showing().size(); } check (sum == all, "each rig in one group"); g.setFilter (RigsPage::favorites); check (g.showing().empty(), "no favorites yet"); g.library().setFavorite (RigLibrary::readyMade()[1], true); g.setFilter (RigsPage::favorites); check (g.showing().size() == 1, "one favorite"); g.setFilter (RigsPage::everything);
        g.step (1); check (p.rigTitle() == RigLibrary::readyMade()[0].name, "the arrows start at the top"); g.step (1); check (p.rigTitle() == RigLibrary::readyMade()[1].name, "go on"); g.step (-1); g.step (-1); check (p.rigTitle() == RigLibrary::readyMade().back().name, "and wrap around");
        check (! g.store ("  ", "Lead", {}), "needs a name"); check (g.store ("One", "Lead", "Mine"), "stores"); check (g.current() != nullptr && ! g.current()->readyMade() && g.showing().size() == all + 1, "and shows it"); check (! g.store ("One", "Lead", {}), "asks before replacing one"); check (g.store ("One", "Clean", {}), "then does"); check (g.current()->group == "Clean", "with the new settings");
        p.set ("roomon", p.get ("roomon") > 0.5f ? 0.0f : 1.0f); check (p.rigChanged(), "changed"); g.save (false); check (! p.rigChanged(), "Save keeps the change"); const auto f = g.current()->file; e.loadRig (RigLibrary::readyMade()[0]); e.openFile (f); check (p.rigTitle() == "One", "opens a rig file");
        // Too narrow for eight pages is no reason to lose one
        for (int w : { 900, 1000, 1180, 1220 }) { e.setSize (w, 640); juce::Array<juce::Rectangle<int>> seen; for (auto* c : e.getChildren()) if (auto* b = dynamic_cast<juce::TextButton*> (c); b != nullptr && b->isVisible() && b->getY() < 52) { check (b->getWidth() >= 26 && b->getRight() <= w, "the top bar has room for " + b->getButtonText() + " at " + juce::String (w)); for (auto& q : seen) check (! q.intersects (b->getBounds()), "no buttons on top of each other"); seen.add (b->getBounds()); } }
    });
}

static void bypassing()
{
    for (bool host : { false, true })
    {
        Rig r; r.prepare(); r.settle(); r.play (0.2); auto* by = r.p->params.getParameter ("bypass"); if (! host || r.p->getBypassParameter() != nullptr) by->setValueNotifyingHost (1); const auto turn = r.play (0.1, 0.1f, 256, host); const auto b = r.play (0.1, 0.1f, 256, host); const juce::String w (host ? "host bypass: " : "bypass: ");
        check (r.p->getBypassParameter() != nullptr, w + "the host knows the bypass switch"); check (std::abs (b.getRMSLevel (0, 0, b.getNumSamples()) - 0.0707f) < 0.002f && std::abs (b.getRMSLevel (1, 0, b.getNumSamples()) - 0.0707f) < 0.002f, w + "both channels get the guitar");
        // Delayed as much as the plugin says it is: correlate against the sine that went in
        const double w0 = juce::MathConstants<double>::twoPi * 220 / r.rate, start = r.phase - w0 * b.getNumSamples(); const int late = r.p->getLatencySamples(); float worst = 0; for (int i = 0; i < b.getNumSamples(); ++i) worst = juce::jmax (worst, std::abs (b.getSample (0, i) - 0.1f * (float) std::sin (start + w0 * (i - late)))); check (worst < 1e-3f, w + "lined up with the reported delay of " + juce::String (late) + " samples (off by " + juce::String (worst, 4) + ")");
        float jump = 0; for (int i = 1; i < turn.getNumSamples(); ++i) jump = juce::jmax (jump, std::abs (turn.getSample (0, i) - turn.getSample (0, i - 1))); check (jump < 0.08f, w + "no click (step of " + juce::String (jump, 3) + ")");
    }
}

static void ratesAndBlocks()
{
    Rig r; juce::MidiBuffer m; for (double rate : { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 }) for (int block : { 1, 17, 64, 512 }) { r.prepare (rate, block); const auto b = r.play (0.05, 0.3f, block); const juce::String at = juce::String (rate) + " Hz, " + juce::String (block) + " samples"; check (finite (b), at + ": clean numbers"); check (b.getMagnitude (0, b.getNumSamples()) > 1e-4f, at + ": makes sound"); }
    r.prepare (48000, 128); check (finite (r.play (0.1, 0.3f, 4096)), "a block bigger than announced"); juce::AudioBuffer<float> none (2, 0); r.p->processBlock (none, m);
    juce::AudioBuffer<float> bad (2, 128); for (int i = 0; i < 128; ++i) bad.setSample (0, i, i % 3 == 0 ? std::numeric_limits<float>::quiet_NaN() : i % 3 == 1 ? std::numeric_limits<float>::infinity() : 1e20f); r.p->processBlock (bad, m); check (finite (bad), "bad input numbers don't get out"); const auto after = r.play (0.5); check (finite (after) && after.getMagnitude (0, after.getNumSamples()) < 8.0f, "and it recovers");
}

static void oversamplingChange()
{
    Rig r; r.prepare(); r.settle(); double before = 0, after = 0; ui ([&] { before = r.p->amp().engine.current()->internalRate(); r.p->params.getParameter ("quality")->setValueNotifyingHost (1.0f); r.p->prepareToPlay (48000, 256); }); r.settle(); ui ([&] { after = r.p->amp().engine.current()->internalRate(); }); check (before == 96000 && after == 384000, "8x applies when playback starts (" + juce::String (after) + ")");
}

static void busLayouts()
{
    using C = juce::AudioChannelSet; for (auto& [in, out] : { std::pair { C::mono(), C::mono() }, { C::mono(), C::stereo() }, { C::stereo(), C::stereo() } }) { Rig r; bool ok = false; ui ([&] { juce::AudioProcessor::BusesLayout l; l.inputBuses.add (in); l.outputBuses.add (out); ok = r.p->setBusesLayout (l); }); check (ok, "accepts " + in.getDescription() + " to " + out.getDescription()); r.prepare(); r.settle(); const auto b = r.play (0.2); check (finite (b) && b.getMagnitude (0, b.getNumSamples()) > 1e-3f, "plays " + in.getDescription() + " to " + out.getDescription()); }
}

static void changingAmpsWhilePlaying()
{
    Rig r; r.prepare(); auto& amps = SolderProcessor::factoryAmps(); auto& boxes = SolderProcessor::factoryPedals(); float peak = 0; bool ok = true;
    for (size_t i = 0; i < amps.size(); ++i) { ui ([&] { r.p->amp().setSchematic (amps[i].amp, CircuitSlot::newAmp); if (i < boxes.size()) r.p->pedal ((int) i % 3).setSchematic (boxes[i].amp, CircuitSlot::newAmp); if (i % 3 == 2) r.p->swapPedals (0, 1); if (i == 4) r.p->pedal (2).clear(); }); const auto a = r.play (0.1, 0.3f); r.settle(); const auto b = r.play (0.4, 0.3f); ok &= finite (a) && finite (b); peak = juce::jmax (peak, a.getMagnitude (0, a.getNumSamples()), b.getMagnitude (0, b.getNumSamples())); check (b.getMagnitude (b.getNumSamples() / 2, b.getNumSamples() / 2) > 1e-3f, amps[i].name + " makes sound"); }
    check (ok, "clean numbers"); check (peak < 8, "no bangs (peak " + juce::String (peak, 2) + ")");
}

static void cabinets()
{
    Rig r; r.prepare(); r.settle(); auto& p = *r.p; auto n = cabinetPresets().size();
    for (size_t i = 0; i < n; ++i) { ui ([&] { p.setCabinet (cabinetPresets()[i].spec); check (p.cabinetPreset() == (int) i, "cabinet " + juce::String (i) + " is recognised"); p.set ("roomon", i % 2 ? 1.0f : 0.0f); p.set ("micBon", 1); }); juce::Thread::sleep (60); const auto b = r.play (0.15); check (finite (b) && b.getMagnitude (0, b.getNumSamples()) > 1e-4f, "cabinet " + juce::String (i)); }
    juce::Random rnd (3); for (int i = 0; i < 25; ++i) { ui ([&] { for (auto* q : p.getParameters()) if (auto* w = dynamic_cast<juce::AudioProcessorParameterWithID*> (q)) if (w->paramID.startsWith ("room") || w->paramID.startsWith ("mic") || (w->paramID.startsWith ("cab") && w->paramID != "cab")) q->setValueNotifyingHost (rnd.nextFloat() < 0.2f ? (float) rnd.nextInt (2) : rnd.nextFloat()); }); juce::Thread::sleep (40); const auto b = r.play (0.05); check (finite (b) && b.getMagnitude (0, b.getNumSamples()) < 30, "random cabinet and room " + juce::String (i) + ": " + juce::String (b.getMagnitude (0, b.getNumSamples()))); }
}

static void longConvolution()
{
    juce::Random rnd (7); for (int len : { 1, 100, 128, 129, 2048, 2049, 16384, 40000 }) for (int chans : { 1, 2 })
    {
        juce::AudioBuffer<float> ir (chans, len); for (int c = 0; c < chans; ++c) for (int i = 0; i < len; ++i) ir.setSample (c, i, rnd.nextFloat() < 0.01f || i == len - 1 || i < 3 ? rnd.nextFloat() - 0.5f : 0.0f);
        LongConvolver conv (ir, 48000); const int N = 50000; std::vector<float> in ((size_t) N), l (in), r (in); std::vector<double> want[2] { std::vector<double> ((size_t) N), std::vector<double> ((size_t) N) }; for (int i = 0; i < N; ++i) if (rnd.nextFloat() < 0.02f) in[(size_t) i] = rnd.nextFloat() - 0.5f;
        for (int c = 0; c < 2; ++c) for (int k = 0; k < len; ++k) if (const float h = ir.getSample (juce::jmin (c, chans - 1), k); h != 0) for (int i = k; i < N; ++i) want[c][(size_t) i] += (double) h * in[(size_t) (i - k)];
        for (int again = 0; again < 2; ++again)
        {
            conv.reset (again == 1); for (int pos = 0; pos < N;) { const int n = juce::jmin (N - pos, again ? 64 : 1 + rnd.nextInt (700)); conv.process (in.data() + pos, l.data() + pos, r.data() + pos, n); pos += n; }
            double worst = 0; for (int i = 0; i < N; ++i) worst = juce::jmax (worst, std::abs (l[(size_t) i] - want[0][(size_t) i]), std::abs (r[(size_t) i] - want[1][(size_t) i])); check (worst < 1e-4, juce::String (len) + " samples, " + juce::String (chans) + " channels: off by " + juce::String (worst, 7));
        }
    }
}

// Listening in the room: two ears instead of the microphones
static void inTheRoom()
{
    auto ready = [] (Rig& r) { for (int i = 0; i < 400 && (i < 10 || r.p->cab.busy()); ++i) juce::Thread::sleep (20); };
    auto loud = [] (const juce::AudioBuffer<float>& b, int ch) { return juce::Decibels::gainToDecibels (b.getRMSLevel (ch, b.getNumSamples() / 2, b.getNumSamples() / 2)); };
    auto text = [] (std::initializer_list<float> v) { juce::StringArray a; for (float x : v) a.add (juce::String (x, 3)); return " (" + a.joinIntoString (", ") + ")"; };
    Rig r; r.prepare(); r.settle(); auto& p = *r.p; const auto old = r.state(); check (p.get ("inRoom") < 0.5f, "off by default");
    // Noise, as one tone may meet a hole in the room's response
    auto noise = [&] (Rig& q, double seconds) { juce::Random rnd (5); const int n = 256, total = (int) (seconds * q.rate) / n; juce::AudioBuffer<float> all (2, total * n), b (2, n); for (int k = 0; k < total; ++k) { for (int i = 0; i < n; ++i) { const float x = 0.02f * (rnd.nextFloat() - 0.5f); b.setSample (0, i, x); b.setSample (1, i, x); } q.p->processBlock (b, q.midi); for (int c = 0; c < 2; ++c) all.copyFrom (c, k * n, b, c, 0, n); } return all; };
    const auto mics = noise (r, 1); ui ([&] { p.set ("inRoom", 1); }); ready (r); noise (r, 0.4); const auto ears = noise (r, 1); check (finite (ears) && std::abs (loud (ears, 0) - loud (mics, 0)) < 5, "about as loud as the microphones" + text ({ loud (ears, 0), loud (ears, 1), loud (mics, 0) }));
    ui ([&] { p.set ("micAlevel", 12); p.set ("iron", 1); p.set ("micBon", 1); p.set ("roomon", 1); p.set ("roomMicX", 10); }); ready (r); noise (r, 0.4); const auto same = noise (r, 1); check (std::abs (loud (same, 0) - loud (ears, 0)) < 0.3f && std::abs (loud (same, 1) - loud (ears, 1)) < 0.3f, "the strips aren't heard" + text ({ loud (same, 0), loud (ears, 0) }));
    float lean[3]; int k = 0; for (float turn : { 90.0f, -90.0f, 0.0f }) { ui ([&] { p.set ("youTurn", turn); p.set ("youX", 50); p.set ("roomPanels", 80); }); ready (r); noise (r, 0.4); const auto b = noise (r, 1); lean[k++] = loud (b, 0) - loud (b, 1); }
    check (lean[0] > 1.5f && lean[1] < -1.5f && std::abs (lean[2]) < 0.8f, "turned right, the amp is on the left" + text ({ lean[0], lean[1], lean[2] }));
    // Saved and restored, and an older project comes back with the microphones
    const auto s = r.state(); r.restore (old); check (p.get ("inRoom") < 0.5f && std::abs (p.get ("youTurn") - 30) < 0.5f, "the state from before"); r.restore (s); check (p.get ("inRoom") > 0.5f && std::abs (p.get ("youX") - 50) < 0.2f, "saved with the project");
    { auto xml = juce::AudioProcessor::getXmlFromBinary (s.getData(), (int) s.getSize()); auto t = juce::ValueTree::fromXml (*xml); int gone = 0; for (int i = t.getNumChildren(); --i >= 0;) { const auto id = t.getChild (i)["id"].toString(); if (id == "inRoom" || id.startsWith ("you")) { t.removeChild (i, nullptr); ++gone; } } juce::MemoryBlock mb; juce::AudioProcessor::copyXmlToBinary (*t.createXml(), mb); r.restore (mb); check (gone == 5 && p.get ("inRoom") < 0.5f, "a state from before this existed plays the microphones"); }
    // A stereo amp, then many places in many rooms at three rates
    ui ([&] { p.amp().setSchematic (factoryAmp ("JC-120"), CircuitSlot::newAmp); p.set ("inRoom", 1); }); r.settle(); ready (r); r.play (0.3); auto b = r.play (0.4); check (finite (b) && b.getMagnitude (0, b.getNumSamples()) > 1e-3f, "stereo amp");
    juce::Random rnd (11); for (int i = 0; i < 12; ++i) { ui ([&] { for (auto* id : { "roomWidth", "roomLength", "roomHeight", "roomCabX", "roomCabY", "youX", "youY", "youHeight", "youTurn", "cabCount", "roomPanels" }) p.params.getParameter (id)->setValueNotifyingHost (i == 0 ? 0.0f : i == 1 ? 1.0f : rnd.nextFloat()); }); if (i % 4 == 3) { r.prepare (i == 3 ? 44100 : 96000, 64); r.settle(); } ready (r); b = r.play (0.2, 0.1f, 64); const float m = b.getMagnitude (0, b.getNumSamples()); check (finite (b) && m < 30 && m > 1e-4f, "place " + juce::String (i) + text ({ m })); }
    // Switching while playing: no click, so no step between samples much larger than in the steady sound
    Rig q; q.prepare(); q.settle(); auto step = [] (const juce::AudioBuffer<float>& x) { float m = 0; for (int c = 0; c < 2; ++c) for (int i = 1; i < x.getNumSamples(); ++i) m = juce::jmax (m, std::abs (x.getSample (c, i) - x.getSample (c, i - 1))); return m; };
    q.play (0.5); float steady = step (q.play (0.3)); ui ([&] { q.p->set ("inRoom", 1); }); ready (q); const float on = step (q.play (0.1)); q.play (0.5); steady = juce::jmax (steady, step (q.play (0.3))); ui ([&] { q.p->set ("inRoom", 0); }); const float off = step (q.play (0.3)); check (on < 1.6f * steady && off < 1.6f * steady, "no click" + text ({ on, off, steady }));
}

static void roomAfterRateChange()
{
    // The room was built at one rate, switched off, and comes back at another
    Rig r; ui ([&] { r.p->set ("roomon", 1); r.p->set ("micAon", 0); }); r.prepare (48000); r.settle(); r.play (0.1); ui ([&] { r.p->set ("roomon", 0); }); r.prepare (96000); r.settle(); r.play (0.1); ui ([&] { r.p->set ("roomon", 1); }); for (int i = 0; i < 200 && (i < 10 || r.p->cab.busy()); ++i) juce::Thread::sleep (20);
    const auto b = r.play (0.5); Rig q; ui ([&] { q.p->set ("roomon", 1); q.p->set ("micAon", 0); }); q.prepare (96000); q.settle(); const auto c = q.play (0.6); const float x = b.getRMSLevel (0, 40000, 8000), y = c.getRMSLevel (0, 48000, 8000); check (x > 1e-4f && std::abs (x / y - 1) < 0.1f, "the room sounds the same as one built at that rate (" + juce::String (x, 4) + ", " + juce::String (y, 4) + ")");
}

static void damagedCircuits()
{
    Rig r; r.prepare(); juce::Random rnd (9); int built = 0;
    for (int i = 0; i < 24; ++i)
    {
        auto s = i % 2 ? SolderProcessor::factoryPedals()[(size_t) i % SolderProcessor::factoryPedals().size()].amp : factoryAmp ("Champ"); s.pedal = false;
        for (int k = 0; k < 1 + i % 5; ++k) { if (rnd.nextBool() && ! s.wires.empty()) s.wires.erase (s.wires.begin() + rnd.nextInt ((int) s.wires.size())); else if (rnd.nextBool()) s.parts.erase (s.parts.begin() + rnd.nextInt ((int) s.parts.size())); else { auto& q = s.parts[(size_t) rnd.nextInt ((int) s.parts.size())]; if (q.params.count ("value")) q.params["value"] = rnd.nextBool() ? "1p" : "1G"; } }
        ui ([&] { r.p->amp().setSchematic (s, CircuitSlot::newAmp); }); r.settle(); const auto b = r.play (0.05, 0.5f); check (finite (b) && b.getMagnitude (0, b.getNumSamples()) < 60, "damaged circuit " + juce::String (i)); ui ([&] { bool e = false; for (auto& d : r.p->amp().engine.diagnostics()) e |= d.error; built += ! e; });
    }
    check (built > 0, "some still play");
    // Far more pots than any amp has
    Schematic s; s.title = "Pots"; s.parts.push_back (s.makePart (PartType::Input, 0, 0)); s.parts.push_back (s.makePart (PartType::Output, 20, 0)); for (int i = 0; i < 300; ++i) { auto q = s.makePart (PartType::Pot, 40, i * 12); q.name = "P" + std::to_string (i); s.parts.push_back (q); auto g = s.makePart (PartType::Ground, q.pin (0).x, q.pin (0).y); s.parts.push_back (g); auto h = s.makePart (PartType::Ground, q.pin (2).x, q.pin (2).y); s.parts.push_back (h); }
    ui ([&] { r.p->amp().setSchematic (s, CircuitSlot::newAmp); }); r.settle(); check (finite (r.play (0.05)), "300 pots don't crash it");
}

static void units()
{
    for (double v : { 999.9, 999.6, 0.9999, 999999.0, 9.996e-7, 4700.0, 0.022e-6, 1.0, 12.5e3 }) { const auto t = formatValue (v); double back = 0; check (t.find ('e') == std::string::npos && parseValue (t, back) && std::abs (back / v - 1) < 0.006, juce::String (v) + " is written as " + t); }
}

static void removedPedalStaysSilent()
{
    Rig r; r.prepare(); auto& p = *r.p; auto& boxes = SolderProcessor::factoryPedals(); ui ([&] { p.pedal (0).setSchematic (boxes[0].amp, CircuitSlot::newAmp); }); r.settle(); r.play (0.1); p.pedalsOnly = true;
    ui ([&] { p.pedal (0).clear(); }); r.play (0.05); ui ([&] { p.pedal (0).setSchematic (boxes[1].amp, CircuitSlot::newAmp); });
    const auto b = r.play (0.01); check (std::abs (b.getMagnitude (0, b.getNumSamples()) - 0.1f) < 0.005f, "the signal passes untouched while the new pedal is being built"); r.settle(); r.play (0.1); check (std::abs (r.play (0.05).getMagnitude (0, 2400) - 0.1f) > 0.005f, "then the new pedal is heard");
}

static void unbuildableAtANewRate()
{
    Rig r; r.prepare(); r.settle(); ui ([&] { auto s = r.p->amp().schematic(); for (auto& q : s.parts) if (q.type == PartType::Resistor) { q.params["value"] = "nonsense"; break; } r.p->amp().setSchematic (s, CircuitSlot::sameAmp); }); r.settle();
    ui ([&] { check (! r.p->amp().engine.diagnostics().empty(), "the problem is reported"); }); r.prepare (96000, 256); ui ([&] { r.p->amp().engine.finishNow(); check (r.p->amp().engine.live() != nullptr && r.p->amp().engine.live()->internalRate() == 96000 , "the last working version plays at the new rate"); check (! r.p->amp().engine.diagnostics().empty(), "and the problem is still reported"); });
}

static void savedFileNames()
{
    const juce::File d = juce::File::createTempFile ("names"); d.createDirectory(); check (withEnding (d.getChildFile ("AC30 v1.2"), "solder").getFileName() == "AC30 v1.2.solder", "a dot in the name isn't an ending"); check (withEnding (d.getChildFile ("a.solder"), "solder").getFileName() == "a.solder", "an ending isn't added twice");
    d.getChildFile ("b.wav").create(); check (withEnding (d.getChildFile ("b"), "wav") != d.getChildFile ("b.wav"), "a file the dialog didn't ask about isn't replaced"); d.deleteRecursively();
}

static void stereoAmp()
{
    // The JC-120: dry on the left, chorus on the right, a microphone for each, and everything back as it was for the next amp
    Rig r; r.prepare(); auto& p = *r.p; auto now = [&p] (const char* id) { return p.params.getRawParameterValue (id)->load(); };
    auto apart = [] (const juce::AudioBuffer<float>& b) { double d = 0, e = 0; for (int i = b.getNumSamples() / 2; i < b.getNumSamples(); ++i) { d += juce::square ((double) b.getSample (0, i) - b.getSample (1, i)); e += juce::square ((double) b.getSample (0, i)); } return std::sqrt (d / juce::jmax (1e-12, e)); };
    auto choose = [&] (const char* name) { ui ([&] { p.amp().setSchematic (factoryAmp (name), CircuitSlot::newAmp); }); r.settle(); };
    choose ("AC30"); const char* ids[] = { "micAtype", "micAy", "micApan", "micBon", "micBtype", "micBdist", "micBpan" }; std::vector<float> before; for (auto* id : ids) before.push_back (now (id)); check (apart (r.play (0.5)) == 0, "a one-output amp plays the same on both sides");
    choose ("JC-120"); check (now ("micBon") > 0.5f && now ("micApan") < -50 && now ("micBpan") > 50 && now ("micAx") < 0 && now ("micBx") > 0, "a microphone in front of each speaker"); check (p.cabSettings().stereo, "the cabinet knows it's stereo");
    juce::Thread::sleep (300); auto b = r.play (1.5); check (finite (b) && apart (b) > 0.2, "the two sides differ with the chorus on");
    ui ([&] { p.set ("cab", 0); setKnob (p, "Chorus", 0); setKnob (p, "Reverb", 0); }); r.play (1); check (apart (r.play (0.5)) < 0.03, "and match with it off"); ui ([&] { p.set ("cab", 1); setKnob (p, "Chorus", 1); p.set ("roomon", 1); }); juce::Thread::sleep (1500); check (finite (r.play (0.5)), "with the room microphone too");
    ui ([&] { p.set ("roomon", 0); }); const auto saved = r.state(); Rig q; q.restore (saved); q.prepare(); q.settle(); check (q.p->amp().schematic().stereo() && q.p->params.getRawParameterValue ("micBon")->load() > 0.5f, "a saved session comes back in stereo"); check (apart (q.play (1.5)) > 0.2, "and sounds like it");
    ui ([&] { p.amp().undo(); }); r.settle(); check (p.amp().title().contains ("AC30"), "undo goes back to the other amp"); for (size_t i = 0; i < before.size(); ++i) check (std::abs (now (ids[i]) - before[i]) < 0.06f, juce::String ("undo puts back ") + ids[i]);
    choose ("JC-120"); choose ("AC30"); for (size_t i = 0; i < before.size(); ++i) check (std::abs (now (ids[i]) - before[i]) < 0.06f, juce::String ("the next amp gets back ") + ids[i]); r.play (0.3); check (apart (r.play (0.5)) == 0, "one output again");
    choose ("JC-120"); r.play (0.1); p.mixAmp = true; ui ([&] { p.set ("cab", 0); }); r.play (0.2); check (apart (r.play (0.3)) == 0, "a capture for a model is mixed to one signal");
}

static void autoLevel()
{
    // Plucked notes: a hard attack that rings out. Returns the peak and the loudest note of the last part, in volts, and checks the limit.
    Rig r; r.prepare(); auto& p = *r.p; p.pedalsOnly = true; const float volts = SolderProcessor::inputVolts; double t = 0;
    auto pluck = [&] (double seconds, float level, const juce::String& what, float hum = 0)
    {
        juce::AudioBuffer<float> b (2, 256); float last = 0, top = 0, jump = 0, before = 0; const int blocks = (int) (seconds * r.rate / 256);
        for (int k = 0; k < blocks; ++k)
        {
            b.clear(); for (int i = 0; i < 256; ++i, t += 1 / r.rate) { const double n = std::fmod (t, 0.5), w = juce::MathConstants<double>::twoPi * t; b.setSample (0, i, level * (float) (std::exp (-n * 5) * juce::jmin (1.0, n * 1000) * (0.7 * std::sin (w * 196) + 0.3 * std::sin (w * 1180))) + hum * (float) std::sin (w * 50)); }
            juce::AudioBuffer<float> in (b); p.processBlock (b, r.midi); for (int i = 0; i < 256; ++i) { const float y = b.getSample (0, i); top = juce::jmax (top, std::abs (y)); if (k >= blocks - 200) last = juce::jmax (last, std::abs (y)); jump = juce::jmax (jump, std::abs (y - before)); before = y; }
        }
        if (p.autoLevelOn()) check (top * volts <= 0.50001f, what + ": never above 0.5 V (" + juce::String (top * volts, 4) + ")"); check (jump < 0.06f, what + ": no click (step of " + juce::String (jump, 3) + ")"); return last * volts;
    };
    auto near = [] (float v, float want, const juce::String& what) { check (std::abs (v / want - 1) < 0.12f, what + ": " + juce::String (v, 3) + " V, expected about " + juce::String (want, 3)); };
    ui ([&] { p.set ("autoLevel", 1); });
    near (pluck (8, 0.08f, "weak pickup"), 0.5f, "a weak pickup is raised");
    const float g = p.autoGain.load(); pluck (20, 0, "hum", 0.003f); check (p.autoGain.load() == g, "hum and silence don't change the gain");
    near (pluck (5, 0.02f, "soft playing"), 0.125f, "five seconds of playing at a quarter of the level stay that soft");
    near (pluck (4, 0.95f, "active pickup"), 0.5f, "an active pickup comes down at once"); const float hot = p.autoGain.load(); pluck (4, 0.95f, "active pickup again"); check (std::abs (p.autoGain.load() / hot - 1) < 0.03f, "and the gain then stays put");
    pluck (1, 4.0f, "far too hot"); near (pluck (50, 0.08f, "back to the weak pickup"), 0.5f, "changing guitars is followed");
    ui ([&] { p.set ("autoLevel", 0); }); pluck (0.5, 0.08f, "switching off"); near (pluck (2, 0.08f, "off"), 0.08f * volts * 0.93f, "switched off, the Input knob is back in charge");
    Rig q; q.prepare(); ui ([&] { q.p->set ("autoLevel", 1); }); q.p->pedalsOnly = true; q.play (3, 0.004f); check (q.p->autoGain.load() == 1.0f, "hum alone isn't raised");
}

static double levelOf (const juce::AudioBuffer<float>& b, double from) { const int a = (int) (b.getNumSamples() * from); return juce::Decibels::gainToDecibels (b.getRMSLevel (0, a, b.getNumSamples() - a), -200.0f); }
static float steepest (const juce::AudioBuffer<float>& b) { float j = 0; for (int i = 1; i < b.getNumSamples(); ++i) j = juce::jmax (j, std::abs (b.getSample (0, i) - b.getSample (0, i - 1))); return j; }
static const Schematic& factoryPedal (const juce::String& part) { for (auto& f : SolderProcessor::factoryPedals()) if (f.name.containsIgnoreCase (part)) return f.amp; check (false, "no pedal called " + part); return SolderProcessor::factoryPedals().front().amp; }

static void guitarInTheChain()
{
    // Off by default. On, with the same guitar on both sides, an amp sounds as before; the knobs and the cable do what they should
    Rig r; r.prepare(); auto& p = *r.p; r.settle(); check (! p.guitarOn() && ! p.amp().engine.quality().guitar, "off until it's switched on");
    auto put = [&] (std::initializer_list<std::pair<const char*, float>> v) { ui ([&] { for (auto& [id, x] : v) p.set (id, x); for (int i = 0; i < SolderProcessor::numSlots; ++i) p.slot (i).engine.setQuality (p.qualityFor (p.slot (i))); }); r.settle(); };
    r.play (1); const double plain = levelOf (r.play (0.5), 0); put ({ { "guitar", 1 } }); check (p.amp().engine.quality().guitar, "the amp is made ready for it"); auto b = r.play (1); check (finite (b), "finite"); check (steepest (r.play (0.2)) < 0.5f, "no spikes");
    const double same = levelOf (r.play (0.5), 0); check (std::abs (same - plain) < 0.3, "the same guitar and cable change nothing (" + juce::String (same - plain, 2) + " dB)");
    put ({ { "guitarVolume", 0 } }); r.play (1); check (levelOf (r.play (0.5), 0) < plain - 40, "volume at 0 is silent"); put ({ { "guitarVolume", 7 } }); r.play (1); const double seven = levelOf (r.play (0.5), 0); check (seven < plain - 3 && seven > plain - 30, "volume at 7: " + juce::String (seven - plain, 1) + " dB");

    // What it's plugged into: the first pedal that's on. Changing that with the volume down makes no burst
    ui ([&] { p.pedal (1).setSchematic (factoryPedal ("Fuzz Face"), CircuitSlot::newAmp); }); r.settle(); r.play (0.5); check (p.pluggedInto() == 2 && p.pedal (1).engine.plug.here && ! p.amp().engine.plug.here, "plugged into the second pedal, the first there is");
    ui ([&] { p.pedal (0).setSchematic (factoryPedal ("Tube Screamer"), CircuitSlot::newAmp); }); r.settle(); r.play (0.2); check (p.pluggedInto() == 1 && p.pedal (0).engine.plug.here && ! p.pedal (1).engine.plug.here, "then into the first");
    ui ([&] { for (int i = 0; i < 2; ++i) p.pedal (i).on->setValueNotifyingHost (0); }); r.play (0.5); check (p.pluggedInto() == 0 && p.amp().engine.plug.here, "and into the amp with both off");
    put ({ { "guitarVolume", 0 } }); r.play (1); p.pedalsOnly = true; for (float on : { 1.0f, 0.0f, 1.0f, 0.0f }) { ui ([&] { p.pedal (0).on->setValueNotifyingHost (on); }); const auto s = r.play (0.1); check (s.getMagnitude (0, 0, s.getNumSamples()) < 0.02f, "a footswitch with the volume at 0 lets nothing through"); }

    // The Fuzz Face cleans up with the guitar's volume, and its drawn guitar has no say any more
    ui ([&] { p.pedal (0).clear(); p.pedal (1).on->setValueNotifyingHost (1); }); put ({ { "guitarVolume", 10 } }); r.play (1); const double fuzz = levelOf (r.play (0.5), 0);
    ui ([&] { for (auto* k : p.pedal (1).knobs) if (k->getLabelOnly() == "Guitar") k->setValueNotifyingHost (0.3f); }); r.play (0.5); check (std::abs (levelOf (r.play (0.5), 0) - fuzz) < 0.1, "the pedal's own Guitar knob does nothing now");
    put ({ { "guitar", 0 } }); r.play (1); check (levelOf (r.play (0.5), 0) < fuzz - 3, "without the model it does");
    for (double rate : { 44100.0, 96000.0, 192000.0 }) for (int mode : { (int) QualityMode::eco, (int) QualityMode::best }) { put ({ { "guitar", 1 }, { "guitarPickup", 4 } }); ui ([&] { p.setQualityMode (mode); }); r.prepare (rate, 100); r.settle(); check (finite (r.play (0.3, 0.4f, 33)), "finite at " + juce::String (rate)); }
}

static void guitarWhilePlaying()
{
    // Everything about it is changed in the middle of a note, by hand and by switching
    Rig r; r.prepare(); auto& p = *r.p; r.settle(); p.pedalsOnly = true; r.play (0.2); const float usual = steepest (r.play (0.2)); juce::Random rnd (7);
    for (int i = 0; i < 40; ++i) { ui ([&] { const char* ids[] = { "guitar", "guitarVolume", "guitarTone", "guitarCable", "guitarPickup", "myPickup", "myCable" }; auto* q = p.params.getParameter (ids[rnd.nextInt (7)]); q->setValueNotifyingHost (rnd.nextFloat()); if (i % 3 == 0) q = p.params.getParameter ("guitar"), q->setValueNotifyingHost (i % 2 ? 1.0f : 0.0f); }); const auto b = r.play (0.05); check (finite (b) && steepest (b) < usual * 6, "a jump of " + juce::String (steepest (b) / usual, 1) + " times the steepest part of the note"); }
}

static void guitarIsSaved()
{
    // The guitar to be heard belongs to projects and rigs. The switch and the player's own set-up belong to projects, and stay when a rig loads
    Rig a; a.prepare(); auto& p = *a.p; ui ([&] { p.set ("guitar", 1); p.set ("guitarVolume", 6.5f); p.set ("guitarPickup", 2); p.set ("guitarCable", 12); p.set ("myPickup", 3); p.set ("myCable", 8); }); a.settle(); const auto m = a.state();
    Rig b; b.prepare(); b.restore (m); b.settle(); ui ([&] { auto& q = *b.p; check (q.guitarOn() && q.guitarSpec() == p.guitarSpec(), "a project brings everything back"); check (q.loadRig (RigLibrary::readyMade().front()).wasOk(), "rig loads"); }); b.settle();
    ui ([&] { auto& q = *b.p; const auto g = q.guitarSpec(); check (q.guitarOn() && g.mine == 3 && std::abs (g.myCable - 8) < 0.01, "a rig leaves the switch and your own guitar alone"); check (g.volume == 1 && g.pickup == 0 && std::abs (g.cable - 5) < 0.01, "and brings its own settings"); });
    // A project from before there was a guitar
    ui ([&] { juce::ValueTree t; { auto x = juce::AudioProcessor::getXmlFromBinary (m.getData(), (int) m.getSize()); t = juce::ValueTree::fromXml (*x); } for (int i = t.getNumChildren(); --i >= 0;) if (const auto id = t.getChild (i)["id"].toString(); id.startsWith ("guitar") || id.startsWith ("my")) t.removeChild (i, nullptr);
        juce::MemoryBlock old; juce::AudioProcessor::copyXmlToBinary (*t.createXml(), old); p.setStateInformation (old.getData(), (int) old.getSize()); check (! p.guitarOn() && p.get ("guitarVolume") == 10, "an older project opens without it"); });
    ui ([&] { p.set ("myPickup", 2); p.set ("myCable", 3); p.rememberSetup(); SolderProcessor q; check (q.guitarSpec().mine == 2 && std::abs (q.guitarSpec().myCable - 3) < 0.01 && ! q.guitarOn(), "your set-up is there in the next project"); p.set ("myPickup", 0); p.set ("myCable", 5); p.rememberSetup(); });
    a.open(); ui ([&] { a.e->showPage (SolderEditor::guitarPage); a.e->guitarPageView().refresh(); a.e->createComponentSnapshot (a.e->getLocalBounds()); });
}

static double partOf (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b, double from, double to, double rate)      // how much two recordings differ, in dB of the first
{
    double d = 0, e = 0; for (int i = (int) (from * rate); i < (int) (to * rate); ++i) { d += juce::square ((double) a.getSample (0, i) - b.getSample (0, i)); e += juce::square ((double) a.getSample (0, i)); } return 10 * std::log10 (juce::jmax (1e-20, d) / juce::jmax (1e-20, e));
}

static void qualityModes()
{
    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        Rig r; r.prepare (rate, 256); auto& p = *r.p; ui ([&] { p.set ("cab", 0); p.amp().setSchematic (factoryAmp ("Mark IIC"), CircuitSlot::newAmp); p.pedal (0).setSchematic (SolderProcessor::factoryPedals()[0].amp, CircuitSlot::newAmp); }); r.settle(); r.play (0.1); const int late = p.getLatencySamples(); const juce::String at (juce::String (rate) + " Hz, ");
        auto now = [&] (int slot) { const auto* q = p.slot (slot).engine.live(); return std::pair { q->internalRate(), q->isSplit() }; }; auto choose = [&] (int m) { ui ([&] { p.setQualityMode (m); }); r.settle(); r.play (0.1); check (p.getLatencySamples() == late && p.amp().engine.live()->latencySamples() + p.pedal (0).engine.live()->latencySamples() == late, at + QualityMode::names()[m] + " keeps the delay of " + juce::String (late) + " samples"); };
        const double full = rate * AmpEngine::factorFor (0, rate), low = rate == 44100 ? 44100 : 48000; check (now (0) == std::pair { full, false }, at + "Best is the project's own setting");
        choose (QualityMode::eco); check (now (0) == std::pair { low, true } && now (1).first == low, at + "Eco is split and at the lowest rate (" + juce::String (now (0).first) + ")"); check (finite (r.play (0.2)), at + "Eco: clean numbers");
        choose (QualityMode::normal); check (now (0) == std::pair { rate == 44100 ? 88200.0 : 96000.0, true }, at + "Normal is split at about 96 kHz (" + juce::String (now (0).first) + ")"); choose (QualityMode::best); check (now (0) == std::pair { full, false }, at + "back to Best");
        // The two rates have to be lined up: play the same through each, quietly, and compare
        juce::AudioBuffer<float> heard[2]; int k = 0; for (int m : { QualityMode::best, QualityMode::eco }) { Rig q (m); ui ([&] { q.p->set ("cab", 0); q.p->amp().setSchematic (factoryAmp ("Champ"), CircuitSlot::newAmp); }); q.prepare (rate, 256); q.settle(); heard[k++] = q.play (0.6, 0.002f); }
        const double d = partOf (heard[0], heard[1], 0.3, 0.6, rate); check (d < -34, at + "Eco lines up with Best (" + juce::String (d, 1) + " dB)");
    }
    // Kept for the computer, not the project
    Rig a (QualityMode::eco), b (QualityMode::best); ui ([&] { check (a.p->qualityMode() == QualityMode::best, "every Solder shares the mode"); a.p->setQualityMode (QualityMode::normal); const QualityMode other; check (other.get() == QualityMode::normal, "it's there the next time"); a.p->setQualityMode (QualityMode::best); });
    const auto m = a.state(); ui ([&] { a.p->setQualityMode (QualityMode::eco); }); a.restore (m); ui ([&] { check (a.p->qualityMode() == QualityMode::eco, "a project doesn't bring its own mode"); });
}

static void rendersAtBest()
{
    juce::AudioBuffer<float> heard[3]; int k = 0;
    for (int m : { QualityMode::best, QualityMode::eco, QualityMode::normal }) { Rig r (m); ui ([&] { r.p->amp().setSchematic (factoryAmp ("5150"), CircuitSlot::newAmp); r.p->setNonRealtime (true); }); r.prepare(); heard[k++] = r.play (0.4); }
    check (partOf (heard[0], heard[1], 0, 0.4, 48000) < -150 && partOf (heard[0], heard[2], 0, 0.4, 48000) < -150, "a render is the same in every mode");
    Rig r (QualityMode::eco); r.prepare(); ui ([&] { r.p->amp().setSchematic (factoryAmp ("Mark IIC"), CircuitSlot::newAmp); }); r.settle(); r.play (0.1); check (r.p->amp().engine.live()->isSplit(), "playing live in Eco");
    r.p->setNonRealtime (true); r.play (0.01); const auto* q = r.p->amp().engine.live(); check (! q->isSplit() && q->internalRate() == 96000, "a render that starts without preparing again is full from its first block"); r.p->setNonRealtime (false); juce::Thread::sleep (150); r.settle(); r.play (0.1); check (r.p->amp().engine.live()->isSplit(), "and live playing goes back to Eco");
}

static void changingQualityWhilePlaying()
{
    // The same notes through two copies. One changes its quality and changes back
    struct Case { const char* amp; double rate; int block; SimQuality to; double during, after; };
    for (auto& c : { Case { "Mark IIC", 48000, 256, { 0, true, 0 }, -55, -80 }, Case { "5150", 96000, 512, { 0, true, 0 }, -45, -70 }, Case { "Deluxe Reverb", 48000, 64, { 0, false, 1 }, -30, -40 }, Case { "JC-120", 96000, 512, { 0, false, 1 }, -35, -45 }, Case { "Mark IIC", 96000, 128, { 0, true, 1 }, -20, -60 } })
    {
        Rig a, b; juce::AudioBuffer<float> x[5], y[5]; Rig* both[] = { &a, &b }; const juce::String at (juce::String (c.amp) + " at " + juce::String (c.rate) + ", " + juce::String (c.block) + ": ");
        for (auto* r : both) { ui ([&] { r->p->set ("cab", 0); r->p->amp().setSchematic (factoryAmp (c.amp), CircuitSlot::newAmp); }); r->prepare (c.rate, c.block); r->settle(); }
        auto play = [&] (int i, double s) { x[i] = a.play (s, 0.1f, c.block); y[i] = b.play (s, 0.1f, c.block); };
        play (0, 0.5); check (partOf (x[0], y[0], 0.1, 0.5, c.rate) < -150, at + "the copies are the same");
        auto mode = [&] { ui ([&] { b.p->forced = c.to; }); juce::Thread::sleep (120); b.settle(); }; mode(); play (1, 0.5); ui ([&] { b.p->forced.reset(); }); juce::Thread::sleep (120); b.settle(); play (2, 0.5);
        auto step = [] (const juce::AudioBuffer<float>& q) { float s = 0; for (int i = 1; i < q.getNumSamples(); ++i) s = juce::jmax (s, std::abs (q.getSample (0, i) - q.getSample (0, i - 1))); return s; };
        const double d = partOf (x[1], y[1], 0, 0.5, c.rate), e = partOf (x[2], y[2], 0.1, 0.5, c.rate), first = partOf (x[1], y[1], 0, 0.01, c.rate);
        std::cout << "  " << at << "lighter " << d << " dB (first 10 ms " << first << "), back again " << e << " dB, steps " << step (x[1]) << " " << step (y[1]) << " " << step (y[2]) << std::endl;
        check (d < c.during, at + "the lighter version stays close (" + juce::String (d, 1) + " dB)"); check (e < c.after, at + "and coming back continues as if nothing had happened (" + juce::String (e, 1) + " dB)");
        check (step (y[1]) < 1.15f * step (x[1]) + 0.002f && step (y[2]) < 1.15f * step (x[2]) + 0.002f, at + "no click");
    }
}

static double toneOf (const juce::AudioBuffer<float>& b, int ch, double hz, double rate)       // amplitude of one frequency in the second half
{
    const int n0 = b.getNumSamples() / 2, n = b.getNumSamples() - n0; std::complex<double> sum = 0; double all = 0; for (int i = 0; i < n; ++i) { const double w = 1 - std::cos (juce::MathConstants<double>::twoPi * i / n); sum += w * b.getSample (ch, n0 + i) * std::polar (1.0, -juce::MathConstants<double>::twoPi * hz * i / rate); all += w; } return 2 * std::abs (sum) / all;
}

static void speakerLoadsTheAmp()
{
    // Without the cabinet's sound, so what differs is what the amp does into another speaker
    auto step = [] (const juce::AudioBuffer<float>& q) { float s = 0; for (int i = 1; i < q.getNumSamples(); ++i) s = juce::jmax (s, std::abs (q.getSample (0, i) - q.getSample (0, i - 1))); return s; };
    auto drawn = factoryAmp ("JCM800"); for (auto& part : drawn.parts) if (part.type == PartType::Speaker) part.params.erase ("load");
    Rig a, b, old; for (auto* r : { &a, &b, &old }) { ui ([&] { r->p->set ("cab", 0); r->p->amp().setSchematic (r == &old ? drawn : factoryAmp ("JCM800"), CircuitSlot::newAmp); }); r->prepare(); r->settle(); }
    const auto x0 = a.play (0.4), y0 = b.play (0.4), z0 = old.play (0.4); check (partOf (x0, y0, 0.1, 0.4, 48000) < -150, "the copies are the same");
    const auto first = b.p->cabSettings().cab; int far = -1; for (size_t i = 0; i < cabinetPresets().size(); ++i) if (juce::String (cabinetPresets()[i].name).contains ("EVM12L")) far = (int) i; check (far > 0, "there is an EVM12L cabinet");
    auto change = [&] (const CabinetSpec& c) { ui ([&] { b.p->setCabinet (c); old.p->setCabinet (c); }); juce::Thread::sleep (250); b.settle(); old.settle(); };
    change (cabinetPresets()[(size_t) far].spec); const auto x1 = a.play (0.4), y1 = b.play (0.4), z1 = old.play (0.4); change (first); const auto x2 = a.play (1.0), y2 = b.play (1.0);
    const double other = partOf (x1, y1, 0.1, 0.4, 48000), back = partOf (x2, y2, 0.7, 1.0, 48000); std::cout << "  another speaker " << other << " dB, back again " << back << " dB, steps " << step (x1) << " " << step (y1) << " " << step (x2) << " " << step (y2) << std::endl;
    // On the way back the other speaker, whose steps are larger, is still fading out for 20 ms
    check (other > -30, "another speaker changes what the amp does"); check (back < -35, "and the first one brings it back"); check (step (y1) < 1.6f * step (x1) && step (y2) < juce::jmax (1.3f * step (x2), step (y1)), "no click");
    Rig same; ui ([&] { same.p->set ("cab", 0); same.p->amp().setSchematic (drawn, CircuitSlot::newAmp); }); same.prepare(); same.settle(); same.play (0.4); check (partOf (same.play (0.4), z1, 0, 0.4, 48000) < -150, "an amp saved with its own load keeps it");
    // Open and closed boxes in turn, mid-note
    { int open = -1, closed = -1; for (size_t i = 0; i < cabinetPresets().size(); ++i) { auto& c = cabinetPresets()[i].spec; if (c.speaker == cabinetPresets()[(size_t) far].spec.speaker) continue; if (c.open > 0.1) open = (int) i; if (c.open == 0) closed = (int) i; } check (open >= 0 && closed >= 0, "there are open and closed cabinets");
      float most = 0; for (int i = 0; i < 6; ++i) { change (cabinetPresets()[(size_t) (i % 2 ? closed : open)].spec); const auto y = b.play (0.3); check (finite (y), "open and closed in turn"); most = juce::jmax (most, step (y)); } std::cout << "  open and closed in turn: steps " << most << std::endl; check (most < 2.0f * step (x1), "no click between open and closed"); }
    // A project brings its speaker back
    change (cabinetPresets()[(size_t) far].spec); Rig q; q.prepare(); q.restore (b.state()); q.settle(); check (q.p->cabinetPreset() == far, "the cabinet is restored"); bool loaded = false; for (auto& part : q.p->amp().engine.withCabinet (q.p->amp().schematic()).parts) if (part.type == PartType::Speaker) { double w = 0; parseValue (part.get ("watts"), w); loaded = std::abs (w - 300) < 1; } check (loaded, "and so is its load");
}

static void equalizerFilters()
{
    auto band = [] (int type, double hz, double gain, double q, int slope = 0) { EqBand b; b.type = type; b.hz = hz; b.gain = gain; b.q = q; b.slope = slope; return b; };
    auto near = [] (double v, double want, double tol, const juce::String& what) { check (std::abs (v - want) < tol, what + ": " + juce::String (v, 3) + ", expected " + juce::String (want, 3)); };
    // Landmarks every textbook gives
    const double sr = 48000; auto at = [&] (const EqBand& b, double f) { return Equalizer::responseDb (b, f, sr); };
    near (at (band (EqBand::peak, 1000, 9, 2), 1000), 9, 0.01, "peak at its centre"); near (at (band (EqBand::peak, 1000, 9, 2), 20), 0, 0.02, "peak far away"); near (at (band (EqBand::lowShelf, 200, -12, 0.71), 10), -12, 0.1, "low shelf below"); near (at (band (EqBand::lowShelf, 200, -12, 0.71), 200), -6, 0.05, "low shelf at its corner"); near (at (band (EqBand::lowShelf, 200, -12, 0.71), 8000), 0, 0.05, "low shelf above");
    near (at (band (EqBand::highShelf, 3000, 6, 0.71), 3000), 3, 0.05, "high shelf at its corner"); near (at (band (EqBand::highShelf, 3000, 6, 0.71), 20000), 6, 0.1, "high shelf above"); near (at (band (EqBand::highShelf, 3000, 6, 0.71), 100), 0, 0.02, "high shelf below"); near (at (band (EqBand::bandPass, 1000, 0, 2), 1000), 0, 0.01, "band pass at its centre"); check (at (band (EqBand::notch, 1000, 0, 4), 1000) < -100, "notch at its centre");
    for (int s = 0; s < 3; ++s) { const double fall = 12 << s; near (at (band (EqBand::highPass, 400, 0, 0.70710678, s), 400), -3.01, 0.02, "high pass corner"); near (at (band (EqBand::highPass, 400, 0, 0.70710678, s), 100) - at (band (EqBand::highPass, 400, 0, 0.70710678, s), 50), fall, 0.3, "high pass slope"); near (at (band (EqBand::lowPass, 200, 0, 0.70710678, s), 200), -3.01, 0.02, "low pass corner"); near (at (band (EqBand::lowPass, 200, 0, 0.70710678, s), 800) - at (band (EqBand::lowPass, 200, 0, 0.70710678, s), 1600), fall, 0.3, "low pass slope"); }
    // What is played is what is drawn, for ten points at once
    for (double rate : { 44100.0, 96000.0 })
    {
        Equalizer::Bands all { band (EqBand::highPass, 60, 0, 0.71, 1), band (EqBand::lowShelf, 150, 5, 0.6), band (EqBand::peak, 300, -7, 1.5), band (EqBand::peak, 700, 4, 3), band (EqBand::peak, 1500, -3, 0.5), band (EqBand::notch, 2500, 0, 5), band (EqBand::peak, 3300, 8, 2), band (EqBand::highShelf, 5000, -4, 0.71), band (EqBand::peak, 9000, 3, 1), band (EqBand::lowPass, 12000, 0, 0.71, 2) };
        for (double f : { 41.0, 100.0, 310.0, 1000.0, 3100.0, 9000.0, 15000.0 })
        {
            Equalizer e; e.prepare (rate); const int n = (int) rate; juce::AudioBuffer<float> b (2, n); for (int i = 0; i < n; ++i) { b.setSample (0, i, 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * f * i / rate)); b.setSample (1, i, -0.25f * b.getSample (0, i)); }
            for (int pos = 0; pos < n; pos += 100) e.process (b.getWritePointer (0) + pos, b.getWritePointer (1) + pos, juce::jmin (100, n - pos), all, true, 2.0); double want = 2; for (auto& q : all) want += Equalizer::responseDb (q, f, rate);
            near (20 * std::log10 (toneOf (b, 0, f, rate) / 0.5), want, 0.05, juce::String (f) + " Hz at " + juce::String (rate)); near (toneOf (b, 1, f, rate) / toneOf (b, 0, f, rate), 0.25, 1e-3, "right channel");
        }
    }
    // Without points nothing changes, also when 0 dB has a rounding error, as on Apple silicon
    for (double level : { 2.7e-7, -2.7e-7 }) { Equalizer e; e.prepare (sr); float l[256], r[256]; bool same = true; for (int i = 0; i < 256; ++i) l[i] = r[i] = 0.5f - (float) i * 1e-5f; e.process (l, r, 256, {}, true, level); for (int i = 0; i < 256; ++i) same = same && l[i] == 0.5f - (float) i * 1e-5f && r[i] == l[i]; check (same, "0 dB without points leaves every sample as it was"); }
    // Moving, switching and retyping points while a low tone plays: no clicks, nothing runs away
    Equalizer e; e.prepare (sr); Equalizer::Bands w; juce::Random rnd (11); float last = 0, step = 0, prior = 0, top = 0; bool on = true; double level = 0; const int N = 256;
    for (int k = 0; k < 6000; ++k)
    {
        if (k % 20 == 0) { auto& b = w[(size_t) rnd.nextInt (3)]; const int what = rnd.nextInt (6); if (what == 0) b.type = rnd.nextInt (EqBand::numTypes); else if (what == 1) b.hz = 20 * std::pow (1000.0, rnd.nextDouble()); else if (what == 2) b.gain = -9 + 18 * rnd.nextDouble(); else if (what == 3) b.q = 0.3 + 2 * rnd.nextDouble(); else if (what == 4) b.slope = rnd.nextInt (3); else b.on = ! b.on; if (rnd.nextInt (8) == 0) on = ! on; if (rnd.nextInt (8) == 0) level = 6 * rnd.nextDouble() - 3; }
        float l[N], r[N]; for (int i = 0; i < N; ++i) l[i] = r[i] = 0.1f * (float) std::sin (juce::MathConstants<double>::twoPi * 110 * (k * N + i) / sr); e.process (l, r, N, w, on, level); for (float x : l) { step = juce::jmax (step, std::abs (x - last - prior)); prior = x - last; last = x; top = juce::jmax (top, std::abs (x)); }
    }
    check (std::isfinite (top) && top < 6, "stays bounded (peak " + juce::String (top, 2) + ")"); check (step < 0.03f, "no clicks (kink of " + juce::String (step, 4) + ")");
}

static void equalizerInTheChain()
{
    Rig r; r.prepare(); r.settle(); auto& p = *r.p; auto level = [&] (double hz) { return 20 * std::log10 (toneOf (r.play (0.5), 0, hz, r.rate)); }; r.play (1); const double plain = level (220), second = level (440);
    ui ([&] { check (p.addEqBand (EqBand::peak, 220, 10) == 0, "the first point"); }); r.play (0.2); const auto b = p.eqBands(); check (std::abs (level (220) - plain - Equalizer::responseDb (b[0], 220, r.rate)) < 0.1 && std::abs (level (440) - second - Equalizer::responseDb (b[0], 440, r.rate)) < 0.2, "a peak is heard as drawn");
    ui ([&] { p.set ("eq", 0); }); r.play (0.2); check (std::abs (level (220) - plain) < 0.05, "switched off, the sound is as before");
    // Off, or on without points: the very same samples. The amps start from the same state
    auto fresh = [] (std::function<void (SolderProcessor&)> f) { Rig q; ui ([&] { f (*q.p); }); q.prepare(); q.settle(); return q.play (0.3); }; const auto x = fresh ([] (auto&) {}), y = fresh ([] (auto& q) { q.addEqBand (EqBand::highPass, 500, 0); q.set ("eq", 0); }), z = fresh ([] (auto& q) { q.addEqBand (EqBand::highPass, 500, 0); });
    float off = 0, far = 0; for (int i = 0; i < x.getNumSamples(); ++i) { off = juce::jmax (off, std::abs (x.getSample (0, i) - y.getSample (0, i))); far = juce::jmax (far, std::abs (x.getSample (0, i) - z.getSample (0, i))); } check (off == 0, "off is untouched"); check (far > 1e-3f, "on isn't");
    // Ten points and no more, saved and restored
    ui ([&] { for (int i = 1; i < 10; ++i) check (p.addEqBand (1 + i % 7, 100 * i, -i) == i, "point " + juce::String (i + 1)); check (p.addEqBand (EqBand::peak, 100, 0) == -1, "no eleventh"); p.set (SolderProcessor::eqId (4, "on"), 0); }); Rig q; q.restore (r.state()); const auto c = p.eqBands(), d = q.p->eqBands(); bool same = q.p->eqOn() == p.eqOn(); for (size_t i = 0; i < c.size(); ++i) same = same && c[i].type == d[i].type && c[i].on == d[i].on && std::abs (c[i].hz / d[i].hz - 1) < 1e-4 && std::abs (c[i].gain - d[i].gain) < 1e-4 && std::abs (c[i].q - d[i].q) < 1e-4 && c[i].slope == d[i].slope; check (same, "all ten come back with the session");
    // A session from before the equalizer
    auto t = p.params.copyState(); for (int i = t.getNumChildren(); --i >= 0;) if (t.getChild (i)["id"].toString().startsWith ("eq")) t.removeChild (i, nullptr); juce::MemoryBlock old; ui ([&] { if (auto xml = t.createXml()) juce::AudioProcessor::copyXmlToBinary (*xml, old); }); q.restore (old); int used = 0; for (auto& k : q.p->eqBands()) used += k.type != EqBand::unused; check (used == 0, "an older session opens without points (" + juce::String (used) + ")");
}

static void equalizerPage()
{
    Rig r; r.prepare(); r.settle(); r.open(); auto& p = *r.p; auto& page = r.e->eqPageView(); ui ([&] { r.e->showPage (SolderEditor::eqPage); page.add (EqBand::peak, 220, -12); }); r.play (1);
    auto watch = [&] { for (int i = 0; i < 30; ++i) { r.play (0.03); ui ([&] { page.curve().analyse(); }); } }; watch();        // it follows the sound, as on screen
    ui ([&] { const float a = page.curve().levelAt (false, 220), b = page.curve().levelAt (true, 220); check (a > -60 && std::abs (a - b - 12) < 0.7f, "the spectra differ by what the EQ does (" + juce::String (a, 1) + ", " + juce::String (b, 1) + " dB)"); });
    const auto all = r.play (0.5); double mean = 0; watch(); ui ([&] { mean = page.curve().levelAt (true, 220); }); const double heard = 10 * std::log10 (0.5 * (juce::square (toneOf (all, 0, 220, r.rate)) + juce::square (toneOf (all, 1, 220, r.rate)))) + 6; check (std::abs (mean - heard) < 1, "and are true levels (" + juce::String (mean, 1) + ", heard " + juce::String (heard, 1) + ")");        // the output stage takes off 6 dB
    ui ([&]
    {
        auto& g = page.curve(); g.setSize (800, 400); check (g.keyPressed (juce::KeyPress (juce::KeyPress::upKey)) && std::abs (p.eqBands()[0].gain + 11.5) < 0.01, "arrow keys move the point"); page.add (EqBand::lowPass); page.add (EqBand::lowPass); const auto b = p.eqBands(); check (b[1].type == EqBand::lowPass && std::abs (std::log2 (b[1].hz / b[2].hz)) > 0.3, "two of a kind don't cover each other");
        check (g.selected == 2, "a new point is selected"); g.keyPressed (juce::KeyPress (juce::KeyPress::deleteKey)); check (p.eqBands()[2].type == EqBand::unused && g.selected == 1, "Delete removes it and selects its neighbour"); page.remove (1); page.remove (0); check (g.selected == -1 && ! g.keyPressed (juce::KeyPress (juce::KeyPress::upKey)), "nothing left to move"); for (int i = 0; i < 12; ++i) page.add (EqBand::peak); int n = 0; for (auto& k : p.eqBands()) n += k.type != EqBand::unused; check (n == 10, "ten at most");
        p.set (SolderProcessor::eqId (3, "type"), 0); page.refresh(); juce::Image im (juce::Image::ARGB, 900, 500, true); for (auto [w, h] : { std::pair { 900, 480 }, { 2400, 1500 } }) { page.setSize (w, h); juce::Graphics gg (im); page.paintEntireComponent (gg, false); }
    });
}

// Plays an impulse through an effect and returns what comes back, in blocks of changing size
template <class Effect, class Settings> static juce::AudioBuffer<float> echoOf (Effect& e, const Settings& s, int n, float left = 1, float right = 1)
{
    juce::ScopedNoDenormals nd; juce::AudioBuffer<float> b (2, n); b.clear(); b.setSample (0, 0, left); b.setSample (1, 0, right); juce::Random rnd (3); for (int pos = 0; pos < n;) { const int m = juce::jmin (n - pos, 1 + rnd.nextInt (600)); e.process (b.getWritePointer (0) + pos, b.getWritePointer (1) + pos, m, s); pos += m; } return b;
}
static double energy (const juce::AudioBuffer<float>& b, int c, int from, int to) { double e = 0; for (int i = juce::jmax (0, from); i < juce::jmin (to, b.getNumSamples()); ++i) e += juce::square ((double) b.getSample (c, i)); return e; }

static void delayRepeats()
{
    auto near = [] (double v, double want, double tol, const juce::String& what) { check (std::abs (v - want) < tol, what + ": " + juce::String (v, 4) + ", expected " + juce::String (want, 4)); };
    for (double rate : { 44100.0, 96000.0 }) for (int type : { 0, 1 }) for (bool ping : { false, true })
    {
        DelaySettings s; s.on = true; s.type = type; s.seconds = 0.25; s.feedback = 0.5; s.mix = 0.5; s.ping = ping; s.wow = 0; s.lowCut = 20; s.highCut = 19000; StereoDelay d; d.prepare (rate); auto b = echoOf (d, s, (int) (rate * 1.2)); const juce::String at = juce::String (type ? "tape" : "digital") + (ping ? " ping-pong " : " ") + juce::String (rate) + ": ";
        check (b.getSample (0, 0) == 1 && b.getSample (1, 0) == 1, at + "the direct sound is untouched"); { Equalizer e; e.prepare (rate); Equalizer::Bands q; q[0].type = EqBand::lowPass; q[0].hz = 4000; e.process (b.getWritePointer (0), b.getWritePointer (1), b.getNumSamples(), q, true, 0); }      // below what the high cut takes away
        double first = 0; for (int k = 1; k <= 4; ++k)
        {
            const int c = ping && k % 2 == 0 ? 1 : 0, mid = (int) (k * 0.25 * rate), w = (int) (0.01 * rate); double e = energy (b, c, mid - w, mid + w), when = 0; for (int i = mid - w; i < mid + w; ++i) when += i * juce::square ((double) b.getSample (c, i)) / e; near (when / rate, k * 0.25, 0.0004 * k, at + "repeat " + juce::String (k) + " in seconds"); if (ping) check (energy (b, 1 - c, mid - w, mid + w) < 1e-6 * e, at + "only on one side");
            if (type == 0) { if (k == 1) first = e; else near (std::sqrt (e / first), std::pow (0.5, k - 1), 0.04 * std::pow (0.6, k - 1), at + "level of repeat " + juce::String (k)); }
        }
    }
    near (DelaySettings::noteSeconds (5, 120), 0.375, 1e-9, "dotted eighth at 120"); near (DelaySettings::noteSeconds (6, 100), 0.6, 1e-9, "quarter at 100"); near (DelaySettings::noteSeconds (9, 20), 3, 1e-9, "too long: halved");
    // Off: rings out, then the very same samples
    DelaySettings s; s.on = true; s.seconds = 0.1; StereoDelay d; d.prepare (48000); echoOf (d, s, 4000); s.on = false; std::vector<float> l (48000), r (l); d.process (l.data(), r.data(), 48000, s); float tail = 0; for (float x : l) tail = juce::jmax (tail, std::abs (x)); check (tail > 0.05f, "the repeats ring out"); for (int i = 0; i < 6 && d.isRinging(); ++i) { std::fill (l.begin(), l.end(), 0.0f); d.process (l.data(), r.data(), 48000, s); } check (! d.isRinging(), "and stop"); for (size_t i = 0; i < l.size(); ++i) l[i] = r[i] = 0.3f; d.process (l.data(), r.data(), 48000, s); check (l[100] == 0.3f && r[47999] == 0.3f, "then nothing is touched");
}

static double octave (juce::AudioBuffer<float> b, double hz, double rate) { Equalizer e; e.prepare (rate); Equalizer::Bands w; w[0].type = w[1].type = EqBand::bandPass; w[0].hz = w[1].hz = hz; w[0].q = w[1].q = 1.4; e.process (b.getWritePointer (0), b.getWritePointer (1), b.getNumSamples(), w, true, 0); /* Schroeder's backward integration, from -5 to -35 dB */ const int n = b.getNumSamples(); std::vector<double> left ((size_t) n + 1, 0); for (int i = n; --i >= 0;) left[(size_t) i] = left[(size_t) i + 1] + juce::square ((double) b.getSample (0, i)) + juce::square ((double) b.getSample (1, i)); int a = -1, z = -1; for (int i = 0; i < n; ++i) { const double db = 10 * std::log10 (left[(size_t) i] / left[0] + 1e-30); if (a < 0 && db < -5) a = i; if (db < -35) { z = i; break; } } return z < 0 ? -1 : 2 * (z - a) / rate; }
static double loudness (const juce::AudioBuffer<float>& b, double rate) { juce::dsp::FFT fft (19); double e = 0; int n = 0; for (int c = 0; c < 2; ++c) { std::vector<float> x ((size_t) 1 << 20, 0.0f); std::copy (b.getReadPointer (c), b.getReadPointer (c) + juce::jmin (b.getNumSamples(), 1 << 19), x.begin()); fft.performRealOnlyForwardTransform (x.data(), true); for (int k = (int) (150 * (1 << 19) / rate); k < (int) (4000 * (1 << 19) / rate); ++k, ++n) e += juce::square ((double) x[(size_t) (2 * k)]) + juce::square ((double) x[(size_t) (2 * k + 1)]); } return 10 * std::log10 (e / n); }

static void reverbDecay()
{
    for (double rate : { 48000.0, 96000.0 }) for (int type : { 0, 1 }) for (double t60 : { 0.6, 2.0, 5.0 })
    {
        ReverbSettings s; s.on = true; s.type = type; s.decay = t60; s.pre = 0.03; s.damp = 0.5; s.lowCut = 20; s.highCut = 19000; s.mix = 1; StudioReverb v; v.prepare (rate); auto b = echoOf (v, s, (int) (rate * juce::jmin (5.4, t60 * 1.6 + 0.5))); const juce::String at = juce::String (type ? "hall " : "plate ") + juce::String (t60) + " s at " + juce::String (rate) + ": ";
        const double mid = octave (b, 500, rate), high = octave (b, 6000, rate), want = s.highDecay(), db = loudness (b, rate); 
        check (std::abs (mid / t60 - 1) < 0.15, at + "falls in " + juce::String (mid, 2) + " s"); check (std::abs (high - want) < juce::jmax (0.2, 0.25 * want), at + "highs fall in " + juce::String (high, 2) + " s, expected " + juce::String (want, 2)); check (std::abs (db + 6) < 3, at + "level " + juce::String (db, 1) + " dB");
        check (energy (b, 0, 0, (int) (0.03 * rate)) == 0 && energy (b, 0, 0, (int) (0.09 * rate)) > 0, at + "waits for the pre-delay"); double lr = 0; for (int i = 0; i < b.getNumSamples(); ++i) lr += (double) b.getSample (0, i) * b.getSample (1, i); check (std::abs (lr) / std::sqrt (energy (b, 0, 0, 1 << 30) * energy (b, 1, 0, 1 << 30)) < 0.2, at + "left and right differ"); const double bal = energy (b, 0, 0, 1 << 30) / energy (b, 1, 0, 1 << 30); check (bal > 0.7 && bal < 1.4, at + "as loud on both sides (" + juce::String (bal, 2) + ")");
    }
    ReverbSettings s; s.on = true; s.type = 1; s.width = 0; s.mix = 0.3; StudioReverb v; v.prepare (48000); const auto b = echoOf (v, s, 48000); check (b.getSample (0, 0) == 1, "up to 50% the direct sound is untouched"); bool same = true; for (int i = 0; i < 48000; ++i) same = same && std::abs (b.getSample (0, i) - b.getSample (1, i)) < 1e-6f; check (same, "no width is mono");
}

static juce::MemoryBlock wavOf (const juce::AudioBuffer<float>& b, double rate) { const auto f = juce::File::createTempFile (".wav"); Cabinet::writeWav (f, b, rate); juce::MemoryBlock m; f.loadFileAsData (m); f.deleteFile(); return m; }
static void reverbImpulse()
{
    juce::Random rnd (12); const int N = 30000; for (int chans : { 1, 2 }) for (double fileRate : { 48000.0, 96000.0, 44100.0 })
    {
        juce::AudioBuffer<float> ir (chans, N); ir.clear(); for (int c = 0; c < chans; ++c) for (int i = 140; i < N; i += 1 + rnd.nextInt (3000)) ir.setSample (c, i, rnd.nextFloat() - 0.5f); ir.setSample (0, 100, 0.9f); const juce::String at = juce::String (chans) + " channels at " + juce::String (fileRate) + ": ";
        StudioReverb v; v.prepare (48000); const auto r = v.loadMemory (wavOf (ir, fileRate), "Test"); check (r.wasOk() && v.loaded() && v.impulseChannels() == chans, at + "loads " + r.getErrorMessage()); ReverbSettings s; s.on = true; s.type = ReverbSettings::impulse; s.pre = 0; s.mix = 1; s.lowCut = 20; s.highCut = 19000; const auto b = echoOf (v, s, 48000);
        // The same spectrum and timing as the file's, apart from the level and what the chain itself does to a single spike
        juce::AudioBuffer<float> one (1, N); one.clear(); one.setSample (0, 100, 0.9f); StudioReverb u; u.prepare (48000); u.loadMemory (wavOf (one, fileRate), "One"); const auto alone = echoOf (u, s, 48000);
        auto spectrum = [] (const juce::AudioBuffer<float>& x, int c, double hz, double rate) { std::complex<double> h = 0; for (int i = 0; i < x.getNumSamples(); ++i) h += (double) x.getSample (c, i) * std::polar (1.0, -juce::MathConstants<double>::twoPi * hz * i / rate); return h; };
        double worst = 0; std::complex<double> level = 0; for (int c = 0; c < chans; ++c) for (double hz : { 1000.0, 200.0, 431.0, 1777.0, 3100.0, 7000.0, 12000.0 }) { const auto got = spectrum (b, c, hz, 48000) / spectrum (alone, 0, hz, 48000), want = spectrum (ir, c, hz, fileRate) / spectrum (one, 0, hz, fileRate); if (level == 0.0) level = got / want; worst = juce::jmax (worst, std::abs (got / level - want)); } check (worst < 0.05 && std::abs (std::arg (level)) < 0.05, at + "plays the file (off by " + juce::String (worst, 4) + ")");
        const double db = loudness (b, 48000); check (std::abs (db + 6) < 1.5, at + "level " + juce::String (db, 1) + " dB");
        StudioReverb w; w.prepare (48000); check (w.loadText (v.savedText(), "Again").wasOk() && std::abs (w.impulseSeconds() - v.impulseSeconds()) < 0.001, at + "comes back from a project"); const auto c = echoOf (w, s, 48000); double off = 0; for (int i = 0; i < 48000; ++i) off = juce::jmax (off, (double) std::abs (b.getSample (0, i) - c.getSample (0, i))); check (off < 1e-3, at + "and sounds the same (" + juce::String (off, 6) + ")");
        v.unload(); auto e = echoOf (v, s, 48000); v.collect(); e = echoOf (v, s, 4800); check (! v.loaded() && e.getSample (0, 0) == 1, at + "without a file the sound passes");
    }
    // Four channels: from each side to each side
    juce::AudioBuffer<float> four (4, 9600); four.clear(); for (int c = 0; c < 4; ++c) four.setSample (c, 1000 * (c + 1), 0.5f); juce::MemoryBlock m; { juce::WavAudioFormat wav; std::unique_ptr<juce::OutputStream> os = std::make_unique<juce::MemoryOutputStream> (m, false); auto w = wav.createWriterFor (os, juce::AudioFormatWriterOptions().withSampleRate (48000).withNumChannels (4).withBitsPerSample (24)); w->writeFromAudioSampleBuffer (four, 0, 9600); }
    StudioReverb v; v.prepare (48000); check (v.loadMemory (m, "Four").wasOk() && v.impulseChannels() == 4, "true stereo loads"); StudioReverb again; again.prepare (48000); check (again.loadText (v.savedText(), "Four").wasOk() && again.impulseChannels() == 4, "and comes back"); ReverbSettings s; s.on = true; s.type = 2; s.pre = 0; s.mix = 1; s.lowCut = 20; s.highCut = 19000; const auto b = echoOf (v, s, 9600, 1, 0); auto hit = [&] (int c, int at) { return energy (b, c, at - 1010, at - 970) > 0.001; }; check (hit (0, 1000) && hit (1, 2000) && ! hit (0, 3000) && ! hit (1, 4000), "the left side goes through its own two");
    for (auto bad : { juce::MemoryBlock (100, true), juce::MemoryBlock(), wavOf (juce::AudioBuffer<float> (1, 4), 48000), [] { juce::AudioBuffer<float> z (1, 1000); z.clear(); return wavOf (z, 48000); }() }) check (v.loadMemory (bad, "Bad").failed() && v.name() == "Four", "an unusable file is refused and the old one stays");
}

static void effectsUnderFire()
{
    // Everything moved at random while a tone plays: nothing runs away, nothing clicks
    juce::ScopedNoDenormals nd; for (int seed : { 1, 2, 3 }) { juce::Random rnd (seed); StereoDelay d; StudioReverb v; d.prepare (48000); v.prepare (48000); juce::AudioBuffer<float> ir (2, 9000); for (int c = 0; c < 2; ++c) for (int i = 0; i < 9000; ++i) ir.setSample (c, i, (rnd.nextFloat() - 0.5f) * std::exp (-(float) i / 2000)); const auto file = wavOf (ir, 48000); DelaySettings a; ReverbSettings s; float top = 0, kink = 0, last = 0, prior = 0; double ph = 0;
        for (int k = 0; k < 9000; ++k)
        {
            if (k % 25 == 0) { switch (rnd.nextInt (14)) { case 0: a.on = ! a.on; break; case 1: a.type = rnd.nextInt (2); break; case 2: a.seconds = 0.02 + 1.9 * rnd.nextDouble(); break; case 3: a.feedback = 0.9 * rnd.nextDouble(); break; case 4: a.mix = rnd.nextDouble(); break; case 5: a.ping = ! a.ping; break; case 6: a.wow = rnd.nextDouble(); break; case 7: s.on = ! s.on; break; case 8: s.type = rnd.nextInt (3); break; case 9: s.decay = 0.3 + 5 * rnd.nextDouble(); break; case 10: s.mix = rnd.nextDouble(); break; case 11: s.pre = 0.25 * rnd.nextDouble(); break; case 12: s.width = rnd.nextDouble(); break; default: if (rnd.nextBool()) v.loadMemory (file, "x"); else v.unload(); } } v.collect();
            float l[256], r[256]; const int n = 1 + rnd.nextInt (256); for (int i = 0; i < n; ++i) { l[i] = r[i] = 0.1f * (float) std::sin (ph); ph += juce::MathConstants<double>::twoPi * 110 / 48000; } d.process (l, r, n, a); v.process (l, r, n, s); for (int i = 0; i < n; ++i) { kink = juce::jmax (kink, std::abs (l[i] - last - prior)); prior = l[i] - last; last = l[i]; top = juce::jmax (top, std::abs (l[i]), std::abs (r[i])); }
        }
        check (std::isfinite (top) && top < 3, "stays bounded (peak " + juce::String (top, 2) + ")"); check (kink < 0.03f, "no clicks (kink of " + juce::String (kink, 4) + ")"); }
    // As much feedback as there is, and a loud input: loud, not endless
    for (int type : { 0, 1 }) { DelaySettings a; a.on = true; a.type = type; a.seconds = 0.05; a.feedback = 1; a.mix = 0.5; StereoDelay d; d.prepare (48000); std::vector<float> l (480), r (480); float top = 0; double ph = 0; for (int k = 0; k < 3000; ++k) { for (size_t i = 0; i < 480; ++i) { l[i] = r[i] = k < 2000 ? (float) std::sin (ph) : 0.0f; ph += 0.0262; } d.process (l.data(), r.data(), 480, a); for (float x : l) top = juce::jmax (top, std::abs (x)); } check (std::isfinite (top) && top < 4, "full feedback peaks at " + juce::String (top, 2)); }
}

struct Tempo : public juce::AudioPlayHead { double bpm = 100; juce::Optional<PositionInfo> getPosition() const override { PositionInfo p; if (bpm > 0) p.setBpm (bpm); return p; } };
static void effectsInTheChain()
{
    auto fresh = [] (std::function<void (SolderProcessor&)> f) { Rig q; ui ([&] { f (*q.p); }); q.prepare(); q.settle(); return q.play (0.4); }; const auto x = fresh ([] (auto&) {}); auto apart = [&x] (const juce::AudioBuffer<float>& y) { float d = 0; for (int c = 0; c < 2; ++c) for (int i = 0; i < x.getNumSamples(); ++i) d = juce::jmax (d, std::abs (x.getSample (c, i) - y.getSample (c, i))); return d; };
    check (apart (fresh ([] (auto& p) { p.set ("delayMix", 90); p.set ("reverbMix", 90); p.set ("reverbType", 1); })) == 0, "both are off to begin with, and off is untouched"); check (apart (fresh ([] (auto& p) { p.set ("delay", 1); p.set ("delayTime", 100); })) > 1e-3f, "the delay is heard"); check (apart (fresh ([] (auto& p) { p.set ("reverb", 1); })) > 1e-3f, "the reverb is heard");
    // The tempo: the DAW's when there is one, otherwise the plugin's own
    Rig r; auto& p = *r.p; Tempo t; r.prepare(); p.setPlayHead (&t); ui ([&] { p.set ("delay", 1); p.set ("delaySync", 1); p.set ("delayNote", 5); p.set ("delayBpm", 150); }); r.play (0.02); check (p.tempoFromHost() && std::abs (p.delaySettings().seconds - 0.45) < 1e-6, "dotted eighth at the DAW's 100 BPM"); t.bpm = 0; r.play (0.02); check (! p.tempoFromHost() && std::abs (p.delaySettings().seconds - 0.3) < 1e-6, "and at our own 150"); p.setPlayHead (nullptr);
    // Saved, restored, and absent from an older session
    juce::AudioBuffer<float> ir (2, 20000); juce::Random rnd (2); for (int c = 0; c < 2; ++c) for (int i = 0; i < 20000; ++i) ir.setSample (c, i, (rnd.nextFloat() - 0.5f) * std::exp (-(float) i / 5000)); const auto f = juce::File::createTempFile (".wav"); Cabinet::writeWav (f, ir, 48000);
    const auto before = r.state(); ui ([&] { check (p.loadReverbIR (f).wasOk() && p.reverbSettings().type == 2 && p.reverbSettings().on, "loading a file switches the reverb to it"); }); f.deleteFile(); check (p.getTailLengthSeconds() >= 5, "the tail is reported"); const auto with = r.state(); Rig q; q.prepare(); q.restore (with); check (q.p->reverb.loaded() && q.p->reverb.name() == p.reverb.name() && q.p->reverbSettings().type == 2 && q.p->delaySettings().on, "a session brings back the file and the settings"); check (finite (q.play (0.3)), "and plays"); q.restore (before); check (! q.p->reverb.loaded(), "a session without a file has none");
    auto old = p.params.copyState(); for (int i = old.getNumChildren(); --i >= 0;) if (const auto id = old.getChild (i)["id"].toString(); id.startsWith ("delay") || id.startsWith ("reverb")) old.removeChild (i, nullptr); juce::MemoryBlock m; ui ([&] { if (auto xml = old.createXml()) juce::AudioProcessor::copyXmlToBinary (*xml, m); }); q.restore (with); q.restore (m); check (! q.p->delaySettings().on && ! q.p->reverbSettings().on && ! q.p->reverb.loaded(), "an older session opens without either");
}

static void effectsPage()
{
    Rig r; r.prepare(); r.settle(); r.open(); auto& p = *r.p; auto& page = r.e->effectsPageView(); ui ([&]
    {
        r.e->showPage (SolderEditor::effectsPage); for (juce::uint32 at : { 1000u, 1500u, 2000u, 2500u }) page.tap (at); check (std::abs (p.get ("delayTime") - 500) < 1, "tapping sets the time"); p.set ("delaySync", 1); for (juce::uint32 at : { 9000u, 9400u, 9800u }) page.tap (at); check (std::abs (p.get ("delayBpm") - 150) < 0.2f, "or the tempo");
        page.loadIR (juce::File::getCurrentWorkingDirectory().getChildFile ("not there.wav")); check (! p.reverb.loaded() && p.reverbSettings().type == 0, "a missing file changes nothing");
        juce::Image im (juce::Image::ARGB, 900, 500, true); for (int k = 0; k < 24; ++k) { p.set ("delay", k & 1); p.set ("delaySync", k & 2 ? 1.0f : 0.0f); p.set ("delayPing", k & 4 ? 1.0f : 0.0f); p.set ("reverbType", k % 3); p.set ("delayFeedback", k * 4.2f); page.setSize (k % 2 ? 900 : 2400, k % 2 ? 330 : 1500); page.refresh(); juce::Graphics g (im); page.paintEntireComponent (g, false); }
    });
}

// ---- The effects rack
static const Schematic& the1176() { return SolderProcessor::factoryRack().front().amp; }
static void compressorCircuit()
{
    // Voltages against the ones written on UREI's drawing, then what the ratio buttons, attack and release do
    const auto& s = the1176(); std::vector<Diagnostic> d; auto build = [&] { auto c = Circuit::build (s, d); if (c) { c->prepare (48000); c->warmUp (8); } return c; }; auto c = build(); if (c == nullptr) { check (false, "builds"); return; } check (d.empty(), "nothing to complain about"); check (s.rack && ! s.pedal, "is studio gear"); { Schematic q; std::string err; check (Schematic::fromText (s.toText(), q, err) && q.rack && q.control == "C27" && q.controlFet == "Q1" && q.controlFeed == "R6", "and stays it when saved"); }
    for (int i = 0; i < 48000; ++i) c->process (0); const auto n = s.extractNets(); auto volts = [&] (const char* part, int pin) { return c->probe (n.pinNet[(size_t) s.findPart (part)][(size_t) pin]); }; const auto pins = partDef (PartType::BJT).pins; int C = 0, B = 1, E = 2; for (size_t k = 0; k < pins.size(); ++k) { const juce::String name (pins[k].name); if (name.startsWithIgnoreCase ("c")) C = (int) k; else if (name.startsWithIgnoreCase ("b")) B = (int) k; else if (name.startsWithIgnoreCase ("e")) E = (int) k; }
    struct V { const char* part; int pin; double drawn; }; for (auto v : { V { "Q2", C, 1.76 }, { "Q2", B, 1.02 }, { "Q2", E, 0.51 }, { "Q3", C, 11.98 }, { "Q4", E, 11.5 }, { "Q12", C, 15.1 }, { "Q12", B, 4.55 }, { "Q12", E, 4.03 }, { "Q13", E, 14.54 }, { "Q14", C, 17.25 }, { "Q14", B, 3.51 }, { "Q15", E, 16.72 } }) check (std::abs (volts (v.part, v.pin) / v.drawn - 1) < 0.08, juce::String (v.part) + " pin " + juce::String (v.pin) + ": " + juce::String (volts (v.part, v.pin), 2) + " V instead of " + juce::String (v.drawn, 2));
    auto turn = [] (Circuit& q, const std::string& label, double v) { for (size_t i = 0; i < q.controls().size(); ++i) if (q.controls()[i].label == label) q.setControl ((int) i, v); q.applyControls(); }; auto level = [] (Circuit& q, double a, double seconds) { double e = 0; const int m = (int) (48000 * seconds); for (int i = 0; i < m; ++i) { const double y = q.process (a * std::sin (juce::MathConstants<double>::twoPi * 1000 * i / 48000)); if (i >= m / 2) e += y * y; } return 10 * std::log10 (e / (m - m / 2)); };
    // 10 dB more into it, well over the threshold: how much more comes out
    double grew[6]; int k = 0; for (int r : { 0, 4, 8, 12, 20, 99 }) { auto q = build(); turn (*q, "Input", r == 0 ? 0.35 : 1); turn (*q, "Release", 1); for (int b : { 4, 8, 12, 20 }) turn (*q, std::to_string (b) + ":1", r == b || r == 99); level (*q, 0.32, 3); const double lo = level (*q, 0.32, 0.6); grew[k++] = level (*q, 1.0, 0.8) - lo; check (q->failedSamples() == 0, "solves every sample"); }
    juce::String all; for (double g : grew) all << juce::String (g, 1) << " "; check (grew[0] > 9, "without a button it doesn't compress: " + all); check (grew[1] < 4 && grew[1] > 1.5, "4:1: " + all); check (grew[2] < grew[1] && grew[3] < grew[2] + 0.3 && grew[4] < grew[2], "and higher ratios hold it tighter: " + all);
    // What a real one's distortion measures at 1 kHz, 10 dB turned down (A. Moore, Applied Sciences, 2020): 4:1 0.25 %, all buttons 1.58 %, and 0.54 % with a slower release
    { auto thd = [&] (bool all, double release) { auto q = build(); turn (*q, "Input", 0.565); turn (*q, "Output", 0.5); turn (*q, "Attack", 1.0 / 3); turn (*q, "Release", release); for (int b : { 8, 12, 20 }) turn (*q, std::to_string (b) + ":1", all); double re[8] = {}, im[8] = {}; const double w = juce::MathConstants<double>::twoPi * 1000 / 48000, a = 0.7746 * std::sqrt (2.0); for (int i = 0; i < 120000; ++i) { const double y = q->process (a * std::sin (w * i)); if (i >= 96000) for (int h = 1; h < 8; ++h) { re[h] += y * std::cos (w * h * i); im[h] += y * std::sin (w * h * i); } } double sum = 0; for (int h = 2; h < 8; ++h) sum += re[h] * re[h] + im[h] * im[h]; return 100 * std::sqrt (sum) / std::hypot (re[1], im[1]); }; const double four = thd (false, 1), every = thd (true, 1), slower = thd (true, 2.0 / 3); const auto text = juce::String (four, 2) + ", " + juce::String (every, 2) + ", " + juce::String (slower, 2) + " %"; check (four > 0.15 && four < 0.4, "distorts like a real one at 4:1: " + text); check (every > 0.8 && every < 1.8, "more with all buttons: " + text); check (slower > 0.35 && slower < 0.75, "and less with a slower release: " + text); }
    // UREI's manual: Input and Output both at 12 o'clock (24 on the panel) make unity gain. UREI's published 4:1 curve: 20 dB more into it, from just over the threshold, brings 4.4 dB more out
    { auto q = build(); turn (*q, "Input", 0.5); turn (*q, "Output", 0.5); level (*q, 0, 4); const double a = 0.01, gain = level (*q, a, 0.6) - 20 * std::log10 (a / std::sqrt (2.0)); check (std::abs (gain) < 1.5, "12 o'clock twice is unity gain: " + juce::String (gain, 1) + " dB"); }
    { auto q = build(); turn (*q, "Input", 1); turn (*q, "Release", 1); turn (*q, "4:1", 1); auto at = [&] (double dBu) { const double a = 0.7746 * std::sqrt (2.0) * std::pow (10.0, dBu / 20); level (*q, a, 3); return level (*q, a, 0.6); }; const double low = at (-28), rise = at (-8) - low; check (std::abs (rise - 4.4) < 1.2, "UREI's 4:1 curve: " + juce::String (rise, 1) + " dB"); }
}
static void rackPlaysBothChannels()
{
    CircuitSlot* slot = nullptr; Rig r; r.prepare(); r.settle(); auto& p = *r.p; slot = &p.compressor(); ui ([&] { p.set ("compressor", 1); }); auto turn = [&] (const juce::String& label, float v) { for (auto* k : slot->knobs) if (k->getLabelOnly() == label) { k->setValueNotifyingHost (v); return; } check (false, "no " + label); }; ui ([&] { turn ("Input", 0.9f); turn ("Release", 1); }); r.play (0.05);        // which is when the knobs are read
    double ph = 0; auto run = [&] (double seconds, float left, float right) { double e[2] = {}; bool twins = true; const int blocks = (int) (seconds * 48000 / 256); std::vector<float> l (256), q (256); for (int b = 0; b < blocks; ++b) { for (int i = 0; i < 256; ++i, ph += 0.06) { const float x = (float) std::sin (ph); l[(size_t) i] = left * x; q[(size_t) i] = right * x; } slot->processRack (l.data(), q.data(), 256, SolderProcessor::rackVolts); twins &= l == q; if (b >= blocks / 2) for (int i = 0; i < 256; ++i) { e[0] += l[(size_t) i] * l[(size_t) i]; e[1] += q[(size_t) i] * q[(size_t) i]; } } struct R { double left, right; bool same; }; return R { 10 * std::log10 (e[0] + 1e-20), 10 * std::log10 (e[1] + 1e-20), twins }; };
    run (3, 0.003f, 0.003f); const auto quiet = run (1, 0.003f, 0.003f); check (quiet.same, "the same in, the same out on both sides"); const auto now = slot->engine.current(); check (now != nullptr && now->reduction < 1, "at rest the needle is near 0"); const auto loud = run (1, 0.06f, 0.003f); check (now->reduction > 8, "a loud left turns it down: " + juce::String (now->reduction.load(), 1) + " dB"); check (loud.right < quiet.right - 6, "and the quiet right with it: " + juce::String (loud.right - quiet.right, 1) + " dB");
    const auto other = run (1, 0.003f, 0.06f); check (std::abs (other.right - loud.left) < 0.5 && std::abs (other.left - loud.right) < 1, "the same the other way round: " + juce::String (other.right - loud.left, 2) + ", " + juce::String (other.left - loud.right, 2)); run (2, 0.003f, 0.003f); const auto again = run (1, 0.003f, 0.003f); check (std::abs (again.left - quiet.left) < 1 && std::abs (again.right - quiet.right) < 1, "and it lets go again: " + juce::String (again.left - quiet.left, 2) + ", " + juce::String (again.right - quiet.right, 2)); check (now->failures == 0, "solves every sample");
}
static void effectsRack()
{
    using P = SolderProcessor; auto render = [] (std::function<void (P&)> f, juce::String* order = nullptr) { Rig q; ui ([&] { f (*q.p); }); q.prepare(); q.settle(); auto out = q.play (0.5); if (order) ui ([&] { order->clear(); for (int fx : q.p->rack()) *order << fx; }); return out; }; auto apart = [] (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b) { float d = 0; for (int c = 0; c < 2; ++c) for (int i = 0; i < a.getNumSamples(); ++i) d = juce::jmax (d, std::abs (a.getSample (c, i) - b.getSample (c, i))); return d; };
    auto wet = [] (P& p) { p.set ("compressor", 1); p.set ("delay", 1); p.set ("delayTime", 60); p.set ("reverb", 1); }; const auto plain = render ([] (P&) {}), usual = render (wet); juce::String order; check (apart (plain, render ([] (P& p) { p.set ("compressor", 1); })) > 1e-3f, "the compressor is heard"); check (apart (usual, render (wet)) == 0, "the same every time");
    check (apart (usual, render ([&] (P& p) { wet (p); p.moveInRack (P::compressorFx, 2); }, &order)) > 1e-3f && order == "120", "the order is heard: " + order); check (apart (plain, render ([&] (P& p) { wet (p); for (int fx = 0; fx < P::numEffects; ++fx) p.takeFromRack (fx); })) == 0, "an empty rack leaves the sound alone");
    Rig r; auto& p = *r.p; r.prepare(); r.settle(); const int latency = p.getLatencySamples(); ui ([&] { check (p.rack() == std::vector<int> { 0, 1, 2 } && p.compressor().loaded() && ! p.compressor().isOn(), "to begin with: compressor, delay, reverb, all out"); p.set ("compressor", 1); p.moveInRack (P::reverbFx, 0); check (p.rack() == std::vector<int> { 2, 0, 1 }, "to the top"); p.moveInRack (P::reverbFx, 9); check (p.rack() == std::vector<int> { 0, 1, 2 }, "to the bottom"); });
    r.play (0.1); check (p.getLatencySamples() == latency, "adds no delay");
    // Taken out and put back: its settings come back with it
    ui ([&] { p.compressor().knobs[0]->setValueNotifyingHost (0.77f); p.takeFromRack (P::compressorFx); check (! p.inRack (P::compressorFx) && ! p.compressor().loaded() && p.get ("compressor") < 0.5f, "taken out"); p.addToRack (P::compressorFx, 1); check (p.rack() == std::vector<int> { 1, 0, 2 } && p.compressor().loaded() && p.compressor().isOn() && std::abs (p.compressor().knobs[0]->get() - 0.77f) < 0.01f, "and back in the middle with its knobs where they were"); p.addToRack (P::delayFx, 0); check (p.rack().size() == 3, "only one of each"); });
    r.settle(); const auto with = r.state(); ui ([&] { p.takeFromRack (P::compressorFx); p.takeFromRack (P::delayFx); p.takeFromRack (P::reverbFx); }); const auto none = r.state(); Rig q; q.prepare(); q.restore (with); ui ([&] { check (q.p->rack() == std::vector<int> { 1, 0, 2 } && q.p->compressor().isOn() && std::abs (q.p->compressor().knobs[0]->get() - 0.77f) < 0.01f, "a project keeps the rack"); }); q.settle(); check (finite (q.play (0.3)), "and plays");
    q.restore (none); ui ([&] { check (q.p->rack().empty() && ! q.p->compressor().loaded(), "also an empty one"); }); auto old = p.params.copyState(); old.removeProperty ("rack", nullptr); juce::MemoryBlock m; ui ([&] { if (auto xml = old.createXml()) juce::AudioProcessor::copyXmlToBinary (*xml, m); }); q.restore (m); ui ([&] { check (q.p->rack() == std::vector<int> { 0, 1, 2 } && q.p->compressor().loaded() && ! q.p->compressor().isOn(), "a project from before the rack has it with everything out"); });
    // Everything at once while it plays: no jump bigger than the sound itself makes
    Rig s; ui ([&] { wet (*s.p); s.p->set ("cab", 1); }); s.prepare(); s.settle(); auto jump = [] (const juce::AudioBuffer<float>& a, int from) { float d = 0; for (int c = 0; c < 2; ++c) for (int i = from + 1; i < a.getNumSamples(); ++i) d = juce::jmax (d, std::abs (a.getSample (c, i) - a.getSample (c, i - 1))); return d; }; const float normal = jump (s.play (1), 24000); juce::Random rnd (3); float worst = 0; bool sound = true;
    for (int i = 0; i < 40; ++i) { ui ([&] { const int fx = rnd.nextInt (3); if (fx != 0 && rnd.nextInt (3) == 0) { if (s.p->inRack (fx)) s.p->takeFromRack (fx); else s.p->addToRack (fx, rnd.nextInt (3)); } else s.p->moveInRack (fx, rnd.nextInt (3)); }); const auto a = s.play (0.07); { const float now = jump (a, 0); worst = juce::jmax (worst, now); } sound &= finite (a); } check (sound && worst < normal * 2.0f, "changing the rack while playing doesn't click: " + juce::String (worst / normal, 2) + " times the usual step");
    // The first version's knobs opened up too early: a project that has it untouched gets the corrected circuit, an edited one is left alone
    ui ([&] { auto early = the1176(); early.parts[(size_t) early.findPart ("R5")].params["mid"] = "15"; auto t = p.params.copyState(); t.setProperty ("rack", "compressor delay reverb", nullptr); t.setProperty ("compressor", juce::String::fromUTF8 (early.toText().c_str()), nullptr); for (int k = 0; k < 2; ++k) { t.setProperty ("compressorModified", k == 1, nullptr); t.getChildWithProperty ("id", p.compressor().knobs[0]->paramID).setProperty ("value", 0.15f, nullptr); juce::MemoryBlock b; if (auto xml = t.createXml()) juce::AudioProcessor::copyXmlToBinary (*xml, b); q.p->setStateInformation (b.getData(), (int) b.getSize()); const auto& c = q.p->compressor(); check (c.schematic().parts[(size_t) c.schematic().findPart ("R5")].get ("mid") == (k == 1 ? "15" : "8"), k == 1 ? "an edited early 1176 stays" : "an early 1176 is corrected"); check (std::abs (c.knobs[0]->get() - (k == 1 ? 0.15f : 0.2776f)) < 0.01f, k == 1 ? "with its Input where it was" : "with Input moved to where it does the same"); } });
    // A rig keeps the rack too
    RigFolder folder; RigLibrary lib; ui ([&] { q.p->moveInRack (P::reverbFx, 0); check (q.p->saveRig (RigLibrary::fileFor ("Racked"), "Racked", "Clean", {}).wasOk() && ! q.p->rigChanged(), "a rig is saved"); q.p->moveInRack (P::reverbFx, 1); check (q.p->rigChanged(), "another order is a change"); lib.refresh(); check (q.p->loadRig (RigLibrary::readyMade()[0]).wasOk() && q.p->loadRig (lib.saved()[0]).wasOk() && q.p->rack().front() == P::reverbFx && ! q.p->rigChanged(), "and comes back with it"); });
}
// The other circuits of the rack: voltages against the ones on their drawings, and that each does what it is for
static void studioGear()
{
    const std::vector<SolderProcessor::Factory>& all = SolderProcessor::factoryRack(); check (all.size() == 7, "seven units"); auto find = [&] (const char* n) -> const Schematic& { for (auto& f : all) if (f.name.contains (n)) return f.amp; check (false, juce::String ("no ") + n); return all.front().amp; };
    auto build = [] (const Schematic& s) { std::vector<Diagnostic> d; auto c = Circuit::build (s, d); for (auto& q : d) check (false, juce::String (s.title) + ": " + q.message); if (c) { c->prepare (48000); c->warmUp (8); } return c; }; auto turn = [] (Circuit& q, const std::string& label, double v) { bool any = false; for (size_t i = 0; i < q.controls().size(); ++i) if (q.controls()[i].label == label) { q.setControl ((int) i, v); any = true; } check (any, "has a knob " + label); q.applyControls(); };
    auto level = [] (Circuit& q, double hz, double a, double seconds) { double c = 0, s = 0; const int m = (int) (48000 * seconds), from = m - (int) (std::round (hz * seconds / 2) / hz * 48000); for (int i = 0; i < m; ++i) { const double w = juce::MathConstants<double>::twoPi * hz * i / 48000, y = q.process (a * std::sin (w)); if (i >= from) { c += y * std::cos (w); s += y * std::sin (w); } } return 20 * std::log10 (2 * std::hypot (c, s) / (m - from) / a); };
    for (auto& f : all) { Schematic q; std::string err; check (Schematic::fromText (f.amp.toText(), q, err) && q.toText() == f.amp.toText(), f.name + " is saved and read"); check (f.amp.rack && ! f.amp.notes.empty(), f.name + " is studio gear"); const auto with = StereoPair::prepared (f.amp).extractNets(), plain = f.amp.extractNets(); bool same = true; for (size_t p = 0; p < f.amp.parts.size(); ++p) same &= with.pinNet[p] == plain.pinNet[p]; check (same, f.name + ": linking left and right leaves the numbers of the nets alone"); }
    struct V { const char *unit, *part; int pin; double drawn, off; }; juce::String last; std::unique_ptr<Circuit> c; Netlist n; const Schematic* s = nullptr;
    for (auto v : { V { "LA-2A", "V1A", 0, 115, 0.1 }, { "LA-2A", "V1B", 0, 120, 0.1 }, { "LA-2A", "V1A", 2, 1.2, 0.15 }, { "EP-3", "Q4", 0, 14.3, 0.1 }, { "EP-3", "Q3", 0, 12.2, 0.1 }, { "Echorec", "V6A", 0, 130, 0.1 }, { "Echorec", "V3A", 0, 170, 0.1 }, { "RE-201", "Q12", 2, 14, 0.05 }, { "RE-201", "Q3", 0, 7.5, 0.1 }, { "RE-201", "Q4", 0, 10, 0.1 }, { "RE-201", "Q8", 0, 9.5, 0.1 }, { "RE-201", "Q11", 0, 5, 0.1 }, { "RE-201", "Q10", 0, 8, 0.1 } })
    {
        if (last != v.unit) { last = v.unit; s = &find (v.unit); c = build (*s); if (c == nullptr) return; for (int i = 0; i < 4800; ++i) c->process (0); n = s->extractNets(); }
        const int p = s->findPart (v.part); const double now = c->probe (n.pinNet[(size_t) p][(size_t) v.pin]); check (std::abs (now / v.drawn - 1) < v.off, last + " " + v.part + ": " + juce::String (now, 2) + " V instead of " + juce::String (v.drawn, 2));
    }
    { c = build (find ("LA-2A")); turn (*c, "Gain", 1); turn (*c, "Peak Reduction", 0); const double most = level (*c, 1000, 0.005, 0.5); check (std::abs (most - 40) < 2.5, "the LA-2A has Teletronix's 40 dB of gain: " + juce::String (most, 1)); turn (*c, "Gain", 0.27); turn (*c, "Peak Reduction", 0.5); const double soft = level (*c, 1000, 0.02, 1), loud = level (*c, 1000, 1.2, 1); check (loud < soft - 8, "and turns loud sounds down: " + juce::String (soft - loud, 1) + " dB"); }
    { c = build (find ("EQP")); const double flat = level (*c, 1000, 0.5, 0.3); check (std::abs (flat) < 1.5 && std::abs (level (*c, 60, 0.5, 0.3) - flat) < 1 && std::abs (level (*c, 8000, 0.5, 0.3) - flat) < 1, "the Pultec is flat with its knobs at zero: " + juce::String (flat, 1)); turn (*c, "Low Boost", 1); const double low = level (*c, 50, 0.3, 0.5); check (low > flat + 8, "lifts the lows: " + juce::String (low, 1)); turn (*c, "Low Boost", 0); turn (*c, "High Atten", 1); const double high = level (*c, 15000, 0.3, 0.3); check (high < flat - 8, "takes the treble away: " + juce::String (high, 1)); }
    { c = build (find ("Fairchild")); turn (*c, "Input Gain", 1); turn (*c, "Threshold", 0.6); turn (*c, "DC Threshold", 0.1); auto up = [&] (double from) { const double a = level (*c, 1000, from, 1.5), b = level (*c, 1000, from * std::sqrt (10.0), 1.5); return 10 + b - a; }; const double soft = up (0.15); turn (*c, "DC Threshold", 0.3); turn (*c, "Threshold", 0.8); const double hard = up (1.0); check (soft > 3.5 && soft < 7.5 && hard < 3.5 && hard > 0, "the Fairchild goes from gentle to firm: 10 dB more bring " + juce::String (soft, 1) + " and " + juce::String (hard, 1)); check (c->failedSamples() == 0, "solves every sample"); }
    // When the echoes of a short beep come, in ms, and how loud against the beep itself
    struct E { const char* unit; std::vector<std::pair<const char*, double>> knobs; std::vector<double> at; }; for (auto& e : { E { "Echorec", { { "Heads", 0 }, { "Mode", 0 } }, { 75 } }, { "Echorec", { { "Heads", 1 }, { "Mode", 0 } }, { 75, 150, 225, 300 } }, { "RE-201", { { "Mode", 0 }, { "Repeat Rate", 1 }, { "Intensity", 0 } }, { 69 } }, { "RE-201", { { "Mode", 2 / 11.0 }, { "Repeat Rate", 0 }, { "Intensity", 0 } }, { 489 } } })
    {
        c = build (find (e.unit)); for (auto& [k, v] : e.knobs) turn (*c, k, v); for (int i = 0; i < 96000; ++i) c->process (0); std::vector<double> loud (200); double most = 0; for (int i = 0; i < 48000; ++i) { const double t = i / 48000.0, y = c->process (t < 0.01 ? 0.4 * std::sin (juce::MathConstants<double>::twoPi * 1000 * t) * (1 - std::cos (juce::MathConstants<double>::twoPi * t / 0.01)) : 0.0); auto& q = loud[(size_t) (i / 240)]; q = std::max (q, std::abs (y)); most = std::max (most, std::abs (y)); }
        juce::String heard; int found = 0, extra = 0; for (int k = 6; k < 199; ++k) if (loud[(size_t) k] > most * 0.15 && loud[(size_t) k] >= loud[(size_t) k - 1] && loud[(size_t) k] > loud[(size_t) k + 1]) { const double ms = k * 5; heard << ms << " "; bool right = false; for (double w : e.at) right = right || (ms > w - 12 && ms < w + 22); (right ? found : extra)++; } check (found == (int) e.at.size() && extra == 0, juce::String (e.unit) + " echoes at " + heard + "ms");
    }
}
/** Each of them in the rack: heard, kept in a project, drawn, and both channels the same when they hear the same. */
static void studioGearInTheRack()
{
    using P = SolderProcessor; Rig r; r.prepare(); r.settle(); r.open(); auto& p = *r.p; const auto plain = r.play (0.5); juce::Image im (juce::Image::ARGB, 1200, 800, true); ui ([&] { p.takeFromRack (P::compressorFx); p.takeFromRack (P::delayFx); p.takeFromRack (P::reverbFx); check (p.rack().empty() && p.getLatencySamples() >= 0, "empty to begin with"); });
    for (int fx : { P::levelerFx, P::equalizerFx, P::limiterFx, P::tapeFx }) for (size_t k = 0; k < (fx == P::tapeFx ? P::factoryUnits (fx).size() : 1); ++k)
    {
        ui ([&] { p.addToRack (fx, 9); auto& g = p.gear (fx); if (fx == P::tapeFx) g.setSchematic (P::factoryUnits (fx)[k].amp, CircuitSlot::newAmp); check (g.loaded() && g.isOn() && p.inRack (fx) && P::effectFor (g.schematic()) == fx, "goes into its place"); auto& page = r.e->effectsPageView(); r.e->showPage (SolderEditor::effectsPage); page.refresh(); juce::Graphics q (im); r.e->paintEntireComponent (q, false); r.e->focusOn (P::slotOf (fx)); check (&p.edit() == &g, "its circuit opens"); r.e->showPage (SolderEditor::circuitPage); r.e->paintEntireComponent (q, false); });
        r.settle(); const auto a = r.play (0.5); const juce::String who = p.gear (fx).title(); auto loud = [] (const juce::AudioBuffer<float>& q) { return juce::jmax (q.getRMSLevel (0, 9600, q.getNumSamples() - 9600), 1e-6f); }; const float peak = loud (a), before = loud (plain); const float db = juce::Decibels::gainToDecibels (peak / before); std::cout << "  " << who << ": " << db << " dB" << std::endl; check (finite (a) && std::abs (db) < 9, who + " keeps about the same loudness: " + juce::String (db, 1) + " dB");
        const auto now = p.gear (fx).engine.current(); check (now != nullptr && now->failures == 0, who + " solves every sample");
        ui ([&] { p.gear (fx).knobs[0]->setValueNotifyingHost (0.35f); }); const float kept = p.gear (fx).knobs[0]->get(); const auto state = r.state(); ui ([&] { p.takeFromRack (fx); check (! p.gear (fx).loaded() && p.focused() == 0, "taken out"); }); r.play (0.05); r.restore (state); ui ([&] { check (p.rack() == std::vector<int> { fx } && p.gear (fx).title() == who && p.gear (fx).isOn() && std::abs (p.gear (fx).knobs[0]->get() - kept) < 0.01f, who + " comes back with the project"); p.takeFromRack (fx); });
    }
    ui ([&] { for (int fx = 0; fx < P::numEffects; ++fx) p.addToRack (fx, 9); check ((int) p.rack().size() == P::numOwn, "all at once, and no plugin where there is none"); auto& page = r.e->effectsPageView(); r.e->showPage (SolderEditor::effectsPage); juce::Graphics q (im); for (int w : { 900, 1180, 1600 }) { r.e->setSize (w, 740); page.refresh(); r.e->paintEntireComponent (q, false); }
        if (const auto dir = juce::SystemStats::getEnvironmentVariable ("SOLDER_PICTURES", {}); dir.isNotEmpty()) for (size_t k = 0; k < 3; ++k) { p.gear (P::tapeFx).setSchematic (P::factoryUnits (P::tapeFx)[k].amp, CircuitSlot::newAmp); r.e->setSize (1220, 1500); page.refresh(); juce::FileOutputStream os (juce::File (dir).getChildFile ("rack" + juce::String (k) + ".png")); juce::PNGImageFormat().writeImageToStream (r.e->createComponentSnapshot (r.e->getLocalBounds(), true, 1.0f), os); } }); r.settle(); check (finite (r.play (0.3)), "and together");
}
static double clickIn (const juce::AudioBuffer<float>&, double);
static void tapeEchoes()
{
    using P = SolderProcessor;
    // A playback head gives the same at every sample rate: as much as the analogue circuit it stands for, or the repeats would die out sooner at one rate than at another
    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 }) for (double hz : { 100.0, 1000.0, 3000.0, 8000.0 })
    {
        TapeSpec s; s.delay[0] = 0.05; s.top = 5400; TapeLoop t; t.prepare (rate, s); double e = 0, out[4] = {}; const int n = (int) (rate * 0.4); for (int i = 0; i < n; ++i) { t.process (0.05 * std::sin (juce::MathConstants<double>::twoPi * hz * i / rate), 0, out); if (i >= n / 2) e += out[0] * out[0]; }
        const double got = 10 * std::log10 (e / (n - n / 2) * 2 / 0.0025), x = hz / s.top, want = 20 * std::log10 (hz * 1e-3 / (1 + x * x)); check (std::abs (got - want) < 1, juce::String (hz) + " Hz at " + juce::String (rate) + ": " + juce::String (got, 2) + " dB, should be " + juce::String (want, 2));
    }
    // Coming in during a note, from off or in place of another machine: no click, neither now nor when the tape has gone round
    Rig r; auto& p = *r.p; ui ([&] { p.amp().setSchematic (factoryAmp ("Twin Reverb AB763"), CircuitSlot::newAmp); p.addToRack (P::tapeFx, 0); }); r.prepare(); r.settle(); auto& all = P::factoryUnits (P::tapeFx);
    auto hear = [&] (const juce::String& what, std::function<void()> f) { ui (f); r.play (0.02, 0.05f); r.settle(); const auto b = r.play (1.5, 0.05f), c = r.play (1.5, 0.05f); const double k = clickIn (b, r.rate), usual = clickIn (c, r.rate); check (k < juce::jmax (-45.0, usual + 2), what + ": no click (" + juce::String (k, 1) + " dB, " + juce::String (usual, 1) + " later on)"); };
    for (auto& f : all) { hear (f.name, [&] { p.gear (P::tapeFx).setSchematic (f.amp, CircuitSlot::newAmp); }); ui ([&] { p.set ("tapeEcho", 0); }); r.play (0.3037, 0.05f); hear (f.name + " on again", [&] { p.set ("tapeEcho", 1); }); }
    // What was on the tape when it stopped doesn't come back
    ui ([&] { p.set ("cab", 0); }); r.play (1.0, 0.1f); ui ([&] { p.set ("tapeEcho", 0); }); r.play (0.3, 0.0f); r.play (3.0, 0.0f); const float before = r.play (0.5, 0.0f).getRMSLevel (0, 0, 24000); ui ([&] { p.set ("tapeEcho", 1); }); const float later = r.play (1.0, 0.0f).getMagnitude (0, 48000); check (later < before * 4 + 1e-4f, "starts with a blank tape: " + juce::String (juce::Decibels::gainToDecibels (later), 1) + " dB");
}
/** Plugins by others in the rack, with tests/plugin/TestEffect.cpp as the other. */
static void rackPlugins()
{
    using P = SolderProcessor; const juce::File effect (TEST_EFFECT); QualityMode::file().getSiblingFile ("Starting plugins.txt").deleteFile(); const int fx = P::plugin1Fx; RackPlugin::folders() = juce::FileSearchPath (effect.getParentDirectory().getFullPathName()); std::vector<juce::PluginDescription> v;
    ui ([&] { const auto all = RackPlugin::installed(); check (std::find (all.begin(), all.end(), effect) != all.end(), "it is found"); const auto r = RackPlugin::effectsIn (effect, v); check (r.wasOk() && v.size() == 1 && v[0].name == "Solder Test Effect", "and read: " + r.getErrorMessage()); check (RackPlugin::effectsIn (effect.getSiblingFile ("Nothing.vst3"), v).failed() && v.empty(), "one that isn't there is refused"); RackPlugin::effectsIn (effect, v); }); if (v.empty()) return;
    auto param = [] (P& p, int unit, int i) { return p.plugin (unit).instance()->getParameters()[i]; }; auto level = [] (const juce::AudioBuffer<float>& a, int from) { return a.getRMSLevel (0, from, a.getNumSamples() - from); };
    Rig r; auto& p = *r.p; r.prepare(); r.settle(); r.play (1); const int before = p.getLatencySamples(); const auto plain = level (r.play (0.5), 0);
    ui ([&] { const auto e = p.usePlugin (v[0]); check (e.wasOk() && p.rack() == std::vector<int> { 0, 1, 2, fx } && p.plugin (fx).state() == RackPlugin::ready && p.get ("plugin1") == 1, "goes to the bottom of the rack, switched in: " + e.getErrorMessage()); });
    r.play (0.2); auto db = [&] { return juce::Decibels::gainToDecibels (level (r.play (0.5), 0) / plain); }; check (std::abs (db() + 6.02) < 0.1, "and turns the sound down by half"); ui ([&] { p.set ("plugin1Mix", 50); }); r.play (0.2); check (std::abs (db() + 2.5) < 0.1, "half of that with the mix in the middle"); ui ([&] { p.set ("plugin1Mix", 100); p.set ("plugin1", 0); }); r.play (0.2); check (std::abs (db()) < 0.05, "switched out, nothing"); ui ([&] { p.set ("plugin1", 1); });
    // Its delay is told to the host, whether it is switched in or not, and nothing is heard twice
    ui ([&] { param (p, fx, 0)->setValueNotifyingHost (1); param (p, fx, 1)->setValueNotifyingHost (0.25f); }); r.play (0.1); juce::Thread::sleep (150); ui ([] {}); juce::Thread::sleep (100); ui ([&] { check (p.getLatencySamples() == before + 1000, "1000 samples later, and says so: " + juce::String (p.getLatencySamples() - before)); p.set ("plugin1Mix", 50); }); r.play (0.3); check (std::abs (db()) < 0.1, "its sound and the one past it arrive together: " + juce::String (db(), 2)); ui ([&] { p.set ("plugin1", 0); }); r.play (0.1); juce::Thread::sleep (100); ui ([&] { check (p.getLatencySamples() == before + 1000, "also when it is switched out"); p.set ("plugin1", 1); p.set ("plugin1Mix", 100); });
    // The untouched sound when all of Solder is bypassed is as late
    { ui ([&] { p.set ("bypass", 1); }); r.play (0.2); juce::AudioBuffer<float> b (2, 256); int found = -1; for (int k = 0; k < 20 && found < 0; ++k) { b.clear(); if (k == 0) b.setSample (0, 0, 1); p.processBlock (b, r.midi); for (int i = 0; i < 256; ++i) if (b.getSample (0, i) > 0.9f) found = k * 256 + i; } check (found == before + 1000, "bypassed, the input comes as late as the host thinks: " + juce::String (found)); ui ([&] { p.set ("bypass", 0); }); r.play (0.1); }
    // Projects and rigs
    ui ([&] { param (p, fx, 0)->setValueNotifyingHost (0.25f); p.moveInRack (fx, 0); }); r.play (0.1); const auto state = r.state(); { auto xml = juce::AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize()); check (! xml->toString().contains (effect.getParentDirectory().getFullPathName()), "a project doesn't say where on this computer it was"); }
    Rig q; q.prepare(); q.restore (state); ui ([&] { auto& o = *q.p; check (o.rack() == std::vector<int> { fx, 0, 1, 2 } && o.plugin (fx).state() == RackPlugin::ready && std::abs (param (o, fx, 0)->getValue() - 0.25f) < 0.001f, "comes back with its settings, in its place: " + juce::String ((int) o.plugin (fx).state()) + " " + o.plugin (fx).problem() + " " + juce::String ((int) o.rack().size())); }); q.settle(); juce::Thread::sleep (100); ui ([&] { check (q.p->getLatencySamples() == before + 1000, "and its delay"); }); check (finite (q.play (0.2)), "and plays");
    RigFolder folder; RigLibrary lib; ui ([&] { auto& o = *q.p; check (o.saveRig (RigLibrary::fileFor ("Plugged"), "Plugged", "Clean", {}).wasOk() && ! o.rigChanged(), "a rig is saved with it"); lib.refresh(); check (o.loadRig (RigLibrary::readyMade()[0]).wasOk() && ! o.inRack (fx) && ! o.plugin (fx).loaded(), "another rig takes it out"); check (o.loadRig (lib.saved()[0]).wasOk() && o.plugin (fx).state() == RackPlugin::ready && std::abs (param (o, fx, 0)->getValue() - 0.25f) < 0.001f && ! o.rigChanged(), "and its own brings it back"); param (o, fx, 0)->setValueNotifyingHost (1); o.loadRig (lib.saved()[0]); check (std::abs (param (o, fx, 0)->getValue() - 0.25f) < 0.001f, "also over the same plugin"); });
    // From a thread of the host's
    { Rig t; t.prepare(); t.p->setStateInformation (state.getData(), (int) state.getSize()); juce::MemoryBlock m; t.p->getStateInformation (m); ui ([&] { check (t.p->plugin (fx).state() == RackPlugin::ready, "restored from another thread"); }); auto x = juce::AudioProcessor::getXmlFromBinary (m.getData(), (int) m.getSize()); check (x != nullptr && x->getStringAttribute ("plugin1Settings").isNotEmpty(), "and saved from there"); }
    // Not installed: the sound goes past, and the settings survive being saved again
    const auto there = RackPlugin::folders(); RackPlugin::folders() = juce::FileSearchPath (folder.dir.getFullPathName() + "/nowhere"); Rig u; u.prepare(); u.restore (state); u.settle(); ui ([&] { check (u.p->plugin (fx).state() == RackPlugin::missing && u.p->inRack (fx) && u.p->plugin (fx).problem().isNotEmpty() && u.p->plugin (fx).latency() == 0, "says that it is missing"); }); check (finite (u.play (0.2)) && level (u.play (0.2), 0) > 0.001f, "the rest plays"); const auto again = u.state(); RackPlugin::folders() = there;
    { Rig w; w.prepare(); w.restore (again); ui ([&] { check (w.p->plugin (fx).state() == RackPlugin::ready && std::abs (param (*w.p, fx, 0)->getValue() - 0.25f) < 0.001f, "and where it is installed it comes back"); }); } ui ([&] { check (u.p->retryPlugin (fx).wasOk() && u.p->plugin (fx).state() == RackPlugin::ready, "or after installing it, with Try again"); });
    // A project can't name a file of its own to run
    { auto xml = juce::AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize()); auto copy = effect.getParentDirectory().getParentDirectory().getChildFile ("elsewhere"); copy.deleteRecursively(); copy.createDirectory(); effect.copyDirectoryTo (copy.getChildFile ("Other.vst3")); xml->setAttribute ("plugin1", xml->getStringAttribute ("plugin1").replace (effect.getFileName(), copy.getChildFile ("Other.vst3").getFullPathName())); juce::MemoryBlock m; juce::AudioProcessor::copyXmlToBinary (*xml, m); u.restore (m); ui ([&] { check (u.p->plugin (fx).state() == RackPlugin::missing, "only what is installed is started"); }); copy.deleteRecursively(); }
    // It was starting when a program ended that is gone now: held back once, until somebody asks for it
    { const auto notes = QualityMode::file().getSiblingFile ("Starting plugins.txt"); notes.appendText ("999999999-1 " + effect.getFileName() + "\n"); Rig w; w.prepare(); w.restore (state); ui ([&] { check (w.p->plugin (fx).state() == RackPlugin::heldBack, "left out after a crash"); check (w.p->retryPlugin (fx).wasOk() && w.p->plugin (fx).state() == RackPlugin::ready, "and started when asked"); }); Rig y; y.prepare(); y.restore (state); ui ([&] { check (y.p->plugin (fx).state() == RackPlugin::ready, "only once"); }); }
    check (! QualityMode::file().getSiblingFile ("Starting plugins.txt").loadFileAsString().contains ("999999999"), "the note is gone");
    // As many as fit, its window, and taken out with its settings
    r.open(); ui ([&]
    {
        for (int i = 1; i < P::numPlugins; ++i) check (p.usePlugin (v[0]).wasOk(), "another one"); check (p.usePlugin (v[0]).failed() && p.freePlugin() < 0, "until there is no more room"); auto& page = r.e->effectsPageView(); r.e->showPage (SolderEditor::effectsPage); page.refresh(); juce::Image im (juce::Image::ARGB, 1200, 800, true); juce::Graphics g (im); r.e->paintEntireComponent (g, false);
        p.takeFromRack (fx); check (! p.plugin (fx).loaded() && p.freePlugin() == fx, "taken out"); check (p.usePlugin (v[0]).wasOk() && std::abs (param (p, fx, 0)->getValue() - 0.25f) < 0.001f, "and back as it was");
        const bool screen = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay() != nullptr; if (! screen) std::cout << "  no screen here: windows not tried" << std::endl; p.plugin (fx).showWindow (true); check (p.plugin (fx).windowOpen() == screen, "opens its window"); p.takeFromRack (fx); check (! p.plugin (fx).windowOpen(), "which closes when it is taken out"); p.plugin (fx + 1).showWindow (true); r.e = nullptr; check (! p.plugin (fx + 1).windowOpen(), "and with Solder's window");
    });
    // In time with the song: silent in every other beat, here at the delay's 120 BPM
    { Rig w; w.prepare (48000, 128); ui ([&] { w.p->usePlugin (v[0]); param (*w.p, fx, 2)->setValueNotifyingHost (1); }); w.settle(); w.p->prepareToPlay (48000, 128); const auto a = w.play (2, 0.1f, 128); const float on = a.getRMSLevel (0, 52000, 15000), off = a.getRMSLevel (0, 76000, 15000); check (on > 0.001f && off < on * 0.01f, "follows the beat: " + juce::String (on, 4) + " and " + juce::String (off, 6)); }
    // Put in, out, moved and swapped while it plays: no click
    { Rig w; w.prepare(); w.settle(); w.play (1); auto jump = [] (const juce::AudioBuffer<float>& a) { float d = 0; for (int i = 1; i < a.getNumSamples(); ++i) d = juce::jmax (d, std::abs (a.getSample (0, i) - a.getSample (0, i - 1))); return d; }; const float usual = jump (w.play (0.3)); std::atomic<bool> go { true }; juce::AudioBuffer<float> all; std::thread t ([&] { all = w.play (40.0); go = false; }); juce::Random rnd (5); int n = 0;
      while (go) { ui ([&] { auto& o = *w.p; const int i = P::plugin1Fx + rnd.nextInt (2); switch (rnd.nextInt (5)) { case 0: o.takeFromRack (i); break; case 1: o.usePlugin (v[0], o.inRack (i) ? i : -1); break; case 2: o.moveInRack (i, rnd.nextInt (5)); break; case 3: o.set (P::effectNames[i], (float) rnd.nextInt (2)); break; default: o.set (juce::String (P::effectNames[i]) + "Mix", (float) rnd.nextInt (101)); } }); ++n; juce::Thread::sleep (rnd.nextInt (20)); }
      t.join(); check (n > 20 && finite (all) && jump (all) < usual * 1.5f, juce::String (n) + " changes while it plays don't click: " + juce::String (jump (all) / usual, 2) + " times the usual step"); }
}

/** Every plugin in the folder SOLDER_PLUGINS, if that is set: loaded, played in blocks of any size, saved, brought back, and its window opened. With SOLDER_PICTURES, also drawn. */
static void realPlugins()
{
    const auto folder = juce::SystemStats::getEnvironmentVariable ("SOLDER_PLUGINS", {}); if (folder.isEmpty()) { std::cout << "  only with SOLDER_PLUGINS set to a folder" << std::endl; return; } using P = SolderProcessor; const int fx = P::plugin1Fx; RackPlugin::folders() = juce::FileSearchPath (folder); std::vector<juce::File> all; ui ([&] { all = RackPlugin::installed(); }); check (! all.empty(), "there are some"); const auto pictures = juce::SystemStats::getEnvironmentVariable ("SOLDER_PICTURES", {});
    for (auto& f : all)
    {
        const auto n = f.getFileNameWithoutExtension(); std::vector<juce::PluginDescription> v; juce::Result e = juce::Result::ok(); Rig r, q; r.prepare (48000, 128); r.settle(); auto& p = *r.p; ui ([&] { e = RackPlugin::effectsIn (f, v); if (e.wasOk()) e = p.usePlugin (v[0]); }); if (e.failed()) { std::cout << "  " << n << ": " << e.getErrorMessage() << std::endl; continue; }
        bool good = finite (r.play (0.5, 0.1f, 128)); for (int b : { 32, 57, 128 }) good = good && finite (r.play (0.1, 0.1f, b)); r.prepare (44100, 512); good = good && finite (r.play (0.3, 0.1f, 512)); check (good, n + " plays");
        // One of its knobs somewhere else, and then the same in a copy
        juce::String was, now; int knob = -1; ui ([&] { auto& k = p.plugin (fx).instance()->getParameters(); for (int i = 0; i < k.size() && knob < 0; ++i) if (k[i]->isAutomatable() && ! k[i]->isDiscrete() && ! k[i]->isMetaParameter()) knob = i; if (knob >= 0) k[knob]->setValueNotifyingHost (0.7f); }); auto values = [&] (P& o) { return knob < 0 ? juce::String() : o.plugin (fx).instance()->getParameters()[knob]->getName (30) + " " + juce::String (o.plugin (fx).instance()->getParameters()[knob]->getValue(), 2); }; r.play (0.2, 0.1f, 512); const auto state = r.state(); ui ([&] { was = values (p); }); q.prepare (44100, 512); q.restore (state); q.play (0.1, 0.1f, 512); ui ([&] { now = values (*q.p); }); check (was == now, n + " comes back with the same settings: " + was + "/ " + now);
        int latency = 0, w = 0, h = 0; ui ([&] { latency = p.plugin (fx).latency(); auto& o = p.plugin (fx); o.showWindow (true); if (o.windowOpen() && o.instance()->getActiveEditor() != nullptr) { w = o.instance()->getActiveEditor()->getWidth(); h = o.instance()->getActiveEditor()->getHeight(); } }); r.play (0.3, 0.1f, 512); juce::Thread::sleep (pictures.isEmpty() ? 50 : 700); if (pictures.isNotEmpty()) juce::ignoreUnused (std::system (("import -window root \"" + pictures + "/" + n + ".png\"").toRawUTF8())); ui ([&] { p.plugin (fx).showWindow (false); }); std::cout << "  " << n << ": " << latency << " samples late, window " << w << " x " << h << ", " << v[0].manufacturerName << std::endl;
        if (pictures.isNotEmpty() && f == all.front()) { r.open(); ui ([&] { if (all.size() > 1 && RackPlugin::effectsIn (all[1], v).wasOk()) p.usePlugin (v[0]); p.moveInRack (fx, 0); r.e->setSize (1220, 880); r.e->showPage (SolderEditor::effectsPage); r.e->effectsPageView().refresh(); juce::FileOutputStream os (juce::File (pictures).getChildFile ("rack page.png")); juce::PNGImageFormat().writeImageToStream (r.e->createComponentSnapshot (r.e->getLocalBounds(), true, 1.5f), os); }); }
    }
}

static void rackPage()
{
    Rig r; r.prepare(); r.settle(); r.open(); auto& p = *r.p; using P = SolderProcessor; ui ([&]
    {
        r.e->showPage (SolderEditor::effectsPage); auto& page = r.e->effectsPageView(); auto tops = [&] { std::vector<int> v { 0, 1, 2 }; std::sort (v.begin(), v.end(), [&] (int a, int b) { return page.unit (a).getY() < page.unit (b).getY(); }); return v; }; check (tops() == p.rack(), "drawn from top to bottom");
        const int h = page.unit (0).getHeight(); page.drag (page.unit (P::reverbFx), -10, false); page.drag (page.unit (P::reverbFx), -h * 2, false); check (p.rack().back() == P::reverbFx, "nothing changes until it is let go"); page.drag (page.unit (P::reverbFx), -h * 2, true); check (p.rack() == std::vector<int> { 2, 0, 1 } && tops() == p.rack(), "dragged to the top"); page.drag (page.unit (P::reverbFx), h / 3, true); check (p.rack().front() == P::reverbFx, "a third of a place isn't far enough"); page.drag (page.unit (P::reverbFx), h * 6 / 10, true); check (p.rack() == std::vector<int> { 0, 2, 1 }, "more than half is");
        page.unit (P::delayFx).up.triggerClick(); page.unit (P::delayFx).onMove (P::delayFx, -1); check (p.rack() == std::vector<int> { 0, 1, 2 }, "or by its arrow"); page.unit (P::delayFx).onRemove (P::delayFx); page.unit (P::compressorFx).onRemove (P::compressorFx); check (p.rack() == std::vector<int> { 2 } && ! page.unit (P::delayFx).isVisible() && page.unit (P::reverbFx).isVisible(), "taken out");
        juce::Image im (juce::Image::ARGB, 1200, 800, true); auto paint = [&] { juce::Graphics g (im); page.paintEntireComponent (g, false); }; paint(); page.unit (P::reverbFx).onRemove (P::reverbFx); paint(); for (int fx : { 0, 1, 2 }) p.addToRack (fx, 9); page.refresh(); r.e->setSize (900, 560); paint(); r.e->setSize (1180, 740); paint();
        r.e->focusOn (P::rackSlot); r.e->showPage (SolderEditor::circuitPage); check (&p.edit() == &p.compressor(), "its schematic opens"); juce::Graphics g (im); r.e->paintEntireComponent (g, false); page.unit (P::compressorFx).onRemove (P::compressorFx); check (p.focused() == 0, "and closes when it is taken out");
        auto own = the1176(); for (auto& q : own.parts) if (q.get ("knob") == "Attack") q.params["knob"] = "Speed"; p.addToRack (P::compressorFx, 0); p.compressor().setSchematic (own, CircuitSlot::newAmp); page.refresh(); r.e->showPage (SolderEditor::effectsPage); paint();
    });
}

static void autoQuality()
{
    AutoQuality q; const std::vector<float> costs { 1.5f, 1.8f }; const double dt = 1.0 / 30; auto run = [&] (double s, float load, int high = 0, bool playing = true, bool busy = false) { int l = q.current(); for (double t = 0; t < s; t += dt) { LoadMeter::Reading r; r.slowest = load; r.high = high; r.blocks = 3; l = q.update (dt, r, playing, busy, costs); } return l; };
    check (run (60, 0.7f) == 0, "stays at its best while there's time"); check (run (dt / 2, 0.9f, 1) == 0 && run (5, 0.5f) == 0, "one slow block isn't enough");
    check (run (0.15, 0.9f, 1) == 1, "three are"); check (run (25, 0.3f) == 1 && run (8, 0.3f) == 0, "back up after half a minute with room to spare");
    check (run (0.15, 0.9f, 1) == 1 && run (45, 0.3f) == 1 && run (20, 0.3f) == 0, "slower to try again after a mistake"); check (run (0.15, 0.9f, 1) == 1 && run (300, 0.5f) == 1, "not when the step up would be too heavy");
    check (run (300, 0.05f, 0, false) == 1, "silence proves nothing"); check (run (3, 0.95f, 1) == 2 && run (10, 1.5f, 2) == 2, "no further than the lightest"); q.restart(); check (run (5, 1.5f, 2, true, true) == 0, "waits while a change is under way");

    LoadMeter m; m.add (0.5, 0.5, false); m.add (0.9, 0.85, false); m.add (1.2, 1.1, false); m.add (1.6, 0.4, false); m.add (3, 3, true); const auto r = m.taken(); check (r.blocks == 4 && r.high == 3 && r.late == 3 && r.interrupted == 1 && std::abs (r.slowest - 1.6f) < 1e-5f, "the meter tells Solder's own work from interruptions");
    DropoutCause c; c.rate = 96000; c.buffer = 256; check (c.text().contains ("512-sample") && c.text().contains ("music software"), "small buffer"); c.ownBuffer = true; check (c.text().contains ("Audio settings"), "in the app"); c.buffer = 512; check (c.text().contains ("48 kHz"), "high rate"); c.rate = 48000; check (c.text().contains ("smaller amp"), "nothing left"); c.mode = QualityMode::best; c.reducible = true; check (c.text().contains ("quality to Auto"), "Best"); c.lowPower = true; check (c.text().contains ("Low Power Mode"), "Low Power Mode"); c.interrupted = true; check (c.text().contains ("other programs"), "others");

    // The whole plugin: slow blocks make it step down, without a word from the user
    Rig rig (QualityMode::automatic); rig.prepare(); ui ([&] { rig.p->amp().setSchematic (factoryAmp ("Mark IIC"), CircuitSlot::newAmp); }); rig.settle(); juce::Thread::sleep (2200); const auto* before = rig.p->amp().engine.live(); juce::ignoreUnused (before);
    auto load = [&] (double wall) { for (int i = 0; i < 12; ++i) { rig.p->meter.add (wall, wall, false); rig.play (0.01); juce::Thread::sleep (30); } rig.settle(); rig.play (0.05); }; ui ([&] { rig.p->clearDropouts(); }); load (0.85);
    ui ([&] { check (rig.p->stepsDown() >= 1 && rig.p->amp().engine.live()->isSplit(), "Auto splits the amp first"); }); load (1.3); load (1.3); ui ([&] { check (rig.p->amp().engine.live()->internalRate() == 48000, "then lowers the rate"); check (rig.p->dropouts().count > 0 && rig.p->dropouts().reason.isNotEmpty(), "dropouts are counted and explained"); rig.p->clearDropouts(); check (rig.p->dropouts().count == 0, "and can be reset"); });
    // The new amp is ready before Solder looks at the meter again, which still holds the old amp's slow blocks: they say nothing about the new one
    ui ([&]
    {
        auto& s = rig.p->amp(); s.setSchematic (factoryAmp ("Champ"), CircuitSlot::newAmp); for (int i = 0; i < 30000 && s.engine.isBuilding(); ++i) { s.engine.finishNow(); juce::Thread::sleep (1); }
        check (! s.engine.isBuilding(), "the new amp is ready"); for (int i = 0; i < 12; ++i) rig.p->meter.add (0.9, 0.9, false);
    });
    int down = -1; for (int i = 0; i < 100 && down != 0; ++i) { juce::Thread::sleep (30); ui ([&] { down = rig.p->stepsDown(); }); } check (down == 0, "another amp starts at its best");
}

static void tunerPitch()
{
    // Plucked strings with stiff, unevenly decaying overtones, from a bass's low B to a guitar's 24th fret
    PitchFinder f; float worst = 0; int wrong = 0;
    for (double rate : { 44100.0, 192000.0 }) for (int midi = 23; midi <= 88; ++midi) for (double off : { -37.0, 0.0, 12.0 }) for (bool weak : { false, true })
    {
        const double hz = Note::hzOf (midi) * std::pow (2.0, off / 1200), stiff = midi < 52 ? 1.2e-4 : 4e-5; std::vector<float> x ((size_t) PitchFinder::needed (rate));
        for (size_t i = 0; i < x.size(); ++i) { const double t = 0.15 + (double) i / rate; double v = 0; for (int h = 1; h <= 12 && h * hz < rate * 0.45; ++h) v += (weak && h == 1 ? 0.12 : 1.0) / h * std::sin (0.4 * h) * std::exp (-t * (1 + 0.4 * h)) * std::sin (juce::MathConstants<double>::twoPi * h * hz * std::sqrt (1 + stiff * h * h) * t + h * h); x[i] = 0.1f * (float) v; }
        const auto p = f.find (x.data(), (int) x.size(), rate); const float e = p.hz > 0 ? std::abs ((float) (1200 * std::log2 (p.hz / hz))) : 1e3f; if (e > 40) ++wrong; else worst = juce::jmax (worst, e);
    }
    check (wrong == 0, juce::String (wrong) + " wrong notes or octaves"); check (worst < 1.5f, "within 1.5 cents (" + juce::String (worst, 2) + ")");
    std::vector<float> noise ((size_t) PitchFinder::needed (48000)); juce::Random rnd (3); for (auto& v : noise) v = rnd.nextFloat() - 0.5f; check (f.find (noise.data(), (int) noise.size(), 48000).clarity < 0.85, "noise has no pitch"); check (f.find (noise.data(), 100, 48000).hz == 0, "too little sound");
    // Notes that start or are cut off half-way through, clicks and thumps. This once never came back and froze the window
    int bad = 0; for (int i = 0; i < 1500; ++i)
    {
        std::vector<float> x ((size_t) PitchFinder::needed (48000)); const int edge = rnd.nextInt ((int) x.size()); const double w = juce::MathConstants<double>::twoPi * 20 * std::pow (100.0, rnd.nextDouble()) / 48000; const float a = std::pow (10.0f, -4 * rnd.nextFloat());
        for (int k = 0; k < (int) x.size(); ++k) { const float s = a * (float) std::sin (w * k); x[(size_t) k] = i % 5 == 0 ? (k < edge ? 0 : s) : i % 5 == 1 ? (k > edge ? 0 : s) : i % 5 == 2 ? (k == edge ? a : 0) : i % 5 == 3 ? (k < edge ? 0 : a) : s * std::exp (-(float) k / 800); }
        const auto q = f.find (x.data(), (int) x.size(), 48000); if (! std::isfinite (q.hz) || ! std::isfinite (q.clarity) || q.hz < 0 || q.hz > PitchFinder::highest) ++bad;
    }
    check (bad == 0, "damped notes and clicks give a sane reading");
    const auto n = Note::of (82.41); check (n.midi == 40 && juce::String (n.sharp()) == "E" && n.octave() == 2 && std::abs (n.cents) < 0.1, "low E is E2"); check (std::abs (Note::of (440, 432).cents - 31.77) < 0.01, "another reference pitch"); check (juce::String (Note::of (155.56).flat()) == "Eb", "flat names");
    // The display between notes
    TunerReading r; auto run = [&] (double hz, double level, double secs) { for (double t = 0; t < secs; t += 0.033) r.add ({ hz, hz > 0 ? 0.99 : 0.0 }, level, 0.033, 440); }; run (110, 0.1, 0.5); check (r.sounding && r.note.midi == 45 && std::abs (r.cents) < 0.01, "shows the note");
    run (60, 0.0008, 1); check (! r.sounding && r.hz > 100, "hum doesn't replace the last note"); run (60, 0.0008, 2); check (r.hz == 0, "which goes after two seconds"); run (146.83, 0.1, 0.1); check (r.note.midi == 50, "the next string shows at once");
}

static void tunerMutes()
{
    Rig r; r.prepare(); r.settle(); r.open(); auto& p = *r.p; auto& page = r.e->tunerPage(); r.play (0.3); auto loud = [&] (double s = 0.1) { const auto b = r.play (s); return b.getMagnitude (0, b.getNumSamples()); }; check (loud() > 0.01f, "plays"); auto watch = [&] { for (int i = 0; i < 10; ++i) { r.play (0.03); ui ([&] { page.listen (0.03); }); } };
    ui ([&] { r.e->showTuner (true); }); const auto turn = r.play (0.1); float jump = 0; for (int i = 1; i < turn.getNumSamples(); ++i) jump = juce::jmax (jump, std::abs (turn.getSample (0, i) - turn.getSample (0, i - 1))); const float peak = turn.getMagnitude (0, turn.getNumSamples()); check (jump < peak * 0.25f, "no click (step of " + juce::String (jump, 3) + " at " + juce::String (peak, 3) + ")"); check (loud() == 0, "silent while the tuner is open");
    for (auto* id : { "bypass", "autoLevel" }) { ui ([&] { p.set (id, 1); }); r.play (0.1); check (loud() == 0, juce::String ("silent with ") + id); ui ([&] { p.set (id, 0); }); }
    ui ([&] { p.set ("input", -20); }); r.play (0.3); watch(); ui ([&] { check (page.shown().sounding && page.shown().note.midi == 57 && std::abs (page.shown().cents) < 0.3, "hears the guitar itself, A3 (" + juce::String (page.shown().hz, 2) + " Hz)"); p.set ("input", 0); page.setA4 (432); });
    watch(); ui ([&] { check (std::abs (page.shown().cents - 31.77) < 0.4, "tuned to 432 Hz"); juce::Image im (juce::Image::ARGB, 2400, 1500, true); for (auto [w, h] : { std::pair { 900, 300 }, { 2400, 1500 } }) { page.setSize (w, h); juce::Graphics g (im); page.paintEntireComponent (g, false); } });
    ui ([&] { p.setNonRealtime (true); }); r.play (0.2); check (loud() > 0.01f, "a file is never rendered silent"); ui ([&] { p.setNonRealtime (false); }); r.play (0.2); check (loud() == 0, "silent again");
    const auto saved = r.state(); Rig other; other.prepare(); other.restore (saved); other.settle(); const auto b = other.play (0.3); check (b.getMagnitude (0, b.getNumSamples()) > 0.01f, "a project saved with the tuner open doesn't open silent"); other.open(); ui ([&] { check (other.e->tunerPage().a4() == 432, "the reference pitch is remembered"); other.e->tunerPage().setA4 (440); });
    ui ([&] { r.e->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)); }); r.play (0.1); check (loud() > 0.01f, "Esc brings the sound back"); ui ([&] { r.e->keyPressed (juce::KeyPress ('t')); check (p.tuner.on, "T opens it"); r.e->showPage (SolderEditor::cabPage); check (! p.tuner.on, "choosing a page closes it"); r.e->showTuner (true); r.e = nullptr; check (! p.tuner.on, "so does closing the window"); });
    r.play (0.1); check (loud() > 0.01f, "and the sound is back");
}

/** A plucked string with overtones that die sooner, damped by hand at the end. */
static std::vector<float> pluck (double hz, double seconds, double damped, double rate, float peak)
{
    std::vector<float> x ((size_t) (seconds * rate)); float top = 0; for (int n = 1; n <= 24 && n * hz < 6000; ++n) { const double f = n * hz * std::sqrt (1 + 6e-5 * n * n), a = std::sin (n * 0.5) * std::sin (n * 0.41) / (1 + f * f / 6.25e6), d = 6.9 * (1 + f / 900) / 9; for (size_t i = 0; i < x.size(); ++i) { const double t = (double) i / rate; x[i] += (float) (a * std::exp (-d * t) * std::sin (juce::MathConstants<double>::twoPi * f * t)); } }
    for (size_t i = 0; i < x.size(); ++i) { const double t = (double) i / rate; x[i] *= (float) (juce::jmin (1.0, t / 0.002) * (t < damped ? 1 : std::exp ((damped - t) / 0.012))); top = juce::jmax (top, std::abs (x[i])); } for (float& v : x) v *= peak / top; return x;
}
static void ampFeedbackStaysInBounds()
{
    // The engine alone, in front of the worst amp there is: endless gain, any delay, any settings. Never louder than the pick, and over soon after the string is damped
    juce::ScopedNoDenormals nd; juce::Random rnd (3); for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 }) for (float peak : { 0.02f, 0.2f, 1.0f })
    {
        AmpFeedback f; f.prepare (rate); auto x = pluck (110 + 300 * rnd.nextDouble(), 4, 2, rate, peak); AmpFeedback::Settings s { true, 0.5 + 3 * rnd.nextDouble(), 1 }; const int late = rnd.nextInt (200); float top = 0, rung = 0, after = 0, buffer[AmpFeedback::piece];
        for (size_t at = 0; at < x.size();) { const int n = juce::jmin (1 + rnd.nextInt (AmpFeedback::piece), (int) (x.size() - at)); if (rnd.nextInt (300) == 0) s.metres = 0.5 + 5.5 * rnd.nextDouble(); for (int i = 0; i < n; ++i) buffer[i] = x[at + (size_t) i]; f.add (buffer, n, s, late, true);
            for (int i = 0; i < n; ++i) { const float more = std::abs (buffer[i] - x[at + (size_t) i]); const double t = (double) (at + (size_t) i) / rate; top = juce::jmax (top, std::abs (buffer[i])); if (t < 2) rung = juce::jmax (rung, more); if (t > 2.35) after = juce::jmax (after, more); buffer[i] = juce::jlimit (-1.0f, 1.0f, buffer[i] * 3000); } f.hear (buffer, nullptr, n); at += (size_t) n; }
        const auto w = juce::String (rate / 1000, 1) + " kHz, " + juce::String (peak) + ": "; check (top <= peak * 1.001f, w + "never above the pick (" + juce::String (top / peak, 3) + ")"); check (rung > juce::jmin (0.2f * peak, 0.05f), w + "rings (" + juce::String (rung / peak, 3) + ")"); check (after < 0.01f * peak, w + "stops with the string (" + juce::String (after / peak, 4) + ")");
    }
    // Hum, hiss and a steady tone are not notes; numbers that aren't numbers do no harm
    for (int kind = 0; kind < 4; ++kind)
    {
        AmpFeedback f; f.prepare (48000); float most = 0, last = 0, buffer[32]; double ph = 0; bool ok = true; for (int k = 0; k < 9000; ++k) { float dry[32]; for (int i = 0; i < 32; ++i) { ph += juce::MathConstants<double>::twoPi * (kind == 2 ? 220 : 60) / 48000; dry[i] = buffer[i] = kind == 1 ? 0.004f * (rnd.nextFloat() - 0.5f) : kind == 2 ? 0.2f * (float) std::sin (ph) : 0.004f * (float) (std::sin (ph) + 0.5 * std::sin (3 * ph)); } f.add (buffer, 32, { true, 1, 1 }, 60, true); for (int i = 0; i < 32; ++i) { ok = ok && std::isfinite (buffer[i]); last = std::abs (buffer[i] - dry[i]); most = juce::jmax (most, last); buffer[i] = kind == 3 && k % 50 == 0 ? std::numeric_limits<float>::quiet_NaN() : juce::jlimit (-1.0f, 1.0f, buffer[i] * 3000); } f.hear (buffer, buffer, 32); }
        check (ok, "finite numbers"); check (most < (kind == 2 ? 0.05f : 0.002f), "source " + juce::String (kind) + " doesn't howl (" + juce::String (most, 5) + ")");
    }
    // A note over hum: when it's damped, the hum doesn't take over
    { AmpFeedback f; f.prepare (48000); auto x = pluck (196, 6, 3, 48000, 0.2f); x.insert (x.begin(), 3 * 48000, 0.0f); float after = 0, buffer[32]; for (size_t at = 0; at + 32 <= x.size(); at += 32) { for (int i = 0; i < 32; ++i) buffer[i] = x[at + (size_t) i] += 0.0015f * (float) std::sin (juce::MathConstants<double>::twoPi * 120 * (double) (at + (size_t) i) / 48000); f.add (buffer, 32, { true, 1, 1 }, 60, true); for (int i = 0; i < 32; ++i) { if (at > 48000 * 6.4) after = juce::jmax (after, std::abs (buffer[i] - x[at + (size_t) i])); buffer[i] = juce::jlimit (-1.0f, 1.0f, buffer[i] * 3000); } f.hear (buffer, nullptr, 32); } check (after < 0.002f, "a damped note over hum stays gone (" + juce::String (after, 5) + ")"); }
}

static void ampFeedbackComesAndGoes()
{
    // At the distance it opens with, or closer, every note takes off soon, and none is cut off while the string still rings. x: the guitar. Returns the feedback's peak in every 50 ms
    juce::ScopedNoDenormals nd; auto run = [] (std::vector<float> x, double metres, float gain) { AmpFeedback f; f.prepare (48000); std::vector<float> out; float buffer[32], most = 0; for (size_t at = 0; at + 32 <= x.size(); at += 32) { for (int i = 0; i < 32; ++i) buffer[i] = x[at + (size_t) i]; f.add (buffer, 32, { true, metres, 0.5 }, 60, true); for (int i = 0; i < 32; ++i) { most = juce::jmax (most, std::abs (buffer[i] - x[at + (size_t) i])); buffer[i] = 0.5f * std::tanh (buffer[i] * gain); } f.hear (buffer, nullptr, 32); if ((at / 32 + 1) % 75 == 0) { out.push_back (most); most = 0; } } return out; };
    int late = 0; double worst = 0; for (double hz : { 110.0, 146.8, 196.0, 220.0, 293.7, 392.0, 523.3 }) for (double metres : { 0.6, 0.8, 1.0, 1.25, 1.5 }) { const auto y = run (pluck (hz, 4, 4, 48000, 0.2f), metres, 300); size_t k = 0; while (k < y.size() && y[k] < 0.025f) ++k; worst = juce::jmax (worst, (double) k * 0.05); late += (double) k * 0.05 > 0.8; } check (late == 0, "every note takes off within 0.8 s (" + juce::String (late) + " of 35 late, slowest " + juce::String (worst, 2) + " s)");
    // The steepest step down in 100 ms from where feedback is clearly there, in dB
    auto steepest = [] (const std::vector<float>& y, double from, double to) { double d = 0; for (size_t k = (size_t) (from * 20); k + 2 < juce::jmin (y.size(), (size_t) (to * 20)); ++k) if (y[k] > 0.005f) d = juce::jmax (d, 20.0 * std::log10 (y[k] / juce::jmax (1e-6f, y[k + 2]))); return d; };
    // A low string that dies away slowly is not hum
    std::vector<float> slow ((size_t) (12 * 48000)); for (size_t i = 0; i < slow.size(); ++i) { const double t = (double) i / 48000; double v = 0; for (int n = 1; n < 9; ++n) v += std::sin (juce::MathConstants<double>::twoPi * 82.4 * n * t) / n * std::exp (-t * (0.12 + 0.05 * n)); slow[i] = (float) (0.025 * v * (0.35 + 0.65 * std::exp (-t * 8)) * juce::jmin (1.0, t * 500)); }
    const auto held = run (slow, 1.5, 300); check (*std::min_element (held.begin() + 30, held.end()) > 0.003f, "a slowly dying string isn't taken for hum (" + juce::String (*std::min_element (held.begin() + 30, held.end()), 4) + ")");
    // A string that sinks into the guitar's noise leaves gradually. Damped, it stops as fast as a hand stops it, without a cut
    auto noisy = pluck (220, 14, 14, 48000, 0.1f); noisy.insert (noisy.begin(), 2 * 48000, 0.0f); for (size_t i = 0; i < noisy.size(); ++i) noisy[i] += 0.001f * (float) (std::sin (juce::MathConstants<double>::twoPi * 60 * (double) i / 48000) + 0.5 * std::sin (juce::MathConstants<double>::twoPi * 180 * (double) i / 48000)); const auto gone = run (noisy, 1.5, 300); const double step = steepest (gone, 3, 16); check (step < 6 && gone.back() < 0.0005f, "it fades into the noise (" + juce::String (step, 1) + " dB in 0.1 s at most, then " + juce::String (gone.back(), 5) + ")");
    // Two strings that beat are not a damped one
    auto two = pluck (196, 4, 4, 48000, 0.1f); for (size_t i = 0; i < two.size(); ++i) { const double t = (double) i / 48000; two[i] *= (float) ((0.4 + 0.6 * std::exp (-15 * t)) * (0.61 + 0.39 * std::cos (juce::MathConstants<double>::twoPi * 3.5 * t))); } const auto beat = run (two, 1.5, 300); check (*std::min_element (beat.begin() + 20, beat.begin() + 50) > 0.0015f, "beating strings keep it (" + juce::String (*std::min_element (beat.begin() + 20, beat.begin() + 50), 4) + ")");
}

static void ampFeedbackInTheChain()
{
    const auto note = pluck (220, 4, 3, 48000, 0.2f); auto run = [&note] (Rig& r, double from, double to, int block = 256, std::function<void()> each = {})
    {
        const int a = (int) (from * 48000), total = (int) (to * 48000) - a; juce::AudioBuffer<float> all (2, total), b (2, block); for (int pos = 0; pos < total; pos += block) { const int n = juce::jmin (block, total - pos); b.setSize (2, n, false, false, true); b.clear(); for (int i = 0; i < n; ++i) if (const size_t k = (size_t) (a + pos + i); k < note.size()) for (int c = 0; c < 2; ++c) b.setSample (c, i, note[k]); r.p->processBlock (b, r.midi); for (int c = 0; c < 2; ++c) all.copyFrom (c, pos, b, c, 0, n); if (each) each(); } return all;
    };
    auto fresh = [] (Rig& r, bool on) { ui ([&] { r.p->amp().setSchematic (factoryAmp ("JCM800"), CircuitSlot::newAmp); r.p->set ("ampFeedback", on); r.p->set ("ampFeedbackAmount", 70); }); r.prepare(); r.settle(); r.play (0.3, 0); }; auto loud = [] (const juce::AudioBuffer<float>& b, double from, double to) { const int a = (int) (from * 48000); return juce::Decibels::gainToDecibels (b.getRMSLevel (0, a, (int) (to * 48000) - a)); };
    Rig off, on, other; fresh (off, false); fresh (on, true); fresh (other, true); auto& p = *on.p; const auto x = run (off, 0, 4), y = run (on, 0, 4), z = run (other, 0, 4, 480);
    check (loud (y, 2, 2.9) > loud (x, 2, 2.9) + 6, "a held note rings on (" + juce::String (loud (x, 2, 2.9), 1) + " dB without, " + juce::String (loud (y, 2, 2.9), 1) + " with)"); check (loud (y, 3.5, 4) < loud (x, 3.5, 4) + 1.5, "and stops when the string is damped (" + juce::String (loud (x, 3.5, 4), 1) + ", " + juce::String (loud (y, 3.5, 4), 1) + ")"); check (y.getMagnitude (0, y.getNumSamples()) < 1.1f * x.getMagnitude (0, x.getNumSamples()), "no louder than the pick"); check (p.feedbackNow < 0.01f, "the light goes out");
    check (std::abs (loud (z, 1, 2.9) - loud (y, 1, 2.9)) < 0.5, "the same with another buffer size");
    // The tuner, bypass, another amp and the switch all end it. Nothing is waiting when the sound comes back
    run (on, 0, 1.2); check (p.feedbackNow > 0.02f, "ringing"); ui ([&] { p.tuner.on = true; }); run (on, 1.2, 1.5); check (p.feedbackNow < 0.01f, "the tuner ends it"); ui ([&] { p.tuner.on = false; }); const auto back = run (on, 5, 5.5); check (loud (back, 0.2, 0.5) < loud (x, 3.5, 4) + 1.5, "nothing comes back after tuning");
    run (on, 0, 1.2); ui ([&] { p.set ("bypass", 1); }); run (on, 1.2, 1.5); check (p.feedbackNow < 0.01f, "bypass ends it"); ui ([&] { p.set ("bypass", 0); }); run (on, 5, 5.3);
    run (on, 0, 1.2); ui ([&] { p.amp().setSchematic (factoryAmp ("SLO"), CircuitSlot::newAmp); }); on.settle(); float low = 1; const auto turn = run (on, 1.2, 1.8, 256, [&] { low = juce::jmin (low, p.feedbackNow.load()); }); check (low < 0.05f && finite (turn) && turn.getMagnitude (0, turn.getNumSamples()) < 3, "another amp starts afresh (" + juce::String (low, 3) + ", peak " + juce::String (turn.getMagnitude (0, turn.getNumSamples()), 2) + ")");
    run (on, 0, 1.2); ui ([&] { p.set ("ampFeedback", 0); }); run (on, 1.2, 1.7); check (p.feedbackNow < 0.01f, "the switch ends it");
    // Auto level's promise still holds: never more than 0.5 V into the amp
    ui ([&] { p.set ("ampFeedback", 1); p.set ("ampFeedbackAmount", 100); p.set ("autoLevel", 1); }); float volts = 0; run (on, 0, 3, 256, [&] { for (auto& v : p.waves.data[3]) volts = juce::jmax (volts, std::abs (v.load())); }); check (volts <= SolderProcessor::autoVolts * 1.001f, "auto level keeps its limit (" + juce::String (volts, 3) + " V)");
    // The feedback moves the string, so the guitar's own volume knob turns it down too
    ui ([&] { p.set ("autoLevel", 0); p.set ("ampFeedbackAmount", 70); p.set ("guitar", 1); }); on.settle(); run (on, 0, 1.2); const float rang = p.feedbackNow; check (rang > 0.02f, "rings through the guitar model"); ui ([&] { p.set ("guitarVolume", 0); }); run (on, 1.2, 2.9); check (p.feedbackNow < 0.5f * rang, "with the guitar's volume at 0 the amp stops driving the string (" + juce::String (rang, 3) + ", then " + juce::String (p.feedbackNow.load(), 3) + ")"); ui ([&] { p.set ("guitarVolume", 10); p.set ("guitar", 0); p.set ("ampFeedbackAmount", 100); }); on.settle();
    // Saved with the project and in rigs. Off in anything older, and off is untouched
    ui ([&] { p.set ("ampFeedbackDistance", 3); }); Rig q; q.prepare(); q.restore (on.state()); check (q.p->feedbackSettings().on && std::abs (q.p->feedbackSettings().metres - 3) < 0.02 && q.p->feedbackSettings().amount == 1, "a project brings it back");
    auto old = p.params.copyState(); for (int i = old.getNumChildren(); --i >= 0;) if (old.getChild (i)["id"].toString().startsWith ("ampFeedback")) old.removeChild (i, nullptr); juce::MemoryBlock m; ui ([&] { if (auto xml = old.createXml()) juce::AudioProcessor::copyXmlToBinary (*xml, m); }); q.restore (m); check (! q.p->feedbackSettings().on, "an older project opens without it"); ui ([&] { q.p->set ("ampFeedback", 1); check (q.p->loadRig (RigLibrary::readyMade()[0]).wasOk() && ! q.p->feedbackSettings().on, "and so does a ready-made rig"); q.p->set ("ampFeedback", 1); check (q.p->rigChanged(), "switching it on changes a rig"); });
    Rig s; fresh (s, false); ui ([&] { s.p->set ("ampFeedbackAmount", 100); s.p->set ("ampFeedbackDistance", 1); }); const auto same = run (s, 0, 4); float d = 0; for (int i = 0; i < x.getNumSamples(); ++i) d = juce::jmax (d, std::abs (x.getSample (0, i) - same.getSample (0, i))); check (d == 0, "off, its knobs do nothing");
    // In stereo, at other rates, with odd buffers, and on the page
    ui ([&] { s.p->amp().setSchematic (factoryAmp ("JC-120"), CircuitSlot::newAmp); s.p->set ("ampFeedback", 1); }); s.settle(); check (finite (run (s, 0, 1, 77)), "with a stereo amp"); for (double rate : { 44100.0, 96000.0, 192000.0 }) for (int block : { 33, 512 }) { s.prepare (rate, block); check (finite (s.play (0.05, 0.3f, block)), juce::String (rate) + " Hz"); }
    on.open(); ui ([&] { on.e->showPage (SolderEditor::ampPage); juce::Image im (juce::Image::ARGB, 1220, 940, true); for (auto [w, h] : { std::pair { 900, 560 }, { 1220, 940 } }) { on.e->setSize (w, h); juce::Graphics g (im); on.e->paintEntireComponent (g, false); } });
}

#if JUCE_MAC
namespace juce { extern void initialiseNSApplication(); }        // an app gets this from JUCE; without it the message loop below returns at once
#endif

static void rigsKeepEffects()
{
    // Delay, reverb and a loaded reverb file belong to a rig, and leave with it
    RigFolder folder; Rig r; r.prepare(); auto& p = *r.p; RigLibrary lib; juce::AudioBuffer<float> ir (2, 9600); juce::Random rnd (5); for (int c = 0; c < 2; ++c) for (int i = 0; i < 9600; ++i) ir.setSample (c, i, (rnd.nextFloat() - 0.5f) * std::exp (-(float) i / 2000)); const auto wav = wavOf (ir, 48000);
    ui ([&]
    {
        check (p.reverb.loadMemory (wav, "Mine").wasOk(), "a reverb file"); p.set ("reverb", 1); p.set ("reverbType", 2); p.set ("delay", 1); p.set ("delayTime", 500); check (p.saveRig (RigLibrary::fileFor ("Echo"), "Echo", "Clean", {}).wasOk() && ! p.rigChanged(), "saves"); p.reverb.unload(); check (p.rigChanged(), "taking the file out is a change"); lib.refresh();
        const auto& all = RigLibrary::readyMade(); check (p.loadRig (all[0]).wasOk() && ! p.delaySettings().on && ! p.reverbSettings().on && ! p.reverb.loaded(), "a rig without effects switches them off"); check (p.loadRig (all[2]).wasOk() && p.delaySettings().on && p.delaySettings().type == 1 && std::abs (p.delaySettings().seconds - 0.3) < 0.002 && ! p.reverbSettings().on, "Time has its tape echo");
        check (p.loadRig (lib.saved()[0]).wasOk() && p.reverb.loaded() && p.reverb.name() == "Mine" && p.reverbSettings().type == 2 && p.reverbSettings().on && std::abs (p.delaySettings().seconds - 0.5) < 0.002 && ! p.rigChanged(), "and the saved rig brings its reverb file back");
    });
}

static void pedalMenu()
{
    // The menu leaves out the last one and starts new pedals from it, so that has to be the starter however many pedals there are
    const auto& all = SolderProcessor::factoryPedals(); int starters = 0; for (auto& f : all) starters += f.name == "Starter pedal"; check (starters == 1 && all.back().name == "Starter pedal", "the starter comes last, not " + all.back().name);
}

static void pedalRemovedWhileBuilding()
{
    // Taken off before its circuit was ready: the empty place's knobs stay nameless for the host
    Rig r; r.prepare(); r.settle(); auto& p = *r.p; ui ([&] { p.pedal (1).setSchematic (SolderProcessor::factoryPedals()[2].amp, CircuitSlot::newAmp); p.pedal (1).clear(); }); juce::Thread::sleep (100); for (int i = 0; i < 500 && p.pedal (1).engine.isBuilding(); ++i) juce::Thread::sleep (10);
    ui ([&] { p.pedal (1).engine.finishNow(); for (int k = 0; k < SolderProcessor::pedalKnobs; ++k) check (p.pedal (1).knobs[(size_t) k]->getLabelOnly().isEmpty(), "knob " + juce::String (k + 1) + " is called " + p.pedal (1).knobs[(size_t) k]->getLabelOnly()); });
}

/** Up to 1.6.1 the room's stereo pair had left and right swapped. Sounds saved with it stay as they were; everything else gets it right. */
static void roomPairOfOldProjects()
{
    Rig a, b; ui ([&]
    {
        a.p->set ("roomon", 1); a.p->set ("roomStereo", 1); check (! a.p->cabSettings().room.swapped, "a new sound has the pair the right way round");
        auto save = [&] (Rig& r, bool old) { juce::MemoryBlock m; r.p->getStateInformation (m); auto xml = juce::AudioProcessor::getXmlFromBinary (m.getData(), (int) m.getSize()); check (xml != nullptr && xml->hasAttribute ("roomPair"), "the state says which way round the pair is"); if (old) xml->removeAttribute ("roomPair"); m.reset(); juce::AudioProcessor::copyXmlToBinary (*xml, m); return m; };
        auto load = [&] (Rig& r, const juce::MemoryBlock& m) { r.p->setStateInformation (m.getData(), (int) m.getSize()); return r.p->cabSettings().room.swapped; };
        check (! load (b, save (a, false)), "a sound saved now keeps it right"); check (load (b, save (a, true)), "a project from before keeps its sound"); check (load (a, save (b, false)), "also when it's saved again");
        a.p->set ("roomStereo", 0); check (! load (b, save (a, true)), "an old project without the pair gets it right");
    });
    const auto t0 = juce::Time::getMillisecondCounter(); while (a.p->swappedPair && juce::Time::getMillisecondCounter() - t0 < 3000) juce::Thread::sleep (10);
    ui ([&] { a.p->set ("roomStereo", 1); check (! a.p->cabSettings().room.swapped, "switching the pair off and on puts it right"); });
}
static void damagedCabinetFile()
{
    // A file with broken samples is refused, and what was there plays on
    Rig r; r.prepare(); r.settle(); auto& p = *r.p; juce::AudioBuffer<float> ir (1, 500); ir.clear(); ir.setSample (0, 10, 1); ir.setSample (0, 60, std::numeric_limits<float>::quiet_NaN()); juce::MemoryBlock m;
    { std::unique_ptr<juce::OutputStream> os = std::make_unique<juce::MemoryOutputStream> (m, false); juce::WavAudioFormat wav; auto w = wav.createWriterFor (os, juce::AudioFormatWriterOptions().withSampleRate (48000).withNumChannels (1).withBitsPerSample (32).withSampleFormat (juce::AudioFormatWriterOptions::SampleFormat::floatingPoint)); check (w != nullptr && w->writeFromAudioSampleBuffer (ir, 0, 500), "writes"); }
    ui ([&] { p.set ("iron", 1); check (p.cab.loadMemory (m, "Broken").failed(), "refuses it"); check (p.cab.curveIndex() >= 0, "keeps the old one"); }); r.play (0.2); const auto b = r.play (0.3); check (finite (b) && b.getMagnitude (0, b.getNumSamples()) > 1e-3f, "still sounds");
}

/** Everything at once: amps, pedals, rigs, cabinets, effects, quality and sample rates change at random while audio plays on another thread.
    SOLDER_SEED and SOLDER_STEPS in the environment choose another or a longer run. */
// ---- Pedals, amp and rack on a core each
static void threeCores()
{
    if (juce::SystemStats::getNumCpus() < 3) { std::cout << "  not enough cores here" << std::endl; return; }
    // The same notes through two copies, one of them on the audio thread alone: not one bit may differ. Everything at work, the blocks of any size, knobs turned on the way
    struct Case { const char* amp; double rate; int block; bool guitar, room, ring; };
    for (auto& c : { Case { "JCM800", 48000, 128, true, false, false }, Case { "Mark IIC", 96000, 512, false, true, false }, Case { "JC-120", 44100, 64, true, false, false }, Case { "AC30", 48000, 256, true, true, true } })
    {
        Rig a, b; Rig* both[] = { &a, &b }; juce::AudioBuffer<float> x[2][5]; b.p->sharing = SolderProcessor::pieces; const juce::String at (juce::String (c.amp) + ", " + juce::String (c.block) + ": ");
        for (int q = 0; q < 2; ++q)
        {
            auto& r = *both[q]; auto& p = *r.p; ui ([&] { p.amp().setSchematic (factoryAmp (c.amp), CircuitSlot::newAmp); for (int i = 0; i < 2; ++i) p.pedal (i).setSchematic (SolderProcessor::factoryPedals()[(size_t) i].amp, CircuitSlot::newAmp);
                for (auto* id : { "compressor", "delay", "reverb" }) p.set (id, 1); if (c.block >= 256) for (int fx : { SolderProcessor::levelerFx, SolderProcessor::equalizerFx, SolderProcessor::limiterFx, SolderProcessor::tapeFx }) p.addToRack (fx, 1); if (c.room) { RackPlugin::folders() = juce::FileSearchPath (juce::File (TEST_EFFECT).getParentDirectory().getFullPathName()); std::vector<juce::PluginDescription> v; RackPlugin::effectsIn (juce::File (TEST_EFFECT), v); check (! v.empty() && p.usePlugin (v[0]).wasOk(), "with a plugin"); } p.set ("guitar", c.guitar); p.set ("roomon", c.room); p.set ("ampFeedback", c.ring); });
            r.prepare (c.rate, c.block); r.settle(); x[q][0] = r.play (0.3, 0.15f, c.block); setKnob (p, p.knobParams[0]->getLabelOnly(), 0.9f); p.pedalParams[0]->setValueNotifyingHost (0.9f); x[q][1] = r.play (0.3, 0.15f, c.block);
            p.params.getParameter ("pedal1on")->setValueNotifyingHost (0); x[q][2] = r.play (0.2, 0.15f, c.block / 2 + 5); p.moveInRack (SolderProcessor::reverbFx, 0); x[q][3] = r.play (0.3, 0.15f, c.block); p.params.getParameter ("cab")->setValueNotifyingHost (0); x[q][4] = r.play (0.1, 0.15f, c.block);
        }
        const auto front = a.p->threads.count (StageThreads::pedals), rack = a.p->threads.count (StageThreads::rack);
        for (int i = 0; i < 5; ++i) { double d = 0, e = 0; for (int ch = 0; ch < 2; ++ch) for (int k = 0; k < x[0][i].getNumSamples(); ++k) { d += juce::square ((double) x[0][i].getSample (ch, k) - x[1][i].getSample (ch, k)); e += juce::square ((double) x[1][i].getSample (ch, k)); } const double db = 10 * std::log10 (d / e + 1e-30); std::cout << "  " << at << "part " << i << " " << db << " dB apart" << std::endl; check (e > 1e-6 && finite (x[0][i]) && d == 0, at + "sounds as on one core, part " + juce::String (i) + " (" + juce::String (db, 1) + " dB)"); }
        std::cout << "  " << at << "pieces on their own thread: pedals " << front.own << " of " << front.own + front.helped << ", rack " << rack.own << " of " << rack.own + rack.helped << std::endl;
        check (rack.own > 0 && (c.ring || front.own > 0), at + "each on its own thread"); check (b.p->threads.count (StageThreads::rack).own == 0, at + "and not when told not to");
        check (a.p->getLatencySamples() == b.p->getLatencySamples(), at + "without more delay");
    }
    // A render stays on one thread, and threads come and go with the host
    Rig r; ui ([&] { r.p->set ("delay", 1); r.p->setNonRealtime (true); }); r.prepare(); r.play (0.1); check (! r.p->threads.ready(), "no threads in a render"); r.p->setNonRealtime (false); for (int i = 0; i < 20; ++i) { r.prepare (48000, 64 << (i % 4)); check (finite (r.play (0.02, 0.1f, 64 << (i % 4))), "prepared again"); }
}

static void everythingTogether()
{
    auto env = [] (const char* n, int d) { const auto t = juce::SystemStats::getEnvironmentVariable (n, {}); return t.isEmpty() ? d : t.getIntValue(); }; const int seed = env ("SOLDER_SEED", 1), steps = env ("SOLDER_STEPS", 60); juce::Random rnd (seed); RigFolder folder; RigLibrary lib; const bool tell = env ("SOLDER_TELL", 0) != 0;
    Rig r (QualityMode::automatic); r.prepare(); r.open(); auto& p = *r.p; const auto &amps = SolderProcessor::factoryAmps(), &boxes = SolderProcessor::factoryPedals(); const auto& rigs = RigLibrary::readyMade(); auto pick = [&] (const auto& v) -> const auto& { return v[(size_t) rnd.nextInt ((int) v.size())]; };
    juce::AudioBuffer<float> ir (2, 24000), quad (4, 6000); for (auto* b : { &ir, &quad }) for (int c = 0; c < b->getNumChannels(); ++c) for (int i = 0; i < b->getNumSamples(); ++i) b->setSample (c, i, (rnd.nextFloat() - 0.5f) * std::exp (-(float) i / 2500)); const auto wav = wavOf (ir, 44100), wav4 = wavOf (quad, 96000);
    std::atomic<bool> stop { false }; std::atomic<int> maxBlock { 256 }; std::mutex gate; std::atomic<bool> clean { true }; std::atomic<float> top { 0 }; juce::StringArray story; juce::MemoryBlock saved;
    std::thread audio ([&] { juce::Random q (seed + 1); while (! stop) { { const std::lock_guard l (gate); const auto b = r.play (0.02, q.nextInt (8) == 0 ? 0.0f : 0.4f * q.nextFloat(), 1 + q.nextInt (maxBlock)); if (! finite (b)) clean = false; else top = juce::jmax (top.load(), b.getMagnitude (0, b.getNumSamples())); } juce::Thread::sleep (1); } });
    for (int k = 0; k < steps; ++k)
    {
        const int what = rnd.nextInt (26); auto say = [&] (const juce::String& s) { story.add (s); if (tell) std::cout << "  " << k << " " << s << std::endl; };
        if (what == 0)      // the host stops, changes rate or buffer size and starts again
        {
            static constexpr double rates[] = { 44100, 48000, 88200, 96000, 192000 }; static constexpr int blocks[] = { 16, 64, 256, 1024, 333 }; const double fs = rates[rnd.nextInt (5)]; const int n = blocks[rnd.nextInt (5)]; say ("prepare " + juce::String (fs) + "/" + juce::String (n)); const std::lock_guard l (gate); maxBlock = n; r.prepare (fs, n);
        }
        else if (what == 1) { say ("offline and back"); { const std::lock_guard l (gate); ui ([&] { p.setNonRealtime (true); }); r.play (0.02, 0.1f, maxBlock); ui ([&] { p.setNonRealtime (false); }); } }
        else ui ([&]
        {
            auto& slot = p.pedal (rnd.nextInt (3));
            switch (what)
            {
                case 2: case 3: { const auto& a = pick (amps); say ("amp " + a.name); p.amp().setSchematic (a.amp, CircuitSlot::newAmp); break; }
                case 4: case 5: { const auto& a = pick (boxes); say ("pedal " + a.name); slot.setSchematic (a.amp, CircuitSlot::newAmp); break; }
                case 6: say ("remove pedal"); slot.clear(); break;
                case 7: say ("swap"); p.swapPedals (0, 1 + rnd.nextInt (2)); break;
                case 8: case 9: { const auto& a = pick (cabinetPresets()); say (juce::String ("cabinet ") + a.name); p.setCabinet (a.spec); break; }
                case 10: case 11: { const auto& a = pick (rigs); say ("rig " + a.name); check (p.loadRig (a).wasOk(), a.name + " loads"); break; }
                case 12: say ("back"); p.goBack(); break;
                case 13: say ("save"); saved.reset(); p.getStateInformation (saved); break;
                case 14: say ("restore"); if (saved.getSize() > 0) p.setStateInformation (saved.getData(), (int) saved.getSize()); break;
                case 15: { say ("reverb file"); const int i = rnd.nextInt (3); if (i == 2) p.reverb.unload(); else check (p.reverb.loadMemory (i ? wav4 : wav, "Test").wasOk(), "reverb loads"); p.set ("reverbType", 2); p.set ("reverb", 1); break; }
                case 16: say ("cabinet file"); if (rnd.nextBool()) p.cab.useCurve (rnd.nextInt (3)); else p.cab.loadMemory (wav, "Test"); p.set ("iron", 1); break;
                case 17: say ("quality"); p.setQualityMode (rnd.nextInt (QualityMode::numModes)); break;
                case 18: say ("undo"); if (rnd.nextBool()) p.amp().undo(); else p.amp().redo(); break;
                case 19: { auto s = p.amp().schematic(); if (s.parts.empty()) break; const int i = rnd.nextInt ((int) s.parts.size()); say ("delete " + juce::String (s.parts[(size_t) i].name)); s.parts.erase (s.parts.begin() + i); p.amp().setSchematic (s, CircuitSlot::sameAmp); break; }
                case 20: { say ("save and load a rig"); const auto f = RigLibrary::fileFor ("Rig " + juce::String (k)); check (p.saveRig (f, f.getFileNameWithoutExtension(), "Lead", "x").wasOk(), "a rig saves"); lib.refresh(); if (! lib.saved().empty()) check (p.loadRig (pick (lib.saved())).wasOk(), "and loads"); break; }
                case 24: { const int fx = rnd.nextInt (SolderProcessor::numEffects); if (rnd.nextInt (3) > 0) { say ("move in the rack"); p.moveInRack (fx, rnd.nextInt (3)); } else if (p.inRack (fx)) { say ("out of the rack"); p.takeFromRack (fx); } else { say ("into the rack"); p.addToRack (fx, rnd.nextInt (4)); } break; }
                case 25: { say ("compressor in or out"); p.set ("compressor", rnd.nextInt (2)); p.setFocus (rnd.nextInt (SolderProcessor::numSlots)); break; }
                case 21: say ("page"); r.e->showPage (rnd.nextInt (SolderEditor::numPages)); r.e->showTuner (rnd.nextInt (6) == 0); { juce::Image im (juce::Image::ARGB, 1180, 740, true); juce::Graphics g (im); r.e->paintEntireComponent (g, true); } break;
                default:            // a handful of settings, anywhere in their range
                    say ("settings"); for (int i = 0; i < 6; ++i) { auto& all = p.getParameters(); auto* q = dynamic_cast<juce::RangedAudioParameter*> (all[rnd.nextInt (all.size())]); if (q == nullptr || q->paramID == "output" || q->paramID.endsWith ("evel") || q->paramID.endsWith ("gain")) continue; q->setValueNotifyingHost (q->convertTo0to1 (q->convertFrom0to1 (rnd.nextFloat()))); if (tell) std::cout << "      " << q->paramID << " " << q->getCurrentValueAsText() << std::endl; }
            }
        });
        juce::Thread::sleep (rnd.nextInt (4) == 0 ? 400 : rnd.nextInt (60)); if (! clean) { check (false, "broken samples with seed " + juce::String (seed) + " after: " + story.joinIntoString ("; ")); break; }
    }
    stop = true; audio.join(); check (top < 60, "no bangs (peak " + juce::String (top.load(), 1) + ", seed " + juce::String (seed) + ")");
    // Whatever happened, a rig still sets everything right, and a saved project sounds the same in a new copy
    ui ([&] { r.e = nullptr; p.setQualityMode (QualityMode::best); p.set ("bypass", 0); p.set ("autoLevel", 0); p.set ("input", 0); p.set ("quality", 0); p.set ("splitSim", 0); p.set ("output", 0); for (auto* own : { "guitar", "myPickup", "myCable", "myInput" }) { auto* x = p.params.getParameter (own); x->setValueNotifyingHost (x->getDefaultValue()); } check (p.loadRig (rigs[6]).wasOk(), "loads a rig at the end"); }); r.prepare(); r.settle(); r.play (1.0);       // Hells Bells: no echoes, whose place in the wave would change the level
    const auto now = r.play (0.5); Rig fresh; ui ([&] { check (fresh.p->loadRig (rigs[6]).wasOk(), "loads"); }); fresh.prepare(); fresh.settle(); fresh.play (1.0); const auto want = fresh.play (0.5);
    for (int i = 0; i < p.getParameters().size(); ++i) { auto *x = dynamic_cast<juce::RangedAudioParameter*> (p.getParameters()[i]), *y = dynamic_cast<juce::RangedAudioParameter*> (fresh.p->getParameters()[i]); if (x == nullptr || (dynamic_cast<KnobParameter*> (x) != nullptr && dynamic_cast<KnobParameter*> (x)->getLabelOnly().isEmpty()) || std::abs (x->getValue() - y->getValue()) < 1e-4f) continue; check (false, x->paramID + " is " + x->getCurrentValueAsText() + " and not " + y->getCurrentValueAsText() + " after a rig (seed " + juce::String (seed) + ")"); }
    const float a = now.getRMSLevel (0, 0, now.getNumSamples()), b = want.getRMSLevel (0, 0, want.getNumSamples()); check (finite (now) && b > 0.001f && std::abs (juce::Decibels::gainToDecibels (a / b)) < 0.7f, "the rig sounds like in a new project (" + juce::String (a) + ", " + juce::String (b) + ", seed " + juce::String (seed) + ")");
}

static void circuitMods()
{
    Rig r; r.prepare(); auto& p = *r.p; const auto& stock = factoryAmp ("JCM800 2203"); ui ([&] { p.amp().setSchematic (stock, CircuitSlot::newAmp); setKnob (p, "Preamp", 0.62f); p.amp().modified = false; p.amp().clearHistory(); }); r.settle(); r.open();
    auto mod = [&] (const char* n) -> const Mod& { for (auto& m : SolderProcessor::mods()) if (m.name == n && m.isFor (stock)) return m; check (false, juce::String ("no mod ") + n); return SolderProcessor::mods().front(); };
    auto value = [&] (const char* n) { auto& s = p.amp().schematic(); const int i = s.findPart (n); return i < 0 ? std::string ("gone") : s.parts[(size_t) i].get ("value"); };
    const auto &hot = mod ("Hotter second stage"), &cold = mod ("Soldano clipper"), &bright = mod ("Bright cap off"), &third = mod ("Extra gain in the third stage"); auto& page = r.e->modsPanel(); const auto wiring = netsOf (stock);
    // What comes out, long enough after a change that the old circuit has faded away
    auto sound = [&] { r.settle(); r.play (0.6); r.phase = 0; r.play (0.2); return r.play (0.2).getRMSLevel (0, 0, 9600); }; auto alike = [] (float a, float b) { return std::abs (juce::Decibels::gainToDecibels (a / b)) < 0.05f; };
    ui ([&] { r.e->showPage (SolderEditor::circuitPage); r.e->showSide (SolderEditor::modsSide); }); const float plain = sound();
    ui ([&] { page.toggle (cold); check (value ("R6") == "39k" && p.amp().modified && p.amp().canUndo(), "one click puts a mod in"); page.toggle (bright); check (value ("C5") == "gone", "and a second one next to it"); }); const float modded = sound(); check (! alike (plain, modded), "it sounds different");
    ui ([&] { check (std::abs (knobAt (p, "Preamp") - 0.62f) < 1e-4f, "the knobs stay"); const auto before = p.amp().schematic().toText(); page.compare (true); check (p.amp().auditioning() && p.amp().schematic().toText() == before, "comparing changes nothing in the drawing"); });
    const float was = sound(); check (alike (was, plain), "Before sounds like the amp without mods (" + juce::String (was) + ", " + juce::String (plain) + ")"); ui ([&] { page.compare (false); check (! p.amp().auditioning(), "After"); }); check (alike (sound(), modded), "After sounds like the mods");
    const auto saved = [&] { ui ([&] { page.compare (true); }); return r.state(); }(); { Rig o; o.prepare(); o.restore (saved); o.settle(); ui ([&] { check (modsIn (SolderProcessor::mods(), o.p->amp().schematic(), stock).size() == 2, "a saved project keeps the mods, also when it's saved while comparing"); }); }
    ui ([&] { r.e->showSide (SolderEditor::details); check (! p.amp().auditioning(), "leaving the page ends the comparison"); r.e->showSide (SolderEditor::modsSide); page.compare (true); r.e->showPage (SolderEditor::ampPage); check (! p.amp().auditioning(), "so does another page"); r.e->showPage (SolderEditor::circuitPage); });
    ui ([&] { page.toggle (hot); check (value ("R6") == "4.7k" && ! cold.isIn (p.amp().schematic(), stock) && bright.isIn (p.amp().schematic(), stock), "a mod takes the place of the one it can't go with"); check (p.amp().undo() && value ("R6") == "39k" && value ("C5") == "gone", "undo takes back one click"); check (p.amp().redo() && value ("R6") == "4.7k", "redo"); r.view().sync(); page.refresh(); });
    ui ([&] { page.toggle (third); auto s = p.amp().schematic(); s.parts[(size_t) s.findPart ("R22")].params["value"] = "56k"; s.title = "Mine"; p.amp().setSchematic (s, CircuitSlot::sameAmp); r.view().sync(); page.refresh(); page.compare (true); page.compare (false); for (auto* m : { &hot, &bright, &third }) page.toggle (*m);
        check (value ("R22") == "56k", "changes by hand stay"); s = p.amp().schematic(); s.parts[(size_t) s.findPart ("R22")].params["value"] = stock.parts[(size_t) stock.findPart ("R22")].get ("value"); s.title = stock.title; check (netsOf (s) == wiring && s.toText() == stock.toText(), "taken out, the amp is what it was"); });
    // Broken by hand: the mod says no and nothing changes. And the page draws for every amp, for one's own and for a pedal
    ui ([&] { auto s = p.amp().schematic(); s.parts.erase (s.parts.begin() + s.findPart ("R6")); p.amp().setSchematic (s, CircuitSlot::sameAmp); r.view().sync(); page.refresh(); const auto t = p.amp().schematic().toText(); page.toggle (hot); check (p.amp().schematic().toText() == t, "a mod without its part does nothing"); });
    // Where each mod comes from reads as a sentence, and all of it fits on the card
    int sources = 0; auto links = [&] (auto& self, juce::Component& c) -> void { for (auto* k : c.getChildren()) { if (auto* l = dynamic_cast<juce::HyperlinkButton*> (k)) { ++sources; juce::AttributedString a; a.append (l->getButtonText(), theme::font (13)); juce::TextLayout t; t.createLayout (a, (float) l->getWidth()); check (l->getWidth() > 0 && t.getHeight() <= (float) l->getHeight() && ! l->getButtonText().startsWith ("From The same") && ! l->getButtonText().startsWith ("From Described"), "the source of a mod: " + l->getButtonText()); } self (self, *k); } };
    ui ([&] { juce::Image im (juce::Image::ARGB, 1220, 940, true); auto draw = [&] { juce::Graphics g (im); r.e->paintEntireComponent (g, true); }; draw(); int n = 0; for (auto& f : SolderProcessor::factoryAmps()) { p.amp().setSchematic (f.amp, CircuitSlot::newAmp); r.view().sync(); page.refresh(); links (links, page); for (auto& m : SolderProcessor::mods()) if (m.isFor (f.amp)) { page.toggle (m); check (m.isIn (p.amp().schematic(), f.amp), f.name + ": " + m.name); ++n; } if (n % 4 == 0) draw(); }
        check (n > 70, "mods for the amps"); check (sources == n, "every mod says where it comes from"); Schematic own; own.title = "Own"; p.amp().setSchematic (own, CircuitSlot::newAmp); r.view().sync(); page.refresh(); draw(); r.e->loadPedal (0, SolderProcessor::factoryPedals().front().amp, false); page.compare (true); r.e->focusOn (1); check (! p.amp().auditioning(), "a pedal's schematic ends the comparison"); page.refresh(); draw(); });
}

/** The loudest moment above 6 kHz, against the loudest of the whole sound, in dB. A low sine has nothing up there, a click does. */
static double clickIn (const juce::AudioBuffer<float>& b, double rate)
{
    double top = 0; for (int c = 0; c < 2; ++c) { juce::dsp::IIR::Filter<double> f[3]; for (auto& q : f) q.coefficients = juce::dsp::IIR::Coefficients<double>::makeHighPass (rate, 6000); for (int i = 0; i < b.getNumSamples(); ++i) { double x = b.getSample (c, i); for (auto& q : f) x = q.processSample (x); if (i > rate * 0.05) top = juce::jmax (top, std::abs (x)); } }
    return juce::Decibels::gainToDecibels (top / b.getMagnitude (0, b.getNumSamples()), -200.0);
}
static void cabinetWithoutClicks()
{
    Rig r; auto& p = *r.p; ui ([&] { p.amp().setSchematic (factoryAmp ("Twin Reverb AB763"), CircuitSlot::newAmp); }); r.prepare(); r.settle(); r.play (1.0, 0.05f);
    auto change = [&] (const char* id, float v) { const auto was = r.play (0.3, 0.05f); ui ([&] { p.set (id, v); }); const auto b = r.play (0.3, 0.05f); juce::AudioBuffer<float> all (2, was.getNumSamples() + b.getNumSamples()); for (int c = 0; c < 2; ++c) { all.copyFrom (c, 0, was, c, 0, was.getNumSamples()); all.copyFrom (c, was.getNumSamples(), b, c, 0, b.getNumSamples()); } const double k = clickIn (all, r.rate); check (k < -45, juce::String (id) + " to " + juce::String (v) + ": no click (" + juce::String (k, 1) + " dB)"); };
    for (auto& [id, v] : std::vector<std::pair<const char*, float>> { { "lowCut", 500 }, { "lowCut", 20 }, { "lowCut", 90 }, { "lowCut", 20 }, { "highCut", 2000 }, { "highCut", 19000 }, { "cabLevel", 18 }, { "cabLevel", -18 }, { "cabLevel", 0 }, { "cab", 0 }, { "cab", 1 } }) change (id, v);
    // Any block size turns them at the same speed, and what is played is what gets exported
    ui ([&] { p.set ("lowCut", 300); }); r.play (0.5, 0.05f); const auto want = r.play (0.5, 0.05f).getRMSLevel (0, 0, 24000); ui ([&] { p.set ("lowCut", 20); }); r.play (0.5, 0.05f); ui ([&] { p.set ("lowCut", 300); }); r.play (0.5, 0.05f, 1); const auto got = r.play (0.5, 0.05f, 1).getRMSLevel (0, 0, 24000); check (std::abs (juce::Decibels::gainToDecibels (got / want)) < 0.1f, "ends at the same setting");
    // The first moments after the host starts are as loud as the same note a second later
    Rig q; ui ([&] { q.p->set ("cab", 0); }); q.prepare(); q.settle(); q.prepare(); q.phase = 0; const auto first = q.play (0.01, 0.05f); q.play (1.0, 0.0f); q.phase = 0; const auto later = q.play (0.01, 0.05f); const float d = juce::Decibels::gainToDecibels (first.getRMSLevel (0, 0, 480) / later.getRMSLevel (0, 0, 480)); check (std::abs (d) < 0.3f, "level at the start (" + juce::String (d, 2) + " dB off)");
}
static void changesWithoutClicks()
{
    auto after = [] (Rig& r, std::function<void()> f, double before) { const auto was = r.play (before, 0.05f); ui (f); const auto wait = r.play (0.02, 0.05f); r.settle(); const auto b = r.play (0.5, 0.05f); juce::AudioBuffer<float> all (2, was.getNumSamples() + wait.getNumSamples() + b.getNumSamples()); int at = 0; for (auto* q : { &was, &wait, &b }) { for (int c = 0; c < 2; ++c) all.copyFrom (c, at, *q, c, 0, q->getNumSamples()); at += q->getNumSamples(); } return all; };
    // Another quality: the filters of the new version know the note already. The chorus used to repeat its edge
    { Rig r (QualityMode::eco); ui ([&] { r.p->amp().setSchematic (factoryAmp ("JC-120"), CircuitSlot::newAmp); }); r.prepare(); r.settle(); r.play (1.0, 0.05f); for (int q : { QualityMode::normal, QualityMode::eco, QualityMode::best }) { const double k = clickIn (after (r, [&] { r.p->setQualityMode (q); }, 0.3037), r.rate); check (k < -45, "quality " + juce::String (q) + ": no click (" + juce::String (k, 1) + " dB)"); } }
    // Another pedal, and none
    { Rig r; auto& p = *r.p; ui ([&] { p.amp().setSchematic (factoryAmp ("Twin Reverb AB763"), CircuitSlot::newAmp); }); r.prepare(); r.settle(); r.play (1.0, 0.05f); auto& boxes = SolderProcessor::factoryPedals(); for (int i : { 0, 3, -1, 5, -1 }) { const double k = clickIn (after (r, [&] { if (i < 0) p.pedal (0).clear(); else p.pedal (0).setSchematic (boxes[(size_t) i].amp, CircuitSlot::newAmp); }, 0.3037), r.rate); check (k < -30, "pedal " + juce::String (i) + ": no click (" + juce::String (k, 1) + " dB)"); } }
    // Another pickup: as if one guitar were unplugged and another plugged in, with a fade each
    { Rig r; auto& p = *r.p; ui ([&] { p.amp().setSchematic (factoryAmp ("Twin Reverb AB763"), CircuitSlot::newAmp); p.set ("guitar", 1); }); r.prepare(); r.settle(); r.play (1.0, 0.05f); for (float v : { 2.0f, 0.0f, 3.0f, 1.0f }) { const double k = clickIn (after (r, [&] { p.set ("guitarPickup", v); }, 0.3037), r.rate); check (k < -45, "pickup " + juce::String (v) + ": no click (" + juce::String (k, 1) + " dB)"); } }
    // Another amp: the old one plays on as it was until the new one is there, and the gap between them is short
    { Rig r; auto& p = *r.p; ui ([&] { p.amp().setSchematic (factoryAmp ("JCM800"), CircuitSlot::newAmp); }); r.prepare(); r.settle(); r.play (1.0, 0.05f); for (auto* name : { "Princeton AA964", "JCM800", "SLO" })
    {
        auto& e = p.amp().engine; const float was = r.play (0.1, 0.05f).getRMSLevel (0, 0, 4800); ui ([&] { p.amp().setSchematic (factoryAmp (name), CircuitSlot::newAmp); }); const auto wait = r.play (0.02, 0.05f); if (e.isBuilding()) { const float d = juce::Decibels::gainToDecibels (wait.getRMSLevel (0, 0, wait.getNumSamples()) / was); check (std::abs (d) < 1.5f, juce::String (name) + ": the one before plays on (" + juce::String (d, 2) + " dB)"); }
        r.settle(); const auto b = r.play (0.5, 0.05f); int quiet = 0, most = 0; for (int i = 0; i < b.getNumSamples(); ++i) { quiet = std::abs (b.getSample (0, i)) < 0.001f ? quiet + 1 : 0; most = juce::jmax (most, quiet); } check (most < 4800, juce::String (name) + ": a short gap (" + juce::String (most / 48.0, 1) + " ms)");
    } }
}
static void knobsOfTheNextAmp()
{
    // Another amp takes over the knobs while this one is in the middle of a block. Its own switches must stay where they are until it's gone
    Rig r; auto& p = *r.p; r.prepare(); double worst = -200; for (int k = 0; k < 12; ++k)
    {
        ui ([&] { p.amp().setSchematic (factoryAmp ("Twin Reverb AB763"), CircuitSlot::newAmp); }); r.settle(); r.play (0.4, 0.05f); const auto a = r.play (0.06, 0.05f); juce::MessageManager::callAsync ([&p, k] { p.amp().setSchematic (factoryAmp (k & 1 ? "5150" : "Dual Rectifier"), CircuitSlot::newAmp); }); const auto b = r.play (0.06 + 0.001 * k, 0.05f); ui ([] {});
        juce::AudioBuffer<float> all (2, a.getNumSamples() + b.getNumSamples()); for (int c = 0; c < 2; ++c) { all.copyFrom (c, 0, a, c, 0, a.getNumSamples()); all.copyFrom (c, a.getNumSamples(), b, c, 0, b.getNumSamples()); } worst = juce::jmax (worst, clickIn (all, r.rate));
    }
    check (worst < -45, "no click (" + juce::String (worst, 1) + " dB)");
}
static void outputLevel()
{
    // The level on an amp's output probe is only loudness. Amps in older projects have none, and sound as they did
    auto without = [] (Schematic s) { for (auto& q : s.parts) if (q.type == PartType::Output) q.params.erase ("level"); return s; }; auto render = [] (const Schematic& s, bool feedback, bool split) { Rig r; ui ([&] { r.p->set ("ampFeedback", feedback); r.p->set ("splitSim", split); r.p->amp().setSchematic (s, CircuitSlot::newAmp); }); r.prepare(); r.settle(); r.play (0.5); const auto a = r.play (0.3, 0.2f), b = r.play (1.5, 0.01f); return std::pair<float, float> { a.getRMSLevel (0, 4800, 9600), b.getRMSLevel (0, 48000, 24000) }; };
    const auto amp = factoryAmp ("JCM800"); double level = 0; for (auto& q : amp.parts) if (q.type == PartType::Output) level = juce::String (q.get ("level")).getDoubleValue(); check (level < -5, "the JCM800 has a level");
    for (int k = 0; k < 3; ++k) { const auto a = render (amp, k == 1, k == 2), b = render (without (amp), k == 1, k == 2); check (std::abs (juce::Decibels::gainToDecibels (a.first / b.first) - level) < 0.05 && std::abs (juce::Decibels::gainToDecibels (a.second / b.second) - level) < 0.3, juce::String (k == 1 ? "with feedback" : k == 2 ? "in two halves" : "by itself") + ": only the level differs (" + juce::String (juce::Decibels::gainToDecibels (a.first / b.first), 2) + ", " + juce::String (juce::Decibels::gainToDecibels (a.second / b.second), 2) + " dB)"); }
}
static void outputGuard()
{
    OutputGuard g; g.prepare (48000); std::vector<float> l (48000), r (48000), was; for (int i = 0; i < 48000; ++i) { l[(size_t) i] = (i < 16000 ? 0.9f : i < 24000 ? 2.0f : 0.9f) * std::sin ((float) i * 0.02f); r[(size_t) i] = 0.5f * l[(size_t) i]; } was = l; for (int i = 0; i < 48000; i += 100) g.process (l.data() + i, r.data() + i, 100);
    float top = 0; bool same = true, side = true; for (size_t i = 0; i < l.size(); ++i) { top = juce::jmax (top, std::abs (l[i])); if (i < 16000) same &= l[i] == was[i]; side &= std::abs (r[i] - 0.5f * l[i]) < 1e-5f; } check (same, "what fits is untouched"); check (top <= OutputGuard::limit, "nothing above the limit"); check (side, "both sides by the same amount"); check (std::abs (l.back() - was.back()) < 0.05f, "and it comes back");
}

int main (int argc, char** argv)
{
   #if JUCE_MAC
    juce::initialiseNSApplication();
   #endif
    const auto settings = juce::File::createTempFile (".settings"); QualityMode::file() = settings;        // never the ones of the person at this computer
    juce::ScopedJuceInitialiser_GUI gui; juce::StringArray only; for (int i = 1; i < argc; ++i) only.add (argv[i]);        // parts of test names; none: all of them
    std::thread t ([&] {
        struct T { const char* n; void (*f)(); }; const T all[] = { { "compressorCircuit", compressorCircuit }, { "rackPlugins", rackPlugins }, { "realPlugins", realPlugins }, { "threeCores", threeCores }, { "rackPlaysBothChannels", rackPlaysBothChannels }, { "effectsRack", effectsRack }, { "rackPage", rackPage }, { "studioGear", studioGear }, { "studioGearInTheRack", studioGearInTheRack }, { "tapeEchoes", tapeEchoes }, { "cabinetWithoutClicks", cabinetWithoutClicks }, { "changesWithoutClicks", changesWithoutClicks }, { "knobsOfTheNextAmp", knobsOfTheNextAmp }, { "outputLevel", outputLevel }, { "outputGuard", outputGuard }, { "circuitMods", circuitMods }, { "ampFeedbackStaysInBounds", ampFeedbackStaysInBounds }, { "ampFeedbackInTheChain", ampFeedbackInTheChain }, { "ampFeedbackComesAndGoes", ampFeedbackComesAndGoes }, { "units", units }, { "pedalMenu", pedalMenu }, { "pedalRemovedWhileBuilding", pedalRemovedWhileBuilding }, { "damagedCabinetFile", damagedCabinetFile }, { "roomPairOfOldProjects", roomPairOfOldProjects }, { "everythingTogether", everythingTogether }, { "equalizerFilters", equalizerFilters }, { "equalizerInTheChain", equalizerInTheChain }, { "equalizerPage", equalizerPage }, { "delayRepeats", delayRepeats }, { "reverbDecay", reverbDecay }, { "reverbImpulse", reverbImpulse }, { "effectsUnderFire", effectsUnderFire }, { "effectsInTheChain", effectsInTheChain }, { "effectsPage", effectsPage }, { "undoAcrossAmps", undoAcrossAmps }, { "stereoAmp", stereoAmp }, { "undoKeepsKnobsWithinOneAmp", undoKeepsKnobsWithinOneAmp }, { "renamedKnobPart", renamedKnobPart }, { "editorFollowsProcessor", editorFollowsProcessor }, { "movingWires", movingWires }, { "fitShowsTheWholeDrawing", fitShowsTheWholeDrawing }, { "unsavedEditsSurviveReopening", unsavedEditsSurviveReopening }, { "stateRoundTrip", stateRoundTrip }, { "variac", variac }, { "powerLine", powerLine }, { "removedPedalStaysSilent", removedPedalStaysSilent }, { "unbuildableAtANewRate", unbuildableAtANewRate }, { "savedFileNames", savedFileNames }, { "readyMadeRigs", readyMadeRigs }, { "savedRigs", savedRigs }, { "rigsWhilePlaying", rigsWhilePlaying }, { "rigsPage", rigsPage }, { "rigsKeepEffects", rigsKeepEffects }, { "autoLevel", autoLevel }, { "guitarInTheChain", guitarInTheChain }, { "guitarWhilePlaying", guitarWhilePlaying }, { "guitarIsSaved", guitarIsSaved }, { "bypassing", bypassing }, { "oversamplingChange", oversamplingChange }, { "ratesAndBlocks", ratesAndBlocks }, { "busLayouts", busLayouts }, { "changingAmpsWhilePlaying", changingAmpsWhilePlaying }, { "cabinets", cabinets }, { "longConvolution", longConvolution }, { "roomAfterRateChange", roomAfterRateChange }, { "inTheRoom", inTheRoom }, { "damagedCircuits", damagedCircuits }, { "qualityModes", qualityModes }, { "rendersAtBest", rendersAtBest }, { "changingQualityWhilePlaying", changingQualityWhilePlaying }, { "speakerLoadsTheAmp", speakerLoadsTheAmp }, { "autoQuality", autoQuality }, { "tunerPitch", tunerPitch }, { "tunerMutes", tunerMutes } };
        for (auto& x : all) if (only.isEmpty() || std::any_of (only.begin(), only.end(), [&] (const juce::String& o) { return juce::String (x.n).containsIgnoreCase (o); })) { testName = x.n; const auto t0 = juce::Time::getMillisecondCounter(); const int f = failed; x.f(); std::cout << (failed == f ? "ok    " : "      ") << x.n << " (" << (juce::Time::getMillisecondCounter() - t0) / 1000.0 << " s)" << std::endl; }
        juce::MessageManager::getInstance()->stopDispatchLoop();
    });
    std::atomic<bool> over { false }; std::thread watch ([&] { for (int s = 0; s < 6000 && ! over; ++s) std::this_thread::sleep_for (std::chrono::milliseconds (100)); if (! over) { std::cout << "FAIL  stuck in " << testName << std::endl; std::_Exit (2); } });      // ten minutes
    juce::MessageManager::getInstance()->runDispatchLoop(); t.join(); over = true; watch.join();
    std::cout << checks - failed << " of " << checks << " checks passed" << std::endl; settings.deleteFile(); return failed == 0 ? 0 : 1;
}
