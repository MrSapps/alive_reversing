#include <cmath>
#include "../TaskBase.hpp"
#include "Zap.hpp"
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

TaskStep ZapWaitTask::Next(Bot& bot, const std::string&)
{
    const Entity* slig = bot.GetWorld().Find(mSlig);
    if (!slig || slig->mGone)
    {
        return TaskStep::Done();
    }
    if (mWaits == 0)
    {
        bot.Log("the walls are on across the floor of Slig#" + std::to_string(mSlig) + ": until it has walked into one");
    }
    // (one a Glukkon he is in has by it, the wall at its back: "Kill 'em" has it back into the wall as it shoots.
    // Zulag 9's first executive office: "Saying "Kill 'em" will then make him back into the electric fence and fry
    // himself.")
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const GlukkonAt* me = nullptr;
    for (const GlukkonAt& g : world.mGlukkons)
    {
        me = g.mPossessed ? &g : me;
    }
    for (const SligAt& s : me ? world.mSligs : NoneOf<SligAt>())
    {
        const SligAt* live = &s;
        if (live->mAsleep || live->mPossessed || std::abs(live->mY - me->mY) > 20 || nav.CameraOf(live->mX, live->mY - 5) != nav.CameraOf(me->mX, me->mY - 5))
        {
            continue;
        }
        bool behind = false;
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            const s32 wx = (f.mX1 + f.mX2) / 2;
            behind = behind || (f.mKind == FeatureKind::eBarrier && f.mBeam && f.mSwitch > 1 && bot.GetWorld().Switch(f.mSwitch) == (f.mStartClosed ? 0 : 1) && f.mHalf == me->mHalf &&
                                std::abs(f.mY2 - me->mY) <= 40 && (wx < live->mX) == (me->mX > live->mX) && std::abs(wx - live->mX) <= 60);
        }
        if (behind)
        {
            if (me->mFacingLeft != (live->mX < me->mX))
            {
                return TaskStep::Do(Prim::Wait(1, live->mX < me->mX ? Btn::eLeft : Btn::eRight));
            }
            // ("Hey" for its attention, then "Kill 'em" once it has turned to listen; the shot's recoil is the step
            // back into the wall, Slig::Motion_6_Shoot)
            if (++mOrders > 300)
            {
                return TaskStep::Failed("the Slig did not back into the wall");
            }
            if (mOrders % 40 == 1)
            {
                return TaskStep::Do(Prim::Wait(3, Btn::eSpeak1));
            }
            if (mOrders % 40 == 15)
            {
                bot.Log("the Glukkon at " + std::to_string(me->mX) + "," + std::to_string(me->mY) + ": \"Kill 'em\" to the Slig at " + std::to_string(live->mX) + ", the wall at its back");
                return TaskStep::Do(Prim::Wait(3, Btn::eSpeak5));
            }
            return TaskStep::Do(Prim::Wait(3));
        }
    }
    if (++mWaits > 60)
    {
        return TaskStep::Failed("the Slig did not walk into the wall");
    }
    return TaskStep::Do(Prim::Wait(10));
}

ZapPulseTask::~ZapPulseTask() = default;

bool ZapPulseTask::PullNow(s32 sligX, bool facingLeft, bool walking, s32 wallX, s32 lead)
{
    // (walking, a Slig goes 25/9 a frame (Slig.cpp, ScaleToGridSize / 9). The wall has what overlaps 4 either side of it
    // (ElectricWall.cpp), and a Slig's box is some 22 to 26 either side of its middle (measured: 1187..1235 at 1209): it has
    // the Slig if its middle is within 24 of it as the wall comes on, or in the few frames after (measured: on 2 frames after
    // the press, for some 25). Timed to come on with it well inside that.)
    const s32 dir = walking ? (facingLeft ? -1 : 1) : 0;
    const s32 from = sligX + dir * lead * 25 / 9;
    const s32 to = from + dir * 6 * 25 / 9;
    return std::max(from, to) >= wallX - 24 && std::min(from, to) <= wallX + 24;
}

TaskStep ZapPulseTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    const Entity* slig = world.Find(mSlig);
    const Entity* lever = world.Find(mLever);
    if (!slig || slig->mGone)
    {
        bot.Log("Slig#" + std::to_string(mSlig) + " is dead: the wall had it");
        return TaskStep::Done();
    }
    if (!lever || ++mFrames > 6000)
    {
        bot.ZapFailed(mSlig);
        return TaskStep::Failed("the Slig never walked into the wall");
    }
    const SligAt* live = nullptr;
    for (const SligAt& s : world.mSligs)
    {
        live = s.mId == mSlig ? &s : live;
    }
    const s32 frame = static_cast<s32>(abe.mFrame);
    // The hand stone by the lever first ("You can use the TV monitor here to see the current situation above"): the wall is
    // made only as its screen is shown, and it was not there to be pulsed when he came by way of the screens beside it
    if (!mLooked)
    {
        const Entity* stone = nullptr;
        for (const Entity& e : world.mEntities)
        {
            if (e.mKind == EntityKind::eHandStone && !e.mGone && std::abs(e.CentreX() - lever->CentreX()) <= 150 && std::abs(e.mY2 - lever->mY2) <= 30)
            {
                stone = &e;
            }
        }
        const s32 at = stone ? Domain::UseNode(nav, *stone, nullptr) : -1;
        if (at < 0)
        {
            mLooked = true;
            return Next(bot, lastFailed);
        }
        if (mLookStep == 0)
        {
            TaskStep step;
            if (!RunGo(mGo, bot, lastFailed, step))
            {
                return step;
            }
            if (bot.AbeNode() != at)
            {
                if (++mTries > 4)
                {
                    mLooked = true;
                    return Next(bot, lastFailed);
                }
                mGo = GoToNode(at);
                return Next(bot, lastFailed);
            }
            if (abe.mMove == Move::eCrouch)
            {
                return TaskStep::Do(Prim::Press(Btn::eUp));
            }
            if (!abe.Settled() || abe.mMove != Move::eIdle)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            bot.Log("HandStone#" + std::to_string(stone->mId) + " looked into first: the wall of Lever#" + std::to_string(mLever) + " is made as its screen is shown");
            mLookStep = 1;
            mTries = 0;
            return TaskStep::Do(Prim::Wait(3, Btn::eUp));
        }
        // (its pictures: a tap on, every 40 frames, till he is back, at most 10)
        if (mLookTaps > 0 && mLookTapNext && abe.Settled() && !abe.mTransition)
        {
            mLooked = true;
        }
        else if (mLookTaps < 10)
        {
            mLookTapNext = !mLookTapNext;
            if (mLookTapNext)
            {
                return TaskStep::Do(Prim::Wait(mLookTaps == 0 ? 60 : 40));
            }
            mLookTaps++;
            return TaskStep::Do(Prim::Wait(2, Btn::eConfirm));
        }
        else
        {
            mLooked = true;
        }
    }
    bool faceLeft = false;
    const s32 stand = Domain::UseNode(nav, *lever, &faceLeft);
    if (stand < 0)
    {
        return TaskStep::Failed("nowhere to pull the lever from");
    }
    if (mPhase == 0)
    {
        TaskStep step;
        if (!RunGo(mGo, bot, lastFailed, step))
        {
            return step;
        }
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            return step;
        }
        if (bot.AbeNode() != stand)
        {
            if (++mTries > 4)
            {
                return TaskStep::Failed("can't get to the lever");
            }
            mGo = GoToNode(stand);
            return Next(bot, lastFailed);
        }
        bot.Log("at Lever#" + std::to_string(mLever) + ", whose wall at " + std::to_string(mWallX) + " only flashes on: pulled as Slig#" + std::to_string(mSlig) + " walks into it");
        mPhase = 1;
    }
    // (what a pull does: the wall seen on, how long after the press and where the Slig is then; the timing from then on)
    if (mPhase == 2)
    {
        // (as it really is: World::Switch has walls that come and go as gates it takes as gone)
        if (world.Switch(lever->mSwitch, true) != 0 && mOnAt < mPressAt)
        {
            mOnAt = frame;
            bot.Log("the wall is on " + std::to_string(frame - mPressAt) + " frames after the press with Slig#" + std::to_string(mSlig) + " at " + std::to_string(mPressX) + ": it is at " +
                    (live ? std::to_string(live->mX) + (live->mFacingLeft ? " L" : " R") + " motion " + std::to_string(live->mMotion) : std::string("?")));
            mLead = std::max(2, std::min(40, frame - mPressAt));
        }
        if (++mWatch < 50)
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        if (mOnAt < mPressAt)
        {
            bot.Log("the pull of Lever#" + std::to_string(mLever) + " put no wall on (" + std::to_string(mPulls) + ")");
        }
        mPhase = 1;
    }
    if (mPulls >= 12)
    {
        bot.ZapFailed(mSlig);
        return TaskStep::Failed("the Slig was not zapped");
    }
    if (abe.mMove == Move::eCrouch)
    {
        return TaskStep::Do(Prim::Press(Btn::eUp));
    }
    if (!abe.Settled() || abe.mMove != Move::eIdle)
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    if (bot.AbeNode() != stand)
    {
        mPhase = 0;
        mGo = GoToNode(stand);
        return Next(bot, lastFailed);
    }
    if (abe.mFacingLeft != faceLeft)
    {
        return TaskStep::Do(Prim::Face(faceLeft));
    }
    if (!live || !live->mSeen || !PullNow(live->mX, live->mFacingLeft, live->mMotion == 2, mWallX, mLead))
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    mPulls++;
    mPressAt = frame;
    mPressX = live->mX;
    mWatch = 0;
    mPhase = 2;
    bot.Log("Lever#" + std::to_string(mLever) + " pulled with Slig#" + std::to_string(mSlig) + " at " + std::to_string(live->mX) + (live->mFacingLeft ? " L" : " R") + ", " + std::to_string(mLead) + " frames ahead");
    return TaskStep::Do(Prim::Press(Btn::eAction));
}

} // namespace BotAe
