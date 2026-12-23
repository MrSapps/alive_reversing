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

// AE: followers wait before a lift that is away, he brings the lift, then calls them on to it.
std::optional<TaskStep> GoToTask::BringTheLiftToTheFollowers(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;

    // (AE, saving them, the Barracks: led to the cell before a lift that is away from its stop there, and then that lift
    // brought to it by him, his own way, the ones he leads left there meanwhile; then on to the portal. See the no-way
    // wait below.)
    if (mLiftStage == 1 && cur == mLiftBoard)
    {
        bool near = false;
        for (const Entity& e : bot.GetWorld().mEntities)
        {
            near = near || (e.mKind == EntityKind::eMudokon && e.mLive && e.mFollowing && std::abs(e.mLiveY - abe.mY) <= 30 && std::abs(e.mLiveX - abe.mX) <= 100);
        }
        if ((!near || !abe.Settled()) && ++mLiftBoardWaits < 300 && mLiftTalk == 0)
        {
            mSteps--;
            return TaskStep::Do(Prim::Wait(1));
        }
        // (told to wait there, all of them, before he goes: following, they walked after him off the top of lift 33 as he
        // hopped up to 1437,900, down to the floor of 1500, and #10008 was fetched by the ride down the Sligs shoot, e192:
        // both at 1362,960 following as he left them)
        if (abe.mMove == Move::eCrouch)
        {
            return TaskStep::Do(Prim::Press(Btn::eUp));
        }
        if (!abe.Settled() || abe.mMove != Move::eIdle)
        {
            mSteps--;
            return TaskStep::Do(Prim::Wait(1));
        }
        if (mLiftTalk == 0)
        {
            mLiftTalk = 1;
            mLiftTalkAt = static_cast<s32>(abe.mFrame);
            bot.Log("all o' ya, wait: the ones he leads left at " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + " while he brings the lift");
            return TaskStep::Do(Prim::Press(bot.SpeakAll(), 6));
        }
        if (static_cast<s32>(abe.mFrame) - mLiftTalkAt < 25)
        {
            mSteps--;
            return TaskStep::Do(Prim::Wait(1));
        }
        mLiftTalk = 0;
        mLiftStage = 2;
        std::string about;
        for (const Entity& e : bot.GetWorld().mEntities)
        {
            if (e.mKind == EntityKind::eMudokon && e.mLive && !e.mGone && std::abs(e.mLiveX - abe.mX) <= 600 && std::abs(e.mLiveY - abe.mY) <= 600)
            {
                about += " #" + std::to_string(e.mId) + " " + std::to_string(e.mLiveX) + "," + std::to_string(e.mLiveY) + (e.mFollowing ? " following" : "");
            }
        }
        bot.Log("(diag: the Mudokons about:" + about + ")");
        bot.Log("the ones he leads are by the lift's stop at " + std::to_string(nav.Nodes()[mLiftStopAt].mX) + "," + std::to_string(nav.Nodes()[mLiftStopAt].mY) + ": left there, the lift brought to it");
        const s32 stopAt = mLiftStopAt;
        mStop = std::make_unique<GoToTask>("Bring the lift to " + std::to_string(nav.Nodes()[stopAt].mX) + "," + std::to_string(nav.Nodes()[stopAt].mY), [stopAt](s32 n)
                                           { return n == stopAt; });
        return TaskStep::Do(Prim::Press(bot.SpeakWait(), 6));
    }
    // (and back with the lift: all o' ya, follow me, for them all, before on)
    if (mLiftStage == 2 && mLiftTalk < 2)
    {
        if (abe.mMove == Move::eCrouch)
        {
            return TaskStep::Do(Prim::Press(Btn::eUp));
        }
        if (!abe.Settled() || abe.mMove != Move::eIdle || (mLiftTalk == 1 && static_cast<s32>(abe.mFrame) - mLiftTalkAt < 25))
        {
            mSteps--;
            return TaskStep::Do(Prim::Wait(1));
        }
        mLiftTalkAt = static_cast<s32>(abe.mFrame);
        if (mLiftTalk++ == 0)
        {
            bot.Log("all o' ya, follow me: the lift at its stop, from " + std::to_string(abe.mX) + "," + std::to_string(abe.mY));
            return TaskStep::Do(Prim::Press(bot.SpeakAll(), 6));
        }
        return TaskStep::Do(Prim::Press(bot.SpeakFollow(), 6));
    }
    if (mLiftStage == 2)
    {
        if (static_cast<s32>(abe.mFrame) - mLiftTalkAt < 30)
        {
            mSteps--;
            return TaskStep::Do(Prim::Wait(1));
        }
        mLiftStage = 3;
        mIsGoal = mGoalAfterLift;
        mLeadNoWay = 0;
        bot.Log(cur == mLiftStopAt ? "the lift is at its stop: on with the ones he leads" : "the lift was not brought to its stop: on all the same");
    }
    return std::nullopt;
}

} // namespace BotAe
