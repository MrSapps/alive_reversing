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

#include "Chanting.hpp"

namespace BotAe {

// Crouched (come back onto the portal's screen with a roll) he can't chant: up first.
std::optional<TaskStep> RescueTask::StandUpToChant(Rescuing& r, Chanting& chanting)
{
    Bot& bot = r.mBot;

    // Crouched (come back onto the portal's screen with a roll) he can't chant: up first. (Necrum's secret 12:
    // crouched at 2612,460 the chant did nothing and the birds were taken for scared off.)
    if (bot.SavesMudokons() && bot.Abe().mMove == Move::eCrouch && mStandUps < 5)
    {
        mStandUps++;
        return TaskStep::Do(Prim::Press(Btn::eUp));
    }
    return std::nullopt;
}

// AO, saving them: its brain isn't read as AE's is, so an open portal of its own is taken for it being on its way
// (Brain_6_Escape).
std::optional<TaskStep> RescueTask::SeeWhetherItsPortalIsOpen(Rescuing& r, Chanting& chanting)
{
    Bot& bot = r.mBot;
    const World& world = *r.mWorld;
    const Entity*& portal = r.mPortal;

    // Brain_6_Escape: it has seen the portal open and is on its way
    // (AO, saving them: its brain isn't read as AE's is (GameView: mState is 0 once it escapes), so an open portal of
    // its own is taken for it being on its way)
    chanting.mAoOpen = false;
    bool& aoOpen = chanting.mAoOpen;
    if (!bot.IsAe() && bot.SavesMudokons())
    {
        for (const RockAt& at : world.mPortalsOpen)
        {
            aoOpen = aoOpen || (std::abs(at.mX - portal->CentreX()) <= 40 && std::abs(at.mY - portal->mY2) <= 120);
        }
    }
    return std::nullopt;
}

// No portal: its birds have been scared off (Abe came too close): off its screen and back, or out of reach of the
// doves with it.
std::optional<TaskStep> RescueTask::BringItsBirdsHomeWhenNoPortalOpens(Rescuing& r, Chanting& chanting)
{
    Bot& bot = r.mBot;
    const Entity*& mud = r.mMud;
    const Entity*& portal = r.mPortal;
    bool& aoOpen = chanting.mAoOpen;

    if (++mWaits > 8 && mud->mState / 100 != 6 && !aoOpen && mRespawns < 2)
    {
        // No portal: its birds have been scared off (Abe came too close). It is back when its screen
        // is come into again.
        const NavGraph& graph = bot.Nav();
        const NavGraph* g = &graph;
        const s32 cam = graph.CameraOf(portal->CentreX(), portal->mY2 - 5);
        mRespawns++;
        mWaits = 0;
        // (AE, saving them: it is led to a cell level with the portal out of reach of its doves and told to wait
        // there, then he goes off the screen alone and comes back to another such cell, and chants. Led off and back
        // the ones following him go where he goes: Bonewerkz' path 3, the lift of 1931..1962 stops within reach of
        // the Shrykull portal of 1980, the way off the screen is over its open trap door, and #12015 and he fell
        // through it to the floor of 429, where no chant brings it to the portal. "Lever brings the left lift down,
        // chant".)
        // (a Mudokon is not what scares them, BirdPortal::IsScaredAway: it waits where it is, by the portal)
        if (bot.IsAe() && bot.SavesMudokons() && mud->mLive && !mDovesWait && !mud->mBlind)
        {
            mDovesWait = true;
            mPhase = RescuePhase::eGoOffTheScreenOutOfReachOfTheDoves;
            bot.Log("no portal opened for " + Name() + ": it is told to wait, and he goes off its screen and back alone, to chant from out of reach of the doves");
            return Next(bot, "");
        }
        mPhase = RescuePhase::eStartOverFromOffTheScreen;
        bot.Log("no portal opened for " + Name() + ": off its screen and back to bring its birds home");
        if (StartHangTrip(bot, cam, mud->mLive && mud->mFollowing))
        {
            return Next(bot, "");
        }
        mGo = std::make_unique<GoToTask>("off the portal's screen", [g, cam](s32 n)
                                         { return g->CameraOf(g->Nodes()[n].mX, g->Nodes()[n].mY - 5) != cam; });
        mGo->SetLeading(true);
        return Next(bot, "");
    }
    return std::nullopt;
}

// Chanting did not send the Mudokon through: gives up.
std::optional<TaskStep> RescueTask::GiveUpWhenTheChantSendsItNowhere(Rescuing& r, Chanting& chanting)
{
    if (mWaits > 30)
    {
        return TaskStep::Failed("chanting didn't send the Mudokon through");
    }
    return std::nullopt;
}

// Chants.
std::optional<TaskStep> RescueTask::ChantForIt(Rescuing& r, Chanting& chanting)
{
    return TaskStep::Do(Prim::Wait(40, Btn::eChant));
    return std::nullopt;
    return std::nullopt;
}

} // namespace BotAe
