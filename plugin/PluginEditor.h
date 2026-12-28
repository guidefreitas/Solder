#pragma once
#include "Panels.h"
#include "WaveScope.h"
#include "WearPage.h"
#include "NamPage.h"

class SolderEditor : public juce::AudioProcessorEditor, private juce::ChangeListener, private juce::Timer, public juce::FileDragAndDropTarget
{
public:
    explicit SolderEditor (SolderProcessor&);
    ~SolderEditor() override;
    void paint (juce::Graphics&) override; void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    bool isInterestedInFileDrag (const juce::StringArray& f) override { return f.size() == 1 && f[0].endsWithIgnoreCase (".solder"); }
    void filesDropped (const juce::StringArray& f, int, int) override { openAmp (juce::File (f[0])); }
    void showPage (int);                    // 0 amp, 1 circuit, 2 parts, 3 cabinet, 4 NAM
    void ampMenu(); void save (bool as);
    SchematicView& schematicView() { return view; }
    WaveScope& scopeView() { return waveScope; } WearPage& wearPage() { return wear; } NamPage& namPage() { return nam; }
    void showScope (bool);                  // input/output scope along the bottom, on every page
private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override; void timerCallback() override; void openAmp (const juce::File&); void loadSchematic (const solder::Schematic&, bool isNew); void stepAmp (int); void message (const juce::String&, bool isError); void exportSpiceFile(); void confirmDiscard (std::function<void()>);
    theme::Look look; SolderProcessor& proc; juce::TooltipWindow tips { this, 600 };
    juce::TextButton tabs[5], listenB[3], scopeButton { "Scope" }, ampButton, saveButton { "Save" }, prev { "<" }, next { ">" };
    juce::Slider inK, outK; juce::Label inL, outL; juce::AudioProcessorValueTreeState::SliderAttachment inA, outA; juce::ComboBox quality; std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> qA;
    AmpPage amp; juce::Component circuit; SchematicView view; Palette palette; Inspector inspector; PartsTable parts; ScopeView scope; CabPage cab; WaveScope waveScope; WearPage wear; NamPage nam;
    juce::TextButton tWire { "Wire" }, tUndo { "Undo" }, tRedo { "Redo" }, tFit { "Fit" }, tVolts { "Voltages" }, sideTabs[2]; juce::TextEditor problems;
    int page = 0, side = 0; juce::String status; bool statusError = false; int statusTicks = 0; float inLevel = 0, outLevel = 0; std::unique_ptr<juce::FileChooser> chooser; std::string lastTitle; juce::Rectangle<int> meterIn, meterOut, statusArea; bool wasBuilding = false;
};
