#pragma once

#include "../relive_lib/Types.hpp"
#include "../relive_lib/MapWrapper.hpp"

namespace AO {

// What the original game's own menus (movie select, the debug cheat) look up by the numbers of the original game's tables: the menus' data, not the levels'.

// The name of movie `index` of the level's movie list (index 0 and a number past the end: nullptr)
const char_type* MenuMovieName(EReliveLevelIds level, u16 index);

// Whether the original game has that path in that level (the debug teleport's check)
bool MenuPathExists(EReliveLevelIds level, u16 path);

} // namespace AO
