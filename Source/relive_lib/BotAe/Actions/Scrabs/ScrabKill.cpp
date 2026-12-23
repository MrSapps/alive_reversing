#include <cmath>
#include "../TaskBase.hpp"
#include "ScrabKill.hpp"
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

TaskStep ScrabKillTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const Entity* fleech = world.Find(mFleech);
    const Entity* home = world.Find(mScrab);
    const Entity* lever = world.Find(mLever);
    if (!fleech || !home || !lever)
    {
        return TaskStep::Failed("no such entity");
    }
    s32 open = 1;
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        if (f.mKind == FeatureKind::eBarrier && f.mSolid && f.mSwitch == lever->mSwitch)
        {
            open = f.mStartClosed ? 1 : 0;
        }
    }
    const ScrabAt* me = nullptr;
    for (const ScrabAt& scrab : world.mScrabs)
    {
        me = scrab.mPossessed ? &scrab : me;
    }
    if (++mFrames > 4000)
    {
        return TaskStep::Failed("the Scrab took too long");
    }
    // Along the floor as the Scrab: walking while a direction is held, and it runs on a little when let go
    const auto walkTo = [&](s32 x, s32 within, bool& there, bool far = false) -> TaskStep
    {
        const s32 dx = x - me->mX;
        there = std::abs(dx) <= within;
        return TaskStep::Do(Prim::Wait(there ? 6 : (std::abs(dx) > 40 ? 4 : 1), there ? 0u : static_cast<u32>(dx > 0 ? Btn::eRight : Btn::eLeft)));
    };
    switch (mPhase)
    {
        case 0:
        case 6:
        {
            const s32 want = mPhase == 0 ? open : 1 - open;
            if (world.Switch(lever->mSwitch) == want)
            {
                mUse.reset();
                if (mPhase == 6)
                {
                    return TaskStep::Done();
                }
                mPhase = 1;
                bot.Log("the gate is open: chanting to take the Scrab over");
                return TaskStep::Do(Prim::Wait(2));
            }
            if (!mUse)
            {
                mUse = std::make_unique<UseTask>(mLever, want);
            }
            TaskStep step = mUse->Next(bot, lastFailed);
            if (step.mKind == TaskStep::Kind::eDone)
            {
                mUse.reset();
                return TaskStep::Do(Prim::Wait(2));
            }
            return step;
        }
        case 1:
            if (me)
            {
                mPhase = 2;
                bot.Log("in the Scrab at " + std::to_string(me->mX) + "," + std::to_string(me->mY) + ": to the Fleech at " + std::to_string(fleech->CentreX()));
                return TaskStep::Do(Prim::Wait(4));
            }
            return TaskStep::Do(Prim::Wait(20, Btn::eChant));
        case 2:
        case 3:
        {
            if (!me)
            {
                return TaskStep::Failed("lost the Scrab");
            }
            // Where the Fleech is now (awake it runs from the Scrab), or that it is gone
            const RockAt* at = nullptr;
            for (const std::vector<RockAt>* list : {&world.mFleechesAsleep, &world.mFleechesAwake})
            {
                for (const RockAt& f : *list)
                {
                    if (f.mHalf == me->mHalf && std::abs(f.mY - me->mY) <= 160 && std::abs(f.mX - fleech->CentreX()) <= 500 && (!at || std::abs(f.mX - me->mX) < std::abs(at->mX - me->mX)))
                    {
                        at = &f;
                    }
                }
            }
            if (!at)
            {
                bot.Log("the Fleech is dead: the Scrab home to " + std::to_string(home->CentreX()));
                bot.FleechKilled(mFleech);
                mPhase = 4;
                return TaskStep::Do(Prim::Wait(4));
            }
            bool there = false;
            const TaskStep walk = walkTo(at->mX, 8, there);
            if (!there)
            {
                return walk;
            }
            if (++mStamps > 40)
            {
                return TaskStep::Failed("the Scrab could not kill the Fleech");
            }
            // (the stamp kills what its box is on, on the tenth frame of it)
            return TaskStep::Do(Prim::Wait(mStamps % 2 ? 3 : 14, mStamps % 2 ? static_cast<u32>(Btn::eDown) : 0u));
        }
        case 4:
        {
            if (!me)
            {
                return TaskStep::Failed("lost the Scrab");
            }
            bool there = false;
            const TaskStep walk = walkTo(home->CentreX(), 20, there);
            if (!there)
            {
                return walk;
            }
            mPhase = 5;
            return TaskStep::Do(Prim::Wait(10));
        }
        case 5:
            if (!me)
            {
                mPhase = 6;
                bot.Log("out of the Scrab: shutting the gate on it");
                return TaskStep::Do(Prim::Wait(20));
            }
            return TaskStep::Do(Prim::Wait(20, Btn::eChant));
    }
    return TaskStep::Failed("lost its place");
}

} // namespace BotAe
