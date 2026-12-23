#include "Walking.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"

namespace Bot {

// AO: the first cell of the next screen is no place to stop: he comes onto it in the middle of a step
// and is past it before he can, and turning back for it puts him on the last screen again (path
// 18's fourth screen: to and fro between the two until the Slig came). One cell on.
// Nor the last cell before it: a walk's stop slides him on over the edge, onto the other screen, and the stop
// he was making for is then behind him (Stock Yards' path 6: stopped at 4336, out at 3687, and walked back
// for it into the motion detectors). On over it, and so the cell after it too.
bool GoToTask::CrossesAScreenEdge(Walking& walk, std::size_t i)
{
    NavGraph& nav = walk.mWay->mNav;
    const std::vector<s32>& path = walk.mWay->mPath;
    const s32 cur = walk.mWay->mCur;
    const NavEdge& e = nav.Edges()[path[i]];
    return e.mKind == EdgeKind::eWalk && std::abs(nav.Nodes()[e.mTo].mX - nav.Nodes()[e.mFrom].mX) > 3 * NavGraph::GridStep(nav.Nodes()[cur].mHalf);
}

} // namespace Bot
