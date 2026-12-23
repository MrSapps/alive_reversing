#include <cmath>
#include "../TaskBase.hpp"
#include "ParamitePull.hpp"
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

static s32 ParamiteRockCover(const NavGraph& nav, const World& world, const ParamiteAt& me, s32 toX)
{
    const s32 cell = NavGraph::GridStep(me.mHalf);
    // (a rock over a cell: within a cell of it, falling onto its floor; within: one to come down in that many frames)
    const auto over = [&](s32 x, s32 within)
    {
        for (const RockAt& r : world.mFallers)
        {
            if (r.mHalf != me.mHalf || r.mFallIn < 0 || r.mFallIn > within || std::abs(r.mX - x) > cell || r.mY > me.mY - 10)
            {
                continue;
            }
            s32 fy = 0;
            if (nav.FloorBelow(r.mX, r.mY + 2, me.mHalf, &fy) >= 0 && std::abs(fy - me.mY) <= 12)
            {
                return true;
            }
        }
        return false;
    };
    const s32 ever = 1000000;
    bool way = over(me.mX, ever);
    for (s32 x = me.mX; !way && std::abs(x - me.mX) <= std::abs(toX - me.mX); x += toX > me.mX ? cell : -cell)
    {
        way = over(x, ever);
    }
    if (!way)
    {
        return kNoRocks;
    }
    if (!over(me.mX, ever))
    {
        return me.mX;
    }
    // (the nearest cell none is over, by a way none comes down on as it runs under: a cell in some 6 frames, and a rock
    // takes some 8 to come down. Going left from 2512 it was killed at 2488 by the rock that came down 12 frames on; with
    // a cell walked in 12 frames, the one at 2512 19 frames off shut the way right, under the ledge, as well.)
    for (s32 k = 1; k <= 12; k++)
    {
        for (s32 dir = -1; dir <= 1; dir += 2)
        {
            const s32 x = me.mX + dir * k * cell;
            bool clear = true;
            for (s32 j = 1; clear && j <= k; j++)
            {
                const s32 at = me.mX + dir * j * cell;
                clear = Domain::ParamiteFloor(nav, world, at, me.mY, me.mHalf) >= 0 && !over(at, j < k ? 6 * j + 4 : ever);
            }
            if (clear && !Domain::ParamiteWall(nav, me.mX, x, me.mY, me.mHalf))
            {
                return x;
            }
        }
    }
    return me.mX;
}

TaskStep ParamitePullTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const Entity* ring = world.Find(mRing);
    if (!ring)
    {
        return TaskStep::Failed("no such ring");
    }
    if (mWas < 0)
    {
        mWas = world.Switch(ring->mSwitch);
    }
    const ParamiteAt* me = nullptr;
    for (const ParamiteAt& paramite : world.mParamites)
    {
        me = paramite.mPossessed ? &paramite : me;
    }
    if (++mFrames > 3000)
    {
        return TaskStep::Failed("the Paramite took too long");
    }
    const bool pulled = world.Switch(ring->mSwitch) != mWas;
    switch (mPhase)
    {
        case 0:
        {
            // (AE, saving them: with rocks still to fall on the Paramite's screen, chanted from where he lands on the
            // spot's floor and screen, not walked on to it first: the Mudomo vault's path 3, the plate at 2414,1199 sets
            // rocks going that reach the Paramite at 2512 190 frames on, the chant takes 140, and he lands at 2437 16
            // frames before he is back at 2412. "The instant that you land, start chanting.")
            if (bot.IsAe() && bot.SavesMudokons() && bot.AbeNode() >= 0 && bot.Abe().Settled())
            {
                const NavNode& abeAt = nav.Nodes()[bot.AbeNode()];
                const NavNode& spot = nav.Nodes()[mSpot];
                bool rocks = false;
                for (const RockAt& r : world.mFallers)
                {
                    rocks = rocks || (r.mFallIn > 0 && nav.CameraOf(r.mX, r.mY) == nav.CameraOf(spot.mX, spot.mY - 5));
                }
                if (rocks && !abeAt.mLow && abeAt.mLine == spot.mLine && nav.CameraOf(abeAt.mX, abeAt.mY - 5) == nav.CameraOf(spot.mX, spot.mY - 5) && !Domain::WallBetween(nav, abeAt.mX, spot.mX, spot.mY, spot.mHalf))
                {
                    mPhase = 1;
                    mFrames = 0;
                    bot.Log("rocks are falling: chanting from here for the ring at " + std::to_string(ring->CentreX()) + "," + std::to_string(ring->mY1));
                    return TaskStep::Do(Prim::Wait(2));
                }
            }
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
            mFrames = 0;
            bot.Log("chanting to take over a Paramite for the ring at " + std::to_string(ring->CentreX()) + "," + std::to_string(ring->mY1));
            return TaskStep::Do(Prim::Wait(2));
        }
        case 1:
            if (me)
            {
                mPhase = 2;
                bot.Log("in the Paramite at " + std::to_string(me->mX) + "," + std::to_string(me->mY) + ": under the ring at " + std::to_string(ring->CentreX()));
                return TaskStep::Do(Prim::Wait(4));
            }
            if (mFrames > 400)
            {
                return TaskStep::Failed("no Paramite was taken over");
            }
            // (one that comes down a web as he comes on its screen: not there to be taken over until it is down)
            {
                bool down = false;
                for (const ParamiteAt& paramite : world.mParamites)
                {
                    down = down || (paramite.mHalf == ring->mHalf && !paramite.Hidden());
                }
                if (!down && mFrames < 300)
                {
                    return TaskStep::Do(Prim::Wait(1));
                }
            }
            return TaskStep::Do(Prim::Wait(20, Btn::eChant));
        case 2:
        case 3:
        {
            if (pulled)
            {
                bot.Log("the ring is pulled: letting the Paramite go");
                mPhase = 4;
                mFrames = 0;
                return TaskStep::Do(Prim::Wait(4));
            }
            if (!me)
            {
                return TaskStep::Failed("lost the Paramite");
            }
            const s32 cell = NavGraph::GridStep(me->mHalf);
            // On a web (Paramite.hpp: 38 grabs it, 35 hangs, 36 climbs, 39 and 34 step off): up to its top
            if (me->mMotion == 35 || me->mMotion == 36)
            {
                return TaskStep::Do(Prim::Wait(2, Btn::eUp));
            }
            if (me->mMotion == 38 || me->mMotion == 39 || me->mMotion == 34)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            // The ring over another floor than its own: up the web to it (Domain::WebUp), grabbed from a jump
            // within a cell of it, facing it
            const s32 ringNode = Domain::UseNode(nav, *ring, nullptr);
            const s32 meNode = nav.NodeAt(me->mX, me->mY, me->mHalf, 12);
            s32 webX = 0;
            if (mPhase == 2 && ringNode >= 0 && meNode >= 0 && nav.Nodes()[meNode].mLine != nav.Nodes()[ringNode].mLine && Domain::WebUp(nav, meNode, ringNode, &webX))
            {
                const s32 to = webX - me->mX;
                if (me->mMotion != 0)
                {
                    return TaskStep::Do(Prim::Wait(1, std::abs(to) > 2 * cell ? static_cast<u32>(to > 0 ? Btn::eRight : Btn::eLeft) : 0u));
                }
                if (std::abs(to) < 2)
                {
                    // (right under it: a cell back first)
                    return TaskStep::Do(Prim::Wait(2, me->mFacesLeft ? Btn::eRight : Btn::eLeft));
                }
                if (std::abs(to) > cell || (to < 0) != me->mFacesLeft)
                {
                    return TaskStep::Do(Prim::Wait(2, to > 0 ? Btn::eRight : Btn::eLeft));
                }
                if (++mPulls > 12)
                {
                    return TaskStep::Failed("the Paramite could not get on its web");
                }
                if (mPulls == 1)
                {
                    bot.Log("the Paramite is at its web at " + std::to_string(webX) + " (at " + std::to_string(me->mX) + "," + std::to_string(me->mY) + "): up it");
                }
                return TaskStep::Do(Prim::Wait(3, Btn::eUp));
            }
            if (mPhase == 2)
            {
                mPulls = 0;
            }
            // (AE, saving them: under cover from rocks still to fall onto its floor, until its way is clear: ParamiteRockCover)
            if (mPhase == 2 && bot.IsAe() && bot.SavesMudokons() && meNode >= 0)
            {
                s32 cover = ParamiteRockCover(nav, world, *me, ring->CentreX());
                // (kept to until it is there: worked out again on the way, the rock it runs from shut the way to it, and it
                // stood where it had turned round until that rock came down on it)
                if (cover != kNoRocks && mRockCover != kNoRocks && std::abs(mRockCover - me->mX) > cell / 2)
                {
                    cover = mRockCover;
                }
                mRockCover = cover;
                if (cover != kNoRocks)
                {
                    if (mRockWait++ == 0)
                    {
                        bot.Log("rocks to fall over the Paramite's way: it waits at " + std::to_string(cover) + " until they are down");
                    }
                    // (run to it, more than a cell off: a cell in some 6 frames, walked in 12)
                    const s32 cx = cover - me->mX;
                    if (std::abs(cx) > cell / 2 && (std::abs(cx) > cell || me->mMotion == 0))
                    {
                        return TaskStep::Do(Prim::Wait(2, (cx > 0 ? Btn::eRight : Btn::eLeft) | (std::abs(cx) > cell ? Btn::eRun : 0u)));
                    }
                    return TaskStep::Do(Prim::Wait(1));
                }
            }
            // (Paramite.hpp: motion 0 stands. It walks a cell at a time while a way is held and stops on the
            // next one when let go; the ring has to be straight over it.)
            const s32 dx = ring->CentreX() - me->mX;
            if (std::abs(dx) > cell + cell / 2)
            {
                return TaskStep::Do(Prim::Wait(2, dx > 0 ? Btn::eRight : Btn::eLeft));
            }
            if (me->mMotion != 0)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            if (std::abs(dx) > cell / 2)
            {
                return TaskStep::Do(Prim::Wait(2, dx > 0 ? Btn::eRight : Btn::eLeft));
            }
            if (mPhase == 2)
            {
                mPhase = 3;
                bot.Log("the Paramite is under the ring at " + std::to_string(me->mX) + "," + std::to_string(me->mY) + ": up at it");
            }
            if (++mPulls > 8)
            {
                return TaskStep::Failed("the Paramite could not pull the ring");
            }
            // (up jumps it at the ring; it hangs on a moment and the switch is set as it lets go)
            return TaskStep::Do(Prim::Wait(mPulls % 2 ? 3 : 40, mPulls % 2 ? static_cast<u32>(Btn::eUp) : 0u));
        }
        case 4:
            if (!me)
            {
                mPhase = 5;
                mFrames = 0;
                return TaskStep::Do(Prim::Wait(2));
            }
            // (on its feet first: it is let go from a stand, the chant held for a second)
            // (Paramite.cpp: motion 29 is the chant under way, which ends as soon as it is let up)
            if (me->mMotion != 0 && me->mMotion != 29 && mFrames < 60)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            return TaskStep::Do(Prim::Wait(me->mMotion == 29 ? 2 : 20, Btn::eChant));
        case 5:
            // (he takes no input until he is out of the chant)
            if (!bot.Abe().Settled() && mFrames < 200)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            return pulled ? TaskStep::Done() : TaskStep::Failed("the ring was not pulled");
    }
    return TaskStep::Failed("lost its place");
}

} // namespace BotAe
