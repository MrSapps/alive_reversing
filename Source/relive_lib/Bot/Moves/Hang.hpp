#pragma once

#include "Line.hpp"
#include "../World/WorldView.hpp"
#include <vector>

// Hanging from a ledge as a place to wait: he is out of the way of whoever walks above or below. A stop on a way that is reached with his hands on a ledge is made
// hanging from it, and he counts as being in the cell he would pull himself up to: every line of his from there begins by pulling up.
namespace BotCore {

class Hang final
{
public:
    // A jump that ends with his hands on the far ledge, or a well that throws him to one (it is heard: who looks there by then has looked away again before he pulls himself up)
    static bool EndsOnALedge(const Bot::NavGraph& map, s32 edge);
    static bool HasALedge(const Bot::NavGraph& map, Cell cell); // some jump into the cell is one
    // The edge as far as the ledge: he hangs there and presses nothing
    static std::vector<Bot::LineStep> Steps(const Bot::NavEdge& edge, const LiveFact& live);
    // A hop that ends hanging from a ledge over a floor well below it, which he lets go of to land on (the map's edge leads to that floor)
    static bool LetsGo(const Bot::NavGraph& map, const Bot::NavEdge& edge);
    // The hop, the wait for his hands to be on the ledge, then down held until he stands below
    // A roll goes over the end of its floor and down: he lands there, or his hands are on a ledge of it (then it is up that brings him on to it)
    // Down pressed in that cell climbs down from a ledge (the game looks for a hoist under his feet: Abe::Motion_0_Idle), and does not crouch
    static bool DownClimbsDown(const Bot::NavGraph& map, Cell cell);
    static void RollsOff(u32 keys, Cell to, const LiveFact& live, std::vector<Bot::LineStep>& out);
    static std::vector<Bot::LineStep> LetGoSteps(const Bot::NavEdge& edge, const LiveFact& live);
    // Up from where he hangs, on to the floor of the cell he counts as being in (nothing when he does not hang)
    static Line PullUp(const WorldView& view, Who who);
    // The way to a cell that ends with his hands on its ledge (empty: no jump does). The map's cheapest way may clear the gap in one running jump
    static std::vector<s32> WayTo(const WorldView& view, Cell from, Cell to, bool byRun);
    // The cells a man on his feet can be in on the screen of a point
    static std::vector<Cell> CellsOfItsScreen(const Bot::NavGraph& map, s32 x, s32 y);
    // Where he is out of a bomb's blast: the ledges he can hang from on its screen, but those of its own floor; where there is none, the cells of its other floors nearest to it
    static std::vector<Cell> HidesBy(const Bot::NavGraph& map, const Bomb& bomb);
    // The cells of a way that have such a ledge, as far as the given one, the farthest first
    static std::vector<Cell> LedgesOf(const WorldView& view, const std::vector<Cell>& way, std::size_t upTo);
};

} // namespace BotCore
