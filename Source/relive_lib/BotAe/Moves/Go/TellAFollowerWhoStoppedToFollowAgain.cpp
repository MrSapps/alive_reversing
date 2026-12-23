#include <cmath>
#include "../../Actions/TaskBase.hpp"
#include "../../Actions/Items/Disarm.hpp"
#include "../GoTo.hpp"
#include "../../Actions/Mudokons/Recruit.hpp"
#include "../../Actions/Mudokons/Rescue.hpp"
#include "../../Actions/Bridge.hpp"
#include "../../Actions/Scrabs/ScrabWary.hpp"
#include "../../Actions/Sligs/TrapSlig.hpp"
#include "../../Actions/Use/Use.hpp"
#include "../../BeatWay.hpp"
#include "../../ZWindow.hpp"
#include "../../Bot.hpp"
#include "../../Domain.hpp"
#include "../../ThrowArc.hpp"
#include "../../FartFlight.hpp"
#include "../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../Actions/TaskHelpers.hpp"


namespace BotAe {

// Leading: a follower close by on his floor has stopped following: tell it to follow again before going on.
std::optional<TaskStep> GoToTask::TellAFollowerWhoStoppedToFollowAgain(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();

    // Leading, one that was following and has stopped, close by on his floor and not at a wheel (where they stop
    // for good), is told to follow again before he goes on. The final Zulag: the Mudokon taken down on the lift at
    // 1962,980 lost him on the way (state 422, then 202) and was left at the top of the lifts' screen.
    if (mLeading)
    {
        const World& world = bot.GetWorld();
        for (const Entity& e : world.mEntities)
        {
            if (e.mKind == EntityKind::eMudokon && e.mLive && e.mFollowing && std::find(mFollowers.begin(), mFollowers.end(), e.mId) == mFollowers.end())
            {
                mFollowers.push_back(e.mId);
            }
        }
        // (AE, saving them, the Barracks: with more than one, all o' ya and follow me from where he is, not a hello from beside
        // the one that stopped: hello is answered by the nearest, and he stepped off the lift for it. Block 2's lift 33 at
        // 1260, waited on for thousands of frames with #10008/#10009 on it: #10009 stopped, the hello went to #10008, and
        // #10009 was left behind, e188.)
        if (mAllYaAt >= 0)
        {
            if (static_cast<s32>(abe.mFrame) - mAllYaAt < 25)
            {
                mSteps--;
                return TaskStep::Do(Prim::Wait(1));
            }
            mAllYaAt = -1;
            return TaskStep::Do(Prim::Press(bot.SpeakFollow(), 6));
        }
        const bool allYa = bot.IsAe() && bot.SavesMudokons() && world.mBarracks && mFollowers.size() >= 2 && mRegains < 3 && abe.Settled();
        if (const u32 id = allYa ? StoppedFollowerBy(world, mFollowers, abe.mX, abe.mY, abe.mHalfScale) : 0)
        {
            if (abe.mMove != Move::eIdle)
            {
                return TaskStep::Do(abe.mMove == Move::eCrouch ? Prim::Press(Btn::eUp) : Prim::Wait(1));
            }
            mRegains++;
            mAllYaAt = static_cast<s32>(abe.mFrame);
            bot.Log("Mudokon#" + std::to_string(id) + " stopped following him: all o' ya and follow me from " + std::to_string(abe.mX) + "," + std::to_string(abe.mY));
            return TaskStep::Do(Prim::Press(bot.SpeakAll(), 6));
        }
        for (const u32 id : abe.Settled() && mRegains < 3 && mFallerLead == 0 && mDrillSplit == 0 && mBgSplit == 0 ? mFollowers : std::vector<u32>{})
        {
            const Entity* mud = world.Find(id);
            if (!mud || !mud->mLive || mud->mFollowing || mud->mHalf != abe.mHalfScale || std::abs(mud->mLiveY - abe.mY) > 30 || std::abs(mud->mLiveX - abe.mX) > 200)
            {
                continue;
            }
            bool atWheel = false;
            for (const Entity& w : world.mEntities)
            {
                atWheel = atWheel || (w.mKind == EntityKind::eWorkWheel && std::abs(w.CentreX() - mud->mLiveX) <= 25 && std::abs(w.mY2 - mud->mLiveY) <= 30);
            }
            if (!atWheel)
            {
                mRegains++;
                bot.Log("Mudokon#" + std::to_string(id) + " stopped following him: telling it to again");
                mStop = std::make_unique<RecruitTask>(id);
                return Next(bot, "");
            }
        }
    }
    return std::nullopt;
}

} // namespace BotAe
