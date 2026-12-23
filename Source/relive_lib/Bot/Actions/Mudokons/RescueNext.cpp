#include <cmath>
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"
#include "Kill.hpp"
#include "Recruit.hpp"
#include "Rescue.hpp"
#include "../Scrabs/ScrabWary.hpp"
#include "../Use/Use.hpp"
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

namespace Bot {

// (AE, saving them) A cell on the portal's screen level with it, out of reach of its doves (BirdPortal::IsScaredAway: 75
// by its scale from its left), not on a trap door or a lift: where a Mudokon waits for the chant and he chants from
static bool DovesSpot(const NavGraph& g, const World& w, s32 n, s32 cam, s32 left, s32 py, s32 scale, s32 minOff)
{
    const NavNode& at = g.Nodes()[n];
    const s32 off = std::abs(at.mX - left) * scale;
    if (g.CameraOf(at.mX, at.mY - 5) != cam || at.mHazard || at.mTrapDoor >= 0 || std::abs(at.mY - py) > 5 || off < minOff || off > 300)
    {
        return false;
    }
    for (const LiftAt& lift : w.mLifts)
    {
        if (at.mX >= lift.mX1 - 4 && at.mX <= lift.mX2 + 4 && std::abs(lift.mY - at.mY) <= 10)
        {
            return false;
        }
    }
    return true;
}

// (AO) A Mudokon on a floor he has no way onto by any way at all, shut or not: told from its screen (Domain's askFrom)
static bool AoNoWayOnto(const Bot& bot, const Entity& mud)
{
    // (where it was last seen, else its TLV: one off the screens that are loaded has no object, the Paramonian Temple's path 2,
    // Secret A's three a screen right of where he comes in)
    const NavGraph& g = bot.Nav();
    s32 mx = 0;
    s32 my = 0;
    Domain::MudAt(mud, mx, my);
    const s32 at = g.NodeAt(mx, my, mud.mHalf, 30);
    std::vector<s32> way;
    return !bot.IsAe() && at >= 0 && bot.AbeNode() >= 0 && !g.FindPath(bot.AbeNode(), at, [](const NavEdge& e) -> s32
                                                                        { return e.mCost; }, way);
}

TaskStep RescueTask::Next(Bot& bot, const std::string& lastFailed)
{
    // (AO, saving them: the rescue the pack was fed for is done: noted, they are at their meat for a while)
    if (mPackFed && !mPackNoted && mPackRescuedAt >= 0 && bot.GetWorld().mRescued > mPackRescuedAt)
    {
        mPackNoted = true;
        bot.NotePackFed();
    }
    // (AO: the meat for the Paramites of the level he chants from, once begun: played out first, PackMeatStep)
    if (mPackPhase > 0 && mPackBy >= 0)
    {
        const TaskStep fed = PackMeatStep(bot, mPackBy);
        if (fed.mKind == TaskStep::Kind::ePrim)
        {
            return fed;
        }
    }
    if (mSackPhase > 0 && mPackBy >= 0)
    {
        const TaskStep fed = PackSackStep(bot, mPackBy);
        if (fed.mKind == TaskStep::Kind::ePrim)
        {
            return fed;
        }
    }
    const World& world = bot.GetWorld();
    const Entity* mud = world.Find(mMud);
    const Entity* portal = world.Find(mPortal);
    const AbeState& abe = bot.Abe();
    if (!mud || !portal)
    {
        return TaskStep::Failed("no such entity");
    }
    if (mud->mGone)
    {
        return TaskStep::Done();
    }
    // (AO, saving them: off the portal's screen and back by a hoist up over the screens' edge: HangTripFoot)
    if (mHangStage > 0)
    {
        TaskStep hang;
        if (HangTripStep(bot, lastFailed, hang))
        {
            return hang;
        }
    }
    // AE, killing them: had as for a rescue, and once it follows him on his floor near him, slapped dead there (Domain has the
    // rescue give it dead: KillsLed). Not one whose rescue sets a switch: that one goes through the portal.
    if (bot.KillsLed() && mud->mSwitch > 1 && !mKillWhyLogged)
    {
        mKillWhyLogged = true;
        bot.Log("Mudokon#" + std::to_string(mMud) + ": its rescue sets switch " + std::to_string(mud->mSwitch) + ", led on to the portal, not killed");
    }
    if (bot.KillsLed() && mud->mSwitch <= 1)
    {
        if (!mKillLed && mud->mLive && mud->mFollowing && std::abs(mud->mLiveY - abe.mY) <= 30 && std::abs(mud->mLiveX - abe.mX) <= 150 && abe.Settled())
        {
            bot.Log("Mudokon#" + std::to_string(mMud) + " follows him at " + std::to_string(mud->mLiveX) + "," + std::to_string(mud->mLiveY) + ": killed here instead of led on");
            mKillLed = std::make_unique<KillTask>(mMud);
        }
        // (a blind one does not follow: slapped dead where it stands rather than chanted for; no way to it, chanted for)
        if (!mKillLed && RescueTask::KillBeforeChant(bot.KillsLed(), mud->mSwitch, mud->mBlind, mud->mLive, mKillBlindTried))
        {
            bot.Log("Mudokon#" + std::to_string(mMud) + " is blind: killed where it stands instead of chanted for");
            mKillBlind = true;
            mKillLed = std::make_unique<KillTask>(mMud);
        }
        if (!mKillLed && !mKillWhyLogged && mud->mLive && mud->mFollowing)
        {
            mKillWhyLogged = true;
            bot.Log("Mudokon#" + std::to_string(mMud) + " follows him, not killed yet: dx " + std::to_string(std::abs(mud->mLiveX - abe.mX)) + " dy " +
                    std::to_string(std::abs(mud->mLiveY - abe.mY)) + (abe.Settled() ? " settled" : " not settled") + " blind " + std::to_string(mud->mBlind));
        }
        if (mKillLed)
        {
            const TaskStep kill = mKillLed->Next(bot, lastFailed);
            if (kill.mKind == TaskStep::Kind::eFailed && mKillBlind)
            {
                bot.Log("no way to kill blind Mudokon#" + std::to_string(mMud) + " (" + kill.mWhy + "): chanted for");
                mKillLed.reset();
                mKillBlind = false;
                mKillBlindTried = true;
            }
            else if (kill.mKind == TaskStep::Kind::eFailed)
            {
                return TaskStep::Failed("killing it once it followed: " + kill.mWhy, kill);
            }
            else
            return kill.mKind == TaskStep::Kind::eDone ? TaskStep::Done() : kill;
        }
    }
    if (bot.IsAe() && bot.SavesMudokons())
    {
        TaskStep ride;
        if (DrillRide(bot, ride))
        {
            return ride;
        }
    }
    // On a floor he can't get to, on the portal's screen: chanted for from the cell given, and it makes for the portal
    // by itself (one at a wheel too: Brain_3_TurnWheel). The Mines' path 7.
    if (mChantFrom >= 0)
    {
        TaskStep go;
        if (!RunGo(mGo, bot, lastFailed, go))
        {
            return go;
        }
        // (AO, saving them: back on its screen from bringing its doves back, chanted for from there when the way on to the cell
        // it is chanted for from goes within their reach again. RuptureFarms' path 15, Secret A: back at 1439,1174, down to 1489,1278
        // by the fall onto the trap door of 1514, 65 off the portal of 1579; the doves flew off each time and 20 chants opened nothing.)
        if (mChantBack && !bot.IsAe() && abe.Settled() && abe.mOnGround && bot.AbeNode() >= 0 &&
            bot.Nav().CameraOf(abe.mX, abe.mY - 5) == bot.Nav().CameraOf(portal->CentreX(), portal->mY2 - 5))
        {
            mChantBack = false;
            if (bot.AbeNode() != mChantFrom && ChantFromWhereBack(bot.Nav(), bot.EdgeCostFn(), bot.AbeNode(), mChantFrom, portal->mX1, portal->mY2, portal->mHalf))
            {
                bot.Log("the way back to where Mudokon#" + std::to_string(mMud) + " is chanted for from goes within reach of its portal's doves: chanted for from here, " + std::to_string(abe.mX) + "," + std::to_string(abe.mY));
                mChantFrom = bot.AbeNode();
            }
        }
        if (bot.AbeNode() != mChantFrom && abe.Settled())
        {
            if (++mChantGoes > 4)
            {
                return TaskStep::Failed("can't get to where the Mudokon is chanted for from");
            }
            mGo = GoToNode(mChantFrom);
            return Next(bot, "");
        }
        if (abe.mMove == Move::eCrouch)
        {
            return TaskStep::Do(Prim::Press(Btn::eUp));
        }
        if (!abe.Settled())
        {
            // (AE, saving them: a Slig left taken over by a Slig lock given up on keeps him in his trance: burst, as the Slig
            // lock does once done. The Slig Barracks: Slig#2007 left at 287,99 by "no way to the lock", and Abe waited at
            // 337,99 to chant for Mudokon#1003 for 20,000 frames each go, the full run's end, s22/mk40.)
            if (bot.IsAe() && bot.SavesMudokons() && ++mTranceWaits > 60)
            {
                for (const SligAt& slig : world.mSligs)
                {
                    if (slig.mPossessed)
                    {
                        if (mTranceWaits == 61)
                        {
                            bot.Log("a Slig of his at " + std::to_string(slig.mX) + "," + std::to_string(slig.mY) + " keeps him from chanting: burst");
                        }
                        return TaskStep::Do(Prim::Wait(20, Btn::eChant));
                    }
                }
            }
            return TaskStep::Do(Prim::Wait(1));
        }
        // (AO, saving them: its doves gone, off its screen and back first. RuptureFarms' path 15, Secret Area C: the grenade
        // that burst the claw over the ledge of 1174 scared them off, and 80 chants from 6684 opened nothing.)
        if (!bot.IsAe() && bot.SavesMudokons() && mChantOffs < 2 && ChantPortalGone(world, bot.Nav(), *portal, abe))
        {
            mChantOffs++;
            mChants = 0;
            mChantBack = true;
            bot.Log("the bird portal for Mudokon#" + std::to_string(mMud) + " has lost its doves: off its screen and back to bring them back");
            const NavGraph* g = &bot.Nav();
            const s32 cam = g->CameraOf(portal->CentreX(), portal->mY2 - 5);
            if (!StartHangTrip(bot, cam, false))
            {
                mGo = std::make_unique<GoToTask>("off the portal's screen", [g, cam](s32 n)
                                                 { return g->CameraOf(g->Nodes()[n].mX, g->Nodes()[n].mY - 5) != cam; });
            }
            return Next(bot, "");
        }
        if (++mChants > 20)
        {
            return TaskStep::Failed("chanting didn't send the Mudokon through");
        }
        if (mChants == 1)
        {
            bot.Log("chanting for Mudokon#" + std::to_string(mMud) + " at " + std::to_string(mud->mLiveX) + "," + std::to_string(mud->mLiveY) + " from " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + ": it is on a floor he can't get to");
        }
        return TaskStep::Do(Prim::Wait(40, Btn::eChant));
    }
    // Led only out from under a drill: done once it stands clear of it, between two stretches
    if (mOffDrill)
    {
        const Entity* drill = world.Find(mOffDrill);
        const s32 mx = mud->mLive ? mud->mLiveX : mud->CentreX();
        const s32 my = mud->mLive ? mud->mLiveY : mud->mY2;
        if (!drill || (mBlindPhase == 0 && !mRecruit && OffDone(*drill, *mud, mx, my, bot.IsAe() && bot.SavesMudokons())))
        {
            return TaskStep::Done();
        }
    }
    // A drill at work between a blind Mudokon and its portal, on the floor it runs along once that opens: stopped
    // first (the Mines' path 4: one between the drills at 1575, 1650 and 1725, its portal at 1812, their levers
    // on the ledge over them)
    if (mSawFlip && mSawFlipWait)
    {
        // ("Wait" to the one following him, which would walk on after him under the saw to its lever and be ground)
        mSawFlipWait = false;
        if (mud->mFollowing && abe.Settled())
        {
            return TaskStep::Do(Prim::Press(bot.SpeakWait(), 6));
        }
    }
    if (mSawFlip)
    {
        const TaskStep step = mSawFlip->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim)
        {
            return step;
        }
        mSawFlip.reset();
        bot.Log("(the saw's lever: " + (step.mKind == TaskStep::Kind::eFailed ? step.mWhy : std::string("pulled")) + ")");
        mGo.reset();
        mPhase = 0;
        mWaits = 0;
        mRecruits = 0;
    }
    // (AO, saving them: a saw over its way that never rests as its switch is, behind another of that switch that rests now and
    // would not once it is turned: the Mudokon led past the near one first, onto the cells between the two, and told to wait
    // there; then the switch turned (SawFlipLever) and on as ever. RuptureFarms' path 15, Secret A: #15005 of 1614 to the floor's
    // end at 1439, saw 15012 of 1537 slow and 15011 of 1461 with no rest as sw14 is off: "Lead the remaining Mudokon through the
    // grinder when it is on SLOW then have him wait, pull the lever and run through just like last time.")
    if (!bot.IsAe() && bot.SavesMudokons() && !mud->mBlind && mud->mLive && mPocketStage >= 0 && mPocketStage < 11 && (mSawFlips < 2 || mPocketStage >= 6))
    {
        TaskStep pocket;
        if (PocketStep(bot, *mud, *portal, lastFailed, pocket))
        {
            return pocket;
        }
    }
    if (mDrillStop)
    {
        const TaskStep step = mDrillStop->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim)
        {
            return step;
        }
        mDrillStop.reset();
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            return TaskStep::Failed("couldn't stop the drill between the Mudokon and its portal: " + step.mWhy, step);
        }
    }
    if (mud->mBlind && !mOffDrill && mPhase < 4 && bot.AbeNode() >= 0 && abe.Settled())
    {
        const s32 mx = mud->mLive ? mud->mLiveX : mud->CentreX();
        const s32 my = mud->mLive ? mud->mLiveY : mud->mY2;
        const s32 px = portal->CentreX();
        // (AE, saving them: from where its way comes onto the portal's floor, BlindWay. The Mines' path 4: the three of
        // 1587..2012,1140 come down by the lift of 1387 to the portal of 1812; the drill of 1900..2126 on that floor,
        // always on, is right of the portal and not on their way, and every rescue of theirs was given up for it.)
        s32 fromX = mx;
        if (bot.IsAe() && bot.SavesMudokons() && std::abs(portal->mY2 - my) > 20)
        {
            const NavGraph& nav = bot.Nav();
            const s32 mudNode = Domain::UseNode(nav, *mud, nullptr);
            const s32 at = nav.NodeAt(px, portal->mY2, portal->mHalf, 30);
            std::vector<s32> way;
            if (at >= 0 && Domain::BlindWay(nav, world, mudNode, *portal, false, way, true))
            {
                for (const s32 idx : way)
                {
                    const NavNode& n = nav.Nodes()[nav.Edges()[idx].mTo];
                    if (n.mLine == nav.Nodes()[at].mLine)
                    {
                        fromX = n.mX;
                        break;
                    }
                }
            }
        }
        for (const Entity& drill : world.mEntities)
        {
            // (with Mudokons to save, those on the portal's floor wherever it starts from: led down onto that floor
            // first, it walked on into them while he went for their levers. The Mines' path 4, from the ledge at
            // 737,1400: "pull all three levers to deactivate the drills" comes before leading them.)
            const s32 fy = bot.SavesMudokons() ? portal->mY2 : my;
            if (drill.mKind != EntityKind::eDrill || drill.mHalf != mud->mHalf || !world.SweepRuns(drill) || (!bot.SavesMudokons() && std::abs(portal->mY2 - my) > 20) || drill.mX2 < std::min(fromX, px) || drill.mX1 > std::max(fromX, px) || drill.mY2 < fy - (mud->mHalf ? 30 : 60) || drill.mY1 > fy)
            {
                continue;
            }
            // (its lever, by whatever way there is to it: past drills too, which the walk there times)
            const Entity* lever = nullptr;
            const s32 want = drill.mInputs[1] ? 1 : 0;
            for (const Entity& e : world.mEntities)
            {
                std::vector<s32> path;
                const s32 node = (e.mKind == EntityKind::eLever || e.mKind == EntityKind::ePullRing) && e.mSwitch == drill.mSwitch && (e.mOp == 2 || e.mOp == (want ? 0 : 1)) && drill.mInputs[0] == 1 && drill.mInputs[2] == 0 ? Domain::UseNode(bot.Nav(), e, nullptr) : -1;
                if (node >= 0 && bot.Nav().FindPath(bot.AbeNode(), node, bot.EdgeCostFn(), path))
                {
                    lever = &e;
                    break;
                }
            }
            if (lever)
            {
                bot.Log("Drill#" + std::to_string(drill.mId) + " is between the blind Mudokon and its portal: stopping it with " + std::string(EntityKindName(lever->mKind)) + "#" + std::to_string(lever->mId) + " first");
                mGo.reset();
                mDrillStop = std::make_unique<UseTask>(lever->mId, want);
                return Next(bot, "");
            }
            if (bot.SavesMudokons())
            {
                return TaskStep::Failed("a drill at work between the Mudokon and its portal: Drill#" + std::to_string(drill.mId) + " from " + std::to_string(fromX));
            }
        }
    }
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

    if (mud->mBlind && mPhase < 4 && !mBlindThere)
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
    // (AO: one that was following and is off his screen now, left behind as he went on to the next: it comes after
    // him, walking on through the gap between the screens (BetweenCameras_418500 keeps it at it). Waited for. The Rupture
    // Farms return's first Mudokon.)
    if (!bot.IsAe() && mud->mFollowing)
    {
        mWasFollowing = true;
        mOffWaits = 0;
    }
    // (not when it is brought along its own floor by his x, him on another: it is behind him off his screen on purpose, below)
    if (!bot.IsAe() && !mud->mLive && mWasFollowing && mPhase < 4 && mOffWaits < 600 && !mLeadByX)
    {
        mOffWaits += 10;
        if (mOffWaits == 10)
        {
            bot.Log("Mudokon#" + std::to_string(mMud) + " is behind him off this screen: waiting for it to come on");
        }
        return TaskStep::Do(Prim::Wait(10));
    }
    // (AE, saving them: not while he is on his way past a thing that falls over and over on his own, the ones following told
    // to wait for him: from there, past it, they are told again, GoToTask)
    // (nor while they are split up at a fast drill, to come under it one at a time: whichever comes first is led on. FeeCo's
    // lobby, Secret 26: told again from here, all three that still listened came, and were split up again, for ever)
    if (!mud->mFollowing && mPhase < 4 && !mud->mBlind && mGo && (mGo->FallerLeading() || mGo->DrillSplitting()) && bot.IsAe() && bot.SavesMudokons())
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
    // (AE, saving them, the Barracks: not while he is off bringing a lift for it, left by it on purpose (GoToTask's
    // mLiftStage): talked round again then, the lead was thought out anew from up there and the lift never brought.
    // Block 2's #10008/#10009 left at 1337,960, him up at 1437,900: "the Mudokon keeps wandering off", e187.)
    const bool bringing = mGo && mGo->LiftStage() == 2;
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
    // (AO, saving them: brought along its floor by his x, it need not follow any more once it stands on its portal's floor on the portal's
    // screen: from there it runs to the portal by itself when that opens, at its work or not. Nor is it gone back for while it is off his screen.)
    const bool byXThere = mLeadByX && (!mud->mLive || (bot.Nav().CameraOf(mud->mLiveX, mud->mLiveY - 5) == bot.Nav().CameraOf(portal->CentreX(), portal->mY2 - 5) &&
                                                        Domain::AoRunsToPortalAlone(mud->mLiveX, mud->mLiveY, portal->CentreX(), Domain::AoPortalFloorY(bot.Nav(), portal->CentreX(), portal->mY2, portal->mHalf))));
    // (AO, saving them: one already on its portal's floor on the portal's screen, in the reach it runs to it from once it opens
    // (Mudokon::FindBirdPortal: at its work, waiting or listening), is not talked to: with another one listening to him, or nearer
    // to him, a hello goes to no one or to that one (sAlertedMudCount, IAmNearestToAbe). The chant, from a cell of the floor
    // clear of its doves, takes them all in. The Rupture Farms return's path 16, #6002 led down by #8005 at the Shrykull portal
    // of 2: "Chant to open the portal and watch as Mudokons 55-56 warp out"; the hello to #6002 went to #8005, given up.)
    // (only at a Shrykull portal, the group's: at another the one on its floor is led as before. The Rupture Farms' path 18, #10022
    // and #1007 chanted in from the floor of 1389 that way: done the moment they went, with no save made after, and each death
    // further on went back to before them and the give-up count began again, 31 deaths, st/runs p16x11.)
    if (!bot.IsAe() && bot.SavesMudokons() && portal->mShrykullCount > 0 && mud->mLive && !mud->mFollowing && !mud->mBlind && mPhase == 0 && !bringing && !byXThere && mud->mHalf == portal->mHalf &&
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
        mPhase = 4;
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
    if (!mud->mFollowing && mPhase < 4 && !mud->mBlind && !bringing && !byXThere && !mWary)
    {
        // Not with Abe (yet, or any more): talk it round
        // (AE, saving them, the Barracks: one on a ledge he has no way onto, off his screen: onto its screen first, where it
        // is told from (below). Block 1's lone #4018 on the ledge of 1237..1262,340, the portal two screens left.)
        // (AO, saving them: the same, for one on a floor he has no way onto at all, brought along it by his x (Domain's askFrom):
        // onto its screen, from where it was last seen or its TLV (AoNoWayOnto). The Paramonian Temple's path 2, Secret A.)
        s32 underX = 0;
        s32 underY = 0;
        Domain::MudAt(*mud, underX, underY);
        // (AO: and one on a floor he has only a far way onto, told from a cell of its screen off its floor (AoFarTellCells), as
        // Domain's askFrom has it. The Stock Yards' path 2: #9006 sent off the ledge of 315 ahead of #10007, at 4636,675, told
        // from the 796 floor under it.)
        std::set<s32> farTell;
        if (!mRecruit && !mUnderGo && !bot.IsAe() && bot.SavesMudokons() && !mud->mBlind && bot.AbeNode() >= 0 && mUnderGoes <= 3 && !AoNoWayOnto(bot, *mud))
        {
            const s32 mudAt = bot.Nav().NodeAt(underX, underY, mud->mHalf, 30);
            if (mudAt >= 0 && Domain::AoFarOnto(bot.Nav(), bot.AbeNode(), mudAt))
            {
                farTell = AoFarTellCells(bot.Nav(), mudAt, mud->mHalf, portal->CentreX(), &world);
                std::vector<s32> toTell;
                bool reach = false;
                for (const s32 c : farTell)
                {
                    reach = reach || c == bot.AbeNode() || bot.Nav().FindPath(bot.AbeNode(), c, bot.EdgeCostFn(), toTell);
                }
                farTell = reach ? farTell : std::set<s32>();
                NoteFarTell(farTell);
            }
        }
        if (!mRecruit && bot.SavesMudokons() && (bot.IsAe() ? world.mBarracks || world.mBrewery : AoNoWayOnto(bot, *mud) || !farTell.empty() || mUnderFar) && (mud->mLive || !bot.IsAe()) && bot.AbeNode() >= 0 && mUnderGoes <= 3)
        {
            const NavGraph* g = &bot.Nav();
            const s32 mudNode = Domain::UseNode(*g, *mud, nullptr);
            const s32 mudCam = g->CameraOf(underX, underY - 5);
            std::vector<s32> way;
            if (!farTell.empty() && !mUnderGo && farTell.count(bot.AbeNode()) == 0)
            {
                mUnderGoes++;
                mUnderFar = true;
                bot.Log("Mudokon#" + std::to_string(mMud) + " is on a floor he has only a far way onto: to a cell of its screen under it to tell it from there");
                mUnderGo = std::make_unique<GoToTask>("onto the screen of the Mudokon's floor, off it", [farTell](s32 n)
                                                      { return farTell.count(n) != 0; });
            }
            if (mUnderGo || (mudNode >= 0 && g->CameraOf(abe.mX, abe.mY - 5) != mudCam && !g->FindPath(bot.AbeNode(), mudNode, bot.EdgeCostFn(), way)))
            {
                // (AO: the way there leads over a Scrab's floor: a timed stint to a cell of the Mudokon's screen out of any Scrab's reach, a ledge
                // above its floor, and told from there. The way back of the Scrabanian Temple's path 8, to the right ledge.)
                if (!mUnderGo && !mWary && !bot.IsAe())
                {
                    const NavGraph& ng = bot.Nav();
                    const s32 safe = SafeLedge(bot, mud->mHalf, mudCam, underX, mud->mLiveY);
                    if (safe >= 0)
                    {
                        bot.Log("Mudokon#" + std::to_string(mMud) + " is on another screen, over a Scrab's floor: onto a ledge of its screen at " + std::to_string(ng.Nodes()[static_cast<std::size_t>(safe)].mX) + "," +
                                std::to_string(ng.Nodes()[static_cast<std::size_t>(safe)].mY) + " to tell it from there");
                        mUnderGoes++;
                        mWary = std::make_unique<ScrabWaryTask>("to tell from, over a Scrab's floor", safe, 0, 0);
                    }
                }
                if (mWary)
                {
                    const TaskStep wstep = mWary->Next(bot, lastFailed);
                    if (wstep.mKind == TaskStep::Kind::ePrim)
                    {
                        return wstep;
                    }
                    mWary.reset();
                    if (wstep.mKind == TaskStep::Kind::eFailed)
                    {
                        return wstep;
                    }
                    return Next(bot, "");
                }
                if (!mUnderGo)
                {
                    mUnderGoes++;
                    const bool half = mud->mHalf;
                    const s32 mudX = underX;
                    bot.Log("Mudokon#" + std::to_string(mMud) + " is on a ledge with no way up onto it, on another screen: onto its screen to tell it from there");
                    // (AO: not under a low ceiling, where he can't speak: Domain's askFrom)
                    const bool ao = !bot.IsAe();
                    // (AO, saving them: with no meat in hand and a pack up and about on the Mudokon's floor, from the cell under the meat sack that hangs
                    // over them, where it is told and the sack knocked down after: PackSackStep)
                    s32 knockUnder = -1;
                    if (ao && world.mRocks <= 0)
                    {
                        Domain::KnockSack(*g, world, &knockUnder, bot.AbeNode(), nullptr, true);
                        bot.Log("(a meat sack over the pack for him to knock down: " + (knockUnder >= 0 ? "from " + std::to_string(g->Nodes()[static_cast<std::size_t>(knockUnder)].mX) : std::string("none")) + ")");
                    }
                    mUnderGo = std::make_unique<GoToTask>("onto the screen of the Mudokon's ledge", [g, mudCam, half, mudX, ao, knockUnder](s32 n)
                                                          {
                                                              const NavNode& node = g->Nodes()[n];
                                                              if (knockUnder >= 0)
                                                              {
                                                                  return n == knockUnder;
                                                              }
                                                              return node.mHalf == half && g->CameraOf(node.mX, node.mY - 5) == mudCam && std::abs(node.mX - mudX) <= 150 && !(ao && (node.mLow || node.mHazard));
                                                          });
                }
                // (AO, saving them: not out onto the pack's floor while it is at a meal, the one he fed or the arrival's: the sack's cell is by where they
                // eat. He waits for them to be done, by what he sees of them (brain 5), and goes then. The Paramonian Temple's path 2, on from the
                // rescue of #15000 with them at the meat of the sack: walked out to the cell under it, dead at 8543.)
                {
                    bool meal = false;
                    s32 under = -1;
                    if (Domain::KnockSack(*g, world, &under, bot.AbeNode(), &meal, true) && SackMealWaits(bot.IsAe(), world.mRocks, mSackPhase, mSackWaited, meal))
                    {
                        mSackWaited++;
                        return TaskStep::Do(Prim::Wait(1));
                    }
                }
                TaskStep underStep;
                if (!RunGo(mUnderGo, bot, lastFailed, underStep))
                {
                    return underStep;
                }
                mUnderGo.reset();
                if (underStep.mKind == TaskStep::Kind::eFailed)
                {
                    return underStep;
                }
            }
        }
        if (!mRecruit)
        {
            if (++mRecruits > 3)
            {
                return TaskStep::Failed("the Mudokon keeps wandering off");
            }
            mRecruit = std::make_unique<RecruitTask>(mMud);
            mGo.reset();
            // (the Brewery: and the way up beside it too, if it was half gone. Taken up again once it followed, from wherever he
            // was by then: Zulag 9's path 17, up the well at 412,1920 for #2011, which came down by itself and was told again;
            // at 487,1920 the well "led to 487,1920, not 512,1660" was learnt, the well up was lost and #1005 was "can't be
            // had", stuck at 462,2020, s22/brew/z9h85)
            if (bot.IsAe() && bot.SavesMudokons() && world.mBrewery)
            {
                mPushGo.reset();
            }
            // (AE, saving them, the Barracks: on a ledge he has no way onto, on his screen: told from where he is, and it comes
            // down to him as it follows. Domain's askFrom, Block 1's #4018.)
            // (and the Brewery: Zulag 9's second executive office, Domain's askFrom)
            // (AO: one on a floor he has no way onto at all, as above)
            if (bot.SavesMudokons() && (bot.IsAe() ? world.mBarracks || world.mBrewery : AoNoWayOnto(bot, *mud) || mUnderFar) && mud->mLive && bot.AbeNode() >= 0)
            {
                const NavGraph& g = bot.Nav();
                const s32 mudNode = Domain::UseNode(g, *mud, nullptr);
                std::vector<s32> way;
                const bool far = mUnderFar && Domain::AoFarOnto(g, bot.AbeNode(), g.NodeAt(mud->mLiveX, mud->mLiveY, mud->mHalf, 30));
                if (mudNode >= 0 && g.CameraOf(abe.mX, abe.mY - 5) == g.CameraOf(mud->mLiveX, mud->mLiveY - 5) && (far || !g.FindPath(bot.AbeNode(), mudNode, bot.EdgeCostFn(), way)))
                {
                    bot.Log("Mudokon#" + std::to_string(mMud) + " is on a ledge with no way up onto it: told from " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + " under it");
                    mRecruit->SetRemote(true);
                }
            }
            // (AE, saving them: with a thing that falls over and over by it, from the side its way to the portal goes: a follow
            // me from the other side brings it under that to him, and it can't come on past him there. Bonewerkz' path 3,
            // #12015 at 1649,149 between the crates of 1618 and 1671: told from 1597, a hop from the way on, it came to him
            // under the crates and was crushed as he waited for a way it could follow; its way is right, to the lift.)
            if (bot.IsAe() && bot.SavesMudokons() && mud->mLive && GoToTask::FallerBetween(world, mud->mLiveX - 120, mud->mLiveX + 120, mud->mLiveY, mud->mHalf))
            {
                const NavGraph& g = bot.Nav();
                const s32 from = Domain::UseNode(g, *mud, nullptr);
                const s32 px = portal->CentreX();
                const s32 py = portal->mY2;
                const NavGraph::EdgeCost all = bot.EdgeCostFn();
                std::vector<s32> way;
                if (from >= 0 && g.FindPath(from, [&g, px, py](s32 n)
                                            { return std::abs(g.Nodes()[n].mX - px) <= 60 && std::abs(g.Nodes()[n].mY - py) <= 15; },
                                            [&all](const NavEdge& e) -> s32
                                            { return e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eLift ? all(e) : -1; }, way) && !way.empty())
                {
                    const s32 dir = g.Nodes()[g.Edges()[way[0]].mTo].mX < g.Nodes()[from].mX ? -1 : 1;
                    bot.Log("a thing that falls by Mudokon#" + std::to_string(mMud) + ": told from its " + (dir < 0 ? "left" : "right") + ", the way its way to the portal goes");
                    mRecruit->SetSide(dir);
                }
                // (no way for it seen from here, with levers still to pull: the side the portal is on)
                else if (from >= 0)
                {
                    const s32 dir = px < mud->mLiveX ? -1 : 1;
                    bot.Log("a thing that falls by Mudokon#" + std::to_string(mMud) + ": told from its " + (dir < 0 ? "left" : "right") + ", the side its portal is on");
                    mRecruit->SetSide(dir);
                }
            }
            // (and led to the portal again from the start once it follows: not taken to be there, chanted for from
            // where he was. The Rupture Farms return's first Mudokon, lost on the way and chanted for a screen short.)
            mPhase = 0;
            // A drill on its way to it, on his screen: no time to go over to it. Told from where he is (it hears him
            // anywhere on its screen), all of them there at once. The final Zulag: "Quickly have 'All o' ya' 'Follow
            // me' to the lift on the right", the drill of 91 coming along the floor of wheels 21 and 22 behind them.
            const NavGraph& nav = bot.Nav();
            const s32 cam = nav.CameraOf(mud->mLiveX, mud->mLiveY - 5);
            if (mud->mLive && mud->mMood == MudMood::eNormal && nav.CameraOf(abe.mX, abe.mY - 5) == cam && DrilledSoon(world, mud->mLiveX, mud->mLiveY, mud->mHalf, 240))
            {
                bool others = false;
                for (const Entity& e : world.mEntities)
                {
                    others = others || (e.mKind == EntityKind::eMudokon && e.mId != mMud && e.mLive && !e.mFollowing && nav.CameraOf(e.mLiveX, e.mLiveY - 5) == cam);
                }
                bot.Log("a drill is on its way to Mudokon#" + std::to_string(mMud) + ": told from here" + (others ? ", all of them" : ""));
                mRecruit->SetRemote(true);
                mRecruit->SetAll(others);
            }
            // (AE, saving them: another Mudokon by it on its floor, not with him, that a drill comes down on later: all o' ya,
            // and the two of them follow. The Mudanchee vault's path 2, camera 6: #6001, by #6000 in the cell, was left
            // there under its drill with only #6000 said hello to, x/w7c/c3.)
            else if (bot.IsAe() && bot.SavesMudokons() && mud->mLive && mud->mMood == MudMood::eNormal)
            {
                const Entity* by = nullptr;
                for (const Entity& e : world.mEntities)
                {
                    if (!by && e.mKind == EntityKind::eMudokon && e.mId != mMud && e.mLive && !e.mGone && !e.mFollowing && !e.mBlind && e.mMood == MudMood::eNormal && e.mHalf == mud->mHalf &&
                        std::abs(e.mLiveY - mud->mLiveY) <= 10 && std::abs(e.mLiveX - mud->mLiveX) <= 3 * NavGraph::GridStep(mud->mHalf) && nav.CameraOf(e.mLiveX, e.mLiveY - 5) == cam &&
                        DrilledSoon(world, e.mLiveX, e.mLiveY, e.mHalf, 2000))
                    {
                        by = &e;
                    }
                }
                if (by)
                {
                    bot.Log("Mudokon#" + std::to_string(by->mId) + " by Mudokon#" + std::to_string(mMud) + " has a drill coming down on it: all o' ya");
                    mRecruit->SetAll(true);
                }
            }
        }
        const TaskStep step = mRecruit->Next(bot, lastFailed);
        if (step.mKind != TaskStep::Kind::eDone)
        {
            return step;
        }
    }
    mRecruit.reset();

    // AO, saving them: its way down off the end of its floor lands on another screen. One that follows him stops at its floor's
    // end, and steps off only when told "Follow me" there, facing him, and it hears that only while it is on his screen (AO
    // Mudokon's Brain_10, sub-states 3 and 2, LastGameSpeak): once he is down on the screen below it never comes, and stood 150
    // frames it is back at its work. So from a cell of its screen past the end, the way it steps off, he says it, and leads on
    // once it is down. RuptureFarms' path 16, #9008 at the end of the floor of 795 over 1174 a screen down: "Have your friend
    // follow you down", led from below eight times, "the Mudokon keeps wandering off", aosa/a36.
    if (!bot.IsAe() && bot.SavesMudokons() && mud->mLive && !mud->mBlind && mPhase < 4 && !mLeadByX && mDropGoes <= 3 && mDropCalls < 8)
    {
        const NavGraph& g = bot.Nav();
        if (mDropAfter)
        {
            TaskStep go;
            if (!RunGo(mDropGo, bot, lastFailed, go))
            {
                return go;
            }
            mDropAfter = false;
            mDropGo.reset();
            if (go.mKind == TaskStep::Kind::eFailed)
            {
                bot.Log("(down after Mudokon#" + std::to_string(mMud) + ": " + go.mWhy + ")");
                // (a way down of his given up as it was gone into, the fall banned: down another way of his own, up to 3 times (each
                // bans one). The
                // lead's way after is the follower's, and has none for him from up there: the Rupture Farms' path 16, the fall
                // of 3637,795 by the meat saw, and #9008 left at the bottom.)
                if (mDropAgain < 3 && mDropLand >= 0 && bot.AbeNode() != mDropLand)
                {
                    mDropAgain++;
                    mDropGo = GoToNode(mDropLand);
                    mDropAfter = true;
                    bot.Log("down after Mudokon#" + std::to_string(mMud) + " another way");
                    return Next(bot, "");
                }
            }
        }
        // (another left on the floor it stepped off, with no near way back up for him from below: that one sent off the same end
        // first, and both are had from below on one visit. In AO only one Mudokon listens to him at a time, so each is fetched in
        // turn; the first one, stood where it landed, gives up listening and is had again from below. The Stock Yards' path 2:
        // #9006 and #10007 on the ledge of 315, its one way back up past the Slig woken on the 800 floor each time: two trips,
        // deaths and a rescue lost at d251.)
        const Entity* portalAt = world.Find(mPortal);
        const Entity* left = mDropEdge >= 0 && mud->mLiveY >= g.Nodes()[g.Edges()[mDropEdge].mFrom].mY + 40 && mLeftSwaps < 2 && portalAt ?
                                 AoLeftOnFloor(world, g, *mud, g.Edges()[mDropEdge].mFrom, Domain::UseNode(g, *portalAt, nullptr), bot.EdgeCostFn()) : nullptr;
        if (left)
        {
            mLeftSwaps++;
            bot.Log("Mudokon#" + std::to_string(mMud) + " went off the end of its floor at " + std::to_string(g.Nodes()[g.Edges()[mDropEdge].mFrom].mX) + " with Mudokon#" +
                    std::to_string(left->mId) + " still up here at " + std::to_string(left->mLiveX) + "," + std::to_string(left->mLiveY) + ", and no near way back up: that one too before going down");
            SwapMud(left->mId);
            mDropEdge = -1;
            mDropGoes = 0;
            mDropCalls = 0;
            mPhase = 0;
            mGo.reset();
            mRecruit.reset();
            mWaits = 0;
            mRecruits = 0;
            return TaskStep::Do(Prim::Wait(1));
        }
        if (mDropEdge >= 0 && mud->mLiveY >= g.Nodes()[g.Edges()[mDropEdge].mFrom].mY + 40)
        {
            bot.Log("Mudokon#" + std::to_string(mMud) + " went off the end of its floor at " + std::to_string(g.Nodes()[g.Edges()[mDropEdge].mFrom].mX) + ", down to " + std::to_string(mud->mLiveX) + "," +
                    std::to_string(mud->mLiveY) + ": down after it to lead it on");
            // (down after it at once, his own way: it follows him there as he comes, and stood 150 frames it is back at its
            // work. Led on from up there, the lead's way (walks, falls, lifts) had none for him, he waited 200 frames, came down
            // the hoist after it was back at its work beside the saw, and it was never had: RuptureFarms' path 16, #9008.)
            const s32 land = g.Edges()[mDropEdge].mTo;
            mDropEdge = -1;
            mDropLand = land;
            mDropAgain = 0;
            mDropGo = GoToNode(land);
            mDropAfter = true;
            mGo.reset();
            mPhase = 0;
            mWaits = 0;
            mRecruits = 0;
            mDropGoes = 0;
            mDropCalls = 0;
        }
        else
        {
            s32 edge = mDropEdge;
            if (edge < 0 && mud->mFollowing)
            {
                const s32 mudNode = g.NodeAt(mud->mLiveX, mud->mLiveY, mud->mHalf, 20);
                edge = Domain::AoScreenDropEdge(g, mudNode, Domain::UseNode(g, *portal, nullptr), &world);
            }
            if (edge >= 0 && mDropEdge != edge)
            {
                const s32 from = bot.AbeNode();
                const NavGraph::EdgeCost all = bot.EdgeCostFn();
                // (a cell he gets to near by, on that screen or the next: not one reached the long way round, through a portal and back
                // over the level. The Stock Yards' path 2: called off the ledge of 5360..5510,315 from 5660,317, by way of the floor
                // below and the portal of 4636, and the Mudokon was left behind; the end of its ledge was the cell, hung from and climbed
                // back up to)
                const s32 call = from < 0 ? -1 : Domain::AoScreenDropCallCell(g, g.Edges()[edge], [&g, from, &all](s32 n)
                                                                               {
                                                                                   std::vector<s32> way;
                                                                                   return n == from || (g.FindPath(from, n, all, way) && Domain::NearWay(g, way));
                                                                               });
                const NavNode& end = g.Nodes()[g.Edges()[edge].mFrom];
                if (call < 0)
                {
                    bot.Log("(Mudokon#" + std::to_string(mMud) + "'s way goes off the end of its floor at " + std::to_string(end.mX) + "," + std::to_string(end.mY) + " onto another screen: no cell of his on its screen past that end to call it off from)");
                    mDropGoes = 99;
                }
                else if (const SweepAt* gapless = mud->mFollowing && mSawFlips < 2 ? GaplessSaw(bot.GetWorld().mSweeps, mud->mLiveX, end.mX, mud->mLiveY, mud->mHalf) : nullptr;
                         gapless && SawFlipLever(bot, *gapless))
                {
                    // (a saw over its way to the end that never rests, as its switch is: turned the way that rests by its lever
                    // first, wherever that is, and then on as before. RuptureFarms' path 15, Secret Area B: saw 11002 over the
                    // floor of 794 runs on with no rest at sw39 as it starts, 45 frames each stroke the other way; "pull the
                    // lever to slow the meat grinder above and speed up the one you just went past", Lever#12006 on the floor
                    // of 1275 below.)
                    return Next(bot, "");
                }
                else if (mud->mFollowing && mDropSweepWaits < 600 &&
                         FollowerSwept(bot.GetWorld().mSweeps, mud->mLiveX, end.mX, mud->mLiveY, mud->mHalf, abe.mX, (g.Nodes()[call].mX < abe.mX) != abe.mFacingLeft))
                {
                    // (it comes on after him to the end as he goes, under what sweeps its floor on the way: he sets off when that
                    // is clear)
                    if (mDropSweepWaits == 0)
                    {
                        bot.Log("Mudokon#" + std::to_string(mMud) + " would walk under a saw on its way to the end of its floor at " + std::to_string(end.mX) + ": waiting for it to be out of the way");
                    }
                    // (and not where he stands under a sweep himself: there to the nearest cell out of its way. RuptureFarms'
                    // path 15, Secret A: he waited for #15016 at 1464 under the saw of 1447..1473, and it had him three times.)
                    const s32 wait = SweepFreeWait(g, bot.GetWorld().mSweeps, from, end.mX, 40);
                    if (wait >= 0 && wait != from && abe.Settled())
                    {
                        bot.Log("waiting out of the saw's way at " + std::to_string(g.Nodes()[wait].mX) + "," + std::to_string(g.Nodes()[wait].mY));
                        return TaskStep::Do(Prim::MoveTo(g.Nodes()[wait].mX));
                    }
                    mDropSweepWaits += 2;
                    return TaskStep::Do(Prim::Wait(2));
                }
                else
                {
                    mDropSweepWaits = 0;
                    mDropEdge = edge;
                    mDropCall = call;
                    mDropGoes++;
                    mDropWaits = 0;
                    mDropMudX = -1;
                    mGo.reset();
                    mDropGo = GoToNode(call);
                    bot.Log("Mudokon#" + std::to_string(mMud) + "'s way goes off the end of its floor at " + std::to_string(end.mX) + "," + std::to_string(end.mY) + " down onto another screen, where it hears him no more: called off it from " +
                            std::to_string(g.Nodes()[call].mX) + "," + std::to_string(g.Nodes()[call].mY));
                }
            }
            if (mDropEdge >= 0)
            {
                TaskStep go;
                if (!RunGo(mDropGo, bot, lastFailed, go))
                {
                    return go;
                }
                if (go.mKind == TaskStep::Kind::eFailed || (bot.AbeNode() != mDropCall && abe.Settled()))
                {
                    bot.Log("(to call Mudokon#" + std::to_string(mMud) + " off its floor's end: " + (go.mKind == TaskStep::Kind::eFailed ? go.mWhy : std::string("not at the cell")) + ")");
                    mDropEdge = -1;
                    return mDropGoes > 3 ? Next(bot, "") : TaskStep::Do(Prim::Wait(1));
                }
                if (!abe.Settled())
                {
                    return TaskStep::Do(Prim::Wait(1));
                }
                if (abe.mMove == Move::eCrouch)
                {
                    return TaskStep::Do(Prim::Press(Btn::eUp));
                }
                // (at its x, as it comes on to him at the end: left facing the way he does, back at where it came from)
                const bool faceLeft = mud->mLiveX < abe.mX;
                if (mud->mLiveX != abe.mX && abe.mFacingLeft != faceLeft)
                {
                    return TaskStep::Do(Prim::Face(faceLeft));
                }
                // (once it stands at the end: not while it still walks there. Called from the end itself, wherever it stood
                // still near him: it stops two cells short of him, and a "Follow me" takes it a step on)
                const NavNode& end = g.Nodes()[g.Edges()[mDropEdge].mFrom];
                const s32 near = (mDropCall == g.Edges()[mDropEdge].mFrom ? 3 : 1) * NavGraph::GridStep(mud->mHalf);
                const bool atEnd = std::abs(mud->mLiveX - end.mX) <= near && std::abs(mud->mLiveY - end.mY) <= 10 && mud->mLiveX == mDropMudX;
                mDropMudX = mud->mLiveX;
                if (!atEnd && mDropWaits < 300)
                {
                    mDropWaits += 4;
                    return TaskStep::Do(Prim::Wait(4));
                }
                if (static_cast<s32>(abe.mFrame) - mDropAt < 70)
                {
                    return TaskStep::Do(Prim::Wait(4));
                }
                // (not down into a drill or saw that runs over its way down or where it lands: it steps off some 40 frames on
                // (Brain_10's sub-state 10, its "Okay", then the step), and stands where it lands, two cells from his x. Said
                // as that is clear for a while; RuptureFarms' path 16, the saw of 3573..3595 over the landing of 9008's drop.)
                const NavNode& land = g.Nodes()[g.Edges()[mDropEdge].mTo];
                bool swept = false;
                for (const SweepAt& sweep : bot.GetWorld().mSweeps)
                {
                    swept = swept || (sweep.mHalf == mud->mHalf && DropSwept(sweep, end.mX, end.mY, land.mX, land.mY, mud->mHalf));
                }
                if (swept)
                {
                    if ((mDropSweepWaits += 4) <= 600)
                    {
                        return TaskStep::Do(Prim::Wait(4));
                    }
                    bot.Log("(Mudokon#" + std::to_string(mMud) + "'s way off its floor's end at " + std::to_string(end.mX) + " goes down into a drill that is never out of the way long enough)");
                    mDropGoes = 99;
                    mDropEdge = -1;
                    return TaskStep::Do(Prim::Wait(1));
                }
                mDropSweepWaits = 0;
                mDropAt = static_cast<s32>(abe.mFrame);
                mDropCalls++;
                mDropWaits = 0;
                bot.Log("follow me: Mudokon#" + std::to_string(mMud) + " stands at " + std::to_string(mud->mLiveX) + "," + std::to_string(mud->mLiveY) + (mud->mFollowing ? "" : " (not following)") + ", to step off its floor's end onto the screen below");
                return TaskStep::Do(Prim::Press(bot.SpeakFollow(), 6));
            }
        }
    }

    // AE, saving them all: following him, but still on a floor above his for a while, the way on from it a drop off its end
    // that it won't walk off (one that stays by its wheel, Mudokon's FindWheel, or at the edge): farted at from beside it,
    // on its side away from the drop, it steps away from him (Brain_4_ListeningToAbe, eBrain4_SteppingBack_3), a cell at a
    // fart, and off. With nowhere to stand on that side, from its own cell: it steps the way it faces, away from where he
    // came from. The Mudomo vault's path 15, the angry worker at its wheel at 1462,360 ("You might have to fart to get him
    // to walk over the edge"): measured, from 1462 the first fart took it to 1437, the second off the edge to 1412,460.
    if (bot.IsAe() && bot.SavesMudokons() && mud->mLive && mud->mFollowing && mPushes < 6)
    {
        TaskStep push;
        if (!RunGo(mPushGo, bot, lastFailed, push))
        {
            return push;
        }
        if (mPushWait > 0)
        {
            mPushWait--;
            return TaskStep::Do(Prim::Wait(1));
        }
        if (mud->mLiveX != mPushLastX || mud->mLiveY != mPushLastY)
        {
            mPushLastX = mud->mLiveX;
            mPushLastY = mud->mLiveY;
            mPushSince = static_cast<s32>(abe.mFrame);
        }
        const NavGraph& nav = bot.Nav();
        const s32 mudNode = nav.NodeAt(mud->mLiveX, mud->mLiveY, mud->mHalf, 20);
        const s32 portalNode = Domain::UseNode(nav, *portal, nullptr);
        // (and on with it once begun, while it is on that floor: he is up there with it then)
        if (mPushLine >= 0 && (mudNode < 0 || nav.Nodes()[mudNode].mLine != mPushLine))
        {
            bot.Log("Mudokon#" + std::to_string(mMud) + " is off its floor");
            mPushLine = -1;
            mPushSince = static_cast<s32>(abe.mFrame);
        }
        const bool pushing = mPushLine >= 0;
        if ((pushing || (static_cast<s32>(abe.mFrame) - mPushSince >= 150 && mud->mLiveY < abe.mY - 30)) && abe.Settled() && mudNode >= 0 && portalNode >= 0)
        {
            const s32 line = nav.Nodes()[mudNode].mLine;
            const s32 portalLine = nav.Nodes()[portalNode].mLine;
            const NavGraph::EdgeCost all = bot.EdgeCostFn();
            std::vector<s32> way;
            s32 dir = 0;
            s32 dropTo = -1;
            if (nav.FindPath(mudNode, [&nav, portalLine](s32 n)
                             { return nav.Nodes()[n].mLine == portalLine; }, [&all](const NavEdge& e) -> s32
                             { return e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eRoll ? all(e) : -1; }, way))
            {
                for (const s32 e : way)
                {
                    const NavEdge& edge = nav.Edges()[e];
                    if (dir == 0 && edge.mKind == EdgeKind::eFall && nav.Nodes()[edge.mFrom].mLine == line)
                    {
                        dir = nav.Nodes()[edge.mTo].mX < nav.Nodes()[edge.mFrom].mX ? -1 : 1;
                        dropTo = edge.mTo;
                    }
                }
            }
            if (dir != 0)
            {
                const s32 cell = NavGraph::GridStep(mud->mHalf);
                s32 behind = nav.NodeAt(nav.Nodes()[mudNode].mX - dir * cell, nav.Nodes()[mudNode].mY, mud->mHalf, 8);
                if (behind < 0 || nav.Nodes()[behind].mLine != line)
                {
                    behind = mudNode;
                }
                // (AE, saving them all, the Brewery: where nothing gets him up beside it, and it stands within two cells of him
                // across, where it stops following (Brain_4_ListeningToAbe's FollowingIdle_4): follow me, and it walks on to
                // within a cell of him (CrazyFollowMe_2), out onto the drop. Else on along his own floor the way of the drop,
                // three cells past it. Zulag 9's path 17, #2011 at 637,1398 by the open trap door of 650..700 on the third
                // level, him under it at 687,1499 by the shaft's wall at 700: it stopped two cells off him, and was left there,
                // s22/brew/z9b74.)
                // (and the Barracks: the Bombing Range, path 14, wired #3006 left up at 487,1380 as he ran off the end to 437,1500
                // by the portal of 513: a cell or two across from him it stays where it is (Brain_ListeningToAbe_State_4, Abe
                // nearby), and the way up beside it to fart it off goes by the well his doves keep him off. Came down with him once
                // in five, "chanting didn't send the Mudokon through" the other times.)
                std::vector<s32> upWay;
                const s32 abeNode = bot.AbeNode();
                if ((bot.GetWorld().mBrewery || (bot.GetWorld().mBarracks && bot.IsAe() && bot.SavesMudokons())) && abeNode >= 0 && abeNode != behind && !nav.FindPath(abeNode, [behind](s32 n)
                                                                                                  { return n == behind; }, all, upWay))
                {
                    const s32 mudX = mud->mLiveX;
                    // (where it stops, a cell short of him, is out over the drop: as far on as where the drop lands, less a cell)
                    const s32 landX = dropTo >= 0 ? nav.Nodes()[dropTo].mX : mudX + dir * 2 * cell;
                    if (std::abs(abe.mX - mudX) <= 2 * cell && (abe.mX - mudX) * dir > 0 && (abe.mX - dir * cell - (landX - dir * cell)) * dir >= 0 && mPushes < 4)
                    {
                        if (abe.mMove == Move::eCrouch)
                        {
                            return TaskStep::Do(Prim::Press(Btn::eUp));
                        }
                        mPushes++;
                        mPushWait = 60;
                        bot.Log("Mudokon#" + std::to_string(mMud) + " stays up on its floor at " + std::to_string(mudX) + "," + std::to_string(mud->mLiveY) + ", two cells or less across from him, and he can't get up there: follow me, for it to come on off the " +
                                (dir < 0 ? "left" : "right") + " end");
                        return TaskStep::Do(Prim::Press(bot.SpeakFollow(), 6));
                    }
                    const s32 abeLine = nav.Nodes()[abeNode].mLine;
                    s32 on = -1;
                    for (std::size_t n = 0; n < nav.Nodes().size(); n++)
                    {
                        const NavNode& node = nav.Nodes()[n];
                        if (node.mLine == abeLine && !node.mHazard && (node.mX - mudX) * dir >= 3 * cell && (node.mX - landX) * dir >= 2 * cell &&
                            (on < 0 || std::abs(node.mX - mudX) < std::abs(nav.Nodes()[on].mX - mudX)))
                        {
                            on = static_cast<s32>(n);
                        }
                    }
                    if (on >= 0 && abeNode != on && ++mPushGoes <= 4)
                    {
                        bot.Log("Mudokon#" + std::to_string(mMud) + " stays up on its floor at " + std::to_string(mud->mLiveX) + "," + std::to_string(mud->mLiveY) + ", and he can't get up there: on to " +
                                std::to_string(nav.Nodes()[on].mX) + " on his floor, for it to come on off the " + (dir < 0 ? "left" : "right") + " end after him");
                        mPushGo = GoToNode(on);
                        mPushSince = static_cast<s32>(abe.mFrame);
                        return Next(bot, "");
                    }
                }
                if (bot.AbeNode() != behind)
                {
                    if (++mPushGoes > 4)
                    {
                        mPushes = 99;
                        return Next(bot, "");
                    }
                    bot.Log("Mudokon#" + std::to_string(mMud) + " stays up on its floor at " + std::to_string(mud->mLiveX) + "," + std::to_string(mud->mLiveY) + ": up beside it at " + std::to_string(nav.Nodes()[behind].mX) + " to fart it off the " + (dir < 0 ? "left" : "right") + " end");
                    mPushGo = GoToNode(behind);
                    mPushLine = line;
                    return Next(bot, "");
                }
                mPushLine = line;
                if (abe.mMove == Move::eCrouch)
                {
                    return TaskStep::Do(Prim::Press(Btn::eUp));
                }
                if (abe.mFacingLeft != (dir < 0))
                {
                    return TaskStep::Do(Prim::Face(dir < 0));
                }
                mPushes++;
                mPushWait = 60;
                bot.Log("farted at Mudokon#" + std::to_string(mMud) + " from " + std::to_string(abe.mX) + ": it steps away, to the edge");
                return TaskStep::Do(Prim::Wait(2, Btn::eFartOrRoll));
            }
        }
    }

    TaskStep step;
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
    // (AE, saving them: off the portal's screen alone and back, a way that went otherwise than planned is tried again; a
    // second time any way off, and any cell back out of reach of the doves)
    if (step.mKind == TaskStep::Kind::eFailed && mDovesWait && (mPhase == 11 || mPhase == 9) && mDovesRetries < 3)
    {
        mDovesRetries++;
        const NavGraph* g = &bot.Nav();
        const World* w = &bot.GetWorld();
        const s32 cam = g->CameraOf(portal->CentreX(), portal->mY2 - 5);
        const s32 left = portal->mX1;
        const s32 py = portal->mY2;
        const s32 scale = portal->mHalf ? 2 : 1;
        bot.Log("(" + std::string(mPhase == 11 ? "off the portal's screen" : "back out of reach of its doves") + ": " + step.mWhy + "; again)");
        if (mPhase == 11)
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
    if (step.mKind == TaskStep::Kind::eFailed)
    {
        return step;
    }

    const s32 cell = NavGraph::GridStep(mud->mHalf);
    switch (mPhase)
    {
        case 0: // to the portal
        {
            const s32 node = Domain::UseNode(bot.Nav(), *portal, nullptr);
            if (node < 0)
            {
                return TaskStep::Failed("can't stand by the portal");
            }
            mPhase = 3;
            mWaits = 0;
            // (AE, saving them: one already on the portal's floor and in the reach it runs to an open portal from
            // (Mudokon::FindBirdPortal: under 368 off, within 10 of its floor, no wall on the way), with a teleporter's
            // plate between it and the portal, is chanted for from where he is on the portal's screen: led on, his way is
            // over the plate, which sends him off. Bonewerkz' Secret 22: led off the top floor's end down to the plate of
            // 862,460, 225 from the portal of 1087; to and fro by the plate and the teleporter of 808,328 for 6,000 frames.)
            if (bot.IsAe() && bot.SavesMudokons() && mud->mLive && !mud->mBlind && mud->mHalf == portal->mHalf)
            {
                const NavGraph& g = bot.Nav();
                const s32 scale = mud->mHalf ? 2 : 1;
                const s32 px = portal->CentreX();
                const s32 cam = g.CameraOf(px, portal->mY2 - 5);
                bool plate = false;
                for (const NavFeature& p : g.Input().mFeatures)
                {
                    if (p.mKind != FeatureKind::ePlate || p.mHalf != mud->mHalf || std::abs(p.mY2 - mud->mLiveY) * scale > 30 || p.mX2 < std::min(mud->mLiveX, px) - 2 * cell ||
                        p.mX1 > std::max(mud->mLiveX, px))
                    {
                        continue;
                    }
                    for (const NavFeature& t : g.Input().mFeatures)
                    {
                        plate = plate || (t.mKind == FeatureKind::eTeleporter && t.mSwitch == p.mSwitch && t.mHalf == p.mHalf && (p.mX1 + p.mX2) / 2 >= t.mX1 && (p.mX1 + p.mX2) / 2 <= t.mX2);
                    }
                }
                if (plate && std::abs(mud->mLiveY - portal->mY2) * scale < 8 && std::abs(mud->mLiveX - px) * scale < 340 && !Domain::WallBetween(g, mud->mLiveX, px, mud->mLiveY, mud->mHalf) &&
                    g.CameraOf(abe.mX, abe.mY - 5) == cam && abe.mHalfScale == portal->mHalf)
                {
                    bot.Log("Mudokon#" + std::to_string(mMud) + " is on its portal's floor at " + std::to_string(mud->mLiveX) + ", in reach of it, a teleporter's plate on the way: chanting from here");
                    mPhase = 4;
                    return Next(bot, "");
                }
            }
            if (mud->mBlind)
            {
                // It is where it has to be: chanted for from anywhere on the portal's screen that isn't close
                // enough to scare its birds
                const NavGraph* g = &bot.Nav();
                const s32 cam = g->CameraOf(portal->CentreX(), portal->mY2 - 5);
                const s32 px = portal->CentreX();
                const s32 py = portal->mY2;
                mGo = std::make_unique<GoToTask>("to chant from", [g, cam, px, py](s32 n)
                                                 {
                                                     const NavNode& at = g->Nodes()[n];
                                                     return g->CameraOf(at.mX, at.mY - 5) == cam && !at.mHazard && at.mTrapDoor < 0 && (std::abs(at.mX - px) > 110 || std::abs(at.mY - py) > 40);
                                                 });
                return Next(bot, "");
            }
            // (AE, saving them, the Brewery: its way to the portal shut by a switch whose lever is on that way before the shut
            // place: led to the lever, and it flipped there with them in, see Domain's rescue. Zulag 5: the Slog pen's gates of
            // switch 140 open by turns, at 1062 and 762, lever #4002 at 912 between them.)
            if (bot.IsAe() && bot.SavesMudokons() && mud->mLive && mFlips < 4)
            {
                const NavGraph* g = &bot.Nav();
                const s32 mudNode = g->NodeAt(mud->mLiveX, mud->mLiveY, mud->mHalf, 20);
                std::vector<s32> way;
                if (mudNode >= 0 && g->FindPath(mudNode, [node](s32 n)
                                                { return n == node; }, [](const NavEdge& e) -> s32
                                                { return e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eLift ? e.mCost : -1; }, way))
                {
                    s32 leverAt = -1;
                    for (const s32 idx : way)
                    {
                        const NavEdge& e = g->Edges()[idx];
                        s32 sw = 0;
                        s32 value = 0;
                        if (!g->Condition(e, &sw, &value) || world.Switch(sw) == value || sw <= 1)
                        {
                            continue;
                        }
                        s32 leverSwitch = 0;
                        const Entity* lever = Domain::SwitchLever(world, sw, mud->mHalf, &leverSwitch);
                        const s32 leverNode = lever && leverSwitch == sw ? Domain::UseNode(*g, *lever, nullptr) : -1;
                        for (const s32 before : way)
                        {
                            if (before == idx)
                            {
                                break;
                            }
                            if (leverNode >= 0 && (g->Edges()[before].mTo == leverNode || g->Edges()[before].mFrom == leverNode))
                            {
                                leverAt = leverNode;
                                mFlips++;
                                mBlindFlip = std::make_unique<UseTask>(lever->mId, value);
                                bot.Log("switch " + std::to_string(sw) + " shuts Mudokon#" + std::to_string(mMud) + "'s way at " + std::to_string(g->Nodes()[e.mTo].mX) + ": led to " +
                                        std::string(EntityKindName(lever->mKind)) + "#" + std::to_string(lever->mId) + " at " + std::to_string(g->Nodes()[leverNode].mX) + " on the way, and it flipped there");
                                break;
                            }
                        }
                        break;
                    }
                    if (leverAt >= 0)
                    {
                        mPhase = 12;
                        mWaits = 0;
                        mGo = std::make_unique<GoToTask>("lead to the lever on the way", [leverAt](s32 n)
                                                         { return n == leverAt; });
                        mGo->SetLeading(true);
                        return Next(bot, "");
                    }
                }
            }
            // (AE, saving them: one on a floor over the portal's with trap doors along it that a zone opens by turns: led
            // over them, to a cell past two of them, so that it stands on one behind him and goes down when it opens, and
            // chanted for from there. Necrum's path 5, secret 12: "get them to Follow me onto the trapdoor ... chant to free
            // the pair".)
            if (bot.IsAe() && bot.SavesMudokons() && mud->mLive && mud->mLiveY < portal->mY2 - 40)
            {
                const NavGraph& g = bot.Nav();
                for (s32 dir = 1; dir >= -1; dir -= 2)
                {
                    s32 doors = 0;
                    s32 target = -1;
                    bool lastDoor = false;
                    for (s32 k = 1; k <= 8 && target < 0; k++)
                    {
                        const s32 n = g.NodeAt(mud->mLiveX + dir * k * cell, mud->mLiveY, mud->mHalf, 12);
                        if (n < 0)
                        {
                            break;
                        }
                        const NavNode& at = g.Nodes()[n];
                        const bool door = at.mTrapDoor >= 0 && Domain::ZoneCycled(g, g.Input().mFeatures[at.mTrapDoor].mSwitch, at.mX, at.mY);
                        if (door && !lastDoor)
                        {
                            doors++;
                        }
                        lastDoor = door;
                        if (!door && !at.mHazard && doors >= 2)
                        {
                            target = n;
                        }
                    }
                    if (target >= 0)
                    {
                        mPhase = 7;
                        mWaits = 0;
                        bot.Log("leading Mudokon#" + std::to_string(mMud) + " onto the trap doors that open by turns, to " + std::to_string(g.Nodes()[target].mX) + "," + std::to_string(g.Nodes()[target].mY) +
                                ": down it goes to its portal's floor");
                        mGo = std::make_unique<GoToTask>("lead onto the trap doors", [target](s32 n)
                                                         { return n == target; });
                        mGo->SetLeading(true);
                        return Next(bot, "");
                    }
                }
            }
            // (AE, saving Mudokons: its doves waiting for the chant, which fly off with him within 75 of them: led to its floor
            // no nearer than that, and chanted for from there. Necrum's path 2, Secret 11: "move to the right of the drill and
            // chant from there to open the portal and get your friends out". Not in a secret past a Scrab, Bot::InScrabSecret:
            // in the Mudanchee vault's path 2, Secret 15, led to 212,1140 the Mudokon was then on a floor he couldn't chant
            // it through from.)
            if (bot.IsAe() && bot.SavesMudokons() && !bot.InScrabSecret())
            {
                const NavNode& use = bot.Nav().Nodes()[node];
                const s32 scale = use.mHalf ? 2 : 1;
                s32 dovesX = 0;
                bool doves = false;
                for (const RockAt& at : world.mPortalsIdle)
                {
                    if (at.mHalf == use.mHalf && std::abs(at.mX - portal->CentreX()) <= 40 && std::abs(at.mY - use.mY) * scale < 30)
                    {
                        doves = true;
                        dovesX = at.mX;
                    }
                }
                if (mPortalLogs++ < 3)
                {
                    std::string seen;
                    for (const RockAt& at : world.mPortalsIdle)
                    {
                        seen += " " + std::to_string(at.mX) + "," + std::to_string(at.mY) + (at.mHalf ? "h" : "f");
                    }
                    bot.Log("(portal at " + std::to_string(portal->CentreX()) + "," + std::to_string(portal->mY2) + (portal->mHalf ? "h" : "f") + ", used from " + std::to_string(use.mX) + "," + std::to_string(use.mY) + ", doves waiting:" + seen + ")");
                }
                if (doves && std::abs(use.mX - dovesX) * scale < 75)
                {
                    const NavGraph* g = &bot.Nav();
                    const s32 line = use.mLine;
                    const s32 cam = g->CameraOf(portal->CentreX(), portal->mY2 - 5);
                    bot.Log("leading Mudokon#" + std::to_string(mMud) + " to its portal's floor, out of reach of its doves at " + std::to_string(dovesX));
                    // (or level with it on the floor next to it, as Bonewerkz' path 3, whose Shrykull portal of 1986,380 has the
                    // lift of 1931..1962 on its left and the floor of 1890..1927 past that, the only cells out of reach on
                    // that side)
                    const s32 useY = use.mY;
                    const auto out = [g, cam, dovesX, scale](const NavNode& at)
                    {
                        const s32 off = std::abs(at.mX - dovesX) * scale;
                        return g->CameraOf(at.mX, at.mY - 5) == cam && !at.mHazard && at.mSweep < 0 && off >= 75 && off <= 200;
                    };
                    bool onLine = false;
                    for (const NavNode& at : g->Nodes())
                    {
                        onLine = onLine || (at.mLine == line && out(at));
                    }
                    mGo = std::make_unique<GoToTask>("lead to the portal's floor", [g, line, useY, out, onLine](s32 n)
                                                     {
                                                         const NavNode& at = g->Nodes()[n];
                                                         return (at.mLine == line || (!onLine && std::abs(at.mY - useY) <= 5 && at.mTrapDoor < 0)) && out(at);
                                                     });
                    mGo->SetLeading(true);
                    return Next(bot, "");
                }
            }
            // Either side of it will do: the one that doesn't mean walking through it (see Bot::EdgeCostFn)
            const s32 side = 3;
            const s32 px = bot.Nav().Nodes()[node].mX < portal->CentreX() ? bot.Nav().Nodes()[node].mX + 2 * side * cell : bot.Nav().Nodes()[node].mX - 2 * side * cell;
            s32 other = bot.Nav().NodeAt(px, bot.Nav().Nodes()[node].mY, portal->mHalf, 10);
            // (AO, saving them: to a side out of reach of its doves, AO BirdPortal::IsScaredAway: 75 from the TLV's left edge,
            // not its middle. RuptureFarms' path 16, the portal of 2527..2551,314: led to 2463, 64 off its left edge, its doves
            // flew off as he came, and every chant there opened nothing, the Mudokon of 1389 never saved.)
            s32 leadNode = node;
            if (!bot.IsAe() && bot.SavesMudokons())
            {
                const NavGraph& g = bot.Nav();
                const s32 pcell = NavGraph::GridStep(portal->mHalf);
                const auto clearOf = [&g, portal, pcell](s32 n) -> s32
                {
                    if (n < 0)
                    {
                        return -1;
                    }
                    const NavNode& at = g.Nodes()[n];
                    const s32 dir = at.mX < portal->CentreX() ? -1 : 1;
                    for (s32 k = 0; k <= 4; k++)
                    {
                        const s32 m = k == 0 ? n : g.NodeAt(at.mX + dir * k * pcell, at.mY, portal->mHalf, 10);
                        if (m < 0 || g.Nodes()[m].mLine != at.mLine || g.Nodes()[m].mHazard || g.Nodes()[m].mTrapDoor >= 0)
                        {
                            break;
                        }
                        if (!Domain::AoDovesScared(g.Nodes()[m].mX, g.Nodes()[m].mY, portal->mX1, portal->mY2, portal->mHalf))
                        {
                            return m;
                        }
                    }
                    return -1;
                };
                s32 a = clearOf(node);
                s32 b = clearOf(other);
                // (not a clear cell he has no way to at all: the portal's floor as far out of his reach as the Mudokon's own. The
                // Paramonian Temple's path 2, Secret A: the portal's ledge of 7642..7963,213 over his floor of 313; Domain's AoLeadByX)
                const auto noWay = [&g, &bot](s32 n)
                {
                    std::vector<s32> way;
                    return n >= 0 && bot.AbeNode() >= 0 && !g.FindPath(bot.AbeNode(), n, [](const NavEdge& e) -> s32
                                                                        { return e.mCost; }, way);
                };
                a = noWay(a) ? -1 : a;
                b = noWay(b) ? -1 : b;
                // (and with neither side clear along four cells: the nearest cell of the portal's floor on either side that is, with one
                // behind it for the one that follows. The Scrabanian Temple's path 6, floor 518..774, portal 576: led to 540 four times,
                // 36 from the portal, with 690..765 on the right free.)
                if (mPortalLogs++ < 6)
                {
                    bot.Log("(AO portal lead: used from cell " + std::to_string(node) + " " + std::to_string(g.Nodes()[node].mX) + "," + std::to_string(g.Nodes()[node].mY) + ", other " +
                            std::to_string(other) + (other >= 0 ? " " + std::to_string(g.Nodes()[other].mX) : std::string()) + ", portal " + std::to_string(portal->mX1) + ".." + std::to_string(portal->mX2) + "," +
                            std::to_string(portal->mY2) + ", clear cells " + std::to_string(a) + " and " + std::to_string(b) + ")");
                }
                const bool noneOnItsFloor = a < 0 && b < 0;
                if (a < 0 && b < 0 && node >= 0)
                {
                    // (the same floor first; with none of it clear, a floor above or below on the screen: the doves care for his height too)
                    for (const s32 k : Domain::AoChantCells(g, portal->mX1, portal->CentreX(), portal->mY2, portal->mHalf))
                    {
                        const NavNode& c = g.Nodes()[static_cast<std::size_t>(k)];
                        const s32 away = c.mX < portal->CentreX() ? -1 : 1;
                        const s32 behind = g.NodeAt(c.mX + away * pcell, c.mY, portal->mHalf, 10);
                        if (behind >= 0 && g.Nodes()[static_cast<std::size_t>(behind)].mLine == c.mLine)
                        {
                            a = k;
                            break;
                        }
                    }
                }
                // (S6b2. With no cell of the portal's floor clear of its doves on its screen: he goes to a cell of that screen on another
                // floor, or across a gap, by a way of his own that keeps clear of the doves, and the Mudokon, following his x along its
                // own floor (AO Mudokon's Brain_10: toward his x, whatever floor he is on, to its floor's end or two cells from his x),
                // comes onto the portal's floor by itself. Chanted for from there. The Scrabanian Temple's path 6: "drop down and jump
                // the gap running left. Jump the gap on the next screen and immediately jump to the ledge. Chant to free the Mudokon".)
                mLeadByX = false;
                if (noneOnItsFloor && node >= 0 && mud->mLive && bot.AbeNode() >= 0)
                {
                    const s32 mudAt = g.NodeAt(mud->mLiveX, mud->mLiveY, mud->mHalf, 30);
                    const s32 cam = g.CameraOf(portal->CentreX(), portal->mY2 - 5);
                    const s32 left = portal->mX1;
                    const s32 py = portal->mY2;
                    const bool half = portal->mHalf;
                    const auto scared = [&g, cam, left, py, half](s32 n)
                    {
                        const NavNode& at = g.Nodes()[static_cast<std::size_t>(n)];
                        return at.mHalf == half && g.CameraOf(at.mX, at.mY - 5) == cam && Domain::AoDovesScared(at.mX, at.mY, left, py, half);
                    };
                    // (his way may go along a Scrab's floor: the way itself times that, GoToTask)
                    const NavGraph::EdgeCost all = bot.EdgeCostFn(true, true);
                    if (mPortalLogs < 8)
                    {
                        bot.Log("(AO lead by x: Mudokon at node " + std::to_string(mudAt) + ", it would stop at " + (mudAt < 0 ? std::string("-") : std::to_string(g.Nodes()[static_cast<std::size_t>(Domain::AoFollowerStop(g, mudAt, g.Nodes()[static_cast<std::size_t>(leadNode)].mX))].mX)) +
                                " for him at " + std::to_string(g.Nodes()[static_cast<std::size_t>(leadNode)].mX) + "," + std::to_string(g.Nodes()[static_cast<std::size_t>(leadNode)].mY) + ", cells with no way of his " +
                                std::to_string(mudAt < 0 ? -1 : Domain::AoLeadByX(g, mudAt, portal->mX1, portal->CentreX(), portal->mY2, portal->mHalf, nullptr)) + ")");
                    }
                    const s32 by = mudAt < 0 ? -1 : Domain::AoLeadByX(g, mudAt, portal->mX1, portal->CentreX(), portal->mY2, portal->mHalf, [&g, &bot, &all, &scared](s32 to)
                                                                    {
                                                                        std::vector<s32> way;
                                                                        return g.FindPath(bot.AbeNode(), [to](s32 n) { return n == to; }, [&all, &scared](const NavEdge& e) -> s32 { return scared(e.mTo) ? -1 : all(e); }, way);
                                                                    });
                    // (AO: Paramites that team up on the level he chants from: meat for them first, PackMeatStep)
                    if (by >= 0 && !mPackFed && world.ThrowablesAreMeat() && world.mRocks > 0 && Domain::PackLevel(g, world, by))
                    {
                        mPackBy = by;
                        const TaskStep fed = PackMeatStep(bot, by);
                        if (fed.mKind == TaskStep::Kind::ePrim)
                        {
                            // (back to this step to lead once the meat is down: it is begun again from the portal)
                            mPhase = 0;
                            return fed;
                        }
                    }
                    // (with no meat in hand: the sack over them knocked down, PackSackStep)
                    if (by >= 0 && !mPackFed && world.mRocks <= 0 && Domain::KnockSack(g, world, nullptr, bot.AbeNode(), nullptr, true))
                    {
                        mPackBy = by;
                        const TaskStep fed = PackSackStep(bot, by);
                        if (fed.mKind == TaskStep::Kind::ePrim)
                        {
                            mPhase = 0;
                            return fed;
                        }
                    }
                    if (by >= 0)
                    {
                        mLeadByX = true;
                        const NavGraph* gp = &g;
                        bot.Log("no cell of the floor of Mudokon#" + std::to_string(mMud) + "'s portal is out of reach of its doves on its screen: it follows his x along its own floor onto that one, chanted for from " +
                                std::to_string(g.Nodes()[static_cast<std::size_t>(by)].mX) + "," + std::to_string(g.Nodes()[static_cast<std::size_t>(by)].mY));
                        // (over a Scrab's floor: a timed stint to the ledge across, ScrabWaryTask. The Scrabanian Temple's path 8, Secret C.)
                        std::string wnote;
                        if (ScrabWaryTask::Wanted(bot, by, 0, &wnote))
                        {
                            bot.Log("the way to chant from leads over a Scrab's floor: " + wnote);
                            auto wary = std::make_unique<ScrabWaryTask>("to chant from, over a Scrab's floor", by, 0, 0);
                            wary->SetSay(mMud);
                            mWary = std::move(wary);
                            return Next(bot, "");
                        }
                        mGo = std::make_unique<GoToTask>("to chant from, the Mudokon along its floor", [by](s32 n)
                                                         { return n == by; });
                        mGo->SetRefuse([gp, cam, left, py, half](s32 n)
                                       {
                                           const NavNode& at = gp->Nodes()[static_cast<std::size_t>(n)];
                                           return at.mHalf == half && gp->CameraOf(at.mX, at.mY - 5) == cam && Domain::AoDovesScared(at.mX, at.mY, left, py, half);
                                       });
                        return Next(bot, "");
                    }
                }
                if ((a >= 0 || b >= 0) && (a != node || b != other))
                {
                    leadNode = a >= 0 ? a : b;
                    other = a >= 0 ? b : -1;
                    bot.Log("(AO: the portal's doves fly off within 75 of its left edge at " + std::to_string(portal->mX1) + ": led to " + std::to_string(g.Nodes()[leadNode].mX) +
                            (other >= 0 ? " or " + std::to_string(g.Nodes()[other].mX) : std::string()) + " instead)");
                }
            }
            // (AE, saving them: not to a side under a drill's stroke: he would stand there, and the one behind him a cell
            // back, as it comes down. Up to three cells on toward the portal instead, the first where neither he nor the
            // one behind him is under one. Bonewerkz' Secret 24, portal 1012,980: led at a run to 937, under the drill of
            // 926..949, both drilled three times; its other side, 1087, is past the wall of 1025.)
            if (bot.Nav().Input().mIsAe && bot.SavesMudokons() && GoToTask::SweepOver(bot.Nav(), world, node))
            {
                const NavNode& at = bot.Nav().Nodes()[node];
                const s32 dir = at.mX < portal->CentreX() ? 1 : -1;
                s32 clearAt = -1;
                for (s32 k = 1; k <= 3 && clearAt < 0; k++)
                {
                    const s32 n = bot.Nav().NodeAt(at.mX + dir * k * cell, at.mY, portal->mHalf, 5);
                    const s32 back = bot.Nav().NodeAt(at.mX + dir * (k - 1) * cell, at.mY, portal->mHalf, 5);
                    if (n >= 0 && back >= 0 && bot.Nav().Nodes()[n].mLine == at.mLine && !GoToTask::SweepOver(bot.Nav(), world, n) && !GoToTask::SweepOver(bot.Nav(), world, back))
                    {
                        clearAt = n;
                    }
                }
                if (clearAt >= 0)
                {
                    bot.Log("leading Mudokon#" + std::to_string(mMud) + " to its portal at " + std::to_string(bot.Nav().Nodes()[clearAt].mX) + "," + std::to_string(bot.Nav().Nodes()[clearAt].mY) + ": its side at " +
                            std::to_string(at.mX) + " is under a drill");
                    mGo = std::make_unique<GoToTask>("lead to portal", [clearAt](s32 n)
                                                     { return n == clearAt; });
                    mGo->SetLeading(true);
                    return Next(bot, "");
                }
            }
            // (AE, saving them, the Brewery's path 20, Zulag 13: the five into the Shrykull's portal at one chant, all of them following
            // before any is led off. Its mud_count_for_shrykull is 5, counted for one opening of it only (BirdPortal: a new one reads
            // the TLV again): led up the lift with four following and #1017 left sad by the others' slaps at 2537,1260, the four went
            // in, #1017 alone after, and no Shrykull, so no way through the mines of 775..1074,440 to Secret 27's door, c48)
            // (On again for Secret 27, whose way in needs the Shrykull. Off in full runs c54/c55 it cost Zulag 13 its five, stuck in
            // path 20, c55: to be watched in the full run.)
            if (bot.IsAe() && bot.SavesMudokons() && RescueTask::ShrykullGroup(world, portal) && mGroupSwaps < 8 && mud->mLive)
            {
                const Entity* straggler = StragglerBy(world, *mud, abe.mX, abe.mY, 250);
                if (straggler)
                {
                    mGroupSwaps++;
                    bot.Log("Mudokon#" + std::to_string(straggler->mId) + " at " + std::to_string(straggler->mLiveX) + "," + std::to_string(straggler->mLiveY) + " is not following: that one first, so that all go into the portal at once (" +
                            std::to_string(mGroupSwaps) + ")");
                    mMud = straggler->mId;
                    mPhase = 0;
                    mGo.reset();
                    mRecruit.reset();
                    return TaskStep::Do(Prim::Wait(1));
                }
            }
            // (a saw over its way to the portal that never rests as its switch is: turned the way that rests first, as on the
            // way to a floor's end. RuptureFarms' path 15, Secret Area B: the lever that slowed saw 11002 above speeds up the one
            // of 5574..5598 on the floor of 1275, between where they land and the portal; "flip the lever again".)
            if (const SweepAt* gapless = mud->mFollowing && mSawFlips < 2 && !bot.IsAe() && bot.SavesMudokons() ?
                                             GaplessSaw(world.mSweeps, mud->mLiveX, bot.Nav().Nodes()[leadNode].mX, mud->mLiveY, mud->mHalf) : nullptr;
                gapless && SawFlipLever(bot, *gapless))
            {
                return Next(bot, "");
            }
            // (AE, saving them: not while a flying Slig is about over the stretch it is led along: it shoots the Mudokons, which are in its
            // sight all the way. The Barracks' path 14, #4005 and #4009 led 1587 -> 1287 under the loose one of 1390,1463, shot 11 times
            // and given up as "it killed Abe 3 times".)
            if (mud->mLive && WaitForFliers(bot, std::min(mud->mLiveX, abe.mX), bot.Nav().Nodes()[leadNode].mX, mud->mLiveY, "the Mudokon led"))
            {
                return TaskStep::Do(Prim::Wait(10));
            }
            bot.Log("leading Mudokon#" + std::to_string(mMud) + " to its portal at " + std::to_string(bot.Nav().Nodes()[leadNode].mX) + "," + std::to_string(bot.Nav().Nodes()[leadNode].mY) + (other >= 0 ? " or " + std::to_string(bot.Nav().Nodes()[other].mX) : std::string()));
            mGo = std::make_unique<GoToTask>("lead to portal", [leadNode, other](s32 n)
                                             { return n == leadNode || n == other; });
            mGo->SetLeading(true);
            return Next(bot, "");
        }

        case 3: // let it catch up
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
            mPhase = 4;
            mWaits = 0;
            return Next(bot, "");

        case 5: // back from off its screen: start over
            mPhase = 0;
            return Next(bot, "");

        case 7: // led onto the trap doors: till it is down on the portal's floor, then chant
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
                mPhase = 4;
                return Next(bot, "");
            }
            // Its birds flew off at the talk (Dove: a word said scares them): off the portal's screen and back to bring
            // them home, not leading it, and chanted for from where he comes back. ("Roll off the screen to the right and
            // back, then chant to free the pair.")
            {
                const NavGraph* g = &bot.Nav();
                const s32 cam = g->CameraOf(portal->CentreX(), portal->mY2 - 5);
                mPhase = 8;
                bot.Log("Mudokon#" + std::to_string(mMud) + " is down on the portal's floor: off the screen and back for the birds, then chant");
                mGo = std::make_unique<GoToTask>("off the portal's screen", [g, cam](s32 n)
                                                 { return g->CameraOf(g->Nodes()[n].mX, g->Nodes()[n].mY - 5) != cam; });
                return Next(bot, "");
            }

        case 8: // off the portal's screen: back onto it
        {
            const NavGraph* g = &bot.Nav();
            const s32 cam = g->CameraOf(portal->CentreX(), portal->mY2 - 5);
            const s32 px = portal->CentreX();
            const s32 py = portal->mY2;
            mPhase = 9;
            mGo = std::make_unique<GoToTask>("back onto the portal's screen", [g, cam, px, py](s32 n)
                                             {
                                                 const NavNode& at = g->Nodes()[n];
                                                 return g->CameraOf(at.mX, at.mY - 5) == cam && !at.mHazard && !at.mLow && at.mTrapDoor < 0 && (std::abs(at.mX - px) > 110 || std::abs(at.mY - py) > 40);
                                             });
            return Next(bot, "");
        }

        case 9: // back: chant
            mPhase = 4;
            mWaits = 0;
            return Next(bot, "");

        case 10: // (AE) out of reach of the doves with it: it is told to wait, and he goes off the screen alone
        {
            // (the chant played out first: said in the middle of it, the wait was never said, and it followed him off and
            // back, to the far side of the open trap door from the portal, where it never went in)
            if (!mDovesWaitSaid && !bot.Abe().Settled() && mDovesSettle++ < 60)
            {
                return TaskStep::Do(Prim::Wait(2));
            }
            if (!mDovesWaitSaid)
            {
                mDovesWaitSaid = true;
                bot.Log("Mudokon#" + std::to_string(mMud) + " told to wait at " + std::to_string(mud->mLive ? mud->mLiveX : -1) + ": off the portal's screen alone");
                return TaskStep::Do(Prim::Press(bot.SpeakWait(), 6));
            }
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
            // (off the screen to where the way back to a cell out of reach of the doves keeps out of reach: back down the
            // lift of 1931..1962, which stops within reach of the Shrykull portal of 1980, the doves flew off again)
            const NavGraph* g = &bot.Nav();
            const World* w = &bot.GetWorld();
            const s32 cam = g->CameraOf(portal->CentreX(), portal->mY2 - 5);
            const s32 left = portal->mX1;
            const s32 py = portal->mY2;
            const s32 scale = portal->mHalf ? 2 : 1;
            const bool half = portal->mHalf;
            mPhase = 11;
            const s32 from = bot.AbeNode();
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
            const NavGraph::EdgeCost cost = bot.EdgeCostFn();
            std::vector<char> off(g->Nodes().size(), 0);
            if (from >= 0)
            {
                std::vector<s32> none;
                g->FindPath(from, [g, cam, &off](s32 n)
                            {
                                off[n] = g->CameraOf(g->Nodes()[n].mX, g->Nodes()[n].mY - 5) != cam ? 1 : 0;
                                return false;
                            }, cost, none);
            }
            const auto inReach = [left, py, scale, half](const NavNode& at)
            { return at.mHalf == half && std::abs(at.mX - left) * scale < 75 + 2 && std::abs(at.mY - py) * scale < 30; };
            std::shared_ptr<std::vector<char>> clean = std::make_shared<std::vector<char>>(g->Nodes().size(), 0);
            s32 cleanCount = 0;
            const bool savesAe = bot.IsAe() && bot.SavesMudokons();
            for (s32 n = 0; n < static_cast<s32>(off.size()); n++)
            {
                std::vector<s32> back;
                if (!off[n] || !g->FindPath(n, [g, w, cam, left, py, scale](s32 m)
                                             { return DovesSpot(*g, *w, m, cam, left, py, scale, 75 + 4); }, cost, back))
                {
                    continue;
                }
                bool through = false;
                for (const s32 e : back)
                {
                    through = through || inReach(g->Nodes()[g->Edges()[e].mTo]);
                    // (AE, saving them: nor a way back that comes onto the portal's screen by a way he can't stop on, into a
                    // drill's reach: the drill isn't about until its screen is, and that way is banned then. Bonewerkz'
                    // Secret 24: off by the well of 1037,880, its way back lands at 937,980 under the drill of 926..949.)
                    const NavEdge& be = g->Edges()[e];
                    through = through || (savesAe && be.mKind != EdgeKind::eWalk && be.mKind != EdgeKind::eRoll && g->Nodes()[be.mTo].mSweep >= 0 &&
                                          g->CameraOf(g->Nodes()[be.mFrom].mX, g->Nodes()[be.mFrom].mY - 5) != cam);
                }
                // (and the way there likewise: off by the well of 1037,880 and on, the way went back down onto the portal's
                // screen under the drill, and was banned half way)
                std::vector<s32> there;
                if (!through && savesAe && from >= 0 && g->FindPath(from, [n](s32 m) { return m == n; }, cost, there))
                {
                    for (const s32 e : there)
                    {
                        const NavEdge& te = g->Edges()[e];
                        through = through || (te.mKind != EdgeKind::eWalk && te.mKind != EdgeKind::eRoll && g->Nodes()[te.mTo].mSweep >= 0 &&
                                              g->CameraOf(g->Nodes()[te.mFrom].mX, g->Nodes()[te.mFrom].mY - 5) != cam);
                    }
                }
                if (!through)
                {
                    (*clean)[n] = 1;
                    cleanCount++;
                }
            }
            // (AE, saving them, the Barracks: none level with it: back to another floor of its screen, DovesSpotAny)
            if (cleanCount == 0 && savesAe)
            {
                for (s32 n = 0; n < static_cast<s32>(off.size()); n++)
                {
                    std::vector<s32> back;
                    if (!off[n] || !g->FindPath(n, [g, w, cam, left, py, scale](s32 m)
                                                 { return GoToTask::DovesSpotAny(*g, *w, m, cam, left, py, scale, 75 + 4); }, cost, back))
                    {
                        continue;
                    }
                    bool through = false;
                    for (const s32 e : back)
                    {
                        through = through || inReach(g->Nodes()[g->Edges()[e].mTo]);
                    }
                    if (!through)
                    {
                        (*clean)[n] = 1;
                        cleanCount++;
                    }
                }
                mDovesAnyFloor = cleanCount > 0;
                if (mDovesAnyFloor)
                {
                    bot.Log("no cell level with the portal to come back to out of reach of its doves: one on another floor of its screen");
                }
            }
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
        }

        case 11: // (AE) off its screen: back to a cell out of reach, then chant
        {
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
            mPhase = 9;
            bot.Log("off the portal's screen: back to chant from out of reach of its doves");
            const bool anyFloor = mDovesAnyFloor;
            mGo = std::make_unique<GoToTask>("back out of reach of the doves", [g, w, cam, left, py, scale, anyFloor](s32 n)
                                             { return anyFloor ? GoToTask::DovesSpotAny(*g, *w, n, cam, left, py, scale, 75 + 4) : DovesSpot(*g, *w, n, cam, left, py, scale, 75 + 4); });
            return Next(bot, "");
        }

        case 12: // (AE, the Brewery) led to the lever of a switch that shuts the way: with them all in by him, it flipped
        {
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
            mPhase = 0;
            mWaits = 0;
            return Next(bot, "");
        }

        default: // chant
        {
            // (AO, saving them, a Shrykull portal's group (Domain's ShrykullGroups): one led to the portal's floor only is told to
            // wait there, not chanted for: the chant for the last one takes it in too (Mudokon::FindBirdPortal))
            if (mDownOnly && !mud->mBlind && !bot.IsAe())
            {
                if (mWaitSaid > 0 && ++mWaitSince < 30)
                {
                    return TaskStep::Do(Prim::Wait(1));
                }
                if (!mud->mFollowing)
                {
                    bot.Log("Mudokon#" + std::to_string(mMud) + " waits by its portal at " + std::to_string(mud->mLiveX) + "," + std::to_string(mud->mLiveY));
                    return TaskStep::Done();
                }
                if (++mWaitSaid > 3)
                {
                    return TaskStep::Failed("the Mudokon would not wait by its portal");
                }
                mWaitSince = 0;
                bot.Log("wait, said to Mudokon#" + std::to_string(mMud) + " by its portal at " + std::to_string(mud->mLiveX) + "," + std::to_string(mud->mLiveY));
                return TaskStep::Do(Prim::Press(bot.SpeakWait(), 6));
            }
            // (AE, saving them: an open trap door on the portal's floor right by it, that a lever on its screen shuts, is
            // shut first: the Mudokon going round to the portal's side to go in falls through it. Bonewerkz' path 3, the
            // Shrykull portal of 1980..1993,380 and trap door #10005 of 2006..2030 (sw231, lever #10003): #12015 went for
            // the portal at the chant and fell through, to the floor of 429. "Lever 231 shuts the trap door".)
            if (mShut)
            {
                const TaskStep shut = mShut->Next(bot, lastFailed);
                if (shut.mKind == TaskStep::Kind::ePrim)
                {
                    return shut;
                }
                bot.Log(std::string("(the trap door by the portal: ") + (shut.mKind == TaskStep::Kind::eDone ? "shut)" : "not shut: " + shut.mWhy + ")"));
                mShut.reset();
            }
            // (only with its doves there: with them flown off he goes off the screen and back first, and the way back may be
            // under the trap door, as by the well of 2032,429 there)
            bool dovesThere = false;
            for (const RockAt& doves : world.mPortalsIdle)
            {
                dovesThere = dovesThere || (std::abs(doves.mX - portal->CentreX()) <= 40 && std::abs(doves.mY - portal->mY2) <= 30);
            }
            if (bot.IsAe() && bot.SavesMudokons() && !mShutTried && dovesThere)
            {
                mShutTried = true;
                const NavGraph& g = bot.Nav();
                const s32 cam = g.CameraOf(portal->CentreX(), portal->mY2 - 5);
                for (const NavFeature& f : g.Input().mFeatures)
                {
                    const bool open = f.mStartClosed ? world.Switch(f.mSwitch) != 0 : world.Switch(f.mSwitch) == 0;
                    if (f.mKind != FeatureKind::eTrapDoor || f.mSwitch <= 1 || !open || f.mHalf != portal->mHalf || std::abs(f.mY1 - portal->mY2) > 10 || f.mX2 < portal->mX1 - 50 || f.mX1 > portal->mX2 + 50 ||
                        Domain::ZoneCycled(g, f.mSwitch, (f.mX1 + f.mX2) / 2, f.mY1))
                    {
                        continue;
                    }
                    for (const Entity& lever : world.mEntities)
                    {
                        if (lever.mKind == EntityKind::eLever && lever.mSwitch == f.mSwitch && g.CameraOf(lever.CentreX(), lever.mY2 - 5) == cam && !mShut)
                        {
                            bot.Log("the trap door of " + std::to_string(f.mX1) + ".." + std::to_string(f.mX2) + " by the portal is open: shut with Lever#" + std::to_string(lever.mId) + " before the chant");
                            mShut = std::make_unique<UseTask>(lever.mId, f.mStartClosed ? 0 : 1);
                        }
                    }
                }
                if (mShut)
                {
                    return Next(bot, "");
                }
            }
        }
            // Crouched (come back onto the portal's screen with a roll) he can't chant: up first. (Necrum's secret 12:
            // crouched at 2612,460 the chant did nothing and the birds were taken for scared off.)
            if (bot.SavesMudokons() && bot.Abe().mMove == Move::eCrouch && mStandUps < 5)
            {
                mStandUps++;
                return TaskStep::Do(Prim::Press(Btn::eUp));
            }
            // Brain_6_Escape: it has seen the portal open and is on its way
            // (AO, saving them: its brain isn't read as AE's is (GameView: mState is 0 once it escapes), so an open portal of
            // its own is taken for it being on its way)
            bool aoOpen = false;
            if (!bot.IsAe() && bot.SavesMudokons())
            {
                for (const RockAt& at : world.mPortalsOpen)
                {
                    aoOpen = aoOpen || (std::abs(at.mX - portal->CentreX()) <= 40 && std::abs(at.mY - portal->mY2) <= 120);
                }
            }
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
                    mPhase = 10;
                    bot.Log("no portal opened for " + Name() + ": it is told to wait, and he goes off its screen and back alone, to chant from out of reach of the doves");
                    return Next(bot, "");
                }
                mPhase = 5;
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
            if (mWaits > 30)
            {
                return TaskStep::Failed("chanting didn't send the Mudokon through");
            }
            return TaskStep::Do(Prim::Wait(40, Btn::eChant));
    }
}

} // namespace Bot
