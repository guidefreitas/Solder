#include "RackPlugin.h"
#include "Quality.h"
#include "Theme.h"
#if JUCE_WINDOWS
 #include <process.h>
#else
 #include <unistd.h>
#endif

// ------------------------------------------------------------------------------------------- After a crash
// A plugin that takes Solder down with it while it starts would do so again each time the project, or the app, is opened. So before one is
// started its name goes into a file, and out again once it has run for a while. A name that's still there, from a program that has ended, is held back
namespace
{
    struct Starting
    {
        static juce::File file() { return QualityMode::file().getSiblingFile ("Starting plugins.txt"); }
       #if JUCE_WINDOWS
        static int process() { return _getpid(); }
       #else
        static int process() { return (int) getpid(); }
       #endif
        static juce::String lockName (const juce::String& who) { return "Solder-" + who.upToFirstOccurrenceOf ("-", false, false); }
        /** The number of this process, which another one may get later, and when it began. */
        static const juce::String& me() { static const juce::String id = juce::String (process()) + "-" + juce::String (juce::Time::currentTimeMillis()); return id; }
        /** Held for as long as this program runs, however it ends. */
        static void sign() { static juce::InterProcessLock mine (lockName (me())); static const bool held = mine.enter (0); juce::ignoreUnused (held); }
        static juce::StringArray lines() { juce::StringArray a; file().readLines (a); a.removeEmptyStrings(); return a; }
        static void write (const juce::StringArray& a) { if (a.isEmpty()) file().deleteFile(); else { file().getParentDirectory().createDirectory(); file().replaceWithText (a.joinIntoString ("\n") + "\n", false, false, "\n"); } }
        static void add (const juce::String& plugin) { sign(); auto a = lines(); a.addIfNotAlreadyThere (me() + " " + plugin); write (a); }
        static void remove (const juce::String& plugin) { auto a = lines(); const int i = a.indexOf (me() + " " + plugin); if (i >= 0) { a.remove (i); write (a); } }
        /** Whether it was starting when another program ended. Says so once. */
        static bool crashed (const juce::String& plugin)
        {
            auto a = lines(); bool yes = false; for (int i = a.size(); --i >= 0;)
            {
                const auto who = a[i].upToFirstOccurrenceOf (" ", false, false); if (who == me() || a[i].fromFirstOccurrenceOf (" ", false, false) != plugin) continue;
                if (lockName (who) != lockName (me())) { juce::InterProcessLock theirs (lockName (who)); if (! theirs.enter (0)) continue; theirs.exit(); } a.remove (i); yes = true;
            }
            if (yes) write (a); return yes;
        }
    };
    constexpr juce::uint32 settled = 10000;           // ms until a plugin counts as started

    juce::File trustedFile() { return QualityMode::file().getSiblingFile ("Plugins.txt"); }
    juce::String fileNameOf (const juce::PluginDescription& d) { return d.fileOrIdentifier.replaceCharacter ('\\', '/').fromLastOccurrenceOf ("/", false, false); }
    bool isSolder (const juce::PluginDescription& d) { return d.name == "Solder" && d.manufacturerName == "Solder"; }
}

// ------------------------------------------------------------------------------------------- What is installed
juce::FileSearchPath& RackPlugin::folders() { static juce::FileSearchPath p = juce::VST3PluginFormat().getDefaultLocationsToSearch(); return p; }

std::vector<juce::File> RackPlugin::installed()
{
    juce::VST3PluginFormat f; auto found = f.searchPathsForPlugins (folders(), true, false); juce::StringArray own; trustedFile().readLines (own); for (auto& p : own) if (juce::File::isAbsolutePath (p) && juce::File (p).exists()) found.addIfNotAlreadyThere (p);
    std::vector<juce::File> v; for (auto& p : found) if (const juce::File q (p); q.getFileNameWithoutExtension() != "Solder") v.push_back (q);
    std::sort (v.begin(), v.end(), [] (auto& a, auto& b) { return a.getFileNameWithoutExtension().compareNatural (b.getFileNameWithoutExtension()) < 0; }); return v;
}

void RackPlugin::trust (const juce::File& f)
{
    for (auto& q : installed()) if (q == f) return; juce::StringArray own; trustedFile().readLines (own); own.removeEmptyStrings(); own.addIfNotAlreadyThere (f.getFullPathName()); trustedFile().getParentDirectory().createDirectory(); trustedFile().replaceWithText (own.joinIntoString ("\n") + "\n", false, false, "\n");
}

juce::Result RackPlugin::effectsIn (const juce::File& f, std::vector<juce::PluginDescription>& v)
{
    JUCE_ASSERT_MESSAGE_THREAD
    v.clear(); const auto n = f.getFileNameWithoutExtension(); if (! f.exists()) return juce::Result::fail (n + " isn't there any more."); juce::VST3PluginFormat format; juce::OwnedArray<juce::PluginDescription> all;
    Starting::add (f.getFileName()); format.findAllTypesForFile (all, f.getFullPathName()); Starting::remove (f.getFileName());
    if (all.isEmpty()) return juce::Result::fail (n + " couldn't be opened. It may be damaged, or made for another kind of processor.");
    bool solder = false; for (auto* d : all) { solder = solder || isSolder (*d); if (! d->isInstrument && ! isSolder (*d)) v.push_back (*d); }
    return ! v.empty() ? juce::Result::ok() : juce::Result::fail (solder ? juce::String ("Solder can't go into its own rack.") : n + " is an instrument. The rack takes effects.");
}

// ------------------------------------------------------------------------------------------- Its window
struct RackPlugin::Window : public juce::DocumentWindow
{
    Window (RackPlugin& p, juce::AudioProcessorEditor* e) : DocumentWindow (p.name() + " - Solder", theme::enamel, DocumentWindow::closeButton), owner (p)
    {
        setUsingNativeTitleBar (true); setContentOwned (e, true); setResizable (e->isResizable(), false); setAlwaysOnTop (! juce::JUCEApplicationBase::isStandaloneApp());        // in a DAW it would disappear behind the DAW's own window
        if (p.placed) setTopLeftPosition (p.windowAt); else centreWithSize (getWidth(), getHeight()); setVisible (true); toFront (true);
    }
    ~Window() override { owner.windowAt = getPosition(); owner.placed = true; clearContentComponent(); }
    void closeButtonPressed() override { juce::MessageManager::callAsync ([p = &owner, a = owner.alive] { if (*a) p->showWindow (false); }); }
    RackPlugin& owner;
};

void RackPlugin::showWindow (bool yes)
{
    if (! yes) { if (window != nullptr) { window = nullptr; stale = true; } return; }
    if (window != nullptr) { window->setMinimised (false); window->toFront (true); return; } if (plugin == nullptr || juce::Desktop::getInstance().getDisplays().getPrimaryDisplay() == nullptr) return;
    auto* e = plugin->hasEditor() ? plugin->createEditorAndMakeActive() : nullptr; if (e == nullptr) e = new juce::GenericAudioProcessorEditor (*plugin); window = std::make_unique<Window> (*this, e);
}

// ------------------------------------------------------------------------------------------- Loading
RackPlugin::RackPlugin() = default;
RackPlugin::~RackPlugin() { *alive = false; drop(); }

juce::String RackPlugin::problem() const
{
    switch (now.load())
    {
        case missing: return "Not installed on this computer. The sound goes past it, and the project keeps its settings.";
        case heldBack: return "Solder closed unexpectedly the last time it started this plugin, so it was left out.";
        case failed: return trouble; case waiting: return "Loading..."; case empty: case ready: break;
    }
    return {};
}

/** Lets the sound of the plugin fade out, if there is any, before something is done to it. */
void RackPlugin::quieten()
{
    if (plugin == nullptr) return; leaving = true; const auto start = juce::Time::getMillisecondCounter();
    while (wet.load() > 0 && ! wantOffline && juce::Time::getMillisecondCounter() - played.load() < 30 && juce::Time::getMillisecondCounter() - start < 60) juce::Thread::sleep (1);
}

void RackPlugin::drop()
{
    quieten(); window = nullptr; std::unique_ptr<juce::AudioPluginInstance> old; { const juce::SpinLock::ScopedLockType l (lock); old = std::move (plugin); now = empty; lag = 0; ring = 0; wet = 0; }
    if (old != nullptr) { old->removeListener (this); Starting::remove (fileNameOf (about)); old->releaseResources(); old->setPlayHead (nullptr); } old = nullptr; leaving = false;
}

void RackPlugin::clear() { { const juce::ScopedLock l (waitingLock); pending = {}; } drop(); about = {}; settings.clear(); trouble.clear(); }

/** Stereo if it can, and nothing but its main input and output. */
void RackPlugin::setUp (juce::AudioPluginInstance& p)
{
    using L = juce::AudioProcessor::BusesLayout; const auto one = juce::AudioChannelSet::mono(), two = juce::AudioChannelSet::stereo(); const auto was = p.getBusesLayout();
    for (auto& [in, out] : { std::pair { two, two }, { one, two }, { one, one } })
        for (bool alone : { true, false })
        {
            L l = was; if (l.inputBuses.isEmpty() || l.outputBuses.isEmpty()) return; l.inputBuses.set (0, in); l.outputBuses.set (0, out);
            if (alone) { for (int i = 1; i < l.inputBuses.size(); ++i) l.inputBuses.set (i, juce::AudioChannelSet::disabled()); for (int i = 1; i < l.outputBuses.size(); ++i) l.outputBuses.set (i, juce::AudioChannelSet::disabled()); }
            if (p.setBusesLayout (l)) return;
        }
}

/** Makes it ready for the rate and block size that were asked for last. The lock has to be held, or nobody else know it yet. */
static int makeReady (juce::AudioPluginInstance& p, double rate, int block, bool offline)
{
    p.releaseResources(); p.setNonRealtime (offline); p.setRateAndBufferSizeDetails (rate, block); p.prepareToPlay (rate, block); return juce::jlimit (0, RackPlugin::longestLag - 1, p.getLatencySamples());
}

juce::Result RackPlugin::start (juce::PluginDescription d, const juce::String& text)
{
    JUCE_ASSERT_MESSAGE_THREAD
    double r; int b; bool off; { const juce::ScopedLock l (waitingLock); r = wantRate > 0 ? wantRate : 48000; b = wantBlock > 0 ? wantBlock : 512; off = wantOffline; }
    const auto file = fileNameOf (d); Starting::add (file); juce::String why; auto next = format.createInstanceFromDescription (d, r, b, why);
    auto give = [&] (const juce::String& t) { next = nullptr; Starting::remove (file); return juce::Result::fail (t); };
    if (next == nullptr) return give (d.name + " couldn't be started" + (why.isEmpty() ? juce::String (".") : ": " + why)); setUp (*next); const int i = next->getMainBusNumInputChannels(), o = next->getMainBusNumOutputChannels();
    if (i < 1 || o < 1) return give (d.name + " has no audio input, so it can't be an effect in the rack."); if (i > 2 || o > 2) return give (d.name + " doesn't work in stereo or mono.");
    if (text.isNotEmpty()) { juce::MemoryOutputStream m; if (juce::Base64::convertFromBase64 (m, text)) next->setStateInformation (m.getData(), (int) m.getDataSize()); }
    next->setPlayHead (&head); const int late = makeReady (*next, r, b, off); const double rings = next->getTailLengthSeconds(); juce::AudioBuffer<float> space (juce::jmax (2, next->getTotalNumInputChannels(), next->getTotalNumOutputChannels()), b); std::array<std::vector<float>, 2> line; for (auto& q : line) q.assign ((size_t) longestLag, 0.0f);

    drop(); loadedAt = juce::Time::getMillisecondCounter(); next->addListener (this); about = d; trouble.clear(); settings = text; stale = true; Starting::add (file); starting = true;
    const juce::SpinLock::ScopedLockType l (lock); plugin = std::move (next); io = std::move (space); past = std::move (line); pos = 0; rate = r; ins = i; outs = o; mono = i == 1 || o == 1; lag = late; ring = std::isfinite (rings) ? juce::jlimit (0.0, 30.0, rings) : 30.0; wet = 0; now = ready; return juce::Result::ok();
}

juce::Result RackPlugin::load (const juce::PluginDescription& d) { return start (d, {}); }

juce::Result RackPlugin::tryAgain()
{
    if (now == empty || now == ready || now == waiting) return juce::Result::ok(); auto d = about; const auto file = fileNameOf (d); bool found = false;
    for (auto& f : installed()) if (f.getFileName() == file) { d.fileOrIdentifier = f.getFullPathName(); found = true; break; }
    if (! found) { now = missing; return juce::Result::fail (problem()); } const auto r = start (d, settings); if (r.failed()) { now = failed; trouble = r.getErrorMessage(); } return r;
}

// ------------------------------------------------------------------------------------------- Projects and rigs
void RackPlugin::remember()
{
    if (plugin == nullptr) return; juce::MemoryBlock m; plugin->getStateInformation (m); settings = juce::Base64::toBase64 (m.getData(), m.getSize()); stale = false;
}

RackPlugin::Saved RackPlugin::saved()
{
    { const juce::ScopedLock l (waitingLock); if (pending.about.isNotEmpty()) return pending; } if (now == empty) return {};
    if (juce::MessageManager::existsAndIsCurrentThread()) remember();          // a host that asks from elsewhere gets what follow() remembered last: plugins want this on the message thread, which may be waiting for us
    auto d = about; d.fileOrIdentifier = fileNameOf (d); d.lastFileModTime = {}; d.lastInfoUpdateTime = {}; const auto x = d.createXml(); return { x->toString (juce::XmlElement::TextFormat().singleLine().withoutHeader()), settings };
}

/** Runs f now if this is the message thread. If not, it runs there, and this waits for it for a while: not for ever, in case that thread is waiting for us. */
void RackPlugin::onMessageThread (std::function<void (RackPlugin&)> f)
{
    if (juce::MessageManager::existsAndIsCurrentThread()) { f (*this); return; }
    auto done = std::make_shared<juce::WaitableEvent>(); if (juce::MessageManager::callAsync ([this, a = alive, f, done] { if (*a) f (*this); done->signal(); })) done->wait (1500);
}

void RackPlugin::restore (const Saved& s)
{
    if (s.about.isEmpty()) { onMessageThread ([] (RackPlugin& p) { p.clear(); }); return; }
    if (! juce::MessageManager::existsAndIsCurrentThread()) { const juce::ScopedLock l (waitingLock); pending = s; }
    onMessageThread ([s] (RackPlugin& p) { { const juce::ScopedLock l (p.waitingLock); if (p.pending.about.isNotEmpty() && ! (p.pending == s)) return; } p.restoreNow (s); const juce::ScopedLock l (p.waitingLock); p.pending = {}; });
}

void RackPlugin::restoreNow (const Saved& s)
{
    juce::PluginDescription d; const auto x = juce::parseXML (s.about); if (x == nullptr || ! d.loadFromXml (*x)) { clear(); return; }
    // The one that's playing already only needs its settings. Resetting it ends its echoes
    if (plugin != nullptr && d.uniqueId == about.uniqueId && d.name == about.name && fileNameOf (d) == fileNameOf (about))
    {
        quieten(); loadedAt = juce::Time::getMillisecondCounter(); juce::MemoryOutputStream m; const bool good = juce::Base64::convertFromBase64 (m, s.settings);
        { const juce::SpinLock::ScopedLockType l (lock); if (good && m.getDataSize() > 0) plugin->setStateInformation (m.getData(), (int) m.getDataSize()); plugin->reset(); for (auto& q : past) std::fill (q.begin(), q.end(), 0.0f); wet = 0; } settings = s.settings; stale = true; leaving = false; return;
    }
    // Only from the folders for plugins, or where somebody here chose it: a project or rig from elsewhere can't name any other file to run
    drop(); about = d; about.fileOrIdentifier = fileNameOf (d); settings = s.settings; trouble.clear(); now = missing; if (isSolder (d)) { clear(); return; }
    if (Starting::crashed (fileNameOf (d))) { now = heldBack; return; } tryAgain();
}

// ------------------------------------------------------------------------------------------- Playing
void RackPlugin::prepare (double r, int b, bool offline)
{
    { const juce::ScopedLock l (waitingLock); wantRate = r; wantBlock = b; wantOffline = offline; } if (now == empty) return; onMessageThread ([] (RackPlugin& p) { p.prepareNow(); });
}

void RackPlugin::prepareNow()
{
    if (plugin == nullptr) return; double r; int b; bool off; { const juce::ScopedLock l (waitingLock); r = wantRate; b = wantBlock; off = wantOffline; }
    const juce::SpinLock::ScopedLockType l (lock); lag = makeReady (*plugin, r, b, off); io.setSize (io.getNumChannels(), b); for (auto& q : past) std::fill (q.begin(), q.end(), 0.0f); rate = r; wet = 0;
}

void RackPlugin::process (float* left, float* right, int n, bool on, float mix, const Clock& clock, int offset, bool offline) noexcept
{
    if (now.load() != State::ready) return; bool have = true; if (offline) lock.enter(); else have = lock.tryEnter(); if (! have) return;          // somebody is at work on it: a moment without the plugin
    const juce::ScopeGuard done { [this] { lock.exit(); } }; if (plugin == nullptr || n > io.getNumSamples()) return; played = juce::Time::getMillisecondCounter();
    // The untouched sound, as late as the plugin's
    float* side[] = { left, right }; const int mask = longestLag - 1, late = lag.load(); const float want = on && ! leaving.load() ? 1.0f : 0.0f, step = (float) (1.0 / (0.01 * rate)); float w = wet.load (std::memory_order_relaxed); const bool run = want > 0 || w > 0;
    if (run)
    {
        for (int c = 0; c < io.getNumChannels(); ++c) { auto* d = io.getWritePointer (c); if (c >= ins) juce::FloatVectorOperations::clear (d, n); else if (ins == 2) juce::FloatVectorOperations::copy (d, side[c], n); else for (int i = 0; i < n; ++i) d[i] = 0.5f * (left[i] + right[i]); }
        auto at = clock.at; const double seconds = offset / clock.rate; if (const auto t = at.getTimeInSamples()) at.setTimeInSamples (*t + offset); if (const auto t = at.getTimeInSeconds()) at.setTimeInSeconds (*t + seconds); if (const auto q = at.getPpqPosition(); q && at.getBpm()) at.setPpqPosition (*q + seconds * *at.getBpm() / 60); head.at = at;
        if (plugin->isNonRealtime() != offline) plugin->setNonRealtime (offline); juce::AudioBuffer<float> b (io.getArrayOfWritePointers(), io.getNumChannels(), n); midi.clear(); plugin->processBlock (b, midi);
    }
    const float *got[] = { io.getReadPointer (0), io.getReadPointer (outs == 2 ? 1 : 0) }; const float smooth = (float) (1.0 / (0.02 * rate));
    for (int i = 0; i < n; ++i)
    {
        w = juce::jlimit (0.0f, 1.0f, w + (want > 0 ? step : -step)); blend += juce::jlimit (-smooth, smooth, mix - blend); const float k = w * blend;
        for (int c = 0; c < 2; ++c) { auto& q = past[(size_t) c]; q[(size_t) pos] = side[c][i]; const float dry = q[(size_t) ((pos - late) & mask)], y = run ? got[c][i] : dry; side[c][i] = dry + k * ((std::isfinite (y) ? juce::jlimit (-64.0f, 64.0f, y) : dry) - dry); }        // some send out nonsense: then the sound goes past them
        pos = (pos + 1) & mask;
    }
    wet = w;
}

bool RackPlugin::follow()
{
    if (plugin == nullptr) return false; const auto t = juce::Time::getMillisecondCounter(); if (starting && t - loadedAt.load() > settled) { starting = false; Starting::remove (fileNameOf (about)); }
    if (const int l = juce::jlimit (0, longestLag - 1, plugin->getLatencySamples()); l != lag.load()) lag = l;           // some change it with their settings
    const int k = touched.load(); const bool changed = k != seen; if (changed) { seen = k; seenAt = t; stale = true; } if (stale && t - seenAt > 500 && t - loadedAt.load() > 500) remember(); return changed;
}
