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

// Down onto a floor a Slog that is after him is loose on: not while it is (AO: a drop onto a chasing Slog's floor is
// priced instead, and a Slog lured onto a mine is no hindrance).
std::optional<CrossingVerdict> Domain::Builder::NeedNoSlogLooseOnTheFloorHeComesOnto(Crossing& crossing)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const NavEdge& e = *crossing.mE;
    std::vector<Goap::Fact>& pre = crossing.mPre;

    // (down onto a floor a Slog that is after him is loose on: not while it is)
    // (a Slog shut away from where he comes down, by a gate that is shut now, is not loose there: Zulag 8, whose
    // one long floor is cut into pens by slam doors that only the Mudokons' levers open)
    bool looseThere = false;
    if (nav.Nodes()[e.mFrom].mLine != nav.Nodes()[e.mTo].mLine)
    {
        const NavNode& to = nav.Nodes()[e.mTo];
        const auto range = mLooseAt.equal_range(to.mLine);
        for (auto it = range.first; it != range.second; ++it)
        {
            // (an idle one in AO: as OntoIdleAoSlogFloor has it, a way out between it and him is taken first)
            bool idle = false;
            for (const auto& sl : mIdleAoSlogs)
            {
                idle = idle || (sl.first == it->second.first && std::abs(sl.second - to.mY) <= 30);
            }
            const bool exitFirst = idle && !OntoIdleAoSlogFloor(nav, world, e);
            if (exitFirst || !FloorOpen(nav.Input(), world, it->second.first, to.mX, to.mY, it->second.second))
            {
                continue;
            }
            // (AO: one that is lured onto a mine (SlogMineLures): onto its floor where it is called from, for that,
            // and anywhere else on it once it is dead, not "while no Slog is loose" at all. The Stock Yards' path 4:
            // the Slog at 4389,216 and the mine left of it, and another Slog loose on the floor below, so that
            // nothing was ever crossed onto its floor. "When you anger him enough that he is chasing you...")
            bool lured = false;
            if (!nav.Input().mIsAe)
            {
                for (const SlogMine& lure : SlogMines(world, nav.Input().mIsAe))
                {
                    const Entity* slog = LureSlog(world, lure.mSlog);
                    const s32 bait = slog ? SlogMineBait(nav, world, lure) : -1;
                    if (bait < 0 || std::abs((slog->mLive ? slog->mLiveX : slog->CentreX()) - it->second.first) > 30)
                    {
                        continue;
                    }
                    lured = true;
                    // (anywhere on the floor it is called from: past it to there, and over the mine, is the lure too.
                    // Path 4's Slog at 2428 with the mine at 2376 on the far side of it from where he comes on.)
                    if (d.mRegions[e.mTo] != d.mRegions[bait] && nav.Nodes()[e.mTo].mLine != nav.Nodes()[bait].mLine)
                    {
                        pre.push_back({Key::Switch(World::HazardSwitch(lure.mSlog)), 1});
                    }
                    break;
                }
            }
            looseThere = looseThere || !lured;
        }
    }
    // (AO, saving them: the drop onto the floor of a Slog that is after him is not shut by it but priced (kChasedSlogDropCost): the way is dear,
    // not none. The Stock Yards' path 4 (Secret F) has its dash past the Slog, cheaper; the return's path 3 and 4 have no other way out and
    // took the drop, 1 to 2 deaths with the leave-as-it-leaps, as c121 did.)
    crossing.mChasedDrop = mSaves && !nav.Input().mIsAe && looseThere && OntoChasingAoSlogFloor(nav, world, e);
    const bool& chasedDrop = crossing.mChasedDrop;
    if (looseThere && !chasedDrop)
    {
        pre.push_back({Key::kSlogLoose, 0});
    }
    return std::nullopt;
}

} // namespace BotAe
