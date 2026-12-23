#include <cmath>
#include "../TaskBase.hpp"
#include "ParamiteAside.hpp"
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

ParamiteAsideTask::~ParamiteAsideTask() = default;

TaskStep ParamiteAsideTask::Next(Bot& bot, const std::string& lastFailed)
{
    (void)lastFailed;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const ParamiteAt* me = nullptr;
    for (const ParamiteAt& p : world.mParamites)
    {
        me = p.mPossessed ? &p : me;
    }
    // (given up on, it is let go first: never left in it)
    if (++mFrames > 900 && mPhase != 2)
    {
        if (!me)
        {
            return TaskStep::Failed("the Paramite was not taken off");
        }
        mPhase = 2;
    }
    switch (mPhase)
    {
        case 0:
            // (taken over by the chant: the nearest, the one waiting at the gate on the way)
            if (me)
            {
                mPhase = 1;
                return TaskStep::Do(Prim::Wait(4));
            }
            if (mFrames > 300)
            {
                return TaskStep::Failed("no Paramite was taken over");
            }
            return TaskStep::Do(Prim::Wait(20, Btn::eChant));
        case 1:
        {
            if (!me)
            {
                return TaskStep::Failed("lost the Paramite");
            }
            // To the end of its floor that way, at a run
            const s32 cell = NavGraph::GridStep(me->mHalf);
            s32 end = me->mX;
            for (s32 x = me->mX + mDir * cell; Domain::ParamiteFloor(nav, world, x, me->mY, me->mHalf) >= 0 && std::abs(x - me->mX) < 40 * cell; x += mDir * cell)
            {
                end = x;
            }
            // (run up against the wall at the end, where the floor goes on under it: it is there. The second Mudomo
            // vault, at 412: held running into the wall for some 2,500 frames. Saving runs only)
            mStill = me->mX == mLastX ? mStill + 1 : 0;
            mLastX = me->mX;
            if ((end - me->mX) * mDir > cell && !(bot.SavesMudokons() && mStill >= 15))
            {
                return TaskStep::Do(Prim::Wait(2, (mDir < 0 ? Btn::eLeft : Btn::eRight) | Btn::eRun));
            }
            bot.Log("the Paramite is off at the end of its floor at " + std::to_string(me->mX) + ": let go");
            mPhase = 2;
            return TaskStep::Do(Prim::Wait(12));
        }
        case 2:
            // Let go (the chant, standing)
            if (!me)
            {
                return TaskStep::Done();
            }
            // (its chant to be let go, motion 29, held through as ParamitePullTask does: waited out without the chant it
            // stops, and it went on so for some 2,700 frames in the second Mudomo vault. Saving runs only)
            if (bot.SavesMudokons() && me->mMotion == 29)
            {
                return TaskStep::Do(Prim::Wait(2, Btn::eChant));
            }
            if (me->mMotion != 0 && mFrames < 1200)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            return TaskStep::Do(Prim::Wait(20, Btn::eChant));
    }
    return TaskStep::Failed("lost its place");
}

} // namespace BotAe
