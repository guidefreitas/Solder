// Plays the signal chain on three processor cores: the pedals, the amp, and everything after the amp with the effects rack.
//
// A block is cut into short pieces. While the amp plays a piece, the pedals are already playing the next one, and the rack the one before. All of them are
// done before the block goes back, so nothing is delayed and it sounds the same as on one core.
//
// The pedals and the rack have a thread each; the amp plays on the audio thread. The audio thread never waits for a thread that hasn't woken up: a piece
// that nobody has started is played by whoever gets there first. At worst a block then takes as long as on one core.
#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <memory>

class StageThreads
{
public:
    enum Stage { pedals, amp, rack, numStages };
    static constexpr int mostPieces = 8;

    StageThreads(); ~StageThreads();
    /** Starts the two threads, if this computer has enough cores. Not while play() runs. */
    void prepare (double rate, int block);
    void stop();
    /** The group the audio device's own thread is in (macOS), so that the system runs all of them in time for the same deadline. Any thread. */
    void setWorkgroup (const juce::AudioWorkgroup&);
    bool ready() const noexcept { return workers[pedals] != nullptr && workers[rack] != nullptr; }

    /** Audio thread: calls work (stage, piece) for every stage and piece, each stage's pieces in order and never two at once, and returns when all are done. */
    template <class Work> void play (int pieces, bool wakePedals, Work& work) noexcept { play (pieces, wakePedals, [] (void* w, int stage, int piece) { (*static_cast<Work*> (w)) (stage, piece); }, &work); }

    /** Pieces played so far: on the stage's own thread, and on any other. */
    struct Count { juce::int64 own = 0, helped = 0; }; Count count (int stage) const noexcept { return { own[stage].load(), helped[stage].load() }; }

private:
    using Call = void (*) (void*, int, int); struct Worker;
    void play (int pieces, bool wakePedals, Call, void*) noexcept;
    bool tryStage (int stage, int thread) noexcept;
    bool waiting (int stage) const noexcept { return ! busy[stage].load() && done[stage].load() < (stage == 0 ? issued : done[stage - 1]).load(); }
    void wake (int stage) noexcept;

    // Pieces are counted from the beginning of time, so nothing has to be reset between blocks while a thread may still be looking
    alignas (64) std::atomic<juce::int64> issued { 0 };
    alignas (64) std::atomic<juce::int64> done[numStages] {}; alignas (64) std::atomic<bool> busy[numStages] {};
    Call call = nullptr; void* context = nullptr; juce::int64 first = 0; std::atomic<bool> usePedals { false };       // of this block: written before issued, read after it
    std::atomic<juce::int64> own[numStages] {}, helped[numStages] {};
    std::unique_ptr<Worker> workers[numStages]; double period = 0;
    juce::SpinLock groupLock; juce::AudioWorkgroup group; std::atomic<int> groupVersion { 0 };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StageThreads)
};
