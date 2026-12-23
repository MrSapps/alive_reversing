#include <cmath>
#include "../TaskBase.hpp"
#include "SlogGuard.hpp"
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

bool SlogGuardTask::Find(const Bot& bot, Setup& setup)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const s32 cur = bot.AbeNode();
    if (cur < 0)
    {
        return false;
    }
    const NavNode& at = nav.Nodes()[cur];
    // Slogs up and about on his floor, a gate between
    s32 side = 0;
    for (const SlogAt& slog : world.mSlogs)
    {
        if (!slog.mAsleep && std::abs(slog.mY - at.mY) <= 30 && std::abs(slog.mX - at.mX) < 700 && Domain::GateBetween(nav, world, slog.mX, at.mX, at.mY, at.mHalf))
        {
            side = slog.mX > at.mX ? 1 : -1;
        }
    }
    // Or the place they are let out of, its switch on or about to be
    for (const std::array<s32, 4>& spawner : world.mSlogSpawners)
    {
        if (std::abs(spawner[1] - at.mY) <= 30 && std::abs(spawner[0] - at.mX) < 700 && spawner[2] > 1 && (world.Switch(spawner[2]) != 0 || world.mSoonOn == spawner[2]) &&
            Domain::GateBetween(nav, world, spawner[0], at.mX, at.mY, at.mHalf))
        {
            side = spawner[0] > at.mX ? 1 : -1;
        }
    }
    if (side == 0)
    {
        return false;
    }
    for (const SligAt& slig : world.mSligs)
    {
        if (slig.mPossessed || slig.mHalf != at.mHalf || std::abs(slig.mY - at.mY) <= 45 || nav.CameraOf(slig.mX, slig.mY - 5) != nav.CameraOf(at.mX, at.mY - 5))
        {
            continue;
        }
        // A teleporter from its floor to his, that comes out on his side of the gate
        for (const NavEdge& e : nav.Edges())
        {
            const NavNode& from = nav.Nodes()[e.mFrom];
            const NavNode& to = nav.Nodes()[e.mTo];
            if (e.mKind != EdgeKind::eTeleport || from.mHalf != at.mHalf || std::abs(from.mY - slig.mY) > 20 || std::abs(to.mY - at.mY) > 20 || to.mLine != at.mLine ||
                Domain::GateBetween(nav, world, to.mX, at.mX, at.mY, at.mHalf) || Domain::WallBetween(nav, slig.mX, from.mX, from.mY, from.mHalf))
            {
                continue;
            }
            // (Abe a cell behind where it comes out, away from the gate, if there is one)
            const s32 behind = nav.NodeAt(to.mX - side * NavGraph::GridStep(at.mHalf), at.mY, at.mHalf, 20);
            setup.mSligX = slig.mX;
            setup.mSligY = slig.mY;
            setup.mPlateX = from.mX;
            setup.mArriveX = to.mX;
            setup.mSide = side;
            setup.mStand = behind >= 0 && nav.Nodes()[behind].mLine == at.mLine ? behind : e.mTo;
            return true;
        }
    }
    return false;
}

TaskStep SlogGuardTask::Next(Bot& bot, const std::string& lastFailed)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    const SligAt* me = nullptr;
    for (const SligAt& slig : world.mSligs)
    {
        if (slig.mPossessed)
        {
            me = &slig;
        }
    }
    if (mPhase == 0)
    {
        if (!mGo && bot.AbeNode() != mSetup.mStand)
        {
            mGo = GoToNode(mSetup.mStand);
            mGo->SetHurry(true);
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
        mFrames = 0;
    }
    if (mPhase == 1)
    {
        if (me)
        {
            bot.Log("in the Slig at " + std::to_string(me->mX) + "," + std::to_string(me->mY) + ": to the teleporter at " + std::to_string(mSetup.mPlateX));
            mPhase = 2;
            mFrames = 0;
        }
        else
        {
            mFrames += 20;
            if (mFrames > 500)
            {
                return TaskStep::Failed("the Slig was not taken over");
            }
            return TaskStep::Do(Prim::Wait(20, Btn::eChant));
        }
    }
    if (!me)
    {
        if (mPhase == 5)
        {
            // (he is a good two seconds coming out of the chant, and takes no input until then: what is asked of
            // him before that goes nowhere and is taken for a way that is shut)
            if (!bot.Abe().Settled() && ++mBack < 200)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            return TaskStep::Done();
        }
        return TaskStep::Failed("the Slig is gone");
    }
    const s32 floorY = nav.Nodes()[mSetup.mStand].mY;
    const s32 cell = NavGraph::GridStep(me->mHalf);
    if (mPhase == 2)
    {
        if (std::abs(me->mY - floorY) <= 30)
        {
            mPhase = 3;
            mFrames = 0;
        }
        else
        {
            mFrames += 4;
            if (mFrames > 600)
            {
                return TaskStep::Failed("the Slig never got to its teleporter");
            }
            // At a run to the plate, and stood on it until it is taken
            const s32 dx = mSetup.mPlateX - me->mX;
            if (std::abs(dx) <= cell / 2)
            {
                return TaskStep::Do(Prim::Wait(4));
            }
            return TaskStep::Do(Prim::Wait(4, (dx < 0 ? Btn::eLeft : Btn::eRight) | (std::abs(dx) > 3 * cell ? static_cast<u32>(Btn::eRun) : 0u)));
        }
    }
    // The nearest Slog on this floor that it has a clear shot at
    const s32 post = abe.mX + mSetup.mSide * 3 * cell;
    s32 nearest = -1;
    bool any = false;
    for (const SlogAt& slog : world.mSlogs)
    {
        if (slog.mAsleep || std::abs(slog.mY - floorY) > 30 || (slog.mX - abe.mX) * mSetup.mSide <= 0 || std::abs(slog.mX - abe.mX) > 900 || Domain::WallBetween(nav, slog.mX, abe.mX, floorY, me->mHalf))
        {
            continue;
        }
        any = true;
        const s32 gap = (slog.mX - me->mX) * mSetup.mSide;
        if (gap > 0 && !Domain::GateBetween(nav, world, slog.mX, me->mX, floorY, me->mHalf) && (nearest < 0 || gap < nearest))
        {
            nearest = gap;
        }
    }
    // How many the spawner on this floor has in it, and how many have come out (each is seen where it comes out
    // before it runs: SlogSpawner.cpp makes them a good many frames apart)
    s32 holds = 0;
    {
        s32 atSpawner = 0;
        for (const std::array<s32, 4>& spawner : world.mSlogSpawners)
        {
            if (std::abs(spawner[1] - floorY) > 30 || (spawner[0] - abe.mX) * mSetup.mSide <= 0 || std::abs(spawner[0] - abe.mX) > 900)
            {
                continue;
            }
            holds = spawner[3];
            for (const SlogAt& slog : world.mSlogs)
            {
                atSpawner += std::abs(slog.mY - floorY) <= 30 && std::abs(slog.mX - spawner[0]) <= 30 ? 1 : 0;
            }
        }
        if (mAtSpawner < 0)
        {
            // (the ones that came out before he looked: all that are up on that side of him)
            for (const SlogAt& slog : world.mSlogs)
            {
                mCameOut += !slog.mAsleep && std::abs(slog.mY - floorY) <= 30 && (slog.mX - abe.mX) * mSetup.mSide > 0 && std::abs(slog.mX - abe.mX) <= 900 ? 1 : 0;
            }
            mAtSpawner = atSpawner;
        }
        mCameOut += std::max(0, atSpawner - mAtSpawner);
        mAtSpawner = atSpawner;
    }
    const u32 forward = mSetup.mSide > 0 ? Btn::eRight : Btn::eLeft;
    const bool facing = me->mFacingLeft == (mSetup.mSide < 0);
    const s32 short_ = (post - me->mX) * mSetup.mSide;
    if (mPhase == 3)
    {
        mFrames += 4;
        if ((short_ <= cell / 2 && facing) || mFrames > 300)
        {
            bot.Log("the Slig is at its post at " + std::to_string(me->mX) + "," + std::to_string(me->mY));
            mPhase = 4;
            mFrames = 0;
        }
        else if (nearest >= 0 && nearest < 300 && facing)
        {
            // (they are out already: from where it stands)
            mPhase = 4;
        }
        else
        {
            return TaskStep::Do(Prim::Wait(4, forward));
        }
    }
    if (mPhase == 4)
    {
        mFrames += 4;
        if (nearest >= 0 && nearest < 420)
        {
            mQuiet = 0;
            mShot++;
            if (!facing)
            {
                return TaskStep::Do(Prim::Wait(4, forward));
            }
            return TaskStep::Do(Prim::Wait(4, Btn::eThrow));
        }
        // (back to its post once the recoil has walked it towards Abe)
        if (short_ > cell + cell / 2 || !facing)
        {
            return TaskStep::Do(Prim::Wait(4, forward));
        }
        mQuiet = any ? 0 : mQuiet + 4;
        // (all the spawner holds have come out and none is left: no more will. Else a good while with none.)
        const bool allOut = holds > 0 && mCameOut >= holds && mQuiet > 12;
        if ((mShot > 0 && (mQuiet > 160 || allOut)) || mFrames > 4000)
        {
            bot.Log("no more Slogs: " + std::to_string(mShot) + " bursts shot, " + std::to_string(mCameOut) + " seen to come out of " + std::to_string(holds) + ", the Slig is burst");
            mPhase = 5;
            mFrames = 0;
        }
        else
        {
            return TaskStep::Do(Prim::Wait(4));
        }
    }
    mFrames += 20;
    if (mFrames > 400)
    {
        return TaskStep::Failed("the Slig wouldn't burst");
    }
    return TaskStep::Do(Prim::Wait(20, Btn::eChant));
}

} // namespace BotAe
