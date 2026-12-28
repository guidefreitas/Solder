#include "Quality.h"
#if JUCE_MAC || JUCE_LINUX
 #include <time.h>
#endif

juce::File& QualityMode::file()
{
    static juce::File f = [] { juce::PropertiesFile::Options o; o.applicationName = "Performance"; o.filenameSuffix = ".settings"; o.osxLibrarySubFolder = "Application Support"; o.folderName = "Solder"; return o.getDefaultFile(); }();
    return f;
}
static juce::PropertiesFile::Options plain() { juce::PropertiesFile::Options o; o.millisecondsBeforeSaving = -1; return o; }
void QualityMode::read() { seen = file().getLastModificationTime(); looked = juce::Time::getMillisecondCounter(); if (file().existsAsFile()) mode = juce::jlimit (0, numModes - 1, juce::PropertiesFile (file(), plain()).getIntValue ("quality", automatic)); }
void QualityMode::set (int m)
{
    mode = juce::jlimit (0, numModes - 1, m); file().getParentDirectory().createDirectory();
    { juce::PropertiesFile p (file(), plain()); p.setValue ("quality", mode.load()); p.save(); } seen = file().getLastModificationTime();
}
void QualityMode::refresh() { if (juce::Time::getMillisecondCounter() - looked < 2000) return; looked = juce::Time::getMillisecondCounter(); if (file().getLastModificationTime() != seen) read(); }

double LoadMeter::threadSeconds() noexcept
{
   #if JUCE_MAC || JUCE_LINUX
    timespec t; if (clock_gettime (CLOCK_THREAD_CPUTIME_ID, &t) == 0) return (double) t.tv_sec + 1e-9 * (double) t.tv_nsec;
   #endif
    return -1;
}

void LoadMeter::end (int samples, double rate, bool switching) noexcept
{
    const double w = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - wall), now = threadSeconds();
    wallSoFar += w; cpuSoFar += now < 0 || cpu < 0 ? w : now - cpu; samplesSoFar += samples; switchingSoFar = switchingSoFar || switching;
    if (samplesSoFar < 64 || rate <= 0) return;          // hosts may send a block in tiny pieces: a deadline of a few microseconds means nothing
    const double time = samplesSoFar / rate; add (wallSoFar / time, cpuSoFar / time, switchingSoFar); samplesSoFar = 0; wallSoFar = cpuSoFar = 0; switchingSoFar = false;
}

void LoadMeter::add (double wallLoad, double cpuLoad, bool switching) noexcept
{
    const bool others = wallLoad > limit && cpuLoad < 0.6 * wallLoad;       // most of the time went to waiting for the processor
    if (wallLoad > 1) { late.fetch_add (1, std::memory_order_relaxed); if (others) interrupted.fetch_add (1, std::memory_order_relaxed); }
    if (switching) return;
    blocks.fetch_add (1, std::memory_order_relaxed); if ((float) wallLoad > slowest.load (std::memory_order_relaxed)) slowest.store ((float) wallLoad, std::memory_order_relaxed);
    if (wallLoad > limit && ! others) high.fetch_add (wallLoad > 1 ? 2 : 1, std::memory_order_relaxed);       // a lighter simulation wouldn't have helped the others
}

int AutoQuality::update (double dt, const LoadMeter::Reading& r, bool playing, bool busy, const std::vector<float>& costs)
{
    const int lowest = (int) costs.size(); level = juce::jmin (level, lowest); sinceUp += dt;
    if (busy) { settle = 0.3; pressure = 0; return level; }
    if (settle > 0) { settle -= dt; return level; }
    // One slow block can be anything. Three in about a second are the amp.
    pressure = pressure * std::exp (-dt) + r.high;
    if (pressure >= 2.5 && level < lowest)
    {
        if (sinceUp < 60) wait = juce::jmin (longestWait, wait * 2);        // the last step up was a mistake: be slower to try again
        ++level; pressure = quiet = 0; peak = 0; settle = 0.3; return level;
    }
    if (r.high > 0) { quiet = 0; peak = 0; return level; }
    if (level == 0 || ! playing || r.blocks == 0) return level;             // silence is lighter than playing, so it says nothing
    peak = juce::jmax (peak, r.slowest); quiet += dt;
    if (peak * costs[(size_t) level - 1] >= room) { if (quiet > 5) { quiet = 0; peak = 0; } return level; }
    if (quiet >= wait) { --level; quiet = 0; peak = 0; settle = 0.3; sinceUp = 0; }
    return level;
}

juce::String DropoutCause::text() const
{
    if (interrupted) return "The sound dropped out because other programs kept the processor busy. Close some of them, or choose a bigger buffer.";
    if (lowPower) return "The sound dropped out. Your Mac is in Low Power Mode, which slows Solder down: switch it off in System Settings > Battery.";
    if (mode != QualityMode::automatic && mode != QualityMode::eco && reducible) return "The sound dropped out. Set the quality to Auto, so Solder can use a lighter simulation when it has to.";
    if (mode == QualityMode::automatic && reducible) return "The sound dropped out. If it goes on, Solder changes to a lighter simulation.";
    if (buffer > 0 && buffer < 512) return "The sound dropped out. Try a 512-sample buffer" + juce::String (ownBuffer ? " in Audio settings." : " in your music software.");
    if (rate > 50000) return "The sound dropped out. Try a sample rate of 48 kHz" + juce::String (ownBuffer ? " in Audio settings." : " in your music software.");
    return "The sound dropped out. This is the lightest simulation: switch off a pedal or choose a smaller amp.";
}

#if ! JUCE_MAC
bool inLowPowerMode() { return false; }
#endif
