#include "Stages.h"
#include <thread>
#if JUCE_MAC
 #include <dispatch/dispatch.h>
#elif JUCE_LINUX
 #include <semaphore.h>
#endif
#if JUCE_INTEL
 #include <immintrin.h>
#endif

static void relax() noexcept
{
   #if JUCE_INTEL
    _mm_pause();
   #elif JUCE_ARM && ! JUCE_MSVC
    __asm__ __volatile__ ("yield");
   #endif
}

/** Sleeping and waking without a lock the audio thread would have to take. */
struct Bell
{
   #if JUCE_MAC
    Bell() : s (dispatch_semaphore_create (0)) {} ~Bell() { dispatch_release (s); }
    void ring() noexcept { dispatch_semaphore_signal (s); } void wait() noexcept { dispatch_semaphore_wait (s, DISPATCH_TIME_FOREVER); } dispatch_semaphore_t s;
   #elif JUCE_LINUX
    Bell() { sem_init (&s, 0, 0); } ~Bell() { sem_destroy (&s); }
    void ring() noexcept { sem_post (&s); } void wait() noexcept { while (sem_wait (&s) != 0) {} } sem_t s;
   #else
    void ring() noexcept { s.signal(); } void wait() noexcept { s.wait(); } juce::WaitableEvent s;
   #endif
};

struct StageThreads::Worker : public juce::Thread
{
    Worker (StageThreads& o, int s) : Thread (s == pedals ? "Solder pedals" : "Solder rack"), owner (o), stage (s) {}
    ~Worker() override { finish(); }
    void finish() { if (! isThreadRunning()) return; signalThreadShouldExit(); bell.ring(); stopThread (5000); }

    void run() override
    {
        const juce::ScopedNoDenormals nd; juce::WorkgroupToken token; int joined = 0;
        const auto patience = juce::Time::secondsToHighResolutionTicks (20e-6);         // the next piece is often that close, and waking up takes about as long
        while (! threadShouldExit())
        {
            if (const int v = owner.groupVersion.load(); v != joined) if (const juce::SpinLock::ScopedTryLockType l (owner.groupLock); l.isLocked()) { token.reset(); if (owner.group) owner.group.join (token); joined = v; }
            if (owner.tryStage (stage, stage)) continue;
            bool found = false; for (const auto until = juce::Time::getHighResolutionTicks() + patience; ! found && juce::Time::getHighResolutionTicks() < until;) { found = owner.waiting (stage); relax(); }
            if (found) continue;
            asleep = true;
            // Something may have come in just before that. If so, and nobody has rung for it, go on; otherwise the bell has rung or will
            if ((owner.waiting (stage) || threadShouldExit()) && asleep.exchange (false)) continue;
            bell.wait();
        }
    }
    StageThreads& owner; const int stage; Bell bell; std::atomic<bool> asleep { false };
};

StageThreads::StageThreads() = default;
StageThreads::~StageThreads() { stop(); }
void StageThreads::stop() { for (auto& w : workers) if (w) w->finish(); for (auto& w : workers) w = nullptr; period = 0; }       // both first: they ring for each other

void StageThreads::prepare (double rate, int block)
{
    if (rate <= 0 || block <= 0 || juce::SystemStats::getNumCpus() < 3) { stop(); return; }
    const double ms = 1000.0 * block / rate; if (ready() && ms == period) return; stop(); period = ms;
    for (int s : { (int) pedals, (int) rack })
    {
        auto w = std::make_unique<Worker> (*this, s); const auto how = juce::Thread::RealtimeOptions().withPriority (8).withPeriodMs (ms).withMaximumProcessingTimeMs (ms);
        if (w->startRealtimeThread (how) || w->startThread (juce::Thread::Priority::highest)) workers[s] = std::move (w);       // Linux only allows real-time threads to users with the right to them
    }
    if (! ready()) stop();
}

void StageThreads::setWorkgroup (const juce::AudioWorkgroup& g) { const juce::SpinLock::ScopedLockType l (groupLock); if (g == group) return; group = g; ++groupVersion; }

void StageThreads::wake (int s) noexcept { if (auto* w = workers[s].get(); w != nullptr && (s != pedals || usePedals.load()) && w->asleep.exchange (false)) w->bell.ring(); }

bool StageThreads::tryStage (int s, int thread) noexcept
{
    if (busy[s].load (std::memory_order_relaxed) || busy[s].exchange (true)) return false;
    const auto k = done[s].load(); const bool any = k < (s == 0 ? issued : done[s - 1]).load();
    if (any) { call (context, s, (int) (k - first)); (s == thread ? own : helped)[s].fetch_add (1, std::memory_order_relaxed); }
    if (any) done[s].store (k + 1);
    busy[s].store (false); if (any && s + 1 < numStages) wake (s + 1);
    if (waiting (s)) wake (s);
    return any;
}

void StageThreads::play (int pieces, bool wakePedals, Call c, void* w) noexcept
{
    call = c; context = w; first = issued.load(); usePedals = wakePedals; const auto end = first + pieces; issued.store (end); wake (pedals);
    for (int idle = 0; done[rack].load() < end;)
    {
        // The amp first, as it takes longest. Without something to play for it, the pedals are behind. The rack only gets help when the amp is done
        if (tryStage (amp, amp) || (done[pedals].load() < end && tryStage (pedals, amp)) || (done[amp].load() == end && tryStage (rack, amp))) { idle = 0; continue; }
        if (++idle < 4000) relax(); else std::this_thread::yield();
    }
}
