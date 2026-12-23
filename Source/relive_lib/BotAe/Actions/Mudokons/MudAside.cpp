#include <cmath>
#include "../TaskBase.hpp"
#include "MudAside.hpp"
#include "Recruit.hpp"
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

MudAsideTask::~MudAsideTask() = default;

TaskStep MudAsideTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    if (mStage < 0 || mStage >= static_cast<s32>(nav.Nodes().size()))
    {
        return TaskStep::Failed("no such cell");
    }
    const Entity* mud = world.Find(mMud);
    if (!mud || mud->mGone)
    {
        return TaskStep::Failed("Mudokon#" + std::to_string(mMud) + " is gone");
    }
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
        }
        if (!mud->mFollowing)
        {
            if (mAsked++ >= 3)
            {
                return TaskStep::Failed("Mudokon#" + std::to_string(mMud) + " won't follow");
            }
            mRecruit = std::make_unique<RecruitTask>(mMud);
            return Next(bot, lastFailed);
        }
        bot.Log("Mudokon#" + std::to_string(mMud) + " follows him out of the blast: to " + std::to_string(nav.Nodes()[mStage].mX) + "," + std::to_string(nav.Nodes()[mStage].mY));
        mPhase = 1;
        mGo = GoToNode(mStage);
        mGo->SetLeading(true);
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
    }
    if (abe.mMove == Move::eCrouch)
    {
        return TaskStep::Do(Prim::Press(Btn::eUp));
    }
    if (!abe.Settled() || abe.mMove != Move::eIdle || (mTalked > 0 && frame - mTalkAt < 30))
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    // (it comes up behind him first)
    if (mTalked == 0 && mSettle < 60)
    {
        mSettle += 10;
        return TaskStep::Do(Prim::Wait(10));
    }
    if (mTalked == 0)
    {
        mTalked = 1;
        mTalkAt = frame;
        return TaskStep::Do(Prim::Press(bot.SpeakWait(), 6));
    }
    bot.Log("Mudokon#" + std::to_string(mMud) + " left waiting at " + (mud->mLive ? std::to_string(mud->mLiveX) + "," + std::to_string(mud->mLiveY) : std::string("?")));
    return TaskStep::Done();
}

} // namespace BotAe
