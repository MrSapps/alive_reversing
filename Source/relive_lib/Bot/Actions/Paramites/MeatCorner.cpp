#include <cmath>
#include "../TaskBase.hpp"
#include "../Items/BlowMine.hpp"
#include "MeatCorner.hpp"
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

namespace Bot {

MeatCornerTask::~MeatCornerTask() = default;

TaskStep MeatCornerTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    const ThrowSpot::Kind kind = static_cast<ThrowSpot::Kind>((mThrow & 0xFF) / 2);
    const bool faceLeft = (mThrow & 1) != 0;
    const s32 sw = World::ParamiteCornerSwitch(mParamite, static_cast<s32>(mThrow >> 8));
    if (mPhase == 0)
    {
        if (world.Switch(sw) != 0)
        {
            return TaskStep::Done();
        }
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
                return TaskStep::Failed("not at the cell the meat is thrown from");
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
        // (it comes to hand over a few frames, and goes when a direction is held as well, as KnockSackTask's)
        mPhase = 1;
        bot.Log("meat for Paramite #" + std::to_string(mParamite) + " from " + std::to_string(abe.mX) + ", throw " + std::to_string(static_cast<s32>(kind)));
        return TaskStep::Do(Prim::Wait(8, Btn::eThrow));
    }
    if (mPhase == 1)
    {
        mPhase = 2;
        mWaits = 0;
        return TaskStep::Do(Prim::Wait(6, Btn::eThrow | BlowMineTask::AimBits(kind, abe.mFacingLeft)));
    }
    // Until it is after the meat (or the corner is no more to be feared)
    if (world.Switch(sw) != 0)
    {
        bot.Log("Paramite #" + std::to_string(mParamite) + " is off its corner");
        return TaskStep::Done();
    }
    if (++mWaits > 120)
    {
        return TaskStep::Failed("the Paramite did not go for the meat");
    }
    return TaskStep::Do(Prim::Wait(1));
}

} // namespace Bot
