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

#include "Rescuing.hpp"
#include "Helpers.hpp"

namespace BotAe {

// The step of the way, or of the wary task that goes before it (fills step).
std::optional<TaskStep> RescueTask::TakeTheNextStepOfTheWay(Rescuing& r)
{
    Bot& bot = r.mBot;
    const std::string& lastFailed = r.mLastFailed;

    TaskStep& step = r.mStep;
    if (mWary)
    {
        step = mWary->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim)
        {
            return step;
        }
        mWary.reset();
    }
    else if (!RunGo(mGo, bot, lastFailed, step))
    {
        return step;
    }
    return std::nullopt;
}

// AO: a lead held up by a saw that never rests as its switch is: turned the way that rests by its lever first.
std::optional<TaskStep> RescueTask::TurnTheSawThatHoldsUpTheLead(Rescuing& r)
{
    Bot& bot = r.mBot;
    const World& world = *r.mWorld;
    const Entity*& mud = r.mMud;
    const Entity*& portal = r.mPortal;
    TaskStep& step = r.mStep;

    // (AO, saving them: a lead held up by a saw that never rests as its switch is, with the one that follows him on the far
    // side of it from the portal: turned the way that rests by its lever first, as on the way to a floor's end. RuptureFarms'
    // path 15, Secret Area B: the lever that slowed saw 11002 above speeds up the one of 5574..5598 on the floor of 1275,
    // between where they land and the portal, "flip the lever again".)
    if (step.mKind == TaskStep::Kind::eFailed && !bot.IsAe() && bot.SavesMudokons() && mud && mud->mLive && mSawFlips < 2)
    {
        const SweepAt* gapless = GaplessSaw(world.mSweeps, mud->mLiveX, portal->CentreX(), mud->mLiveY, mud->mHalf);
        if (gapless && mud->mFollowing && SawFlipLever(bot, *gapless))
        {
            mGo.reset();
            return Next(bot, "");
        }
        bot.Log("(the lead failed: " + step.mWhy + "; no saw that never rests over Mudokon#" + std::to_string(mMud) + "'s way from " + std::to_string(mud->mLiveX) + "," + std::to_string(mud->mLiveY) + " to " +
                std::to_string(portal->CentreX()) + (gapless ? ", or no way to its lever" : "") + (mud->mFollowing ? ")" : ", not following)"));
    }
    return std::nullopt;
}

// AE: off the portal's screen alone and back, a way that went otherwise than planned is tried again.
std::optional<TaskStep> RescueTask::TryTheWayBackOutOfReachOfTheDovesAgain(Rescuing& r)
{
    Bot& bot = r.mBot;
    const Entity*& portal = r.mPortal;
    TaskStep& step = r.mStep;

    // (AE, saving them: off the portal's screen alone and back, a way that went otherwise than planned is tried again; a
    // second time any way off, and any cell back out of reach of the doves)
    if (step.mKind == TaskStep::Kind::eFailed && mDovesWait && (mPhase == RescuePhase::eComeBackToACellOutOfReachOfTheDoves || mPhase == RescuePhase::eChantAfterComingBack) && mDovesRetries < 3)
    {
        mDovesRetries++;
        const NavGraph* g = &bot.Nav();
        const World* w = &bot.GetWorld();
        const s32 cam = g->CameraOf(portal->CentreX(), portal->mY2 - 5);
        const s32 left = portal->mX1;
        const s32 py = portal->mY2;
        const s32 scale = portal->mHalf ? 2 : 1;
        bot.Log("(" + std::string(mPhase == RescuePhase::eComeBackToACellOutOfReachOfTheDoves ? "off the portal's screen" : "back out of reach of its doves") + ": " + step.mWhy + "; again)");
        if (mPhase == RescuePhase::eComeBackToACellOutOfReachOfTheDoves)
        {
            mGo = std::make_unique<GoToTask>("off the portal's screen", [g, cam](s32 n)
                                             { return g->CameraOf(g->Nodes()[n].mX, g->Nodes()[n].mY - 5) != cam; });
        }
        else
        {
            const bool any = mDovesRetries >= 2;
            mGo = std::make_unique<GoToTask>("back out of reach of the doves", [g, w, cam, left, py, scale, any](s32 n)
                                             {
                                                 const NavNode& at = g->Nodes()[n];
                                                 return DovesSpot(*g, *w, n, cam, left, py, scale, 75 + 4) || (any && g->CameraOf(at.mX, at.mY - 5) == cam && !at.mHazard && at.mTrapDoor < 0 && (std::abs(at.mX - left) * scale >= 79 || std::abs(at.mY - py) * scale >= 40));
                                             });
        }
        return Next(bot, "");
    }
    return std::nullopt;
}

// A step that failed is the answer.
std::optional<TaskStep> RescueTask::GiveBackAFailedStep(Rescuing& r)
{
    TaskStep& step = r.mStep;

    if (step.mKind == TaskStep::Kind::eFailed)
    {
        return step;
    }
    return std::nullopt;
}

} // namespace BotAe
