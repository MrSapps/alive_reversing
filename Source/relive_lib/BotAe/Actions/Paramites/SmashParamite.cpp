#include <cmath>
#include "../TaskBase.hpp"
#include "../../Moves/Throw.hpp"
#include "../Items/BlowMine.hpp"
#include "SmashParamite.hpp"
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

SmashParamiteTask::~SmashParamiteTask() = default;

TaskStep SmashParamiteTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    const Entity* lever = world.Find(mLever);
    if (!lever)
    {
        return TaskStep::Failed("no such entity");
    }
    const ThrowSpot::Kind kind = static_cast<ThrowSpot::Kind>(mThrow / 2);
    const bool faceLeft = (mThrow & 1) != 0;
    // (the dropper: the one of the lever's switch)
    s32 dropX = 0;
    for (const Entity& e : world.mEntities)
    {
        dropX = e.mKind == EntityKind::eDropper && e.mSwitch == lever->mSwitch ? e.CentreX() : dropX;
    }
    const ParamiteAt* para = nullptr;
    for (const ParamiteAt& p : world.mParamites)
    {
        para = p.mId == mParamite ? &p : para;
    }
    if (mPhase == 0)
    {
        if (world.mRocks <= 0)
        {
            return TaskStep::Failed("no meat");
        }
        if (bot.AbeNode() != mAt)
        {
            if (!mGo)
            {
                mGo = GoToNode(mAt);
            }
            TaskStep step;
            if (!RunGo(mGo, bot, lastFailed, step))
            {
                return step;
            }
            if (step.mKind == TaskStep::Kind::eFailed || bot.AbeNode() != mAt)
            {
                return TaskStep::Failed("not at the lever");
            }
        }
        if (abe.mFacingLeft != faceLeft)
        {
            return TaskStep::Do(Prim::Face(faceLeft));
        }
        if (!abe.Settled())
        {
            return TaskStep::Do(Prim::Wait(2));
        }
        mPhase = 1;
        bot.Log("meat under the dropper at " + std::to_string(dropX) + " for Paramite #" + std::to_string(mParamite) + ", throw " + std::to_string(static_cast<s32>(kind)));
        return TaskStep::Do(Prim::Wait(8, Btn::eThrow));
    }
    if (mPhase == 1)
    {
        mPhase = 2;
        mWaits = 0;
        return TaskStep::Do(Prim::Wait(6, Btn::eThrow | Throw::AimBits(kind, abe.mFacingLeft)));
    }
    if (mPhase == 2)
    {
        // Until it eats under the dropper (Motion_23_Eating, AO's)
        // (whichever: another may have come for the meat. Measured: thrown up from 2638 facing left it came down at 2390, the
        // Paramite ate at 2413, and the rock of 2386..2410 killed it)
        const ParamiteAt* eats = nullptr;
        for (const ParamiteAt& p : world.mParamites)
        {
            eats = p.mBrain == 5 && p.mMotion == 23 && std::abs(p.mX - dropX) <= 30 ? &p : eats;
        }
        if (eats)
        {
            bot.Log("Paramite #" + std::to_string(eats->mId) + " eats at " + std::to_string(eats->mX) + ": the lever");
            mPhase = 3;
            mUse = std::make_unique<UseTask>(mLever, 1);
            return TaskStep::Do(Prim::Wait(1));
        }
        if (++mWaits > 250)
        {
            return TaskStep::Failed("the Paramite did not eat under the dropper");
        }
        return TaskStep::Do(Prim::Wait(1));
    }
    if (mPhase == 3)
    {
        const TaskStep step = mUse->Next(bot, lastFailed);
        if (step.mKind != TaskStep::Kind::eDone)
        {
            return step;
        }
        mPhase = 4;
        mWaits = 0;
    }
    // (until it has come down)
    if (++mWaits > 60 || !para)
    {
        return TaskStep::Done();
    }
    return TaskStep::Do(Prim::Wait(2));
}

} // namespace BotAe
