#include <cmath>
#include "../TaskBase.hpp"
#include "Recruit.hpp"
#include "SickGather.hpp"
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

SickGatherTask::~SickGatherTask() = default;

TaskStep SickGatherTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    const s32 count = static_cast<s32>(nav.Nodes().size());
    if (mStage < 0 || mStage >= count || mTop < 0 || mTop >= count || nav.Nodes()[mTop].mLiftStop < 0)
    {
        return TaskStep::Failed("no such cells");
    }
    const NavNode& stage = nav.Nodes()[mStage];
    const NavFeature& lift = nav.Input().mFeatures[nav.Nodes()[mTop].mLiftStop];
    const bool right = stage.mX > lift.mX2;
    // (down there, cured, and off the lift, which goes back up with him)
    const auto down = [&stage, &lift, right](const Entity& m)
    {
        return m.mLive && !m.mGone && m.mHalf == stage.mHalf && std::abs(m.mLiveY - stage.mY) <= 10 && (right ? m.mLiveX > lift.mX2 + 5 : m.mLiveX < lift.mX1 - 5) && m.mMood != MudMood::eSick;
    };
    const s32 frame = static_cast<s32>(abe.mFrame);
    if (mPhase == 0)
    {
        if (mRecruit)
        {
            const TaskStep step = mRecruit->Next(bot, lastFailed);
            if (step.mKind == TaskStep::Kind::ePrim)
            {
                return step;
            }
            mRecruit.reset();
            if (step.mKind == TaskStep::Kind::eFailed)
            {
                return TaskStep::Failed("the sick pair wasn't told to follow: " + step.mWhy, step);
            }
        }
        bool allDown = true;
        for (const u32 id : mMuds)
        {
            const Entity* m = world.Find(id);
            if (!m || m->mGone)
            {
                return TaskStep::Failed("Mudokon#" + std::to_string(id) + " is gone");
            }
            if (down(*m))
            {
                continue;
            }
            allDown = false;
            if (m->mFollowing && m->mMood != MudMood::eSick)
            {
                continue;
            }
            bot.Log("Mudokon#" + std::to_string(id) + " of the sick pair: cured and told to follow, to be brought down the lift");
            mRecruit = std::make_unique<RecruitTask>(id);
            return Next(bot, lastFailed);
        }
        if (allDown)
        {
            bot.Log("the sick pair is down at " + std::to_string(stage.mX) + "," + std::to_string(stage.mY) + ": back up the lift alone");
            mPhase = 3;
            mGo = GoToNode(mTop);
        }
        else
        {
            bot.Log("the sick pair follows him: down the lift to " + std::to_string(stage.mX) + "," + std::to_string(stage.mY));
            mPhase = 1;
            mGo = GoToNode(mStage);
            mGo->SetLeading(true);
        }
    }
    if (mPhase == 1)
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
        mPhase = 2;
        mTalk = 0;
    }
    if (mPhase == 2)
    {
        if (abe.mMove == Move::eCrouch)
        {
            return TaskStep::Do(Prim::Press(Btn::eUp));
        }
        if (!abe.Settled() || abe.mMove != Move::eIdle || (mTalk > 0 && frame - mTalkAt < 30))
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        // All o' ya, wait: the ones down there before too
        if (mTalk < 2)
        {
            mTalkAt = frame;
            return TaskStep::Do(Prim::Press(mTalk++ == 0 ? bot.SpeakAll() : bot.SpeakWait(), 6));
        }
        bool allDown = true;
        for (const u32 id : mMuds)
        {
            const Entity* m = world.Find(id);
            allDown = allDown && m && down(*m);
        }
        if (!allDown)
        {
            if (++mTries > 3)
            {
                return TaskStep::Failed("the sick pair wasn't brought down");
            }
            bot.Log("the sick pair isn't all down off the lift: told again");
            mPhase = 0;
            return Next(bot, lastFailed);
        }
        bot.Log("the sick pair left waiting at " + std::to_string(stage.mX) + "," + std::to_string(stage.mY) + ": back up the lift alone");
        mPhase = 3;
        mGo = GoToNode(mTop);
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
    return bot.AbeNode() == mTop ? TaskStep::Done() : TaskStep::Failed("not back up the lift");
}

} // namespace BotAe
