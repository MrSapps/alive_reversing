#include "../../Domain.hpp"
#include "../../Actions/TaskBase.hpp"
#include "../../BeatWay.hpp"
#include "../../FollowBelow.hpp"
#include "../../FartFlight.hpp"
#include "../../ZCrossing.hpp"
#include "../../ThrowArc.hpp"
#include "../../../GameType.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <tuple>
#include "../../Planner/DomainHelpers.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"

namespace BotAe {

u32 Domain::RideOntoSlig(const NavGraph& nav, const World& world, const NavEdge& e)
{
    const NavNode& from = nav.Nodes()[e.mFrom];
    const NavNode& to = nav.Nodes()[e.mTo];
    // (onto it from another floor, or got on on it)
    if (!to.mRide || (from.mRide && from.mLine == to.mLine))
    {
        return 0;
    }
    for (const Entity& slig : world.mEntities)
    {
        const s32 at = slig.mKind == EntityKind::eSlig ? SligNode(nav, slig) : -1;
        if (at >= 0 && !slig.mGone && slig.mSwitch <= 1 && slig.mState != 1 && !slig.mHalf && nav.Nodes()[at].mLine == to.mLine)
        {
            return slig.mId;
        }
    }
    return 0;
}

s32 Domain::SleeperWoken(const NavGraph& nav, const World& world, s32 node)
{
    // The Slig asleep at his level on the screen of a riding cell, within the reach of its waking up of it (with a cell
    // more): the beast's steps there wake it (Slig::Brain_Sleeping). 0: none.
    const NavNode& at = nav.Nodes()[node];
    for (const Entity& slig : at.mRide ? world.mEntities : NoneOf<Entity>())
    {
        if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mState != 1 || slig.mSwitch > 1 || slig.mHalf != at.mHalf || std::abs(slig.mY2 - at.mY) > 30 ||
            nav.CameraOf(slig.CentreX(), slig.mY2 - 5) != nav.CameraOf(at.mX, at.mY - 5))
        {
            continue;
        }
        const s32 wake = std::max(1, slig.mInputs[2]) * NavGraph::GridStep(slig.mHalf);
        if (std::abs(slig.CentreX() - at.mX) <= wake + NavGraph::GridStep(slig.mHalf))
        {
            return static_cast<s32>(slig.mId);
        }
    }
    return 0;
}

s32 Domain::SleeperWokenLanding(const NavGraph& nav, const World& world, const NavEdge& e)
{
    // (measured on Zulag 3's Door #2, path 5's second screen: sneaking from 1264 to 1364 over the Slig asleep at 1364,794 it
    // slept on, walking it woke; the hop down at 1389 to 1489 woke it, 125 off, and it shot him, 9 deaths. Its waking reach is
    // 6 cells (its TLV's), on any floor of its screen, by x alone: VIsObjNearby.)
    // (and a roll: Abe::Motion_25_RollLoop broadcasts a noise every frame. The Rupture Farms return's path 4, the tube of
    // 3462..3562 by the Slig asleep at 3612: rolled through it on the way to 3662, at 3474 the Slig woke, stood facing the
    // way he went, and shot him as he threw from 3662 in front of it, 142 deaths and the path never left. "Quickly roll into
    // the tube and arm the bomb and roll back out. The Slig will wake up")
    if (nav.Input().mIsAe || (e.mKind != EdgeKind::eHop && e.mKind != EdgeKind::eFall && e.mKind != EdgeKind::eRunJump && e.mKind != EdgeKind::eHoistDown && e.mKind != EdgeKind::eRoll))
    {
        return 0;
    }
    const NavNode& at = nav.Nodes()[e.mTo];
    if (at.mRide)
    {
        return 0;
    }
    for (const Entity& slig : world.mEntities)
    {
        if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mState != 1 || slig.mSwitch > 1 || slig.mHalf != at.mHalf ||
            nav.CameraOf(slig.CentreX(), slig.mY2 - 5) != nav.CameraOf(at.mX, at.mY - 5))
        {
            continue;
        }
        const s32 wake = std::max(1, slig.mInputs[2]) * NavGraph::GridStep(slig.mHalf);
        if (std::abs(slig.CentreX() - at.mX) > wake + NavGraph::GridStep(slig.mHalf))
        {
            continue;
        }
        // (not where the path's way out is a few cells along the floor from the landing, away from it: he is gone by the time
        // it is up. Rupture Farms' path 20: down at 340,715 by the Slig asleep at 590, out at 240, "Lower yourself down to
        // the next two ledges and roll left off of this screen"; by hand, down and rolled left, he was in the Stock Yards.
        // With it to be dead first, the plan threw grenades at the Slig of the floor below for a way to it, shot 61 times.)
        if (ExitAway(nav, e.mTo, slig.CentreX()) < 0)
        {
            return static_cast<s32>(slig.mId);
        }
    }
    return 0;
}

bool Domain::WokenSligComesTo(const NavGraph& nav, const World& world, u32 sligId, s32 node)
{
    const Entity* slig = world.Find(sligId);
    if (nav.Input().mIsAe || !slig || node < 0)
    {
        return false;
    }
    const s32 from = nav.NodeAt(slig->CentreX(), slig->mY2, slig->mHalf, 30);
    if (from < 0)
    {
        return false;
    }
    const NavNode& at = nav.Nodes()[node];
    // (down off its own floor after him only: woken on his floor it is beside him, which the way's other rules see to
    // (LandsBySlig, the fled Sligs); there, as before, it may be woken dearly)
    if (at.mHalf != slig->mHalf || (at.mY - slig->mY2) * (at.mHalf ? 2 : 1) <= 30)
    {
        return false;
    }
    std::vector<s32> way;
    return nav.FindPath(from, [&nav, &at](s32 n)
                        {
                            const NavNode& c = nav.Nodes()[n];
                            return c.mLine == at.mLine && c.mHalf == at.mHalf;
                        },
                        SligWays(nav, world, false), way);
}

s32 Domain::DismountBySleeper(const NavGraph& nav, const World& world, const NavEdge& e)
{
    // Off the beast on the screen of a Slig asleep at its level: dear. Left there it is told to wait (Bot::FollowingEndangers),
    // and his voice wakes it (Slig::Brain_Sleeping); let follow, its steps do. Off it on the screen before and on at a sneak.
    // Scrabania's path 8: "dismount after the last gap so you can sneak onto the next screen", the Slig asleep at 1539,319.
    if (e.mKind != EdgeKind::eDismount)
    {
        return 0;
    }
    const NavNode& at = nav.Nodes()[e.mTo];
    for (const Entity& slig : world.mEntities)
    {
        if (slig.mKind == EntityKind::eSlig && !slig.mGone && slig.mState == 1 && slig.mSwitch <= 1 && slig.mHalf == at.mHalf && std::abs(slig.mY2 - at.mY) <= 30 &&
            nav.CameraOf(slig.CentreX(), slig.mY2 - 5) == nav.CameraOf(at.mX, at.mY - 5))
        {
            return 1500;
        }
    }
    return 0;
}

bool Domain::LiftPastSligs(const NavGraph& nav, const World& world, const NavEdge& e, std::vector<u32>* sligs)
{
    // (Paramonia's path 5: the tower's lift of 35 taken up from 2247 to 318 with the beast stops at 1296 and at 816, and
    // the Slig of 8621 on the floor of 816 shot him there, six times. The walkthrough has them got first: "Possess the Slig
    // that took a quick shot at you on your way up ... say "Hi" to the Slig before dropping down and shooting him".)
    // (and a well gone into on a floor a Slig is awake on, on its screen: it shoots him on the way to it. Paramonia's path 9,
    // the well of 427,317 with the Slig of 583 that turns to and fro there, eleven deaths: "chant to take over the Slig in the
    // background. Use him to kill the other Slig on the right then destroy him ... then hop in the well".)
    if (nav.Input().mIsAe || (e.mKind != EdgeKind::eLift && e.mKind != EdgeKind::eWell))
    {
        return false;
    }
    const NavNode& from = nav.Nodes()[e.mFrom];
    const NavNode& to = e.mKind == EdgeKind::eWell ? from : nav.Nodes()[e.mTo];
    const s32 y1 = std::min(from.mY, to.mY) - 10;
    const s32 y2 = std::max(from.mY, to.mY) + 10;
    bool any = false;
    for (const Entity& slig : world.mEntities)
    {
        if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mState == 1 || slig.mSwitch > 1 || slig.mHalf != from.mHalf || world.mFleechKilled.count(slig.mId) != 0)
        {
            continue;
        }
        const s32 sx = slig.mLive ? slig.mLiveX : slig.CentreX();
        const s32 sy = slig.mLive ? slig.mLiveY : slig.mY2;
        if (sy < y1 || sy > y2 || std::abs(sx - from.mX) > 250 || nav.CameraOf(sx, sy - 5) != nav.CameraOf(from.mX, sy - 5))
        {
            continue;
        }
        bool taken = false;
        for (const SligAt& live : world.mSligs)
        {
            taken = taken || (live.mId == slig.mId && (live.mPossessed || live.mAsleep));
        }
        if (taken)
        {
            continue;
        }
        any = true;
        if (sligs)
        {
            sligs->push_back(slig.mId);
        }
    }
    return any;
}

bool Domain::FallOntoGreeters(const NavGraph& nav, const World& world, const NavEdge& e)
{
    if (e.mKind != EdgeKind::eFall)
    {
        return false;
    }
    const NavNode& from = nav.Nodes()[e.mFrom];
    const NavNode& to = nav.Nodes()[e.mTo];
    if (to.mY <= from.mY + 30)
    {
        return false;
    }
    bool hoist = false;
    for (s32 k = 0; k < from.mEdgeCount; k++)
    {
        const NavEdge& h = nav.Edges()[from.mFirstEdge + k];
        hoist = hoist || (h.mKind == EdgeKind::eHoistDown && nav.Nodes()[h.mTo].mLine == to.mLine);
    }
    if (!hoist)
    {
        return false;
    }
    for (const Entity& g : world.mEntities)
    {
        if (g.mKind == EntityKind::eGreeter && !g.mGone && g.mLive && g.mHalf == to.mHalf && std::abs(g.mLiveY - to.mY) <= 30 && std::abs(g.mLiveX - to.mX) <= 200 &&
            nav.CameraOf(g.mLiveX, g.mLiveY - 5) == nav.CameraOf(to.mX, to.mY - 5))
        {
            return true;
        }
    }
    return false;
}

bool Domain::HopOntoSligsLedge(const NavGraph& nav, const World& world, const NavEdge& e)
{
    if (e.mKind != EdgeKind::eHop || e.mHung)
    {
        return false;
    }
    const NavNode& from = nav.Nodes()[e.mFrom];
    const NavNode& to = nav.Nodes()[e.mTo];
    if (std::abs(to.mY - from.mY) > 10 || to.mHidden || to.mHiddenStill)
    {
        return false;
    }
    // (the hop to hang may be off the next cell along: off the end of the shadow)
    bool hang = false;
    const s32 cell = NavGraph::GridStep(from.mHalf);
    for (s32 step = -2; step <= 2 && !hang; step++)
    {
        const s32 n = nav.NodeAt(from.mX + step * cell, from.mY, from.mHalf, 8);
        if (n < 0 || nav.Nodes()[n].mLine != from.mLine)
        {
            continue;
        }
        const NavNode& at = nav.Nodes()[n];
        for (s32 k = 0; k < at.mEdgeCount; k++)
        {
            const NavEdge& h = nav.Edges()[at.mFirstEdge + k];
            hang = hang || (h.mKind == EdgeKind::eHop && h.mHung && std::abs(nav.Nodes()[h.mTo].mX - to.mX) <= 50 && nav.Nodes()[h.mTo].mY > to.mY + 30);
        }
    }
    if (!hang)
    {
        return false;
    }
    for (const SligAt& s : world.mSligs)
    {
        if (!s.mAsleep && !s.mPossessed && s.mHalf == to.mHalf && std::abs(s.mY - to.mY) <= 10 && std::abs(s.mX - to.mX) <= 250 && nav.CameraOf(s.mX, s.mY - 5) == nav.CameraOf(to.mX, to.mY - 5))
        {
            return true;
        }
    }
    return false;
}

// AO: how far from a Slig asleep a noise wakes it (its TLV's noise wake-up distance, in cells; 0 for one not known)
static s32 AoSleeperWakeX(const World& world, u32 id, bool half)
{
    for (std::size_t k = 0; id != 0 && k < world.mEntities.size() && k < world.mTlvs.size(); k++)
    {
        // (only a Slig's own TLV has the distance: a spawner's Slig is an eSlig entity too, made from a SligSpawner TLV)
        if (world.mEntities[k].mKind == EntityKind::eSlig && world.mEntities[k].mId == id && world.mTlvs[k] && static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mTlvType == ReliveTypes::eSlig)
        {
            return static_cast<const relive::Path_Slig*>(world.mTlvs[k])->mNoiseWakeUpDistance * NavGraph::GridStep(half);
        }
    }
    return 0;
}

bool Domain::FacesEdgeAsPlaced(const NavGraph& nav, const World& world, const NavEdge& e, u32 sligId)
{
    const NavNode& from = nav.Nodes()[e.mFrom];
    const NavNode& to = nav.Nodes()[e.mTo];
    if (nav.Input().mIsAe || nav.CameraOf(to.mX, to.mY - 5) == nav.CameraOf(from.mX, from.mY - 5))
    {
        return false;
    }
    for (const Entity& ent : world.mEntities)
    {
        // (of the map, awake as it is put there: not a spawner's, which is made where it is let out, nor one asleep)
        if (ent.mKind != EntityKind::eSlig || ent.mId != sligId || ent.mGone || ent.mSwitch > 1 || ent.mState == 1 || ent.mHalf != to.mHalf)
        {
            continue;
        }
        // (one that comes after him off its screen once it has seen him is lured by just that walk, Lure Slig: Paramonian Temple's
        // path 1, Slig#3001 from 1639 to 2288)
        if (ent.mInputs[1] == 1)
        {
            return false;
        }
        const s32 x = ent.CentreX();
        return nav.CameraOf(x, ent.mY2 - 5) == nav.CameraOf(to.mX, to.mY - 5) && (to.mX < x) == (ent.mOp == 1);
    }
    return false;
}

bool Domain::HoistsUpBySlig(const NavGraph& nav, const World& world, const NavEdge& e, std::vector<u32>* sligs)
{
    // (the Rupture Farms return's path 16: up from the boom machine's floor of 1174 at 3562 onto the floor of 795 with Slig#9010
    // at 3462 facing it, shot as he stood up, 18 times over)
    const NavNode& to = nav.Nodes()[e.mTo];
    if (nav.Input().mIsAe || e.mKind != EdgeKind::eHoistUp || to.mHidden || to.mHiddenStill)
    {
        return false;
    }
    const s32 scale = to.mHalf ? 2 : 1;
    const s32 toCam = nav.CameraOf(to.mX, to.mY - 5);
    const bool across = nav.CameraOf(nav.Nodes()[e.mFrom].mX, nav.Nodes()[e.mFrom].mY - 5) != toCam;
    std::vector<SligAt> all;
    for (const Entity& ent : across ? world.mEntities : NoneOf<Entity>())
    {
        if (ent.mKind == EntityKind::eSlig && !ent.mGone && !ent.mLive && ent.mSwitch <= 1 && ent.mState != 1 && world.mFleechKilled.count(ent.mId) == 0)
        {
            SligAt at;
            at.mX = ent.CentreX();
            at.mY = ent.mY2;
            at.mHalf = ent.mHalf;
            at.mFacingLeft = ent.mOp == 1;
            at.mId = ent.mId;
            all.push_back(at);
        }
    }
    bool any = false;
    for (const SligAt& slig : all)
    {
        if (!slig.mPossessed && !slig.mAsleep && slig.mHalf == to.mHalf && std::abs(slig.mY - to.mY) * scale <= 30 && std::abs(slig.mX - to.mX) * scale <= 400 && slig.mX != to.mX &&
            slig.mFacingLeft == (to.mX < slig.mX) && nav.CameraOf(slig.mX, slig.mY - 5) == toCam && !WallBetween(nav, slig.mX, to.mX, to.mY, to.mHalf))
        {
            any = true;
            if (sligs && slig.mId != 0)
            {
                sligs->push_back(slig.mId);
            }
        }
    }
    return any;
}

bool Domain::FacesLandingBelowAsPlaced(const NavGraph& nav, const World& world, const NavEdge& e, u32 slig)
{
    const NavNode& from = nav.Nodes()[e.mFrom];
    const NavNode& to = nav.Nodes()[e.mTo];
    const Entity* ent = world.Find(slig);
    if (!ent || ent->mKind != EntityKind::eSlig || ent->mGone || ent->mSwitch > 1 || ent->mState == 1)
    {
        return false;
    }
    return nav.CameraOf(ent->CentreX(), ent->mY2 - 5) != nav.CameraOf(from.mX, from.mY - 5) && nav.CameraOf(ent->CentreX(), ent->mY2 - 5) == nav.CameraOf(to.mX, to.mY - 5) &&
           (ent->mOp == 1) == (to.mX < ent->CentreX());
}

bool Domain::LandsBySlig(const NavGraph& nav, const World& world, const NavEdge& e, std::vector<u32>* sligs, bool overEdge)
{
    const NavNode& from = nav.Nodes()[e.mFrom];
    const NavNode& to = nav.Nodes()[e.mTo];
    // (AO: or in over a screen's edge, which shows him the Slig no sooner than it sees him. The Rupture Farms return's
    // path 4: in at 1264,317 in front of the Slig of 1513 that stands at its beat's end facing him across the lift,
    // shot at 1374 three hundred times. "Possess him then go right and kill both the Sligs in this room.")
    const bool edge = overEdge && !nav.Input().mIsAe && e.mKind == EdgeKind::eWalk && std::abs(to.mX - from.mX) > 3 * NavGraph::GridStep(to.mHalf) &&
                      nav.CameraOf(to.mX, to.mY - 5) != nav.CameraOf(from.mX, from.mY - 5);
    // (hung from the end of its floor he is not seen: GoToTask::Sentry; hidden stood still where he lands is enough:
    // he stands. Zulag 9, out of the well at 412,460.)
    if (to.mHidden || to.mHiddenStill || e.mHung || (!edge && std::abs(to.mY - from.mY) * (to.mHalf ? 2 : 1) <= 30) ||
        (e.mKind != EdgeKind::eFall && e.mKind != EdgeKind::eHop && e.mKind != EdgeKind::eHoistDown && e.mKind != EdgeKind::eWell && !edge))
    {
        return false;
    }
    const s32 scale = to.mHalf ? 2 : 1;
    // (one not seen yet, its screen not loaded, is where and how the map starts it)
    std::vector<SligAt> all = world.mSligs;
    for (const Entity& ent : world.mEntities)
    {
        // (not a spawner's: there is none there until its switch makes one, and that one is live)
        if (ent.mKind != EntityKind::eSlig || ent.mGone || ent.mLive || ent.mSwitch > 1)
        {
            continue;
        }
        bool seen = false;
        for (const SligAt& live : world.mSligs)
        {
            seen = seen || (live.mHalf == ent.mHalf && std::abs(live.mY - ent.mY2) <= 45 && std::abs(live.mX - ent.CentreX()) < 400);
        }
        if (!seen)
        {
            SligAt at;
            at.mX = ent.CentreX();
            at.mY = ent.mY2;
            at.mHalf = ent.mHalf;
            at.mAsleep = ent.mState == 1;
            at.mFacingLeft = ent.mOp == 1;
            at.mSeen = false;
            at.mId = ent.mId;
            all.push_back(at);
        }
    }
    bool any = false;
    for (const SligAt& slig : all)
    {
        // (AO: one asleep wakes at the noise of a hop that comes down by it (Abe::Motion_30_HopMid's kEventNoise; a fall's landing
        // makes none), heard within its TLV's noise wake-up distance while its screen is the one shown (Slig::Brain_Sleeping), and
        // is then awake right by him. Rupture Farms' path 20: off the lift's top onto 615,715 by the Slig asleep at 590, it woke
        // and shot him; the guide kills it first, "toss a grenade down to the right to kill the Slig".)
        if (slig.mAsleep && !slig.mPossessed && !edge && !nav.Input().mIsAe && e.mKind == EdgeKind::eHop && slig.mHalf == to.mHalf &&
            std::abs(slig.mY - to.mY) * scale <= 30 && nav.CameraOf(slig.mX, slig.mY - 5) == nav.CameraOf(to.mX, to.mY - 5) &&
            std::abs(slig.mX - to.mX) <= AoSleeperWakeX(world, slig.mId, to.mHalf))
        {
            any = true;
            if (sligs)
            {
                sligs->push_back(slig.mId);
            }
            continue;
        }
        if (slig.mPossessed || slig.mAsleep || slig.mHalf != to.mHalf || std::abs(slig.mY - to.mY) * scale > 30)
        {
            continue;
        }
        // (AO: a walk over a screen's edge is not guarded by a Slig whose own beat goes over it, one with a cell on the screen the walk starts
        // from: where it faces there is a moment of its beat, which the BeatWay times. One that stays on the far screen keeps the guard. The
        // Stock Yards' path 2, 2663 to 3312 and the Slig of 2501..3426: the walk was a crossing of its own for 55 frames of every beat, and
        // stood for in the open.)
        if (edge && slig.mBeatMax > slig.mBeatMin)
        {
            const s32 fromCam = nav.CameraOf(from.mX, from.mY - 5);
            bool onScreen = false;
            for (s32 x = slig.mBeatMin; x <= slig.mBeatMax && !onScreen; x += NavGraph::GridStep(slig.mHalf))
            {
                onScreen = nav.CameraOf(x, slig.mY - 5) == fromCam;
            }
            if (onScreen)
            {
                continue;
            }
        }
        // (a hop down beside one that looks one way and the other is timed to its turn where it is made, GoToTask:
        // which way it looks now is no matter here, and a way that is there or not by that has him walk to and fro
        // between two ways)
        if (e.mKind == EdgeKind::eHop && nav.Input().mIsAe)
        {
            continue;
        }
        // (one turning round faces the way it turns to: Motion_5_TurnAroundStanding in both games. AO's Monsaic Lines'
        // path 1: off the ledge at 9731 behind the Slig at 9681 as it turned, and it shot him as he landed.)
        const bool facesLeft = slig.mMotion == 5 ? !slig.mFacingLeft : slig.mFacingLeft;
        const bool sees = edge ? nav.CameraOf(slig.mX, slig.mY - 5) == nav.CameraOf(to.mX, to.mY - 5) && !WallBetween(nav, slig.mX, to.mX, to.mY, to.mHalf)
                               : std::abs(slig.mX - to.mX) * scale < 250;
        // (AO, saving them: one that never turned in the wait for it, GoToTask, is taken to face the landing whichever way it
        // looks at the moment: it turns now and then, and the plan was the plain way down again each time)
        if (sees && ((to.mX < slig.mX) == facesLeft || world.mSligNeverTurns.count(slig.mId) != 0))
        {
            any = true;
            if (sligs)
            {
                sligs->push_back(slig.mId);
            }
        }
    }
    return any;
}

bool Domain::SligLandsOffLedgeEnd(const NavGraph& nav, const NavEdge& e)
{
    if (e.mKind != EdgeKind::eHoistDown)
    {
        return false;
    }
    const s32 dir = NavGraph::FloorEndsBy(nav, e.mFrom);
    if (dir == 0)
    {
        return false;
    }
    const NavNode& from = nav.Nodes()[static_cast<std::size_t>(e.mFrom)];
    const NavNode& to = nav.Nodes()[static_cast<std::size_t>(e.mTo)];
    const s32 cell = NavGraph::GridStep(from.mHalf);
    if (WallBetween(nav, from.mX, from.mX + dir * (2 * cell + 1), to.mY, from.mHalf) || WallBetween(nav, from.mX, from.mX + dir * (2 * cell + 1), from.mY, from.mHalf))
    {
        return true;
    }
    for (s32 k = 1; k <= 2; k++)
    {
        const s32 under = nav.NodeAt(to.mX + dir * k * cell, to.mY, to.mHalf, 8);
        if (under < 0 || nav.Nodes()[static_cast<std::size_t>(under)].mLine != to.mLine)
        {
            return false;
        }
    }
    return true;
}

bool Domain::LandsByDoves(const NavGraph& nav, const World& world, const NavEdge& e)
{
    if (nav.Input().mIsAe || e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eLift)
    {
        return false;
    }
    // (only while a Mudokon is left to bring to a portal: with none, the doves scared off cost nothing. The Stock Yards' return,
    // path 3: the running jump over the mines to 4636 by the portal of 4660 made dear with no Mudokon there, he spent path 2's
    // rock on the walk round instead and was stuck there with none.)
    if (!MudokonLeft(world))
    {
        return false;
    }
    const NavNode& to = nav.Nodes()[e.mTo];
    const NavNode& from = nav.Nodes()[e.mFrom];
    for (const Entity& portal : world.mEntities)
    {
        if (portal.mKind != EntityKind::eBirdPortal || portal.mGone || portal.mHalf != to.mHalf || !AoDovesScared(to.mX, to.mY, portal.mX1, portal.mY2, to.mHalf) ||
            AoDovesScared(from.mX, from.mY, portal.mX1, portal.mY2, from.mHalf))
        {
            continue;
        }
        // (only where no walk from there goes off the portal's screen, past no live mine: off it and back along the floor
        // brings the doves back without coming down by them again. The Stock Yards' path 2: the fall off 5660,694 to 5710,796
        // by the portal of #8015, walked off and back from.)
        const s32 cam = nav.CameraOf(portal.mX1, portal.mY2 - 5);
        std::vector<s32> open{e.mTo};
        std::set<s32> seen{e.mTo};
        bool off = false;
        while (!open.empty() && !off)
        {
            const s32 n = open.back();
            open.pop_back();
            const NavNode& c = nav.Nodes()[static_cast<std::size_t>(n)];
            off = nav.CameraOf(c.mX, c.mY - 5) != cam;
            for (s32 k = 0; k < c.mEdgeCount; k++)
            {
                const NavEdge& w = nav.Edges()[static_cast<std::size_t>(c.mFirstEdge + k)];
                const NavNode& next = nav.Nodes()[static_cast<std::size_t>(w.mTo)];
                const bool mine = next.mHazard && !(next.mClear >= 0 && world.Switch(nav.Input().mFeatures[static_cast<std::size_t>(next.mClear)].mSwitch) != 0);
                if (w.mKind == EdgeKind::eWalk && !mine && seen.insert(w.mTo).second)
                {
                    open.push_back(w.mTo);
                }
            }
        }
        if (!off)
        {
            return true;
        }
    }
    return false;
}

// How a Slig is walked off a ledge's end where a hoist goes down (SligLandsOffLedgeEnd): it comes down two cells out from the
// hoist's bottom at a walk, not on it, and three at a run (Slig::MoveOnLine keeps its speed as it falls, a quarter of a cell
// a frame running against a ninth walking). 0: walked off; 1: run off, a live mine where it would land walking and none where
// it lands running; -1: neither. (The Rupture Farms return's path 16: off 3562,1174 at a walk it came down at 3512 on the
// mine of 3501..3525, which killed it and Mudokon#10005 at 3462. The guide: "Have him drop down then drop down again until he
// is on the floor with two other Sligs".)
s32 Domain::SligOffLedgeEnd(const NavGraph& nav, const World& world, const NavEdge& e)
{
    if (e.mKind != EdgeKind::eHoistDown)
    {
        return 0;
    }
    const NavNode& onto = nav.Nodes()[static_cast<std::size_t>(e.mTo)];
    const s32 dir = NavGraph::FloorEndsBy(nav, e.mFrom);
    const s32 cell = NavGraph::GridStep(onto.mHalf);
    const auto mineAt = [&nav, &world, &onto, dir, cell](s32 k, bool& floor)
    {
        const s32 under = nav.NodeAt(onto.mX + dir * k * cell, onto.mY, onto.mHalf, 8);
        floor = under >= 0 && nav.Nodes()[static_cast<std::size_t>(under)].mLine == onto.mLine;
        if (!floor)
        {
            return false;
        }
        const NavNode& n = nav.Nodes()[static_cast<std::size_t>(under)];
        return n.mHazard && !(n.mClear >= 0 && world.Switch(nav.Input().mFeatures[static_cast<std::size_t>(n.mClear)].mSwitch) != 0);
    };
    bool floor = false;
    bool walkMine = false;
    for (s32 k = 1; k <= 2; k++)
    {
        walkMine = walkMine || mineAt(k, floor);
    }
    if (!walkMine)
    {
        return 0;
    }
    // (run off: over the cells it walks onto, down three out; the floor goes on there, with no wall in between to stop it)
    const NavNode& from = nav.Nodes()[static_cast<std::size_t>(e.mFrom)];
    if (WallBetween(nav, from.mX, from.mX + dir * (4 * cell + 1), onto.mY, from.mHalf) || WallBetween(nav, from.mX, from.mX + dir * (4 * cell + 1), from.mY, from.mHalf))
    {
        return -1;
    }
    for (s32 k = 3; k <= 4; k++)
    {
        if (mineAt(k, floor) || !floor)
        {
            return -1;
        }
    }
    return 1;
}

NavGraph::EdgeCost Domain::SligWays(const NavGraph& nav, const World& world, bool liveLifts)
{
    // (along floors, on lifts and down off ends: a Slig neither hops nor climbs. Not down onto a lift's stop: the lift is
    // ridden, and where it is the floor goes on onto it. Scrabania's path 7, off 6509,1179 onto the stop of 1259 under
    // the lift that stood at 1179 beside it.)
    // (and onto a lift's stop, or off one on it, only where the lift is: walked onto where it isn't, it goes down the shaft.
    // The same lift's 1259 stop, the lift up at 1179.)
    return [&nav, &world, liveLifts](const NavEdge& e) -> s32
    {
        // (nor off the side of a lift's platform where the lift goes on down: ridden down, not dropped off. Off 6584,1179 it
        // came down by the lift's stop at 1259 with the lift still up. Off its bottom stop, as ever.)
        bool lower = false;
        const NavNode& at = nav.Nodes()[e.mFrom];
        if (e.mKind == EdgeKind::eFall && at.mLiftStop >= 0)
        {
            const NavFeature& stop = nav.Input().mFeatures[static_cast<std::size_t>(at.mLiftStop)];
            for (const NavFeature& other : nav.Input().mFeatures)
            {
                lower = lower || (other.mKind == FeatureKind::eLiftStop && other.mB == stop.mB && other.mY1 > stop.mY1 + 20);
            }
        }
        // (AO, saving them: or off a ledge's end where he lets himself down: a hoist down whose top cell is the last of its
        // floor that way. Walked off it, the Slig comes down on the floor the hoist lands on, along the wall if there is
        // one a cell out. The Stock Yards' path 2: off 5649,317 between it and the pillar of 5624 onto 5604..5672,694,
        // where a fall edge has no cell to land on; "fall off the ledge to the right then again to the left".)
        // (and only where it comes down on that floor: walked off, it lands two cells out from the end, SligLandsOffLedgeEnd)
        const bool ledgeEnd = !nav.Input().mIsAe && nav.Input().mSaves && SligLandsOffLedgeEnd(nav, e);
        const bool ways = e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eLift || (e.mKind == EdgeKind::eFall && nav.Nodes()[e.mTo].mLiftStop < 0 && !lower) || ledgeEnd;
        // (a hazard gone for good is no bar: Scrabania's path 8, the mines the ring has blown up)
        const NavNode& onto = nav.Nodes()[e.mTo];
        const bool hazard = (onto.mHazard && !(onto.mClear >= 0 && world.Switch(nav.Input().mFeatures[static_cast<std::size_t>(onto.mClear)].mSwitch) != 0)) ||
                            (ledgeEnd && SligOffLedgeEnd(nav, world, e) < 0);
        // (AO: nor down through a trap door that is shut: it walks on over it. The Rupture Farms return's path 15, the Slig taken
        // over at 7555,315 sent down through the shut trap door of 7619..7643 to the lever under it, 2600 frames paced on it)
        s32 sw = 0;
        s32 value = 0;
        const bool shutTrap = !nav.Input().mIsAe && e.mKind == EdgeKind::eFall && e.mFeature >= 0 &&
                              nav.Input().mFeatures[static_cast<std::size_t>(e.mFeature)].mKind == FeatureKind::eTrapDoor && nav.Condition(e, &sw, &value) && world.Switch(sw) != value;
        if (!ways || shutTrap || nav.Nodes()[e.mFrom].mRide || onto.mRide || hazard || (liveLifts && OntoLiftAway(nav, world, e)))
        {
            return -1;
        }
        const s32 stop = nav.Nodes()[e.mFrom].mLiftStop;
        if (liveLifts && e.mKind == EdgeKind::eLift && stop >= 0)
        {
            const NavFeature& f = nav.Input().mFeatures[static_cast<std::size_t>(stop)];
            if (!world.LiftAtStop(f.mX1, f.mX2, nav.Nodes()[e.mFrom].mY, f.mA != 0))
            {
                return -1;
            }
        }
        return e.mCost;
    };
}

NavGraph::EdgeCost Domain::SligWaysOnto(const NavGraph& nav, const World& world, s32 mineNode)
{
    const NavGraph::EdgeCost base = SligWays(nav, world, true);
    return [&nav, base, mineNode](const NavEdge& e) -> s32
    {
        if (e.mTo == mineNode && e.mFrom != mineNode && (e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eFall) && !nav.Nodes()[e.mFrom].mRide)
        {
            return e.mCost;
        }
        return e.mFrom == mineNode ? -1 : base(e);
    };
}

NavGraph::EdgeCost Domain::SligWaysPastWalls(const NavGraph& nav, const World& world, bool liveLifts, s32 openSwitch)
{
    // (AO: an electric wall that is on kills it, and the plain way doesn't know walls. The Rupture Farms return's path 11: sent
    // to the lever of 113 first, past the wall of 114 at 2338 that the other lever turns off, it was burnt there.)
    const NavGraph::EdgeCost base = SligWays(nav, world, liveLifts);
    return [&nav, &world, base, openSwitch](const NavEdge& e) -> s32
    {
        s32 sw = 0;
        s32 value = 0;
        if (!nav.Input().mIsAe && nav.BeamOf(e) >= 0 && nav.Condition(e, &sw, &value) && sw != openSwitch && world.Switch(sw) != value)
        {
            return -1;
        }
        return base(e);
    };
}

std::vector<Domain::SleeperMine> Domain::SleeperMines(const World& world)
{
    std::vector<SleeperMine> out;
    for (const Entity& slig : world.mEntities)
    {
        // (a Slig of the map, that starts asleep: mInputs[2] its wake distance in cells, mInputs[3] its wait to shoot)
        if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mSwitch > 1 || slig.mState != 1 || slig.mInputs[2] <= 0 || slig.mInputs[3] >= World::kOutrunDelay)
        {
            continue;
        }
        const s32 scale = slig.mHalf ? 2 : 1;
        const s32 wake = slig.mInputs[2] * NavGraph::GridStep(slig.mHalf);
        for (const Entity& mine : world.mEntities)
        {
            if (mine.mKind != EntityKind::eMine || mine.mGone || mine.mHalf != slig.mHalf || std::abs(mine.mY2 - slig.mY2) * scale > 30 || std::abs(mine.CentreX() - slig.CentreX()) > wake)
            {
                continue;
            }
            SleeperMine at;
            at.mSlig = slig.mId;
            at.mMine = mine.mId;
            at.mBlastKills = std::abs(mine.CentreX() - slig.CentreX()) * scale <= ThrowArc::kBlastX;
            at.mFloorY = slig.mY2;
            at.mX1 = slig.CentreX() - wake;
            at.mX2 = slig.CentreX() + wake;
            at.mHalf = slig.mHalf;
            out.push_back(at);
        }
    }
    return out;
}

} // namespace BotAe
