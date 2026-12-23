#include <cmath>
#include "../TaskBase.hpp"
#include "LiftCall.hpp"
#include "Use.hpp"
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

namespace Bot {

TaskStep LiftCallTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const Entity* wheel = world.Find(mWheel);
    if (!wheel || mStop < 0 || mStop >= static_cast<s32>(nav.Input().mFeatures.size()))
    {
        return TaskStep::Failed("no such entity");
    }
    mLever = wheel->mKind == EntityKind::eLever;
    if (mLever)
    {
        return LeverNext(bot, lastFailed);
    }
    const NavFeature& stop = nav.Input().mFeatures[mStop];
    s32 stopY = 0;
    for (const NavNode& n : nav.Nodes())
    {
        stopY = n.mLiftStop == mStop ? n.mY : stopY;
    }
    if (mPhase == 0)
    {
        // Off: turned long enough
        if (!mOff)
        {
            mOff = std::make_unique<UseTask>(mWheel, 0);
        }
        const TaskStep step = mOff->Next(bot, lastFailed);
        if (step.mKind != TaskStep::Kind::eDone)
        {
            return step;
        }
        mOff.reset();
        mPhase = 1;
        mFrames = 0;
    }
    if (mPhase == 1)
    {
        // (let go, and off the wheel, before it is turned again)
        if (mFrames++ < 20 || !bot.Abe().Settled())
        {
            return mFrames < 200 ? TaskStep::Do(Prim::Wait(1)) : TaskStep::Failed("he didn't come off the wheel");
        }
        mPhase = 2;
        mFrames = 0;
    }
    if (mPhase == 2)
    {
        // On: turned till it is, and let go then (turned on, it would go off again)
        if (world.Switch(wheel->mSwitch) == 0)
        {
            return ++mFrames < 120 ? TaskStep::Do(Prim::Wait(1, Btn::eUp)) : TaskStep::Failed("switch " + std::to_string(wheel->mSwitch) + " didn't come on");
        }
        bot.Log("switch " + std::to_string(wheel->mSwitch) + " off and on again: the lift comes back to " + std::to_string(stopY));
        mPhase = 3;
        mFrames = 0;
    }
    if (world.LiftAtStop(stop.mX1, stop.mX2, stopY, stop.mA != 0))
    {
        return bot.Abe().Settled() ? TaskStep::Done() : TaskStep::Do(Prim::Wait(2));
    }
    return ++mFrames < 900 ? TaskStep::Do(Prim::Wait(2)) : TaskStep::Failed("the lift didn't come back");
}

TaskStep LiftCallTask::LeverNext(Bot& bot, const std::string& lastFailed)
{
    // A lever of a lift's mover (AE, World::mCallLifts): pulled, and the lift watched until it stands still. At the stop, that
    // is it; elsewhere, pulled again. (Which way the mover sends the lift for its switch depends on where it last sent it:
    // Zulag 10's lift at 1962, sent back up by a rewind with switch 74 on, came down to 1500 for switch 74 off.)
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const Entity* lever = world.Find(mWheel);
    const NavFeature& stop = nav.Input().mFeatures[mStop];
    s32 stopY = 0;
    for (const NavNode& n : nav.Nodes())
    {
        stopY = n.mLiftStop == mStop ? n.mY : stopY;
    }
    s32 y = -1;
    for (const LiftAt& lift : world.mLifts)
    {
        y = lift.mX1 <= stop.mX2 && lift.mX2 >= stop.mX1 ? lift.mY : y;
    }
    mStill = y == mLastY ? mStill + 1 : 0;
    mLastY = y;
    const bool there = world.LiftAtStop(stop.mX1, stop.mX2, stopY, stop.mA != 0);
    if (mPhase == 0)
    {
        if (there && mStill >= 10)
        {
            return bot.Abe().Settled() ? TaskStep::Done() : TaskStep::Do(Prim::Wait(1));
        }
        if (!there && mStill < 10 && mFrames++ < 120)
        {
            // (still on its way somewhere: where it ends up first)
            return TaskStep::Do(Prim::Wait(1));
        }
        if (there)
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        if (mPulls >= 4)
        {
            return TaskStep::Failed("the lift didn't come back");
        }
        if (!mOff)
        {
            mOff = std::make_unique<UseTask>(mWheel, world.Switch(lever->mSwitch) != 0 ? 0 : 1);
        }
        const TaskStep step = mOff->Next(bot, lastFailed);
        if (step.mKind != TaskStep::Kind::eDone)
        {
            return step;
        }
        mOff.reset();
        mPulls++;
        bot.Log("switch " + std::to_string(lever->mSwitch) + " now " + std::to_string(world.Switch(lever->mSwitch)) + ": is the lift coming back to " + std::to_string(stopY) + "?");
        mPhase = 1;
        mFrames = 0;
        mStill = 0;
    }
    // (given the time to set off, then until it stands still)
    if (mFrames++ < 30 || (mStill < 20 && mFrames < 900))
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    mPhase = 0;
    mFrames = 0;
    return TaskStep::Do(Prim::Wait(1));
}

} // namespace Bot
