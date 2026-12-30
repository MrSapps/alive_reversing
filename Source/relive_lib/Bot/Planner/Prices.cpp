#include "Prices.hpp"
#include <cstdlib>

namespace BotCore {

static const s32 kFramesOfACell = 6; // search: a runner's price of what he runs through, for each cell it covers: that of a walk edge
static const s32 kStop = 20;         // search: what a hop or a climb costs him more: he stops before it
static const s32 kPullsUp = 40;      // search: a running jump that ends with his hands on a ledge: he pulls himself up
static const s32 kSpecialJump = 400; // search: the map's price of a jump that is only a way out of need (MapRunJumps.cpp): as it is. And what a jump at a run costs one who does not run

// By a run what he runs into and out of costs the ground it covers, and what he has to stop for costs the stop; the map's own prices are for one who stands.
// What was measured was from a stand to a stand: the turns are the price at every gait, and one who runs has to come to that stand before a hop.
// (Not before a climb: he slides to a stand under the ledge, and dearer than that it loses to a run back and a jump at the same ledge, which the game showed to be the slower)
s32 Prices::Of(const Bot::NavGraph& map, const Bot::NavEdge& edge, bool byRun)
{
    const Bot::NavNode& from = map.Nodes()[static_cast<std::size_t>(edge.mFrom)];
    const s32 cells = std::abs(map.Nodes()[static_cast<std::size_t>(edge.mTo)].mX - from.mX) / Bot::NavGraph::GridStep(from.mHalf);
    // (who walks or sneaks does so to be there later, or not to be heard. On a path that was not measured the map has few hops for him to take instead)
    const bool runs = !byRun && map.Input().mMeasured && edge.mKind == Bot::EdgeKind::eRunJump && !from.mRide;
    if (!byRun || edge.mCost >= kSpecialJump)
    {
        return edge.mCost + (runs ? kSpecialJump : 0);
    }
    const bool stops = edge.mKind == Bot::EdgeKind::eHop || (edge.mKind == Bot::EdgeKind::eHoistUp && !edge.mMeasured);
    if (edge.mMeasured || stops)
    {
        return edge.mCost + (stops ? kStop : 0);
    }
    switch (edge.mKind)
    {
        case Bot::EdgeKind::eRunJump:
            return cells * kFramesOfACell + (edge.mFeature < 0 ? 0 : kPullsUp);
        case Bot::EdgeKind::eFall:
            return edge.mFeature < 0 ? cells * kFramesOfACell : edge.mCost;
        default:
            return edge.mCost;
    }
}

} // namespace BotCore
