// Cabinet section: impulse-response convolution, tone trims, three synthesised starter cabs, user IR files.
#pragma once
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_formats/juce_audio_formats.h>

class Cabinet
{
public:
    struct BuiltIn { const char* name; };
    static const std::vector<juce::String>& builtInNames();
    /** Minimum-phase IR computed from a hand-drawn magnitude curve. Synthesised, not a measurement. */
    static juce::AudioBuffer<float> makeBuiltIn (int index, double sampleRate);

    void prepare (const juce::dsp::ProcessSpec&);
    void reset() { conv.reset(); for (auto& f : lo) f.reset(); for (auto& f : hi) f.reset(); }
    void process (juce::AudioBuffer<float>& stereo, int n, float lowCutHz, float highCutHz) noexcept;

    // Message thread
    void useBuiltIn (int index);
    juce::Result loadFile (const juce::File&);
    juce::Result loadMemory (const juce::MemoryBlock& fileBytes, const juce::String& name);
    juce::String name() const { return title; }
    int builtInIndex() const { return builtIn; }                     // -1 when a file is loaded
    const juce::MemoryBlock& fileData() const { return bytes; }
    const juce::AudioBuffer<float>& ir() const { return shownIR; }
    double irRate() const { return shownRate; }

private:
    void apply (juce::AudioBuffer<float> ir, double rate);
    static void normalise (juce::AudioBuffer<float>&, double rate);
    juce::dsp::Convolution conv { juce::dsp::Convolution::Latency { 0 } };
    juce::dsp::IIR::Filter<float> lo[2], hi[2];
    float lastLo = 0, lastHi = 0;
    double rate = 48000;
    juce::String title; int builtIn = 0;
    juce::MemoryBlock bytes;
    juce::AudioBuffer<float> shownIR; double shownRate = 48000;
};
