#include "../../../Domain.hpp"
#include "../../../Actions/TaskBase.hpp"
#include "../../../BeatWay.hpp"
#include "../../../FollowBelow.hpp"
#include "../../../FartFlight.hpp"
#include "../../../ZCrossing.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../../GameType.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <tuple>
#include "../../DomainHelpers.hpp"

#include "Crossing.hpp"

namespace BotAe {

// Seen, onto the Scrab's floor and straight off it: to a cell of that floor the Scrab can't get to, timed against the
// Scrab.
std::optional<CrossingVerdict> Domain::Builder::MakeTheWayOntoAScrabsFloorAndStraightOffTimedAgainstTheScrab(Crossing& crossing)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const std::vector<NavEdge>& edges = mEdges;
    const NavEdge& e = *crossing.mE;
    std::vector<Goap::Fact>& pre = crossing.mPre;
    bool& both = crossing.mBoth;
    DomainStep& step = crossing.mStep;
    bool& sligFloor = crossing.mSligFloor;
    std::vector<Goap::Fact>& seenPre = crossing.mSeenPre;
    const bool& paraCornered = crossing.mParaCornered;

    // Or seen, onto the Scrab's floor and straight off it: to a cell of that floor a few along which the
    // Scrab can't get to (behind a wall, or under a block too low for it), timed against the Scrab
    // (`ScrabWaryTask`). The Mudanchee trial: "once you land, run and roll to the left".
    // (AE, saving them all: not where it is only a cornered Paramite that wants him unseen: there is no Scrab to dash
    // past, and the dash stops him by the Paramite. The Mudomo vault's path 7 from path 10: the drop of 1212,1400 onto
    // the Paramites' floor, "and on to 1212 past the Scrab", 17 deaths; run off the edge as before, it went on.)
    if (UnseenCost(pre) != 0 && !both && !sligFloor && !paraCornered)
    {
        const NavNode& landing = nav.Nodes()[e.mTo];
        const s32 cell = NavGraph::GridStep(landing.mHalf);
        s32 through = -1;
        const auto safe = [&](s32 n)
        {
            return !nav.Nodes()[n].mHazard && !ScrabReaches(nav, world, nav.Nodes()[n].mX, nav.Nodes()[n].mY, nav.Nodes()[n].mHalf, false);
        };
        // (along its floor, by a teleporter of that floor too, and through a gate a plate before it opens)
        {
            std::vector<s32> steps(nav.Nodes().size(), -1);
            std::vector<s32> queue{e.mTo};
            steps[e.mTo] = 0;
            for (std::size_t q = 0; q < queue.size() && through < 0; q++)
            {
                const s32 n = queue[q];
                const NavNode& at = nav.Nodes()[n];
                if (n != e.mTo && steps[n] <= 30 && safe(n))
                {
                    through = n;
                    // (past the plate that shuts the gate behind him, if there is one just beyond it)
                    for (const NavFeature& plate : nav.Input().mFeatures)
                    {
                        const s32 px = (plate.mX1 + plate.mX2) / 2;
                        // (one that works a gate he has come through)
                        bool gateBefore = false;
                        for (const NavFeature& gate : nav.Input().mFeatures)
                        {
                            const s32 gx = (gate.mX1 + gate.mX2) / 2;
                            gateBefore = gateBefore || (gate.mKind == FeatureKind::eBarrier && gate.mSwitch == plate.mSwitch && gx > std::min(landing.mX, px) && gx < std::max(landing.mX, px));
                        }
                        const s32 past = gateBefore && plate.mKind == FeatureKind::ePlate && plate.mHalf == at.mHalf && std::abs(plate.mY2 - at.mY) <= 30 && std::abs(px - at.mX) <= 5 * cell ?
                                             nav.NodeAt(px + (px >= at.mX ? cell : -cell), at.mY, at.mHalf, 5) :
                                             -1;
                        if (past >= 0 && nav.Nodes()[past].mLine == at.mLine && safe(past))
                        {
                            through = past;
                        }
                    }
                    break;
                }
                if (steps[n] >= 30)
                {
                    continue;
                }
                for (s32 j = at.mFirstEdge; j < at.mFirstEdge + at.mEdgeCount && through < 0; j++)
                {
                    const NavEdge& on = edges[j];
                    if (nav.Condition(on, nullptr, nullptr))
                    {
                        continue;
                    }
                    // (off it there by a well or up a ledge)
                    if ((on.mKind == EdgeKind::eWell || on.mKind == EdgeKind::eHoistUp) && nav.Nodes()[on.mTo].mLine != landing.mLine && steps[n] <= 12 && safe(on.mTo))
                    {
                        through = on.mTo;
                    }
                    else if ((on.mKind == EdgeKind::eWalk || on.mKind == EdgeKind::eRoll || on.mKind == EdgeKind::eTeleport) && nav.Nodes()[on.mTo].mLine == landing.mLine && steps[on.mTo] < 0)
                    {
                        steps[on.mTo] = steps[n] + 1;
                        queue.push_back(on.mTo);
                    }
                }
            }
        }
        if (through >= 0)
        {
            std::vector<Goap::Fact> seenPre;
            for (const Goap::Fact& f : pre)
            {
                if (!(f == Goap::Fact{Key::kInvisNow, 1}))
                {
                    seenPre.push_back(f);
                }
            }
            DomainStep timed = step;
            timed.mOther = static_cast<u32>(through) + 1;
            add("Cross " + nav.EdgeName(e) + " " + std::to_string(nav.Nodes()[e.mFrom].mX) + "," + std::to_string(nav.Nodes()[e.mFrom].mY) + "->" + std::to_string(landing.mX) + "," + std::to_string(landing.mY) + " and on to " + std::to_string(nav.Nodes()[through].mX) + " past the Scrab",
                seenPre, {regionFact(through)}, 700 + e.mCost, timed);
        }
    }
    return std::nullopt;
}

} // namespace BotAe
