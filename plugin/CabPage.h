#pragma once
#include "PluginProcessor.h"
#include "Theme.h"

/** A named setting on one line: label, bar with its value. */
class BarSetting : public juce::Component
{
public:
    BarSetting (SolderProcessor&, const juce::String& id, const juce::String& name, const juce::String& unit, const juce::String& tip = {});
    void resized() override; void paint (juce::Graphics&) override;
    juce::Slider bar { juce::Slider::LinearBar, juce::Slider::TextBoxLeft }; int labelWidth = 92;
private:
    juce::String name; juce::AudioProcessorValueTreeState::SliderAttachment link;
};
/** The same for a choice. */
class PickSetting : public juce::Component
{
public:
    PickSetting (SolderProcessor&, const juce::String& id, const juce::String& name); void resized() override { box.setBounds (getLocalBounds().withTrimmedLeft (labelWidth)); } void paint (juce::Graphics&) override; juce::ComboBox box; int labelWidth = 92;
private:
    juce::String name; std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> link;
};

/** Things on a drawing that can be dragged or moved with the arrow keys. */
class DragSheet : public juce::Component
{
public:
    DragSheet (SolderProcessor& p, const juce::String& title) : proc (p) { setTitle (title); setWantsKeyboardFocus (true); setMouseCursor (juce::MouseCursor::NormalCursor); }
    void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override; void mouseMove (const juce::MouseEvent&) override; bool keyPressed (const juce::KeyPress&) override; void focusGained (FocusChangeType) override { repaint(); } void focusLost (FocusChangeType) override { repaint(); }
    std::function<void (int)> onPick; int selected = 0;
protected:
    struct Handle { int item; juce::Point<float> at; float reach = 16; }; virtual std::vector<Handle> handles() = 0;       // items below 10 can be selected; 10 and up are their rotation grips
    virtual std::vector<juce::String> idsOf (int item) = 0; virtual void moveTo (int item, juce::Point<float>) = 0; virtual void nudge (int item, float dx, float dy) = 0;
    void put (const juce::String& id, double v);
    int hit (juce::Point<float>); SolderProcessor& proc; int dragging = -1; juce::Point<float> grab;
};

/** The cabinet from the front: drag the microphones across it. */
class FrontView : public DragSheet { public: using DragSheet::DragSheet; void paint (juce::Graphics&) override; private: float scale() const; juce::Point<float> toPage (double x, double y) const; std::vector<Handle> handles() override; std::vector<juce::String> idsOf (int) override; void moveTo (int, juce::Point<float>) override; void nudge (int, float, float) override; };
/** The cabinet from above: drag for distance, turn by the grip. The distance scale is stretched close to the cabinet. */
class TopView : public DragSheet { public: using DragSheet::DragSheet; void paint (juce::Graphics&) override; private: float scale() const, frontY() const; juce::Point<float> toPage (double x, double z) const; double distanceAt (float y) const; std::vector<Handle> handles() override; std::vector<juce::String> idsOf (int) override; void moveTo (int, juce::Point<float>) override; void nudge (int, float, float) override; };
/** Floor plan: drag the cabinet, the room microphone and, when listening in the room, yourself; turn by the nose. */
class RoomPlan : public DragSheet { public: using DragSheet::DragSheet; void paint (juce::Graphics&) override; static constexpr int you = 2; private: juce::Rectangle<float> floor() const; std::vector<Handle> handles() override; std::vector<juce::String> idsOf (int) override; void moveTo (int, juce::Point<float>) override; void nudge (int, float, float) override; };

class CabPage : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit CabPage (SolderProcessor&); ~CabPage() override { proc.cab.onNew = nullptr; }
    void refresh(); void paint (juce::Graphics&) override; void resized() override; void showRoom (bool);
    bool isInterestedInFileDrag (const juce::StringArray&) override; void filesDropped (const juce::StringArray&, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { over = true; repaint(); } void fileDragExit (const juce::StringArray&) override { over = false; repaint(); } void paintOverChildren (juce::Graphics&) override;
private:
    /** One mixer channel. */
    struct Strip : public juce::Component, public juce::SettableTooltipClient
    {
        Strip (SolderProcessor&, int index); void paint (juce::Graphics&) override; void resized() override; void tick();
        SolderProcessor& proc; int index; juce::ToggleButton on; juce::ComboBox type; juce::TextButton solo { "Solo" }, invert { "Invert" }; juce::Slider level { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight }, pan { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox };
        juce::AudioProcessorValueTreeState::ButtonAttachment onA, soloA, invertA; juce::AudioProcessorValueTreeState::SliderAttachment levelA, panA; std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> typeA; float meter = 0; juce::Rectangle<int> meterArea;
    };
    void timerCallback() override; void follow(); void load (const juce::File&); void pickIR(); void fillIR(); void drawResponse (juce::Graphics&, juce::Rectangle<int>); void drawRoomFacts (juce::Graphics&, juce::Rectangle<int>); void setCount (int); void pickMic (int); void exportMenu(); void exportIR (Cabinet::Export); void showListening();
    SolderProcessor& proc; bool room = false, over = false; juce::ToggleButton on { "Cabinet on" }; juce::TextButton tabs[2], listen[2], exporter { "Export IR..." }; int exportRate = 48000; juce::ComboBox preset; static constexpr int counts[] { 1, 2, 3, 4, 6, 8 }; juce::TextButton count[6];
    FrontView front; TopView above; RoomPlan plan; std::vector<std::unique_ptr<juce::Component>> cabSettings, roomSettings, micSettings[2], youSettings; std::vector<std::unique_ptr<Strip>> strips; juce::ToggleButton align { "Line up in time" }, traps { "Corner bass traps" }, stereo { "Stereo pair" };
    juce::Slider level { juce::Slider::LinearBar, juce::Slider::TextBoxLeft }, low { juce::Slider::LinearBar, juce::Slider::TextBoxLeft }, high { juce::Slider::LinearBar, juce::Slider::TextBoxLeft }; juce::AudioProcessorValueTreeState::ButtonAttachment onA, alignA, trapsA, stereoA; juce::AudioProcessorValueTreeState::SliderAttachment lA, loA, hiA;
    std::unique_ptr<juce::FileChooser> chooser; juce::Rectangle<int> plot, countRow, micHead, cabHead, roomHead, master, note, youArea; Cabinet::Shown shown; CabSettings last; juce::String message; bool isError = false; int mic = 0; bool inRoom = false;
};
