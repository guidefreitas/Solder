#include "Rigs.h"
#include "PluginProcessor.h"
#include <BinaryData.h>
using namespace solder;

const juce::StringArray& RigPreset::groups() { static const juce::StringArray g { "Clean", "Crunch", "High gain", "Lead" }; return g; }
bool RigPreset::leavesAlone (const juce::String& id) { static const juce::StringArray own { "input", "output", "autoLevel", "quality", "splitSim", "bypass", "guitar", "myPickup", "myCable", "myInput", "lineVoltage", "lineFrequency" }; return own.contains (id); }

juce::String RigPreset::id() const { return readyMade() ? "ready-made/" + name : file.getParentDirectory() == RigLibrary::folder() ? "own/" + file.getFileName() : "file/" + file.getFullPathName(); }

bool RigPreset::matches (const juce::String& search) const
{
    const auto text = name + " " + group + " " + amp + " " + pedals + " " + about; for (auto& w : juce::StringArray::fromTokens (search, " ", "")) if (w.isNotEmpty() && ! text.containsIgnoreCase (w)) return false; return true;
}

juce::Result RigPreset::parse (const juce::String& text, RigPreset& r)
{
    auto x = juce::parseXML (text); if (x == nullptr || ! x->hasTagName ("rig")) return juce::Result::fail ("isn't a Solder rig.");
    if (x->getIntAttribute ("version", 1) > 1) return juce::Result::fail ("was saved by a newer version of Solder.");
    r.name = x->getStringAttribute ("name").trim(); r.group = x->getStringAttribute ("group"); if (! groups().contains (r.group)) r.group = groups()[1];
    r.about = x->getChildElementAllSubText ("about", {}).trim(); r.standIns.clear(); for (auto* s : x->getChildWithTagNameIterator ("standin")) r.standIns.add (s->getAllSubText().trim());
    if (auto* a = x->getChildByName ("amp")) r.amp = a->getStringAttribute ("name"); juce::StringArray p; for (auto* q : x->getChildWithTagNameIterator ("pedal")) p.add (q->getStringAttribute ("name")); r.pedals = p.joinIntoString (", ");
    r.xml = std::move (x); return juce::Result::ok();
}

juce::Result RigPreset::read (const juce::File& f, RigPreset& r)
{
    if (f.getSize() > 64 * 1024 * 1024) return juce::Result::fail (f.getFileName() + " is too big to be a Solder rig.");
    if (const auto e = parse (f.loadFileAsString(), r); e.failed()) return juce::Result::fail (f.getFileName() + " " + e.getErrorMessage());
    if (r.name.isEmpty()) r.name = f.getFileNameWithoutExtension(); r.file = f; return juce::Result::ok();
}

// ------------------------------------------------------------------------------------------- Playing one
/** "Volume 1=7, Lead=on": knobs from 0 to 10, switches on or off, rotary switches by position. */
static juce::Result setPanel (Schematic& s, const juce::String& settings)
{
    for (auto& item : juce::StringArray::fromTokens (settings, ",", ""))
    {
        if (item.trim().isEmpty()) continue; const auto name = item.upToFirstOccurrenceOf ("=", false, false).trim(), text = item.fromFirstOccurrenceOf ("=", false, false).trim(); bool found = false;
        for (auto& p : s.parts)
        {
            if (! isPanelControl (p.type) || juce::String::fromUTF8 (p.get ("knob").c_str()) != name) continue; found = true;
            if (p.type == PartType::Pot) p.params["set"] = juce::String (juce::jlimit (0.0, 10.0, text.getDoubleValue()), 2).toStdString();
            else if (p.type == PartType::Rotary) p.params["set"] = text.toStdString(); else if (SwitchSetting (p).steps > 2) p.params["pos"] = text.toStdString();
            else p.params["set"] = ((text == "on") != (p.get ("on") == "open")) ? "closed" : "open";
        }
        if (! found) return juce::Result::fail (juce::String::fromUTF8 (s.title.c_str()) + " has no control called " + name + ".");
    }
    return juce::Result::ok();
}

juce::Result RigPreset::state (juce::AudioProcessorValueTreeState& params, juce::ValueTree& t) const
{
    if (xml == nullptr) return juce::Result::fail ("There's nothing in this rig."); const auto type = params.state.getType(); std::string err;
    if (auto* saved = xml->getChildByName (type.toString()))
    {
        auto v = juce::ValueTree::fromXml (*saved); Schematic s; if (! Schematic::fromText (v["amp"].toString().toStdString(), s, err)) return juce::Result::fail (name + ": " + juce::String (err));
        for (int i = 1; i <= SolderProcessor::numPedals; ++i) if (const auto p = v[juce::Identifier ("pedal" + juce::String (i))].toString(); p.isNotEmpty() && ! Schematic::fromText (p.toStdString(), s, err)) return juce::Result::fail (name + ": " + juce::String (err));
        t = v; return juce::Result::ok();
    }

    juce::ValueTree v (type); juce::Result bad = juce::Result::ok();
    auto set = [&] (const juce::String& id, float x) { if (params.getParameter (id) == nullptr) { bad = juce::Result::fail ("There's no setting called " + id + "."); return; } auto c = v.getChildWithProperty ("id", id); if (! c.isValid()) { c = juce::ValueTree ("PARAM"); c.setProperty ("id", id, nullptr); v.appendChild (c, nullptr); } c.setProperty ("value", x, nullptr); };
    auto circuit = [&] (const juce::XmlElement& x, const std::vector<SolderProcessor::Factory>& from, const juce::String& key)
    {
        const auto wanted = x.getStringAttribute ("name"); for (auto& f : from) if (f.name == wanted) { auto s = f.amp; if (const auto r = setPanel (s, x.getStringAttribute ("settings")); r.failed()) bad = r; v.setProperty (key, juce::String::fromUTF8 (s.toText().c_str()), nullptr); return; }
        bad = juce::Result::fail ("Solder has no " + juce::String (key == "amp" ? "amp" : "pedal") + " called " + wanted + ".");
    };
    auto* a = xml->getChildByName ("amp"); if (a == nullptr) return juce::Result::fail (name + " has no amp."); circuit (*a, SolderProcessor::factoryAmps(), "amp");
    int n = 0; for (auto* p : xml->getChildWithTagNameIterator ("pedal")) { if (n == SolderProcessor::numPedals) return juce::Result::fail (name + " has too many pedals."); const juce::String key = "pedal" + juce::String (++n); circuit (*p, SolderProcessor::factoryPedals(), key); set (key + "on", p->getStringAttribute ("on", "yes") == "no" ? 0.0f : 1.0f); }

    const CabinetPreset* box = nullptr; const auto wanted = xml->getStringAttribute ("cabinet"); for (auto& c : cabinetPresets()) if (wanted == c.name) box = &c; if (box == nullptr) return juce::Result::fail ("Solder has no cabinet called " + wanted + ".");
    const auto c = box->spec.fitted(); set ("cabSpeaker", (float) c.speaker); set ("cabCount", (float) c.count); set ("cabWidth", (float) c.width * 100); set ("cabHeight", (float) c.height * 100); set ("cabDepth", (float) c.depth * 100); set ("cabOpen", (float) c.open * 100);
    set ("cabLevel", (float) xml->getDoubleAttribute ("level"));
    // Close mics, placed from the middle of one of the speakers
    for (const juce::String k : { "A", "B" })
    {
        const auto* m = xml->getChildByAttribute ("strip", k); const juce::String d = "mic" + k; set (d + "on", m != nullptr ? 1.0f : 0.0f); if (m == nullptr) continue;
        int model = -1; for (size_t i = 0; i < micModels().size(); ++i) if (m->getStringAttribute ("name") == micModels()[i].name) model = (int) i; if (model < 0) return juce::Result::fail ("Solder has no microphone called " + m->getStringAttribute ("name") + ".");
        const auto at = c.speakers(); const auto& s = at[(size_t) juce::jlimit (0, (int) at.size() - 1, m->getIntAttribute ("speaker", 1) - 1)];
        set (d + "type", (float) model); set (d + "x", (float) (s.x * 100 + m->getDoubleAttribute ("off"))); set (d + "y", (float) (s.y * 100)); set (d + "dist", (float) m->getDoubleAttribute ("distance", 3)); set (d + "angle", (float) m->getDoubleAttribute ("angle"));
        set (d + "level", (float) m->getDoubleAttribute ("level")); set (d + "pan", (float) m->getDoubleAttribute ("pan"));
    }
    // Anything else, by parameter
    for (auto* s : xml->getChildWithTagNameIterator ("settings")) for (auto& item : juce::StringArray::fromTokens (s->getAllSubText(), ",", "")) if (item.trim().isNotEmpty()) set (item.upToFirstOccurrenceOf ("=", false, false).trim(), item.fromFirstOccurrenceOf ("=", false, false).getFloatValue());
    if (bad.wasOk()) t = v; return bad;
}

// ------------------------------------------------------------------------------------------- Library
const std::vector<RigPreset>& RigLibrary::readyMade()
{
    static const auto rigs = [] {
        std::vector<std::pair<juce::String, RigPreset>> v; for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
        {
            const juce::String file (BinaryData::getNamedResourceOriginalFilename (BinaryData::namedResourceList[i])); if (! file.endsWith (juce::String (".") + RigPreset::ending)) continue;
            int size = 0; const char* d = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size); RigPreset r; if (RigPreset::parse (juce::String::fromUTF8 (d, size), r).wasOk()) v.push_back ({ file, r }); else jassertfalse;
        }
        std::sort (v.begin(), v.end(), [] (auto& a, auto& b) { return a.first < b.first; }); std::vector<RigPreset> r; for (auto& p : v) r.push_back (p.second); return r; }();
    return rigs;
}
juce::File& RigLibrary::folder() { static juce::File f = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Solder Rigs"); return f; }
juce::File& RigLibrary::favoritesFile()
{
    static juce::File f = [] { juce::PropertiesFile::Options o; o.applicationName = "Favorites"; o.filenameSuffix = ".txt"; o.osxLibrarySubFolder = "Application Support"; o.folderName = "Solder"; return o.getDefaultFile(); }(); return f;
}
bool RigLibrary::refresh()
{
    juce::StringArray stars; favoritesFile().readLines (stars); stars.removeEmptyStrings(); bool changed = stars != favorites; favorites = stars;
    std::vector<std::pair<juce::File, juce::Time>> now; for (auto& f : folder().findChildFiles (juce::File::findFiles, false, juce::String ("*.") + RigPreset::ending)) now.push_back ({ f, f.getLastModificationTime() });
    std::sort (now.begin(), now.end(), [] (auto& a, auto& b) { return a.first.getFileName().compareNatural (b.first.getFileName()) < 0; }); if (now == seen) return changed;
    std::vector<RigPreset> next; for (auto& f : now)        // only the files that changed are read again
    {
        const auto was = std::find (seen.begin(), seen.end(), f); const auto have = std::find_if (own.begin(), own.end(), [&] (auto& r) { return r.file == f.first; });
        if (was != seen.end() && have != own.end()) next.push_back (*have); else if (RigPreset r; RigPreset::read (f.first, r).wasOk()) next.push_back (r);
    }
    own = std::move (next); seen = std::move (now); return true;
}
// Two saves within one tick of the disk's clock look alike, so a rig just written is always read again
void RigLibrary::forget (const juce::File& f) { seen.erase (std::remove_if (seen.begin(), seen.end(), [&] (auto& s) { return s.first == f; }), seen.end()); }
void RigLibrary::setFavorite (const RigPreset& r, bool on)
{
    refresh(); if (on) favorites.addIfNotAlreadyThere (r.id()); else favorites.removeString (r.id()); favoritesFile().getParentDirectory().createDirectory(); favoritesFile().replaceWithText (favorites.joinIntoString ("\n") + "\n", false, false, "\n");
}
