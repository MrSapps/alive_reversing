#pragma once

#include "ObjectTypes.hpp"
#include "PathInfoTypes.hpp"
#include "Types.hpp"
#include "nlohmann/json_fwd.hpp"
#include <string>
#include <vector>

// What colour the objects of a class are made with in a level, and the palette they load, as the level says it ("tints", "palettes" of level_info.json, laid over by an ender path's map).
// The original games had a table of this in each object's .cpp; the converter writes them (data_conversion/original_tables/OriginalTints.hpp) and the game and the editor read this.
// Engine free, so the editor's preview of a sprite asks the same thing the object asks: an object's colour is its tint, which the shadow zones then scale (ShadowZoneColour.hpp).
//
// A class is a lower case name ("abe", "slig", "mudokon", "lift_point", "rock", "dove"...). A level that has no entry for a class leaves the object as it is made (127 each: no tint).
class LevelColours final
{
public:
    // Reads the "tints" and "palettes" of a level_info.json (or a path's map) into the info: a class they name replaces what the info had for it
    static void Read(const nlohmann::json& json, LevelInfo& info);

    // The tint of a class, false if the level says none
    static bool Tint(const LevelInfo& info, const std::string& tintClass, u8& r, u8& g, u8& b);

    // The classes the games ask a level about (the names a tints/palettes table may have), and the class an object of a TLV type is made with ("" for a type that takes no level colour). The editor's tint
    // table offers the first, and its sprite previews ask the second, so the colour an object shows is the one the game gives it.
    static const std::vector<std::string>& KnownClasses();
    static const char* ClassOf(ReliveTypes type);

    // The palette file of a class ("blue_rock.pal"), empty if the level says none
    static const std::string& Palette(const LevelInfo& info, const std::string& tintClass);
};
