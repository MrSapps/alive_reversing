#pragma once

#include "../World/NavGraph.hpp"

// When two edges of the map are one way to him: another way round what ended him has to be another order at that place, or not touch that ground (RunnerWays.cpp).
// May know: the map.
namespace BotCore {

class WaysAlike final
{
public:
    static bool SameOrder(const Bot::NavGraph& map, const Bot::NavEdge& a, const Bot::NavEdge& b);
    static bool Covers(const Bot::NavGraph& map, const Bot::NavEdge& edge, s32 x, s32 y);
    static bool CameDownOn(const Bot::NavGraph& map, const Bot::NavEdge& way, const Bot::NavEdge& off, s32 x, s32 y, bool half);
};

} // namespace BotCore
