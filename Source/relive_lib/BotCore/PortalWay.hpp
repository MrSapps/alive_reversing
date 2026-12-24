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
    static std::vector<Bot::LineStep> Steps(const Bot::NavGraph& map, const Bot::NavEdge& edge, const LiveFact& live, bool byRun = false);

private:
    static Cell HopFrom(const Bot::NavGraph& map, const Bot::NavEdge& edge);
};

} // namespace BotCore
