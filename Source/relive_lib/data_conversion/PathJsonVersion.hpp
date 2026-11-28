#pragma once

#include "../Types.hpp"

// Version of the editor's path json format (its "path_version" field).
// Increment when a breaking change to the json is made.
// 28: falling items have a "theme" too.
// 27: lifts, trap doors, slam doors, foot switches, levers and pull ring ropes have a "theme" (see Themes.hpp); the doors always had.
// 26: the path's map has "overlay_id" (the level record's id: the Barracks doors' adjustment depends on it); a background_animation TLV may be on the well layers ("well", "well_half"): AO's baked wells (see Source/Tools/editor/WELL_BAKE_NOTES.md).
// 25: no original rectangle is rewritten (only one side of the four authoring-fix objects); the placement is the editor's: what the game will do with a rectangle as it is, and where an edited one goes.
// 24: a placed floor-standing thing keeps its rectangle as authored but for its bottom (dropped).
// 23: doors and wells are placed too (a door's rectangle is one grid position wide, its bottom on the floor; a well with a floor is one position; a well's
// leaf position is in its fields).
// 22: the placement is in the json (see PathPlacement.hpp); the same number as DataVersions::kPathVersion, as converted paths and the editor's share the format.
constexpr s32 kPathJsonVersion = 28;
