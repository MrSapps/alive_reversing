#include "../../NavGraph.hpp"
#include "../../BombCycle.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <queue>
#include "../NavGraphHelpers.hpp"

namespace Bot {

// AE, a run that saves Mudokons: from under a low ceiling, a roll out that comes up into a run and a running jump at
// once, caught by a ledge.
void NavGraph::AddARollOutFromUnderALowCeilingIntoARunningJump(Making& making)
{
    std::vector<NavEdge>& edges = making.mEdges;
    const NavNode& n = *making.mCell;
    s32& from = making.mFrom;
    s32& step = making.mStep;
    s32& dir = making.mDir;
    bool& left = making.mLeft;
}

} // namespace Bot
