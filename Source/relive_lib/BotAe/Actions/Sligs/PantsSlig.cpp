#include <cmath>
#include "../TaskBase.hpp"
#include "PantsSlig.hpp"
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

PantsSligTask::~PantsSligTask() = default;

TaskStep PantsSligTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    const Entity* lever = world.Find(mLever);
    const Entity* target = world.Find(mTarget);
    if (!lever || mHello < 0)
    {
        return TaskStep::Failed("no lever for the gate");
    }
    const NavNode& hello = nav.Nodes()[mHello];
    const s32 floorY = hello.mY;
    // The gate, the lift beyond it and its stop on the floor of the Slig to be got rid of
    s32 gateX = 0;
    bool gate = false;
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        if (f.mKind == FeatureKind::eBarrier && f.mSwitch == lever->mSwitch && f.mHalf == hello.mHalf && std::abs(f.mY2 - floorY) <= 30)
        {
            gateX = (f.mX1 + f.mX2) / 2;
            gate = true;
        }
    }
    const s32 side = gateX > hello.mX ? 1 : -1;
    s32 liftX = 0;
    s32 topY = 0;
    bool lift = false;
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        if (f.mKind != FeatureKind::eLiftStop || std::abs(f.mY1 - floorY) > 12 || (f.mX1 - gateX) * side <= 0)
        {
            continue;
        }
        for (const NavFeature& g : nav.Input().mFeatures)
        {
            if (target && g.mKind == FeatureKind::eLiftStop && std::abs(g.mX1 - f.mX1) <= 2 && std::abs(g.mY1 - target->mY2) <= 30)
            {
                liftX = (f.mX1 + f.mX2) / 2;
                topY = g.mY1;
                lift = true;
            }
        }
    }
    const SligAt* me = nullptr;
    for (const SligAt& s : world.mSligs)
    {
        if (s.mPossessed)
        {
            me = &s;
        }
    }
    if (mPhase < 3 && (!target || target->mGone))
    {
        return TaskStep::Done();
    }
    if (!gate || (!lift && mPhase < 7))
    {
        return TaskStep::Failed("no gate with a lift beyond it up to that Slig's floor");
    }
    switch (mPhase)
    {
        case 0:
        {
            if (bot.AbeNode() != mHello)
            {
                TaskStep step;
                if (!mGo)
                {
                    mGo = GoToNode(mHello);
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
            if (!abe.Settled())
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            mGo.reset();
            // Until it has called for help (its switch, which is the naked Slig's too): it has to see who said
            // it. Gone at once after the hello, it turned to look and called for nobody.
            bool called = false;
            for (const Entity& e : world.mEntities)
            {
                called = called || (e.mKind == EntityKind::eCrawler && e.mInputs[0] > 1 && world.Switch(e.mInputs[0]) != 0 &&
                                    std::find(world.mGlukkonHelp.begin(), world.mGlukkonHelp.end(), e.mInputs[0]) != world.mGlukkonHelp.end());
            }
            if (called || mWaits > 600)
            {
                mPhase = 1;
                mWaits = 0;
                bot.Log(called ? "the Glukkon has called for help: to the gate's lever" : "the Glukkon did not call for help");
                return TaskStep::Do(Prim::Wait(1));
            }
            if (mWaits % 90 == 0)
            {
                mWaits += 6;
                bot.Log("hello to the Glukkon from " + std::to_string(hello.mX) + "," + std::to_string(hello.mY) + ": its Slig is to come after him");
                return TaskStep::Do(Prim::Wait(6, Btn::eSpeak1));
            }
            mWaits += 2;
            return TaskStep::Do(Prim::Wait(2));
        }
        case 1:
        {
            // To where the lever is pulled from, at a run: the Slig has its pants some 280 frames after the hello
            const s32 at = Domain::UseNode(nav, *lever, nullptr);
            if (at < 0)
            {
                return TaskStep::Failed("no place to pull the gate's lever from");
            }
            if (bot.AbeNode() != at)
            {
                bot.RunFor(20);
                TaskStep step;
                if (!mGo)
                {
                    mGo = GoToNode(at);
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
            mGo.reset();
            mPhase = 2;
            mWaits = 0;
            return TaskStep::Do(Prim::Wait(1));
        }
        case 2:
        {
            // (come up a hoist to the lever he may hang from its edge still: up)
            if (abe.mMove == Move::eHang)
            {
                return TaskStep::Do(Prim::Wait(3, Btn::eUp));
            }
            // The Slig on that floor, through the gate: shut behind it
            if (world.Switch(lever->mSwitch) != 0)
            {
                mUse.reset();
                mPhase = 3;
                mWaits = 0;
                bot.Log("the gate is shut on the Slig: chanting to take it over");
                return TaskStep::Do(Prim::Wait(1));
            }
            bool through = false;
            for (const SligAt& s : world.mSligs)
            {
                through = through || (!s.mPossessed && s.mHalf == hello.mHalf && std::abs(s.mY - floorY) <= 30 && (s.mX - gateX) * side >= 40);
            }
            if (!through && !mUse)
            {
                if (++mWaits > 2400)
                {
                    return TaskStep::Failed("no Slig came through the gate");
                }
                return TaskStep::Do(Prim::Wait(1));
            }
            if (!mUse)
            {
                mUse = std::make_unique<UseTask>(mLever, 1);
            }
            const TaskStep step = mUse->Next(bot, lastFailed);
            if (step.mKind == TaskStep::Kind::eFailed)
            {
                return step;
            }
            return step.mKind == TaskStep::Kind::ePrim ? step : TaskStep::Do(Prim::Wait(1));
        }
        case 3:
        {
            if (me)
            {
                mPhase = 4;
                mWaits = 0;
                bot.Log("in the Slig at " + std::to_string(me->mX) + "," + std::to_string(me->mY) + ": to the lift at " + std::to_string(liftX));
                return TaskStep::Do(Prim::Wait(45));
            }
            if (++mWaits > 40)
            {
                return TaskStep::Failed("the chant took no Slig");
            }
            return TaskStep::Do(Prim::Wait(20, Btn::eChant));
        }
        case 4:
        {
            if (!me)
            {
                return TaskStep::Failed("the Slig was lost on its way to the lift");
            }
            // (it goes a cell at a time and takes the rope only within half a cell of the lift's middle,
            // Slig::GrabNearbyLift: let go of a cell short, it stops on the next)
            const s32 off = std::abs(me->mX - liftX);
            if (++mWaits > 600)
            {
                return TaskStep::Failed("the Slig did not get onto the lift");
            }
            if (off > 30)
            {
                return TaskStep::Do(Prim::Wait(2, me->mX < liftX ? Btn::eRight : Btn::eLeft));
            }
            if (me->mMotion != 0)
            {
                return TaskStep::Do(Prim::Wait(2));
            }
            if (off > 12)
            {
                return TaskStep::Do(Prim::Wait(1, me->mX < liftX ? Btn::eRight : Btn::eLeft));
            }
            mPhase = 5;
            mWaits = 0;
            return TaskStep::Do(Prim::Wait(4));
        }
        case 5:
        {
            if (!me)
            {
                return TaskStep::Failed("the Slig was lost on the lift");
            }
            if (std::abs(me->mY - topY) <= 3)
            {
                mPhase = 6;
                mWaits = 0;
                return TaskStep::Do(Prim::Wait(2));
            }
            if (++mWaits > 900)
            {
                return TaskStep::Failed("the lift did not get the Slig up");
            }
            // In sight of the top: on only with the other's back to the lift ("wait until he's turned left to rise
            // to the top": it shoots a Slig he is in). Else down out of its sight again.
            const SligAt* other = nullptr;
            for (const SligAt& s : world.mSligs)
            {
                if (!s.mPossessed && std::abs(s.mY - topY) <= 30)
                {
                    other = &s;
                }
            }
            // (held where it is, on the top's screen and under its floor: off that screen the other does not move
            // at all, and he would wait for ever)
            const s32 under = me->mY - topY;
            const bool faces = !other || (other->mFacingLeft == (liftX < other->mX)) || other->mMotion == 0;
            const bool sameScreen = nav.CameraOf(me->mX, me->mY - 5) == nav.CameraOf(me->mX, topY - 5);
            if (sameScreen && under > 60 && under <= 100 && faces && mWaits < 800)
            {
                return TaskStep::Do(Prim::Wait(2));
            }
            return TaskStep::Do(Prim::Wait(2, Btn::eUp));
        }
        case 6:
        {
            const SligAt* other = nullptr;
            for (const SligAt& s : world.mSligs)
            {
                if (!s.mPossessed && std::abs(s.mY - topY) <= 30)
                {
                    other = &s;
                }
            }
            if (!me)
            {
                return TaskStep::Failed("the Slig was shot at the top");
            }
            if (!other || ++mShots > 150)
            {
                mPhase = 7;
                mWaits = 0;
                bot.Log(other ? "the Slig at the top would not be shot: down again" : "the Slig at the top is shot: down again");
                return TaskStep::Do(Prim::Wait(10));
            }
            if (me->mFacingLeft != (other->mX < me->mX))
            {
                return TaskStep::Do(Prim::Wait(2, other->mX < me->mX ? Btn::eLeft : Btn::eRight));
            }
            return TaskStep::Do(Prim::Wait(2, Btn::eThrow));
        }
        case 7:
        {
            if (!me || std::abs(me->mY - floorY) <= 3 || ++mWaits > 600)
            {
                mPhase = 8;
                mWaits = 0;
                return TaskStep::Do(Prim::Wait(4));
            }
            return TaskStep::Do(Prim::Wait(2, Btn::eDown));
        }
        case 8:
        {
            if (!me)
            {
                mPhase = 9;
                mWaits = 0;
                return TaskStep::Do(Prim::Wait(10));
            }
            if (++mWaits > 30)
            {
                return TaskStep::Failed("the Slig wouldn't burst");
            }
            return TaskStep::Do(Prim::Wait(20, Btn::eChant));
        }
        default:
            if (abe.mMove != Move::eIdle && ++mWaits < 70)
            {
                return TaskStep::Do(Prim::Wait(10));
            }
            return target && !target->mGone && mShots > 150 ? TaskStep::Failed("the Slig on the lift's floor is still there") : TaskStep::Done();
    }
}

} // namespace BotAe
