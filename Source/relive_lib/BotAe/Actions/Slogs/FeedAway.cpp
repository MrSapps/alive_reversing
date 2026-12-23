#include <cmath>
#include "../TaskBase.hpp"
#include "FeedAway.hpp"
#include "FeedSlogs.hpp"
#include "../../Moves/GoTo.hpp"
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

FeedAwayTask::~FeedAwayTask() = default;

s32 FeedAwayTask::Lying(const Bot& bot) const
{
    s32 count = 0;
    for (const RockAt& bone : bot.GetWorld().mBones)
    {
        count += bone.mShown && bone.mY <= mFloorY + 14 && bone.mY >= mFloorY - 220 ? 1 : 0;
    }
    return count;
}

TaskStep FeedAwayTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    if (mWanted == 0)
    {
        mWanted = std::min(2, world.mRocks);
        if (mWanted <= 0)
        {
            return TaskStep::Failed("no bone to throw");
        }
    }
    if (mThrown < mWanted)
    {
        if (!mThrow)
        {
            mThrow = std::make_unique<FeedSlogsTask>(mX1, mX2, mFloorY, mStand, mAim);
            mThrow->SetRun(0);
        }
        const TaskStep step = mThrow->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::eFailed || step.mKind == TaskStep::Kind::ePrim)
        {
            return step;
        }
        mThrow.reset();
        mThrown++;
        return TaskStep::Do(Prim::Wait(1));
    }
    if (bot.AbeNode() != mWaitAt || !bot.Abe().Settled())
    {
        if (!mGo)
        {
            const s32 to = mWaitAt;
            mGo = std::make_unique<GoToTask>("down to the way in while they eat", [to](s32 n)
                                             { return n == to; });
            bot.Log(std::to_string(mThrown) + " bone(s) away from the stretch: down to " + std::to_string(bot.Nav().Nodes()[to].mX) + "," + std::to_string(bot.Nav().Nodes()[to].mY));
        }
        const TaskStep step = mGo->Next(bot, lastFailed);
        if (step.mKind != TaskStep::Kind::eDone)
        {
            return step;
        }
        mGo.reset();
    }
    const s32 lying = Lying(bot);
    if (lying == 0)
    {
        return TaskStep::Failed("the bones were eaten before he was by the way in");
    }
    if (lying > 1 && mWaits++ < 400)
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    bot.Log("they are on the last bone: on, at a run");
    bot.RunFor(150, true);
    return TaskStep::Done();
}

} // namespace BotAe
