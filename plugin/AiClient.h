// Talks to language models over the internet or on this computer: Claude through Anthropic's own interface, everything else
// through the one that OpenAI introduced and that Google, OpenRouter, Ollama, LM Studio and many others understand as well.
// The player brings their own key, or has Claude Code on this computer do the asking with the sign-in it has: Solder then only
// starts that program and never sees the sign-in. Nothing is sent before they ask for something.
#pragma once
#include <juce_data_structures/juce_data_structures.h>
#include <atomic>
#include <functional>
#include <vector>

struct AiProvider
{
    const char *id, *name, *company, *url, *keyPage, *variable;    // variable: an environment variable that's used when no key is saved
    bool claude; std::vector<const char*> models;                   // the first one is the suggestion
    static const std::vector<AiProvider>& all();
};

/** Which model to ask, for this computer: never part of a project. The key is kept elsewhere, see KeyStore.h. */
struct AiChoice
{
    int provider = 0; juce::String model, url;
    const AiProvider& who() const { return AiProvider::all()[(size_t) provider]; }
    bool program() const { return juce::String (who().id) == "claudecode"; }     // url is then the program's path, or empty to look for it
    bool custom() const { return juce::String (who().id) == "other"; }
    /** What a model is called in a sentence: "Claude" or "gpt-6-sol". */
    juce::String name() const { return who().claude ? juce::String ("Claude") : model.isEmpty() ? juce::String (who().name) : model; }

    static juce::File& file();                                      // tests point this somewhere else
    static juce::String& testAddress();                             // when set, every provider is here
    static juce::String& testProgram();                             // when set, this is Claude Code
    juce::String programPath() const;                               // empty: not found
    static AiChoice load (int provider = -1);                       // as it was last used; -1: also the provider
    void save() const;
    bool hasKey() const; bool needsKey() const { return ! custom() && ! program(); }
    juce::String key() const;                                       // may wait for the player's permission: not on the message thread
};

struct AiMessage { bool mine = true; juce::String text; juce::var raw; juce::String by; };      // mine: from the app. raw: a reply exactly as it came, which only its own provider gets back

struct AiReply { juce::String text, error, refusal, model; juce::var raw; bool cut = false; int read = 0, written = 0; bool ok() const { return error.isEmpty(); } };

class AiClient
{
public:
    /** Waits for the whole answer, for minutes if need be. growing: everything so far, now and then, from this thread. */
    AiReply ask (const AiChoice&, const juce::String& key, const juce::String& system, const std::vector<AiMessage>&, std::function<void (const juce::String&)> growing = {});
    /** What this key can use, which also shows that the key works. */
    juce::StringArray models (const AiChoice&, const juce::String& key, juce::String& error);
    /** Whether Claude Code is there and signed in, in a sentence for the player. Sends nothing. */
    juce::String programState (const AiChoice&, bool& ready);
    void stop();                                                    // from any thread; stays stopped until resume()
    void resume() { stopped = false; }
    bool isStopped() const { return stopped; }
private:
    AiReply askProgram (const AiChoice&, const juce::String& system, const std::vector<AiMessage>&, const std::function<void (const juce::String&)>& growing);
    std::unique_ptr<juce::WebInputStream> open (const juce::URL&, const juce::String& headers, bool post, int timeout, juce::String& error, bool& again);
    juce::CriticalSection lock; juce::WebInputStream* now = nullptr; std::atomic<bool> stopped { false };
};
