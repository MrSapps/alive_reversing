#pragma once

#include "../Types.hpp"
#include "nlohmann/json_fwd.hpp"

// Not a table of the original games: a migration of path data, which the converter, the loader and the editor all use.
namespace PathAreaBoards
{
// AE: a status board that is hidden does nothing but say which Zulag the camera is in and how many Mudokons that area has (its constructor sets
// gZulagNumber and gMudokonsInArea). That is the camera's property: this writes "zulag_number" and "muds_in_area" on the camera from a hidden board. The
// hidden board stays among the camera's objects all the same: the game makes it, and the order a camera's objects are made in is the order they update
// in, which decides which of them draws which random number (taking it out made an AE bot run go another way). A shown board loses its "hide_board". A camera that loads sets the two before its objects are made, so a shown board of the same camera that comes later still wins, as it did; a hidden
// board after a shown one would not, and is an error. True if anything changed.
bool ToCameras(nlohmann::json& camerasArray, u32 pathId);
}
