#include "../../NavGraph.hpp"
#include "../../BombCycle.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <queue>
#include "../NavGraphHelpers.hpp"

namespace BotAe {

// A run on the back of a beast: the riding cells and their ways.
void NavGraph::AddTheRidingLayer(Making& making)
{
    std::vector<NavEdge>& edges = making.mEdges;

    if (mInput.mRide)
    {
        AddRideLayer(edges);
    }
}

// A passage to another screen of this path is no way out of it.
void NavGraph::DropTheExitsThatAreOnlyPassagesOnThisPath(Making& making)
{
    mExits.erase(std::remove_if(mExits.begin(), mExits.end(), [&](const auto& x)
                                {
                                    const NavFeature& f = mInput.mFeatures[x.mFeature];
                                    return f.mKind == FeatureKind::ePathExit && f.mDestPath < 0 && f.mDestLevel < 0 && f.mDestCamera >= 0;
                                }),
                 mExits.end());
}

// Puts the ways in the order of the cells they start from, and keeps them.
void NavGraph::SortTheWaysByTheirCell(Making& making)
{
    std::vector<NavEdge>& edges = making.mEdges;

    std::stable_sort(edges.begin(), edges.end(), [](const NavEdge& a, const NavEdge& b)
                     { return a.mFrom < b.mFrom; });
    mEdges = std::move(edges);
}

// Each cell knows where its ways begin and how many it has.
void NavGraph::NumberTheWaysOfEachCell(Making& making)
{
    for (NavNode& n : mNodes)
    {
        n.mFirstEdge = 0;
        n.mEdgeCount = 0;
    }
    for (std::size_t i = 0; i < mEdges.size(); i++)
    {
        NavNode& n = mNodes[mEdges[i].mFrom];
        if (n.mEdgeCount == 0)
        {
            n.mFirstEdge = static_cast<s32>(i);
        }
        n.mEdgeCount++;
    }
}

} // namespace BotAe
