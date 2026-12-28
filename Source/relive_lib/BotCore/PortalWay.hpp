#pragma once

#include "Line.hpp"

// The way through a bird portal of Abe's own: chant until it is open, walk up to it, hop in, until he stands where it lets him out.
// He chants from where its doves do not mind him (the game's own test); when it is open already nothing is chanted.
// May know: the map's portal feature, BirdPortal's and Abe's own tests. About 60 lines (PortalWay.cpp).
namespace BotCore {

class PortalWay final
{
public:
    // A chant from that cell opens it: he is on its screen and its doves do not mind him
    static bool HeardFrom(const Bot::NavGraph& map, const Bot::NavEdge& edge, Cell cell);
    // Whether the edge can be taken from its first cell: the floor has a cell to hop from, and the doves stay while he chants there (open already: they are no matter)
    static bool Taken(const Bot::NavGraph& map, const Bot::NavEdge& edge, bool isOpen = false);
    // What lies between him and the portal, of the things that are not gone (an index into the map's features; -1: nothing)
    static s32 ThingBefore(const Bot::NavGraph& map, const Bot::NavEdge& edge, const std::vector<s32>& gone);
    static std::vector<Bot::LineStep> Steps(const Bot::NavGraph& map, const Bot::NavEdge& edge, const LiveFact& live, bool byRun = false);

    // The same for a portal that leads out of the path: the cells of its floor he can chant from, and the line
    static std::vector<Cell> CellsToLeaveFrom(const Bot::NavGraph& map, s32 exitIndex);
    // Its floor is too short for that: once it is open he goes in from the cell he hops from
    static std::vector<Cell> CellsToHopOutFrom(const Bot::NavGraph& map, s32 exitIndex);
    static bool OpenedFromElsewhere(const Bot::NavGraph& map, s32 exitIndex);
    // That way out as an edge that ends nowhere
    static Bot::NavEdge EdgeOut(const Bot::NavGraph& map, s32 exitIndex);
    static Lines StepsOut(const Bot::NavGraph& map, s32 exitIndex);

private:
    static Cell HopFrom(const Bot::NavGraph& map, const Bot::NavEdge& edge);
};

} // namespace BotCore
