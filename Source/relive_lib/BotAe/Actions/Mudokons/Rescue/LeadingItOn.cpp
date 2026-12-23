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

// Crouched on his way where there is no room to stand: the way there knows when he can get up; otherwise he stands
// up.
std::optional<TaskStep> RescueTask::StandUpWhenCrouchedWithNoReasonTo(Rescuing& r)
{
    Bot& bot = r.mBot;
    const AbeState& abe = *r.mAbe;

    // (crouched on his way where there is no room to stand: the way there knows when he can get up)
    mNoStand = abe.mMove == Move::eCrouch && (mNoStand || bot.LastPrimNoReaction());
    // (AE: nor while the talk to it has him crouched to turn off a UXB right by it. Mines path 1, Mudokon#6005 between
    // the UXBs at 1663 and 1713: stood up each time he had crouched for the first, for 80,000 frames.)
    const bool recruitDown = mRecruit && (mRecruit->Ducked() || (bot.IsAe() && mRecruit->Disarming()));
    // (nor while the ones he leads wait under the Sligs in the background and he goes on alone, crouched in a cover to time it:
    // Zulag 11 at 1987,1500, down to wait and stood up again by this, over and over for 4000 frames)
    if (abe.mMove == Move::eCrouch && !mNoStand && !(mGo && (mGo->Disarming() || mGo->Ducked() || mGo->ZDown() || mGo->BgSplitting())) && !recruitDown && !GoToTask::SweepOver(bot.Nav(), bot.GetWorld(), bot.AbeNode()))
    {
        return TaskStep::Do(Prim::Press(Btn::eUp));
    }
    return std::nullopt;
}

// A blind Mudokon is led to where it is to wait.
std::optional<TaskStep> RescueTask::LeadABlindMudokonToItsPlace(Rescuing& r)
{
    Bot& bot = r.mBot;
    const std::string& lastFailed = r.mLastFailed;
    const Entity*& mud = r.mMud;
    const Entity*& portal = r.mPortal;

    if (mud->mBlind && mPhase < RescuePhase::eChant && !mBlindThere)
    {
        TaskStep lead;
        if (!LeadBlind(bot, *mud, *portal, lastFailed, lead))
        {
            return lead;
        }
        mBlindThere = true;
        bot.Log("the blind Mudokon is on the portal's floor at " + std::to_string(mud->mLiveX));
        if (mDownOnly)
        {
            return TaskStep::Done();
        }
    }
    return std::nullopt;
}

// AO: notes that it follows him.
std::optional<TaskStep> RescueTask::NoteThatTheMudokonFollowsHim(Rescuing& r)
{
    Bot& bot = r.mBot;
    const Entity*& mud = r.mMud;

    // (AO: one that was following and is off his screen now, left behind as he went on to the next: it comes after
    // him, walking on through the gap between the screens (BetweenCameras_418500 keeps it at it). Waited for. The Rupture
    // Farms return's first Mudokon.)
    if (!bot.IsAe() && mud->mFollowing)
    {
        mWasFollowing = true;
        mOffWaits = 0;
    }
    return std::nullopt;
}

// AO: one that was following and is off his screen now comes after him through the gap between the screens: waited
// for.
std::optional<TaskStep> RescueTask::WaitForAMudokonThatFollowedHimOffTheScreen(Rescuing& r)
{
    Bot& bot = r.mBot;
    const Entity*& mud = r.mMud;

    // (not when it is brought along its own floor by his x, him on another: it is behind him off his screen on purpose, below)
    if (!bot.IsAe() && !mud->mLive && mWasFollowing && mPhase < RescuePhase::eChant && mOffWaits < 600 && !mLeadByX)
    {
        mOffWaits += 10;
        if (mOffWaits == 10)
        {
            bot.Log("Mudokon#" + std::to_string(mMud) + " is behind him off this screen: waiting for it to come on");
        }
        return TaskStep::Do(Prim::Wait(10));
    }
    return std::nullopt;
}

// AE: not while he is on his way past a thing that falls over and over, or at a fast drill that splits them up.
std::optional<TaskStep> RescueTask::LeadOnPastAThingThatFallsOrADrillThatSplitsThem(Rescuing& r)
{
    Bot& bot = r.mBot;
    const std::string& lastFailed = r.mLastFailed;
    const World& world = *r.mWorld;
    const Entity*& mud = r.mMud;
    const AbeState& abe = *r.mAbe;

    // (AE, saving them: not while he is on his way past a thing that falls over and over on his own, the ones following told
    // to wait for him: from there, past it, they are told again, GoToTask)
    // (nor while they are split up at a fast drill, to come under it one at a time: whichever comes first is led on. FeeCo's
    // lobby, Secret 26: told again from here, all three that still listened came, and were split up again, for ever)
    if (!mud->mFollowing && mPhase < RescuePhase::eChant && !mud->mBlind && mGo && (mGo->FallerLeading() || mGo->DrillSplitting()) && bot.IsAe() && bot.SavesMudokons())
    {
        const TaskStep led = mGo->Next(bot, lastFailed);
        if (led.mKind == TaskStep::Kind::ePrim)
        {
            return led;
        }
        bot.Log("(rescue: the way past the thing that falls ended: " + (led.mKind == TaskStep::Kind::eDone ? std::string("done") : led.mWhy) + ")");
        // (split up at a fast drill, the one that came under it with him may not be this one, but whichever was nearest
        // the hello: that one is rescued now, and this one after. FeeCo's lobby, Secret 26: #23018 came, and from the
        // portal at 1637 he went back for #23007, the one that followed after him into the drill of 1762.)
        if (mGo->DrillSplitting() && world.mFeeco)
        {
            for (const Entity& e : world.mEntities)
            {
                if (e.mKind == EntityKind::eMudokon && e.mId != mMud && e.mLive && !e.mGone && e.mFollowing && e.mHalf == abe.mHalfScale && std::abs(e.mLiveY - abe.mY) <= 10 &&
                    std::abs(e.mLiveX - abe.mX) <= 150)
                {
                    bot.Log("(rescue: Mudokon#" + std::to_string(e.mId) + " came under the drill with him: that one instead)");
                    mMud = e.mId;
                    return Next(bot, lastFailed);
                }
            }
        }
    }
    return std::nullopt;
}

// Notes whether a lift is bringing them (fills bringing); once it is brought, they are talked round afresh.
std::optional<TaskStep> RescueTask::NoteWhetherALiftIsBringingThem(Rescuing& r)
{
    // (AE, saving them, the Barracks: not while he is off bringing a lift for it, left by it on purpose (GoToTask's
    // mLiftStage): talked round again then, the lead was thought out anew from up there and the lift never brought.
    // Block 2's #10008/#10009 left at 1337,960, him up at 1437,900: "the Mudokon keeps wandering off", e187.)
    r.mBringing = mGo && mGo->LiftStage() == 2;
    const bool& bringing = r.mBringing;
    // (and once it is brought, talked round afresh: the talks to keep them with him on the way up to there are not held
    // against it. e188: "the lift is at its stop: on with the ones he leads", then at once "the Mudokon keeps wandering
    // off" for the talks before.)
    if (bringing)
    {
        mLiftBringing = true;
    }
    else if (mLiftBringing)
    {
        mLiftBringing = false;
        mRecruits = 0;
    }
    return std::nullopt;
}

// Notes whether the Mudokon is brought along its own floor by his x (fills byXThere).
std::optional<TaskStep> RescueTask::NoteWhetherTheyAreBroughtAlongTheirOwnFloorByHisX(Rescuing& r)
{
    Bot& bot = r.mBot;
    const Entity*& mud = r.mMud;
    const Entity*& portal = r.mPortal;

    // (AO, saving them: brought along its floor by his x, it need not follow any more once it stands on its portal's floor on the portal's
    // screen: from there it runs to the portal by itself when that opens, at its work or not. Nor is it gone back for while it is off his screen.)
    r.mByXThere = mLeadByX && (!mud->mLive || (bot.Nav().CameraOf(mud->mLiveX, mud->mLiveY - 5) == bot.Nav().CameraOf(portal->CentreX(), portal->mY2 - 5) &&
                                                        Domain::AoRunsToPortalAlone(mud->mLiveX, mud->mLiveY, portal->CentreX(), Domain::AoPortalFloorY(bot.Nav(), portal->CentreX(), portal->mY2, portal->mHalf))));
    return std::nullopt;
}

// AO: one already on its portal's floor in the reach it runs to an open portal from is not talked to: the chant, from
// a cell of the floor.
std::optional<TaskStep> RescueTask::LeaveAMudokonThatRunsToTheOpenPortalByItself(Rescuing& r)
{
    Bot& bot = r.mBot;
    const Entity*& mud = r.mMud;
    const Entity*& portal = r.mPortal;
    const AbeState& abe = *r.mAbe;
    const bool& bringing = r.mBringing;
    const bool& byXThere = r.mByXThere;

    // (AO, saving them: one already on its portal's floor on the portal's screen, in the reach it runs to it from once it opens
    // (Mudokon::FindBirdPortal: at its work, waiting or listening), is not talked to: with another one listening to him, or nearer
    // to him, a hello goes to no one or to that one (sAlertedMudCount, IAmNearestToAbe). The chant, from a cell of the floor
    // clear of its doves, takes them all in. The Rupture Farms return's path 16, #6002 led down by #8005 at the Shrykull portal
    // of 2: "Chant to open the portal and watch as Mudokons 55-56 warp out"; the hello to #6002 went to #8005, given up.)
    // (only at a Shrykull portal, the group's: at another the one on its floor is led as before. The Rupture Farms' path 18, #10022
    // and #1007 chanted in from the floor of 1389 that way: done the moment they went, with no save made after, and each death
    // further on went back to before them and the give-up count began again, 31 deaths, st/runs p16x11.)
    if (!bot.IsAe() && bot.SavesMudokons() && portal->mShrykullCount > 0 && mud->mLive && !mud->mFollowing && !mud->mBlind && mPhase == RescuePhase::eLeadItToThePortal && !bringing && !byXThere && mud->mHalf == portal->mHalf &&
        bot.Nav().CameraOf(mud->mLiveX, mud->mLiveY - 5) == bot.Nav().CameraOf(portal->CentreX(), portal->mY2 - 5) && bot.Nav().CameraOf(abe.mX, abe.mY - 5) == bot.Nav().CameraOf(portal->CentreX(), portal->mY2 - 5) &&
        Domain::AoRunsToPortalAlone(mud->mLiveX, mud->mLiveY, portal->CentreX(), Domain::AoPortalFloorY(bot.Nav(), portal->CentreX(), portal->mY2, portal->mHalf)) && mAloneChants < 2)
    {
        mAloneChants++;
        const NavGraph* g = &bot.Nav();
        const s32 cam = g->CameraOf(portal->CentreX(), portal->mY2 - 5);
        const s32 left = portal->mX1;
        const s32 py = portal->mY2;
        const bool half = portal->mHalf;
        const s32 floorY = Domain::AoPortalFloorY(bot.Nav(), portal->CentreX(), portal->mY2, portal->mHalf);
        bot.Log("Mudokon#" + std::to_string(mMud) + " is on its portal's floor at " + std::to_string(mud->mLiveX) + "," + std::to_string(mud->mLiveY) + ", in its reach: no hello, the chant from clear of its doves");
        mPhase = RescuePhase::eChant;
        mWaits = 0;
        mRecruit.reset();
        mGo = std::make_unique<GoToTask>("to chant from, clear of the portal's doves", [g, cam, left, py, half, floorY](s32 n)
                                         {
                                             const NavNode& at = g->Nodes()[static_cast<std::size_t>(n)];
                                             return at.mHalf == half && g->CameraOf(at.mX, at.mY - 5) == cam && !at.mHazard && at.mTrapDoor < 0 && std::abs(at.mY - floorY) <= 10 &&
                                                    !Domain::AoDovesScared(at.mX, at.mY, left, py, half);
                                         });
        mGo->SetRefuse([g, cam, left, py, half](s32 n)
                       {
                           const NavNode& at = g->Nodes()[static_cast<std::size_t>(n)];
                           return at.mHalf == half && g->CameraOf(at.mX, at.mY - 5) == cam && Domain::AoDovesScared(at.mX, at.mY, left, py, half);
                       });
        return Next(bot, "");
    }
    return std::nullopt;
}

} // namespace BotAe
