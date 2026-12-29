#pragma once

#include "Line.hpp"

namespace Bot {
struct AbeState;
}

// The beast he rides (AO's Elum). On it he is in the riding twin of the cell it stands in (NavNode::mRide), and the map's ridden edges are his way. He gets on
// where it stands (the action key, Abe::TryMountElum), called to him first if it stands elsewhere on his screen (Elum's Brain_0_WithoutAbe hears "follow me" and
// comes to where he stands), and off with the down key. A lift is worked on foot: off on the platform, the lift, on again.
// May know: the map's riding cells, the keys. What the game says of the beast is the WorldView's (WorldViewBeast.cpp). About 80 lines (Ride.cpp).
namespace BotCore {

class Ride final
{
public:
    // The cell he is in: riding, the twin of the cell the beast stands in
    static Cell CellOf(const Bot::NavGraph& map, const Bot::AbeState& abe);
    // The cell a beast stands in: a step beyond the last cell it can be ridden in (it lands and stops there, over a floor's end) it is in that one
    static Cell Under(const Bot::NavGraph& map, s32 x, s32 y, bool half);
    // The edges that are taken with the beast's own keys: on, off, and a lift ridden
    static bool Takes(const Bot::NavGraph& map, const Bot::NavEdge& edge);
    // staysOff: a lift it goes up with him, and he does not get on again there
    static std::vector<Bot::LineStep> Steps(const Bot::NavGraph& map, const Bot::NavEdge& edge, const LiveFact& live, bool staysOff = false);
};

} // namespace BotCore
