#pragma once

#include "../Types.hpp"

// Version of the editor's path json format (its "path_version" field).
// Increment when a breaking change to the json is made.
// 24: the path's map has "overlay_id"; wells with no picture of their own are put on their floor.
// 23: doors and wells are placed too (a door's rectangle is one grid position wide, its bottom on the floor; a well with a floor is one position; a well's
// leaf position is in its fields).
// 22: the placement is in the json (see PathPlacement.hpp); the same number as DataVersions::kPathVersion, as converted paths and the editor's share the format.
constexpr s32 kPathJsonVersion = 24;
