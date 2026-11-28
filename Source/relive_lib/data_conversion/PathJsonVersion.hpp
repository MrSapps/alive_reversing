#pragma once

#include "../Types.hpp"

// Version of the editor's path json format (its "path_version" field).
// Increment when a breaking change to the json is made.
// 22: the placement is in the json (see PathPlacement.hpp); the same number as DataVersions::kPathVersion, as converted paths and the editor's share the format.
constexpr s32 kPathJsonVersion = 22;
