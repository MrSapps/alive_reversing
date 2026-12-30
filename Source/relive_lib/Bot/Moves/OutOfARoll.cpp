#include "OutOfARoll.hpp"
#include "../World/GameSide.hpp"
#include <cstdlib>

namespace BotCore {

// Where he goes down into the roll that ends at the take-off: a roll goes two cells at a time, and it begins a cell before the run-up's, so an even number of them before
// the take-off (runUp: the last cell before he has to be low)
static Cell BeginsFrom(const Bot::NavGraph& map, const Bot::NavEdge& jump, Cell runUp)
{
    const Bot::NavNode& at = map.Nodes()[static_cast<std::size_t>(runUp)];
    const s32 step = Bot::NavGraph::GridStep(at.mHalf);
    const bool even = std::abs(jump.mX - at.mX) / step % 2 != 0;
    return even ? runUp : map.NodeAt(at.mX + (jump.mLeft ? step : -step), at.mY, at.mHalf);
}

Cell OutOfARoll::OnTheWayTo(const Bot::NavGraph& map, const Bot::NavEdge& jump)
{
    const Bot::NavNode& from = map.Nodes()[static_cast<std::size_t>(jump.mFrom)];
    const s32 step = Bot::NavGraph::GridStep(from.mHalf) * (jump.mLeft ? -1 : 1);
    const s32 cells = jump.mKind != Bot::EdgeKind::eRunJump || from.mRide || from.mLow || Bot::GameSide::Now().JumpsOutOfARoll() ? 0 : (jump.mX - from.mX) / step;
    Cell before = jump.mFrom;
    for (s32 i = 1; i <= cells; i++)
    {
        const Cell cell = map.NodeAt(from.mX + i * step, from.mY, from.mHalf);
        if (cell >= 0 && map.Nodes()[static_cast<std::size_t>(cell)].mLow)
        {
            return BeginsFrom(map, jump, before);
        }
        before = cell >= 0 ? cell : before;
    }
    return -1;
}

bool OutOfARoll::Jumps(const Bot::NavGraph& map, const std::vector<s32>& edges, std::size_t next, Cell runUp, Line& line)
{
    const Bot::NavEdge* roll = next > 0 && next < edges.size() ? &map.Edges()[static_cast<std::size_t>(edges[next - 1])] : nullptr;
    const Bot::NavEdge* jump = roll ? &map.Edges()[static_cast<std::size_t>(edges[next])] : nullptr;
    if (runUp < 0 || !jump || jump->mKind != Bot::EdgeKind::eRunJump || jump->mLeft != roll->mLeft || Bot::GameSide::Now().JumpsOutOfARoll())
    {
        return false;
    }
    const Cell from = BeginsFrom(map, *jump, runUp);
    if (from >= 0)
    {
        line.push_back(Step::Edge(edges[next]));
        line.back().mRunUp = from;
    }
    return from >= 0;
}

} // namespace BotCore
