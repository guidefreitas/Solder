// A small VST3 effect for the tests of the rack: turns the sound down, and is late by as much as it says.
#include <juce_audio_processors/juce_audio_processors.h>

class TestEffect : public juce::AudioProcessor
{
public:
    TestEffect() : AudioProcessor (BusesProperties().withInput ("In", juce::AudioChannelSet::stereo()).withOutput ("Out", juce::AudioChannelSet::stereo()).withInput ("Side", juce::AudioChannelSet::stereo(), false))
    {
        addParameter (gain = new juce::AudioParameterFloat ({ "gain", 1 }, "Gain", 0.0f, 1.0f, 0.5f)); addParameter (late = new juce::AudioParameterInt ({ "late", 1 }, "Late", 0, 4000, 0));
        addParameter (beat = new juce::AudioParameterBool ({ "beat", 1 }, "Beat", false));       // silent in every other beat of the song
    }
    void prepareToPlay (double, int) override { for (auto& q : line) q.assign (8192, 0.0f); pos = 0; setLatencySamples (*late); }
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override { return l.getMainInputChannelSet() == juce::AudioChannelSet::stereo() && l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&) override
    {
        if (late->get() != getLatencySamples()) setLatencySamples (*late); double ppq = 0, bpm = 120; if (auto* h = getPlayHead()) if (auto p = h->getPosition()) { ppq = p->getPpqPosition().orFallback (0); bpm = p->getBpm().orFallback (120); }
        for (int i = 0; i < b.getNumSamples(); ++i) { const bool quiet = *beat && ((int) std::floor (ppq + i * bpm / 60 / getSampleRate()) & 1) != 0; for (int c = 0; c < 2; ++c) { line[(size_t) c][(size_t) pos] = b.getSample (c, i); b.setSample (c, i, quiet ? 0.0f : *gain * line[(size_t) c][(size_t) ((pos - late->get()) & 8191)]); } pos = (pos + 1) & 8191; }
    }
    juce::AudioProcessorEditor* createEditor() override { return new juce::GenericAudioProcessorEditor (*this); } bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Solder Test Effect"; } bool acceptsMidi() const override { return false; } bool producesMidi() const override { return false; } double getTailLengthSeconds() const override { return 0; }
    int getNumPrograms() override { return 1; } int getCurrentProgram() override { return 0; } void setCurrentProgram (int) override {} const juce::String getProgramName (int) override { return {}; } void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock& m) override { juce::MemoryOutputStream o (m, false); o.writeFloat (*gain); o.writeInt (*late); }
    void setStateInformation (const void* d, int n) override { juce::MemoryInputStream i (d, (size_t) n, false); *gain = i.readFloat(); *late = i.readInt(); }
private:
    juce::AudioParameterFloat* gain; juce::AudioParameterInt* late; juce::AudioParameterBool* beat; std::array<std::vector<float>, 2> line; int pos = 0;
};
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TestEffect(); }
