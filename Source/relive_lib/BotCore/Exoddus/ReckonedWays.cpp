#include "ReckonedWays.hpp"
#include <algorithm>

namespace BotCore {

// He came to his end in the edge itself, not on the run-up to it (a jump's own step begins where he stands, which may be screens away). A jump that comes down
// short or long ends past its far cell: the side the run-up is not on is open
bool ReckonedWays::DiedIn(const Bot::NavGraph& map, const Bot::NavEdge& edge, s32 x)
{
    const Bot::NavNode& from = map.Nodes()[static_cast<std::size_t>(edge.mFrom)];
    const Bot::NavNode& to = map.Nodes()[static_cast<std::size_t>(edge.mTo)];
    const s32 step = Bot::NavGraph::GridStep(from.mHalf);
    if (edge.mKind != Bot::EdgeKind::eRunJump)
    {
        return true;
    }
    const bool past = edge.mLeft ? x < from.mX - step : x > from.mX + step;
    return past || (x >= std::min(from.mX, to.mX) - step && x <= std::max(from.mX, to.mX) + step);
}

// The same jump: over the same gap from the same floor to the same, whatever cell of it he begins from or comes down in (the map has one for each).
// On one floor there is no gap: what a jump there clears is a matter of where it takes off (a row of mines), so only those from the same spot are the same
bool ReckonedWays::SameJump(const Bot::NavGraph& map, const Bot::NavEdge& a, const Bot::NavEdge& b)
{
    const auto line = [&map](s32 cell) { return map.Nodes()[static_cast<std::size_t>(cell)].mLine; };
    const bool jumps = (a.mKind == Bot::EdgeKind::eRunJump || a.mKind == Bot::EdgeKind::eHop) && (line(a.mFrom) != line(a.mTo) || a.mX == b.mX);
    return jumps && b.mKind == a.mKind && a.mLeft == b.mLeft && line(a.mFrom) == line(b.mFrom) && line(a.mTo) == line(b.mTo);
}

// The step onto the cell where he left the floor, from the side he came along it: with a hunter that had him on that floor the same way off it is
// come to from the floor's other side (over a ledge the hunter does not reach), which a dear way off it alone does not say
bool ReckonedWays::CameAlong(const Bot::NavGraph& map, const Bot::NavEdge& walk, const Bot::NavEdge& off, Cell stood)
{
    const auto x = [&map](s32 cell) { return map.Nodes()[static_cast<std::size_t>(cell)].mX; };
    return stood >= 0 && walk.mKind == Bot::EdgeKind::eWalk && walk.mTo == off.mFrom && (x(walk.mFrom) < x(off.mFrom)) == (x(stood) < x(off.mFrom)) && stood != off.mFrom;
}

} // namespace BotCore
