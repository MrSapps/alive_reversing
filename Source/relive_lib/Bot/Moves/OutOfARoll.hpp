#pragma once

#include "Line.hpp"

// A run goes down into a roll that ends right before a running jump, and in this game he can only jump out of a run: the jump's own step rolls on its way and comes up into the run at the
// take-off (Pilot::StepRunJump), with no stop for whoever is behind him.
// May know: the map's edges, whether he jumps out of a roll (GameSide). About 60 lines (OutOfARoll.cpp).
namespace BotCore {

struct OutOfARoll final
{
    // edges[next] is such a jump: its step is put on the line, with the cell the roll begins at. False: it is none, or there is no such cell
    static bool Jumps(const Bot::NavGraph& map, const std::vector<s32>& edges, std::size_t next, Cell runUp, Line& line);
    // A jump the game made from a stand before a low ceiling has the roll under it in it: he ducks by himself there. Who comes running knocks his head on it, so he goes down into
    // the roll from this cell (-1: nothing low is on its run-up, or he jumps out of the roll itself)
    static Cell OnTheWayTo(const Bot::NavGraph& map, const Bot::NavEdge& jump);
};

} // namespace BotCore
