// Rigs: the whole sound under one name. The amp and pedals with their knobs, the cabinet, mics, room, equalizer and every other
// setting of the project, except those that belong to the player's own set-up (see RigPreset::leavesAlone).
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "../core/Schematic.h"

/** One rig, as listed. Its settings stay in xml until it's played.
    Two kinds of file share the ending .solderrig: the ready-made ones name an amp and pedals of Solder's own and only the settings that
    differ from the defaults, a saved one holds the complete state, circuits included, so it sounds the same wherever it's opened. */
struct RigPreset
{
    juce::String name, group, about, amp, pedals; juce::StringArray standIns;       // standIns: where Solder only has something close to the real gear
    juce::File file;                                             // none: ready-made
    std::shared_ptr<const juce::XmlElement> xml;

    bool readyMade() const { return file == juce::File(); }
    juce::String id() const;                                   // what favorites remember
    bool matches (const juce::String& search) const;             // every word, anywhere in what the list and the page say about it

    static const juce::StringArray& groups();
    static constexpr const char* ending = "solderrig";
    /** Parameters a rig neither saves nor changes: levels set for this guitar and these speakers, what this computer can take, and the power line. */
    static bool leavesAlone (const juce::String& parameterId);

    static juce::Result parse (const juce::String& text, RigPreset&);
    static juce::Result read (const juce::File&, RigPreset&);
    /** What restoreState() takes, for either kind. Fails without side effects when something in it doesn't exist. */
    juce::Result state (juce::AudioProcessorValueTreeState&, juce::ValueTree&) const;
};

/** The ready-made rigs, the ones saved on this computer, and which of them are favorites. */
class RigLibrary
{
public:
    static const std::vector<RigPreset>& readyMade();
    static juce::File& folder();                                 // where saved rigs go
    static juce::File& favoritesFile();
    /** Ready-made first, then the player's own by name. */
    std::vector<RigPreset> all() const { auto v = readyMade(); v.insert (v.end(), own.begin(), own.end()); return v; }
    const std::vector<RigPreset>& saved() const { return own; }
    void forget (const juce::File&); bool refresh();                                              // looks at the folder and the favorites again; true if something changed
    bool isFavorite (const RigPreset& r) const { return favorites.contains (r.id()); }
    void setFavorite (const RigPreset&, bool);
    void renamed (const RigPreset& before, const RigPreset& after) { if (isFavorite (before)) { setFavorite (before, false); setFavorite (after, true); } }
    static juce::File fileFor (const juce::String& name) { return folder().getChildFile (juce::File::createLegalFileName (name.trim()) + "." + RigPreset::ending); }
private:
    std::vector<RigPreset> own; std::vector<std::pair<juce::File, juce::Time>> seen; juce::StringArray favorites;
};
