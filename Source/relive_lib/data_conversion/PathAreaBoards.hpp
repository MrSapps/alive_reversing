#pragma once

#include "../Types.hpp"
#include "nlohmann/json_fwd.hpp"

// Not a table of the original games: a migration of path data, which the converter, the loader and the editor all use.
namespace PathAreaBoards
{
// AE: a status board that is hidden does nothing but say which Zulag the camera is in and how many Mudokons that area has (its constructor sets
// gZulagNumber and gMudokonsInArea). That is the camera's property, not an object: this takes the hidden boards out of the cameras' objects (the converter's
// marker objects, or the "hide_board": true of a path from before) and writes "zulag_number" and "muds_in_area" on the camera. A shown board loses its
// "hide_board". A camera that loads sets the two before its objects are made, so a shown board of the same camera that comes later still wins, as it did; a hidden
// board after a shown one would not, and is an error. True if anything changed.
bool ToCameras(nlohmann::json& camerasArray, u32 pathId);
}
