#include <cmath>
#include "../TaskBase.hpp"
#include "Recruit.hpp"
#include "TrapGather.hpp"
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

TrapGatherTask::~TrapGatherTask() = default;

TaskStep TrapGatherTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    if (mStage < 0 || mStage >= static_cast<s32>(nav.Nodes().size()))
    {
        return TaskStep::Failed("no such cell");
    }
    const NavNode& stage = nav.Nodes()[mStage];
    const s32 sw = mSwitch;
    // (on a door of the switch)
    const auto onDoor = [&nav, sw](const Entity& m)
    {
        const s32 n = m.mLive && !m.mGone ? nav.NodeAt(m.mLiveX, m.mLiveY, m.mHalf, 20) : -1;
        return n >= 0 && nav.Nodes()[n].mTrapDoor >= 0 && nav.Input().mFeatures[nav.Nodes()[n].mTrapDoor].mSwitch == sw;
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
                bot.Log("(the group for the trap doors: " + step.mWhy + ")");
            }
        }
        for (const u32 id : mMuds)
        {
            const Entity* m = world.Find(id);
            if (!m || m->mGone)
            {
                return TaskStep::Failed("Mudokon#" + std::to_string(id) + " is gone");
            }
            if (m->mFollowing || onDoor(*m))
            {
                continue;
            }
            if (mAsked[id]++ >= 3)
            {
                return TaskStep::Failed("Mudokon#" + std::to_string(id) + " won't follow");
            }
            bot.Log("the group for the trap doors of switch " + std::to_string(mSwitch) + ": Mudokon#" + std::to_string(id) + " told to follow");
            mRecruit = std::make_unique<RecruitTask>(id);
            // (AO has no "all o' ya")
            mRecruit->SetAll(nav.Input().mIsAe);
            return Next(bot, lastFailed);
        }
        bot.Log("the group follows him: to the trap doors at " + std::to_string(stage.mX) + "," + std::to_string(stage.mY));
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
        mTalk = 0;
        mSettle = 0;
    }
    if (abe.mMove == Move::eCrouch)
    {
        return TaskStep::Do(Prim::Press(Btn::eUp));
    }
    if (!abe.Settled() || abe.mMove != Move::eIdle || (mTalk > 0 && frame - mTalkAt < 30))
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    // (the ones behind him come up to him first)
    if (mTalk == 0 && mSettle < 60)
    {
        mSettle += 10;
        return TaskStep::Do(Prim::Wait(10));
    }
    // All o' ya, wait (AO: wait)
    if (mTalk == 0 && !nav.Input().mIsAe)
    {
        mTalk = 1;
    }
    if (mTalk < 2)
    {
        mTalkAt = frame;
        return TaskStep::Do(Prim::Press(mTalk++ == 0 ? bot.SpeakAll() : bot.SpeakWait(), 6));
    }
    s32 on = 0;
    std::string where;
    for (const u32 id : mMuds)
    {
        const Entity* m = world.Find(id);
        on += m && onDoor(*m) ? 1 : 0;
        where += " #" + std::to_string(id) + "@" + (m && m->mLive ? std::to_string(m->mLiveX) + "," + std::to_string(m->mLiveY) : std::string("?"));
    }
    bot.Log("the group left waiting by " + std::to_string(stage.mX) + "," + std::to_string(stage.mY) + ": " + std::to_string(on) + " of " + std::to_string(mMuds.size()) + " on the trap doors of switch " +
            std::to_string(mSwitch) + " (" + where + " )");
    if (on == 0)
    {
        if (++mTries > 2)
        {
            return TaskStep::Failed("none of the group is on the trap doors");
        }
        mPhase = 0;
        return Next(bot, lastFailed);
    }
    return TaskStep::Done();
}

} // namespace BotAe
