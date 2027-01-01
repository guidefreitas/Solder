// Circuits written by a language model, without one: parts lists and back, the automatic test bench, and the whole conversation
// with a pretend service on this computer that speaks both protocols.
#include "../plugin/PluginProcessor.h"
#include "../plugin/PluginEditor.h"
#include "../plugin/KeyStore.h"
#include "../core/Nets.h"
#include "../core/Check.h"
#include <csignal>
#include <filesystem>
#include <iostream>
#include <thread>
using namespace solder;

static int checks = 0, failed = 0; static juce::String testName;
static void check (bool ok, const juce::String& what) { ++checks; if (! ok) { ++failed; std::cout << "FAIL  " << testName << ": " << what << std::endl; } }
static void ui (std::function<void()> f) { juce::MessageManager::callSync (std::move (f)); }
static const Schematic& factory (const std::vector<SolderProcessor::Factory>& v, const juce::String& n) { for (auto& f : v) if (f.name.containsIgnoreCase (n)) return f.amp; check (false, "no " + n); return v.front().amp; }
static std::string without (std::string s, const std::string& line) { const auto a = s.find (line); check (a != std::string::npos, "no line " + line); return a == std::string::npos ? s : s.erase (a, s.find ('\n', a) + 1 - a); }
static std::string with (std::string s, const std::string& from, const std::string& to) { const auto a = s.find (from); check (a != std::string::npos, "no " + from); return a == std::string::npos ? s : s.replace (a, from.size(), to); }
static bool has (const std::vector<std::string>& v, const std::string& t) { for (auto& s : v) if (s.find (t) != std::string::npos) return true; return false; }

/** The same parts with the same settings, connected in the same way, whatever the nets are called and wherever they stand. */
static bool same (const Schematic& a, const Schematic& b)
{
    const auto na = a.extractNets(), nb = b.extractNets(); std::map<int, int> there, back; size_t n = 0;
    for (size_t i = 0; i < a.parts.size(); ++i)
    {
        const auto& p = a.parts[i]; if (p.type == PartType::Ground || p.type == PartType::Label) continue; ++n; const int j = b.findPart (p.name); if (j < 0 || b.parts[(size_t) j].type != p.type) return false;
        for (auto& d : partDef (p.type).params) if (p.get (d.key) != b.parts[(size_t) j].get (d.key)) return false;
        for (size_t k = 0; k < partDef (p.type).pins.size(); ++k) { const int x = na.pinNet[i][k], y = nb.pinNet[(size_t) j][k]; if ((x == 0) != (y == 0)) return false; if (auto [e, fresh] = there.insert ({ x, y }); ! fresh && e->second != y) return false; if (auto [e, fresh] = back.insert ({ y, x }); ! fresh && e->second != x) return false; }
    }
    for (auto& p : b.parts) if (p.type != PartType::Ground && p.type != PartType::Label) --n; return n == 0;
}

static void partsLists()
{
    for (auto* v : { &SolderProcessor::factoryAmps(), &SolderProcessor::factoryPedals(), &SolderProcessor::factoryRack() }) for (auto& f : *v)
    {
        Schematic s, again; std::string err; std::vector<std::string> wrong; const bool ok = fromNets (toNets (f.amp), s, wrong); check (ok, f.name + " comes back from its parts list" + (wrong.empty() ? "" : ": " + wrong.front())); if (! ok) continue;
        check (same (f.amp, s) && s.title == f.amp.title && s.pedal == f.amp.pedal && s.rack == f.amp.rack && s.cab == f.amp.cab, f.name + " is the same circuit after drawing it again"); check (Schematic::fromText (s.toText(), again, err) && same (s, again), f.name + " survives saving");
        // Nothing stands on anything else, and hardly any wire had to become a name
        std::set<std::tuple<int, int>> spots; bool apart = true; for (auto& p : s.parts) if (p.type != PartType::Ground && p.type != PartType::Label) for (int k = 0; k < (int) partDef (p.type).pins.size(); ++k) { const auto q = p.pin (k); apart &= spots.insert ({ q.x, q.y }).second; } check (apart, f.name + ": no two pins in the same spot");
    }
}
static void wrongLists()
{
    const auto good = toNets (factory (SolderProcessor::factoryPedals(), "Starter pedal")); Schematic s; auto wrong = [&] (const std::string& t) { std::vector<std::string> w; check (! fromNets (t, s, w) && ! w.empty(), "finds the mistake"); return w; };
    check (has (wrong (with (good, "part OPAMP", "part OPAMPS")), "OPAMPS"), "names an unknown type"); check (has (wrong (with (good, "model=1N4148", "model=1N4149")), "1N4149"), "names an unknown model"); check (has (wrong (with (good, "value=1M", "value=lots")), "lots"), "names a bad number"); check (has (wrong (with (good, "part R R1 1=", "part R R1 5=")), "R1"), "names a wrong pin");
    { std::vector<std::string> w; fromNets ("", s, w); check (! w.empty(), "nothing isn't a circuit"); w.clear(); fromNets ("kind pedal\npart\npart R\npart R R1 1\n= = =\n\"\"\"", s, w); check (! w.empty(), "nonsense is refused without a crash"); }
    const auto two = wrong (with (with (good, "model=1N4148", "model=X"), "value=1M", "value=Y")); check (two.size() >= 2, "finds all mistakes at once");
}

static void testBench()
{
    for (auto& [v, n] : std::vector<std::pair<const std::vector<SolderProcessor::Factory>*, const char*>> { { &SolderProcessor::factoryPedals(), "Starter pedal" }, { &SolderProcessor::factoryPedals(), "RAT" }, { &SolderProcessor::factoryPedals(), "Fuzz Face" }, { &SolderProcessor::factoryRack(), "1176" }, { &SolderProcessor::factoryAmps(), "Champ" }, { &SolderProcessor::factoryAmps(), "Tweed Deluxe" } })
    {
        const auto c = solder::check (factory (*v, n)); for (auto& p : c.problems) check (false, juce::String (n) + ": " + p); check (c.played && ! c.facts.empty(), juce::String (n) + " is measured");
        if (v == &SolderProcessor::factoryAmps()) { double level = 0; for (auto& p : factory (*v, n).parts) if (p.type == PartType::Output) level = juce::String (p.get ("level")).getDoubleValue(); check (std::abs (c.level - level) < 4, juce::String (n) + " gets about the level it was given by hand: " + juce::String (c.level) + " against " + juce::String (level)); }
    }
    const auto good = toNets (factory (SolderProcessor::factoryPedals(), "Starter pedal")), champ = toNets (factory (SolderProcessor::factoryAmps(), "Champ")); auto test = [] (const std::string& t) { Schematic s; std::vector<std::string> w; check (fromNets (t, s, w), "can be drawn" + (w.empty() ? "" : ": " + w.front())); return solder::check (s); };
    { Schematic s = factory (SolderProcessor::factoryPedals(), "Starter pedal"); for (size_t i = 0; i < s.parts.size(); ++i) if (s.parts[i].name == "C4") { s.parts.erase (s.parts.begin() + (long) i); break; } const auto c = solder::check (s); check (has (c.problems, "Hardly any sound"), "a missing coupling capacitor is heard as silence"); }
    check (! test (with (champ, "part R R9 1=n12 2=0 value=220k", "part R R9 1=n12 2=C value=220k")).works(), "a grid tied to the supply is found");
    { const auto c = test (with (good, "part C C4", "part R C4").replace (with (good, "part C C4", "part R C4").find ("value=1u"), 8, "value=10")); check (! c.works() || c.report.find ("With no input: 0.00 V") == std::string::npos, "DC at the output is seen"); }
    { std::atomic<bool> stop { true }; const auto t = juce::Time::getMillisecondCounter(); solder::check (factory (SolderProcessor::factoryAmps(), "JCM800"), &stop); check (juce::Time::getMillisecondCounter() - t < 8000, "a test can be stopped"); }
}

// --- A pretend service --------------------------------------------------------------------------------
struct Service : private juce::Thread
{
    struct Answer { int status = 200; juce::String body; bool breakOff = false; int slow = 0; }; struct Request { juce::String head; juce::var body; };
    Service() : juce::Thread ("service") { for (port = 18431; ! server.createListener (port, "127.0.0.1") && port < 18500;) ++port; AiChoice::testAddress() = "http://127.0.0.1:" + juce::String (port) + "/v1/"; startThread(); }
    ~Service() override { signalThreadShouldExit(); server.close(); stopThread (5000); AiChoice::testAddress().clear(); }
    void run() override
    {
        while (! threadShouldExit())
        {
            std::unique_ptr<juce::StreamingSocket> s (server.waitForNextConnection()); if (s == nullptr) return; std::string in; char b[4096]; size_t body = 0, want = 0; while (body == 0 || in.size() < body + want) { const int n = s->waitUntilReady (true, 5000) == 1 ? s->read (b, sizeof b, false) : 0; if (n <= 0) break; in.append (b, (size_t) n); if (body == 0) if (const auto e = in.find ("\r\n\r\n"); e != std::string::npos) { body = e + 4; want = (size_t) juce::String (in.substr (0, e)).fromFirstOccurrenceOf ("content-length:", false, true).getIntValue(); } }
            Answer a { 500, "{}" }; { const juce::ScopedLock l (lock); requests.push_back ({ juce::String (in.substr (0, body)), juce::JSON::parse (juce::String::fromUTF8 (in.data() + body, (int) (in.size() - body))) }); if (! answers.empty()) { a = answers.front(); answers.erase (answers.begin()); } }
            const juce::String h = "HTTP/1.1 " + juce::String (a.status) + " X\r\nContent-Type: text/event-stream\r\nConnection: close\r\n" + (a.breakOff ? "" : "Content-Length: " + juce::String (a.body.getNumBytesAsUTF8()) + "\r\n") + "\r\n"; s->write (h.toRawUTF8(), (int) h.getNumBytesAsUTF8());
            const auto* t = a.body.toRawUTF8(); const int all = (int) a.body.getNumBytesAsUTF8(); for (int at = 0; at < all && ! threadShouldExit();) { const int n = std::min (777, all - at); if (s->write (t + at, n) <= 0) break; at += n; if (a.slow) sleep (a.slow); }        // in pieces that cut through lines and letters
        }
    }
    void add (Answer a) { const juce::ScopedLock l (lock); answers.push_back (std::move (a)); } std::vector<Request> seen() { const juce::ScopedLock l (lock); return requests; }
    juce::StreamingSocket server; int port; juce::CriticalSection lock; std::vector<Answer> answers; std::vector<Request> requests;
};
static juce::String quoted (const juce::String& s) { return juce::JSON::toString (juce::var (s), true); }
static Service::Answer claude (const juce::String& text, const char* stop = "end_turn")
{
    juce::String t = "event: message_start\ndata: {\"type\":\"message_start\",\"message\":{\"usage\":{\"input_tokens\":10,\"cache_read_input_tokens\":90}}}\n\n"
                     "data: {\"type\":\"content_block_start\",\"index\":0,\"content_block\":{\"type\":\"thinking\",\"thinking\":\"\",\"signature\":\"\"}}\n\ndata: {\"type\":\"content_block_delta\",\"index\":0,\"delta\":{\"type\":\"signature_delta\",\"signature\":\"abc\"}}\n\ndata: {\"type\":\"content_block_delta\",\"index\":0,\"delta\":{\"type\":\"signature_delta\",\"signature\":\"def==\"}}\n\ndata: {\"type\":\"content_block_stop\",\"index\":0}\n\n: ping\n\n"
                     "data: {\"type\":\"content_block_start\",\"index\":1,\"content_block\":{\"type\":\"text\",\"text\":\"\"}}\n\n";
    for (int i = 0; i < text.length(); i += 300) t << "data: {\"type\":\"content_block_delta\",\"index\":1,\"delta\":{\"type\":\"text_delta\",\"text\":" << quoted (text.substring (i, i + 300)) << "}}\n\n"; return { 200, t + "data: {\"type\":\"message_delta\",\"delta\":{\"stop_reason\":\"" + stop + "\"},\"usage\":{\"output_tokens\":25}}\n\ndata: {\"type\":\"message_stop\"}\n\n" };
}
static Service::Answer openAi (const juce::String& text) { juce::String t; for (int i = 0; i < text.length(); i += 300) t << "data: {\"error\":null,\"choices\":[{\"delta\":{\"content\":" << quoted (text.substring (i, i + 300)) << "},\"finish_reason\":null}]}\r\n\r\n"; return { 200, t + "data: {\"choices\":[{\"delta\":{},\"finish_reason\":\"stop\"}]}\r\n\r\ndata: {\"choices\":[],\"usage\":{\"prompt_tokens\":7,\"completion_tokens\":3}}\r\n\r\ndata: [DONE]\r\n\r\n" }; }
static juce::String fenced (const std::string& parts, const juce::String& about = juce::String::fromUTF8 ("A small distortion, caf\xc3\xa9 style.")) { return about + "\n\n```circuit\n" + juce::String::fromUTF8 (parts.c_str()) + "```"; }
static int at (const char* id) { auto& all = AiProvider::all(); for (size_t i = 0; i < all.size(); ++i) if (juce::String (id) == all[i].id) return (int) i; return -1; }
static void use (int provider, const char* model, bool key = true) { auto c = AiChoice::load (provider); c.model = model; c.save(); if (key) keys::save (c.who().id, "test-key-123"); }
static AiWriter::State wait (AiWriter& w) { for (int i = 0; i < 6000 && w.busy(); ++i) juce::Thread::sleep (10); check (! w.busy(), "comes to an end"); return w.state(); }
static juce::String lines (const AiWriter::State& s) { juce::String t; for (auto& l : s.lines) t << l.text << "\n"; return t; }

static void conversation()
{
    Service net; AiWriter w; use (0, "claude-opus-5-6"); const auto good = toNets (factory (SolderProcessor::factoryPedals(), "Starter pedal")); const auto better = with (with (good, "Starter pedal", "Better pedal"), "value=10n", "value=4.7n");
    net.add (claude (fenced (with (good, "model=1N4148", "model=1N9999")))); net.add (claude (fenced (without (with (good, "part C C4", "part C C4"), "part C C4") + "part R RX 1=0 2=0 value=1M\n"))); net.add (claude (fenced (good))); net.add (claude (fenced (better, "Brighter now.")));
    check (w.ask ("a dirty pedal", CircuitSlot::pedalKind), "starts"); check (! w.ask ("another", CircuitSlot::pedalKind), "one at a time"); auto s = wait (w); const auto q = net.seen(); check (q.size() == 4, "two repairs and one review: " + juce::String ((int) q.size()) + "\n" + lines (s)); if (q.size() != 4) return;
    check (s.result.valid() && s.result.circuit.title == "Better pedal" && s.result.about == "Brighter now." && s.result.check.works(), "the improved version is the result"); check (juce::String::fromUTF8 (s.result.circuit.notes.c_str()).contains ("Designed by an AI (claude-opus-5-6) for the request \"a dirty pedal\""), "its notes say where it comes from"); check (s.read == 400 && s.written == 100, "counts tokens");
    // What goes out
    const auto& b = q[0].body; check (q[0].head.startsWith ("POST /v1/messages") && q[0].head.containsIgnoreCase ("x-api-key: test-key-123") && q[0].head.containsIgnoreCase ("anthropic-version: 2026-10-21") && ! q[0].head.containsIgnoreCase ("authorization"), "Claude's headers"); check (b["model"] == "claude-opus-5-6" && (bool) b["stream"] && (int) b["max_tokens"] == 64000 && b["output_config"]["effort"] == "high" && b["fallbacks"] == "default" && ! b.hasProperty ("temperature") && ! b.hasProperty ("thinking"), "Claude's settings"); check (b["system"][0]["text"].toString() == AiWriter::instructions() && b["system"][0]["cache_control"]["type"] == "ephemeral", "cached instructions");
    for (size_t i = 1; i < q.size(); ++i)
    {
        const auto &was = q[i - 1].body["messages"], &is = q[i].body["messages"]; check (is.size() == was.size() + 2, "each round adds an answer and its findings"); bool kept = q[i].body["system"][0]["text"] == b["system"][0]["text"]; for (int k = 0; k < was.size(); ++k) kept &= juce::JSON::toString (was[k], true) == juce::JSON::toString (is[k], true); check (kept, "nothing that was said changes");
        const auto a = is[is.size() - 2]; check (a["role"] == "assistant" && a["content"][0]["type"] == "thinking" && a["content"][0]["signature"] == "abcdef==" && a["content"][1]["text"].toString().contains (juce::String::fromUTF8 ("caf\xc3\xa9")), "Claude gets its blocks back as they were");
    }
    check (q[1].body["messages"][2]["content"].toString().contains ("1N9999"), "the mistake goes back"); check (q[2].body["messages"][4]["content"].toString().contains ("Hardly any sound") || q[2].body["messages"][4]["content"].toString().contains ("only"), "so do the test's findings: " + q[2].body["messages"][4]["content"].toString().substring (0, 300)); check (q[3].body["messages"][6]["content"].toString().contains ("It works") && q[3].body["messages"][6]["content"].toString().contains ("Frequency response"), "and the measurements");

    // A change goes on from there. OK means the circuit stays. Another provider gets the text without Claude's blocks
    net.add (claude (fenced (good, "Darker."))); net.add (claude ("OK")); check (w.talking() && w.ask ("darker please", CircuitSlot::pedalKind), "a change"); s = wait (w); check (s.result.circuit.title == "Starter pedal" && s.result.about == "Darker." && ! lines (s).contains ("OK\n"), "accepted with OK"); check (net.seen()[4].body["messages"].size() == 9 && juce::String::fromUTF8 (s.result.circuit.notes.c_str()).contains ("last changed for \"darker please\""), "same conversation");
    use (at ("openai"), "gpt-test"); net.add (openAi (fenced (better))); net.add (openAi ("OK")); w.ask ("and back", CircuitSlot::pedalKind); s = wait (w); const auto o = net.seen()[6]; check (o.head.startsWith ("POST /v1/chat/completions") && o.head.containsIgnoreCase ("authorization: bearer test-key-123") && ! o.head.containsIgnoreCase ("x-api-key"), "the other protocol's headers"); check (o.body["messages"][0]["role"] == "system" && o.body["messages"][2]["content"].isString() && o.body["messages"][2]["content"].toString().contains ("```circuit") && ! o.body.hasProperty ("max_tokens"), "the other protocol's messages"); check (s.result.circuit.title == "Better pedal" && s.result.model == "gpt-test", "and its circuit: " + lines (s));
    // Another kind starts over, as does a circuit to start from
    const auto& champ = factory (SolderProcessor::factoryAmps(), "Champ"); net.add (openAi (fenced (toNets (champ)))); net.add (openAi ("OK")); w.ask ("more gain", CircuitSlot::ampKind, &champ); s = wait (w); check (net.seen()[8].body["messages"].size() == 2 && net.seen()[8].body["messages"][1]["content"].toString().contains ("part PENTODE V2"), "starts from the amp that is loaded"); check (s.result.kind == CircuitSlot::ampKind && s.lines.front().text == "more gain", "only the new conversation"); double level = -99; for (auto& p : s.result.circuit.parts) if (p.type == PartType::Output) level = juce::String (p.get ("level")).getDoubleValue(); check (level > -6 && level < 5, "the amp's level is set: " + juce::String (level));
    w.startOver(); check (! w.talking() && ! w.state().result.valid(), "starts over");
}
static void trouble()
{
    Service net; use (0, "claude-opus-5-6"); const auto good = toNets (factory (SolderProcessor::factoryPedals(), "Starter pedal")); const auto deaf = with (good, "kind pedal", "kind amp");
    auto once = [&] (std::vector<Service::Answer> a, const juce::String& want, bool result) { AiWriter w; for (auto& x : a) net.add (x); const auto before = net.seen().size(); w.ask ("x", CircuitSlot::pedalKind); const auto s = wait (w); check (lines (s).contains (want), "says \"" + want + "\": " + lines (s)); check (s.result.valid() == result, want + (result ? ": keeps the circuit" : ": no circuit")); return net.seen().size() - before; };
    once ({ { 401, "{\"type\":\"error\",\"error\":{\"type\":\"authentication_error\",\"message\":\"invalid x-api-key\"}}" } }, "key was not accepted", false); once ({ { 404, "{\"error\":{\"message\":\"model: nope\"}}" } }, "doesn't exist for your key", false);
    check (once ({ { 529, "{}" }, claude (fenced (good)), claude ("OK") }, "It works", true) == 3, "tries again when the service is overloaded"); once ({ claude ("", "refusal") }, "declined", false); once ({ claude ("Which amp do you mean?") }, "Which amp do you mean?", false); once ({ { 200, "data: {\"type\":\"error\",\"error\":{\"type\":\"overloaded_error\",\"message\":\"Overloaded\"}}\n\n" } }, "overloaded", false);
    { auto a = claude (fenced (good)); a.body = a.body.substring (0, a.body.length() - 500); a.breakOff = true; once ({ a }, "broke off", false); } once ({ claude (fenced (good)), { 401, "{}" } }, "version that works is ready", true); check (once ({ claude (fenced (good), "max_tokens"), claude (fenced (good)), claude ("OK") }, "cut off", true) == 3, "asks again for an answer that was cut off");
    check (once (std::vector<Service::Answer> ((size_t) AiWriter::mostRounds, claude (fenced (deaf))), "no version that works", false) == (size_t) AiWriter::mostRounds, "gives up in the end");
    { AiWriter w; auto a = claude (fenced (good)); a.slow = 300; net.add (a); w.ask ("x", CircuitSlot::pedalKind); juce::Thread::sleep (700); const auto t = juce::Time::getMillisecondCounter(); w.stop(); const auto s = wait (w); check (juce::Time::getMillisecondCounter() - t < 2500 && lines (s).contains ("Stopped") && ! lines (s).contains ("connection"), "stops in the middle of an answer"); net.add (claude (fenced (good))); net.add (claude ("OK")); check (w.ask ("again", CircuitSlot::pedalKind), "and can be asked again"); check (wait (w).result.valid(), "after which it works"); }
    { Service::Answer never = claude (fenced (good)); never.slow = 1000; net.add (never); const auto t = juce::Time::getMillisecondCounter(); { AiWriter w; w.ask ("x", CircuitSlot::pedalKind); juce::Thread::sleep (300); } check (juce::Time::getMillisecondCounter() - t < 5000, "closing doesn't wait for the service"); }
    keys::forget ("claude"); if (! AiChoice::load (0).hasKey()) once ({}, "There's no key for Claude", false);
}
static void keysAndModels()
{
    Service net; use (at ("gemini"), "gemini-x"); const auto c = AiChoice::load(); check (c.provider == at ("gemini") && c.model == "gemini-x" && c.key() == "test-key-123", "remembers the provider, its model and its key"); check (! AiChoice::file().loadFileAsString().contains ("test-key"), "the key isn't in the settings"); check (AiChoice::load (0).model == "claude-opus-5-6", "each provider has its own model");
    { const auto p = std::make_unique<SolderProcessor>();        // too big for the stack of a thread on a Mac
      juce::MemoryBlock m; p->getStateInformation (m); check (! m.toString().contains ("test-key") && ! m.toBase64Encoding().contains (juce::MemoryBlock ("test-key-123", 12).toBase64Encoding()), "nor in a project"); }
   #if ! JUCE_WINDOWS
    check ((int) std::filesystem::status (std::filesystem::path (keys::folder()) / "gemini").permissions() % 64 == 0, "nobody else can read the file");
   #endif
    AiClient k; juce::String e; net.add ({ 200, "{\"data\":[{\"id\":\"models/gemini-9\"},{\"id\":\"text-embedding-3\"},{\"id\":\"gemini-8\"}]}" }); const auto m = k.models (c, c.key(), e); check (m.joinIntoString (",") == "gemini-9,gemini-8" && e.isEmpty(), "lists the models that talk: " + m.joinIntoString (",")); net.add ({ 401, "{\"error\":{\"message\":\"bad key\"}}" }); k.models (c, "x", e); check (e.contains ("not accepted") && e.contains ("bad key"), "a wrong key"); keys::forget ("gemini"); check (! keys::has ("gemini"), "forgets a key");
    juce::String rest; check (AiWriter::circuitIn ("Hello.\n```circuit\ntitle \"A\"\npart R R1 1=a 2=0\n```\nBye.", &rest).startsWith ("title") && rest == "Hello.\n\nBye.", "finds the circuit in an answer"); check (AiWriter::circuitIn ("Hi\ntitle \"A\"\nkind pedal\npart R R1 1=a 2=0", &rest).startsWith ("title") && rest == "Hi", "without a fence too"); check (AiWriter::circuitIn ("Just ```code``` here", &rest).isEmpty(), "and none where there is none");
    const auto& i = AiWriter::instructions(); for (int t = 0; t < (int) PartType::Ground; ++t) check (i.contains (juce::String ("\n") + partDef ((PartType) t).id + ": "), "the instructions list every part"); check (i.contains ("\"12AX7\"") && i.contains ("Tremolo") && i.length() < 60000, "and the models: " + juce::String (i.length()));
    Schematic s; std::vector<std::string> w; const bool ok = fromNets (std::string (BinaryData::Tremolo_txt, (size_t) BinaryData::Tremolo_txtSize), s, w); check (ok, "the tremolo example can be drawn"); const auto r = solder::check (s); check (r.works() && r.report.find ("up and down by") != std::string::npos, "and moves");
    for (auto& q : s.parts) if (q.get ("knob") == "Speed") q.params["set"] = "1"; const auto slow = solder::check (s); check (slow.report.find ("up and down by") != std::string::npos, "and is timed when it's slow, too");
}
#if SOLDER_CLAUDE_CODE && ! JUCE_WINDOWS
/** Claude Code, played by a shell script that writes down what it gets and prints prepared answers. */
struct Stand
{
    Stand() { dir = AiChoice::file().getSiblingFile ("stand in"); dir.deleteRecursively(); dir.createDirectory(); auto f = dir.getChildFile ("claude"); f.replaceWithText ("#!/bin/sh\ncd \"$(dirname \"$0\")\"\nn=$(ls | grep -c '^args')\necho \"$@\" > args$n\ncat > in$n\npwd -P > /dev/null\n[ -f wait$n ] && { echo '{\"type\":\"system\"}'; sleep 30; }\ncat out$n\n[ -f err$n ] && { cat err$n >&2; exit 1; }\nexit 0\n", false, false, "\n"); f.setExecutePermission (true); AiChoice::testProgram() = f.getFullPathName(); }
    ~Stand() { AiChoice::testProgram().clear(); }
    void add (const juce::String& out, const juce::String& err = {}) { dir.getChildFile ("out" + juce::String (n)).replaceWithText (out, false, false, "\n"); if (err.isNotEmpty()) dir.getChildFile ("err" + juce::String (n)).replaceWithText (err, false, false, "\n"); ++n; }
    void hang() { dir.getChildFile ("wait" + juce::String (n)).create(); add (""); }
    void say (const juce::String& text, const char* session = "0abc-1") { const juce::String s ("\"session_id\":\"" + juce::String (session) + "\""); add ("{\"type\":\"system\",\"subtype\":\"init\",\"model\":\"claude-opus-test\"," + s + "}\n{\"type\":\"stream_event\",\"event\":{\"type\":\"content_block_delta\",\"delta\":{\"type\":\"text_delta\",\"text\":" + quoted (text.substring (0, 200)) + "}}," + s + "}\n{\"type\":\"result\",\"subtype\":\"success\",\"is_error\":false,\"stop_reason\":\"end_turn\",\"result\":" + quoted (text) + ",\"usage\":{\"input_tokens\":3,\"cache_read_input_tokens\":7,\"output_tokens\":5}," + s + "}\n"); }
    juce::String args (int i) const { return dir.getChildFile ("args" + juce::String (i)).loadFileAsString(); } juce::String in (int i) const { return dir.getChildFile ("in" + juce::String (i)).loadFileAsString(); }
    juce::File dir; int n = 0;
};
static void claudeCode()
{
    use (1, "opus", false); const auto good = toNets (factory (SolderProcessor::factoryPedals(), "Starter pedal")); check (! AiChoice::load().needsKey(), "needs no key");
    {
        Stand p; AiWriter w; p.say (fenced (with (good, "model=1N4148", "model=1N9999"))); p.say (fenced (good)); p.say ("OK"); w.ask ("a dirty pedal", CircuitSlot::pedalKind); auto s = wait (w); check (s.result.valid() && s.result.about.contains (juce::String::fromUTF8 ("caf\xc3\xa9")), "designs a circuit: " + lines (s)); check (s.read == 30 && s.written == 15 && s.result.model == "claude-opus-test", "counts tokens and names the model");
        check (p.args (0).contains ("-p ") && p.args (0).contains ("--tools= ") && p.args (0).contains ("--model opus") && ! p.args (0).contains ("--resume") && p.in (0).contains ("a dirty pedal"), "asks without tools: " + p.args (0)); check (p.args (1).contains ("--resume 0abc-1") && p.in (1).contains ("1N9999") && ! p.in (1).contains ("a dirty pedal"), "goes on in the same conversation with only what's new"); check (AiChoice::file().getSiblingFile ("claude-code").getChildFile ("instructions.txt").loadFileAsString() == AiWriter::instructions(), "with the instructions"); check (AiChoice::file().getSiblingFile ("claude-code").getNumberOfChildFiles (juce::File::findFiles) == 1, "and leaves nothing else behind");
        p.add ("", "No conversation found with session ID: 0abc-1"); p.say (fenced (with (good, "Starter pedal", "Darker pedal")), "0abc-2"); p.say ("OK", "0abc-2"); w.ask ("darker", CircuitSlot::pedalKind); s = wait (w); check (s.result.circuit.title == "Darker pedal" && ! p.args (4).contains ("--resume") && p.in (4).contains ("a dirty pedal") && p.in (4).contains ("darker") && p.args (5).contains ("0abc-2"), "starts again with everything when the conversation is gone: " + lines (s));
    }
    auto once = [&] (const juce::String& out, const juce::String& err, const juce::String& want) { Stand p; p.add (out, err); AiWriter w; w.ask ("x", CircuitSlot::pedalKind); const auto s = wait (w); check (lines (s).contains (want) && ! s.result.valid(), "says \"" + want + "\": " + lines (s)); };
    once ("{\"type\":\"assistant\",\"error\":\"authentication_failed\",\"message\":{}}\n{\"type\":\"result\",\"subtype\":\"success\",\"is_error\":true,\"result\":\"Not logged in\"}\n", "x", "isn't signed in"); once ("", "error: unknown option '--safe-mode'", "too old"); once ("{\"type\":\"result\",\"is_error\":true,\"result\":\"You've hit your session limit\"}\n", "x", "hit your session limit"); once ("", "", "without an answer"); once ("nonsense\n{\n", "boom", "boom");
    { Stand p; p.hang(); AiWriter w; w.ask ("x", CircuitSlot::pedalKind); juce::Thread::sleep (600); const auto t = juce::Time::getMillisecondCounter(); w.stop(); const auto s = wait (w); check (juce::Time::getMillisecondCounter() - t < 2500 && lines (s).contains ("Stopped"), "stops the program"); }
    auto state = [] (const juce::String& out, bool want, const juce::String& text) { Stand p; p.add (out); AiClient c; bool ready = ! want; const auto t = c.programState (AiChoice::load (1), ready); check (ready == want && t.contains (text) && p.args (0).trim() == "auth status", "state: " + t); };
    state ("{\"loggedIn\":true,\"authMethod\":\"claude.ai\",\"subscriptionType\":\"max\"}", true, "your Max plan"); state ("{\"loggedIn\":false,\"authMethod\":\"none\"}", false, "isn't signed in"); state ("{\"loggedIn\":true,\"authMethod\":\"api_key\"}", true, "API key"); state ("what?", true, "doesn't say");
    { auto c = AiChoice::load (1); c.url = "/nowhere/claude"; c.save(); AiWriter w; w.ask ("x", CircuitSlot::pedalKind); check (lines (wait (w)).contains ("wasn't found"), "a wrong path"); c.url.clear(); c.save(); }
}
/** The real program, when SOLDER_TEST_CLAUDE says where it is: with a home of its own, a made-up key and the pretend service, so nothing reaches Anthropic. */
static void realClaudeCode()
{
    const auto path = juce::SystemStats::getEnvironmentVariable ("SOLDER_TEST_CLAUDE", {}); if (path.isEmpty()) return; Service net; const auto home = AiChoice::file().getSiblingFile ("home"); home.createDirectory(); setenv ("HOME", home.getFullPathName().toRawUTF8(), 1); setenv ("ANTHROPIC_API_KEY", "test-key-123", 1); setenv ("ANTHROPIC_BASE_URL", AiChoice::testAddress().upToLastOccurrenceOf ("/v1/", false, false).toRawUTF8(), 1); setenv ("CLAUDE_CODE_DISABLE_NONESSENTIAL_TRAFFIC", "1", 1);
    AiChoice::testProgram() = path; use (1, "opus", false); { AiClient c; bool ready = false; const auto t = c.programState (AiChoice::load (1), ready); check (ready && t.contains ("API key"), "state: " + t); }
    auto full = [] (const juce::String& text) { auto ev = [] (const juce::String& n, const juce::String& rest) { return "event: " + n + "\ndata: {\"type\":\"" + n + "\"" + rest + "}\n\n"; }; return Service::Answer { 200, ev ("message_start", ",\"message\":{\"id\":\"msg_1\",\"type\":\"message\",\"role\":\"assistant\",\"model\":\"claude-opus-5-6\",\"content\":[],\"stop_reason\":null,\"stop_sequence\":null,\"usage\":{\"input_tokens\":10,\"output_tokens\":1}}") + ev ("content_block_start", ",\"index\":0,\"content_block\":{\"type\":\"text\",\"text\":\"\"}") + ev ("content_block_delta", ",\"index\":0,\"delta\":{\"type\":\"text_delta\",\"text\":" + quoted (text) + "}") + ev ("content_block_stop", ",\"index\":0") + ev ("message_delta", ",\"delta\":{\"stop_reason\":\"end_turn\",\"stop_sequence\":null},\"usage\":{\"output_tokens\":25}") + ev ("message_stop", "") }; };
    const auto good = toNets (factory (SolderProcessor::factoryPedals(), "Starter pedal")); net.add (full (fenced (with (good, "model=1N4148", "model=1N9999")))); net.add (full (fenced (good))); net.add (full ("OK")); AiWriter w; w.ask ("a dirty pedal", CircuitSlot::pedalKind); const auto s = wait (w); check (s.result.valid(), "the real program designs a circuit: " + lines (s)); const auto q = net.seen(); check (q.size() == 3, "three questions: " + juce::String ((int) q.size()));
    for (auto& r : q) std::cout << "      " << juce::String (r.head).upToFirstOccurrenceOf ("\r", false, false) << "  messages " << r.body["messages"].size() << ", tools " << r.body["tools"].size() << ", effort " << r.body["output_config"]["effort"].toString() << ", max_tokens " << r.body["max_tokens"].toString() << ", system " << juce::JSON::toString (r.body["system"], true).length() << std::endl; AiChoice::testProgram().clear();
}
#else
static void claudeCode() { check ((at ("claudecode") >= 0) == (SOLDER_CLAUDE_CODE != 0), "Claude Code is only offered in builds that have it"); } static void realClaudeCode() {}
#endif
static void page()
{
    Service net; use (0, "claude-opus-5-6"); SolderProcessor* p = nullptr; juce::AudioProcessorEditor* e = nullptr; ui ([&] { p = new SolderProcessor(); p->setRateAndBufferSizeDetails (48000, 256); p->prepareToPlay (48000, 256); e = p->createEditor(); }); auto& ed = *dynamic_cast<SolderEditor*> (e);
    const auto make = [&] (const Schematic& c, CircuitSlot::Kind k, const juce::String& title) { net.add (claude (fenced (with (toNets (c), "title \"" + c.title, "title \"" + title.toStdString())))); net.add (claude ("OK")); ui ([&] { ed.showPage (SolderEditor::aiPage); auto& a = ed.aiPageView(); a.setKind (k); a.setRequest ("make it"); a.send(); }); const auto s = wait (p->ai); check (s.result.valid(), title + " is made: " + lines (s)); ui ([&] { ed.aiPageView().refresh(); ed.aiPageView().onPlay (s.result.circuit, s.result.kind); }); };
    const auto amp = p->amp().title(); make (factory (SolderProcessor::factoryPedals(), "Starter pedal"), CircuitSlot::pedalKind, "New Fuzz"); check (p->pedal (0).title() == "New Fuzz" && p->pedal (0).modified && p->pedal (0).isOn() && p->amp().title() == amp, "a pedal goes on the board and leaves the amp alone");
    ui ([&] { p->pedal (0).modified = false; }); make (factory (SolderProcessor::factoryPedals(), "RAT"), CircuitSlot::pedalKind, "New Fuzz"); check (! p->pedal (1).loaded() && p->pedal (0).schematic().findPart ("U1") >= 0, "a later version takes the place of the earlier one"); make (factory (SolderProcessor::factoryRack(), "1176"), CircuitSlot::rackKind, "New Squeeze"); check (p->compressor().title() == "New Squeeze" && p->inRack (SolderProcessor::compressorFx), "studio gear goes in the rack"); make (factory (SolderProcessor::factoryAmps(), "Champ"), CircuitSlot::ampKind, "New Amp"); check (p->amp().title() == "New Amp", "an amp replaces the amp");
    // The conversation outlives the window
    ui ([&] { delete e; e = p->createEditor(); }); auto& again = *dynamic_cast<SolderEditor*> (e); ui ([&] { again.showPage (SolderEditor::aiPage); for (auto [x, y] : { std::pair { 900, 560 }, { 1180, 740 }, { 2400, 1600 } }) { again.setSize (x, y); again.createComponentSnapshot (again.getLocalBounds()); } }); check (p->ai.talking(), "still there in a new window"); ui ([&] { delete e; delete p; });
}

#if JUCE_MAC
namespace juce { extern void initialiseNSApplication(); }        // as in plugin_tests
#endif
int main (int argc, char** argv)
{
   #if JUCE_MAC
    juce::initialiseNSApplication();
   #endif
   #if ! JUCE_WINDOWS
    std::signal (SIGPIPE, SIG_IGN);        // the pretend service goes on writing after the app hangs up, which would end this program on a Mac
   #endif
    juce::SystemStats::setApplicationCrashHandler ([] (void*) { std::cout << "FAIL  crashed in " << testName << "\n" << juce::SystemStats::getStackBacktrace() << std::endl; std::_Exit (3); });
    const auto scratch = juce::File::createTempFile ("solder-ai"); scratch.createDirectory(); QualityMode::file() = scratch.getChildFile ("quality.settings"); AiChoice::file() = scratch.getChildFile ("ai.settings"); keys::folder() = scratch.getChildFile ("keys").getFullPathName().toStdString();      // never those of the person at this computer
    juce::ScopedJuceInitialiser_GUI gui; juce::StringArray only; for (int i = 1; i < argc; ++i) only.add (argv[i]);
    std::thread t ([&]
    {
        struct T { const char* n; void (*f)(); }; const T all[] = { { "partsLists", partsLists }, { "wrongLists", wrongLists }, { "testBench", testBench }, { "conversation", conversation }, { "trouble", trouble }, { "keysAndModels", keysAndModels }, { "claudeCode", claudeCode }, { "page", page }, { "realClaudeCode", realClaudeCode } };
        for (auto& x : all) if (only.isEmpty() || only.contains (x.n)) { testName = x.n; const auto t0 = juce::Time::getMillisecondCounter(); const int f = failed; x.f(); std::cout << (failed == f ? "ok    " : "FAIL  ") << x.n << "  " << (juce::Time::getMillisecondCounter() - t0) * 0.001 << " s" << std::endl; } juce::MessageManager::getInstance()->stopDispatchLoop();
    });
    std::atomic<bool> over { false }; std::thread watch ([&] { for (int s = 0; s < 6000 && ! over; ++s) std::this_thread::sleep_for (std::chrono::milliseconds (100)); if (! over) { std::cout << "FAIL  stuck in " << testName << std::endl; std::_Exit (2); } });
    juce::MessageManager::getInstance()->runDispatchLoop(); t.join(); over = true; watch.join(); scratch.deleteRecursively();
    std::cout << checks - failed << " of " << checks << " checks passed" << std::endl; return failed == 0 ? 0 : 1;
}
