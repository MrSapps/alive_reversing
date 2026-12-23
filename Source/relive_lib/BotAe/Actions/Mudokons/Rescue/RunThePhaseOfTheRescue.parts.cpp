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

namespace BotAe {

// Let it catch up.
std::optional<TaskStep> RescueTask::LetItCatchUp(Rescuing& r)
{
    Bot& bot = r.mBot;
    const Entity*& mud = r.mMud;
    const Entity*& portal = r.mPortal;
    const AbeState& abe = *r.mAbe;
    const s32& cell = r.mCell;

    // (AO, saving them: brought along its floor by his x: until it stands on the portal's floor on the portal's screen)
    if (mLeadByX)
    {
        const bool there = mud->mLive && bot.Nav().CameraOf(mud->mLiveX, mud->mLiveY - 5) == bot.Nav().CameraOf(portal->CentreX(), portal->mY2 - 5) &&
                           Domain::AoRunsToPortalAlone(mud->mLiveX, mud->mLiveY, portal->CentreX(), Domain::AoPortalFloorY(bot.Nav(), portal->CentreX(), portal->mY2, portal->mHalf));
        // (AO: after meat for a pack, the pack is eating for 220 frames and he is out of its reach for as long as it is: not waited on
        // to stand, it runs in by itself once the portal is open (Mudokon::FindBirdPortal))
        const bool stood = MudokonStood(there, mPackFed, mud->mLiveX, mByXMudX);
        mByXMudX = mud->mLive ? mud->mLiveX : -1;
        if (!stood)
        {
            if (++mWaits > 60)
            {
                mLeadByX = false;
                return TaskStep::Failed("the Mudokon did not come along its floor to its portal's");
            }
            return TaskStep::Do(Prim::Wait(10));
        }
        bot.Log("Mudokon#" + std::to_string(mMud) + " stands on its portal's floor at " + std::to_string(mud->mLiveX) + "," + std::to_string(mud->mLiveY) + ": the chant from here");
        mChantFrom = bot.AbeNode();
        mWaits = 0;
        return Next(bot, "");
    }
    if (!mud->mLive)
    {
        return TaskStep::Failed("lost the Mudokon");
    }
    // (a blind one doesn't come: it runs for the portal from where it is once that opens)
    if (!mud->mBlind && std::abs(mud->mLiveX - abe.mX) > 5 * cell && ++mWaits < 40)
    {
        return TaskStep::Do(Prim::Wait(15));
    }
    mPhase = RescuePhase::eChant;
    mWaits = 0;
    return Next(bot, "");
    return std::nullopt;
}

// Back from off its screen: start over.
std::optional<TaskStep> RescueTask::StartOverFromOffTheScreen(Rescuing& r)
{
    Bot& bot = r.mBot;

    mPhase = RescuePhase::eLeadItToThePortal;
    return Next(bot, "");
    return std::nullopt;
}

// Led onto the trap doors: until it is down on the portal's floor, then chant.
std::optional<TaskStep> RescueTask::WaitUntilItIsDownFromTheTrapDoors(Rescuing& r)
{
    Bot& bot = r.mBot;
    const Entity*& mud = r.mMud;
    const Entity*& portal = r.mPortal;

    if (!mud->mLive)
    {
        return TaskStep::Failed("lost the Mudokon");
    }
    if (mud->mLiveY < portal->mY2 - 40 && ++mWaits < 60)
    {
        return TaskStep::Do(Prim::Wait(10));
    }
    // (down there: led to the portal from its floor as any other, he goes down after it. Chanted for from the
    // floor over it, no portal opened for it, Necrum's secret 12.)
    bot.Log(mud->mLiveY < portal->mY2 - 40 ? "Mudokon#" + std::to_string(mMud) + " is still over the portal's floor: chanting" : "Mudokon#" + std::to_string(mMud) + " is down on the portal's floor: down after it to lead it to the portal");
    mWaits = 0;
    if (mud->mLiveY < portal->mY2 - 40)
    {
        mPhase = RescuePhase::eChant;
        return Next(bot, "");
    }
    // Its birds flew off at the talk (Dove: a word said scares them): off the portal's screen and back to bring
    // them home, not leading it, and chanted for from where he comes back. ("Roll off the screen to the right and
    // back, then chant to free the pair.")
    {
        const NavGraph* g = &bot.Nav();
        const s32 cam = g->CameraOf(portal->CentreX(), portal->mY2 - 5);
        mPhase = RescuePhase::eGoBackOntoTheScreen;
        bot.Log("Mudokon#" + std::to_string(mMud) + " is down on the portal's floor: off the screen and back for the birds, then chant");
        mGo = std::make_unique<GoToTask>("off the portal's screen", [g, cam](s32 n)
                                         { return g->CameraOf(g->Nodes()[n].mX, g->Nodes()[n].mY - 5) != cam; });
        return Next(bot, "");
    }
    return std::nullopt;
}

// Off the portal's screen: back onto it.
std::optional<TaskStep> RescueTask::GoBackOntoTheScreen(Rescuing& r)
{
    Bot& bot = r.mBot;
    const Entity*& portal = r.mPortal;

    const NavGraph* g = &bot.Nav();
    const s32 cam = g->CameraOf(portal->CentreX(), portal->mY2 - 5);
    const s32 px = portal->CentreX();
    const s32 py = portal->mY2;
    mPhase = RescuePhase::eChantAfterComingBack;
    mGo = std::make_unique<GoToTask>("back onto the portal's screen", [g, cam, px, py](s32 n)
                                     {
                                         const NavNode& at = g->Nodes()[n];
                                         return g->CameraOf(at.mX, at.mY - 5) == cam && !at.mHazard && !at.mLow && at.mTrapDoor < 0 && (std::abs(at.mX - px) > 110 || std::abs(at.mY - py) > 40);
                                     });
    return Next(bot, "");
    return std::nullopt;
}

// Back: chant.
std::optional<TaskStep> RescueTask::ChantAfterComingBack(Rescuing& r)
{
    Bot& bot = r.mBot;

    mPhase = RescuePhase::eChant;
    mWaits = 0;
    return Next(bot, "");
    return std::nullopt;
}

// AE: off its screen: back to a cell out of reach, then chant.
std::optional<TaskStep> RescueTask::ComeBackToACellOutOfReachOfTheDoves(Rescuing& r)
{
    Bot& bot = r.mBot;
    const Entity*& portal = r.mPortal;
    const AbeState& abe = *r.mAbe;

    const NavGraph* g = &bot.Nav();
    const World* w = &bot.GetWorld();
    const s32 cam = g->CameraOf(portal->CentreX(), portal->mY2 - 5);
    const s32 left = portal->mX1;
    const s32 py = portal->mY2;
    const s32 scale = portal->mHalf ? 2 : 1;
    if (WaitForFliers(bot, abe.mX, portal->CentreX(), abe.mY, "him coming back"))
    {
        return TaskStep::Do(Prim::Wait(10));
    }
    mPhase = RescuePhase::eChantAfterComingBack;
    bot.Log("off the portal's screen: back to chant from out of reach of its doves");
    const bool anyFloor = mDovesAnyFloor;
    mGo = std::make_unique<GoToTask>("back out of reach of the doves", [g, w, cam, left, py, scale, anyFloor](s32 n)
                                     { return anyFloor ? GoToTask::DovesSpotAny(*g, *w, n, cam, left, py, scale, 75 + 4) : DovesSpot(*g, *w, n, cam, left, py, scale, 75 + 4); });
    return Next(bot, "");
    return std::nullopt;
}

// AE, the Brewery: led to the lever of a switch that shuts the way, with them all in by him.
std::optional<TaskStep> RescueTask::LeadItToTheLeverOfTheSwitchThatShutsTheWay(Rescuing& r)
{
    Bot& bot = r.mBot;
    const std::string& lastFailed = r.mLastFailed;
    const World& world = *r.mWorld;
    const AbeState& abe = *r.mAbe;
    const s32& cell = r.mCell;

    bool near = true;
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind == EntityKind::eMudokon && !e.mGone && e.mLive && e.mFollowing && std::abs(e.mLiveY - abe.mY) <= 30)
        {
            near = near && std::abs(e.mLiveX - abe.mX) <= 3 * cell;
        }
    }
    if (!near && ++mWaits < 40)
    {
        return TaskStep::Do(Prim::Wait(15));
    }
    if (mBlindFlip)
    {
        const TaskStep use = mBlindFlip->Next(bot, lastFailed);
        if (use.mKind == TaskStep::Kind::ePrim)
        {
            return use;
        }
        mBlindFlip.reset();
        if (use.mKind == TaskStep::Kind::eFailed)
        {
            return TaskStep::Failed("couldn't open the way on: " + use.mWhy, use);
        }
    }
    mPhase = RescuePhase::eLeadItToThePortal;
    mWaits = 0;
    return Next(bot, "");
    return std::nullopt;
}

} // namespace BotAe
