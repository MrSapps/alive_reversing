#include "../../NavGraph.hpp"
#include "../../BombCycle.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <queue>
#include "../NavGraphHelpers.hpp"

namespace Bot {

// AE, a run that saves Mudokons: the running jumps over the lever's mines that the generic ones miss.
void NavGraph::AddRunningJumpsOverTheMinesOfTheSecondZulag(Making& making)
{
    std::vector<NavEdge>& edges = making.mEdges;
    const NavNode& n = *making.mCell;
    s32& from = making.mFrom;
    s32& dir = making.mDir;
}

// AE, a run that saves Mudokons: the same running jumps from a cell on into the run-up, where that cell is a cover
// from the Sligs.
void NavGraph::AddRunningJumpsFromACoverBackIntoTheRunUp(Making& making)
{
    std::vector<NavEdge>& edges = making.mEdges;
    const NavNode& n = *making.mCell;
    s32& from = making.mFrom;
    s32& dir = making.mDir;
    std::size_t& runJumpsFrom = making.mRunJumpsFrom;
}

} // namespace Bot
