#include "OutOfARoll.hpp"
#include "../../Bot/World/GameSide.hpp"
#include <cstdlib>

namespace BotCore {

bool OutOfARoll::Jumps(const Bot::NavGraph& map, const std::vector<s32>& edges, std::size_t next, Cell runUp, Line& line)
{
    const Bot::NavEdge* roll = next > 0 && next < edges.size() ? &map.Edges()[static_cast<std::size_t>(edges[next - 1])] : nullptr;
    const Bot::NavEdge* jump = roll ? &map.Edges()[static_cast<std::size_t>(edges[next])] : nullptr;
    if (runUp < 0 || !jump || jump->mKind != Bot::EdgeKind::eRunJump || jump->mLeft != roll->mLeft || Bot::GameSide::Now().JumpsOutOfARoll())
    {
        return false;
    }
    // (a roll goes two cells at a time, and it begins a cell before the run-up's: an even number of them before the take-off)
    const Bot::NavNode& at = map.Nodes()[static_cast<std::size_t>(runUp)];
    const s32 step = Bot::NavGraph::GridStep(at.mHalf);
    const bool even = std::abs(jump->mX - at.mX) / step % 2 != 0;
    const Cell from = even ? runUp : map.NodeAt(at.mX + (roll->mLeft ? step : -step), at.mY, at.mHalf);
    if (from >= 0)
    {
        line.push_back(Step::Edge(edges[next]));
        line.back().mRunUp = from;
    }
    return from >= 0;
}

} // namespace BotCore
