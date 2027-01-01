// "Effects" page: a studio rack. The sound runs through the units from top to bottom; drag one to another place, take it out or put it back.
#pragma once
#include "CabPage.h"

/** The repeats on a time axis. Drag the first one to set the time. */
class DelayView : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit DelayView (SolderProcessor& p) : proc (p) { setTitle ("Repeats"); setTooltip ("Drag sideways to set the delay time"); }
    void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override;
private:
    float span() const; juce::Rectangle<float> plot() const; SolderProcessor& proc; bool dragging = false; float from = 0, scale = 2;
};

/** How the reverb dies away, or the loaded impulse response. */
class ReverbView : public juce::Component
{
public:
    explicit ReverbView (SolderProcessor& p) : proc (p) { setTitle ("Decay"); } void paint (juce::Graphics&) override; void refresh() { shape = proc.reverb.shape (300); repaint(); }
private:
    SolderProcessor& proc; std::vector<float> shape;
};

/** A knob with its name above and its value below, which can be typed. */
class KnobSetting : public juce::Component
{
public:
    KnobSetting (SolderProcessor&, const juce::String& id, const juce::String& name, const juce::String& unit, const juce::String& tip = {}); void resized() override; void paint (juce::Graphics&) override;
    juce::Slider knob { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
private:
    juce::String name; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> link;
};

/** One unit: a faceplate with ears, screwed to the rack. Drag it by any bare spot. */
class RackUnit : public juce::Component
{
public:
    RackUnit (SolderProcessor&, int effect, const juce::String& name, juce::Colour); void paint (juce::Graphics&) override; void paintOverChildren (juce::Graphics&) override; void resized() override;
    void mouseDown (const juce::MouseEvent& e) override { if (onDrag) onDrag (*this, e, 0); } void mouseDrag (const juce::MouseEvent& e) override { if (onDrag) onDrag (*this, e, 1); } void mouseUp (const juce::MouseEvent& e) override { if (onDrag) onDrag (*this, e, 2); }
    virtual void follow() {} virtual void refresh() {} virtual void layout (juce::Rectangle<int> panel) = 0; virtual void face (juce::Graphics&) {}
    const int effect; const juce::String name; bool lifted = false; std::function<void (RackUnit&, const juce::MouseEvent&, int)> onDrag; std::function<void (int, int)> onMove; std::function<void (int)> onRemove;      // onMove: effect, and -1 up or 1 down
    juce::ArrowButton up { "Move up", 0.75f, theme::chalkDim }, down { "Move down", 0.25f, theme::chalkDim }; static constexpr int ear = 44;
protected:
    struct Lamp : juce::Button { Lamp() : juce::Button ("In") { setClickingTogglesState (true); } void paintButton (juce::Graphics&, bool, bool) override; };
    struct Cross : juce::Button { Cross() : juce::Button ("Remove") {} void paintButton (juce::Graphics&, bool, bool) override; };
    SolderProcessor& proc; const juce::Colour colour; Lamp in; Cross remove; juce::AudioProcessorValueTreeState::ButtonAttachment inA;
};

class EffectsPage : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit EffectsPage (SolderProcessor&); ~EffectsPage() override; void refresh(); void paint (juce::Graphics&) override; void paintOverChildren (juce::Graphics&) override; void resized() override;
    void loadIR (const juce::File&); void tap (juce::uint32 milliseconds);        // one press of the Tap button
    std::function<void (int, juce::Component*)> onMenu; std::function<void (int)> onEdit, onRemove; std::function<void (int, int)> onChoose;       // of a unit that is a circuit: other circuits, its schematic, take it out, and the circuit with this number from the ones that fit in it
    RackUnit& unit (int effect) { return *units[(size_t) effect]; }
    void choosePlugin (juce::Component& from, int effect = -1);      // shows what is installed. effect: the unit it goes into, or none yet
    void usePlugin (const juce::File&, int effect = -1);              // asks which, if there are several in the file
    void tell (const juce::Result& r) { message = r.failed() ? r.getErrorMessage() : juce::String(); refresh(); repaint(); }
    void drag (RackUnit&, int distance, bool drop);          // as with the mouse, in pixels from where it stood
    bool isInterestedInFileDrag (const juce::StringArray& f) override { return f.size() == 1 && juce::File (f[0]).hasFileExtension ("wav;aif;aiff;flac"); } void filesDropped (const juce::StringArray& f, int, int) override { over = false; loadIR (juce::File (f[0])); repaint(); }
    void fileDragEnter (const juce::StringArray&, int, int) override { over = true; repaint(); } void fileDragExit (const juce::StringArray&) override { over = false; repaint(); }
private:
    struct Rack : juce::Component { explicit Rack (EffectsPage& p) : page (p) {} void paint (juce::Graphics&) override; EffectsPage& page; };
    void timerCallback() override; void place (bool glide); juce::Rectangle<int> spot (int position) const;
    SolderProcessor& proc; Rack rack; juce::Viewport scroll; juce::ComponentAnimator glider; std::array<std::unique_ptr<RackUnit>, (size_t) SolderProcessor::numEffects> units; juce::TextButton add[SolderProcessor::numEffects]; juce::Rectangle<int> blank;
    std::vector<int> shown; RackUnit* held = nullptr; int heldFrom = 0, grab = 0, dropAt = 0, height = 172; juce::String message; bool over = false; std::unique_ptr<juce::FileChooser> chooser;
};
