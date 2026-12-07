#pragma once

#include "Types.hpp"
#include "GameType.hpp"
#include <string>

// The messages the LCD screens scroll. A screen's TLV holds message ids (a fixed one, in AE another for when its switch is on, and a range a random one is picked from
// after each pass); the strings are these tables, the engine's own (there is no message data in the levels: the strings of the original games' path extension are read by
// the converter but nothing uses them). A string starts with 31 blanks (it scrolls in from the right) and holds button codes (ButtonGlyphs.hpp) the game turns into the
// names of the player's buttons.
class LcdMessages final
{
public:
    // The string of a message id; an id out of the table gives the first (empty) one, as the game does
    static const char_type* Get(GameType game, u32 messageId);
    static u32 Count(GameType game);
    // The string with each button code written out as "[Up]" and so on, for showing it where there is no player input (the editor); the game uses its own formatter
    static std::string Preview(GameType game, const char_type* message);
};
