#include "../../NavGraph.hpp"
#include "../../BombCycle.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <queue>
#include "../NavGraphHelpers.hpp"
#include <set>

namespace BotAe {

// Where bats fly: no way that leaves him hung from a ledge there, and hoists there are dear.
void NavGraph::KeepAwayFromWhereBatsFly(Making& making)
{
    std::vector<NavEdge>& edges = making.mEdges;

    // Where bats fly (FeatureKind::eBat): the box of the track lines by each one. Nothing that leaves him hung from a
    // ledge there: the bats knock him off it (Bat.cpp: whatever their way goes through is set upon; Abe::VTakeDamage
    // has him fall from a ledge). Scrabania's path 1: the running jump at the pit of 1378..1476 catches the edge.
    std::vector<std::array<s32, 4>> batBoxes;
    for (const NavFeature& f : mInput.mFeatures)
    {
        if (f.mKind != FeatureKind::eBat)
        {
            continue;
        }
        std::array<s32, 4> box{f.mX1, f.mY1, f.mX2, f.mY2};
        for (const NavLine& line : mInput.mLines)
        {
            if (line.mType == kTrackLine && std::max(line.mX1, line.mX2) >= f.mX1 - 80 && std::min(line.mX1, line.mX2) <= f.mX2 + 80 && std::max(line.mY1, line.mY2) >= f.mY1 - 80 && std::min(line.mY1, line.mY2) <= f.mY2 + 80)
            {
                box = {std::min(box[0], std::min(line.mX1, line.mX2)), std::min(box[1], std::min(line.mY1, line.mY2)), std::max(box[2], std::max(line.mX1, line.mX2)), std::max(box[3], std::max(line.mY1, line.mY2))};
            }
        }
        batBoxes.push_back(box);
    }
    mBatBoxes = batBoxes;
    if (!batBoxes.empty())
    {
        // (not one at a hoist that is climbed from a stand all the same: that hangs him there too, and longer. The
        // Scrabanian Temple's path 5, the hoist at 2613 with the bats of camera 2 on their way to it: "run to the
        // right jumping to the ledge and exiting the screen before those bats cause a problem")
        std::set<s32> climbed;
        for (const NavEdge& e : edges)
        {
            if (e.mKind == EdgeKind::eHoistUp)
            {
                climbed.insert(e.mTo);
            }
        }
        edges.erase(std::remove_if(edges.begin(), edges.end(), [&](const NavEdge& e)
                                   {
                                       const bool hoist = e.mFeature >= 0 && mInput.mFeatures[e.mFeature].mKind == FeatureKind::eHoist;
                                       const bool catches = (e.mKind == EdgeKind::eRunJump || e.mKind == EdgeKind::eHop) && e.mFeature >= 0 && (mInput.mFeatures[e.mFeature].mKind == FeatureKind::eEdge || hoist) &&
                                                            !(hoist && e.mKind == EdgeKind::eRunJump && climbed.count(e.mTo) != 0);
                                       if (!catches && !e.mHung)
                                       {
                                           return false;
                                       }
                                       // (hung, he is under the floor's edge: some 60 of him)
                                       const NavNode& to = mNodes[e.mTo];
                                       for (const std::array<s32, 4>& box : batBoxes)
                                       {
                                           if (to.mX >= box[0] - 30 && to.mX <= box[2] + 30 && to.mY + 60 >= box[1] && to.mY <= box[3])
                                           {
                                               return true;
                                           }
                                       }
                                       return false;
                                   }),
                    edges.end());
        // (a hoist climbed from a stand where they fly is kept, where it is the only way, but dear: hung under the ledge
        // he is set upon. The Stock Yards' way back, path 3: up the hoists of 3587 to the way out at 3687,216, past the
        // bats of 3532..3609, he died there over and over with the bird portal past the mines as the other way.)
        for (NavEdge& e : edges)
        {
            if (e.mKind == EdgeKind::eHoistUp && BatHung(e.mTo))
            {
                e.mCost += kBatHoistCost;
            }
        }
    }
}

} // namespace BotAe
