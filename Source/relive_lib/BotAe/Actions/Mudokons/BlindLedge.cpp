#include <cmath>
#include "../TaskBase.hpp"
#include "BlindLedge.hpp"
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

BlindLedgeTask::~BlindLedgeTask() = default;

s32 BlindLedgeTask::Where(s32 x, s32 y)
{
    if (Domain::FeecoOnLedge(x, y))
    {
        return 0;
    }
    if (std::abs(y - 720) > 15)
    {
        return -1;
    }
    if (x >= 1975 && x <= 2051)
    {
        return 1;
    }
    return x >= 1880 && x < 1975 ? 2 : -1;
}

TaskStep BlindLedgeTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    // (the next one not down yet; one gone meanwhile (saved) is done with)
    const auto down = [&world](u32 id)
    {
        const Entity* m = world.Find(id);
        return !m || m->mGone || (m->mLive && Where(m->mLiveX, m->mLiveY) == 2);
    };
    if (mMud == 0 || (mPhase == 0 && !mGo && down(mMud)))
    {
        mMud = 0;
        for (const u32 id : mMuds)
        {
            mMud = mMud == 0 && !down(id) ? id : mMud;
        }
        mTries = 0;
        if (mMud == 0)
        {
            return TaskStep::Done();
        }
    }
    const Entity* mud = world.Find(mMud);
    if (!mud || mud->mGone)
    {
        return TaskStep::Failed("the blind Mudokon is gone");
    }
    if (mStage < 0 || mCall < 0 || mStage >= static_cast<s32>(nav.Nodes().size()) || mCall >= static_cast<s32>(nav.Nodes().size()))
    {
        return TaskStep::Failed("no such cell");
    }
    if (++mFrames > 4000 * static_cast<s32>(mMuds.size()))
    {
        return TaskStep::Failed("the blind Mudokon never came down off the ledge");
    }
    const s32 x = mud->mLive ? mud->mLiveX : mud->CentreX();
    const s32 y = mud->mLive ? mud->mLiveY : mud->mY2;
    const s32 where = Where(x, y);
    // (in the air off the ledge, over the floor of 720 it comes down on: waited for. Called down from 2037,720, #2006 was seen at
    // 2038,646 on its way down, the call given up for it, and the pair left: FeeCo 190 -> 203 in c51)
    if (where < 0 && x >= 1975 && x <= 2250 && y > 640 && y < 720 - 15 && (mInAir += 1) <= 60)
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    if (where < 0)
    {
        return TaskStep::Failed("the blind Mudokon is at " + std::to_string(x) + "," + std::to_string(y) + ", off its way");
    }
    const s32 frame = static_cast<s32>(abe.mFrame);
    if (mPhase == 0)
    {
        if (!mGo)
        {
            if (++mTries > 3)
            {
                return TaskStep::Failed("the blind Mudokon won't come down off the ledge");
            }
            // (from the lift, facing it: from the cell left of it where it stands on the lift)
            const s32 at = where == 0 ? mCall : nav.NodeAt(x - 25, 720, false, 10);
            if (at < 0)
            {
                return TaskStep::Failed("no cell to call it from");
            }
            bot.Log("the blind Mudokon#" + std::to_string(mMud) + " at " + std::to_string(x) + "," + std::to_string(y) + (where == 0 ? " on the ledge" : " on the lift") + ": called from " +
                    std::to_string(nav.Nodes()[at].mX) + ",720, down to " + std::to_string(nav.Nodes()[mStage].mX) + ",720");
            mGo = GoToNode(at);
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
        mTalk = 0;
    }
    if (mPhase == 1)
    {
        if (abe.mMove == Move::eCrouch)
        {
            return TaskStep::Do(Prim::Press(Btn::eUp));
        }
        if (!abe.Settled() || abe.mMove != Move::eIdle)
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        if (abe.mFacingLeft)
        {
            return TaskStep::Do(Prim::Face(false));
        }
        if (mTalk > 0 && frame - mTalkAt < (mTalk == 1 ? 40 : 30))
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        if (mTalk == 0)
        {
            s32 up = 0;
            for (const u32 id : mMuds)
            {
                const Entity* m = world.Find(id);
                up += m && !m->mGone && m->mLive && Where(m->mLiveX, m->mLiveY) == 0 ? 1 : 0;
            }
            mAll = where == 0 && up >= 2;
        }
        if (mTalk < 2)
        {
            mTalkAt = frame;
            return TaskStep::Do(Prim::Press(mTalk++ == 0 ? (mAll ? bot.SpeakAll() : bot.SpeakHello()) : bot.SpeakFollow(), 6));
        }
        mPhase = 2;
        mGo = GoToNode(mStage);
    }
    if (mPhase == 2)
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
        mPhase = 3;
        mWaited = 0;
        mStill = 0;
        mLastX = x;
    }
    if (mPhase == 3)
    {
        // (until it stands still on the floor, or has stood still somewhere for a while)
        mStill = x == mLastX && std::abs(y - 720) <= 15 ? mStill + 1 : 0;
        mLastX = x;
        if (++mWaited < 200 && !(where == 2 && mStill >= 10) && mStill < 40)
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        mPhase = 4;
        mTalk = mAll ? 0 : 1;
        mTalkAt = frame - 30;
    }
    if (frame - mTalkAt < 20)
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    if (mTalk < 2)
    {
        mTalkAt = frame;
        return TaskStep::Do(Prim::Press(mTalk++ == 0 ? bot.SpeakAll() : bot.SpeakWait(), 6));
    }
    bot.Log("the blind Mudokon#" + std::to_string(mMud) + " stopped at " + std::to_string(x) + "," + std::to_string(y));
    mPhase = 0;
    mGo.reset();
    return Next(bot, lastFailed);
}

} // namespace BotAe
