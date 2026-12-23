#pragma once

#include "../relive_lib/Types.hpp"
#include "../relive_lib/MapWrapper.hpp"

// What the original game's own menus (level select, movie select, the debug cheat) look up by the numbers of the original game's tables. These are the menus' data, not the
// levels': the converted data has none of it, and nothing else reads it.

// The name of movie `index` of the level's movie list (index 0 and a number past the end: nullptr)
const char_type* MenuMovieName(EReliveLevelIds level, u16 index);
// How many entries that list has (counting the empty first one)
u16 MenuMovieCount(EReliveLevelIds level);
// Where the level select puts Abe on path `path` of the level: what the original path record had for its start. False if the menu has no such path.
bool MenuAbeStart(EReliveLevelIds level, u16 path, s16* pX, s16* pY);
