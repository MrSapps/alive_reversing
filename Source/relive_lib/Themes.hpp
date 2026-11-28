#pragma once

#include "Types.hpp"
#include <string>
#include <vector>

class FileSystem;

// The artwork of an object that looks different from level to level is a "theme" of it: a name written in the object's TLV (`theme`), and a
// directory `animations/<type>/<theme>/` in a data directory holding the animations under names fixed per type. The game picks nothing from the
// level it is in. A theme can also have a small `theme.json` next to its animations, for what is not an image (see ThemeData). Adding a theme is
// adding a directory, to the game's data or to a mod's: nothing here lists them, `List` looks.
//
// Everything is Qt free and takes the data directories in the order the engine searches them (ResourceManager::SearchPaths: the mod's, the game's,
// the other game's), so that the editor and the engine agree.
enum class ThemedType
{
    eDoor,
    eLiftPoint,
    eTrapDoor,
    eSlamDoor,
    eFootSwitch,
    eLever,
    ePullRingRope,
    eFallingItem,
    eRope, // not a TLV: a lift's theme says which rope its ropes are (ThemeData::mRope)
};

// What a theme.json can hold. Missing keys keep these defaults.
struct ThemeData final
{
    // "yAdjust": doors only. Added to where the door's exit is, in pixels at full scale, for art whose frame sits lower than the others'
    s32 mYAdjust = 0;
    // "xOffset": pull ring ropes only. Added to the ring's x, in pixels, for art drawn off the rope's centre
    s32 mXOffset = 0;
    // "rope": lifts only. The theme of the `ropes` type the lift's ropes use
    std::string mRope;
    // "imagesFrom": another theme of the same type whose animations this one uses (a theme that differs only by its data)
    std::string mImagesFrom;
    // "ropeXOffsets": lifts only. Added to the x of the lift's two ropes (the left one, the right one), in pixels, for art whose ropes hang off the usual places
    s32 mRopeXOffsets[2] = {0, 0};
    // "smashDebris": falling items only. When it lands it breaks into sticks and an explosion (the crate)
    bool mSmashDebris = false;
};

// What the editor's drawing and placement need to know of a theme without the game: where its animations are, and what is in its data and its first frames
struct ThemeFacts final
{
    // The theme whose animations are used (the theme, or what its theme.json says imagesFrom)
    std::string mImages;
    // theme.json's yAdjust (doors)
    s32 mYAdjust = 0;
    // The minimum y of the bound of the first frame of the animation the type's position is worked out from, negated as PlatformBase.cpp:117 has it (trap doors: TrapDoor_Closed, lifts:
    // Lift_Platform; 0 for the other types)
    s32 mBoundMinY = 0;
};

class Themes final
{
public:
    static constexpr const char* kDataFileName = "theme.json";

    // The directory name under `animations/` and the name the editor shows for a type: "doors", "lifts", "trap_doors", "slam_doors", "foot_switches", "lever", "pull_ring_rope", "ropes"
    static const char* TypeName(ThemedType type);

    // The names of the themes the data directories have for type, sorted, each once (a mod's theme of the game's name is the same theme)
    static std::vector<std::string> List(FileSystem& fs, const std::vector<std::string>& searchPaths, ThemedType type);

    // True if one of the directories has the theme
    static bool Exists(FileSystem& fs, const std::vector<std::string>& searchPaths, ThemedType type, const std::string& theme);

    // The theme.json of the first directory that has one for the theme, defaults if none
    static ThemeData LoadData(FileSystem& fs, const std::vector<std::string>& searchPaths, ThemedType type, const std::string& theme);

    // The facts of a theme (an unknown theme has none: mImages is empty)
    static ThemeFacts ReadFacts(FileSystem& fs, const std::vector<std::string>& searchPaths, ThemedType type, const std::string& theme);

    // What an object whose theme is not there falls back to, and what the editor gives a new one
    static const char* DefaultTheme(ThemedType type, bool isAo);

    // The text of a theme.json, for the converter and the editor
    static std::string ToJson(const ThemeData& data);
};
