#include <cmath>
#include "../../../TaskBase.hpp"
#include "../../../../Moves/GoTo.hpp"
#include "../../Recruit.hpp"
#include "../../Rescue.hpp"
#include "../../../Use/Use.hpp"
#include "../../../../BeatWay.hpp"
#include "../../../../ZWindow.hpp"
#include "../../../../Bot.hpp"
#include "../../../../Domain.hpp"
#include "../../../../ThrowArc.hpp"
#include "../../../../FartFlight.hpp"
#include "../../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../../TaskHelpers.hpp"

namespace BotAe {

// AE, saving them, the Brewery's Zulag 7: a group to ride a lift together: all listening and facing their way before
// the follow me.
bool RescueTask::WaitForAGroupToListenAndFaceTheirWay(LeadingBlind& leadingBlind)
{
    Bot& bot = leadingBlind.mBot;
    const Entity& mud = leadingBlind.mMud;
    const Entity& portal = leadingBlind.mPortal;
    const std::string& lastFailed = leadingBlind.mLastFailed;
    TaskStep& step = leadingBlind.mStep;
    const World& world = bot.GetWorld();
    const s32& cell = leadingBlind.mCell;

    // (c46: #1000 and #3003 both at 1537,1500, #3003 facing away; it turned at the follow me and set off 60 frames
    // after #1000, the wait said as #1000 came onto the lift of 1625..1701 left it at 1562, and each follow me after
    // that walked the one on the lift back off it towards him: the two swapped places until they were given up)
    const std::vector<const Entity*> group = BlindGroupBy(world, mud, 4 * cell);
    bool deaf = false;
    bool ready = true;
    for (const Entity* e : group)
    {
        deaf = deaf || e->mState / 100 != 4;
        ready = ready && e->mState / 100 == 4 && !e->mLiveMoving && e->mLiveFacingLeft == (mBlindDir < 0);
    }
    if (deaf && mBlindFaceHellos < 3)
    {
        mBlindFaceHellos++;
        bot.Log("all o' ya, said to the " + std::to_string(group.size()) + " blind Mudokons by the lift before the follow me");
        mRecruit = std::make_unique<RecruitTask>(mMud);
        mRecruit->SetSide(mBlindDir);
        mRecruit->SetAll(true);
        mRecruit->SetHelloOnly(true);
        mBlindFaceHelloing = true;
        mBlindPhase = eBlindBeingTold;
        mBlindAhead = false;
        return LeadBlind(bot, mud, portal, lastFailed, step);
    }
    if (!ready && ++mBlindFaceWaits < 150)
    {
        step = TaskStep::Do(Prim::Wait(1));
        return false;
    }
    bot.Log("the " + std::to_string(group.size()) + " blind Mudokons by the lift " + (ready ? "listen, facing their way" : "not all facing their way") + ": follow me (" + std::to_string(mBlindFaceWaits) + " frames waited)");
    mRecruit = std::make_unique<RecruitTask>(mMud);
    mRecruit->SetSide(mBlindDir);
    mBlindPhase = eBlindBeingTold;
    mBlindAhead = false;
    return LeadBlind(bot, mud, portal, lastFailed, step);
}

// A switch on its way was flipped: its steps are given, then a moment for what it sets through a timer.
bool RescueTask::WaitForTheSwitchOnItsWayToTakeEffect(LeadingBlind& leadingBlind)
{
    Bot& bot = leadingBlind.mBot;
    const Entity& mud = leadingBlind.mMud;
    const Entity& portal = leadingBlind.mPortal;
    const std::string& lastFailed = leadingBlind.mLastFailed;
    TaskStep& step = leadingBlind.mStep;

    if (mBlindFlip)
    {
        step = mBlindFlip->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim)
        {
            return false;
        }
        mBlindFlip.reset();
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            step = TaskStep::Failed("couldn't open the blind Mudokon's way: " + step.mWhy, step);
            return false;
        }
    }
    // (what the switch sets through a timer comes a moment after it)
    if (++mBlindWaits < 12)
    {
        step = TaskStep::Do(Prim::Wait(1));
        return false;
    }
    mBlindWaits = 0;
    mBlindPhase = eBlindWhereToNext;
    return LeadBlind(bot, mud, portal, lastFailed, step);
}

// Walking with it: Abe goes ahead of it, and says wait a cell or two before where it is to stop.
bool RescueTask::WalkAheadOfItAndSayWaitBeforeItsStop(LeadingBlind& leadingBlind)
{
    Bot& bot = leadingBlind.mBot;
    const Entity& mud = leadingBlind.mMud;
    const Entity& portal = leadingBlind.mPortal;
    const std::string& lastFailed = leadingBlind.mLastFailed;
    TaskStep& step = leadingBlind.mStep;
    const NavGraph& nav = bot.Nav();
    const s32& mudX = leadingBlind.mMudX;

    if (const std::optional<bool> outcome = FailWhenItIsLost(leadingBlind))
    {
        return *outcome;
    }
    // It stops when it walks off the screen with its back to Abe: so on ahead of it, if it has far to go
    const NavNode& stop = nav.Nodes()[mBlindStop];
    if (const std::optional<bool> outcome = GoOnAheadOfItWhenItHasFarToGo(leadingBlind))
    {
        return *outcome;
    }
    if (const std::optional<bool> outcome = GoOnWithTheWalkAheadOfIt(leadingBlind))
    {
        return *outcome;
    }
    if (const std::optional<bool> outcome = LeadTheOneInFrontOfItAtTheFeeCoDepot(leadingBlind))
    {
        return *outcome;
    }
    if (const std::optional<bool> outcome = KeepWalkingUntilItIsACellOrTwoFromTheStop(leadingBlind))
    {
        return *outcome;
    }
    mBlindPhase = eBlindWaitingUntilItStands;
    mBlindWaits = 0;
    mBlindStill = 0;
    mBlindLastX = mudX;
    if (const std::optional<bool> outcome = SayWaitToIt(leadingBlind))
    {
        return *outcome;
    }
    return LeadBlind(bot, mud, portal, lastFailed, step);
}

// Until it stands (or has fallen through the trap door and stands): then on to the trap door, or to the next stretch.
bool RescueTask::WaitUntilItStandsStill(LeadingBlind& leadingBlind)
{
    Bot& bot = leadingBlind.mBot;
    const Entity& mud = leadingBlind.mMud;
    const Entity& portal = leadingBlind.mPortal;
    const std::string& lastFailed = leadingBlind.mLastFailed;
    TaskStep& step = leadingBlind.mStep;
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const s32& mudNode = leadingBlind.mMudNode;
    const s32& mudX = leadingBlind.mMudX;

    // (AE, saving them, FeeCo's path 5: the one behind, if it still follows, is told to wait as well, once it is a cell
    // and a half from the stop. The ledge pair, seed 5 from c58's ender 14 save: both followed, #2007 fell onto the
    // portal's floor first and was told to wait, #2006 followed on after him to the shaft by 2112 and fell to its death,
    // 31 times, and the pair was given up.)
    if (mBlindBehind != 0 && mBlindPhase == eBlindWaitingUntilItStands)
    {
        const Entity* behind = world.Find(mBlindBehind);
        mBlindBehind = 0;
        if (behind && behind->mLive && behind->mFollowing && bot.IsAe() && bot.SavesMudokons() && world.mFeeco)
        {
            bot.Log("the blind Mudokon#" + std::to_string(behind->mId) + " behind still follows: wait is said to it too");
            mMud = behind->mId;
            mBlindBackTo = true;
            mBlindPhase = eBlindWalkingWithIt;
            mBlindAhead = true;
            mBlindWaits = 0;
            step = TaskStep::Do(Prim::Wait(1));
            return false;
        }
    }
    mBlindStill = mudX == mBlindLastX && !mud.mFollowing ? mBlindStill + 1 : 0;
    mBlindLastX = mudX;
    const bool fallen = mudNode >= 0 && nav.Nodes()[mudNode].mTrapDoor != mBlindTrap;
    if ((mBlindStill < 20 || (mBlindPhase == eBlindWaitingUntilItHasFallen && !fallen)) && ++mBlindWaits < 300)
    {
        step = TaskStep::Do(Prim::Wait(1));
        return false;
    }
    bot.Log("the blind Mudokon stands at " + std::to_string(mudX) + "," + std::to_string(mud.mLiveY));
    // (AE, saving them: on it is anywhere over the trap door, whichever cell it is nearest)
    const bool overTrap = mBlindTrap >= 0 && bot.IsAe() && bot.SavesMudokons() && mudX >= nav.Input().mFeatures[mBlindTrap].mX1 + 4 && mudX <= nav.Input().mFeatures[mBlindTrap].mX2 - 4;
    if (mBlindPhase == eBlindWaitingUntilItStands && mBlindTrap >= 0 && ((mudNode >= 0 && nav.Nodes()[mudNode].mTrapDoor == mBlindTrap) || overTrap))
    {
        mBlindPhase = eBlindOnTheTrapDoor;
    }
    else
    {
        mBlindPhase = eBlindWhereToNext;
    }
    return LeadBlind(bot, mud, portal, lastFailed, step);
}

// On the lift with it: the way to the lift's stop is gone, then on to the next stretch.
bool RescueTask::RideTheLiftWithIt(LeadingBlind& leadingBlind)
{
    Bot& bot = leadingBlind.mBot;
    const Entity& mud = leadingBlind.mMud;
    const Entity& portal = leadingBlind.mPortal;
    const std::string& lastFailed = leadingBlind.mLastFailed;
    TaskStep& step = leadingBlind.mStep;

    if (mGo)
    {
        step = mGo->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim)
        {
            return false;
        }
        mGo.reset();
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            return false;
        }
    }
    mBlindPhase = eBlindWhereToNext;
    return LeadBlind(bot, mud, portal, lastFailed, step);
}

// On the trap door: the lever or ring that opens it is used (AE, saving them, also one a timer passes the switch on
// to); with none, the lead fails.
bool RescueTask::OpenTheTrapDoorUnderIt(LeadingBlind& leadingBlind)
{
    TaskStep& step = leadingBlind.mStep;
    Bot& bot = leadingBlind.mBot;
    const Entity& mud = leadingBlind.mMud;
    const Entity& portal = leadingBlind.mPortal;
    const std::string& lastFailed = leadingBlind.mLastFailed;
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();

    const NavFeature& trap = nav.Input().mFeatures[mBlindTrap];
    for (const Entity& e : world.mEntities)
    {
        if ((e.mKind == EntityKind::eLever || e.mKind == EntityKind::ePullRing) && e.mSwitch == trap.mSwitch && e.mHalf == mud.mHalf)
        {
            const s32 node = Domain::UseNode(nav, e, nullptr);
            if (node >= 0 && nav.Nodes()[node].mTrapDoor < 0)
            {
                bot.Log("opening the trap door under the blind Mudokon with #" + std::to_string(e.mId));
                mUse = std::make_unique<UseTask>(e.mId, trap.mStartClosed ? 1 : 0);
                return LeadBlind(bot, mud, portal, lastFailed, step);
            }
        }
    }
    // (AE, saving them: or a lever whose switch a timer passes on to it: secret 6's trap door 17007 of 172, by
    // Lever#17002 of 170)
    s32 leverSwitch = 0;
    const Entity* relay = bot.IsAe() && bot.SavesMudokons() ? Domain::SwitchLever(world, trap.mSwitch, mud.mHalf, &leverSwitch) : nullptr;
    if (relay && leverSwitch != trap.mSwitch)
    {
        const s32 node = Domain::UseNode(nav, *relay, nullptr);
        if (node >= 0 && nav.Nodes()[node].mTrapDoor < 0)
        {
            bot.Log("opening the trap door under the blind Mudokon with #" + std::to_string(relay->mId) + " (switch " + std::to_string(leverSwitch) + ")");
            mUse = std::make_unique<UseTask>(relay->mId, world.Switch(leverSwitch) != 0 ? 0 : 1);
            return LeadBlind(bot, mud, portal, lastFailed, step);
        }
    }
    step = TaskStep::Failed("nothing opens the trap door under the Mudokon");
    return false;
}

} // namespace BotAe
