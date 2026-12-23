#include <cmath>
#include "../TaskBase.hpp"
#include "Recruit.hpp"
#include "Rescue.hpp"
#include "SickGroup.hpp"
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

SickGroupTask::~SickGroupTask() = default;

TaskStep SickGroupTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    if (mRescue && !mRecruit)
    {
        // On the way down from the floor of 1140, before the floor of the Sligs in the background: whoever of them has stopped
        // following (on his screen) is told again before he goes on, from under its ledge if there is no way back up to it.
        // Seed 1: #3001, #3002 and #4000 stopped at 1312,1240 as he waited for a way they could come by; 4 came on to the
        // split at 1987, 2 were left.
        const AbeState& abe = bot.Abe();
        const NavGraph& nav = bot.Nav();
        const bool before = abe.mY <= 1250 || (abe.mY <= 1450 && abe.mX < 1340);
        if (before && mRetold < 12 && abe.Settled() && abe.mMove == Move::eIdle && bot.AbeNode() >= 0)
        {
            for (const u32 id : mMuds)
            {
                const Entity* m = world.Find(id);
                if (!m || m->mGone || !m->mLive || m->mFollowing || m->mHalf != abe.mHalfScale || std::abs(m->mLiveY - abe.mY) > 260 ||
                    nav.CameraOf(m->mLiveX, m->mLiveY - 5) != nav.CameraOf(abe.mX, abe.mY - 5) || mAsked[id] >= 6)
                {
                    continue;
                }
                mRetold++;
                mAsked[id]++;
                mRecruit = std::make_unique<RecruitTask>(id);
                mRecruit->SetAll(true);
                const s32 mudNode = nav.NodeAt(m->mLiveX, m->mLiveY, m->mHalf, 20);
                std::vector<s32> way;
                const bool remote = mudNode < 0 || !nav.FindPath(bot.AbeNode(), mudNode, bot.EdgeCostFn(), way);
                mRecruit->SetRemote(remote);
                bot.Log("the group: Mudokon#" + std::to_string(id) + " stopped following: told again" + (remote ? " from where he is" : "") + " before he goes on");
                break;
            }
        }
    }
    if (mRescue && !mRecruit)
    {
        return mRescue->Next(bot, lastFailed);
    }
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
            bot.Log("(the group: " + step.mWhy + ")");
        }
        if (mRescue)
        {
            return Next(bot, lastFailed);
        }
    }
    // The sick ones first (the chant cures them all), then each of the rest: all o' ya, follow me
    for (const bool sickPass : {true, false})
    {
        for (const u32 id : mMuds)
        {
            const Entity* m = world.Find(id);
            if (!m || m->mGone || !m->mLive || (m->mFollowing && m->mMood != MudMood::eSick) || (sickPass && m->mMood != MudMood::eSick) || mAsked[id] >= 3)
            {
                continue;
            }
            mAsked[id]++;
            bot.Log("the group: Mudokon#" + std::to_string(id) + (m->mMood == MudMood::eSick ? " cured and" : "") + " told to follow");
            mRecruit = std::make_unique<RecruitTask>(id);
            mRecruit->SetAll(true);
            // (up on a ledge he has no way back onto: told from where he is, and it comes down to him)
            const NavGraph& nav = bot.Nav();
            const s32 mudNode = nav.NodeAt(m->mLiveX, m->mLiveY, m->mHalf, 20);
            std::vector<s32> way;
            mRecruit->SetRemote(bot.AbeNode() >= 0 && (mudNode < 0 || !nav.FindPath(bot.AbeNode(), mudNode, bot.EdgeCostFn(), way)));
            return Next(bot, lastFailed);
        }
    }
    s32 following = 0;
    for (const u32 id : mMuds)
    {
        const Entity* m = world.Find(id);
        following += m && !m->mGone && m->mFollowing ? 1 : 0;
    }
    bot.Log("the group: " + std::to_string(following) + " of " + std::to_string(mMuds.size()) + " following, led with Mudokon#" + std::to_string(mLead));
    mRescue = std::make_unique<RescueTask>(mLead, mPortal);
    return mRescue->Next(bot, lastFailed);
}

} // namespace BotAe
