// Solder standalone: hosts the same processor and editor as the plugin, adds audio device selection,
// live input, an audio file player and a signal generator as the amp's input, and rendering to WAV.
#include <juce_audio_utils/juce_audio_utils.h>
#include "../plugin/PluginProcessor.h"
#include "../plugin/PluginEditor.h"
#include "../plugin/OutputGuard.h"
#include "SignalGenerator.h"
#include "NamTrainer.h"

enum class Source { guitar, file, generator };

class AudioHost : public juce::AudioIODeviceCallback
{
public:
    AudioHost() { formats.registerBasicFormats(); readAhead.startThread(); processor.enableAllBuses(); processor.deviceDropouts = [this] { auto* d = devices.getCurrentAudioDevice(); return d != nullptr ? d->getXRunCount() : -1; }; }
    ~AudioHost() override { devices.removeAudioCallback (this); transport.setSource (nullptr); readAhead.stopThread (2000); }

    void start (const juce::XmlElement* saved) { startError = devices.initialise (16, 2, saved, true); devices.addAudioCallback (this); }

    void audioDeviceAboutToStart (juce::AudioIODevice* d) override
    {
        rate = d->getCurrentSampleRate(); block = juce::jmax (16, d->getCurrentBufferSizeSamples());
        buffer.setSize (2, block); guard.prepare (rate); transport.prepareToPlay (block, rate); generator.prepare (rate);
        processor.audioWorkgroupContextChanged (d->getWorkgroup()); processor.setRateAndBufferSizeDetails (rate, block); processor.prepareToPlay (rate, block);
    }
    void audioDeviceStopped() override { processor.audioWorkgroupContextChanged ({}); transport.releaseResources(); }
    void audioDeviceIOCallbackWithContext (const float* const* in, int nIn, float* const* out, int nOut, int total, const juce::AudioIODeviceCallbackContext&) override
    {
        for (int pos = 0; pos < total;)
        {
            const int n = juce::jmin (total - pos, buffer.getNumSamples());
            juce::AudioBuffer<float> b (buffer.getArrayOfWritePointers(), 2, n); b.clear();
            const auto src = source.load();
            if (src == Source::file)
            {
                transport.getNextAudioBlock ({ &b, 0, n });
                b.addFrom (0, 0, b, 1, 0, n); b.applyGain (0, 0, n, 0.5f);
            }
            else if (src == Source::generator) generator.process (b.getWritePointer (0), n);
            else if (! inputMuted.load())
            {
                // channel numbers count only the enabled inputs
                int k = 0; const int want = inputChannel.load();
                const float* guitar = nullptr; for (int c = 0; c < nIn && k <= want; ++c) if (in[c] != nullptr) { guitar = in[c]; ++k; }       // the last one if this device has fewer than the one it was set on
                if (guitar != nullptr) b.copyFrom (0, 0, guitar + pos, n);
            }
            b.clear (1, 0, n);
            juce::MidiBuffer midi; const juce::ScopedLock sl (processor.getCallbackLock());
            if (processor.isSuspended()) b.clear(); else processor.processBlock (b, midi);
            guard.process (b.getWritePointer (0), b.getWritePointer (1), n);
            for (int c = 0; c < nOut; ++c) if (out[c] != nullptr) { if (c < 2) juce::FloatVectorOperations::copy (out[c] + pos, b.getReadPointer (c), n); else juce::FloatVectorOperations::clear (out[c] + pos, n); }
            pos += n;
        }
    }

    juce::Result openFile (std::unique_ptr<juce::AudioFormatReader> r, const juce::String& name, const juce::File& f)
    {
        if (r == nullptr) return juce::Result::fail (name + " isn't an audio file this app can read.");
        auto src = std::make_unique<juce::AudioFormatReaderSource> (r.get(), true); const double fr = r->sampleRate; r.release(); src->setLooping (loop);
        transport.stop(); transport.setSource (nullptr); reader = std::move (src); transport.setSource (reader.get(), 65536, &readAhead, fr, 2); fileName = name; file = f;
        return juce::Result::ok();
    }
    void setLoop (bool l) { loop = l; if (reader) reader->setLooping (l); }

    juce::AudioDeviceManager devices; juce::AudioFormatManager formats; juce::AudioTransportSource transport;
    SignalGenerator generator; std::atomic<Source> source { Source::guitar }; std::atomic<bool> inputMuted { false }; std::atomic<int> inputChannel { 0 };
    SolderProcessor processor; juce::String fileName, startError; juce::File file; bool loop = true;
private:
    juce::TimeSliceThread readAhead { "File read-ahead" }; std::unique_ptr<juce::AudioFormatReaderSource> reader; juce::AudioBuffer<float> buffer; double rate = 48000; int block = 512; OutputGuard guard;
};

/** Plays the loaded file through a separate copy of the amp, faster than real time, into a 24-bit WAV. */
class RenderJob : public juce::ThreadWithProgressWindow
{
public:
    RenderJob (AudioHost& h, juce::File out, juce::Component* parent) : ThreadWithProgressWindow ("Rendering " + out.getFileName(), true, true, 5000, "Cancel", parent), dest (out)
    {
        // Set up here, on the message thread: the copy's own timer runs there too, and would read circuits that are still coming in
        juce::MemoryBlock state; h.processor.getStateInformation (state); copy = std::make_unique<SolderProcessor>(); copy->setStateInformation (state.getData(), (int) state.getSize()); if (copy->nam.loaded()) copy->nam.setMatch (h.processor.nam.matched()); copy->setNonRealtime (true); name = h.fileName;
        reader.reset (h.file == juce::File() ? h.formats.createReaderFor (std::make_unique<juce::MemoryInputStream> (BinaryData::demo_riff_flac, (size_t) BinaryData::demo_riff_flacSize, false)) : h.formats.createReaderFor (h.file));
    }
    void run() override
    {
        if (reader == nullptr) { error = "Couldn't read " + name + "."; return; }
        auto& p = *copy; constexpr int B = 512; const double sr = reader->sampleRate; p.setRateAndBufferSizeDetails (sr, B); p.prepareToPlay (sr, B); OutputGuard guard; guard.prepare (sr);
        juce::TemporaryFile tmp (dest); juce::WavAudioFormat wav; std::unique_ptr<juce::OutputStream> os = tmp.getFile().createOutputStream(); if (os == nullptr) { error = "Couldn't write to " + dest.getFullPathName() + "."; return; }
        auto w = wav.createWriterFor (os, juce::AudioFormatWriterOptions().withSampleRate (sr).withNumChannels (2).withBitsPerSample (24)); if (w == nullptr) { error = "Couldn't create the WAV file."; return; }
        const auto total = reader->lengthInSamples + (juce::int64) (sr * (2 + p.effectsTail())); juce::AudioBuffer<float> b (2, B); juce::MidiBuffer m;       // with room for the last repeats and the reverb
        for (juce::int64 pos = 0; pos < total; pos += B)
        {
            if (threadShouldExit()) return;
            b.clear(); if (pos < reader->lengthInSamples) reader->read (&b, 0, B, pos, true, true); if (reader->numChannels > 1) { b.addFrom (0, 0, b, 1, 0, B); b.applyGain (0, 0, B, 0.5f); } b.clear (1, 0, B);
            p.processBlock (b, m); guard.process (b.getWritePointer (0), b.getWritePointer (1), B); w->writeFromAudioSampleBuffer (b, 0, B); if ((pos / B) % 32 == 0) setProgress ((double) pos / (double) total);
        }
        w.reset(); if (! tmp.overwriteTargetFileWithTemporary()) error = "Couldn't write to " + dest.getFullPathName() + "."; else done = true;
    }
    void threadComplete (bool) override { if (error.isNotEmpty()) juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle ("Render failed").withMessage (error).withButton ("OK", 0), nullptr); else if (done) dest.revealToUser(); delete this; }
    juce::File dest; std::unique_ptr<SolderProcessor> copy; std::unique_ptr<juce::AudioFormatReader> reader; juce::String name, error; bool done = false;
};

class TransportBar : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer, private juce::ChangeListener
{
public:
    explicit TransportBar (AudioHost& h) : host (h)
    {
        setLookAndFeel (&look);
        for (auto* c : std::initializer_list<juce::Component*> { &live, &fileB, &genB, &channel, &mute, &open, &play, &loop, &pos, &time, &render, &nam, &settings, &wave, &freq, &amp, &freqL, &ampL, &genOn }) addAndMakeVisible (c);
        live.onClick = [this] { setSource (Source::guitar); }; fileB.onClick = [this] { setSource (Source::file); }; genB.onClick = [this] { setSource (Source::generator); }; time.setFont (theme::mono (13)); time.setColour (juce::Label::textColourId, theme::chalkDim); time.setJustificationType (juce::Justification::centredRight);
        channel.setTitle ("Input channel"); channel.setTooltip ("Which input of your interface the guitar is plugged into"); channel.onChange = [this] { host.inputChannel = juce::jmax (0, channel.getSelectedId() - 1); };
        mute.setToggleState (! host.inputMuted, juce::dontSendNotification); mute.onClick = [this] { host.inputMuted = ! mute.getToggleState(); repaint(); };
        open.onClick = [this] { juce::PopupMenu m; m.addItem (1, "Choose audio file..."); m.addItem (2, "Demo guitar riff"); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (open), [this] (int r) { if (r == 1) choose(); else if (r == 2) loadDemo(); }); };
        play.onClick = [this] { if (host.transport.isPlaying()) host.transport.stop(); else { if (host.transport.getTotalLength() == 0) { choose(); return; } if (host.transport.hasStreamFinished() || host.transport.getCurrentPosition() >= host.transport.getLengthInSeconds() - 0.05) host.transport.setPosition (0); host.transport.start(); } update(); };
        loop.setToggleState (true, juce::dontSendNotification); loop.onClick = [this] { host.setLoop (loop.getToggleState()); };
        pos.setSliderStyle (juce::Slider::LinearHorizontal); pos.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0); pos.setRange (0, 1); pos.setTitle ("Position"); pos.onValueChange = [this] { if (pos.isMouseButtonDown() || pos.hasKeyboardFocus (false)) host.transport.setPosition (pos.getValue() * host.transport.getLengthInSeconds()); };
        render.setTooltip ("Play this file through the amp and cabinet into a new WAV file"); render.onClick = [this] { doRender(); }; settings.onClick = [this] { showSettings(); }; nam.setTooltip ("Train a Neural Amp Modeler (A2) file from this amp"); nam.onClick = [this] { showNam(); };
        for (int i = 0; i < SignalGenerator::numWaves; ++i) wave.addItem (SignalGenerator::waveName (i), i + 1);
        wave.setTitle ("Waveform"); wave.setTooltip ("Sigmoid is a square wave with S-curve edges"); wave.setSelectedId (host.generator.wave.load() + 1, juce::dontSendNotification); wave.onChange = [this] { host.generator.wave = wave.getSelectedId() - 1; freq.setEnabled (wave.getSelectedId() - 1 != SignalGenerator::noise); };
        for (auto* s : { &freq, &amp }) { s->setSliderStyle (juce::Slider::LinearHorizontal); s->setTextBoxStyle (juce::Slider::TextBoxRight, false, 84, 26); }
        freq.setTitle ("Frequency"); freq.setRange (20, 20000); freq.setSkewFactorFromMidPoint (632); freq.setDoubleClickReturnValue (true, 220);
        freq.textFromValueFunction = [] (double v) { return v < 1000 ? juce::String (v, v < 100 ? 1 : 0) + " Hz" : juce::String (v / 1000, 2) + " kHz"; };
        freq.valueFromTextFunction = [] (const juce::String& t) { return t.getDoubleValue() * (t.containsIgnoreCase ("k") ? 1000 : 1); };
        freq.onValueChange = [this] { host.generator.frequency = (float) freq.getValue(); }; freq.setValue (host.generator.frequency.load(), juce::dontSendNotification); freq.updateText();
        amp.setTitle ("Amplitude"); amp.setRange (0.001, SolderProcessor::inputVolts); amp.setSkewFactorFromMidPoint (0.045); amp.setDoubleClickReturnValue (true, 0.1); amp.setTooltip ("Peak voltage at the amp's input jack, with the Input knob at 0 dB. A guitar gives roughly 50 mV to 1 V.");
        amp.textFromValueFunction = [] (double v) { return v < 1 ? juce::String (v * 1000, v < 0.01 ? 1 : 0) + " mV" : juce::String (v, 2) + " V"; };
        amp.valueFromTextFunction = [] (const juce::String& t) { const double v = t.getDoubleValue(); return t.containsIgnoreCase ("m") || ! t.containsIgnoreCase ("v") ? v / 1000 : v; };
        amp.onValueChange = [this] { host.generator.peak = (float) (amp.getValue() / SolderProcessor::inputVolts); }; amp.setValue (host.generator.peak.load() * SolderProcessor::inputVolts, juce::dontSendNotification); amp.updateText();
        for (auto* l : { &freqL, &ampL }) { l->setFont (theme::font (15)); l->setColour (juce::Label::textColourId, theme::chalkDim); l->setJustificationType (juce::Justification::centredRight); }
        genOn.setTooltip ("Start or stop the signal"); genOn.onClick = [this] { host.generator.running = ! host.generator.running; genOn.setButtonText (host.generator.running ? "Stop" : "Start"); };
        host.devices.addChangeListener (this); loadDemo(); refreshDevice(); setSource (Source::guitar); startTimerHz (15);
    }
    ~TransportBar() override { delete namWindow.getComponent(); host.devices.removeChangeListener (this); setLookAndFeel (nullptr); }
    void showSettings()
    {
        auto* s = new juce::AudioDeviceSelectorComponent (host.devices, 0, 16, 0, 2, false, false, false, false); s->setLookAndFeel (&look); s->setSize (520, 420);
        juce::DialogWindow::LaunchOptions o; o.content.setOwned (s); o.dialogTitle = "Audio settings"; o.dialogBackgroundColour = theme::enamel; o.escapeKeyTriggersCloseButton = true; o.useNativeTitleBar = true; o.resizable = false; o.componentToCentreAround = this; o.launchAsync();
    }
    std::function<void (juce::File)> onListenToNam;
    void showNam()
    {
        if (namWindow != nullptr) { namWindow->toFront (true); return; }
        struct W : public juce::DocumentWindow
        {
            W (AudioHost& h, std::function<void (juce::File)> open) : DocumentWindow ("Train NAM", theme::enamel, DocumentWindow::closeButton) { setUsingNativeTitleBar (true); trainer = new NamTrainer (h.processor); trainer->onListen = open; setContentOwned (trainer, true); setResizable (false, false); }
            void closeButtonPressed() override
            {
                if (! trainer->isBusy()) { delete this; return; }
                juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle ("Stop training?").withMessage ("Closing this window stops the training, and nothing is saved.").withButton ("Stop training", 1).withButton ("Keep going", 0).withAssociatedComponent (this).withIconType (juce::MessageBoxIconType::NoIcon), [w = juce::Component::SafePointer<W> (this)] (int k) { if (k == 1 && w) delete w.getComponent(); });
            }
            NamTrainer* trainer;
        };
        auto* w = new W (host, onListenToNam); namWindow = w; w->centreAroundComponent (this, w->getWidth(), w->getHeight()); w->setTopLeftPosition (w->getX(), getScreenY() + 160); w->setVisible (true);
    }
    void loadDemo() { load (std::unique_ptr<juce::AudioFormatReader> (host.formats.createReaderFor (std::make_unique<juce::MemoryInputStream> (BinaryData::demo_riff_flac, (size_t) BinaryData::demo_riff_flacSize, false))), "Demo riff", {}); }
    void loadFile (const juce::File& f) { load (std::unique_ptr<juce::AudioFormatReader> (host.formats.createReaderFor (f)), f.getFileName(), f); setSource (Source::file); }
    void setSource (Source src)
    {
        host.source = src; if (src != Source::file) host.transport.stop();
        if (src != Source::generator) { host.generator.running = false; genOn.setButtonText ("Start"); }      // always comes back silent
        live.setToggleState (src == Source::guitar, juce::dontSendNotification); fileB.setToggleState (src == Source::file, juce::dontSendNotification); genB.setToggleState (src == Source::generator, juce::dontSendNotification);
        for (auto* c : std::initializer_list<juce::Component*> { &open, &play, &loop, &pos, &time, &render }) c->setVisible (src == Source::file);
        for (auto* c : std::initializer_list<juce::Component*> { &wave, &freq, &amp, &freqL, &ampL, &genOn }) c->setVisible (src == Source::generator);
        channel.setVisible (src == Source::guitar); mute.setVisible (src == Source::guitar); resized(); repaint();
    }
    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::enamelHi); g.setColour (theme::line); g.drawHorizontalLine (getHeight() - 1, 0, (float) getWidth()); g.setFont (theme::font (14)); 
        if (host.source == Source::guitar) { const bool bad = note.isNotEmpty(); g.setColour (bad ? theme::amber : theme::chalkDim); g.drawText (bad ? note : deviceText, noteArea, juce::Justification::centredLeft, true); }
        if (over) { g.setColour (theme::blue); g.drawRect (getLocalBounds(), 2); }
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (12, 8); live.setBounds (r.removeFromLeft (92)); r.removeFromLeft (2); fileB.setBounds (r.removeFromLeft (92)); r.removeFromLeft (2); genB.setBounds (r.removeFromLeft (92)); r.removeFromLeft (16); settings.setBounds (r.removeFromRight (108)); r.removeFromRight (6); nam.setBounds (r.removeFromRight (84)); r.removeFromRight (10);
        if (host.source == Source::file) { render.setBounds (r.removeFromRight (120)); r.removeFromRight (10); open.setBounds (r.removeFromLeft (190)); r.removeFromLeft (6); play.setBounds (r.removeFromLeft (64)); r.removeFromLeft (8); loop.setBounds (r.removeFromLeft (82)); time.setBounds (r.removeFromRight (104)); pos.setBounds (r); }
        else if (host.source == Source::generator) { genOn.setBounds (r.removeFromLeft (64)); r.removeFromLeft (8); wave.setBounds (r.removeFromLeft (124)); const int w = r.getWidth() / 2; auto a = r.removeFromLeft (w); freqL.setBounds (a.removeFromLeft (84)); freq.setBounds (a); ampL.setBounds (r.removeFromLeft (84)); amp.setBounds (r); }
        else { channel.setBounds (r.removeFromLeft (150)); r.removeFromLeft (12); mute.setBounds (r.removeFromLeft (100)); r.removeFromLeft (8); noteArea = r; }
    }
    bool isInterestedInFileDrag (const juce::StringArray& f) override { return f.size() == 1 && ! f[0].endsWithIgnoreCase (".solder") && ! f[0].endsWithIgnoreCase (".solderrig") && ! f[0].endsWithIgnoreCase (".nam"); }
    void fileDragEnter (const juce::StringArray&, int, int) override { over = true; repaint(); } void fileDragExit (const juce::StringArray&) override { over = false; repaint(); } void filesDropped (const juce::StringArray& f, int, int) override { over = false; loadFile (juce::File (f[0])); }
private:
    void load (std::unique_ptr<juce::AudioFormatReader> r, const juce::String& n, const juce::File& f) { const auto res = host.openFile (std::move (r), n, f); if (res.failed()) juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle ("Can't open that file").withMessage (res.getErrorMessage()).withButton ("OK", 0).withAssociatedComponent (this), nullptr); update(); }
    void choose() { chooser = std::make_unique<juce::FileChooser> ("Choose an audio file to play through the amp", juce::File(), host.formats.getWildcardForAllFormats()); chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (auto& c) { if (c.getResult().existsAsFile()) loadFile (c.getResult()); }); }
    void doRender() { chooser = std::make_unique<juce::FileChooser> ("Render to", juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile (juce::File (host.fileName).getFileNameWithoutExtension() + " - " + juce::File::createLegalFileName (host.processor.amp().title()) + ".wav"), "*.wav"); chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting, [this] (auto& c) { if (c.getResult() != juce::File()) (new RenderJob (host, withEnding (c.getResult(), "wav"), this))->launchThread(); }); }
    void changeListenerCallback (juce::ChangeBroadcaster*) override { refreshDevice(); }
    void refreshDevice()
    {
        auto* d = host.devices.getCurrentAudioDevice(); channel.clear (juce::dontSendNotification); note.clear();
        if (d == nullptr) { note = "No audio device is open. Choose one in Audio settings."; deviceText.clear(); }
        else
        {
            const auto names = d->getInputChannelNames(); const auto act = d->getActiveInputChannels(); int id = 1; for (int i = 0; i < names.size(); ++i) if (act[i]) channel.addItem (names[i], id++);
            if (id == 1) note = "This device has no inputs switched on. Turn one on in Audio settings."; channel.setSelectedId (juce::jlimit (1, juce::jmax (1, id - 1), host.inputChannel.load() + 1), juce::dontSendNotification);
            const auto in = host.devices.getAudioDeviceSetup().inputDeviceName, key = in + "/" + host.devices.getAudioDeviceSetup().outputDeviceName; deviceText = in + ", " + juce::String (d->getCurrentSampleRate() / 1000, 1) + " kHz, " + juce::String (d->getCurrentBufferSizeSamples()) + " samples (" + juce::String (1000.0 * (d->getInputLatencyInSamples() + d->getOutputLatencyInSamples() + 2 * d->getCurrentBufferSizeSamples()) / d->getCurrentSampleRate(), 1) + " ms round trip)";
            if (key != lastDevice) { lastDevice = key; const bool mic = in.containsIgnoreCase ("built-in") || in.containsIgnoreCase ("macbook") || in.containsIgnoreCase ("microphone") || in.containsIgnoreCase ("webcam"); host.inputMuted = mic; mute.setToggleState (! mic, juce::dontSendNotification); micNote = mic; }
        }
        repaint();
    }
    void timerCallback() override { if (host.source == Source::file) update(); else if (host.source == Source::guitar) { const bool n = micNote && host.inputMuted; if (n != shownMic) { shownMic = n; if (n) note = "Input is off so a microphone near the speakers doesn't howl. Turn it on when you're ready."; else refreshDevice(); repaint(); } } }
    void update() { const double l = host.transport.getLengthInSeconds(), p = host.transport.getCurrentPosition(); auto f = [] (double s) { return juce::String ((int) s / 60) + ":" + juce::String ((int) s % 60).paddedLeft ('0', 2); }; open.setButtonText (host.fileName.isEmpty() ? "Choose file..." : host.fileName); play.setButtonText (host.transport.isPlaying() ? "Stop" : "Play"); if (l > 0 && ! pos.isMouseButtonDown()) pos.setValue (std::fmod (p, l) / l, juce::dontSendNotification); time.setText (f (l > 0 ? std::fmod (p, l) : 0) + " / " + f (l), juce::dontSendNotification); }
    theme::Look look; AudioHost& host; juce::TextButton live { "Guitar in" }, fileB { "Audio file" }, genB { "Generator" }, genOn { "Start" }, open { "Choose file..." }, play { "Play" }, render { "Render to WAV" }, settings { "Audio settings" }, nam { "Train NAM" }; juce::Component::SafePointer<juce::DocumentWindow> namWindow; juce::ToggleButton mute { "Input on" }, loop { "Loop" }; juce::ComboBox channel, wave; juce::Slider pos, freq, amp; juce::Label time, freqL { {}, "Frequency" }, ampL { {}, "Amplitude" }; juce::String deviceText, note, lastDevice; juce::Rectangle<int> noteArea; std::unique_ptr<juce::FileChooser> chooser; bool over = false, micNote = false, shownMic = false;
};

class MainComponent : public juce::Component
{
public:
    explicit MainComponent (AudioHost& h) : bar (h), editor (h.processor) { addAndMakeVisible (bar); addAndMakeVisible (editor); editor.setResizable (false, false); editor.showScope (true); bar.onListenToNam = [this] (juce::File f) { editor.namPage().load (f); editor.showPage (SolderEditor::namPageIndex); if (auto* t = getTopLevelComponent()) t->toFront (true); }; const auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay(); setSize (1220, juce::jlimit (640, 940, d != nullptr ? (int) d->userBounds.getHeight() - 60 : 800)); }
    void resized() override { auto r = getLocalBounds(); bar.setBounds (r.removeFromTop (46)); editor.setBounds (r); }
    TransportBar bar; SolderEditor editor;
};

class SolderApplication : public juce::JUCEApplication, private juce::Timer
{
public:
    const juce::String getApplicationName() override { return "Solder"; }
    const juce::String getApplicationVersion() override { return SOLDER_VERSION; }
    bool moreThanOneInstanceAllowed() override { return true; }
    void initialise (const juce::String& cmd) override
    {
        juce::PropertiesFile::Options o; o.applicationName = "Solder"; o.filenameSuffix = ".settings"; o.osxLibrarySubFolder = "Application Support"; o.folderName = "Solder"; props = std::make_unique<juce::PropertiesFile> (o);
        juce::LookAndFeel::setDefaultLookAndFeel (&look);
        host = std::make_unique<AudioHost>();
        if (cmd.contains ("--screenshots")) { screenshots (cmd.fromFirstOccurrenceOf ("--screenshots", false, false).trim().unquoted()); return; }
        if (cmd.contains ("--render")) { setApplicationReturnValue (commandLineRender()); quit(); return; }
        juce::MemoryBlock st; if (st.fromBase64Encoding (props->getValue ("state"))) host->processor.setStateInformation (st.getData(), (int) st.getSize());
        host->inputChannel = props->getIntValue ("inputChannel", 0);
        host->generator.wave = juce::jlimit (0, SignalGenerator::numWaves - 1, props->getIntValue ("genWave", 0)); host->generator.frequency = juce::jlimit (20.0f, 20000.0f, (float) props->getDoubleValue ("genFrequency", 220)); host->generator.peak = juce::jlimit (0.0005f, 1.0f, (float) props->getDoubleValue ("genPeak", 0.05));
        window = std::make_unique<Window> (*host); startTimer (60000);
        juce::RuntimePermissions::request (juce::RuntimePermissions::recordAudio, [this] (bool) { if (host == nullptr) return; auto xml = props->getXmlValue ("audio"); host->start (xml.get()); });
        const juce::File f (cmd.trim().unquoted().isNotEmpty() && juce::File::isAbsolutePath (cmd.trim().unquoted()) ? cmd.trim().unquoted() : juce::String()); if (f.existsAsFile()) open (f);
    }
    void anotherInstanceStarted (const juce::String& c) override { const juce::File f (c.unquoted()); if (f.existsAsFile()) open (f); }
    void shutdown() override
    {
        stopTimer(); save();
        window = nullptr; host = nullptr; props = nullptr; juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    }
    void timerCallback() override { save(); }       // so a crash or a power cut costs a minute at most
    void save()
    {
        if (host && window) { juce::MemoryBlock st; host->processor.getStateInformation (st); props->setValue ("state", st.toBase64Encoding()); if (auto x = host->devices.createStateXml()) props->setValue ("audio", x.get()); props->setValue ("inputChannel", host->inputChannel.load()); props->setValue ("genWave", host->generator.wave.load()); props->setValue ("genFrequency", host->generator.frequency.load()); props->setValue ("genPeak", host->generator.peak.load()); props->saveIfNeeded(); }
    }
    void systemRequestedQuit() override { quit(); }
private:
    struct Window : public juce::DocumentWindow
    {
        explicit Window (AudioHost& h) : DocumentWindow ("Solder", theme::enamel, DocumentWindow::allButtons) { setUsingNativeTitleBar (true); setContentOwned (new MainComponent (h), true); setResizable (true, true); setResizeLimits (940, 620, 3000, 2000); centreWithSize (getWidth(), getHeight()); setVisible (true); }
        void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
    };
    void open (const juce::File& f) { auto* m = dynamic_cast<MainComponent*> (window->getContentComponent()); if (f.hasFileExtension ("solder;solderrig")) m->editor.openFile (f); else if (f.hasFileExtension ("nam")) { m->editor.namPage().load (f); m->editor.showPage (SolderEditor::namPageIndex); } else m->bar.loadFile (f); }

    // Solder --render in.wav out.wav [amp.solder | amp title] [Volume=7 Reverb=3 input=0 ir=cab.wav ...]
    int commandLineRender()
    {
        auto a = getCommandLineParameterArray(); a.remove (a.indexOf ("--render")); auto say = [] (const juce::String& t) { std::cout << t << std::endl; return 1; };
        if (a.size() < 2) return say ("usage: Solder --render in.wav out.wav [amp.solder or amp title] [Knob=0-10] [mod=name of a ready-made mod for the amp] [rig=name or file.solderrig] [pedal=name or file.solder, then its knobs] [capture=amp/amp_cab/pedals/pedals_amp/all] [input=dB] [output=dB] [variac=volts] [line=120/240] [hz=50/60] [cab=0/1] [ir=file.wav] [cabout=file.wav, roomout=file.wav, irout=file.wav: export the cabinet, the room or both as impulse responses] [rack=compressor,leveler,tubeEq,limiter,tapeEcho,delay,reverb: the effects from top to bottom] [plugin=name or file.vst3: a VST3 effect, below the others] [compressor, leveler, tubeEq, limiter or tapeEcho=1 or a name, such as tapeEcho=RE-201, then its knobs] [reverbir=file.wav] [any cabinet, mic, room, EQ, delay, reverb or feedback setting=value, such as roomon=1] [state=app-state] [tail=seconds] [exact=1] [nam=model.nam] [listen=0/1/2] [lite=1]");
        auto path = [] (const juce::String& t) { return juce::File::getCurrentWorkingDirectory().getChildFile (t); };
        std::unique_ptr<juce::AudioFormatReader> r (a[0] == "demo" ? host->formats.createReaderFor (std::make_unique<juce::MemoryInputStream> (BinaryData::demo_riff_flac, (size_t) BinaryData::demo_riff_flacSize, false)) : host->formats.createReaderFor (path (a[0]))); if (r == nullptr) return say ("Can't read " + a[0]);
        auto& p = host->processor; std::vector<std::pair<Cabinet::Export, juce::String>> exports; double tail = 1; float variac = 0; bool exact = false; int current = 0, used = 0; juce::String capture;      // current: the circuit that knob settings go to, the amp until a pedal is added
        for (int i = 2; i < a.size(); ++i)
        {
            const auto k = a[i].upToFirstOccurrenceOf ("=", false, false), v = a[i].fromFirstOccurrenceOf ("=", false, false);
            if (! a[i].contains ("=")) { bool ok = false; for (auto& f : SolderProcessor::factoryAmps()) if (f.name.containsIgnoreCase (a[i])) { p.amp().setSchematic (f.amp, CircuitSlot::newAmp); ok = true; break; } if (! ok) { const auto res = p.amp().load (path (a[i])); if (res.failed()) return say (res.getErrorMessage()); } }
            else if (k == "state") { juce::MemoryBlock mb; if (! path (v).loadFileAsData (mb)) return say ("Can't read " + v); p.setStateInformation (mb.getData(), (int) mb.getSize()); }      // everything the app had set
            else if (k == "rig")                                // a ready-made one by part of its name, or a file. Settings after it change it
            {
                bool ok = false; for (auto& g : RigLibrary::readyMade()) if (! ok && g.name.containsIgnoreCase (v)) { const auto res = p.loadRig (g); if (res.failed()) return say (res.getErrorMessage()); ok = true; } if (! ok) { RigPreset g; auto res = RigPreset::read (path (v), g); if (res.wasOk()) res = p.loadRig (g); if (res.failed()) return say (res.getErrorMessage()); }
                used = 0; while (used < SolderProcessor::numPedals && p.pedal (used).loaded()) ++used; current = 0;
            }
            else if (k == "pedal")
            {
                if (used >= SolderProcessor::numPedals) return say ("There's room for three pedals."); auto& d = p.pedal (used++); current = used; bool ok = false; d.on->setValueNotifyingHost (1.0f);
                for (auto& f : SolderProcessor::factoryPedals()) if (f.name.containsIgnoreCase (v)) { d.setSchematic (f.amp, CircuitSlot::newAmp); ok = true; break; } if (! ok) { const auto res = d.load (path (v)); if (res.failed()) return say (res.getErrorMessage()); }
            }
            else if (k == "mod")
            {
                auto s = p.amp().schematicWithKnobs(); const auto* o = solder::findOriginal (s, SolderProcessor::originals()); bool ok = false; juce::StringArray have;
                if (o != nullptr) for (auto& m : SolderProcessor::mods()) if (m.isFor (*o)) { const auto n = juce::String::fromUTF8 (m.name.c_str()); have.add (n); if (ok || ! n.containsIgnoreCase (v)) continue; std::string why; if (! solder::putIn (m, SolderProcessor::mods(), s, *o, why)) return say (n + ": " + juce::String::fromUTF8 (why.c_str())); p.amp().setSchematic (s, CircuitSlot::sameAmp); ok = true; }
                if (! ok) return say (p.amp().title() + (have.isEmpty() ? juce::String (" has no ready-made mods") : " has these mods: " + have.joinIntoString (", ")));
            }
            else if (k == "capture") capture = v;              // amp, amp_cab, pedals, pedals_amp or all: the part of the chain to record
            else if (k == "nam") { const auto res = p.nam.load (path (v)); if (res.failed()) return say (res.getErrorMessage()); p.nam.listen = 1; }
            else if (k == "listen") p.nam.listen = juce::jlimit (0, 2, v.getIntValue());        // 0 circuit, 1 NAM, 2 difference
            else if (k == "lite") p.nam.setLite (v.getIntValue() != 0);
            else if (k == "savestate") { juce::MemoryBlock mb; p.getStateInformation (mb); path (v).replaceWithData (mb.getData(), mb.getSize()); }      // for state= later
            else if (k == "exact") exact = v.getIntValue() != 0;                // mono 32-bit float with the processing delay removed, for NAM
            else if (k == "tail") tail = v.getDoubleValue();
            else if (k == "irout") exports.push_back ({ Cabinet::Export::all, v }); else if (k == "cabout") exports.push_back ({ Cabinet::Export::close, v }); else if (k == "roomout") exports.push_back ({ Cabinet::Export::room, v });      // written once every setting is known
            else if (k == "ir") { const auto res = p.loadIR (path (v)); if (res.failed()) return say (res.getErrorMessage()); }
            else if (k == "reverbir") { const auto res = p.loadReverbIR (path (v)); if (res.failed()) return say (res.getErrorMessage()); }
            else if (const int fx = [&] { for (int q = 0; q < SolderProcessor::numEffects; ++q) if (k == SolderProcessor::effectNames[q] && SolderProcessor::slotOf (q) >= 0) return q; return -1; }(); fx >= 0)       // 1, 0 or the name of one that fits there. Its knobs follow, as with a pedal
            {
                const bool named = v.isNotEmpty() && ! v.containsOnly ("0123456789."); p.set (k, named ? 1.0f : v.getFloatValue()); if (p.get (k) > 0.5f && ! p.inRack (fx)) p.addToRack (fx, 0); current = SolderProcessor::slotOf (fx);
                if (named) { bool ok = false; for (auto& f : SolderProcessor::factoryUnits (fx)) if (! ok && f.name.containsIgnoreCase (v)) { p.gear (fx).setSchematic (f.amp, CircuitSlot::newAmp); ok = true; } if (! ok) return say ("There's no " + v + " for the " + k + "."); }
            }
            else if (k == "rack")                               // the effects from top to bottom, with commas between
            {
                for (int fx = 0; fx < SolderProcessor::numEffects; ++fx) p.takeFromRack (fx); const auto names = juce::StringArray::fromTokens (v, ",", ""); for (auto& n : names) if (n.isNotEmpty()) { bool ok = false; for (int fx = 0; fx < SolderProcessor::numEffects; ++fx) if (n == SolderProcessor::effectNames[fx]) { p.addToRack (fx, SolderProcessor::numEffects); ok = true; } if (! ok) return say ("rack takes " + juce::StringArray (SolderProcessor::effectNames, SolderProcessor::numOwn).joinIntoString (", ") + ", in the order you want them"); }
            }
            else if (k == "plugin")                             // a VST3 effect at the bottom of the rack: part of an installed one's name, or a file
            {
                juce::File f = juce::File::isAbsolutePath (v) || v.endsWithIgnoreCase (".vst3") ? path (v) : juce::File(); for (bool whole : { true, false }) if (f == juce::File()) for (auto& q : RackPlugin::installed()) if (const auto n = q.getFileNameWithoutExtension(); f == juce::File() && (whole ? n.equalsIgnoreCase (v) : n.containsIgnoreCase (v))) f = q;
                if (f == juce::File()) return say ("There's no VST3 plugin called " + v + " on this computer"); std::vector<juce::PluginDescription> d; auto res = RackPlugin::effectsIn (f, d); if (res.wasOk()) res = p.usePlugin (d[0]); if (res.failed()) return say (res.getErrorMessage());
            }
            else if (k == "variac") variac = v.getFloatValue();             // in the line's own volts, so once that is known
            else if (k == "line") p.set ("lineVoltage", v.getIntValue() >= 200 ? 1.0f : 0.0f);       // 120 or 240
            else if (k == "hz") p.set ("lineFrequency", v.getIntValue() == 50 ? 0.0f : 1.0f);          // 50 or 60
            else if (auto* q = p.params.getParameter (k)) q->setValueNotifyingHost (q->convertTo0to1 (v.getFloatValue()));
            else { bool ok = false; for (auto* q : p.slot (current).knobs) if (q->getLabelOnly().equalsIgnoreCase (k)) { q->setValueNotifyingHost (v.getFloatValue() / 10.0f); ok = true; } if (! ok) return say (p.slot (current).title() + " has no control called " + k); }
        }
        if (variac > 0) p.set ("variac", variac / p.lineScale());
        if (capture.isNotEmpty())
        {
            if (! juce::StringArray { "amp", "amp_cab", "pedals", "pedals_amp", "all" }.contains (capture)) return say ("capture has to be amp, amp_cab, pedals, pedals_amp or all");
            if (! capture.startsWith ("p") && capture != "all") for (int i = 0; i < SolderProcessor::numPedals; ++i) p.pedal (i).clear(); else if (! p.anyPedalOn()) return say ("No pedal is switched on.");
            p.pedalsOnly = capture == "pedals"; p.mixAmp = true; p.params.getParameter ("cab")->setValueNotifyingHost (capture == "amp_cab" || capture == "all" ? 1.0f : 0.0f); p.set ("roomon", 0); p.set ("inRoom", 0); p.set ("autoLevel", 0); p.set ("ampFeedback", 0); p.set ("guitar", 0); p.set ("eq", 0); for (int fx = 0; fx < SolderProcessor::numEffects; ++fx) p.takeFromRack (fx);        // a model needs one fixed input level, and a NAM model can't hold a room's long decay. The equalizer and the effects rack play after a model too, so they would count twice
        }
        constexpr int B = 512; const double sr = r->sampleRate; for (auto& [what, to] : exports) { const auto res = p.exportIR (what, path (to), sr); if (res.failed()) return say (res.getErrorMessage()); }
        p.setNonRealtime (true); p.setRateAndBufferSizeDetails (sr, B); p.prepareToPlay (sr, B); for (int i = 0; i < SolderProcessor::numSlots; ++i) if (p.slot (i).loaded()) for (auto& d : p.slot (i).engine.diagnostics()) say (p.slot (i).title() + ": " + juce::String::fromUTF8 (d.message.c_str()));
        const auto f = path (a[1]); f.deleteFile(); std::unique_ptr<juce::OutputStream> os = f.createOutputStream(); if (os == nullptr) return say ("Can't write " + a[1]); juce::WavAudioFormat wav; auto w = wav.createWriterFor (os, juce::AudioFormatWriterOptions().withSampleRate (sr).withNumChannels (exact ? 1 : 2).withBitsPerSample (exact ? 32 : 24)); if (w == nullptr) return say ("Can't write " + a[1]);
        juce::AudioBuffer<float> b (2, B); juce::MidiBuffer m; const auto t0 = juce::Time::getMillisecondCounterHiRes(); const int skip = exact ? juce::jmax (0, p.getLatencySamples() - 1) : 0;        // one sample kept as a margin, so the very start of the response is never cut off
        const auto total = r->lengthInSamples + (juce::int64) (sr * tail) + skip;
        for (juce::int64 pos = 0; pos < total; pos += B) { b.clear(); if (pos < r->lengthInSamples) r->read (&b, 0, B, pos, true, true); if (r->numChannels > 1) { b.addFrom (0, 0, b, 1, 0, B); b.applyGain (0, 0, B, 0.5f); } p.processBlock (b, m); const int from = (int) juce::jlimit ((juce::int64) 0, (juce::int64) B, skip - pos), to = exact ? (int) juce::jmin ((juce::int64) B, total - pos) : B; if (to > from) w->writeFromAudioSampleBuffer (b, from, to - from); }
        const double el = (juce::Time::getMillisecondCounterHiRes() - t0) / 1000; std::cout << "Rendered " << (double) total / sr << " s in " << el << " s (" << (double) total / sr / el << "x real time), peak " << juce::Decibels::gainToDecibels (p.outPeak.load()) << " dBFS" << std::endl; if (p.nam.loaded()) std::cout << "NAM: differs from the circuit by " << 100 * p.nam.liveError.load() << "%, matched with " << juce::Decibels::gainToDecibels (p.nam.gain (1)) << " dB, " << 100 * p.nam.cpu() << "% of a core, " << p.nam.lagSamples() << " samples late" << std::endl; return 0;
    }

    // Developer aid: renders every page to PNG without needing an audio device (used by the test script).
    void screenshots (const juce::String& dir)
    {
        const juce::File out (dir); out.createDirectory(); auto main = std::make_shared<MainComponent> (*host); main->setSize (1220, 940); auto& p = host->processor; p.setRateAndBufferSizeDetails (48000, 512); p.prepareToPlay (48000, 512);
        auto shot = [out, main] (const juce::String& n) { auto im = main->createComponentSnapshot (main->getLocalBounds(), true, 1.5f); juce::PNGImageFormat png; auto f = out.getChildFile (n + ".png"); f.deleteFile(); juce::FileOutputStream os (f); png.writeImageToStream (im, os); };
        auto feed = [this] (float hz = 220) { juce::AudioBuffer<float> b (2, 512); juce::MidiBuffer m; for (int k = 0; k < 120; ++k) { b.clear(); for (int i = 0; i < 512; ++i) b.setSample (0, i, 0.12f * std::sin (2.0f * 3.14159265f * hz * (float) (k * 512 + i) / 48000.0f)); host->processor.processBlock (b, m); } };
        auto step = std::make_shared<int> (0); auto run = std::make_shared<std::function<void()>>();
        *run = [=, this]
        {
            auto& e = main->editor; auto& v = e.schematicView(); auto& p = host->processor; const int s = (*step)++;
            auto load = [&] (size_t i) { host->processor.amp().setSchematic (SolderProcessor::factoryAmps()[i].amp, CircuitSlot::newAmp); host->processor.amp().modified = false; v.schematicChanged (true); };
            if (s == 0)
            {
                { e.showPage (SolderEditor::aiPage); shot ("0-ai"); main->setSize (940, 620); shot ("0-ai-small"); main->setSize (1220, 940); e.showPage (SolderEditor::ampPage); }
                static bool ready = false; auto line = [&] (float volts, float hertz, float knob) { p.set ("lineVoltage", volts); p.set ("lineFrequency", hertz); p.set ("variac", knob); };
                if (! ready) { ready = true; *step = 0; load (10); line (1, 0, 120); }
                else { shot ("1-amp-240"); main->setSize (940, 620); line (1, 0, 90); shot ("1-amp-180-narrow"); main->setSize (1220, 940); line (0, 1, 120); load (0); feed(); }
            }
            else if (s == 1)
            {
                shot ("1-amp"); e.showTuner (true); for (int i = 0; i < 4; ++i) { feed (109.4f); e.tunerPage().listen (0.1); } shot ("1-tuner"); for (int i = 0; i < 4; ++i) { feed (311.2f); e.tunerPage().listen (0.1); } shot ("1-tuner-in-tune"); e.showTuner (false);
                e.showPage (SolderEditor::rigsPage); shot ("1-rigs-none"); e.loadRig (RigLibrary::readyMade().front()); shot ("1-rigs"); e.loadRig (RigLibrary::readyMade()[3]); main->setSize (940, 620); shot ("1-rigs-small"); main->setSize (1220, 940); e.rigPage().setSearch ("marshall"); e.rigPage().save (true); shot ("1-rigs-save"); e.rigPage().setSearch ({}); load (0); p.set ("micBon", 0); p.set ("roomon", 0); e.showPage (SolderEditor::ampPage);
            }
            else if (s == 2) { e.showPage (SolderEditor::circuitPage); v.zoomToFit(); feed(); }
            else if (s == 3) { shot ("2-circuit"); const auto& q = host->processor.amp().schematic(); v.selectNet (v.netlist().pinNet[(size_t) q.findPart ("V2B")][0]); v.zoomBy (2.0f, { 560, 150 }); feed(); feed(); }
            else if (s == 4) { shot ("3-scope"); v.zoomToFit(); v.selectPart (host->processor.amp().schematic().findPart ("V3"), true); feed(); shot ("3-part"); e.showPage (SolderEditor::cabPage); }
            else if (s == 5) { e.cabPageView().refresh(); shot ("4-cab"); load (3); p.set ("micBon", 1); p.set ("roomon", 1); p.set ("micAdist", 4); p.set ("micBangle", 25); feed(); }
            else if (s == 6) { e.cabPageView().refresh(); shot ("4-cab-two"); e.cabPageView().showRoom (true); p.set ("roomPanels", 25); p.set ("roomTraps", 1); feed(); }
            else if (s == 7)
            {
                e.cabPageView().refresh(); shot ("4-room");
                p.set ("inRoom", 1); for (int i = 0; i < 100 && (i < 5 || p.cab.busy()); ++i) { p.cab.update (p.cabSettings()); juce::Thread::sleep (20); } e.cabPageView().refresh(); shot ("4-in-the-room"); main->setSize (940, 620); shot ("4-in-the-room-small"); main->setSize (1220, 940); e.cabPageView().showRoom (false); shot ("4-in-the-room-cab"); p.set ("inRoom", 0); e.cabPageView().refresh(); auto& q = e.eqPageView(); e.showPage (SolderEditor::eqPage); shot ("4-eq-empty");
                q.add (EqBand::highPass, 75); p.set (SolderProcessor::eqId (0, "slope"), 1); q.add (EqBand::lowPass, 9000); q.add (EqBand::lowShelf, 150, 3); q.add (EqBand::peak, 420, -5.5); q.add (EqBand::peak, 2600, 4.5);
                if (std::unique_ptr<juce::AudioFormatReader> riff { host->formats.createReaderFor (std::make_unique<juce::MemoryInputStream> (BinaryData::demo_riff_flac, (size_t) BinaryData::demo_riff_flacSize, false)) }) { juce::AudioBuffer<float> b (2, 512); juce::MidiBuffer m; for (int k = 0; k < 220; ++k) { b.clear(); riff->read (&b, 0, 512, k * 512, true, false); p.processBlock (b, m); if (k > 120 && k % 3 == 0) q.curve().analyse(); } }
                q.refresh(); shot ("4-eq"); for (int i = 0; i < 5; ++i) q.remove (i);
                e.showPage (SolderEditor::effectsPage); shot ("4-effects-off"); for (auto* id : { "delay", "delaySync", "delayPing", "reverb" }) p.set (id, 1); p.set ("delayType", 1); p.set ("delayNote", 5); p.set ("reverbType", 1); p.set ("reverbDecay", 2.8f); p.set ("compressor", 1); feed(); e.effectsPageView().refresh(); shot ("4-effects");
                { juce::Random rnd (4); juce::AudioBuffer<float> ir (2, 72000); for (int c = 0; c < 2; ++c) for (int i = 0; i < 72000; ++i) ir.setSample (c, i, (rnd.nextFloat() - 0.5f) * std::exp (-(float) i / 9000.0f)); const auto f = juce::File::createTempFile (".wav"); Cabinet::writeWav (f, ir, 48000); p.loadReverbIR (f); f.deleteFile(); } e.effectsPageView().refresh(); shot ("4-effects-ir"); for (auto* id : { "compressor", "delay", "delaySync", "delayPing", "reverb", "delayType" }) p.set (id, 0); load (1); e.showPage (SolderEditor::ampPage); main->bar.setSource (Source::file);
            }
            else if (s == 8)
            {
                static int q = 0; const char* names[] = { "7-mods", "7-mods-in", "7-mods-before", "7-mods-cascade", "7-mods-none" }; *step = 8; auto put = [&] (const char* n) { for (auto& m : SolderProcessor::mods()) if (m.name == n && m.isFor (p.amp().schematic())) { e.modsPanel().toggle (m); break; } };
                if (q > 0) { feed(); feed(); shot (names[q - 1]); }
                if (q == 0) { load (3); e.showSide (SolderEditor::modsSide); e.showPage (SolderEditor::circuitPage); v.zoomToFit(); }
                else if (q == 1) for (auto* n : { "Extra gain in the third stage", "Fuller first stage", "Hotter second stage" }) put (n);
                else if (q == 2) e.modsPanel().compare (true);
                else if (q == 3) { load (12); e.modsPanel().refresh(); put ("One-wire cascade"); put ("12AX7 in the first stage"); main->setSize (940, 620); }
                else if (q == 4) { load (21); e.modsPanel().refresh(); main->setSize (1220, 940); }
                else { load (1); e.showSide (SolderEditor::details); e.showPage (SolderEditor::ampPage); *step = 9; } ++q;
            }
            else if (s == 9) { feed(); shot ("5-reverb-amp"); e.showPage (SolderEditor::circuitPage); v.zoomToFit(); }
            else if (s == 10) { feed(); shot ("6-reverb-circuit"); load (2); }
            else if (s >= 11)     // the remaining factory amps: panel, then circuit
            {
                const size_t i = (size_t) (2 + (s - 11) / 3), n = SolderProcessor::factoryAmps().size(); const int k = (s - 11) % 3;
                if (i >= n)     // last: generator and scope
                {
                    static int q = 0; const int stage = q++;
                    auto gen = [this, main] (int wave, float hz, float pk) { auto& g = host->generator; g.prepare (48000); g.wave = wave; g.frequency = hz; g.peak = pk; g.running = true; juce::AudioBuffer<float> b (2, 512); juce::MidiBuffer m; for (int c = 0; c < 200; ++c) { b.clear(); g.process (b.getWritePointer (0), 512); host->processor.processBlock (b, m); } main->editor.scopeView().capture(); };
                    if (stage == 0) { load (3); e.showPage (SolderEditor::ampPage); main->bar.setSource (Source::generator); }
                    else if (stage == 1) gen (SignalGenerator::sine, 220, 0.05f);
                    else if (stage == 2) { shot ("gen-sine"); gen (SignalGenerator::square, 1000, 0.05f); }
                    else if (stage == 3) { shot ("gen-square"); gen (SignalGenerator::sigmoid, 82, 0.01f); }
                    else if (stage == 4) { shot ("gen-sigmoid"); e.scopeView().setOverlay (true); gen (SignalGenerator::saw, 440, 0.1f); }
                    else if (stage == 5) { shot ("gen-saw"); NamTrainer t (host->processor); auto im = t.createComponentSnapshot (t.getLocalBounds(), true, 1.5f); juce::PNGImageFormat png; juce::FileOutputStream os (out.getChildFile ("nam.png")); png.writeImageToStream (im, os); if (const juce::File rep (juce::SystemStats::getEnvironmentVariable ("NAM_REPORT", {})); rep.existsAsFile()) { t.showSummary (juce::JSON::parse (rep)); auto i2 = t.createComponentSnapshot (t.getLocalBounds(), true, 1.5f); juce::FileOutputStream o2 (out.getChildFile ("nam-summary.png")); png.writeImageToStream (i2, o2); } }
                    else if (stage == 6)      // one particular amp, then a NAM model next to it
                    {
                        auto sc = host->processor.amp().schematic(); sc.unit = { 37, 6, 4, true }; host->processor.amp().setSchematic (sc, CircuitSlot::sameAmp); e.showPage (SolderEditor::partsPage); e.wearPage().refresh(); e.wearPage().measureNow(); shot ("wear");
                        if (const juce::File nf (juce::SystemStats::getEnvironmentVariable ("NAM_FILE", {})); nf.existsAsFile()) { load (2); e.namPage().load (nf); e.showPage (SolderEditor::namPageIndex); }
                    }
                    else if (stage == 7) { host->generator.wave = 0; gen (SignalGenerator::saw, 110, 0.05f); e.namPage().setListen (1); gen (SignalGenerator::saw, 110, 0.05f); shot ("nam-page"); }
                    else if (stage < 8 + (int) SolderProcessor::factoryPedals().size())
                    {
                        const int k = stage - 8; auto& all = SolderProcessor::factoryPedals();
                        if (k == 0) { host->processor.nam.clear(); for (int i = 0; i < 2; ++i) e.loadPedal (i, all[(size_t) (i * 2)].amp, false); host->processor.pedal (1).on->setValueNotifyingHost (0.0f); e.showPage (SolderEditor::pedalsPage); gen (SignalGenerator::sine, 220, 0.05f); auto page = [&] (const char* n) { e.pedalPage().setGuitar (host->processor.inPeak.exchange (0) * SolderProcessor::inputVolts, host->processor.rawPeak.exchange (0)); shot (n); }; page ("pedals"); p.set ("autoLevel", 1); for (int i = 0; i < 3; ++i) feed(); page ("pedals-auto"); p.set ("autoLevel", 0);
                            e.showPage (SolderEditor::guitarPage); shot ("guitar-off"); for (auto [id, x] : { std::pair { "guitar", 1.0f }, { "guitarPickup", 3.0f }, { "guitarVolume", 8.0f }, { "guitarTone", 7.0f }, { "guitarCable", 9.0f } }) p.set (id, x); e.guitarPageView().refresh(); shot ("guitar"); main->setSize (940, 620); shot ("guitar-small"); main->setSize (1220, 940); for (auto [id, x] : { std::pair { "guitar", 0.0f }, { "guitarPickup", 0.0f }, { "guitarVolume", 10.0f }, { "guitarTone", 10.0f }, { "guitarCable", 5.0f } }) p.set (id, x); }
                        e.loadPedal (2, all[(size_t) k].amp, false); e.focusOn (3); e.showPage (SolderEditor::circuitPage); e.showScope (false); v.zoomToFit();
                        juce::Timer::callAfterDelay (700, [=, this]
                        {
                            feed(); main->editor.schematicView().zoomToFit(); shot ("pedal-" + juce::String (k + 1));
                            if (k == 0) { NamTrainer t (host->processor); auto im = t.createComponentSnapshot (t.getLocalBounds(), true, 1.5f); juce::PNGImageFormat png; auto f = out.getChildFile ("nam-pedal.png"); f.deleteFile(); juce::FileOutputStream os (f); png.writeImageToStream (im, os); }
                            (*run)();
                        });
                        return;
                    }
                    else { quit(); return; }
                    juce::Timer::callAfterDelay (stage == 0 || stage == 6 ? 1500 : 110, *run); return;
                }
                const juce::String id ((int) i + 5);
                if (k == 0) { load (i); e.showPage (SolderEditor::ampPage); }
                else if (k == 1) { feed(); shot (id + "-panel"); e.showPage (SolderEditor::circuitPage); v.zoomToFit(); }
                else { feed(); shot (id + "-circuit"); }
            }
            juce::Timer::callAfterDelay (450, *run);
        };
        juce::Timer::callAfterDelay (500, *run);
    }
    theme::Look look; std::unique_ptr<juce::PropertiesFile> props; std::unique_ptr<AudioHost> host; std::unique_ptr<Window> window;
};
START_JUCE_APPLICATION (SolderApplication)
