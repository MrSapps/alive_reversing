#pragma once

#include "../../Types.hpp"

// Who runs at him on his own floor, as the game has it this turn.
// May know: the game's objects. About 40 lines (WhoComes.cpp).
namespace BotCore {

struct WhoComes final
{
    // A Scrab, a Slog or a Paramite moves towards that place from that side and is no more than so many cells away
    static bool Within(s32 x, s32 y, bool half, bool fromTheLeft, s32 cells);
};

} // namespace BotCore
