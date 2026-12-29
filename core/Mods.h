// Ready-made circuit mods: small, well-known changes to one of Solder's own amps, applied to and taken out of its drawing.
#pragma once
#include "Schematic.h"

namespace solder {

/** The mods live in mods/mods.txt, one after another:

        mod Bright cap off
        for Marshall JCM800 2203          the title of an amp; one line each
        about What it does, for the player.
        source Where it was described
        link https://...
        set R6 4.7k                       a new main value, or key=value
        remove C5                         a part by name, or one without a name (ground, label) by place: @44,80
        add C C90 62 28 r1 value=0.68u    like a part in a .solder file
        wire 58 26 62 26
        cut 16 20 19 20                   takes a wire out

    Whether a mod is in isn't stored anywhere: it is in when the drawing has all its changes. So undo, saved amps, projects and rigs need to know nothing about mods. */
struct Mod
{
    struct Change { enum Kind { set, remove, add, wire, cut } kind = set; std::string part, key, value; Part added; Wire w; Point at; };
    std::string name, about, source, link;
    std::vector<std::string> amps;
    std::vector<Change> changes;

    bool isFor (const Schematic& original) const;
    /** original: the amp as Solder ships it. */
    bool isIn (const Schematic&, const Schematic& original) const;
    /** Both leave s alone and say why when the drawing has been changed too much. apply replaces a value that was changed by hand. */
    bool apply (Schematic& s, const Schematic& original, std::string& why) const;
    bool takeOut (Schematic& s, const Schematic& original, std::string& why) const;
    /** They change the same part or wire, so only one of them can be in. */
    bool clashesWith (const Mod&) const;

    /** What it does to the parts, in words, for a list and for marks on the drawing. */
    struct Line { std::string part, from, to; };         // from empty: added. to empty: removed
    std::vector<Line> lines (const Schematic& original) const;
};

/** Puts a mod in, first taking out the ones it can't be combined with. */
bool putIn (const Mod&, const std::vector<Mod>& all, Schematic&, const Schematic& original, std::string& why);
/** The mods that are in. */
std::vector<const Mod*> modsIn (const std::vector<Mod>& all, const Schematic&, const Schematic& original);
/** The same drawing, with any other changes to it, but without ready-made mods. */
Schematic withoutMods (const std::vector<Mod>& all, const Schematic&, const Schematic& original);

bool parseMods (const std::string& text, std::vector<Mod>&, std::string& err);

/** Which of the amps this drawing started from, or null: the one with its title, else one that shares nearly every part. */
const Schematic* findOriginal (const Schematic&, const std::vector<const Schematic*>& amps);

/** The setting of a part that a parts list shows, or "". */
std::string mainSetting (PartType);

} // namespace solder
