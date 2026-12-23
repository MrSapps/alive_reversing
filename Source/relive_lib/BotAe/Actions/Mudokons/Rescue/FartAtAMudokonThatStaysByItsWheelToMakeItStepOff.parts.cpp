#include <cmath>
#include "../../TaskBase.hpp"
#include "../../../Moves/GoTo.hpp"
#include "../Kill.hpp"
#include "../Recruit.hpp"
#include "../Rescue.hpp"
#include "../../Scrabs/ScrabWary.hpp"
#include "../../Use/Use.hpp"
#include "../../../BeatWay.hpp"
#include "../../../ZWindow.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../FartFlight.hpp"
#include "../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../TaskHelpers.hpp"

#include "Farting.hpp"

namespace BotAe {

// Walks to where he farts from.
std::optional<TaskStep> RescueTask::RunTheWalkToWhereHeFarts(Rescuing& r, Farting& farting)
{
    Bot& bot = r.mBot;
    const std::string& lastFailed = r.mLastFailed;

    TaskStep push;
    if (!RunGo(mPushGo, bot, lastFailed, push))
    {
        return push;
    }
    return std::nullopt;
}

// Waits while the Mudokon steps off.
std::optional<TaskStep> RescueTask::WaitWhileItStepsAfterTheFart(Rescuing& r, Farting& farting)
{
    if (mPushWait > 0)
    {
        mPushWait--;
        return TaskStep::Do(Prim::Wait(1));
    }
    return std::nullopt;
}

// Notes where the Mudokon is after it was farted at.
std::optional<TaskStep> RescueTask::NoteWhereItStoodAfterTheFart(Rescuing& r, Farting& farting)
{
    const Entity*& mud = r.mMud;
    const AbeState& abe = *r.mAbe;

    if (mud->mLiveX != mPushLastX || mud->mLiveY != mPushLastY)
    {
        mPushLastX = mud->mLiveX;
        mPushLastY = mud->mLiveY;
        mPushSince = static_cast<s32>(abe.mFrame);
    }
    return std::nullopt;
}

// Its cell and the portal's.
std::optional<TaskStep> RescueTask::FindTheCellsOfItAndItsPortal(Rescuing& r, Farting& farting)
{
    Bot& bot = r.mBot;
    const Entity*& mud = r.mMud;
    const Entity*& portal = r.mPortal;

    farting.mNav = &bot.Nav();
    const NavGraph& nav = *farting.mNav;
    farting.mMudNode = nav.NodeAt(mud->mLiveX, mud->mLiveY, mud->mHalf, 20);
    farting.mPortalNode = Domain::UseNode(nav, *portal, nullptr);
    return std::nullopt;
}

// Once begun, while it is on that floor: he is up there with it; when it left it, the push is over.
std::optional<TaskStep> RescueTask::GiveUpWhenItLeftItsFloor(Rescuing& r, Farting& farting)
{
    Bot& bot = r.mBot;
    const AbeState& abe = *r.mAbe;
    const NavGraph& nav = *farting.mNav;
    const s32& mudNode = farting.mMudNode;

    // (and on with it once begun, while it is on that floor: he is up there with it then)
    if (mPushLine >= 0 && (mudNode < 0 || nav.Nodes()[mudNode].mLine != mPushLine))
    {
        bot.Log("Mudokon#" + std::to_string(mMud) + " is off its floor");
        mPushLine = -1;
        mPushSince = static_cast<s32>(abe.mFrame);
    }
    return std::nullopt;
}

} // namespace BotAe
