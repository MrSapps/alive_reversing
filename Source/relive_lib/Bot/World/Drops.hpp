#pragma once

#include "../Planner/Facts.hpp"
#include "NavGraph.hpp"
#include <vector>

// Where a Mudokon that follows him gets to by itself, and where it can be called off the end of its floor. The game's rule (Mudokon::Brain_10_ListeningToAbe):
// it walks after him along its floor and onto a lift with him, and stops at the floor's end; there it takes a word however far he is on its screen, and
// "follow me" sends it one step on (eWalksToHim), which looks for no edge: it falls to the floor below.
// May know: the map. About 100 lines (Drops.cpp).
namespace BotCore {

struct Drop final
{
    Cell mEdge = -1;    // the last cell of the floor: where it stops
    bool mLeft = false; // the side the floor ends on
    s32 mFrom = 0;      // the stretch (Drops::Stretches) it leaves and the one it lands on
    s32 mTo = 0;
    Cell mLands = -1;   // the cell under its end
};

class Drops final
{
public:
    // For each cell the stretch it belongs to: cells joined by ways a follower goes, named by the first of them (from 1; 0 is none)
    // underLowCeilings: of who goes there too (a Slog, a Scrab, he himself at a roll); a Mudokon that follows does not
    static std::vector<s32> Stretches(const Bot::NavGraph& map, bool underLowCeilings = false);
    // The stretch of a cell (0: he or it is in none)
    static s32 StretchOf(const Bot::NavGraph& map, Cell cell);
    // A cell of the trap door that hangs on a switch, and the cell of the floor under it (-1: none)
    static Cell DoorOf(const Bot::NavGraph& map, s32 switchId);
    static Cell UnderDoor(const Bot::NavGraph& map, s32 switchId);
    static bool IsUnder(const Bot::NavGraph& map, Cell cell, Cell door); // a floor he may come down on through that door
    // Both are cells, of one stretch
    static bool Joined(const Bot::NavGraph& map, Cell a, Cell b);
    // Every end of a floor with a floor below it on another stretch
    static std::vector<Drop> Find(const Bot::NavGraph& map);
    static bool OnlyRolledTo(const Bot::NavGraph& map, const Bot::NavEdge& off);
    // The cells he calls from: beyond the edge, on the screen of the edge
    static std::vector<Cell> Beyond(const Bot::NavGraph& map, const Drop& drop);
    // Those of the drops that bring a Mudokon on one of the stretches nearer to one of the others (any number of drops in a row); the rest are null (mEdge < 0),
    // so that a drop keeps its number
    // From one stretch down to another, over each drop that leaves the first: the fewest drops from there on
    static std::vector<std::vector<Drop>> WaysDown(const std::vector<Drop>& drops, s32 from, s32 to);
    static std::vector<Drop> OnTheWay(std::vector<Drop> drops, const std::vector<s32>& from, const std::vector<s32>& to);
};

} // namespace BotCore
