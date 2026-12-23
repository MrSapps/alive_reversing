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

#include "OffTheScreen.hpp"

namespace BotAe {

// The chant played out first: said in the middle of it, the wait was never said.
std::optional<TaskStep> RescueTask::LetHimSettleBeforeItIsToldToWait(Rescuing& r, OffTheScreen& away)
{
    Bot& bot = r.mBot;

    // (the chant played out first: said in the middle of it, the wait was never said, and it followed him off and
    // back, to the far side of the open trap door from the portal, where it never went in)
    if (!mDovesWaitSaid && !bot.Abe().Settled() && mDovesSettle++ < 60)
    {
        return TaskStep::Do(Prim::Wait(2));
    }
    return std::nullopt;
}

// Tells it to wait.
std::optional<TaskStep> RescueTask::TellItToWaitHere(Rescuing& r, OffTheScreen& away)
{
    Bot& bot = r.mBot;
    const Entity*& mud = r.mMud;

    if (!mDovesWaitSaid)
    {
        mDovesWaitSaid = true;
        bot.Log("Mudokon#" + std::to_string(mMud) + " told to wait at " + std::to_string(mud->mLive ? mud->mLiveX : -1) + ": off the portal's screen alone");
        return TaskStep::Do(Prim::Press(bot.SpeakWait(), 6));
    }
    return std::nullopt;
}

// Heard: it stops following; told again if not.
std::optional<TaskStep> RescueTask::WaitForItToStopFollowing(Rescuing& r, OffTheScreen& away)
{
    Bot& bot = r.mBot;
    const Entity*& mud = r.mMud;

    // (heard: it stops following; told again if not)
    if (mud->mLive && mud->mFollowing && mDovesSettle < 200)
    {
        mDovesSettle += 2;
        if (mDovesSettle % 40 == 0 && bot.Abe().Settled())
        {
            bot.Log("Mudokon#" + std::to_string(mMud) + " still follows: wait, again");
            return TaskStep::Do(Prim::Press(bot.SpeakWait(), 6));
        }
        return TaskStep::Do(Prim::Wait(2));
    }
    return std::nullopt;
}

// Off the screen to where the way back to a cell out of reach of the doves keeps out of reach: where the portal is,
// and where he is.
std::optional<TaskStep> RescueTask::NoteWhereThePortalAndItsDovesAre(Rescuing& r, OffTheScreen& away)
{
    Bot& bot = r.mBot;
    const Entity*& portal = r.mPortal;

    // (off the screen to where the way back to a cell out of reach of the doves keeps out of reach: back down the
    // lift of 1931..1962, which stops within reach of the Shrykull portal of 1980, the doves flew off again)
    away.mG = &bot.Nav();
    const NavGraph*& g = away.mG;
    away.mW = &bot.GetWorld();
    away.mCam = g->CameraOf(portal->CentreX(), portal->mY2 - 5);
    away.mLeft = portal->mX1;
    away.mPy = portal->mY2;
    away.mScale = portal->mHalf ? 2 : 1;
    away.mHalf = portal->mHalf;
    mPhase = RescuePhase::eComeBackToACellOutOfReachOfTheDoves;
    away.mFrom = bot.AbeNode();
    return std::nullopt;
}

// AE, saving them: the ways onto the portal's screen from off it that land in a drill's reach are kept off from the
// start, there and back.
std::optional<TaskStep> RescueTask::KeepOffTheWaysIntoADrillsReach(Rescuing& r, OffTheScreen& away)
{
    Bot& bot = r.mBot;
    const NavGraph*& g = away.mG;
    const s32& cam = away.mCam;

    // (AE, saving them: the ways onto the portal's screen from off it that he can't stop on and that land in a drill's
    // reach are kept off from the start, there and back: the drill isn't about until its screen is, and such a way
    // is banned then, half way. Bonewerkz' Secret 24: off by the well of 1037,880 to 1959,558, whose way back
    // lands at 937,980 under the drill of 926..949: banned there, he had no way back, and the Mudokon was lost.)
    if (bot.IsAe() && bot.SavesMudokons())
    {
        for (s32 e = 0; e < static_cast<s32>(g->Edges().size()); e++)
        {
            const NavEdge& be = g->Edges()[e];
            if (be.mKind != EdgeKind::eWalk && be.mKind != EdgeKind::eRoll && g->Nodes()[be.mTo].mSweep >= 0 &&
                g->CameraOf(g->Nodes()[be.mTo].mX, g->Nodes()[be.mTo].mY - 5) == cam && g->CameraOf(g->Nodes()[be.mFrom].mX, g->Nodes()[be.mFrom].mY - 5) != cam &&
                bot.BanBlindDrill(e))
            {
                bot.Log("(kept off: " + std::string(EdgeKindName(be.mKind)) + " " + std::to_string(g->Nodes()[be.mFrom].mX) + "," + std::to_string(g->Nodes()[be.mFrom].mY) + "->" +
                        std::to_string(g->Nodes()[be.mTo].mX) + "," + std::to_string(g->Nodes()[be.mTo].mY) + ", into a drill's reach on the portal's screen)");
            }
        }
    }
    return std::nullopt;
}

// He goes off the portal's screen alone.
std::optional<TaskStep> RescueTask::GoOffTheScreenAlone(Rescuing& r, OffTheScreen& away)
{
    Bot& bot = r.mBot;
    const NavGraph*& g = away.mG;
    const s32& cam = away.mCam;
    std::shared_ptr<std::vector<char>>& clean = away.mClean;
    s32& cleanCount = away.mCleanCount;

    bot.Log("off the portal's screen alone: " + std::to_string(cleanCount) + " cells off it to come back from out of reach of its doves");
    if (cleanCount > 0)
    {
        mGo = std::make_unique<GoToTask>("off the portal's screen", [clean](s32 n)
                                         { return (*clean)[n] != 0; });
        return Next(bot, "");
    }
    mGo = std::make_unique<GoToTask>("off the portal's screen", [g, cam](s32 n)
                                     { return g->CameraOf(g->Nodes()[n].mX, g->Nodes()[n].mY - 5) != cam; });
    return Next(bot, "");
    return std::nullopt;
    return std::nullopt;
}

} // namespace BotAe
