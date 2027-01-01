#include "AiWriter.h"
#include "PluginProcessor.h"
#include "../core/Nets.h"
#include "../core/CabSim.h"
#include <BinaryData.h>
using namespace solder;

static juce::String utf (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }
static const char* word (CircuitSlot::Kind k) { return k == CircuitSlot::ampKind ? "amp" : k == CircuitSlot::pedalKind ? "pedal" : "rack"; }

const juce::String& AiWriter::instructions()
{
    static const juce::String all = []
    {
        juce::MemoryOutputStream t; t.write (BinaryData::guide_txt, (size_t) BinaryData::guide_txtSize); t << "\nTHE PARTS\n\nTYPE, what it is, pins; then the settings with their unit and default.\n";
        for (int i = 0; i < (int) PartType::NumTypes; ++i)
        {
            const auto& d = partDef ((PartType) i); if (d.type == PartType::Ground || d.type == PartType::Label) continue; t << "\n" << d.id << ": " << d.title << ". " << d.help << "\n  pins:"; for (size_t k = 0; k < d.pins.size(); ++k) t << " " << utf (pinName (d, k)); t << "\n";
            for (auto& p : d.params) { if (p.kind == ParamDef::Model) { t << "  model: one of the models below (" << p.def << ")\n"; continue; } if (juce::String (p.key) == "tweak") continue; t << "  " << p.key << ": " << p.label; if (*p.unit != 0) t << ", " << p.unit; if (! p.choices.empty()) { t << ", one of"; for (auto& c : p.choices) t << " \"" << utf (c) << "\""; } if (*p.def != 0) t << " (" << p.def << ")"; t << "\n"; }
        }
        const std::pair<ModelKind, const char*> kinds[] = { { ModelKind::Triode, "TRIODE" }, { ModelKind::Pentode, "PENTODE" }, { ModelKind::Rectifier, "RECT" }, { ModelKind::Diode, "D" }, { ModelKind::BJT, "BJT" }, { ModelKind::JFET, "JFET" }, { ModelKind::OpAmp, "OPAMP" } };
        t << "\nTHE MODELS\n"; for (auto& [k, n] : kinds) { t << "\n" << n << ":\n"; for (auto& m : modelLibrary()) if (m.kind == k) t << "  \"" << utf (m.name) << "\": " << utf (m.info) << "\n"; }
        t << "\nTHE CABINETS\n\n"; const auto& cabs = cabinetPresets(); for (size_t i = 0; i < cabs.size(); ++i) t << (int) i << ": " << cabs[i].name << "\n";
        t << "\nEXAMPLES\n\nThese work in the app. Their notes are left out or shortened.\n"; auto show = [&] (const juce::String& s) { t << "\n```circuit\n" << s.trim() << "\n```\n"; };
        auto factory = [&] (const std::vector<SolderProcessor::Factory>& v, const char* name) { for (auto& f : v) if (f.name.containsIgnoreCase (name)) { auto s = f.amp; s.notes.clear(); for (auto& p : s.parts) if (p.type == PartType::Output) p.params.erase ("level"); show (utf (toNets (s))); return; } };
        factory (SolderProcessor::factoryPedals(), "Starter pedal"); factory (SolderProcessor::factoryPedals(), "Tube Screamer"); show (juce::String::fromUTF8 (BinaryData::Tremolo_txt, BinaryData::Tremolo_txtSize)); factory (SolderProcessor::factoryAmps(), "Champ"); factory (SolderProcessor::factoryAmps(), "JCM800 2203");
        return t.toUTF8();
    }();
    return all;
}

juce::String AiWriter::circuitIn (const juce::String& reply, juce::String* rest)
{
    // The last fenced block with parts in it. Some models forget the fence or the word behind it
    int from = -1, to = -1, inside = 0; for (int at = 0; (at = reply.indexOf (at, "```")) >= 0;) { const int start = reply.indexOf (at, "\n"); if (start < 0) break; int end = reply.indexOf (start, "```"); const bool open = end < 0; if (open) end = reply.length(); const auto b = reply.substring (start, end); if (b.contains ("\npart ") && b.contains ("=")) { from = at; inside = start + 1; to = end; } if (open) break; at = end + 3; }
    if (from < 0) { const int a = reply.indexOf ("\npart "); if (a < 0) { if (rest != nullptr) *rest = reply.trim(); return {}; } int start = reply.substring (0, a).lastIndexOf ("\ntitle "); if (start < 0) start = a; if (rest != nullptr) *rest = reply.substring (0, start).trim(); return reply.substring (start).trim(); }
    if (rest != nullptr) *rest = (reply.substring (0, from).trim() + "\n\n" + reply.substring (juce::jmin (reply.length(), to + 3)).trim()).trim(); return reply.substring (inside, to).trim();
}

AiWriter::~AiWriter() { cancelled = true; client.stop(); stopThread (30000); }
AiWriter::State AiWriter::state() const { const juce::ScopedLock l (lock); auto s = now; if (s.busy) s.seconds = (juce::Time::getMillisecondCounter() - began) * 0.001; return s; }
bool AiWriter::talking() const { const juce::ScopedLock l (lock); return ! now.lines.empty(); }
void AiWriter::note (Line::Who w, const juce::String& t, const juce::String& n) { { const juce::ScopedLock l (lock); now.lines.push_back ({ w, t, n }); } ++changes; }
void AiWriter::doing (const juce::String& t) { { const juce::ScopedLock l (lock); if (now.doing == t) return; now.doing = t; } ++changes; }
void AiWriter::stop() { if (! working) return; cancelled = true; client.stop(); doing ("Stopping"); }
void AiWriter::startOver() { if (working) return; stopThread (5000); talk.clear(); { const juce::ScopedLock l (lock); now.lines.clear(); now.result = {}; now.read = now.written = 0; } ++changes; }

bool AiWriter::ask (const juce::String& request, CircuitSlot::Kind k, const Schematic* from)
{
    if (working || request.trim().isEmpty()) return false; stopThread (5000); if (k != kind || from != nullptr) startOver(); const bool first = talk.empty(); kind = k; wish = request.trim(); if (first) firstWish = wish; choice = AiChoice::load(); cancelled = false; client.resume();
    juce::String t; if (first) t << "Design " << (k == CircuitSlot::ampKind ? "an amplifier (kind amp)" : k == CircuitSlot::pedalKind ? "a pedal (kind pedal)" : "studio gear (kind rack)") << ". The player's request:\n\n" << wish; else t << "The player has tried the last working circuit and asks for a change, or something else of the same kind:\n\n" << wish;
    if (from != nullptr) t << "\n\nStart from this circuit, which the player has loaded, and keep what the request doesn't mention:\n\n```circuit\n" << utf (toNets (*from)) << "\n```";
    if (! first && talk.back().mine) talk.back().text << "\n\n" << t; else talk.push_back ({ true, t, {}, {} }); asked = talk.size() - 1; working = true;      // after a stop, findings may be waiting that the model hasn't seen
    began = juce::Time::getMillisecondCounter(); { const juce::ScopedLock l (lock); now.kind = k; now.busy = true; } note (Line::player, wish); startThread(); return true;
}

juce::String AiWriter::test (const juce::String& parts, const juce::String& about, bool& works)
{
    works = false; auto list = [] (const std::vector<std::string>& v) { juce::String t; for (size_t i = 0; i < v.size() && i < 30; ++i) t << "- " << utf (v[i]) << "\n"; return t; };
    doing ("Drawing the schematic"); Schematic s; std::vector<std::string> wrong; const bool read = fromNets (parts.toStdString(), s, wrong); if (read && (s.pedal != (kind == CircuitSlot::pedalKind) || s.rack != (kind == CircuitSlot::rackKind))) wrong.push_back (std::string ("The kind has to be ") + word (kind) + ".");
    if (! wrong.empty()) { note (Line::app, (wrong.size() == 1 ? juce::String ("A mistake in the parts list: ") : juce::String ((int) wrong.size()) + " mistakes in the parts list, such as: ") + utf (wrong.front())); return "The parts list can't be used yet:\n\n" + list (wrong) + "\nSend the whole corrected circuit."; }
    doing ("Testing the circuit"); auto c = check (s, &cancelled); if (cancelled) return {};
    if (! c.works()) { note (Line::app, "It didn't pass the test: " + utf (c.problems.empty() ? std::string ("it can't be simulated.") : c.problems.front())); return "The app has drawn and tested the circuit. It doesn't work yet.\n\nProblems:\n" + list (c.problems) + (c.remarks.empty() ? juce::String() : "\nAlso worth a look:\n" + list (c.remarks)) + (c.report.empty() ? juce::String() : "\nMeasurements:\n" + utf (c.report)) + "\nFind the cause and send the whole corrected circuit."; }

    works = true; if (kind == CircuitSlot::ampKind) for (auto& p : s.parts) if (p.type == PartType::Output) p.params["level"] = juce::String (c.level, 1).toStdString();
    if (s.title.empty() || s.title.substr (0, 8) == "Untitled") s.title = kind == CircuitSlot::ampKind ? "New amp" : kind == CircuitSlot::pedalKind ? "New pedal" : "New unit";
    s.notes = (utf (s.notes).trim() + "\n\nDesigned by an AI (" + designer + ") for the request \"" + firstWish.substring (0, 400).trimCharactersAtEnd (".") + "\"" + (wish != firstWish ? ", last changed for \"" + wish.substring (0, 400).trimCharactersAtEnd (".") + "\"" : juce::String()) + ". Solder has checked that it works, but nobody has compared it with a real circuit." + (kind == CircuitSlot::ampKind ? " The voltages in a real one are deadly, so don't take this as building instructions." : "")).trim().toStdString();
    { const juce::ScopedLock l (lock); auto& r = now.result; r.circuit = s; r.check = c; r.model = designer; r.kind = kind; if (about.isNotEmpty() || r.number == 0) r.about = about; ++r.number; } ++changes;
    return "The app has drawn and tested the circuit. It works." + (c.remarks.empty() ? juce::String() : "\n\nWorth a look:\n" + list (c.remarks)) + "\n\nMeasurements:\n" + utf (c.report) + "\nCompare this with what the player asked for and with what you intended: voltages, gain, distortion, tone, and whether every knob does its job over a useful range. If it's good, answer only with the word OK. If something should be better, send the whole improved circuit, with the sentences for the player.";
}

void AiWriter::run()
{
    const auto who = choice.name(); const int before = now.result.number; bool reviewed = false; doing ("Getting ready"); const auto key = choice.key(); juce::String trouble;
    if (choice.needsKey() && key.isEmpty()) trouble = "There's no key for " + juce::String (choice.who().name) + " yet, or this computer didn't allow reading it."; if (choice.model.trim().isEmpty()) trouble = "Choose a model first.";
    for (int round = 0; trouble.isEmpty() && ! cancelled; ++round)
    {
        const bool any = now.result.number > before; if (round == mostRounds) { if (! any) trouble = "After " + juce::String (mostRounds) + " tries there's still no version that works. Try a simpler request, or another model."; break; }
        const juce::String verb = reviewed ? " is looking at the measurements" : round > 0 ? " is correcting the circuit" : " is thinking"; doing (who + verb);
        auto r = client.ask (choice, key, instructions(), talk, [&] (const juce::String& t) { int n = 0; for (int at = 0; (at = t.indexOf (at, "\npart ")) >= 0; ++at) ++n; doing (n > 0 ? who + " is writing the circuit: " + juce::String (n) + (n == 1 ? " part" : " parts") : who + verb); });
        { const juce::ScopedLock l (lock); now.read += r.read; now.written += r.written; } if (cancelled) break; if (! r.ok()) { trouble = r.error; break; }
        designer = r.model.isNotEmpty() ? r.model : choice.model; talk.push_back ({ false, r.text, r.raw, choice.who().id }); juce::String about; const auto parts = circuitIn (r.text, &about); auto say = [&] (const juce::String& t) { talk.push_back ({ true, t, {}, {} }); };
        if (r.cut) { if (any) break; note (Line::app, "The answer got too long and was cut off."); say ("Your answer was cut off because it got too long. Send a simpler circuit, complete."); continue; }
        if (parts.isEmpty()) { if (! any && about.isNotEmpty()) note (Line::model, about, who); break; }        // content with the last version or, without one, a question
        if (about.isNotEmpty()) note (Line::model, about, who); bool works = false; const auto findings = test (parts, about, works); if (cancelled) break; 
        if (works && reviewed) { note (Line::app, "The improved version works."); break; } say (findings); if (works) { note (Line::app, "It works. " + who + " is checking the measurements once."); reviewed = true; }
    }
    const bool any = now.result.number > before; if (cancelled) note (Line::app, any ? "Stopped. The last version that works is ready." : "Stopped."); else if (trouble.isNotEmpty()) { if (any) note (Line::app, "The review didn't finish, but the version that works is ready. " + trouble); else note (Line::trouble, trouble); }
    finish();
}

void AiWriter::finish()
{
    if (talk.size() == asked + 1) talk.pop_back();        // a request that was never answered: the player will ask again
    { const juce::ScopedLock l (lock); now.busy = false; now.doing.clear(); now.seconds = (juce::Time::getMillisecondCounter() - began) * 0.001; } working = false; ++changes;
}
