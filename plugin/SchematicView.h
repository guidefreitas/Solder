// The drawing board: view and edit the circuit directly on the schematic.
#pragma once
#include "PluginProcessor.h"
#include "Theme.h"

/** Draws a part's symbol; shared by the board and the palette. */
void drawPartSymbol (juce::Graphics&, const solder::Part&, juce::Point<float> origin, float unit, juce::Colour, float thickness);

class SchematicView : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit SchematicView (SolderProcessor&);

    void schematicChanged (bool newAmp);
    /** Catches up when the circuit was changed somewhere else: the Parts page, undo, or the host restoring a session. */
    void sync();
    void zoomToFit();
    bool showsEverything() const;
    void zoomBy (float factor, juce::Point<float> about);
    void beginPlacing (solder::PartType);
    void setWireTool (bool);
    bool wireTool() const { return tool == Tool::wire; }
    void selectPart (int index, bool centre);
    /** Brings the part of the drawing that a ready-made mod changes into view. */
    void showMod (const solder::Mod&, const solder::Schematic& original);
    void selectNet (int net);
    void selectWire (int index);
    int selectedPart() const { return selParts.size() == 1 && selWires.empty() ? *selParts.begin() : -1; }
    int selectedNet() const { return netSel; }
    bool showVoltages = true;

    void rotateSelection(); void flipSelection(); void deleteSelection(); void copySelection(); void paste(); void selectAll();
    std::function<void()> onSelection, onToolChange;
    /** Applies a change to the processor (with undo). */
    void commit (const solder::Schematic&);
    const solder::Netlist& netlist() const { return nets; }

    void paint (juce::Graphics&) override;
    void resized() override { if (needFit && getWidth() > 0) zoomToFit(); }   // keeps fitting until the user pans or zooms
    void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override; void mouseMove (const juce::MouseEvent&) override; void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override; void mouseMagnify (const juce::MouseEvent&, float) override;
    bool keyPressed (const juce::KeyPress&) override;
    void focusGained (FocusChangeType) override { repaint(); }

private:
    enum class Tool { select, wire, place };
    enum class Drag { none, pan, move, box };
    void timerCallback() override;
    juce::Point<float> toScreen (float x, float y) const { return { x * unit + off.x, y * unit + off.y }; }
    solder::Point toGrid (juce::Point<float> p) const { return { juce::roundToInt ((p.x - off.x) / unit), juce::roundToInt ((p.y - off.y) / unit) }; }
    juce::Rectangle<float> partBounds (const solder::Part&) const;            // grid units
    int partAt (juce::Point<float>) const; int wireAt (juce::Point<float>) const;
    bool isConnectionPoint (solder::Point) const;
    solder::Schematic moved (int dx, int dy, std::set<int>& wires) const;     // wires: where the selected wires end up in the new list
    static void tidy (solder::Schematic&, std::set<int>& selected);
    void setTool (Tool);
    void updateNets(); void updateMarks();
    juce::Rectangle<float> boundsOf (const std::vector<solder::Part>&) const;       // grid units

    SolderProcessor& proc;
    solder::Schematic sch; solder::Netlist nets;
    struct Marks { std::map<int, juce::String> parts; std::vector<solder::Part> gone; std::set<int> wires; std::vector<solder::Wire> cut; } marks;       // what ready-made mods changed
    std::vector<std::pair<int, juce::Point<float>>> readouts;                 // net -> label position (grid units)
    std::set<int> selParts, selWires; int netSel = -1;
    Tool tool = Tool::select; Drag drag = Drag::none;
    juce::Point<float> off { 40, 40 }, panStart, offStart, boxStart, boxEnd, mouse; float unit = 9; bool needFit = true;
    solder::Point grabbed, lastDelta; solder::Schematic preview; std::set<int> previewWires; bool previewing = false; int drawing = -1;
    std::vector<solder::Point> wirePts; bool wireVerticalFirst = false;
    solder::Part placing;
    static solder::Schematic clipboard;
};
