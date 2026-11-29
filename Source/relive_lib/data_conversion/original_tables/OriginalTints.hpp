#pragma once

#include "../../Types.hpp"
#include "nlohmann/json_fwd.hpp"

enum class EReliveLevelIds : s16;

// The colour each of the original games gave an object by the level it was made in (the tint tables that were in each object's .cpp), and the palettes of the Stock Yards' objects.
// CONVERSION ONLY: the converter writes them into level_info.json ("tints", "palettes", and the same keys in an AE ender path's map), the engine reads those (LevelColours.hpp).
namespace OriginalTints
{
// Adds "tints" ({class: [r, g, b]}) and "palettes" ({class: "<name>.pal"}) of the original game's objects for the level to a level_info.json or an ender path's map. A class is only
// there if the original set a colour (or loaded a palette) for objects of that level.
void Write(nlohmann::json& levelInfo, bool isAo, EReliveLevelIds level);
}
