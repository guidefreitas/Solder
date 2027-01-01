#include "AiClient.h"
#include "KeyStore.h"
#include <map>

const std::vector<AiProvider>& AiProvider::all()
{
    // Model names as of December 2026. The list is refreshed from the provider when a key is saved, and any other name can be typed
    static const std::vector<AiProvider> p {
        { "claude", "Claude", "Anthropic", "https://api.anthropic.com/v1/", "https://platform.claude.com/settings/keys", "ANTHROPIC_API_KEY", true, { "claude-opus-5-6", "claude-fable-5-2", "claude-sonnet-5-6", "claude-haiku-5-5" } },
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
    c.provider = juce::jlimit (0, (int) all.size() - 1, which); const juce::String id (c.who().id); c.model = p.getValue (id + "Model", c.who().models.empty() ? "" : c.who().models.front()); c.url = c.custom() ? p.getValue (id + "Address", c.who().url) : juce::String (c.who().url); return c;
}
void AiChoice::save() const { file().getParentDirectory().createDirectory(); juce::PropertiesFile p (file(), plain()); const juce::String id (who().id); p.setValue ("provider", id); p.setValue (id + "Model", model); if (custom()) p.setValue (id + "Address", url); p.save(); }
static juce::String fromEnvironment (const AiProvider& p) { return juce::String (p.variable).isEmpty() ? juce::String() : juce::SystemStats::getEnvironmentVariable (p.variable, {}).trim(); }
bool AiChoice::hasKey() const { return keys::has (who().id) || fromEnvironment (who()).isNotEmpty(); }
juce::String AiChoice::key() const { const auto k = juce::String::fromUTF8 (keys::load (who().id).c_str()).trim(); return k.isNotEmpty() ? k : fromEnvironment (who()); }

// --- Requests ----------------------------------------------------------------------------------------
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
    const bool claude = c.who().claude; AiReply r; juce::Array<juce::var> messages; if (! claude) messages.add (object ({ { "role", "system" }, { "content", system } }));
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
