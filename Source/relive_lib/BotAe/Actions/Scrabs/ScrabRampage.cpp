#include <cmath>
#include "../TaskBase.hpp"
#include "ScrabRampage.hpp"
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

TaskStep ScrabRampageTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const Entity* first = world.Find(mScrab);
    if (!first)
    {
        return TaskStep::Failed("no such entity");
    }
    const s32 floorNode = nav.NodeAt(first->CentreX(), first->mY2, first->mHalf, 30);
    if (floorNode < 0)
    {
        return TaskStep::Failed("the Scrab is on no floor");
    }
    const s32 line = nav.Nodes()[floorNode].mLine;
    const s32 floorY = nav.Nodes()[floorNode].mY;
    const auto onFloor = [&](const Entity& e)
    {
        const s32 at = nav.NodeAt(e.CentreX(), e.mY2, e.mHalf, 30);
        return at >= 0 && nav.Nodes()[at].mLine == line;
    };
    const ScrabAt* me = nullptr;
    for (const ScrabAt& scrab : world.mScrabs)
    {
        me = scrab.mPossessed ? &scrab : me;
    }
    if (++mFrames > 9000)
    {
        return TaskStep::Failed("the Scrab took too long");
    }
    if (mPhase == 0)
    {
        if (!mGo)
        {
            mGo = GoToNode(mSpot);
        }
        TaskStep step;
        if (!RunGo(mGo, bot, lastFailed, step))
        {
            return step;
        }
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            return step;
        }
        mPhase = 1;
        bot.Log("over the Scrabs' floor: chanting to take one over");
    }
    if (mPhase == 1)
    {
        if (!me)
        {
            return TaskStep::Do(Prim::Wait(20, Btn::eChant));
        }
        // Which one it is: the entity it is nearest
        s32 best = 0;
        for (const Entity& e : world.mEntities)
        {
            if (e.mKind == EntityKind::eScrab && onFloor(e) && !world.mScrabsKilled.count(e.mId) && (mSelf == 0 || std::abs(e.CentreX() - me->mX) < best))
            {
                mSelf = e.mId;
                best = std::abs(e.CentreX() - me->mX);
            }
        }
        bot.Log("in Scrab #" + std::to_string(mSelf) + " at " + std::to_string(me->mX) + "," + std::to_string(me->mY));
        mPhase = 2;
        return TaskStep::Do(Prim::Wait(6));
    }
    if (mPhase == 4)
    {
        if (!me)
        {
            if (mShutIn)
            {
                return TaskStep::Failed("the Scrab got shut in before the floor was clear");
            }
            bot.Log("out of the Scrab, shut in at " + std::to_string(mTrapX));
            return TaskStep::Done();
        }
        return TaskStep::Do(Prim::Wait(20, Btn::eChant));
    }
    if (!me)
    {
        return TaskStep::Failed("lost the Scrab");
    }
    // (save_all, AE) Until the floor is clear the Scrab is kept out of the trap: short of the foot switch that
    // opens the trap's gate. A spinning run at a Scrab near the trap carried it over that switch, through the gate
    // and onto the one that shuts it, so it was shut in with the rest still loose and walked at the shut gate for
    // good (mudanchee_vault 6, the timing of the first kill).
    s32 trapSide = 0;
    s32 trapGate = 0;
    s32 limit = 0;
    if (mPhase == 2 && bot.IsAe() && bot.SavesMudokons())
    {
        s32 trapSwitch = 0;
        for (const Entity& off : world.mEntities)
        {
            if (off.mKind != EntityKind::eFootSwitch || off.mOp != 1 || !onFloor(off))
            {
                continue;
            }
            for (const NavFeature& gate : nav.Input().mFeatures)
            {
                if (gate.mKind == FeatureKind::eBarrier && gate.mSolid && gate.mSwitch == off.mSwitch)
                {
                    trapGate = (gate.mX1 + gate.mX2) / 2;
                    trapSide = off.CentreX() < trapGate ? -1 : 1;
                    trapSwitch = off.mSwitch;
                }
            }
        }
        if (trapSide != 0)
        {
            limit = trapGate - trapSide * 40;
            for (const Entity& on : world.mEntities)
            {
                if (on.mKind == EntityKind::eFootSwitch && on.mOp != 1 && on.mSwitch == trapSwitch && onFloor(on) && trapSide * (on.CentreX() - trapGate) < 0)
                {
                    limit = trapSide < 0 ? std::max(limit, on.mX2 + 40) : std::min(limit, on.mX1 - 40);
                }
            }
            bool shut = false;
            for (const NavFeature& gate : nav.Input().mFeatures)
            {
                shut = shut || (gate.mKind == FeatureKind::eBarrier && gate.mSolid && gate.mSwitch == trapSwitch && world.Switch(gate.mSwitch) != (gate.mStartClosed ? 1 : 0));
            }
            if (shut && trapSide * (me->mX - trapGate) > 12)
            {
                // (it can't get out: it is left there, and another Scrab is used if there is one)
                bot.Log("the Scrab is shut in at " + std::to_string(me->mX) + " with the floor not clear: letting it go");
                bot.ScrabParked(mSelf, me->mX);
                mShutIn = true;
                mPhase = 4;
                return TaskStep::Do(Prim::Wait(10));
            }
        }
    }
    // How far it may go towards the trap
    const auto room = [&]() -> s32
    {
        return trapSide < 0 ? me->mX - limit : limit - me->mX;
    };
    const auto hold = [&](s32 x, u32 extra, s32 frames) -> TaskStep
    {
        const s32 dir = x > me->mX ? 1 : -1;
        if (trapSide != 0 && dir == trapSide)
        {
            // (a run makes about eight a frame, a walk three)
            const bool run = (extra & Btn::eRun) != 0;
            const s32 allowed = room() / (run ? 8 : 3);
            if (allowed < frames)
            {
                if (allowed < (run ? 6 : 1))
                {
                    return TaskStep::Do(Prim::Wait(4));
                }
                frames = allowed;
            }
        }
        return TaskStep::Do(Prim::Wait(frames, static_cast<u32>(dir > 0 ? Btn::eRight : Btn::eLeft) | extra));
    };
    if (mPhase == 2)
    {
        // What is left to kill, the nearest first: another Scrab that is about or one the map has on this floor
        // and that has not been seen dead; then the Fleeches
        const Entity* target = nullptr;
        for (const Entity& e : world.mEntities)
        {
            const bool scrab = e.mKind == EntityKind::eScrab && e.mId != mSelf && !e.mGone && !world.mScrabsKilled.count(e.mId);
            const bool fleech = e.mKind == EntityKind::eFleech && !e.mGone && !world.mFleechKilled.count(e.mId);
            if ((scrab || fleech) && onFloor(e) && std::find(mLeft.begin(), mLeft.end(), e.mId) == mLeft.end() && (!target || std::abs(e.CentreX() - me->mX) < std::abs(target->CentreX() - me->mX)))
            {
                target = &e;
            }
        }
        if (!target)
        {
            // All dead: to the far side of the foot switch that shuts a gate, coming at it through that gate
            for (const Entity& off : world.mEntities)
            {
                if (off.mKind != EntityKind::eFootSwitch || off.mOp != 1 || !onFloor(off))
                {
                    continue;
                }
                for (const NavFeature& gate : nav.Input().mFeatures)
                {
                    if (gate.mKind == FeatureKind::eBarrier && gate.mSolid && gate.mSwitch == off.mSwitch)
                    {
                        const s32 gx = (gate.mX1 + gate.mX2) / 2;
                        mTrapSwitch = off.mSwitch;
                        mTrapX = off.CentreX() + (off.CentreX() < gx ? -1 : 1) * 40;
                    }
                }
            }
            if (mTrapSwitch == 0)
            {
                return TaskStep::Failed("no gate to shut the Scrab behind");
            }
            bot.Log("the floor is clear: the Scrab to " + std::to_string(mTrapX) + " behind the gate of switch " + std::to_string(mTrapSwitch));
            mPhase = 3;
            return TaskStep::Do(Prim::Wait(4));
        }
        const bool isScrab = target->mKind == EntityKind::eScrab;
        // Where it is now, if it is about
        s32 tx = target->CentreX();
        bool seen = false;
        if (isScrab)
        {
            for (const ScrabAt& other : world.mScrabs)
            {
                if (!other.mPossessed && std::abs(other.mY - floorY) <= 30 && (!seen || std::abs(other.mX - me->mX) < std::abs(tx - me->mX)))
                {
                    tx = other.mX;
                    seen = true;
                }
            }
        }
        else
        {
            for (const std::vector<RockAt>* list : {&world.mFleechesAsleep, &world.mFleechesAwake})
            {
                for (const RockAt& f : *list)
                {
                    if (std::abs(f.mY - floorY) <= 160 && std::abs(f.mX - target->CentreX()) <= 400 && (!seen || std::abs(f.mX - me->mX) < std::abs(tx - me->mX)))
                    {
                        tx = f.mX;
                        seen = true;
                    }
                }
            }
        }
        const s32 dist = std::abs(tx - me->mX);
        if (!seen && dist < 150)
        {
            // Where it should be and nothing there: dead
            bot.Log(std::string(isScrab ? "Scrab #" : "Fleech #") + std::to_string(target->mId) + " is dead");
            if (isScrab)
            {
                bot.ScrabKilled(target->mId);
            }
            else
            {
                bot.FleechKilled(target->mId);
            }
            mCharged = false;
            return TaskStep::Do(Prim::Wait(10));
        }
        // A Fleech that has got up onto a ledge is out of the Scrab's reach for good
        bool upOut = false;
        if (!isScrab && seen)
        {
            for (const std::vector<RockAt>* list : {&world.mFleechesAsleep, &world.mFleechesAwake})
            {
                for (const RockAt& f : *list)
                {
                    upOut = upOut || (f.mX == tx && f.mY < floorY - 40);
                }
            }
        }
        if (upOut)
        {
            bot.Log("Fleech #" + std::to_string(target->mId) + " has climbed out of the Scrab's reach: left");
            mLeft.push_back(target->mId);
            return TaskStep::Do(Prim::Wait(4));
        }
        // (save_all) One in the trap is out of reach as well: the Scrab is not to go in there
        if (trapSide != 0 && trapSide * (tx - trapGate) > 0)
        {
            bot.Log(std::string(isScrab ? "Scrab #" : "Fleech #") + std::to_string(target->mId) + " is in the trap, out of the Scrab's reach: left");
            mLeft.push_back(target->mId);
            return TaskStep::Do(Prim::Wait(4));
        }
        // (a Fleech that sleeps is come at like a Scrab, with the power and at a run: it wakes as the gate before
        // it opens and is up the nearest hoist in forty frames. One that is awake and near is stamped on.)
        if (!isScrab && (dist <= 60 || mFleechRuns >= 2))
        {
            if (dist > 8)
            {
                return hold(tx, 0, dist > 40 ? 4 : 1);
            }
            if (++mStamps > 60)
            {
                return TaskStep::Failed("the Scrab could not kill the Fleech");
            }
            return TaskStep::Do(Prim::Wait(mStamps % 2 ? 3 : 14, mStamps % 2 ? static_cast<u32>(Btn::eDown) : 0u));
        }
        if (!isScrab && mCharged && dist <= 110)
        {
            mFleechRuns++;
        }
        // Another Scrab: the howl first, from out of its reach, then at it at a run, spinning
        if (!mCharged)
        {
            const s32 away = tx > me->mX ? -1 : 1;
            if (seen && dist < 180 && (trapSide == 0 || away != trapSide || room() > 60))
            {
                // (too near to stand and howl: back off, but not into the trap)
                return TaskStep::Do(Prim::Wait(6, static_cast<u32>(tx > me->mX ? Btn::eLeft : Btn::eRight) | Btn::eRun));
            }
            if (!seen && dist > 260)
            {
                return hold(tx, 0, 4);
            }
            if (seen && dist > 320)
            {
                return hold(tx, 0, 4);
            }
            // (the howl is asked for with a press while it stands, and the power is there when it has howled)
            if (mHowl == 0)
            {
                if (me->mMotion != 0)
                {
                    return TaskStep::Do(Prim::Wait(2));
                }
                mHowl = 1;
                bot.Log("the Scrab howls for its power, " + std::to_string(dist) + " from Scrab #" + std::to_string(target->mId));
                return TaskStep::Do(Prim::Wait(2, Btn::eSpeak1));
            }
            if (mHowl == 1)
            {
                mHowl = me->mMotion == 26 ? 2 : (++mHowlWait > 20 ? 0 : 1);
                mHowlWait = mHowl == 1 ? mHowlWait : 0;
                return TaskStep::Do(Prim::Wait(1));
            }
            if (me->mMotion != 0 && ++mHowlWait < 80)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            mHowl = 0;
            mHowlWait = 0;
            mCharged = true;
            mAttacks = 0;
            return TaskStep::Do(Prim::Wait(1));
        }
        if (++mAttacks > 40)
        {
            mCharged = false;
            return TaskStep::Do(Prim::Wait(4));
        }
        if (dist > 110)
        {
            return hold(tx, Btn::eRun, 2);
        }
        mCharged = false;
        return hold(tx, Btn::eRun | Btn::eThrow, 34);
    }
    // To the trap: through the gate its other foot switch opens, over the one that shuts it
    if (std::abs(mTrapX - me->mX) > 12)
    {
        return hold(mTrapX, 0, std::abs(mTrapX - me->mX) > 40 ? 4 : 1);
    }
    bool shut = true;
    for (const NavFeature& gate : nav.Input().mFeatures)
    {
        if (gate.mKind == FeatureKind::eBarrier && gate.mSolid && gate.mSwitch == mTrapSwitch)
        {
            shut = world.Switch(gate.mSwitch) != (gate.mStartClosed ? 1 : 0);
        }
    }
    if (!shut)
    {
        return TaskStep::Failed("the gate did not shut behind the Scrab");
    }
    bot.ScrabParked(mSelf, me->mX);
    mPhase = 4;
    return TaskStep::Do(Prim::Wait(10));
}

} // namespace BotAe
