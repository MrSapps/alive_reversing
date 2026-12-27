#pragma once

#include "../Line.hpp"

// Into a well out of a run: he lets the run go a few cells before it, slides, and with up held the well has him as the slide comes over it: no stop, no walk of
// the last cells. Where the slide did not end in it he walks the rest and goes in from there.
// May know: the map's edge into the well. About 50 lines (IntoWell.cpp).
namespace BotCore {

class IntoWell final
{
public:
    // The edge is a well, right behind a run of the way long enough to slide out of
    static bool FromARun(const Bot::NavGraph& map, const std::vector<s32>& edges, std::size_t well);
    static std::vector<Bot::LineStep> Steps(const Bot::NavGraph& map, const Bot::NavEdge& well, bool left, const LiveFact& live);
};

} // namespace BotCore
