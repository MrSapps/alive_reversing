#pragma once

#include "../World/NavGraph.hpp"

// What an edge of the map costs him, by the gait he goes. What the game has made costs the turns it took; what is reckoned, by numbers of ours.
// Only the order of the ways hangs on it, never whether one is safe. May know: the map.
namespace BotCore {

class Prices final
{
public:
    static s32 Of(const Bot::NavGraph& map, const Bot::NavEdge& edge, bool byRun);
};

} // namespace BotCore
