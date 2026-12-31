#include "NamPage.h"

NamPage::NamPage (SolderProcessor& p) : proc (p)
{
    const char* n[] = { "Circuit", "NAM", "Difference" }; const char* tips[] = { "The live circuit", "The model, at the same loudness", "Only what the model gets wrong: the circuit minus the model" };
    for (int i = 0; i < 3; ++i) { which[i].setButtonText (n[i]); which[i].setTooltip (tips[i]); which[i].onClick = [this, i] { setListen (i); }; addAndMakeVisible (which[i]); }
    open.onClick = [this] { chooser = std::make_unique<juce::FileChooser> ("Load a NAM model", SolderProcessor::userFolder (CircuitSlot::ampKind).getChildFile ("NAM"), "*.nam"); chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (auto& c) { if (c.getResult().existsAsFile()) load (c.getResult()); }); };
    part.addItemList ({ "Stands in for the amp", "Stands in for the pedals", "Stands in for pedals and amp" }, 1); part.setTitle ("What the model replaces"); part.setTooltip ("Which part of the chain this model was made from. It's read from the file when the file says."); part.onChange = [this] { proc.nam.region = juce::jlimit (0, 2, part.getSelectedId() - 1); }; addAndMakeVisible (part);
    remove.onClick = [this] { proc.nam.clear(); error.clear(); refresh(); if (onChange) onChange(); }; lite.onClick = [this] { proc.nam.setLite (lite.getToggleState()); refresh(); }; lite.setTooltip ("A2 files hold two networks. The lite one is what small pedals run.");
    for (auto* c : std::initializer_list<juce::Component*> { &open, &remove, &lite }) addAndMakeVisible (c); refresh(); startTimerHz (6);
}
void NamPage::load (const juce::File& f) { const auto r = proc.nam.load (f); error = r.failed() ? r.getErrorMessage() : juce::String(); refresh(); if (onChange) onChange(); }
void NamPage::setListen (int i) { if (! proc.nam.loaded() || (i == 2 && proc.nam.converting())) return; proc.nam.listen = i; refresh(); if (onChange) onChange(); }
void NamPage::refresh() { const bool l = proc.nam.loaded(); for (int i = 0; i < 3; ++i) { which[i].setEnabled (l && (i < 2 || ! proc.nam.converting())); which[i].setToggleState (l && proc.nam.listen.load() == i, juce::dontSendNotification); } remove.setVisible (l); lite.setVisible (l && proc.nam.info.sizes); part.setVisible (l); part.setSelectedId (proc.nam.region.load() + 1, juce::dontSendNotification); lite.setToggleState (proc.nam.isLite(), juce::dontSendNotification); repaint(); }
void NamPage::timerCallback() { if (isShowing()) { if (which[2].isEnabled() == proc.nam.converting() && proc.nam.loaded()) refresh(); shownError = proc.nam.liveError.load(); repaint (liveArea); } }
void NamPage::resized()
{
    auto r = getLocalBounds().reduced (40, 28); r = r.withSizeKeepingCentre (juce::jmin (760, r.getWidth()), r.getHeight()); r.removeFromTop (58); auto b = r.removeFromTop (34); open.setBounds (b.removeFromLeft (170)); b.removeFromLeft (10); remove.setBounds (b.removeFromLeft (90)); b.removeFromLeft (10); part.setBounds (b.removeFromLeft (220)); b.removeFromLeft (16); lite.setBounds (b.removeFromLeft (180));
    r.removeFromTop (16); infoArea = r.removeFromTop (76); r.removeFromTop (18); auto s = r.removeFromTop (56); const int w = (s.getWidth() - 16) / 3; for (auto& k : which) { k.setBounds (s.removeFromLeft (w)); s.removeFromLeft (8); } r.removeFromTop (16); liveArea = r.removeFromTop (110);
}
void NamPage::paint (juce::Graphics& g)
{
    g.fillAll (theme::enamel); auto r = getLocalBounds().reduced (40, 28); r = r.withSizeKeepingCentre (juce::jmin (760, r.getWidth()), r.getHeight()); auto& n = proc.nam; auto& i = n.info;
    g.setColour (theme::chalk); g.setFont (theme::font (20, 600)); g.drawText ("Compare with a NAM model", r.removeFromTop (28), juce::Justification::centredLeft); g.setColour (theme::chalkDim); g.setFont (theme::font (15)); g.drawText ("Load one you trained here, or any other, and flip between it and the live circuit while you play.", r.removeFromTop (22), juce::Justification::centredLeft, true);
    auto a = infoArea;
    if (error.isNotEmpty()) { g.setColour (juce::Colour (0xffff8f72)); g.drawFittedText (error, a, juce::Justification::topLeft, 3); }
    else if (! n.loaded()) g.drawText ("No model loaded. You can also drop a .nam file here.", a.removeFromTop (24), juce::Justification::centredLeft);
    else
    {
        g.setColour (theme::chalk); g.setFont (theme::font (17, 600)); g.drawText (i.name, a.removeFromTop (26), juce::Justification::centredLeft, true); g.setColour (theme::chalkDim); g.setFont (theme::font (14.5f));
        juce::StringArray t { i.architecture + (i.sizes ? juce::String (n.isLite() ? ", lite network" : ", full network") : juce::String()), juce::String (i.sampleRate / 1000, 1) + " kHz" }; if (i.gear.isNotEmpty() && i.gear != i.name) t.add (i.gear); if (i.hasCab) t.add ("cabinet included"); if (i.esr >= 0) t.add ("trained to " + juce::String (100 * i.esr, 2) + "% error"); g.drawText (t.joinIntoString ("   "), a.removeFromTop (22), juce::Justification::centredLeft, true);
        juce::String c = i.hasInput ? "Input level is calibrated, so it breaks up where it should." : "This file doesn't say what input level it expects. If it breaks up too early or late, adjust Input.";  g.drawText (c, a.removeFromTop (22), juce::Justification::centredLeft, true);
    }
    if (! n.loaded()) return; auto l = liveArea; g.setColour (theme::chalkDim); g.setFont (theme::font (14.5f));
    if (n.converting()) { g.setColour (theme::chalk); g.setFont (theme::font (17, 600)); g.drawText ("Audio is running at " + juce::String (proc.getSampleRate() / 1000, 1) + " kHz", l.removeFromTop (26), juce::Justification::centredLeft); g.setColour (theme::chalkDim); g.setFont (theme::font (14.5f)); g.drawFittedText ("You can switch between circuit and NAM. To measure or hear the difference, set the audio device to " + juce::String (i.sampleRate / 1000, 1) + " kHz, the model's own rate.", l.removeFromTop (44), juce::Justification::topLeft, 2); return; }
    const float e = n.liveError.load(); g.setColour (theme::chalk); g.setFont (theme::font (17, 600)); const bool lonely = n.region.load() != NamPlayer::ampOnly && ! proc.anyPedalOn(); g.drawText (lonely ? juce::String ("Switch on the pedal this model was made from to compare them") : e < 0 ? juce::String ("Play something to compare them") : "They differ by " + juce::String (100 * e, e < 0.1f ? 2 : 1) + "% right now", l.removeFromTop (26), juce::Justification::centredLeft);
    g.setColour (theme::chalkDim); g.setFont (theme::font (14.5f)); if (e >= 0) g.drawText ("Volume matched automatically (" + juce::String (juce::Decibels::gainToDecibels (n.gain (NamPlayer::model)), 1) + " dB). The model uses " + juce::String (100 * n.cpu(), 1) + "% of a core.", l.removeFromTop (22), juce::Justification::centredLeft);
    g.drawFittedText (e > 0.5f && ! lonely ? "A difference this large usually means the model is of another circuit, or of other knob settings." : "Difference plays only the error, at its true level. If you can barely hear it next to the amp, the model is close. Press B anywhere to switch between circuit and NAM.", l.removeFromTop (44), juce::Justification::topLeft, 2);
    if (over) { g.setColour (theme::blue); g.drawRect (getLocalBounds(), 2); }
}
