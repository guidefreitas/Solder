#pragma once
#include "SchematicView.h"

/** Part palette, grouped, with symbols. */
class Palette : public juce::Component
{
public:
    explicit Palette (std::function<void (solder::PartType)>);
    ~Palette() override;
    void resized() override;
private:
    struct Item; struct Content; std::unique_ptr<Content> content; juce::Viewport vp;
};

/** Properties of whatever is selected: a part, a wire (net + scope), or the amp itself. */
class Inspector : public juce::Component, private juce::Timer
{
public:
    Inspector (SolderProcessor&, SchematicView&);
    ~Inspector() override;
    void refresh();
    void paint (juce::Graphics&) override; void resized() override;
private:
    struct Row { std::unique_ptr<juce::Label> label; std::unique_ptr<juce::Component> field; std::string key; juce::String unit; int height = 26; };
    void timerCallback() override; void applyField (const std::string& key, const juce::String& text); void rename (const juce::String&);
    void addText (const juce::String& label, const std::string& key, const juce::String& value, const juce::String& unit, int height = 26, bool multi = false);
    void addChoice (const juce::String& label, const std::string& key, const juce::StringArray&, const juce::String& value);
    SolderProcessor& proc; SchematicView& view;
    std::vector<Row> rows; juce::Viewport vp; juce::Component body;
    juce::String heading, sub, help; std::vector<juce::String> readings; float meter = -1, readingsY = 0; std::string shownKey;
    juce::TextButton rot { "Rotate" }, flip { "Flip" }, del { "Delete" };
};

/** Every part in a table with editable values: the quick way to enter or check a parts list. */
class PartsTable : public juce::Component, private juce::TableListBoxModel
{
public:
    PartsTable (SolderProcessor&, SchematicView&); ~PartsTable() override;
    void refresh(); void resized() override;
private:
    int getNumRows() override { return (int) order.size(); }
    void paintRowBackground (juce::Graphics&, int, int, int, bool) override; void paintCell (juce::Graphics&, int, int, int, int, bool) override;
    juce::Component* refreshComponentForCell (int, int, bool, juce::Component*) override; void selectedRowsChanged (int) override;
    void setValue (int row, const juce::String&);
    SolderProcessor& proc; SchematicView& view; juce::TableListBox table; std::vector<int> order; bool internal = false;
    friend struct ValueCell;
};

class ScopeView : public juce::Component, private juce::Timer
{
public:
    ScopeView (SolderProcessor&, SchematicView&); void paint (juce::Graphics&) override;
private:
    void timerCallback() override { if (isShowing()) repaint(); }
    SolderProcessor& proc; SchematicView& view;
};

/** Front of the amp: panel controls for the loaded circuit plus live tube readings. */
class AmpPage : public juce::Component, private juce::Timer
{
public:
    explicit AmpPage (SolderProcessor&);
    void rebuild(); void paint (juce::Graphics&) override; void resized() override;
    std::function<void()> onEdit;           // the Circuit button
private:
    void timerCallback() override;
    juce::TextButton circuit { "Circuit" };
    struct Control { std::unique_ptr<juce::Slider> knob; std::unique_ptr<juce::ToggleButton> toggle; std::unique_ptr<juce::SliderParameterAttachment> ka; std::unique_ptr<juce::ParameterAttachment> ta; juce::String name; bool isSwitch = false; };
    SolderProcessor& proc; std::vector<Control> controls; juce::Rectangle<int> panel, cloth; juce::Image clothTexture; juce::String signature;
};

class CabPage : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit CabPage (SolderProcessor&);
    void refresh(); void paint (juce::Graphics&) override; void resized() override;
    bool isInterestedInFileDrag (const juce::StringArray&) override; void filesDropped (const juce::StringArray&, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { over = true; repaint(); } void fileDragExit (const juce::StringArray&) override { over = false; repaint(); }
private:
    void timerCallback() override {} void load (const juce::File&);
    SolderProcessor& proc; juce::ToggleButton on { "Cabinet on" }; juce::ComboBox pick; juce::TextButton open { "Load impulse response..." };
    juce::Slider level, low, high; juce::Label levelL, lowL, highL; juce::AudioProcessorValueTreeState::ButtonAttachment onA; juce::AudioProcessorValueTreeState::SliderAttachment lA, loA, hiA;
    std::unique_ptr<juce::FileChooser> chooser; std::vector<juce::Point<float>> curve; juce::Rectangle<int> plot; juce::String error; bool over = false;
};
