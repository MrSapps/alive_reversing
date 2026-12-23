#include <cmath>
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"
#include "SligDrop.hpp"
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

namespace BotAe {

SligDropTask::~SligDropTask() = default;

TaskStep SligDropTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const Entity* lever = world.Find(mLever);
    const Entity* slig = world.Find(mSlig);
    if (!lever || !slig)
    {
        return TaskStep::Failed("no such entity");
    }
    const NavFeature& door = nav.Input().mFeatures[mDoor];
    if (++mFrames > 3000)
    {
        return TaskStep::Failed("the Slig never was on the trap door");
    }
    // The lever under way
    if (mUse)
    {
        // (how long the pull takes to set the switch: what the next one is timed by)
        if (mPulledAt > 0 && world.Switch(lever->mSwitch, true) != mWas)
        {
            mDelay = std::max(4, static_cast<s32>(bot.Abe().mFrame) - mPulledAt);
            mPulledAt = 0;
        }
        const TaskStep step = mUse->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim)
        {
            return step;
        }
        mUse.reset();
        mAfter = 60;
        return TaskStep::Do(Prim::Wait(1));
    }
    // Any Slig left on the door's floor by it
    const SligAt* on = nullptr;
    bool about = false;
    for (const SligAt& s : world.mSligs)
    {
        if (s.mPossessed || s.mHalf != door.mHalf || std::abs(s.mY - door.mY1) > 30 || std::abs(s.mX - (door.mX1 + door.mX2) / 2) > 400)
        {
            continue;
        }
        if (!Tracks(s.mId, mSlig, !bot.IsAe() && bot.SavesMudokons()))
        {
            continue;
        }
        about = true;
        // (where it will be when the door opens, at the pace it goes now: pulled as it is on the door it has
        // walked off it by then)
        // (its pace over the frames since it was last looked at)
        const s32 frames = std::max(1, static_cast<s32>(bot.Abe().mFrame) - mLastFrame);
        const s32 pace10 = mLastX != 0 && std::abs(s.mX - mLastX) < 12 * frames ? (s.mX - mLastX) * 10 / frames : 0;
        const s32 pace = pace10;
        // (a meat saw is down far enough to kill some 6 frames after its switch is set, and for as long again)
        const s32 then = s.mX + pace10 * (mDelay + (door.mKind == FeatureKind::eSaw ? 6 : 0)) / 10;
        mLastX = s.mX;
        mLastFrame = static_cast<s32>(bot.Abe().mFrame);
        if (pace != 0 && then >= door.mX1 + 4 && then <= door.mX2 - 4)
        {
            on = &s;
        }
        // (AE, saving them, in FeeCo: or stood on it at the end of its beat, its back to him: the lobby's Secret 26, the
        // Slig of 1587..1712,360 stands at 1712 over the trap door of 1700 before it turns)
        if (pace == 0 && bot.IsAe() && bot.SavesMudokons() && world.mFeeco && s.mX >= door.mX1 && s.mX <= door.mX2 && s.mFacingLeft == (s.mX < bot.Abe().mX) && s.mMotion != 5)
        {
            on = &s;
        }
        // (AO, saving them: its own Slig turned round twice at the door's end of its beat and never was on the door: its
        // beat ends short of it, Domain::AoBeatReaches)
        if (!bot.IsAe() && bot.SavesMudokons() && s.mId == mSlig && !s.mAsleep)
        {
            mBeenOn = mBeenOn || (s.mX >= door.mX1 + 4 && s.mX <= door.mX2 - 4);
            const s32 facing = s.mFacingLeft ? 1 : 0;
            const bool doorSide = (s.mX < door.mX1) == s.mFacingLeft; // left of the door and facing left (or right of it, facing right): its back to it
            if (mFacing >= 0 && facing != mFacing && doorSide && !mBeenOn && std::abs(s.mX - (door.mX1 + door.mX2) / 2) <= 150)
            {
                mShortTurns++;
            }
            mFacing = facing;
        }
    }
    if (mAfter > 0)
    {
        if (--mAfter > 0)
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        if (slig->mGone || !about)
        {
            bot.Log(door.mKind == FeatureKind::eSaw ? "the Slig is under the saw" : "the Slig is down the trap door");
            // (AE, saving them, in FeeCo: one alive on the floor under the door is not rid of: the lobby's Secret 26, the
            // top Slig let down onto the floor of the other, both taken over from up there next)
            bool below = false;
            for (const SligAt& s : world.mSligs)
            {
                below = below || (bot.IsAe() && bot.SavesMudokons() && world.mFeeco && !slig->mGone && s.mHalf == door.mHalf && s.mY - door.mY1 > 40 && s.mY - door.mY1 < 160 &&
                                  std::abs(s.mX - (door.mX1 + door.mX2) / 2) <= 60);
            }
            if (!below)
            {
                bot.FleechKilled(mSlig);
            }
            return TaskStep::Done();
        }
    }
    if (slig->mGone)
    {
        return TaskStep::Done();
    }
    const s32 at = Domain::UseNode(nav, *lever, nullptr);
    if (bot.AbeNode() != at)
    {
        TaskStep step;
        if (!mGo)
        {
            mGo = std::make_unique<GoToTask>("to the trap door's lever", [at](s32 n)
                                             { return n == at; });
        }
        if (!RunGo(mGo, bot, lastFailed, step))
        {
            return step;
        }
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            return step;
        }
        return TaskStep::Do(Prim::Wait(1));
    }
    // (AO, saving them: the Slig asleep, a word wakes it to walk its beat (AO Slig::Brain_Sleeping: kEventSpeaking on its
    // screen), Domain's SligDrop. "Wait": the word a Mudokon at its work doesn't answer.)
    if (!bot.IsAe() && bot.SavesMudokons() && bot.Abe().Settled() && mWakeWords < 5)
    {
        bool asleep = false;
        for (const SligAt& s : world.mSligs)
        {
            asleep = asleep || (s.mId == mSlig && s.mAsleep);
        }
        if (asleep && mWakeWait-- <= 0)
        {
            mWakeWords++;
            mWakeWait = 60;
            bot.Log("the Slig of the trap door is asleep: a word to wake it");
            return TaskStep::Do(Prim::Press(bot.SpeakWait(), 6));
        }
    }
    if (mShortTurns >= 2 && mPulls == 0)
    {
        return TaskStep::Failed("the Slig's beat turns short of the trap door");
    }
    if (!on || !bot.Abe().Settled())
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    if (++mPulls > 8)
    {
        return TaskStep::Failed("the trap door did not take the Slig");
    }
    bot.Log("the Slig at " + std::to_string(on->mX) + " will be on the trap door in " + std::to_string(mDelay) + " frames: the lever");
    mPulledAt = static_cast<s32>(bot.Abe().mFrame);
    mWas = world.Switch(lever->mSwitch, true);
    mUse = std::make_unique<UseTask>(mLever, world.Switch(lever->mSwitch) ? 0 : 1);
    return TaskStep::Do(Prim::Wait(1));
}

} // namespace BotAe
