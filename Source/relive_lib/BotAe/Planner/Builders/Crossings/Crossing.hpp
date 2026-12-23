#pragma once

#include "../../DomainHelpers.hpp"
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
#include "Helpers.hpp"
#include "Ways.hpp"

namespace BotAe {

// What a part of MakeAnActionOfEachWayBetweenTwoRegions says: nothing (the next part looks), or the end of this edge, or of all of them
enum class CrossingVerdict
{
    eSkipThisEdge,   // what is left of this edge is not looked at (a `continue`)
    eStopCrossing,   // no edge after this one is looked at (a `break`)
};

// One edge being made into actions: what the parts of MakeAnActionOfEachWayBetweenTwoRegions find out about it, in turn.
struct Domain::Builder::Crossing final
{
    Ways* mWays;   // what is known of the ways from region to region
    std::size_t mI;   // the edge's place in the list

    const NavEdge* mE{};   // the edge being made into actions (made by TakeTheEdgeIfItIsUsed)
    s32 mRf{};   // the region it starts from (made by TakeTheEdgeIfItIsUsed)
    s32 mRt{};   // the region it lands in (made by TakeTheEdgeIfItIsUsed)
    s32 mCondSwitch{};   // the switch of the condition the edge carries (made by LeaveAllButTheCheapestWayOfEachKind)
    s32 mCondValue{};   // the value that switch must have (made by LeaveAllButTheCheapestWayOfEachKind)
    bool mBarrier{};   // the edge carries a condition (made by LeaveAllButTheCheapestWayOfEachKind)
    std::vector<Goap::Fact> mPre{};   // what the crossing needs (made by NeedHisRegionAndTheMudokonsOfTheFloorAScrapHopLandsOnInAe)
    s32 mThroughGate{};   // the cost of going through a gate the Sligs are shut behind (made by ShutTheGateOnTheSligsOfAFloorUnderASecurityOrbFirst)
    std::vector<Goap::Fact> mOther{};   // what the second way (with a gate shut on the Scrab) needs (made by GoUnseenOrBehindAGateOntoAFloorALooseScrabReaches)
    bool mBoth{};   // there are two ways (made by GoUnseenOrBehindAGateOntoAFloorALooseScrabReaches)
    bool mChasedDrop{};   // the drop onto the floor of a Slog that is after him is priced, not shut (made by NeedNoSlogLooseOnTheFloorHeComesOnto)
    std::vector<Goap::Fact> mZapped{};   // the Sligs the electric walls of the landing get (made by FindTheSligsOnTheFloorElectricWallsGet)
    DomainStep mStep{};   // the step of the crossing (made by BeginTheStepAndPutTheWayThatDoesWithoutThePowerFirst)
    std::vector<Goap::Fact> mLandGuards{};   // the Sligs by the landing that are to be dead (made by NeedTheSligsHeHasRunFromOrThatAreOutAfterHimDeadInAo)
    std::vector<Goap::Fact> mSpawnGuards{};   // those of them that a spawner lets out (made by NeedTheSligsHeHasRunFromOrThatAreOutAfterHimDeadInAo)
    std::vector<Goap::Fact> mFacingGuards{};   // the Sligs that face where he lands (made by NeedTheSligsFacingWhereHeLandsDeadOrUnseen)
    std::vector<u32> mFacing{};   // their ids (made by NeedTheSligsFacingWhereHeLandsDeadOrUnseen)
    bool mSligFloor{};   // the floor is watched by Sligs with no shadow to go by (made by GoUnseenOrWithTheWatchersDeadFromOrOntoAFloorSligsWatch)
    bool mOverEdge{};   // in over a screen's edge in front of a Slig (made by MakeTheWaysWithTheSligsItLandsByDeadOrUnseen)
    s32 mFacingCost{};   // what the Sligs that face the landing add (made by MakeTheWaysWithTheSligsItLandsByDeadOrUnseen)
    s32 mBeatTo{};   // the floor a Slig walks that it lands on (made by PriceALandingOnTheBeatOfASligOrWithSlogsUpOn)
    s32 mSlogFloor{};   // what the Slogs up on the landing add (made by PriceALandingOnTheBeatOfASligOrWithSlogsUpOn)
    s32 mWokenBy{};   // the Slig the landing wakes (made by NeedTheSligAsleepAtHisLevelDeadBeforeHeLandsOrRidesInItsReach)
    s32 mBeat{};   // what the beats and the Slogs add (made by MakeTheWayWithTheSligsElectricWallsGetDead)
    std::vector<Goap::Fact> mGives{};   // what the crossing gives (made by GiveTheRegionHeLandsInAndTheSwitchOfAZoneThatShutsAWayInAo)
    std::vector<Goap::Fact> mSeenPre{};   // what the way with a cornered Paramite seen needs (made by KeepOffAFloorWhereAParamiteIsCorneredUnlessUnseenInAe)
    bool mParaCornered{};   // a Paramite is cornered where it lands (made by KeepOffAFloorWhereAParamiteIsCorneredUnlessUnseenInAe)
    s32 mCrossCost{};   // what the crossing costs (made by PriceAndNameTheCrossing)
    std::string mCrossName{};   // its name (made by PriceAndNameTheCrossing)
};

} // namespace BotAe
