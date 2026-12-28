// "Train NAM": turns the current amp into a Neural Amp Modeler A2 file. The work happens in nam/train_nam.py, a separate
// process, so the app keeps playing. This window starts it, shows its progress and can stop it.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "../plugin/PluginProcessor.h"
#include "../plugin/Theme.h"
#include "NamSummary.h"

class NamTrainer : public juce::Component, private juce::Thread, private juce::Timer
{
public:
    explicit NamTrainer (SolderProcessor& p) : Thread ("NAM training"), proc (p)
    {
        for (auto* c : std::initializer_list<juce::Component*> { &nameL, &whatL, &lengthL, &folderL, &name, &what, &length, &folder, &go, &reveal, &bar }) addAndMakeVisible (c);
        for (auto* l : { &nameL, &whatL, &lengthL, &folderL }) { l->setFont (theme::font (15)); l->setColour (juce::Label::textColourId, theme::chalkDim); l->setJustificationType (juce::Justification::centredRight); }
        name.setFont (theme::font (15)); name.setTitle ("Model name");
        fillCaptures(); what.setTitle ("What to capture"); what.setTooltip ("Amp only is the usual choice: load a cabinet impulse response next to the model in your NAM player.");
        length.addItemList ({ "Quick (30 rounds)", "Standard (100 rounds)", "Thorough (250 rounds)" }, 1); length.setSelectedId (2); length.setTitle ("Training length");
        dest = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Solder Amps").getChildFile ("NAM"); folder.setButtonText (shortPath (dest)); folder.setTitle ("Folder");
        folder.onClick = [this] { chooser = std::make_unique<juce::FileChooser> ("Save NAM models in", dest); chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [this] (auto& c) { if (c.getResult() != juce::File()) { dest = c.getResult(); folder.setButtonText (shortPath (dest)); } }); };
        go.onClick = [this] { if (isThreadRunning()) stop(); else start(); }; reveal.onClick = [this] { result.revealToUser(); }; reveal.setVisible (false); bar.setVisible (false); bar.setPercentageDisplay (false);
        status = toolsReady() ? "The circuits and their knobs are captured as they are now." : "The first run downloads the training tools (Python, PyTorch, MLX): about 1 GB, into Library/Application Support/Solder.";
       #if JUCE_WINDOWS
        status = "Training from the app works on macOS and Linux only. A model trained there plays on the NAM page here."; go.setEnabled (false);
       #endif
        addChildComponent (summary); addChildComponent (listen); listen.setTooltip ("Load it next to the circuit and switch between them"); listen.onClick = [this] { if (onListen) onListen (result); }; addChildComponent (again); again.onClick = [this] { showForm(); status = "The circuits and their knobs are captured as they are now."; detail.clear(); };
        setSize (560, 372);
    }
    ~NamTrainer() override { stop(); }
    std::function<void (juce::File)> onListen;
    bool isBusy() const { return isThreadRunning(); }

    /** The finished model's report, instead of the form. */
    void showSummary (const juce::var& report)
    {
        summary.setReport (report); for (auto* c : form()) c->setVisible (false); summary.setVisible (true); again.setVisible (true); reveal.setVisible (true); listen.setVisible (onListen != nullptr); setSize (940, 640); repaint();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::enamel); if (summary.isVisible()) return; auto r = getLocalBounds().reduced (24, 18); g.setColour (theme::chalk); g.setFont (theme::font (20, 600)); g.drawText ("Train a NAM A2 model", r.removeFromTop (26), juce::Justification::centredLeft);
        g.setFont (theme::font (15)); g.setColour (failed ? juce::Colour (0xffff8f72) : theme::chalk); g.drawFittedText (status, statusArea, juce::Justification::topLeft, 3); g.setColour (theme::chalkDim); g.drawFittedText (detail, detailArea, juce::Justification::topLeft, 3);
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (24, 18);
        if (summary.isVisible()) { auto b = r.removeFromBottom (32); r.removeFromBottom (12); again.setBounds (b.removeFromRight (130)); b.removeFromRight (10); reveal.setBounds (b.removeFromRight (130)); b.removeFromRight (10); listen.setBounds (b.removeFromRight (170)); summary.setBounds (r); return; }
        r.removeFromTop (40);
        auto row = [&] (juce::Label& l, juce::Component& c) { auto a = r.removeFromTop (28); l.setBounds (a.removeFromLeft (90)); a.removeFromLeft (10); c.setBounds (a); r.removeFromTop (8); };
        row (nameL, name); row (whatL, what); row (lengthL, length); row (folderL, folder); r.removeFromTop (6);
        auto b = r.removeFromBottom (32); go.setBounds (b.removeFromRight (110)); b.removeFromRight (10); reveal.setBounds (b.removeFromRight (130)); bar.setBounds (r.removeFromTop (8)); r.removeFromTop (8); statusArea = r.removeFromTop (44); detailArea = r;
    }

private:
    // What can be captured depends on the pedals that are switched on. Item ids: see captureNames.
    static const char* captureName (int id) { static const char* n[] = { "amp", "amp_cab", "pedals", "pedals_amp", "all" }; return n[juce::jlimit (1, 5, id) - 1]; }
    juce::StringArray pedalTitles() { juce::StringArray t; for (int i = 0; i < SolderProcessor::numPedals; ++i) if (proc.pedal (i).loaded() && proc.pedal (i).isOn()) t.add (proc.pedal (i).title()); return t; }
    void fillCaptures()
    {
        const auto t = pedalTitles(); if (what.getNumItems() > 0 && t == shownPedals) return; shownPedals = t; const int was = what.getSelectedId(); what.clear (juce::dontSendNotification);
        what.addItem ("Amp only", 1); what.addItem ("Amp and cabinet", 2); if (! t.isEmpty()) { what.addItem (t.size() == 1 ? "Pedal only: " + t[0] : juce::String ("Pedals only"), 3); what.addItem (t.size() == 1 ? "Pedal and amp" : "Pedals and amp", 4); what.addItem (t.size() == 1 ? "Pedal, amp and cabinet" : "Pedals, amp and cabinet", 5); }
        what.onChange = [this] { suggestName(); }; what.setSelectedId (was > 0 && what.indexOfItemId (was) >= 0 ? was : 1, juce::dontSendNotification); suggestName();
    }
    void suggestName()
    {
        const auto amp = proc.amp().title(), ped = pedalTitles().joinIntoString (" + "); const int id = what.getSelectedId(); const auto now = id == 3 ? ped : id >= 4 ? ped + " into " + amp : amp;
        if (name.getText().isEmpty() || name.getText() == suggested) name.setText (now, false); suggested = now;
    }
    juce::StringArray shownPedals; juce::String suggested;
    std::vector<juce::Component*> form() { return { &nameL, &whatL, &lengthL, &folderL, &name, &what, &length, &folder, &go, &bar }; }
    void showForm() { fillCaptures(); summary.setVisible (false); listen.setVisible (false); again.setVisible (false); reveal.setVisible (false); for (auto* c : form()) c->setVisible (true); bar.setVisible (false); setSize (560, 372); repaint(); }
    static juce::File support() { auto a = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
       #if JUCE_MAC
        a = a.getChildFile ("Application Support");
       #endif
        return a.getChildFile ("Solder"); }
    static bool toolsReady() { return support().getChildFile ("nam-tools").getChildFile (".ready-nam-0.13.0").existsAsFile(); }
    static juce::String shortPath (const juce::File& f) { const auto h = juce::File::getSpecialLocation (juce::File::userHomeDirectory).getFullPathName(); return f.getFullPathName().startsWith (h) ? "~" + f.getFullPathName().substring (h.length()) : f.getFullPathName(); }

    void start()
    {
       #if JUCE_WINDOWS
        failed = true; status = "Training from the app works on macOS and Linux only."; repaint(); return;
       #endif
        const auto n = name.getText().trim(); if (n.isEmpty()) { failed = true; status = "Give the model a name first."; repaint(); return; }
        const auto work = support().getChildFile ("nam-work"); if (work.createDirectory().failed() || dest.createDirectory().failed()) { failed = true; status = "Can't write to " + shortPath (dest) + "."; repaint(); return; }
        const auto script = work.getChildFile ("train_nam.py"), runner = work.getChildFile ("run_trainer.sh"), state = work.getChildFile ("amp.state");
        juce::MemoryBlock st; proc.getStateInformation (st);
        if (! script.replaceWithData (BinaryData::train_nam_py, (size_t) BinaryData::train_nam_pySize) || ! runner.replaceWithData (BinaryData::run_trainer_sh, (size_t) BinaryData::run_trainer_shSize) || ! state.replaceWithData (st.getData(), st.getSize())) { failed = true; status = "Can't write to " + shortPath (work) + "."; repaint(); return; }
        const float trim = *proc.params.getRawParameterValue ("input"); const int rounds[] = { 30, 100, 250 };
        // 0 dBFS into the model is a sine of inputVolts peak at the amp's jack: give NAM players that level in dBu
        const double dbu = 20 * std::log10 (SolderProcessor::inputVolts / std::sqrt (2.0) / 0.7745967) + trim;
        command = { "/bin/bash", runner.getFullPathName(), support().getChildFile ("nam-tools").getFullPathName(), script.getFullPathName(), "--solder", juce::File::getSpecialLocation (juce::File::currentExecutableFile).getFullPathName(),
                    "--state", state.getFullPathName(), "--name", n, "--gear", suggested, "--out", dest.getFullPathName(), "--work", work.getFullPathName(),
                    "--capture", captureName (what.getSelectedId()), "--output-dbu", juce::String (dbu - trim, 2), "--epochs", juce::String (rounds[juce::jlimit (0, 2, length.getSelectedId() - 1)]), "--input-dbu", juce::String (dbu, 2) };
        const auto riff = work.getChildFile ("test riff.flac"); if (riff.replaceWithData (BinaryData::demo_riff_flac, (size_t) BinaryData::demo_riff_flacSize)) command.addArray ({ "--test", riff.getFullPathName() });      // the finished model is compared with the amp on this
        log = work.getChildFile ("log.txt"); failed = finished = false; result = juce::File(); progress = -1; status = "Starting..."; detail.clear(); reveal.setVisible (false); bar.setVisible (true); enable (false); go.setButtonText ("Stop"); repaint(); startThread(); startTimerHz (5);
    }
    void stop() { signalThreadShouldExit(); child.kill(); stopThread (4000); }
    void enable (bool b) { for (auto* c : std::initializer_list<juce::Component*> { &name, &what, &length, &folder }) c->setEnabled (b); }

    void run() override
    {
        juce::String all; bool ok = child.start (command);
        if (! ok) { post ("Couldn't start the trainer.", {}, true); return; }
        char buf[1];              // one at a time: a larger read waits until the buffer is full, which would hold progress back
        juce::MemoryOutputStream bytes;
        while (! threadShouldExit())
        {
            const int n = child.readProcessOutput (buf, 1); if (n <= 0) { if (! child.isRunning()) break; wait (30); continue; }
            bytes.writeByte (buf[0]);
            if (buf[0] == '\n') { const auto t = bytes.toUTF8(); bytes.reset(); all += t; handle (t.trim()); }
        }
        all += bytes.toUTF8();
        log.replaceWithText (all);
        const juce::ScopedLock sl (lock); if (! finished && ! nextFailed) { nextFailed = ! threadShouldExit(); next = threadShouldExit() ? "Stopped. Nothing was saved." : "Training stopped unexpectedly. Details are in " + shortPath (log) + "."; nextDetail.clear(); }
    }
    void post (const juce::String& s, const juce::String& d, bool bad = false) { const juce::ScopedLock sl (lock); next = s; nextDetail = d; nextFailed = bad; }
    static juce::String minutes (double s) { return s < 90 ? juce::String (juce::roundToInt (s)) + " seconds" : juce::String (juce::roundToInt (s / 60)) + " minutes"; }
    static juce::String quality (double esr) { return juce::String (100 * esr, esr < 0.01 ? 2 : 1) + "% error" + (esr < 0.01 ? " (excellent)" : esr < 0.035 ? " (good)" : esr < 0.1 ? " (usable)" : " (rough)"); }
    void handle (const juce::String& s)
    {
        const auto j = juce::JSON::parse (s); if (! j.isObject()) return; const auto st = j["stage"].toString();
        if (st == "setup") post ("Downloading the training tools. This happens once and takes a few minutes.", {});
        else if (st == "signal") post ("Making the training signal...", {});
        else if (st == "render") post ("Playing it through the amp...", {});
        else if (st == "load") post ("Loading the trainer...", {});
        else if (st == "train") { engine = j["engine"].toString() + (j["device"].toString().containsIgnoreCase ("gpu") || j["device"].toString() == "mps" ? " on this Mac's GPU" : j["device"].toString() == "cuda" ? " on the GPU" : " on the CPU"); post ("Training with " + engine + "...", {}); }
        else if (st == "epoch")
        {
            const int e = j["epoch"], n = j["epochs"]; const auto* b = j["best"].getArray(); progress = (double) e / juce::jmax (1, n);
            post ("Round " + juce::String (e) + " of " + juce::String (n) + ", about " + minutes ((double) j["left"]) + " left", b != nullptr && b->size() >= 2 ? "Best so far: full model " + quality ((double) b->getLast()) + ", lite model " + quality ((double) b->getFirst()) + ". " + engine + "." : juce::String());
        }
        else if (st == "export") post ("Saving...", {});
        else if (st == "compare") post ("Comparing the model with the amp...", {});
        else if (st == "done") { const juce::ScopedLock sl (lock); finished = true; report = juce::JSON::parse (juce::File (j["report"].toString())); result = juce::File (j["file"].toString()); next = "Saved " + result.getFileName(); nextDetail = "Full model " + quality ((double) j["esr_full"]) + ", lite model " + quality ((double) j["esr_lite"]) + ", measured on playing it wasn't trained on. Both are in the one file."; }
        else if (st == "error") post (j["message"].toString(), {}, true);
    }
    void timerCallback() override
    {
        bool f; { const juce::ScopedLock sl (lock); status = next.isEmpty() ? status : next; detail = nextDetail; failed = nextFailed; f = finished; }
        barValue = progress.load();
        if (! isThreadRunning()) { stopTimer(); const juce::ScopedLock sl (lock); status = next; detail = nextDetail; failed = nextFailed; next.clear(); nextFailed = false; enable (true); go.setButtonText ("Train"); bar.setVisible (false); reveal.setVisible (f); if (f && report["models"].isArray()) showSummary (report); }
        repaint();
    }

    theme::Look look; SolderProcessor& proc; juce::Label nameL { {}, "Name" }, whatL { {}, "Capture" }, lengthL { {}, "Training" }, folderL { {}, "Save in" }; juce::TextEditor name; juce::ComboBox what, length; juce::TextButton folder, go { "Train" }, reveal { "Show in Finder" }, again { "Train another" }, listen { "Compare with the circuit" }; NamSummary summary; juce::var report;
    double barValue = -1; juce::ProgressBar bar { barValue }; juce::Rectangle<int> statusArea, detailArea; juce::String status, detail, engine; bool failed = false; juce::File dest, result, log; std::unique_ptr<juce::FileChooser> chooser;
    juce::StringArray command; juce::ChildProcess child; juce::CriticalSection lock; juce::String next, nextDetail; bool nextFailed = false, finished = false; std::atomic<double> progress { -1 };
};
