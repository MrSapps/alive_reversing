#include <cmath>
#include "../TaskBase.hpp"
#include "ScrabHunt.hpp"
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

ScrabHuntTask::~ScrabHuntTask() = default;

// How many ways on and off its floor the stretch of it about x has, between the gates either side
static s32 StretchWays(const NavGraph& nav, s32 line, s32 x, s32 y, bool half, s32& lo, s32& hi)
{
    lo = -100000;
    hi = 100000;
    for (const NavFeature& g : nav.Input().mFeatures)
    {
        const s32 gx = (g.mX1 + g.mX2) / 2;
        if (g.mKind == FeatureKind::eBarrier && g.mSolid && g.mHalf == half && std::abs(g.mY2 - y) * (half ? 2 : 1) <= 30)
        {
            lo = gx < x ? std::max(lo, gx) : lo;
            hi = gx > x ? std::min(hi, gx) : hi;
        }
    }
    s32 ways = 0;
    for (const NavEdge& e : nav.Edges())
    {
        const NavNode& a = nav.Nodes()[e.mFrom];
        const NavNode& b = nav.Nodes()[e.mTo];
        const bool off = a.mLine == line && b.mLine != line && a.mX > lo && a.mX < hi;
        const bool on = b.mLine == line && a.mLine != line && b.mX > lo && b.mX < hi;
        ways += off || on ? 1 : 0;
    }
    return ways;
}

ScrabHuntTask::Led ScrabHuntTask::LedLeft(const World& world, s32 scrabX, s32 floorY, bool half, bool anyToGoFor)
{
    if (anyToGoFor)
    {
        return Led::eNear;
    }
    const s32 scale = half ? 2 : 1;
    for (const RockAt& f : world.mFleechesAwake)
    {
        if (f.mHalf == half && std::abs(f.mX - scrabX) * scale < 1000 && (f.mClimbing || std::abs(f.mY - floorY) * scale > 40))
        {
            return Led::eOffFloor;
        }
    }
    return Led::eNone;
}

TaskStep ScrabHuntTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const Entity* home = world.Find(mScrab);
    if (!home)
    {
        return TaskStep::Failed("no such entity");
    }
    const s32 scale = home->mHalf ? 2 : 1;
    if (!mSet)
    {
        mSet = true;
        const ScrabAt* own = world.ScrabOf(mScrab);
        mHomeX = own ? own->mX : home->CentreX();
        const s32 under = nav.NodeAt(mHomeX, own ? own->mY : home->mY2, home->mHalf, 30);
        if (under < 0)
        {
            return TaskStep::Failed("the Scrab is on no floor");
        }
        mLine = nav.Nodes()[under].mLine;
        mFloorY = nav.Nodes()[under].mY;
        for (const Entity& f : world.mEntities)
        {
            if (mLed)
            {
                break;
            }
            const s32 at = f.mKind == EntityKind::eFleech && !f.mGone && f.mInputs[1] == 0 && f.mHalf == home->mHalf && world.mFleechKilled.count(f.mId) == 0 ? nav.NodeAt(f.CentreX(), f.mY2, f.mHalf, 30) : -1;
            if (at >= 0 && nav.Nodes()[at].mLine == mLine && !Domain::WallBetween(nav, mHomeX, f.CentreX(), mFloorY, home->mHalf))
            {
                mGroup.push_back(f.mId);
            }
        }
        if (mGroup.empty())
        {
            return TaskStep::Done();
        }
        mGo = GoToNode(mSpot);
    }
    const ScrabAt* me = nullptr;
    for (const ScrabAt& scrab : world.mScrabs)
    {
        me = scrab.mPossessed ? &scrab : me;
    }
    // Fails, but lets the Scrab go first when Abe is in it
    const auto failOut = [&](const std::string& why) -> TaskStep
    {
        if (!me)
        {
            return TaskStep::Failed(why);
        }
        mFailWhy = why;
        mParked = false;
        mPhase = 4;
        return TaskStep::Do(Prim::Wait(10));
    };
    if (++mFrames > 6000 && mPhase != 4)
    {
        return failOut("the Scrab took too long");
    }
    // Along the floor as the Scrab: walking while a direction is held, and it runs on a little when let go
    const auto walkTo = [&](s32 x, s32 within, bool& there, bool far = false) -> TaskStep
    {
        const s32 dx = x - me->mX;
        there = std::abs(dx) <= within;
        // (at a run while it is far: it slides on some way when let go)
        const u32 run = far && std::abs(dx) * scale > 200 ? static_cast<u32>(Btn::eRun) : 0u;
        return TaskStep::Do(Prim::Wait(there ? 6 : (std::abs(dx) * scale > 40 ? 4 : 1), there ? 0u : static_cast<u32>(dx > 0 ? Btn::eRight : Btn::eLeft) | run));
    };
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
        mPhase = 1;
        bot.Log("on Scrab #" + std::to_string(mScrab) + "'s screen: chanting to take it over when it is the one a chant takes");
    }
    if (mPhase == 1)
    {
        if (me)
        {
            if (me->mId != mScrab)
            {
                bot.Log("in Scrab #" + std::to_string(me->mId) + ", not #" + std::to_string(mScrab) + ": letting it go");
                mWrong = true;
                mPhase = 4;
                return TaskStep::Do(Prim::Wait(10));
            }
            bot.Log("in Scrab #" + std::to_string(mScrab) + " at " + std::to_string(me->mX) + "," + std::to_string(me->mY) + ": to the " + std::to_string(mGroup.size()) + " Fleeches of its floor");
            mPhase = 2;
            return TaskStep::Do(Prim::Wait(4));
        }
        // The one a chant takes (Abe::FindObjectToPossess): on his screen, one of his size before any other, the
        // nearest of those
        const AbeState& abe = bot.Abe();
        const s32 cam = nav.CameraOf(abe.mX, abe.mY - 5);
        const ScrabAt* takes = nullptr;
        s64 best = 0;
        for (const ScrabAt& scrab : world.mScrabs)
        {
            if (nav.CameraOf(scrab.mX, scrab.mY - 5) != cam)
            {
                continue;
            }
            const s64 dx = scrab.mX - abe.mX;
            const s64 dy = scrab.mY - abe.mY;
            const s64 dist = dx * dx + dy * dy;
            const bool mine = scrab.mHalf == abe.mHalfScale;
            const bool had = takes && takes->mHalf == abe.mHalfScale;
            if (!takes || (mine && !had) || (mine == had && dist < best))
            {
                takes = &scrab;
                best = dist;
            }
        }
        if (takes && takes->mId == mScrab)
        {
            return TaskStep::Do(Prim::Wait(20, Btn::eChant));
        }
        if (++mWaits > 150)
        {
            return TaskStep::Failed("Scrab #" + std::to_string(mScrab) + " is not the one a chant would take from here");
        }
        return TaskStep::Do(Prim::Wait(10));
    }
    if (mPhase == 4)
    {
        if (me)
        {
            if (++mOutWaits > 60)
            {
                return TaskStep::Failed(mFailWhy.empty() ? "could not leave the Scrab" : mFailWhy);
            }
            return TaskStep::Do(Prim::Wait(20, Btn::eChant));
        }
        if (mWrong)
        {
            return TaskStep::Failed("took over another Scrab");
        }
        if (!mFailWhy.empty())
        {
            return TaskStep::Failed(mFailWhy);
        }
        if (mParked)
        {
            bot.ScrabParked(mScrab, mLeaveX);
        }
        bot.Log("out of the Scrab, left at " + std::to_string(mLeaveX) + (mParked ? " for a gate to be shut on it" : ", where it was"));
        return TaskStep::Done();
    }
    if (!me)
    {
        return TaskStep::Failed("lost the Scrab");
    }
    if (mPhase == 2)
    {
        // The nearest Fleech it can walk to (awake they run from it and cower)
        const RockAt* at = nullptr;
        for (const std::vector<RockAt>* list : {&world.mFleechesAsleep, &world.mFleechesAwake})
        {
            for (const RockAt& f : *list)
            {
                if (f.mHalf == me->mHalf && std::abs(f.mY - mFloorY) * scale <= 40 && !Domain::WallBetween(nav, me->mX, f.mX, mFloorY, me->mHalf) && !Domain::GateBetween(nav, world, me->mX, f.mX, mFloorY, me->mHalf) && (!at || std::abs(f.mX - me->mX) < std::abs(at->mX - me->mX)))
                {
                    at = &f;
                }
            }
        }
        bool there = false;
        if (!at && mLed)
        {
            // Led to it: the ones that were by it are the ones there were. None left once it has spun through them
            // is all of them dead; none before it has is none that came.
            if (mStamps == 0)
            {
                const Led left = LedLeft(world, me->mX, mFloorY, me->mHalf, false);
                if (left == Led::eOffFloor && ++mNone > 20)
                {
                    // (40 frames: not ones still dropping in)
                    std::string seen;
                    for (const RockAt& f : world.mFleechesAwake)
                    {
                        seen += " (" + std::to_string(f.mX) + "," + std::to_string(f.mY) + (f.mClimbing ? " climbing" : "") + (f.mHalf ? " half" : "") + ")";
                    }
                    bot.Log("no Fleech on the Scrab's floor at " + std::to_string(me->mX) + "," + std::to_string(mFloorY) + "; awake Fleeches at" + seen);
                    mFled = true;
                    mFailWhy = "the Fleeches left the Scrab's floor";
                    mParked = false;
                    mLeaveX = mHomeX;
                    mPhase = 3;
                    return TaskStep::Do(Prim::Wait(4));
                }
                if (left != Led::eOffFloor && ++mNone > 150)
                {
                    return failOut("no Fleech came to the Scrab");
                }
                return TaskStep::Do(Prim::Wait(2));
            }
            if (++mNone < 20)
            {
                return TaskStep::Do(Prim::Wait(2));
            }
            for (u32 id : mGroup)
            {
                bot.FleechKilled(id);
            }
            mParked = false;
            mLeaveX = mHomeX;
            bot.Log("the Fleeches led to it are dead: the Scrab home to " + std::to_string(mLeaveX));
            mPhase = 3;
            return TaskStep::Do(Prim::Wait(4));
        }
        mNone = 0;
        if (!at)
        {
            // None to be seen: to where the farthest of them was, to be sure of it
            s32 far = mHomeX;
            for (u32 id : mGroup)
            {
                const Entity* f = world.Find(id);
                far = f && std::abs(f->CentreX() - mHomeX) > std::abs(far - mHomeX) ? f->CentreX() : far;
            }
            const TaskStep walk = walkTo(far, 30 / scale, there);
            if (!there)
            {
                return walk;
            }
            for (u32 id : mGroup)
            {
                bot.FleechKilled(id);
            }
            // Where to leave it
            s32 lo = 0;
            s32 hi = 0;
            const s32 waysHome = StretchWays(nav, mLine, mHomeX, mFloorY, me->mHalf, lo, hi);
            const s32 waysHere = StretchWays(nav, mLine, me->mX, mFloorY, me->mHalf, lo, hi);
            // (not where there is something he has still to work: a way out he can take unseen, that he cannot)
            bool work = false;
            for (const Entity& e : world.mEntities)
            {
                const bool worked = e.mKind == EntityKind::eLever || e.mKind == EntityKind::ePullRing || e.mKind == EntityKind::eWorkWheel || e.mKind == EntityKind::eHandStone || (e.mKind == EntityKind::eSlapLock && world.mLocksSlapped.count(e.mId) == 0);
                const s32 at = worked && e.mHalf == me->mHalf ? nav.NodeAt(e.CentreX(), e.mY2, e.mHalf, 30) : -1;
                work = work || (at >= 0 && nav.Nodes()[at].mLine == mLine && e.CentreX() > lo && e.CentreX() < hi);
            }
            bool gate = false;
            for (const NavFeature& g : nav.Input().mFeatures)
            {
                const s32 gx = (g.mX1 + g.mX2) / 2;
                gate = gate || (g.mKind == FeatureKind::eBarrier && g.mSolid && g.mHalf == me->mHalf && std::abs(g.mY2 - mFloorY) * scale <= 30 && gx > std::min(mHomeX, me->mX) && gx < std::max(mHomeX, me->mX));
            }
            mParked = gate && !work && waysHere < waysHome;
            mLeaveX = mParked ? far : mHomeX;
            bot.Log("the Fleeches are dead: the Scrab " + std::string(mParked ? "left here at " : "home to ") + std::to_string(mLeaveX) + " (ways on and off: " + std::to_string(waysHere) + " here, " + std::to_string(waysHome) + " at home)");
            mPhase = 3;
            return TaskStep::Do(Prim::Wait(4));
        }
        // Never up to one at a walk: a Fleech with a wall behind it and the Scrab within three cells puts its tongue
        // out and eats it (Fleech's ScaredBrain, eCornered). The howl first, from out of that reach, for the power
        // to spin; then at it at a run, spinning through: the spin kills what it touches, one a frame.
        const s32 dist = std::abs(at->mX - me->mX) * scale;
        const auto hold = [&](u32 extra, s32 frames, bool away = false) -> TaskStep
        {
            return TaskStep::Do(Prim::Wait(frames, static_cast<u32>((at->mX > me->mX) != away ? Btn::eRight : Btn::eLeft) | extra));
        };
        if (!mCharged)
        {
            if (dist < 150)
            {
                return hold(Btn::eRun, 6, true);
            }
            if (dist > 280)
            {
                return hold(dist > 500 ? static_cast<u32>(Btn::eRun) : 0u, 4);
            }
            // (the howl is asked for with a press while it stands, and the power is there when it has howled)
            if (mHowl == 0)
            {
                if (me->mMotion != 0)
                {
                    return TaskStep::Do(Prim::Wait(2));
                }
                mHowl = 1;
                bot.Log("the Scrab howls for its power, " + std::to_string(dist / scale) + " from the nearest Fleech at " + std::to_string(at->mX));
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
        if (dist > 110 && ++mAttacks < 80)
        {
            return hold(Btn::eRun, 2);
        }
        if (++mStamps > 12)
        {
            return failOut("the Scrab could not kill the Fleeches");
        }
        mCharged = false;
        return hold(Btn::eRun | Btn::eThrow, 34);
    }
    bool there = false;
    const TaskStep walk = walkTo(mLeaveX, 20 / scale, there, true);
    if (!there)
    {
        if (Domain::GateBetween(nav, world, me->mX, mLeaveX, mFloorY, me->mHalf))
        {
            return failOut("a gate shut between the Scrab and where it was to be left");
        }
        return walk;
    }
    mPhase = 4;
    return TaskStep::Do(Prim::Wait(10));
}

} // namespace BotAe
