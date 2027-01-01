#include "AiClient.h"
#include "KeyStore.h"
#include "Program.h"
#include <map>

const std::vector<AiProvider>& AiProvider::all()
{
    // Model names as of December 2026. The list is refreshed from the provider when a key is saved, and any other name can be typed
    static const std::vector<AiProvider> p {
        { "claude", "Claude", "Anthropic", "https://api.anthropic.com/v1/", "https://platform.claude.com/settings/keys", "ANTHROPIC_API_KEY", true, { "claude-opus-5-6", "claude-fable-5-2", "claude-sonnet-5-6", "claude-haiku-5-5" } },
       #if SOLDER_CLAUDE_CODE
        { "claudecode", "Claude Code", "Anthropic", "", "https://code.claude.com/docs/en/setup", "", true, { "opus", "fable", "sonnet", "haiku" } },
       #endif
        { "openai", "OpenAI", "OpenAI", "https://api.openai.com/v1/", "https://platform.openai.com/api-keys", "OPENAI_API_KEY", false, { "gpt-6.3-astra", "gpt-6.2-astra", "gpt-6.2-sol", "gpt-6-sol", "gpt-6-luna" } },
        { "gemini", "Gemini", "Google", "https://generativelanguage.googleapis.com/v1beta/openai/", "https://aistudio.google.com/apikey", "GEMINI_API_KEY", false, { "gemini-3.8-flash" } },
        { "other", "Another or local", "the address you enter", "http://localhost:11434/v1/", "", "", false, {} } };
    return p;
}

juce::File& AiChoice::file()
{
    static juce::File f = [] { juce::PropertiesFile::Options o; o.applicationName = "AI"; o.filenameSuffix = ".settings"; o.osxLibrarySubFolder = "Application Support"; o.folderName = "Solder"; return o.getDefaultFile(); }();
    return f;
}
static juce::PropertiesFile::Options plain() { juce::PropertiesFile::Options o; o.millisecondsBeforeSaving = -1; return o; }
AiChoice AiChoice::load (int which)
{
    AiChoice c; auto& all = AiProvider::all(); juce::PropertiesFile p (file(), plain()); if (which < 0) { which = 0; const auto id = p.getValue ("provider"); for (size_t i = 0; i < all.size(); ++i) if (id == all[i].id) which = (int) i; }
    c.provider = juce::jlimit (0, (int) all.size() - 1, which); const juce::String id (c.who().id); c.model = p.getValue (id + "Model", c.who().models.empty() ? "" : c.who().models.front()); c.url = c.custom() || c.program() ? p.getValue (id + "Address", c.who().url) : juce::String (c.who().url); return c;
}
void AiChoice::save() const { file().getParentDirectory().createDirectory(); juce::PropertiesFile p (file(), plain()); const juce::String id (who().id); p.setValue ("provider", id); p.setValue (id + "Model", model); if (custom() || program()) p.setValue (id + "Address", url); p.save(); }
static juce::String fromEnvironment (const AiProvider& p) { return juce::String (p.variable).isEmpty() ? juce::String() : juce::SystemStats::getEnvironmentVariable (p.variable, {}).trim(); }
bool AiChoice::hasKey() const { return keys::has (who().id) || fromEnvironment (who()).isNotEmpty(); }
juce::String AiChoice::key() const { const auto k = juce::String::fromUTF8 (keys::load (who().id).c_str()).trim(); return k.isNotEmpty() ? k : fromEnvironment (who()); }

// --- Requests ----------------------------------------------------------------------------------------
juce::String& AiChoice::testProgram() { static juce::String p; return p; }
juce::String AiChoice::programPath() const { if (testProgram().isNotEmpty()) return testProgram(); const auto u = url.trim().unquoted(); if (u.isNotEmpty()) { const auto f = u.startsWithChar ('~') || juce::File::isAbsolutePath (u) ? juce::File (u) : juce::File(); return f.existsAsFile() ? f.getFullPathName() : juce::String(); } return juce::String::fromUTF8 (Program::find ("claude").c_str()); }
juce::String& AiChoice::testAddress() { static juce::String a; return a; }
static juce::String base (const AiChoice& c) { auto u = AiChoice::testAddress().isNotEmpty() ? AiChoice::testAddress() : c.url.trim(); if (! u.contains ("://")) u = "http://" + u; return u.endsWithChar ('/') ? u : u + "/"; }
static juce::String headersFor (const AiChoice& c, const juce::String& key)
{
    const auto k = key.removeCharacters ("\r\n"); juce::String h ("Content-Type: application/json"); if (c.who().claude) return h + "\r\nx-api-key: " + k + "\r\nanthropic-version: 2026-10-21"; return k.isEmpty() ? h : h + "\r\nAuthorization: Bearer " + k;
}
static juce::var object (std::initializer_list<std::pair<const char*, juce::var>> v) { auto* o = new juce::DynamicObject(); for (auto& [k, x] : v) o->setProperty (k, x); return juce::var (o); }
static juce::String errorIn (const juce::String& body) { const auto v = juce::JSON::parse (body); const auto& first = v.isArray() && v.size() > 0 ? v[0] : v; const auto e = first["error"]; return e.isString() ? e.toString() : e["message"].toString(); }
static juce::String explain (int status, const juce::String& body)
{
    const auto said = errorIn (body).substring (0, 400); const juce::String more = said.isEmpty() ? juce::String() : "\n\nIts answer: " + said;
    if (status == 401 || status == 403) return "The key was not accepted. Check it under \"Model and key\"." + more;
    if (status == 404) return "This model or address doesn't exist for your key. Choose another model." + more;
    if (status == 402 || (status == 400 && said.containsIgnoreCase ("credit"))) return "Your account there has no credit left." + more;
    if (status == 429) return "Too many requests, or your account's limit is reached. Try again in a while." + more;
    if (status >= 500) return "The service has a problem or is overloaded right now. Try again in a while." + more;
    return "The request was refused (" + juce::String (status) + ")." + more;
}

void AiClient::stop() { stopped = true; const juce::ScopedLock l (lock); if (now != nullptr) now->cancel(); }

std::unique_ptr<juce::WebInputStream> AiClient::open (const juce::URL& url, const juce::String& headers, bool post, int timeout, juce::String& error, bool& again)
{
    auto s = std::make_unique<juce::WebInputStream> (url, post); s->withExtraHeaders (headers).withConnectionTimeout (timeout).withNumRedirectsToFollow (0);        // a redirect would take the key along
    { const juce::ScopedLock l (lock); now = s.get(); } if (stopped) { error = "Stopped."; const juce::ScopedLock l (lock); now = nullptr; return nullptr; }
    const bool there = s->connect (nullptr); const int status = there ? s->getStatusCode() : 0; again = false; if (there && status >= 200 && status < 300) return s;
    if (stopped) error = "Stopped."; else if (! there || status == 0) { error = "No connection to " + url.getDomain() + ". " + (url.getDomain().startsWith ("localhost") || url.getDomain().startsWith ("127.") ? "Is the program that runs the model started?" : "Are you online?"); }
    else { juce::MemoryOutputStream m; char b[1024]; for (int n; m.getDataSize() < 20000 && (n = s->read (b, sizeof b)) > 0;) m.write (b, (size_t) n); error = explain (status, m.toUTF8()); again = status == 429 || status == 529 || status == 500 || status == 502 || status == 503; }
    { const juce::ScopedLock l (lock); now = nullptr; } return nullptr;
}

juce::StringArray AiClient::models (const AiChoice& c, const juce::String& key, juce::String& error)
{
    juce::StringArray r; bool again = false; error.clear(); auto s = open (juce::URL (base (c) + (c.who().claude ? "models?limit=100" : "models")), headersFor (c, key), false, 20000, error, again); if (s == nullptr) return r;
    juce::MemoryOutputStream m; char b[2048]; for (int n; m.getDataSize() < 4000000 && (n = s->read (b, sizeof b)) > 0;) m.write (b, (size_t) n); { const juce::ScopedLock l (lock); now = nullptr; }
    const auto v = juce::JSON::parse (m.toUTF8()); if (const auto* list = v["data"].getArray()) for (auto& x : *list) { auto id = x["id"].toString(); if (id.startsWith ("models/")) id = id.substring (7); bool talks = id.isNotEmpty(); for (auto* no : { "embed", "tts", "whisper", "dall", "image", "audio", "realtime", "moderation", "transcribe", "sora", "veo", "imagen" }) talks = talks && ! id.containsIgnoreCase (no); if (talks) r.add (id); }
    if (r.isEmpty()) error = "The address answers, but not with a list of models."; return r;
}

AiReply AiClient::ask (const AiChoice& c, const juce::String& key, const juce::String& system, const std::vector<AiMessage>& talk, std::function<void (const juce::String&)> growing)
{
    if (c.program()) return askProgram (c, system, talk, growing); const bool claude = c.who().claude; AiReply r; juce::Array<juce::var> messages; if (! claude) messages.add (object ({ { "role", "system" }, { "content", system } }));
    for (auto& m : talk) messages.add (object ({ { "role", m.mine ? "user" : "assistant" }, { "content", claude && ! m.mine && m.raw.isArray() && m.by == c.who().id ? m.raw : juce::var (m.text) } }));
    auto body = object ({ { "model", c.model }, { "messages", messages }, { "stream", true } }); auto headers = headersFor (c, key); auto* o = body.getDynamicObject();
    if (claude)
    {
        // The long instructions are the same every time, so they're cached and cost a tenth from the second round on
        juce::Array<juce::var> sys; sys.add (object ({ { "type", "text" }, { "text", system }, { "cache_control", object ({ { "type", "ephemeral" } }) } })); o->setProperty ("system", sys); o->setProperty ("max_tokens", 64000);
        const auto& m = c.model; auto is = [&] (std::initializer_list<const char*> l) { for (auto* x : l) if (m.startsWith (x)) return true; return false; };
        if (is ({ "claude-opus-5", "claude-sonnet-5", "claude-fable-5", "claude-haiku-5" })) o->setProperty ("output_config", object ({ { "effort", "high" } }));
        // When a safety filter stops a harmless request by mistake, Anthropic answers with another of its models instead
        if (is ({ "claude-opus-5", "claude-sonnet-5-5", "claude-sonnet-5-6", "claude-fable-5" })) { o->setProperty ("fallbacks", "default"); headers += "\r\nanthropic-beta: server-side-fallback-2026-07-01"; }
    }
    const auto url = juce::URL (base (c) + (claude ? "messages" : "chat/completions")).withPOSTData (juce::JSON::toString (body, true)); std::unique_ptr<juce::WebInputStream> s;
    for (int go = 0; s == nullptr; ++go) { bool again = false; r.error.clear(); s = open (url, headers, true, 900000, r.error, again); if (s == nullptr && (! again || go == 2)) return r; if (s == nullptr) for (int i = 0; i < (go == 0 ? 30 : 100) && ! stopped; ++i) juce::Thread::sleep (100); }

    // Server-sent events: lines that begin with "data:". Claude's blocks are put together again just as they were, because it wants them back like that
    std::map<int, juce::var> blocks; juce::String why, type; bool done = false; juce::uint32 told = 0; juce::MemoryOutputStream line;
    auto add = [] (juce::var& b, const char* k, const juce::var& more) { b.getDynamicObject()->setProperty (k, b[k].toString() + more.toString()); };
    auto event = [&] (const juce::String& t)
    {
        if (! t.startsWith ("data:")) return; const auto d = t.substring (5).trim(); if (d == "[DONE]") { done = true; return; } const auto v = juce::JSON::parse (d); if (! v.isObject()) return; if (! v["error"].isVoid()) { r.error = explain (v["error"]["type"].toString() == "overloaded_error" ? 529 : 500, d); done = true; return; }
        if (claude)
        {
            type = v["type"].toString(); const int i = v["index"];
            if (type == "message_start") r.read = (int) v["message"]["usage"]["input_tokens"] + (int) v["message"]["usage"]["cache_read_input_tokens"] + (int) v["message"]["usage"]["cache_creation_input_tokens"];
            else if (type == "content_block_start") { if (v["content_block"].isObject()) blocks[i] = v["content_block"].clone(); }
            else if (type == "content_block_delta" && blocks.count (i)) { const auto x = v["delta"]; const auto k = x["type"].toString(); if (k == "text_delta") { add (blocks[i], "text", x["text"]); r.text += x["text"].toString(); } else if (k == "thinking_delta") add (blocks[i], "thinking", x["thinking"]); else if (k == "signature_delta") add (blocks[i], "signature", x["signature"]); }
            else if (type == "message_delta") { if (v["delta"]["stop_reason"].isString()) why = v["delta"]["stop_reason"].toString(); if (v["usage"].hasProperty ("output_tokens")) r.written = v["usage"]["output_tokens"]; }
            else if (type == "message_stop") done = true;
        }
        else
        {
            if (v["usage"].isObject()) { r.read = v["usage"]["prompt_tokens"]; r.written = v["usage"]["completion_tokens"]; } const auto list = v["choices"]; if (! list.isArray() || list.size() == 0) return; const auto x = list[0]; r.text += x["delta"]["content"].isString() ? x["delta"]["content"].toString() : juce::String(); if (x["delta"]["refusal"].isString()) r.refusal += x["delta"]["refusal"].toString(); if (x["finish_reason"].isString()) why = x["finish_reason"].toString();
        }
        if (growing && juce::Time::getMillisecondCounter() - told > 150) { told = juce::Time::getMillisecondCounter(); growing (r.text); }
    };
    char b[128]; while (! done && ! stopped) { const int n = s->read (b, sizeof b); if (n <= 0) break; for (int i = 0; i < n; ++i) if (b[i] == '\n') { event (line.toUTF8().trimEnd()); line.reset(); } else line.writeByte (b[i]); } if (line.getDataSize() > 0 && ! done) event (line.toUTF8().trimEnd());       // small pieces: on a Mac a read waits until it's full
    { const juce::ScopedLock l (lock); now = nullptr; } s = nullptr; if (stopped) { r.error = "Stopped."; return r; } if (! r.ok()) return r;
    if (why.isEmpty() && ! done) { r.error = r.text.isEmpty() ? "The connection ended without an answer. Try again." : "The connection broke off in the middle of the answer. Try again."; return r; }
    if (why == "refusal" || why == "content_filter") { r.error = c.name() + " declined this request. Try describing the sound or the circuit in other words."; return r; }
    r.cut = why == "max_tokens" || why == "length" || why == "model_context_window_exceeded"; if (r.text.trim().isEmpty()) { r.error = r.refusal.isNotEmpty() ? r.refusal : r.cut ? juce::String ("The answer got too long before the circuit was finished. Ask for something simpler or choose another model.") : juce::String ("The answer was empty. Try again or choose another model."); return r; }
    if (claude) { juce::Array<juce::var> a; for (auto& [i, x] : blocks) if (x["type"].toString() != "text" || x["text"].toString().isNotEmpty()) a.add (x); r.raw = a; } return r;
}

// --- Claude Code -------------------------------------------------------------------------------------
/** An empty folder of its own, so that Claude Code finds nothing of the player's to read. */
static juce::File programFolder() { auto f = AiChoice::file().getSiblingFile ("claude-code"); f.createDirectory(); return f; }

juce::String AiClient::programState (const AiChoice& c, bool& ready)
{
    ready = false; const auto path = c.programPath(); if (path.isEmpty()) return c.url.trim().isNotEmpty() ? "There's no program at this path." : "Claude Code isn't installed, or not in a usual place. Install it, or enter the full path of the claude program."; Program p; std::string all; char b[1024];
    if (! p.start ({ path.toStdString(), "auth", "status" }, programFolder().getFullPathName().toStdString(), {})) return "Claude Code can't be started from this program. Try the Solder app instead of the plugin.";
    for (int n; all.size() < 100000 && (n = p.read (b, sizeof b, stopped)) > 0;) all.append (b, (size_t) n); p.finish(); const auto t = juce::String::fromUTF8 (all.c_str()), json = t.fromFirstOccurrenceOf ("{", true, false); const auto v = juce::JSON::parse (json); if (! v.hasProperty ("loggedIn")) { ready = true; return "Claude Code is installed. This version doesn't say whether it's signed in."; }
    if (! (bool) v["loggedIn"]) return "Claude Code isn't signed in. Run claude in " + juce::String (juce::SystemStats::getOperatingSystemType() == juce::SystemStats::MacOSX ? "the Terminal app" : "a terminal") + ", sign in there, then press Check again.";
    ready = true; const auto how = v["authMethod"].toString(), plan = v["subscriptionType"].toString(); return how == "claude.ai" || how == "oauth_token" ? "Claude Code is signed in" + (plan.isNotEmpty() ? " with your " + plan.substring (0, 1).toUpperCase() + plan.substring (1) + " plan." : juce::String (".")) : how == "third_party" ? "Claude Code is set up with another cloud provider." : "Claude Code uses an API key, which is billed for use.";
}

AiReply AiClient::askProgram (const AiChoice& c, const juce::String& system, const std::vector<AiMessage>& talk, const std::function<void (const juce::String&)>& growing)
{
    AiReply r; const auto path = c.programPath(); if (path.isEmpty()) { r.error = "Claude Code wasn't found on this computer. Install it, or enter its path under \"Model and key\"."; return r; }
    const auto folder = programFolder(); if (! folder.getChildFile ("instructions.txt").replaceWithText (system, false, false, "\n")) { r.error = "Solder can't write to " + folder.getFullPathName() + "."; return r; }

    // Claude Code keeps the conversation under a number, so it only needs what's new. When it can't go on with that, it gets everything as text
    juce::String session; if (talk.size() > 1) { const auto& last = talk[talk.size() - 2]; if (! last.mine && last.by == c.who().id && last.raw.isString()) session = last.raw.toString().retainCharacters ("0123456789abcdefABCDEF-"); }
    for (;;)
    {
        juce::String input; if (session.isNotEmpty() || talk.size() == 1) input = talk.back().text; else { input = "This is our conversation so far. Answer the last message.\n"; for (auto& m : talk) input << "\n--- " << (m.mine ? "To you" : "Your answer") << " ---\n\n" << m.text << "\n"; }
        // No tools, and none of the player's own instructions, extensions and connections: it only writes text. Arguments without spaces or quotes, because on Windows they may pass through a batch file
        std::vector<std::string> args { path.toStdString(), "-p", "--output-format", "stream-json", "--verbose", "--include-partial-messages", "--safe-mode", "--strict-mcp-config", "--tools=", "--system-prompt-file", "instructions.txt", "--effort", "high", "--model", c.model.retainCharacters ("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_.:/[]@").trimCharactersAtStart ("-").toStdString() };
        if (session.isNotEmpty()) { args.push_back ("--resume"); args.push_back (session.toStdString()); }
        r = {}; if (stopped) { r.error = "Stopped."; return r; } Program p; if (! p.start (args, folder.getFullPathName().toStdString(), input.toStdString())) { r.error = "Claude Code can't be started from this program. Try the Solder app instead of the plugin."; return r; }

        juce::String why, kind, number; bool done = false, failed = false; juce::uint32 told = 0; juce::MemoryOutputStream line;
        auto event = [&] (const juce::String& t)
        {
            const auto v = juce::JSON::parse (t); const auto type = v["type"].toString(); if (v["session_id"].isString()) number = v["session_id"].toString();
            if (type == "system" && v["subtype"] == "init") r.model = v["model"].toString();
            else if (type == "stream_event") { const auto& e = v["event"]; if (e["type"] == "message_start") r.text.clear(); else if (e["delta"]["type"] == "text_delta") { r.text += e["delta"]["text"].toString(); if (growing && juce::Time::getMillisecondCounter() - told > 150) { told = juce::Time::getMillisecondCounter(); growing (r.text); } } }
            else if (type == "assistant" && v["error"].isString()) kind = v["error"].toString();
            else if (type == "result")
            {
                done = true; failed = (bool) v["is_error"]; why = v["stop_reason"].toString(); if (v["result"].isString()) r.text = v["result"].toString(); else if (const auto* e = v["errors"].getArray()) { juce::StringArray all; for (auto& x : *e) all.add (x.toString()); r.text = all.joinIntoString ("\n"); }
                const auto& u = v["usage"]; r.read = (int) u["input_tokens"] + (int) u["cache_read_input_tokens"] + (int) u["cache_creation_input_tokens"]; r.written = u["output_tokens"];
            }
        };
        char b[4096]; for (int n; (n = p.read (b, sizeof b, stopped)) > 0;) for (int i = 0; i < n; ++i) if (b[i] == '\n') { event (line.toUTF8()); line.reset(); } else line.writeByte (b[i]); if (line.getDataSize() > 0) event (line.toUTF8());
        const int code = p.finish(); if (stopped) { r.error = "Stopped."; return r; } const auto said = juce::String::fromUTF8 (p.complaints().c_str()).trim();
        if (failed || ! done)
        {
            const auto text = (failed ? r.text : said).trim(); if (session.isNotEmpty() && (text + said).containsIgnoreCase ("No conversation found")) { session.clear(); continue; }
            if (kind == "authentication_failed" || text.containsIgnoreCase ("not logged in")) r.error = "Claude Code isn't signed in. Run claude in a terminal and sign in there, then try again.";
            else if (said.containsIgnoreCase ("unknown option")) r.error = "This version of Claude Code is too old for Solder. Run \"claude update\" in a terminal, then try again.";
            else r.error = text.isNotEmpty() ? "Claude Code couldn't answer: " + text.substring (0, 500) : "Claude Code ended without an answer (exit code " + juce::String (code) + ").";
            return r;
        }
        if (why == "refusal") { r.error = c.name() + " declined this request. Try describing the sound or the circuit in other words."; return r; }
        r.cut = why == "max_tokens" || why == "model_context_window_exceeded"; if (r.text.trim().isEmpty()) r.error = "The answer was empty. Try again or choose another model."; else if (number.isNotEmpty()) r.raw = number; return r;
    }
}
