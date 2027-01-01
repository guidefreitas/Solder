#pragma once
#include "Panels.h"
#include "ModsPanel.h"
#include "WaveScope.h"
#include "WearPage.h"
#include "NamPage.h"
#include "PedalsPage.h"
#include "GuitarPage.h"
#include "CabPage.h"
#include "EqPage.h"
#include "RigsPage.h"
#include "EffectsPage.h"
#include "TunerPage.h"
#include "AiPage.h"

/** How close the slowest recent audio block came to its deadline, and how often the sound dropped out. Click to start counting again. */
class LoadView : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit LoadView (SolderProcessor& p) : proc (p) { setTitle ("Load"); }
    void refresh(); void paint (juce::Graphics&) override; void mouseUp (const juce::MouseEvent&) override { proc.clearDropouts(); refresh(); }
private:
    SolderProcessor& proc; int percent = 0, lost = 0;
};

class SolderEditor : public juce::AudioProcessorEditor, private juce::ChangeListener, private juce::Timer, public juce::FileDragAndDropTarget
{
public:
    explicit SolderEditor (SolderProcessor&);
    ~SolderEditor() override;
    void paint (juce::Graphics&) override; void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    bool isInterestedInFileDrag (const juce::StringArray& f) override { return f.size() == 1 && (f[0].endsWithIgnoreCase (".solder") || f[0].endsWithIgnoreCase (juce::String (".") + RigPreset::ending)); }
    void filesDropped (const juce::StringArray& f, int, int) override { openFile (juce::File (f[0])); }
    enum Page { rigsPage, guitarPage, pedalsPage, ampPage, circuitPage, partsPage, cabPage, eqPage, effectsPage, namPageIndex, aiPage, numPages };
    void showPage (int);
    void openFile (const juce::File&);      // amp, pedal or rig: goes where it belongs
    void loadRig (const RigPreset&);              // asks first if a circuit has unsaved edits
    void loadPedal (int number, const solder::Schematic&, bool isNew);
    void focusOn (int slot);                // which circuit the Circuit and Parts pages show
    enum Side { details, partsList, modsSide }; void showSide (int);      // what's next to the schematic
    ModsPanel& modsPanel() { return mods; } SchematicView& schematicView() { return view; }
    WaveScope& scopeView() { return waveScope; } WearPage& wearPage() { return wear; } NamPage& namPage() { return nam; } PedalsPage& pedalPage() { return pedals; } GuitarPage& guitarPageView() { return guitar; } CabPage& cabPageView() { return cab; } EqPage& eqPageView() { return equalizer; } EffectsPage& effectsPageView() { return effects; } RigsPage& rigPage() { return rigs; } TunerPage& tunerPage() { return tuner; } AiPage& aiPageView() { return ai; }
    void showTuner (bool);                  // over whatever page is open; mutes the sound
    void showScope (bool);                  // input/output scope along the bottom, on every page
private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override; void timerCallback() override; void open (CircuitSlot&, const juce::File&); void put (CircuitSlot&, const solder::Schematic&, bool isNew); void step (int); void menu (CircuitSlot&, juce::Component*); void save (CircuitSlot&, bool as); CircuitSlot& target(); int homePage() const; void message (const juce::String&, bool isError); void exportSpiceFile (CircuitSlot&); void confirmDiscard (CircuitSlot&, std::function<void()>); void refreshFocus(); void confirmDiscardAll (std::function<void()>); void rigMenu(); void playDesigned (const solder::Schematic&, CircuitSlot::Kind);
    theme::Look look; SolderProcessor& proc; juce::TooltipWindow tips { this, 600 };
    juce::TextButton tabs[numPages], listenB[3], scopeButton { "Scope" }, tunerButton { "Tuner" }, ampButton, saveButton { "Save" }, prev { "<" }, next { ">" };
    juce::Slider inK, outK; juce::Label inL, outL; juce::AudioProcessorValueTreeState::SliderAttachment inA, outA; juce::ComboBox quality, mode; LoadView load; std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> qA;
    AmpPage amp; juce::Component circuit; SchematicView view; Palette palette; Inspector inspector; PartsTable parts; ModsPanel mods; ScopeView scope; CabPage cab; EqPage equalizer; EffectsPage effects; WaveScope waveScope; WearPage wear; NamPage nam; PedalsPage pedals; GuitarPage guitar; RigsPage rigs; TunerPage tuner; AiPage ai; juce::ComboBox focusC, focusP; juce::Component parts2;
    juce::TextButton tBack { "< Amp" }, tWire { "Wire" }, tUndo { "Undo" }, tRedo { "Redo" }, tFit { "Fit" }, tVolts { "Voltages" }, sideTabs[3]; juce::TextEditor problems;
    int page = ampPage, lastFocus = 0, side = 0; juce::String status; bool statusError = false; int statusTicks = 0; float inLevel = 0, outLevel = 0; std::unique_ptr<juce::FileChooser> chooser; std::string lastTitle; juce::Rectangle<int> meterIn, meterOut, statusArea; bool wasBuilding = false;
};
