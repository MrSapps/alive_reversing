#include <cmath>
#include "../../TaskBase.hpp"
#include "../ClearSlig.hpp"
#include "../../../BeatWay.hpp"
#include "../../../ZWindow.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../FartFlight.hpp"
#include "../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../TaskHelpers.hpp"

namespace BotAe {

// Counts the frame of the errand; the Slig to shoot: where it is now, and whether it has been shot (gone, or dead and
// not about).
std::optional<TaskStep> ClearSligTask::CountTheFrameAndFindTheSligToShoot(Stepping& stepping)
{
    Bot& bot = stepping.mBot;
    const World& world = bot.GetWorld();
    const Entity*& target = stepping.mTarget;

    mLeverFrames += 2;
    // (the Slig to shoot: where it is now, on the floor of where it was seen last, and whether it is still about)
    stepping.mTargetAt = nullptr;
    const SligAt*& targetAt = stepping.mTargetAt;
    for (const SligAt& s : target ? world.mSligs : NoneOf<SligAt>())
    {
        const s32 tx = target->mLive ? target->mLiveX : target->CentreX();
        const s32 ty = target->mLive ? target->mLiveY : target->mY2;
        if (!s.mPossessed && std::abs(s.mX - tx) <= 60 && std::abs(s.mY - ty) <= 30)
        {
            targetAt = &s;
        }
    }
    stepping.mShot = target && (target->mGone || (!targetAt && target->mLive));
    return std::nullopt;
}

// AO: the first lever is pulled and a second is to be: on to it (Domain's take-over with two kennel levers).
std::optional<TaskStep> ClearSligTask::GoOnToTheSecondLever(Stepping& stepping)
{
    Bot& bot = stepping.mBot;
    const World& world = bot.GetWorld();
    const Entity*& lever = stepping.mLever;

    if (mLever != 0 && mLever2 != 0 && lever && world.Switch(lever->mSwitch, true) != 0)
    {
        // (AO: the second lever next, Domain's take-over with two kennel levers; what the first let out is shot on the way,
        // the ambush above, which keeps it here while they come)
        bot.Log("the Slig has pulled the lever: on to Lever#" + std::to_string(mLever2 - 1));
        mLever = mLever2;
        mLever2 = 0;
        mLeverFrames = 0;
        return TaskStep::Do(Prim::Wait(2));
    }
    return std::nullopt;
}

// AO: not got to in time and the plan's next steps need it: the task fails, it is not done.
std::optional<TaskStep> ClearSligTask::FailWhenTheLeverCannotBeGotTo(Stepping& stepping)
{
    Bot& bot = stepping.mBot;
    const World& world = bot.GetWorld();
    const Entity*& lever = stepping.mLever;

    // (AO: not got to in time, and the plan's next steps need it: failed, not done. Left in the Slig, he is chanted out of it
    // first, Bot::Replan. The Rupture Farms return's path 18: held short of the saw of 6673 till the 3000 frames were up.)
    if (!bot.IsAe() && mLever != 0 && lever && world.Switch(lever->mSwitch, true) == 0 && mLeverFrames > 3000)
    {
        return TaskStep::Failed("the Slig can't get to the lever");
    }
    return std::nullopt;
}

// The lever is pulled (or there is no getting to it): on as an ambush; AO, a lever that drops Sligs is kept for the
// next pull.
std::optional<TaskStep> ClearSligTask::EndTheErrandAtTheLever(Stepping& stepping)
{
    const SligAt& me = stepping.mMe;
    Bot& bot = stepping.mBot;
    const World& world = bot.GetWorld();
    const Entity*& lever = stepping.mLever;

    if (mLever != 0 && (!lever || world.Switch(lever->mSwitch, true) != 0 || mLeverFrames > 3000))
    {
        bot.Log(std::string("the Slig ") + (lever && world.Switch(lever->mSwitch, true) != 0 ? "has pulled the lever" : "can't get to the lever") + ": on as an ambush");
        // (AO: one that drops Sligs: kept for the next pull, DropStep)
        if (mDropSligs && lever && world.Switch(lever->mSwitch, true) != 0)
        {
            mDropOver = mDropLever == 0 ? 1000 : mDropOver;
            mDropLever = mLever;
            mDropAtX = me.mX;
            mDropFaceLeft = me.mFacingLeft;
        }
        mLever = 0;
        return TaskStep::Do(Prim::Wait(2));
    }
    return std::nullopt;
}

// AO: back at the stop it took the lift away from, or no getting there: done with it.
std::optional<TaskStep> ClearSligTask::EndTheLiftRideBack(Stepping& stepping)
{
    Bot& bot = stepping.mBot;
    const SligAt& me = stepping.mMe;
    const NavGraph& nav = bot.Nav();

    // (AO: back at the stop it took the lift away from, or no getting there: done with it)
    if (mLiftReturning && (mLiftBack < 0 || (std::abs(me.mY - nav.Nodes()[mLiftBack].mY) <= 12 && me.mMotion != 47 && me.mMotion != 48) || mLeverFrames > 3000))
    {
        bot.Log(std::string("the Slig ") + (mLeverFrames > 3000 ? "can't get the lift back" : "has brought the lift back") + ": on as an ambush");
        mLiftReturning = false;
        mLiftBack = -1;
        return TaskStep::Do(Prim::Wait(2));
    }
    return std::nullopt;
}

// AO, saving them: with the one shot, the next Slig level with it on its screen that does not fire at one taken over
// is shot, one after the other.
std::optional<TaskStep> ClearSligTask::ShootTheNextSligOfTheFloor(Stepping& stepping)
{
    Bot& bot = stepping.mBot;
    const SligAt& me = stepping.mMe;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const Entity*& target = stepping.mTarget;
    const bool& shot = stepping.mShot;

    // (AO, saving them: with the one shot, the next Slig level with it on its screen, that doesn't fire at one taken over: shot
    // one after the other, Domain's shoot of the whole floor)
    if (mAllOfFloor && !bot.IsAe() && mLever == 0 && mZoneCell == 0 && (!target || shot) && mShootNext.empty() && mAllShots < 8)
    {
        for (const SligAt& s : world.mSligs)
        {
            if (!s.mPossessed && !s.mAsleep && s.mId != 0 && s.mId + 1 != mShootSlig && s.mHalf == me.mHalf && std::abs(s.mY - me.mY) <= 30 && nav.CameraOf(s.mX, s.mY - 5) == nav.CameraOf(me.mX, me.mY - 5))
            {
                bot.Log("the Slig shoots the next one of its floor at " + std::to_string(s.mX));
                mShootSlig = s.mId + 1;
                mAllShots++;
                mLeverFrames = 0;
                return TaskStep::Do(Prim::Wait(2));
            }
        }
    }
    return std::nullopt;
}

// AO: the Slig is shot (or cannot be got to): on to the second one that is to be shot.
std::optional<TaskStep> ClearSligTask::GoOnToTheSecondSligToShoot(Stepping& stepping)
{
    Bot& bot = stepping.mBot;
    const Entity*& target = stepping.mTarget;
    const bool& shot = stepping.mShot;

    if (mLever == 0 && (!target || shot || mLeverFrames > 3000) && !mShootNext.empty())
    {
        // (AO: on to the second, Domain's SpawnedSligTakeOvers)
        bot.Log(std::string("the Slig ") + (shot ? "has shot the other" : "can't get to the other Slig") + ": on to Slig#" + std::to_string(mShootNext.front() - 1));
        mShootSlig = mShootNext.front();
        mShootNext.erase(mShootNext.begin());
        mLeverFrames = 0;
        return TaskStep::Do(Prim::Wait(2));
    }
    return std::nullopt;
}

// AO: with all shot, the lift it rode away from Abe's level is ridden back there first: he has no other way down.
std::optional<TaskStep> ClearSligTask::RideTheLiftBackToWhereAbeIs(Stepping& stepping)
{
    Bot& bot = stepping.mBot;
    const SligAt& me = stepping.mMe;
    const NavGraph& nav = bot.Nav();
    const Entity*& target = stepping.mTarget;
    const bool& shot = stepping.mShot;

    // (AO: and with all shot, the lift it rode away from Abe's level ridden back there first: he has no other way down. The
    // Rupture Farms return's path 4, the lift of 1439 and its lever of 44 beyond the wall at 1627: "Take the elevator down
    // to the next floor and kill the Slig here".)
    if (mLever == 0 && !mLiftReturning && mZoneCell == 0 && mLiftBack >= 0 && (!target || shot) && mShootNext.empty() && std::abs(me.mY - nav.Nodes()[mLiftBack].mY) > 12)
    {
        bot.Log("the Slig rides the lift back to " + std::to_string(nav.Nodes()[mLiftBack].mX) + "," + std::to_string(nav.Nodes()[mLiftBack].mY) + " for him");
        mShootSlig = 0;
        mLiftReturning = true;
        mLeverFrames = 0;
        return TaskStep::Do(Prim::Wait(2));
    }
    return std::nullopt;
}

// The Slig it was to shoot is shot (or cannot be got to): on as an ambush; AO, a Slog set on it is called back to be
// shot as it comes.
std::optional<TaskStep> ClearSligTask::EndTheErrandWhenTheOtherSligIsShot(Stepping& stepping)
{
    Bot& bot = stepping.mBot;
    const Entity*& target = stepping.mTarget;
    const bool& shot = stepping.mShot;

    if (mLever == 0 && !mLiftReturning && mZoneCell == 0 && (!target || shot || mLeverFrames > 3000))
    {
        bot.Log(std::string("the Slig ") + (shot ? "has shot the other" : "can't get to the other Slig") + ": on as an ambush");
        mShootSlig = 0;
        // (AO: the Slog set on it called back, to be shot as it comes: "Have him attack the other Slig before you kill him
        // and yourself")
        if (mSetSlog != 0 && mSetPhase < SetPhase::eCalledBack)
        {
            mSetPhase = SetPhase::eCalledBack;
            mSetFrames = 0;
            bot.Log("the Slig calls the Slog back: \"Here boy\"");
            return TaskStep::Do(Prim::Wait(12, Btn::eSpeak2));
        }
        return TaskStep::Do(Prim::Wait(2));
    }
    return std::nullopt;
}

} // namespace BotAe
