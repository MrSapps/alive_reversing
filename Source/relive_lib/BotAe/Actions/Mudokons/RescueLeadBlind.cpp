#include <cmath>
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"
#include "Recruit.hpp"
#include "Rescue.hpp"
#include "../Use/Use.hpp"
#include "../../BeatWay.hpp"
#include "../../ZWindow.hpp"
#include "../../Bot.hpp"
#include "../../Domain.hpp"
#include "../../ThrowArc.hpp"
#include "../../FartFlight.hpp"
#include "../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../TaskHelpers.hpp"
#include "../../../MapWrapper.hpp"

namespace BotAe {

bool RescueTask::ZulagSevenGroupRide(const Bot& bot) const
{
    return bot.IsAe() && bot.SavesMudokons() && bot.GetWorld().mBrewery && bot.Nav().Input().mPath == 6 && mAllHear && mLeadTo < 0 && mBlindRide >= 0 && mBlindStop >= 0 &&
           bot.Nav().Nodes()[mBlindStop].mLiftStop >= 0;
}

std::vector<const Entity*> RescueTask::BlindGroupBy(const World& world, const Entity& mud, s32 reach)
{
    std::vector<const Entity*> group;
    const s32 x = mud.mLive ? mud.mLiveX : mud.CentreX();
    const s32 y = mud.mLive ? mud.mLiveY : mud.mY2;
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind == EntityKind::eMudokon && e.mBlind && e.mLive && !e.mGone && e.mHalf == mud.mHalf && std::abs(e.mLiveY - y) <= 10 && std::abs(e.mLiveX - x) <= reach)
        {
            group.push_back(&e);
        }
    }
    return group;
}

const Entity* RescueTask::AoLeftOnFloor(const World& world, const NavGraph& nav, const Entity& mud, s32 endNode, s32 backFrom, const NavGraph::EdgeCost& abeCost)
{
    if (endNode < 0 || backFrom < 0)
    {
        return nullptr;
    }
    std::vector<s32> back;
    if (nav.FindPath(backFrom, endNode, abeCost, back) && Domain::NearWay(nav, back))
    {
        return nullptr;
    }
    const auto walks = [](const NavEdge& e) -> s32
    { return e.mKind == EdgeKind::eWalk ? e.mCost : -1; };
    const Entity* best = nullptr;
    s32 bestDist = 0;
    for (const Entity& e : world.mEntities)
    {
        if (e.mId == mud.mId || e.mKind != EntityKind::eMudokon || e.mGone || e.mRingGiver || e.mFollowing || e.mBlind || e.mMood != MudMood::eNormal || e.mHalf != mud.mHalf)
        {
            continue;
        }
        // (off his screen: where it was last seen, else where it was put)
        const bool seen = e.mLive || e.mLiveX != 0 || e.mLiveY != 0;
        const s32 ex = seen ? e.mLiveX : e.CentreX();
        const s32 ey = seen ? e.mLiveY : e.mY2;
        const s32 at = nav.NodeAt(ex, ey, e.mHalf, 10);
        std::vector<s32> way;
        if (at < 0 || (at != endNode && !nav.FindPath(endNode, at, walks, way)))
        {
            continue;
        }
        const s32 dist = std::abs(ex - nav.Nodes()[static_cast<std::size_t>(endNode)].mX);
        if (!best || dist < bestDist)
        {
            best = &e;
            bestDist = dist;
        }
    }
    return best;
}

const Entity* RescueTask::StragglerBy(const World& world, const Entity& mud, s32 x, s32 y, s32 reach)
{
    const Entity* best = nullptr;
    for (const Entity& e : world.mEntities)
    {
        if (&e == &mud || e.mKind != EntityKind::eMudokon || !e.mLive || e.mGone || e.mRingGiver || e.mFollowing || e.mHalf != mud.mHalf || std::abs(e.mLiveY - y) > 10 ||
            std::abs(e.mLiveX - x) > reach)
        {
            continue;
        }
        if (!best || std::abs(e.mLiveX - x) < std::abs(best->mLiveX - x))
        {
            best = &e;
        }
    }
    return best;
}

bool RescueTask::BlindWalkClearOfSweep(const SweepAt& sweep, s32 mudX, s32 mudY, s32 stopX)
{
    // (measured, Zulag 7's drills of 200 and Drill#11002: from the follow me decided on to the wait said a cell and a half
    // short of the stop, 68 frames for 38 (twice) and 59 for 13: off 54 frames on, at 25/9 a frame, Mudokon::Motion_1_WalkLoop)
    const s32 dir = stopX > mudX ? 1 : -1;
    const s32 dist = std::abs(stopX - mudX);
    const s32 early = 48;
    const s32 late = 62;
    const s32 last = late + dist * 10 / 24 + 4;
    for (s32 t = early; t <= last; t++)
    {
        // (its middle: as far as it may be by now, and as little)
        const s32 fast = std::min(dist, (t - early) * 3);
        const s32 slow = std::min(dist, std::max(0, (t - late) * 24 / 10));
        const s32 lo = std::min(mudX + dir * slow, mudX + dir * fast);
        const s32 hi = std::max(mudX + dir * slow, mudX + dir * fast);
        s32 x1 = 0;
        s32 y1 = 0;
        s32 x2 = 0;
        s32 y2 = 0;
        if (sweep.At(t, x1, y1, x2, y2) && hi >= x1 - 5 && lo <= x2 + 5 && y2 >= mudY - 60 && y1 <= mudY + 5)
        {
            return false;
        }
    }
    return true;
}

const Entity* RescueTask::BlindAheadOf(const World& world, const Entity& mud, s32 y, s32 dir)
{
    const Entity* front = nullptr;
    s32 frontX = mud.mLive ? mud.mLiveX : mud.CentreX();
    for (const Entity& e : world.mEntities)
    {
        if (&e != &mud && e.mKind == EntityKind::eMudokon && e.mBlind && e.mLive && !e.mGone && e.mFollowing && e.mHalf == mud.mHalf && std::abs(e.mLiveY - y) <= 10 &&
            (e.mLiveX - frontX) * dir > 0)
        {
            front = &e;
            frontX = e.mLiveX;
        }
    }
    return front;
}

} // namespace BotAe
