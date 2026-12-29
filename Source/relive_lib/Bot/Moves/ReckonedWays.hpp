#pragma once

#include "../Actions/Action.hpp"

// When two edges are one way to him on a path whose moves were not measured (NavInput::mMeasured): the map does not know where he comes down there, so it goes by the gap
// he jumps. Exoddus' paths are such ones until its table of moves is made (Moves/exoddus.inc); then this file goes and WaysAlike.hpp is for all. May know: the map.
namespace BotCore {

class ReckonedWays final
{
public:
    static bool DiedIn(const Bot::NavGraph& map, const Bot::NavEdge& edge, s32 x);
    static bool SameJump(const Bot::NavGraph& map, const Bot::NavEdge& a, const Bot::NavEdge& b);
    static bool CameAlong(const Bot::NavGraph& map, const Bot::NavEdge& walk, const Bot::NavEdge& off, Cell stood);
};

} // namespace BotCore
