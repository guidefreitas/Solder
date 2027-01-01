// solder-live: plays guitar-like chords through the whole plugin at the pace of a real audio device, without one, and prints how close
// each second came to its deadline and what Auto did about it.
//   SOLDER_RACK="compressor delay reverb" switches those in, SOLDER_ONE_CORE=1 keeps everything on the audio thread, to compare
//   solder_live [amp name] [rate] [block] [seconds] [mode: 0 Auto, 1 Eco, 2 Normal, 3 Best] [peak volts] [pedal name ...]
#include "../plugin/PluginProcessor.h"
#include <iostream>
#include <thread>
#if JUCE_MAC
 #include <AudioToolbox/AudioToolbox.h>
 #include <AudioToolbox/AudioWorkInterval.h>
 #include <libproc.h>
 #include <mach/mach_time.h>
 #include <os/workgroup.h>
 #include <unistd.h>
namespace juce { extern void initialiseNSApplication(); }
#endif

// macOS sets the processor's clock by how close a thread comes to the deadlines it announces. An audio device announces them for its
// thread; without that a light load only gets a slow clock, and the times mean little. SOLDER_PLAIN=1 leaves it out, to compare.
struct Deadlines
{
   #if JUCE_MAC
    Deadlines() { if (getenv ("SOLDER_PLAIN") == nullptr) group = AudioWorkIntervalCreate ("live", OS_CLOCK_MACH_ABSOLUTE_TIME, nullptr); joined = group != nullptr && os_workgroup_join (group, &token) == 0; mach_timebase_info (&base); }
    ~Deadlines() { if (joined) os_workgroup_leave (group, &token); }
    void start (double period) { if (joined) { const auto now = mach_absolute_time(); os_workgroup_interval_start (group, now, now + (uint64_t) (period * 1e9 * base.denom / base.numer), nullptr); } }
    void finish() { if (joined) os_workgroup_interval_finish (group, nullptr); }
    /** Cycles and instructions of the whole process so far. */
    static std::pair<double, double> work() { rusage_info_v4 r {}; proc_pid_rusage (getpid(), RUSAGE_INFO_V4, (rusage_info_t*) &r); return { (double) r.ri_cycles, (double) r.ri_instructions }; }
    os_workgroup_interval_t group = nullptr; os_workgroup_join_token_s token {}; mach_timebase_info_data_t base {}; bool joined = false;
   #else
    void start (double) {} void finish() {} static std::pair<double, double> work() { return {}; } bool joined = false;
   #endif
};

int main (int argc, char** argv)
{
   #if JUCE_MAC
    juce::initialiseNSApplication();
   #endif
    const auto settings = juce::File::createTempFile (".settings"); QualityMode::file() = settings;
    juce::ScopedJuceInitialiser_GUI gui; auto arg = [&] (int i, const char* def) { return juce::String (argc > i ? argv[i] : def); };
    const auto name = arg (1, "Mark IIC"); const double rate = arg (2, "96000").getDoubleValue(); const int block = arg (3, "512").getIntValue(), seconds = arg (4, "12").getIntValue(), mode = arg (5, "0").getIntValue(); const float peak = arg (6, "1.4").getFloatValue() / SolderProcessor::inputVolts;
    auto p = std::make_unique<SolderProcessor>(); p->setQualityMode (mode); bool found = false;
    for (auto& f : SolderProcessor::factoryAmps()) if (! found && f.name.containsIgnoreCase (name)) { p->amp().setSchematic (f.amp, CircuitSlot::newAmp); found = true; } if (! found) { std::cout << "no amp called " << name << std::endl; return 1; }
    for (int i = 7; i < argc && i < 7 + SolderProcessor::numPedals; ++i) for (auto& f : SolderProcessor::factoryPedals()) if (f.name.containsIgnoreCase (argv[i])) { p->pedal (i - 7).setSchematic (f.amp, CircuitSlot::newAmp); break; }
    if (getenv ("SOLDER_ONE_CORE") != nullptr) p->sharing = SolderProcessor::whole; if (const auto rack = juce::StringArray::fromTokens (juce::String (getenv ("SOLDER_RACK")), true); ! rack.isEmpty()) for (auto& id : rack) p->set (id, 1);
    p->setRateAndBufferSizeDetails (rate, block); p->prepareToPlay (rate, block); std::cout << p->amp().title() << ", " << rate << " Hz, " << block << " samples, " << QualityMode::names()[mode] << std::endl;
    struct Audio : public juce::Thread
    {
        Audio (SolderProcessor& s, double r, int b, int sec, float pk) : Thread ("live"), p (s), rate (r), block (b), seconds (sec), peak (pk) {}
        void run() override
        {
            juce::AudioBuffer<float> b (2, block); juce::MidiBuffer m; juce::int64 n = 0; const double period = block / rate; auto due = juce::Time::getMillisecondCounterHiRes() * 0.001 + period; const double notes[] = { 82.4, 123.5, 164.8, 207.7, 246.9, 329.6 };
            Deadlines deadlines; if (deadlines.joined) std::cout << "with an audio device's deadlines" << std::endl;
            for (int s = 0; s < seconds; ++s)
            {
                const auto before = Deadlines::work(); double worst = 0, sum = 0; int late = 0, count = 0;
                for (; n < (juce::int64) ((s + 1) * rate); n += block)
                {
                    b.clear(); for (int i = 0; i < block; ++i) { const double t = (double) (n + i) / rate, since = std::fmod (t, 0.5); double x = 0; for (double f : notes) for (int h = 1; h < 6; ++h) x += std::sin (juce::MathConstants<double>::twoPi * f * h * since) / h; b.setSample (0, i, peak * 0.22f * (float) (x * std::exp (-since * 4) * juce::jmin (1.0, since * 800))); }
                    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001; if (now < due - period) std::this_thread::sleep_for (std::chrono::duration<double> (due - period - now)); else if (now > due + 0.1) due = now + period;
                    deadlines.start (period); const auto t0 = juce::Time::getHighResolutionTicks(); p.processBlock (b, m); const double load = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0) / period; worst = juce::jmax (worst, load); sum += load; late += load > 1; ++count; deadlines.finish(); due += period;
                }
                const auto* q = p.amp().engine.live(); std::cout << juce::String (s + 1).paddedLeft (' ', 3) << " s: average " << juce::roundToInt (100 * sum / count) << "%, slowest " << juce::roundToInt (100 * worst) << "%, late " << late << " of " << count << ", amp at " << q->internalRate() / 1000 << " kHz" << (q->isSplit() ? ", split" : "");
                const auto after = Deadlines::work(); if (after.first > 0) std::cout << ", " << juce::String ((after.first - before.first) * 1e-9 / (sum * period), 2) << " GHz, " << juce::String ((after.second - before.second) * 1e-9, 2) << " G instructions"; std::cout << std::endl;
            }
            juce::MessageManager::getInstance()->stopDispatchLoop();
        }
        SolderProcessor& p; double rate; int block, seconds; float peak;
    } audio (*p, rate, block, seconds, peak);
    if (! audio.startRealtimeThread (juce::Thread::RealtimeOptions().withPeriodMs (1000.0 * block / rate))) audio.startThread (juce::Thread::Priority::highest);
    juce::MessageManager::getInstance()->runDispatchLoop(); audio.stopThread (2000); for (int i : { (int) StageThreads::pedals, (int) StageThreads::rack }) { const auto c = p->threads.count (i); if (c.own + c.helped > 0) std::cout << (i == StageThreads::pedals ? "pedals: " : "rack: ") << 100 * c.own / (c.own + c.helped) << "% of the pieces on their own thread" << std::endl; } if (p->dropouts().count > 0) std::cout << p->dropouts().count << " dropouts. " << p->dropouts().reason << std::endl; p = nullptr; settings.deleteFile(); return 0;
}
