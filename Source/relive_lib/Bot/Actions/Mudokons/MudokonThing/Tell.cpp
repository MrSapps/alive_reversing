#include "../../../Domain.hpp"
#include "../../TaskBase.hpp"
#include "../Recruit.hpp"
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
#include "../../../Planner/DomainHelpers.hpp"

namespace Bot {

// Not where a Scrab gets at him as he chants or tells it: only on cells it can not get at, and reached over its
// floor, if need be as one timed stint.
bool Domain::Builder::IsOnAScrabsFloor(Rescuing& rescuing, s32 c)
{
// (not where a Scrab gets at him as he chants or tells it: only on cells it can't get at, and reached over its floor, if need be,
// as one timed stint, ScrabStint. The Scrabanian Temple's path 8, Secret C, the Scrab's floor under the ledge.)
    const NavGraph& nav = mNav;
    const World& world = mWorld;

    const NavNode& n = nav.Nodes()[static_cast<std::size_t>(c)];
    return ScrabReaches(nav, world, n.mX, n.mY, n.mHalf);
}

// The meat in hand is spent as he comes in through a bird portal onto the floor of a pack that is up, so the rescue
// is not counted as having it.
void Domain::Builder::FindWhetherTheMeatInHandIsSpentAsHeComesIn(Rescuing& rescuing)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;

    // (the meat in hand is spent as he comes in through a bird portal onto the floor of a pack that is up, so the rescue inside is not
    // counted as having it: the third trip, with the meat from the sack of the way there)
    rescuing.mArrivalSpends = false;
    bool& arrivalSpends = rescuing.mArrivalSpends;
    for (const NavEdge& pe : nav.Edges())
    {
        arrivalSpends = arrivalSpends || (pe.mKind == EdgeKind::ePortal && PackAwakeNear(nav, world, pe.mTo));
    }
}

// The nearest cell he can get to on its screen (or the knock cell), told from there.
void Domain::Builder::FindTheCellItIsToldFrom(Rescuing& rescuing, s32& tell)
{
    const Entity& entity = rescuing.mEntity;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const s32& node = rescuing.mNode;
    const bool& reachesMud = rescuing.mReachesMud;
    const s32& mudCam = rescuing.mMudCam;
    const s32& by = rescuing.mBy;
    const bool& pack = rescuing.mPack;
    s32& knockAt = rescuing.mKnockAt;
    const bool& knock = rescuing.mKnock;
    const std::vector<bool>& mudReach = rescuing.mMudReach;

    if ((by >= 0 && (!pack || world.ThrowablesAreMeat() || knock) && !IsOnAScrabsFloor(rescuing, by)) || (by < 0 && reachesMud))
    {
        for (std::size_t i = 0; i < nav.Nodes().size(); i++)
        {
            const NavNode& n = nav.Nodes()[i];
            if (AbeReaches(static_cast<s32>(i)) && (!knock || static_cast<s32>(i) == knockAt) && n.mHalf == entity.mHalf && !n.mHazard && !n.mRide && !n.mLow && nav.CameraOf(n.mX, n.mY - 5) == mudCam && !IsOnAScrabsFloor(rescuing, static_cast<s32>(i)) &&
                !(reachesMud && (n.mLine == nav.Nodes()[node].mLine || !mudReach[i])) &&
                (tell < 0 || std::abs(n.mX - nav.Nodes()[node].mX) < std::abs(nav.Nodes()[tell].mX - nav.Nodes()[node].mX)))
            {
                tell = static_cast<s32>(i);
            }
        }
    }
}

// Only the nearest Mudokon to the cell answers his hello: with another of it near, it is not told from there.
void Domain::Builder::DropTheCellWhenAnotherMudokonIsNearerToIt(Rescuing& rescuing, s32& tell)
{
    const Entity& entity = rescuing.mEntity;
    const NavGraph& nav = mNav;
    const World& world = mWorld;

    // (and only the nearest Mudokon to the cell answers his hello (RecruitTask::AoHelloBlocker): with another of its screen as
    // near, it is not told from there. The Scrabanian Temple's path 8: #8000 and #8010 on their ledge told from 1564,693, #8009
    // nearer, its hello cell of 1264 out of his reach, and the way back out over the Scrab's floor under them: died there 40 times.)
    if (tell >= 0)
    {
        const NavNode& tn = nav.Nodes()[static_cast<std::size_t>(tell)];
        const auto at = [](const Entity& e, bool wantX)
        {
            return e.mLive ? (wantX ? e.mLiveX : e.mLiveY) : (wantX ? e.CentreX() : e.mY2);
        };
        const s32 own = RecruitTask::AoDistance(tn.mX, tn.mY, at(entity, true), at(entity, false));
        for (const Entity& e : world.mEntities)
        {
            // (any other, as AoHelloBlocker counts them, of its screen or not: the Stock Yards' path 6, #7002 told from 1314,1177
            // with #7005 of the next screen nearer)
            if (e.mKind == EntityKind::eMudokon && !e.mGone && e.mId != entity.mId && RecruitTask::AoDistance(tn.mX, tn.mY, at(e, true), at(e, false)) <= own)
            {
                tell = -1;
                break;
            }
        }
        for (const World::ListenerAt& l : world.mListeners)
        {
            if (RecruitTask::AoDistance(tn.mX, tn.mY, l.mX, l.mY) <= own)
            {
                tell = -1;
            }
        }
    }
}

// He goes on from there to the cell he leads it by without a Scrab's floor on the way, or over it as a timed stint.
void Domain::Builder::DropTheCellWhenTheWayOnPassesAScrab(Rescuing& rescuing, s32& tell)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const s32& by = rescuing.mBy;

    // (and he goes on from there to the cell he leads it by without a Scrab's floor on the way, which nothing here times. The
    // Scrabanian Temple's path 8: #8009 told from 1614,693 and followed, its lead cell of 490,694 past the Scrab's floor of 795:
    // no route, and the Scrab had him on the way back out.)
    // (or over it as a timed stint from one ledge to the next, ScrabStint: the Scrabanian Temple's path 8, Secret C, "wait for the
    // Scrab to be facing right at the right edge of the screen then drop down and jump the gap running left")
    if (tell >= 0 && by >= 0 && !ClearOfScrabs(nav, world, tell, by) && !ScrabStint(nav, world, tell, by))
    {
        tell = -1;
    }
}

// On a floor he has only a far way onto: from a cell of its screen, as AoFarOnto has it.
void Domain::Builder::DropTheCellWhenItIsTooFarOntoItsFloor(Rescuing& rescuing, s32& tell)
{
    const NavGraph& nav = mNav;
    const s32& node = rescuing.mNode;
    const bool& reachesMud = rescuing.mReachesMud;

    if (tell >= 0 && reachesMud && !AoFarOnto(nav, tell, node))
    {
        tell = -1;
    }
}

// Told from that cell; the pack is fed, and he waits for the arrival where the sack needs it.
void Domain::Builder::TellItFromThatCell(Rescuing& rescuing, s32& tell)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    s32& askFrom = rescuing.mAskFrom;
    bool& feedPack = rescuing.mFeedPack;
    bool& needArrival = rescuing.mNeedArrival;
    const bool& pack = rescuing.mPack;
    s32& knockAt = rescuing.mKnockAt;
    const bool& knock = rescuing.mKnock;

    if (tell >= 0)
    {
        askFrom = tell;
        // (told from the knock cell with no meat in hand: the sack is what feeds them, nothing spent)
        feedPack = pack && !(knock && tell == knockAt);
        needArrival = mAbeNode >= 0 && NeedsLanding(pack, knock, tell == knockAt, PackAwakeNear(nav, world, mAbeNode));
    }
}

// AO, saving them: on a floor he can never get onto, told from a cell of its own screen he can get to, and brought
// along by his x onto the portal's screen.
void Domain::Builder::WorkOutWhereItIsToldFromInAo(Rescuing& rescuing)
{
    const Entity& entity = rescuing.mEntity;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const s32& node = rescuing.mNode;
    const Entity*& best = rescuing.mBest;
    const bool& reachesMud = rescuing.mReachesMud;
    bool& arrivalSpends = rescuing.mArrivalSpends;

    if (s32 tell = -1; mSaves && !nav.Input().mIsAe && !entity.mBlind && mAbeNode >= 0)
    {
        const s32 pnode = UseNode(nav, *best, nullptr);
        rescuing.mMudCam = nav.CameraOf(nav.Nodes()[node].mX, nav.Nodes()[node].mY - 5);
        const s32& mudCam = rescuing.mMudCam;
        rescuing.mBy = pnode >= 0 && d.mRegions[pnode] == d.mRegions[node] && nav.CameraOf(best->CentreX(), best->mY2 - 5) != mudCam
                           ? AoLeadByX(nav, node, best->mX1, best->CentreX(), best->mY2, best->mHalf, [this, &nav, &world, &rescuing](s32 c)
                                       { return AbeReaches(c) || (!IsOnAScrabsFloor(rescuing, c) && Walks(nav, world, mAbeNode, c, false)); })
                           : -1;
        const s32& by = rescuing.mBy;
        rescuing.mPack = by >= 0 && PackLevel(nav, world, by);
        const bool& pack = rescuing.mPack;
        // (AO, saving them: with no meat in hand, a meat sack over the pack's floor is knocked down for them instead, from the ledge it hangs over, and
        // he tells it from there: KnockSack. The Paramonian Temple's path 2, the second and third trips: "jump to the ledge ... jump to knock some meat".)
        rescuing.mKnockAt = -1;
        s32& knockAt = rescuing.mKnockAt;
        FindWhetherTheMeatInHandIsSpentAsHeComesIn(rescuing);
        rescuing.mKnock = pack && (world.mRocks <= 0 || arrivalSpends) && KnockSack(nav, world, &knockAt, mAbeNode, nullptr, true) != nullptr && knockAt >= 0 && AbeReaches(knockAt);
        // (the far case wants no lead by x: it comes down off its floor's end to him by itself as it follows, its way to the portal
        // being its own, RescueTask's call down)
        rescuing.mMudReach = reachesMud ? AoMudReach(nav, node) : std::vector<bool>();
        FindTheCellItIsToldFrom(rescuing, tell);
        DropTheCellWhenAnotherMudokonIsNearerToIt(rescuing, tell);
        DropTheCellWhenTheWayOnPassesAScrab(rescuing, tell);
        DropTheCellWhenItIsTooFarOntoItsFloor(rescuing, tell);
        TellItFromThatCell(rescuing, tell);
    }
}

} // namespace Bot
