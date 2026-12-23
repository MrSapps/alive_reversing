#include "../../Bot.hpp"
#include "../../OpenPiece.hpp"
#include "../../BeatWay.hpp"
#include <array>
#include <cctype>
#include "../../ThrowArc.hpp"
#include "../../../BaseMap.hpp"
#include "../../../GameType.hpp"
#include "../../../logger.hpp"
#include "../../../../AliveLibAE/Input.hpp"
#include <cstdio>
#include "../../Moves/GoTo.hpp"
#include "../../Run/BotHelpers.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"

#include "EdgeRules.hpp"
#include <cassert>

namespace Bot {

// ----------------------------------------------------------------------------------------------------------------------
// WaysThatAreRuledOutAtOnce: Ways that are banned, or that a jump or a drop makes too risky, before anything else is asked.

// A way that was banned (it killed him, or led nowhere) is refused.
inline std::optional<s32> EdgeRules::RefuseAWayThatIsBanned(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& refused = ask.mSituation.mRefused;
    const s32& idx = ask.mIndex;

    if (know->mBannedEdges.count(idx))
    {
        *refused = __LINE__;
        return -1;
    }
    return std::nullopt;
}

// AO: a running jump that catches a rim is taken only where the plain jump to that cell lands by a Slig.
inline std::optional<s32> EdgeRules::RefuseARunningJumpToACatchWhereThePlainJumpDoes(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& world = ask.mSituation.mWorld;
    const auto& refused = ask.mSituation.mRefused;

    // AO: a running jump that catches a rim only where the plain jump to that cell lands by a Slig, before the rules below that
    // make a way cheap or dear for what is after him (they overrode a price once and left c122 stuck)
    if (!GoToTask::CatchingRunJumpWanted(know->mNav, *world, e))
    {
        *refused = __LINE__;
        return -1;
    }
    return std::nullopt;
}

// AE, saving Mudokons: up a hoist out of a shadow that a Slig walking its beat turns round near is dear (+6000).
inline std::optional<s32> EdgeRules::MakeAClimbOutOfAShadowDearWhereASligsBeatEnds(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& world = ask.mSituation.mWorld;
    const auto& savesAe = ask.mSituation.mSavesAe;

    // AE, saving Mudokons: a running jump up to a ledge whose run-up goes along a floor awake Sligs walk, out in
    // the open on their screen for two cells or more (one, up onto the screen of a bird portal): not taken. The run
    // is heard and seen; the way is from shadow to shadow behind their backs and up from the last one (GoToTask). FeeCo's path 1, Secret 18: from the shadow
    // at 2362,980 run along under the three Sligs to the ledge at 2737,920, shot every time; "sneak to the next
    // box when the way is clear ... sneak to the shadow under the ledge and climb up". From 2637, a cell of run-up
    // by the Slig at 2662: up, but it had shot, and a shot scares a portal's doves off (BirdPortal::VUpdate), so
    // the Mudokons were chanted for in vain. (The way back out is such a jump, from the middle box's shadow at
    // 2462: "quickly run, jump and hoist to safety while all of the Sligs' backs are turned".)
    // And up a hoist out of a shadow that a Slig's beat ends within a cell and a half of: dear. Waited for there, the
    // Slig comes up to him (the left box's shadow at 2362,980, the beat's end at 2387: 42 deaths). Dearer than the
    // jump from the middle box with the orb's 4000 on it.
    if (savesAe && e.mKind == EdgeKind::eHoistUp && !world->mInvisible && Bot::BeatEndsBy(know->mNav, *world, e.mFrom))
    {
        return e.mCost + 6000;
    }
    return std::nullopt;
}

// AE, saving Mudokons: a running jump up to a ledge whose run-up is in the open along a floor awake Sligs walk is
// refused.
inline std::optional<s32> EdgeRules::RefuseARunningJumpUpOverTheOpenFloorOfAwakeSligs(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const s32& idx = ask.mIndex;
    const auto& know = ask.mSituation.mKnow;
    const auto& world = ask.mSituation.mWorld;
    const auto& refused = ask.mSituation.mRefused;
    const auto& savesAe = ask.mSituation.mSavesAe;

    if (savesAe && e.mKind == EdgeKind::eRunJump && know->mNav.Nodes()[e.mTo].mY < know->mNav.Nodes()[e.mFrom].mY - 20 && !world->mInvisible && ask.mSpans.OpenRun(idx, ask.mAwakeSligs) >= (Bot::OntoDovesScreen(know->mNav, *world, e.mTo) ? 1 : 2))
    {
        *refused = __LINE__;
        return -1;
    }
    return std::nullopt;
}

// A fall down to within three cells of a bird portal that is not open (it scares its doves) is refused.
inline std::optional<s32> EdgeRules::RefuseAFallThatScaresABirdPortalsDoves(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& world = ask.mSituation.mWorld;
    const auto& refused = ask.mSituation.mRefused;

    // (AO: no fall down to within three cells of a bird portal of his that isn't open, Bot::FallScaresPortal)
    if (Bot::FallScaresPortal(know->mNav, *world, e, &know->mDovesLet))
    {
        *refused = __LINE__;
        return -1;
    }
    return std::nullopt;
}

// AE, saving Mudokons: a hop over a scrap of floor is refused while there are Mudokons on the floor it lands on.
inline std::optional<s32> EdgeRules::RefuseAHopOverAScrapOfFloorBeforeItsMudokonsAreSaved(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& world = ask.mSituation.mWorld;
    const auto& refused = ask.mSituation.mRefused;
    const auto& savesAe = ask.mSituation.mSavesAe;

    // (AE, saving them: a hop over a scrap of floor, NavEdge::mOverScrap, only once the Mudokons of the floor it lands on are
    // saved: before, they are chanted for from above. The Barracks' path 5, Secret 19, off 3137,2180 to 3237,2300 by the
    // pair of 3237: taken to lead them, he waited on the flying mines for the hop, and the moving bomb of their floor's
    // track got one first, every try (bk/runs/b5/b5_v117). Chanted for from 3137, they were saved at once.)
    if (savesAe && e.mOverScrap)
    {
        const NavNode& to = know->mNav.Nodes()[e.mTo];
        for (const Entity& m : world->mEntities)
        {
            if (m.mKind == EntityKind::eMudokon && !m.mGone && m.mHalf == to.mHalf && std::abs((m.mLive ? m.mLiveY : m.mY2) - to.mY) <= 12 && std::abs((m.mLive ? m.mLiveX : m.CentreX()) - to.mX) < 300)
            {
                *refused = __LINE__;
                return -1;
            }
        }
    }
    return std::nullopt;
}

// AO: a way the flying mines leave no time for, while they are about, is refused.
inline std::optional<s32> EdgeRules::RefuseAWayTheFlyingMinesLeaveNoTimeFor(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& world = ask.mSituation.mWorld;
    const auto& refused = ask.mSituation.mRefused;
    const s32& idx = ask.mIndex;

    // (AO: one the flying mines leave no time for, while they are about: Bot::MineBlockEdge)
    const auto mined = know->mMineBlocked.find(idx);
    if (mined != know->mMineBlocked.end())
    {
        for (const u32 id : mined->second)
        {
            const Entity* bomb = world->Find(id);
            if (bomb && world->Switch(bomb->mSwitch) == 0)
            {
                *refused = __LINE__;
                return -1;
            }
        }
    }
    return std::nullopt;
}

// ----------------------------------------------------------------------------------------------------------------------
// OnTheBeastAndOnTheRun: Getting on the beast he rides; a run from Slogs; the ways the plan limits the search to.

// Getting on the beast: refused where it is not to be had, else dearer the farther it has to be called over.
inline std::optional<s32> EdgeRules::PriceGettingOnTheBeast(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& world = ask.mSituation.mWorld;
    const auto& refused = ask.mSituation.mRefused;
    const auto& mountX = ask.mSituation.mMountX;

    if (e.mKind == EdgeKind::eMount)
    {
        if (Domain::MountFrom(know->mNav, *world, e.mFrom) != 0)
        {
            *refused = __LINE__;
            return -1;
        }
        return e.mCost + std::abs(know->mNav.Nodes()[e.mFrom].mX - mountX) * 9 / NavGraph::GridStep(false);
    }
    return std::nullopt;
}

// At a run from Slogs: any running jump to where the jump he was sent to goes is cheap (20).
inline std::optional<s32> EdgeRules::TakeTheJumpToWhereTheFleeingJumpGoes(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& fleeEdge = ask.mSituation.mFleeEdge;

    // (the jump at a hoist a run from a Slog was sent to, MakeSlogFlee: before all that follows, which is for
    // ways taken with time in hand)
    // (any running jump to where that one goes: he is cells on from where it was found by the time it is taken)
    if (fleeEdge >= 0 && e.mKind == EdgeKind::eRunJump && e.mTo == know->mNav.Edges()[fleeEdge].mTo)
    {
        return 20;
    }
    return std::nullopt;
}

// At a run from Slogs: down onto their floor right by one of them is dear (+5000).
inline std::optional<s32> EdgeRules::KeepOffTheFloorOfSlogsHeJustCameUpOff(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& world = ask.mSituation.mWorld;

    // At a run from Slogs: not down onto their floor right by one of them (he has just come up off it), where
    // there is a way down further from them. Bonewerkz' Executive Office: off the platform of 1637 by its far
    // end, "jump over him and keep going", and not back down the hoist he came up.
    if (world->mFleeing && know->mNav.Nodes()[e.mTo].mY > know->mNav.Nodes()[e.mFrom].mY + 20)
    {
        for (const SlogAt& slog : world->mSlogs)
        {
            if ((!slog.mAsleep || slog.mWaking) && std::abs(slog.mY - know->mNav.Nodes()[e.mTo].mY) <= 30 && std::abs(slog.mX - know->mNav.Nodes()[e.mTo].mX) < 150)
            {
                return e.mCost + 5000;
            }
        }
    }
    return std::nullopt;
}

// At a run from Slogs: off the end of a floor a drill is on its way along, the running jump down is cheap (20).
inline std::optional<s32> EdgeRules::MakeTheRunningJumpDownOffAFloorsEndCheapAlongADrill(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& world = ask.mSituation.mWorld;

    // (and at a run from Slogs the running jump off a floor's end down past what is under it is the way down:
    // NavGraph::kRunDownCost)
    // (only off a floor a drill is on its way along: where nothing drives him on, the drop and the hop are the
    // ways down as ever. In Bonewerkz' first boiler he was off the ledge's far end by this jump with the Slogs
    // still alive under it, fifty-three deaths.)
    if (world->mFleeing && e.mKind == EdgeKind::eRunJump && e.mCost == NavGraph::kRunDownCost)
    {
        const NavNode& off = know->mNav.Nodes()[e.mFrom];
        for (const SweepAt& sweep : world->mSweeps)
        {
            if (sweep.mHalf == off.mHalf && sweep.Hits(0, 250, off.mX - 12, off.mY - (off.mHalf ? 30 : 60), off.mX + 12, off.mY))
            {
                return 20;
            }
        }
    }
    return std::nullopt;
}

// When the search is limited to some edges, any other way is refused.
inline std::optional<s32> EdgeRules::RefuseWaysTheSearchWasNotLimitedTo(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& only = ask.mSituation.mOnly;
    const auto& refused = ask.mSituation.mRefused;
    const s32& idx = ask.mIndex;

    if (!only->empty() && !only->count(idx))
    {
        *refused = __LINE__;
        return -1;
    }
    return std::nullopt;
}

// ----------------------------------------------------------------------------------------------------------------------
// UnderSecurityOrbs: Walks and drops onto a screen where a Slig is awake under a security orb.

// AE: through an open gate on a floor Sligs walk under a security orb, to the side its lever is on, is dear (+3000).
inline std::optional<s32> EdgeRules::MakeAWalkThroughAnOpenGateUnderAnOrbDear(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& world = ask.mSituation.mWorld;

    // A jump or a drop that ends on a screen where a Slig is awake under a security orb (it is not
    // to be taken over, and it turns to what it hears): dear, so that the quiet way down into a shadow is
    // the one gone. (FeeCo's Executive Offices: "lower yourself down when the bottom Slig is facing right".
    // Hopped off the ledge, he was shot from the one above as he landed.)
    // Through an open gate on a floor Sligs walk under a security orb, from their side to the side its lever is
    // on: dear (as the plan has it, Domain: the way to that lever is one that comes down beside it)
    if (know->mNav.Input().mIsAe && (e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eRoll) && !world->mInvisible)
    {
        const NavGraph& graph = know->mNav;
        const NavNode& from = graph.Nodes()[e.mFrom];
        const NavNode& to = graph.Nodes()[e.mTo];
        for (const NavFeature& gate : graph.Input().mFeatures)
        {
            if (gate.mKind != FeatureKind::eBarrier || !gate.mSolid || gate.mBeam || gate.mStartClosed || gate.mSwitch <= 1 || gate.mA != 0 || gate.mHalf != from.mHalf || std::abs(gate.mY1 - from.mY) > 10 ||
                std::abs(to.mY - from.mY) > 10 || world->Switch(gate.mSwitch) != 0)
            {
                continue;
            }
            const s32 gx = (gate.mX1 + gate.mX2) / 2;
            if (std::abs(from.mX - gx) > 40)
            {
                continue;
            }
            const s32 cam = graph.CameraOf(gx, from.mY - 5);
            bool orb = false;
            bool sligs = false;
            bool lever = false;
            s32 leverX = 0;
            for (const Entity& en : world->mEntities)
            {
                orb = orb || (en.mKind == EntityKind::eSecurityOrb && !en.mGone && graph.CameraOf(en.mX1, en.mY1) == cam);
                if (en.mKind == EntityKind::eLever && en.mSwitch == gate.mSwitch && std::abs(en.mY2 - from.mY) <= 30)
                {
                    lever = true;
                    leverX = en.CentreX();
                }
            }
            for (const SligAt& sl : world->mSligs)
            {
                sligs = sligs || (!sl.mAsleep && !sl.mPossessed && sl.mHalf == from.mHalf && std::abs(sl.mY - from.mY) <= 30 && graph.CameraOf(sl.mX, sl.mY - 5) == cam);
            }
            if (orb && sligs && lever && (from.mX - gx) * (leverX - gx) <= 0 && (to.mX - gx) * (leverX - gx) > 0)
            {
                return e.mCost + 3000;
            }
        }
    }
    return std::nullopt;
}

// ----------------------------------------------------------------------------------------------------------------------
// JumpsThatWakeOrNeedAFlyingSlig: Running jumps with no stop between, and running jumps that wake a Fleech.

// Running jumps with no stop between are refused unless a flying Slig is about to get him where he stops.
inline std::optional<s32> EdgeRules::RefuseRunningJumpsWithNoStopBetweenWithoutAFlyingSlig(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& world = ask.mSituation.mWorld;
    const auto& refused = ask.mSituation.mRefused;

    // Running jumps with no stop between: only with a flying Slig about, which gets him where he stops
    // (ridden ones are the only way across the floor between them: NavGraph's ride layer)
    if (e.mX2 != 0 && !know->mNav.Nodes()[e.mFrom].mRide)
    {
        bool flier = false;
        const NavNode& at = know->mNav.Nodes()[e.mFrom];
        for (const FlierAt& f : world->mFliers)
        {
            flier = flier || (f.mHalf == at.mHalf && std::abs(f.mY - at.mY) < 220 && std::abs(f.mX - at.mX) < 1000);
        }
        if (!flier)
        {
            *refused = __LINE__;
            return -1;
        }
    }
    return std::nullopt;
}

// A running jump that starts within nine cells of a Fleech asleep, with none awake to get away from, is refused.
inline std::optional<s32> EdgeRules::RefuseARunningJumpThatWakesAFleech(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& world = ask.mSituation.mWorld;
    const auto& refused = ask.mSituation.mRefused;

    // A running jump begun by a Fleech asleep, with none awake on that screen to get away from: no. The run
    // wakes it: a noise within six cells of it, on the screen shown (Fleech::IncreaseAnger). Measured from where
    // the jump starts, with its run-up: three cells more. (Necrum's path 6: the jumps up to the levers'
    // ledges, new with the stand jumps, woke the one that hangs at 912 in the second room, a cell from the
    // run-up, and had him bitten at the levers of the third: 9 deaths where there were 2. One awake behind a
    // shut door, on another screen, is nothing to run from. The Scrab trial's jump over the pit at 1562,840
    // starts 275 from the one asleep at 1837 and is left alone.)
    if (e.mKind == EdgeKind::eRunJump && !world->mFleechesAsleep.empty() && !world->mInvisible)
    {
        const NavNode& a = know->mNav.Nodes()[e.mFrom];
        const s32 cam = know->mNav.CameraOf(a.mX, a.mY - 5);
        const s32 near = NavGraph::GridStep(a.mHalf) * 9;
        bool asleep = false;
        bool awake = false;
        for (const RockAt& f : world->mFleechesAsleep)
        {
            asleep = asleep || (f.mHalf == a.mHalf && know->mNav.CameraOf(f.mX, f.mY - 5) == cam && std::abs(f.mX - a.mX) < near);
        }
        for (const RockAt& f : world->mFleechesAwake)
        {
            awake = awake || (f.mHalf == a.mHalf && know->mNav.CameraOf(f.mX, f.mY - 5) == cam);
        }
        if (asleep && !awake)
        {
            *refused = __LINE__;
            return -1;
        }
    }
    return std::nullopt;
}

// ----------------------------------------------------------------------------------------------------------------------
// WaysThatAreShutNow: Ways that a switch, a mine or a trap door shuts for now.

// A way whose switch is not as it needs to be is refused (dear, where Sligs walk it in pairs), unless it turns over
// by itself or a lift is there.
inline std::optional<s32> EdgeRules::RefuseAWayThatIsShutNow(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& world = ask.mSituation.mWorld;
    const auto& dangerLet = ask.mSituation.mDangerLet;
    const auto& cycling = ask.mSituation.mCycling;
    const auto& refused = ask.mSituation.mRefused;
    const auto& sligPairs = ask.mSituation.mSligPairs;
    const auto& callLifts = ask.mSituation.mCallLifts;
    const auto& savesAe = ask.mSituation.mSavesAe;
    s32& condSwitch = ask.mCondSwitch;
    s32& condValue = ask.mCondValue;

    // Shut now
    const auto liftThere = [know, world, &e, &condSwitch]()
    {
        const NavNode& to = know->mNav.Nodes()[e.mTo];
        if (to.mLiftStop < 0 || know->mNav.Nodes()[e.mFrom].mLiftStop >= 0)
        {
            return false;
        }
        const NavFeature& stop = know->mNav.Input().mFeatures[to.mLiftStop];
        return stop.mSwitch == condSwitch && world->LiftAtStop(stop.mX1, stop.mX2, to.mY, stop.mA != 0);
    };
    // (AE, saving them: nor where the lift is at that stop now, whatever its mover's switch says: ridden there with the
    // switch as it was. Bonewerkz' path 3, lift 6 ridden down to 379 with sw5 off: the walk off it and back taken for
    // shut, and the runjump over its shaft for refused with it there, the way left cut off both ways.)
    if (know->mNav.Condition(e, &condSwitch, &condValue) && world->Switch(condSwitch) != condValue && !(condSwitch == dangerLet && dangerLet != 0) && cycling.count(condSwitch) == 0 &&
        !world->RingClears(condSwitch, condValue) && !(condValue == 1 && world->GoingFrom(condSwitch) > 1 && world->Switch(world->GoingFrom(condSwitch), true) != 0) && !((callLifts || savesAe) && liftThere()) &&
        !Domain::PackCornerLifts(know->mNav, *world, e, condSwitch))
    {
        if (condValue == 1 && sligPairs.count(condSwitch) != 0)
        {
            return e.mCost + Domain::kSligPairWalkCost;
        }
        *refused = __LINE__;
        return -1;
    }
    return std::nullopt;
}

// AO: a way into a mine that is still there, where the beam of an electric wall reaches its cell, is refused.
inline std::optional<s32> EdgeRules::RefuseAWayIntoAMineThatIsStillThere(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& world = ask.mSituation.mWorld;
    const auto& refused = ask.mSituation.mRefused;
    s32& condSwitch = ask.mCondSwitch;

    // (AO: nor into a mine that is still there where the condition is an electric wall's beam that reaches its cell
    // too, as Domain has it: the Boardroom's camera 4, the mine of 1527..1551 by the wall at 1552)
    if (!know->mNav.Input().mIsAe && e.mFence >= 0 && e.mClear >= 0)
    {
        const NavFeature& mine = know->mNav.Input().mFeatures[e.mClear];
        // (not a moving bomb set going off its place for good, as above for one that is the condition itself: Zulag 3's
        // Door #2, path 5, #1006 off the far ledge by the wall at 580 once the lever of 329 is pulled)
        if (mine.mKind == FeatureKind::eHazard && mine.mSwitch != condSwitch && world->Switch(mine.mSwitch) == 0 &&
            !(world->GoingFrom(mine.mSwitch) > 1 && world->Switch(world->GoingFrom(mine.mSwitch), true) != 0))
        {
            *refused = __LINE__;
            return -1;
        }
    }
    return std::nullopt;
}

// AO: a running jump over several mines of different switches is refused while any of the others is still there.
inline std::optional<s32> EdgeRules::RefuseAJumpOverSeveralMinesWhileAnyIsThere(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& world = ask.mSituation.mWorld;
    const auto& refused = ask.mSituation.mRefused;
    s32& condSwitch = ask.mCondSwitch;

    // (AO: nor a running jump over several mines of different switches while any of the others is still there: NavEdge::mMoreClear)
    for (const s32 more : e.mMoreClear)
    {
        const s32 sw = know->mNav.Input().mFeatures[static_cast<std::size_t>(more)].mSwitch;
        if (sw > 0 && sw != condSwitch && world->Switch(sw) == 0 && !(world->GoingFrom(sw) > 1 && world->Switch(world->GoingFrom(sw), true) != 0))
        {
            *refused = __LINE__;
            return -1;
        }
    }
    return std::nullopt;
}

// Off a trap door that keeps opening: rolled off to hang from the ledge beyond (cheap), and a hop dear.
inline std::optional<s32> EdgeRules::RollOffATrapDoorThatKeepsOpening(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& cycling = ask.mSituation.mCycling;

    // Off a trap door that keeps opening: rolled off to hang from the ledge beyond, out of sight, rather than a
    // hop out onto a floor (Zulag 1's second door: hopping off it onto the Slig's floor he waited for the Slig
    // on the door, and it opened under him)
    {
        const NavNode& on = know->mNav.Nodes()[e.mFrom];
        if (on.mTrapDoor >= 0 && cycling.count(know->mNav.Input().mFeatures[on.mTrapDoor].mSwitch) != 0)
        {
            if (e.mKind == EdgeKind::eFall && e.mHung)
            {
                return 5;
            }
            if (e.mKind == EdgeKind::eHop)
            {
                return e.mCost + 400;
            }
        }
    }
    return std::nullopt;
}

// ----------------------------------------------------------------------------------------------------------------------
// FloorsAScrabOrSligsWatch: Floors that a loose Scrab can get at him on, or that Sligs watch.

// Onto a floor a loose Scrab can get at him on is refused (unless the stretch was timed against the Scrab).
inline std::optional<s32> EdgeRules::RefuseOntoAFloorALooseScrabCanGetAtHimOn(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& pastScrabs = ask.mSituation.mPastScrabs;
    const auto& know = ask.mSituation.mKnow;
    const auto& world = ask.mSituation.mWorld;
    const auto& only = ask.mSituation.mOnly;
    const auto& charged = ask.mSituation.mCharged;
    const auto& refused = ask.mSituation.mRefused;
    const NavNode& from = *ask.mFrom;
    const NavNode& to = *ask.mTo;

    // Onto a lift's platform, or riding it: only where the lift is now
    // Onto a floor a loose Scrab can get at him on
    // (not on a stretch that was timed against where the Scrab is, nor when such a stretch is looked for)
    if (!pastScrabs && only->empty() && Domain::ScrabReaches(know->mNav, *world, to.mX, to.mY, to.mHalf, charged) && !Domain::ScrabReaches(know->mNav, *world, from.mX, from.mY, from.mHalf, charged))
    {
        *refused = __LINE__;
        return -1;
    }
    return std::nullopt;
}

// AO: onto the cells by a Scrab that was stopped, and the low cells by it, is refused.
inline std::optional<s32> EdgeRules::RefuseOntoACellByAScrabThatWasStopped(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& only = ask.mSituation.mOnly;
    const auto& refused = ask.mSituation.mRefused;
    const auto& guards = ask.mSituation.mGuards;
    const NavNode& from = *ask.mFrom;
    const NavNode& to = *ask.mTo;

    // (nor to by a Scrab after him that was stopped, see guards: the low cells by it too, where he is had crouched;
    // past Scrabs too, the way a timed crossing is looked for, ScrabWaryTask: through the low way by it, one was
    // waited 5,000 frames for there and gone anyway, where the way round wants no waiting)
    if (only->empty() && !guards.empty())
    {
        const auto guarded = [&guards, know](const NavNode& at)
        {
            for (const std::array<s32, 3>& g : guards)
            {
                const s32 scale = g[2] != 0 ? 2 : 1;
                if ((g[2] != 0) == at.mHalf && std::abs(g[1] - at.mY) * scale <= 30 && std::abs(g[0] - at.mX) * scale <= 75 && !Domain::WallBetween(know->mNav, g[0], at.mX, at.mY, at.mHalf))
                {
                    return true;
                }
            }
            return false;
        };
        if (guarded(to) && !guarded(from))
        {
            *refused = __LINE__;
            return -1;
        }
    }
    return std::nullopt;
}

// Onto a floor Sligs watch, with no shadow to go by, is refused where the power to go unseen can be had first.
inline std::optional<s32> EdgeRules::RefuseOntoAFloorSligsWatchUnlessUnseen(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& world = ask.mSituation.mWorld;
    const auto& only = ask.mSituation.mOnly;
    const auto& powerFirst = ask.mSituation.mPowerFirst;
    const auto& refused = ask.mSituation.mRefused;
    const NavNode& from = *ask.mFrom;
    const NavNode& to = *ask.mTo;
    const bool& unseenNow = ask.mUnseenNow;

    // Onto a floor Sligs watch with no shadow to go by (Domain::SligWatched): only unseen
    // (with the power in hand too, whatever step it is kept for: the chant comes before he is on it,
    // GoToTask. The Mudanchee trial's last room, where it is kept for the locks on the Sligs' level.)
    if (only->empty() && !unseenNow && powerFirst && Domain::SligWatched(know->mNav, *world, to.mX, to.mY, to.mHalf) && !Domain::SligWatched(know->mNav, *world, from.mX, from.mY, from.mHalf))
    {
        *refused = __LINE__;
        return -1;
    }
    return std::nullopt;
}

// AO: over a gap to land stood by an awake Slig is dear (+400) where a jump from the same floor catches the ledge
// instead.
inline std::optional<s32> EdgeRules::MakeALandingByASligDearWhereAJumpCatchesTheLedge(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& world = ask.mSituation.mWorld;
    const bool& unseenNow = ask.mUnseenNow;

    // AO: not over a gap to land stood by a Slig awake on that floor's screen (or one the landing wakes), where a jump from the
    // same floor catches the ledge there instead: hung from it he waits for the Slig to go (GoToTask). The Stock Yards' path 2:
    // "jump to the right to hang from the ledge"; the running jump onto 2563 by the Slig it woke was shot every time.
    if (!unseenNow && GoToTask::LandsBySligWithCatch(know->mNav, *world, e))
    {
        return e.mCost + 400;
    }
    return std::nullopt;
}

// ----------------------------------------------------------------------------------------------------------------------
// ClimbsAndJumpsUp: Climbs and jumps up to a ledge: dear near a flying Slig, cheap where something is after him.

// A climb that ends within a flying Slig's track is very dear (+30000).
inline std::optional<s32> EdgeRules::MakeAClimbByAFlyingSligsTrackDear(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& world = ask.mSituation.mWorld;
    const auto& flierBoxes = ask.mSituation.mFlierBoxes;
    const NavNode& from = *ask.mFrom;
    const NavNode& to = *ask.mTo;

    // (a climb by a flying Slig's track, see flierBoxes: before the ways a jump up a hoist is the quick one)
    if ((e.mKind == EdgeKind::eRunJump || e.mKind == EdgeKind::eHop) && to.mY < from.mY - 20 && !to.mHidden && !world->mInvisible)
    {
        for (const std::array<s32, 5>& box : flierBoxes)
        {
            if ((box[4] != 0) == to.mHalf && to.mX >= box[0] - 60 && to.mX <= box[2] + 60 && to.mY >= box[1] - 60 && to.mY <= box[3] + 120)
            {
                // (dearer than what the way round may cost: by a bird portal is 3000 a cell, six cells of it)
                return e.mCost + 30000;
            }
        }
    }
    return std::nullopt;
}

// AO: a running jump whose run-up starts on the first or last cell of a screen's floor is dear (+100).
inline std::optional<s32> EdgeRules::MakeAJumpFromTheLastCellOfAScreenDear(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;

    // (AO: a running jump whose run-up starts on the first or last cell of a screen's floor where the walk goes on onto
    // another screen: dear. No stop is made there: come onto it from the other screen he is a cell or two past it before he
    // stands, and a walk back onto it takes him over the edge again. The Rupture Farms return's path 3, the jump over the
    // mines of 1477..1526 from 1264, the first cell of the second screen: from 1314 back to 1264, out at 615, and in again at
    // 1289, for ever. From 1314 he runs and is off at 1439, over them onto 1589.)
    if (!know->mNav.Input().mIsAe && e.mKind == EdgeKind::eRunJump && e.mCost < NavGraph::kRunBackCost && know->mNav.AtScreenEdge(e.mFrom))
    {
        return e.mCost + 100;
    }
    return std::nullopt;
}

// AE: under a thing that falls again before he is through is dear (+2000), so that the hop over where it lands is
// taken.
inline std::optional<s32> EdgeRules::MakeAWayUnderThingsThatFallAgainDear(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& world = ask.mSituation.mWorld;

    // Under a thing that falls again before he is through: dear, so that the hop over where it comes down is
    // what is taken (Bonewerkz' path 3, the crates of 1618 and 1671 every 18 frames: "hop over the impact
    // point of the right-most falling crate, then hop again from where you land"). Domain::FallersBar.
    if (know->mNav.Input().mIsAe && Domain::FallersBar(know->mNav, *world, e))
    {
        return e.mCost + 2000;
    }
    return std::nullopt;
}

// AO: the jump up to a ledge off a lift's platform is cheap (70) only for him on that lift.
inline std::optional<s32> EdgeRules::MakeTheJumpOffALiftUpToALedgeCheapOnlyFromTheLift(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& abeX = ask.mSituation.mAbeX;
    const NavNode& from = *ask.mFrom;

    // (AO: the jump up to a ledge off a lift's platform, cheaper than stepping off it (NavGraph::AddLedgeCatches), only from
    // on that lift: from elsewhere it is no quick way off it, and walked to it is a run-up from far back. The Scrabanian
    // Temple's path 5, under the hoist at 4586,1279 with the lift at its bottom stop of 4424..4499 on his floor: he walked
    // back onto it for the jump at the Scrab come down at 4528, where the hoist was the way up, six times.)
    if (!know->mNav.Input().mIsAe && e.mKind == EdgeKind::eRunJump && e.mFeature >= 0 && from.mLiftStop >= 0 && e.mCost < 20)
    {
        const NavFeature& lift = know->mNav.Input().mFeatures[from.mLiftStop];
        if (abeX < lift.mX1 - 5 || abeX > lift.mX2 + 5)
        {
            return 70;
        }
    }
    return std::nullopt;
}

// AO: a jump up a hoist from a stand, with a Scrab after him or over his floor, is cheap (20).
inline std::optional<s32> EdgeRules::TakeAJumpFromAStandUpAHoistWithAScrabAbout(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& world = ask.mSituation.mWorld;
    const NavNode& from = *ask.mFrom;

    // A running jump up a hoist: the way to go with a Scrab on his floor after him, and not otherwise
    // (not the one from a stand, NavGraph::kStandJumpCost: that is for getting off a Slig's floor, MakeFlee,
    // and stays dear here. Made cheap with a Scrab about it had him up the ledge of the Scrab trial's last
    // screen a different way, and the wait for the Scrab that follows was worked out for the old one.)
    // (AO's from a stand too with a Scrab after him or over his floor: with run held he runs at once and is up, where
    // the stop under the hoist and the climb is what the Scrab catches him in. The Scrabanian Temple's door 8, up to
    // the lever of 6002: run past the jump from 6434 to the hoist at 6509, caught as he climbed.)
    bool aoScrabAbout = false;
    for (const ScrabAt& scrab : e.mKind == EdgeKind::eRunJump && e.mCost == NavGraph::kStandJumpCost && !know->mNav.Input().mIsAe ? world->mScrabs : NoneOf<ScrabAt>())
    {
        aoScrabAbout = aoScrabAbout || (!scrab.mPossessed && scrab.mHalf == from.mHalf && scrab.mY - from.mY <= 30 && from.mY - scrab.mY <= 150 && std::abs(scrab.mX - from.mX) < 2500);
    }
    if (aoScrabAbout && e.mFeature >= 0 && know->mNav.Input().mFeatures[e.mFeature].mKind == FeatureKind::eHoist)
    {
        return 20;
    }
    return std::nullopt;
}

// ----------------------------------------------------------------------------------------------------------------------
// Lifts: Lifts: onto a platform only where the lift is, and not over a shaft while it is there.

// Riding away from a lift that is kept at its floor (for a Glukkon, or for the plan) is refused.
inline std::optional<s32> EdgeRules::RefuseRidingAwayFromALiftThatIsKept(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& refused = ask.mSituation.mRefused;
    const auto& keepLiftAt = ask.mSituation.mKeepLiftAt;
    const auto& keepShafts = ask.mSituation.mKeepShafts;
    const NavNode& from = *ask.mFrom;

    if (e.mKind == EdgeKind::eLift && from.mLiftStop >= 0)
    {
        for (const s32 y : keepLiftAt)
        {
            if (std::abs(from.mY - y) <= 30)
            {
                *refused = __LINE__;
                return -1;
            }
        }
        for (const s32 stop : keepShafts)
        {
            if (NavGraph::SameShaft(know->mNav.Input().mFeatures[from.mLiftStop], know->mNav.Input().mFeatures[stop]))
            {
                *refused = __LINE__;
                return -1;
            }
        }
    }
    return std::nullopt;
}

// Onto a lift's platform from another shaft is refused where the lift is not at that stop.
inline std::optional<s32> EdgeRules::RefuseOntoALiftsPlatformWhereTheLiftIsNot(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& world = ask.mSituation.mWorld;
    const auto& refused = ask.mSituation.mRefused;
    const NavNode& from = *ask.mFrom;
    const NavNode& to = *ask.mTo;

    // (a ride needs no such check: he is only ever on the platform where the lift is, and a way that rides
    // it twice has it somewhere else by the second time)
    // (or from another lift's platform: the final Zulag's of 2075..2151, beside the stop at 1120 of the lift
    // that waits at 1240)
    const bool otherColumn = from.mLiftStop < 0 || (to.mLiftStop >= 0 && !NavGraph::SameShaft(know->mNav.Input().mFeatures[from.mLiftStop], know->mNav.Input().mFeatures[to.mLiftStop]));
    const NavNode* stop = to.mLiftStop >= 0 && otherColumn ? &to : nullptr;
    if (stop)
    {
        const NavFeature& at = know->mNav.Input().mFeatures[stop->mLiftStop];
        // (not one a mover sends to and fro by itself, from another lift: it comes back, and the walk onto it is
        // timed for that, GoToTask::WalkStep. The final Zulag's two between 1962 and 2187 at 1120.)
        bool comesBack = false;
        for (const NavFeature& other : from.mLiftStop >= 0 ? know->mNav.Input().mFeatures : NoneOf<NavFeature>())
        {
            comesBack = comesBack || (other.mKind == at.mKind && std::abs(other.mX1 - at.mX1) <= 2 && other.mSwitch > 1);
        }
        // (a hop or a fall onto a stop it is not at, with the lift waiting a little lower in its shaft: he comes down
        // on it there. The Barracks' path 5 (Workers' Campus), the lift at 3900 at its middle stop 900, hopped
        // onto from the ledge at 840: "stand and jump to the lift once the Mine passes over you again".)
        bool below = false;
        for (const LiftAt& lift : e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eRunJump ? world->mLifts : NoneOf<LiftAt>())
        {
            below = below || (stop->mX >= lift.mX1 && stop->mX <= lift.mX2 && lift.mY > stop->mY + 10 && lift.mY <= stop->mY + 80);
        }
        if (!comesBack && !below && !world->LiftAtStop(at.mX1, at.mX2, stop->mY, at.mA != 0))
        {
            *refused = Bot::kRefusedLiftAway;
            return -1;
        }
    }
    return std::nullopt;
}

// A jump over the shaft of a lift is refused while the lift is there.
inline std::optional<s32> EdgeRules::RefuseAJumpOverALiftShaftWhileTheLiftIsThere(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& world = ask.mSituation.mWorld;
    const auto& refused = ask.mSituation.mRefused;
    const NavNode& from = *ask.mFrom;

    // A jump over the shaft of a lift: only while the lift is away
    if (e.mShaft >= 0)
    {
        const NavFeature& shaft = know->mNav.Input().mFeatures[e.mShaft];
        // (AE, saving them, the Barracks: not one off the platform of that same lift where it stands at that stop: he is on
        // it, it is not a shaft under him. Block 2 (path 5): from 3887,1240 on the lift of 121 up to the ledge at 3937,1160,
        // the only way back up to #5017 once lift 122 was left at 1158 by the rescue of #8000.)
        const bool onIt = know->mNav.Input().mIsAe && know->mNav.Input().mSaves && world->mBarracks && from.mLiftStop >= 0 &&
                          NavGraph::SameShaft(know->mNav.Input().mFeatures[from.mLiftStop], shaft) && from.mY == shaft.mY1;
        if (!onIt && world->LiftAtStop(shaft.mX1, shaft.mX2, shaft.mY1, shaft.mA != 0))
        {
            *refused = __LINE__;
            return -1;
        }
    }
    return std::nullopt;
}

// ----------------------------------------------------------------------------------------------------------------------
// Drills: Hops and jumps along a floor with a drill at work over it.

// A running jump whose flight goes through where a drill travels is refused (it is timed a cell at a time).
inline std::optional<s32> EdgeRules::RefuseAJumpWhoseFlightGoesThroughADrill(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& world = ask.mSituation.mWorld;
    const auto& refused = ask.mSituation.mRefused;
    const NavNode& from = *ask.mFrom;
    const NavNode& to = *ask.mTo;

    // A hop or a running jump along a floor with a drill at work over a cell of it on the way: no (it can only
    // be timed a cell at a time, which is what walking and rolling are for)
    // (a jump up to a ledge has its run-up on the floor it starts from)
    // (nor a running jump whose flight goes through where a drill travels: in the gap it jumps, the drill
    // that goes up and down there is not under him but in his way. The Mines' path 4, from 2562,1400 over
    // the gap at 2487: drilled in the air.)
    bool timedDrill = false;
    if (e.mKind == EdgeKind::eRunJump && from.mHalf == to.mHalf)
    {
        const s32 cell = NavGraph::GridStep(from.mHalf);
        const s32 scale = from.mHalf ? 2 : 1;
        for (const NavFeature& f : know->mNav.Input().mFeatures)
        {
            // (one that goes along over the floor the jump leaves, and no lower, is that floor's: off its end
            // down to a floor under it he is clear of it. NavGraph: the running jump off 1762,100.)
            const bool overFloor = to.mY > from.mY + 40 / scale && f.mX2 - f.mX1 > f.mY2 - f.mY1 && f.mY2 < from.mY;
            // (nor is one that stands still as the switches are: the drills over the ledge of 2412,100 in the
            // Executive Office of Bonewerkz are set going by his coming up onto it, "jump over the mines and pull
            // up immediately", and were in the way of the jump up to it while they stood)
            if (f.mKind == FeatureKind::eSweep)
            {
                const Entity* drill = world->Find(f.mId);
                if (drill && drill->mKind == EntityKind::eDrill && !world->SweepLive(*drill))
                {
                    continue;
                }
            }
            if (!overFloor && f.mKind == FeatureKind::eSweep && f.mHalf == from.mHalf && f.mX2 > std::min(from.mX, to.mX) + cell / 2 && f.mX1 < std::max(from.mX, to.mX) - cell / 2 &&
                f.mY2 >= std::min(from.mY, to.mY) - 60 / scale && f.mY1 <= std::max(from.mY, to.mY))
            {
                // (one that comes down in the gap between two floors at one height is jumped while it is
                // down: GoToTask waits for that. The brewery's third Zulag, "continue left across the top,
                // jumping across each gap": every gap of its top has such a drill, its tip at the floors'
                // height at the top of its stroke.)
                // (AE, in a run that saves Mudokons: and one that comes down past the end of a floor, jumped off
                // that end down onto a floor beyond it, 60 to 110 lower. Necrum's path 2, Secret 11: "the bone drill
                // starts dropping. Stand and hop across to the center raised platform, then jump to the right past
                // the well", the drill of 2087..2110 going up and down between 2062,1640 and the well.)
                const bool downPast = know->mNav.Input().mIsAe && know->mNav.Input().mSaves && to.mY > from.mY && (to.mY - from.mY) * scale >= 60 && (to.mY - from.mY) * scale <= 110;
                if (know->mNav.Input().mIsAe && f.mY2 - f.mY1 > f.mX2 - f.mX1 && (std::abs(from.mY - to.mY) * scale <= 20 || downPast))
                {
                    timedDrill = true;
                    (void) timedDrill;
                    continue;
                }
                *refused = __LINE__;
                return -1;
            }
        }
    }
    return std::nullopt;
}

// A hop or running jump along a floor with a drill at work over a cell on the way is refused.
inline std::optional<s32> EdgeRules::RefuseAHopOverCellsADrillIsOver(EdgeAsk& ask)
{
    const auto& world = ask.mSituation.mWorld;
    const auto& refused = ask.mSituation.mRefused;
    const s32& idx = ask.mIndex;
    const NavNode& from = *ask.mFrom;

    // (AO, saving them: but a hop over the cells a meat saw comes down on, or a trap door of ones that take turns opens under, is
    // timed as a whole, GoToTask::HopStep: in the air over them while the saw is up. The Rupture Farms' path 20, "When the
    // first grinder is going up, jump to get past it", where the door of 1353 under it is open all but 4 frames in 42.)
    // (the cells of floor he runs or lands on, EdgeSpans: a drill down in a gap he jumps is under him)
    for (const s32* x = ask.mSpans.HopCellsBegin(idx); x != ask.mSpans.HopCellsEnd(idx); x++)
    {
        if (EdgeSpans::DrillOver(ask.mDrills, *world, *x, from.mY, from.mHalf))
        {
            *refused = __LINE__;
            return -1;
        }
    }
    return std::nullopt;
}

// ----------------------------------------------------------------------------------------------------------------------
// FallsAndHopsDown: Falls and hops down: dear where something hears the landing or waits below.

// AE: a walk off a ledge into a shadow on a floor Sligs are awake on is dear (+300) where a hoist down is.
inline std::optional<s32> EdgeRules::MakeAFallIntoAShadowDearWhereAHoistDownIs(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& world = ask.mSituation.mWorld;
    const auto& unseenRun = ask.mSituation.mUnseenRun;
    const auto& savesAe = ask.mSituation.mSavesAe;
    const NavNode& from = *ask.mFrom;
    const NavNode& to = *ask.mTo;

    // A walk off a ledge down into a shadow on a floor Sligs are awake on: the landing is heard and they turn
    // to it (Feeco's path 9, off 1037,340: both turned and shot). Let down from his hands at a hoist he lands
    // softly, so that is the way where there is one. (AE's only, as measured.)
    // (unseen it is no matter, and the drop is the quicker of the two)
    if (know->mNav.Input().mIsAe && !unseenRun && e.mKind == EdgeKind::eFall && to.mY > from.mY + 30)
    {
        bool hoist = false;
        for (s32 i = from.mFirstEdge; i < from.mFirstEdge + from.mEdgeCount; i++)
        {
            const NavEdge& other = know->mNav.Edges()[i];
            hoist = hoist || (other.mKind == EdgeKind::eHoistDown && know->mNav.Nodes()[other.mTo].mLine == to.mLine);
        }
        for (const SligAt& s : world->mSligs)
        {
            // (AE, saving them, in the Brewery: not one off that screen walking away, which does not hear it, nor one
            // off it standing: a Slig hears a noise on its own screen only. Zulag 9's third executive office, off the
            // ledge of 1187,880 to the Brew machine at 1212,980 as the Slig of 1412..1562 walked off the screen: by the
            // hop to 1287 instead and the walk back, too late back up, s22/brew/z9o59; and still +300 for the Slig of
            // level 5 standing at 537,980 in the shaft, 675 off on another screen, nec/smg24 f=785590.)
            const bool offScreen = know->mNav.CameraOf(s.mX, s.mY - 5) != know->mNav.CameraOf(to.mX, to.mY - 5);
            const bool offAway = savesAe && world->mBrewery && offScreen &&
                                 ((s.mMotion == 2 && s.mFacingLeft == (s.mX < to.mX)) || s.mMotion == 0 || s.mMotion == 5);
            if (hoist && !offAway && !s.mAsleep && !s.mPossessed && s.mHalf == to.mHalf && std::abs(s.mY - to.mY) <= 30 && std::abs(s.mX - to.mX) <= 700)
            {
                return e.mCost + 300;
            }
        }
    }
    return std::nullopt;
}

// A standing hop along a floor with a flying Slig about is dear (+30): a running jump is the way.
inline std::optional<s32> EdgeRules::MakeAStandingHopAlongAFloorWithAFlyingSligDear(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& world = ask.mSituation.mWorld;
    const NavNode& from = *ask.mFrom;
    const NavNode& to = *ask.mTo;

    // A standing hop along a floor with a flying Slig about: the stop before it and after is what the Slig
    // gets him in, so a running jump is the way where there is one (it cruises at his run's pace and comes
    // after him at about half that. Feeco's path 7: walked and hopped along its corridor he was blown up at
    // 937,980.)
    if (e.mKind == EdgeKind::eHop && to.mY == from.mY)
    {
        for (const FlierAt& f : world->mFliers)
        {
            if (f.mHalf == from.mHalf && std::abs(f.mY - from.mY) < 220 && std::abs(f.mX - from.mX) < 1000)
            {
                return e.mCost + 30;
            }
        }
    }
    return std::nullopt;
}

// A hop off the end of a floor, unseen where Sligs watch, is dear (+60): the run off the end is the way.
inline std::optional<s32> EdgeRules::MakeAHopOffTheEndOfAFloorDearWhenUnseen(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& world = ask.mSituation.mWorld;
    const auto& unseenRun = ask.mSituation.mUnseenRun;
    const NavNode& from = *ask.mFrom;
    const NavNode& to = *ask.mTo;

    // A hop off the end of a floor, unseen where Sligs watch: the stop to hop is time the power does not give,
    // so the run off the end is the way where there is one
    if (e.mKind == EdgeKind::eHop && to.mY > from.mY + 20 && unseenRun && Domain::SligWatched(know->mNav, *world, to.mX, to.mY, to.mHalf))
    {
        return e.mCost + 60;
    }
    return std::nullopt;
}

// AO: in a timed run through a trap door, the hop off the end is dear (+60): the run off the end is the way.
inline std::optional<s32> EdgeRules::MakeATimedHopDear(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& timedRun = ask.mSituation.mTimedRun;
    const NavNode& from = *ask.mFrom;
    const NavNode& to = *ask.mTo;

    // (AO: and so in a timed run, through a trap door that shuts by itself: the hop's crouch and spring are some 10 frames
    // before he is off, the run off the end none. RuptureFarms' path 16, from the lever of 3002 at 3387,213 to its door at
    // 3512..3562,313: the walk and the hop off 3462 came down on it as it shut, the door open 39 frames from the pull.)
    if (Bot::AoTimedHopSlow(know->mNav.Input().mIsAe, timedRun, e, from, to))
    {
        return e.mCost + 60;
    }
    return std::nullopt;
}

// A hop down within 150 px of a pack of Paramites is dear (+400).
inline std::optional<s32> EdgeRules::MakeAHopDownAmongParamitesDear(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& world = ask.mSituation.mWorld;
    const NavNode& from = *ask.mFrom;
    const NavNode& to = *ask.mTo;

    // A hop down onto a floor a pack of Paramites hunts him on, within 150 px of one of them: he lands
    // standing, and they have him before he is off again. Measured in the Mudomo vaults' path 7, from
    // 1212,1400 onto 1312,1520 with one at 1212: dead 12 frames after landing. (At 150 he gets away: the
    // way in's hop from 1687,360.)
    if (e.mKind == EdgeKind::eHop && to.mY > from.mY + 30 && !world->mInvisible && Domain::ParamitePack(know->mNav, *world, to.mX, to.mY, to.mHalf))
    {
        for (const ParamiteAt& para : world->mParamites)
        {
            if (!para.mPossessed && !para.Hidden() && para.mHalf == to.mHalf && std::abs(para.mY - to.mY) <= 40 && std::abs(para.mX - to.mX) < 150)
            {
                return e.mCost + 400;
            }
        }
    }
    return std::nullopt;
}

// Past a drill takes waiting for it, and nerve: dear (+150).
inline std::optional<s32> EdgeRules::MakeWaitingForADrillDear(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& world = ask.mSituation.mWorld;
    const NavNode& to = *ask.mTo;

    // Past a drill takes waiting for it, and nerve
    if (to.mSweep >= 0 && GoToTask::SweepOver(know->mNav, *world, e.mTo))
    {
        return e.mCost + 150;
    }
    return std::nullopt;
}

// Down onto a floor in front of an awake Slig that faces the landing is refused: it shoots before he is away.
inline std::optional<s32> EdgeRules::RefuseDownOntoAFloorInFrontOfASligThatFacesTheLanding(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& pastFacing = ask.mSituation.mPastFacing;
    const auto& know = ask.mSituation.mKnow;
    const auto& world = ask.mSituation.mWorld;
    const auto& refused = ask.mSituation.mRefused;
    const bool& unseenNow = ask.mUnseenNow;

    // Down onto a floor in front of a Slig that is awake and faces where he lands: it shoots before he is off
    // its floor again. Measured in the Mines' path 2 at 837,880, two cells in front of one: shot 37 frames
    // after he lands, at the hoist one cell on. (One asleep that the landing wakes is another matter: it takes
    // 96 frames in the Mines' path 10, where the way on is such a landing and a run to a well: Bot::MakeFlee.)
    // (unseen it is no matter)
    // (hung from the end of its floor he is not seen: GoToTask::Sentry)
    // (hidden stood still where he lands is enough: he stands. Zulag 9, out of the well at 412,460.)
    if (!pastFacing && !unseenNow && Domain::LandsBySlig(know->mNav, *world, e))
    {
        *refused = __LINE__;
        return -1;
    }
    return std::nullopt;
}

// AE: down right by an awake Slig, out of the shadows, where there are Brews to fart it with, is refused.
inline std::optional<s32> EdgeRules::RefuseDownRightByASligWhereBrewsAre(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& world = ask.mSituation.mWorld;
    const auto& refused = ask.mSituation.mRefused;
    const NavNode& from = *ask.mFrom;
    const NavNode& to = *ask.mTo;
    const bool& unseenNow = ask.mUnseenNow;

    // Down right by a Slig awake on that floor, out of the shadows, where there are Brews to fart it with: no,
    // as Domain has it (that Slig dead first). It turns to the landing and shoots. Zulag 9: let down at
    // 487,1239 by the Slig of level 4 at 512 on the way down the shaft to path 21's door.
    if (know->mNav.Input().mIsAe && !unseenNow && !to.mHidden && !to.mHiddenStill && to.mY > from.mY + 30 &&
        (e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eHoistDown || e.mKind == EdgeKind::eWell || e.mKind == EdgeKind::eRunJump))
    {
        bool brews = false;
        for (const Entity& b : world->mEntities)
        {
            brews = brews || (b.mKind == EntityKind::eBrew && !b.mGone);
        }
        // (not beside a shadow, as Domain has it: that drop is timed and stepped on from into the shadow)
        for (const NavNode& h : brews ? know->mNav.Nodes() : NoneOf<NavNode>())
        {
            brews = brews && !((h.mHidden || h.mHiddenStill) && h.mLine == to.mLine && std::abs(h.mX - to.mX) <= 2 * NavGraph::GridStep(to.mHalf));
        }
        for (const SligAt& slig : brews ? world->mSligs : NoneOf<SligAt>())
        {
            if (!slig.mAsleep && !slig.mPossessed && slig.mHalf == to.mHalf && std::abs(slig.mY - to.mY) <= 30 && std::abs(slig.mX - to.mX) <= 75)
            {
                *refused = __LINE__;
                return -1;
            }
        }
    }
    return std::nullopt;
}

// AE: a fall or hop down that every Slig on that screen hears is dear (+400), where a hoist down is to be had.
inline std::optional<s32> EdgeRules::MakeALandingHeardByASligOnItsScreenDear(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& world = ask.mSituation.mWorld;
    const NavNode& from = *ask.mFrom;
    const NavNode& to = *ask.mTo;
    const bool& unseenNow = ask.mUnseenNow;

    // A fall or a hop down is heard by every Slig on the screen it lands on, which turns to it (AE: a noise is
    // heard on its screen, Events.cpp); letting go of a ledge is not (Abe::Motion_16_LandSoft). Dear onto the
    // floor of one awake there, where a hoist down is to be had. (Zulag 9's sixth level: "Lower yourself over
    // the edge when the Slig is facing right"; walked off the ledge behind its back, it turned at the thud.)
    // (only where a hoist down from the same cell comes onto that floor: the quiet way is there to be had)
    bool quiet = false;
    for (s32 k = 0; k < from.mEdgeCount; k++)
    {
        const NavEdge& h = know->mNav.Edges()[from.mFirstEdge + k];
        quiet = quiet || (h.mKind == EdgeKind::eHoistDown && know->mNav.Nodes()[h.mTo].mLine == to.mLine);
    }
    if (quiet && know->mNav.Input().mIsAe && !unseenNow && !e.mHung && (e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eHop) && to.mY > from.mY + 30)
    {
        for (const SligAt& slig : world->mSligs)
        {
            if (!slig.mPossessed && !slig.mAsleep && slig.mHalf == to.mHalf && std::abs(slig.mY - to.mY) <= 30 && know->mNav.CameraOf(slig.mX, slig.mY - 5) == know->mNav.CameraOf(to.mX, to.mY - 5))
            {
                return e.mCost + 400;
            }
        }
    }
    return std::nullopt;
}

// AE: down onto the beat of an awake Slig that never leaves its screen, in the open, is very dear where a hidden cell
// of that floor is to be had.
inline std::optional<s32> EdgeRules::MakeALandingOnTheBeatOfASligThatStaysOnItsScreenDear(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& world = ask.mSituation.mWorld;
    const auto& stayers = ask.mSituation.mStayers;
    const NavNode& from = *ask.mFrom;
    const NavNode& to = *ask.mTo;
    const bool& unseenNow = ask.mUnseenNow;

    // Down onto the beat of a Slig awake that never leaves his screen, in the open, whichever way it looks
    // now: it turns at the end of its beat and he is on it (or two cells past it: shot at 587 by one whose beat ends at 576). Dear, where a hidden cell of that floor is to be had.
    // (Zulag 9's first screen: "hop off the edge of your platform to land in the shadows while the Slig's back
    // is turned"; climbed down onto its beat behind it, he was shot as it turned.)
    // (let down beside a shadow it is not: GoToTask::HoistDownStep times that, and he steps into it)
    bool besideShade = false;
    for (s32 k = 0; e.mKind == EdgeKind::eHoistDown && k < to.mEdgeCount; k++)
    {
        const NavEdge& on = know->mNav.Edges()[to.mFirstEdge + k];
        besideShade = besideShade || (on.mKind == EdgeKind::eWalk && (know->mNav.Nodes()[on.mTo].mHidden || know->mNav.Nodes()[on.mTo].mHiddenStill));
    }
    if (!unseenNow && !to.mHidden && !besideShade && std::abs(to.mY - from.mY) * (to.mHalf ? 2 : 1) > 30 && (e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eHoistDown))
    {
        // (and where the same cell has another way down onto that floor that lands hidden: dear against that
        // one only. FeeCo's path 7, the one way down at 637 made dear, he went back and forth above.)
        bool hiddenWay = false;
        for (s32 k = 0; k < from.mEdgeCount; k++)
        {
            const NavEdge& o = know->mNav.Edges()[from.mFirstEdge + k];
            const NavNode& t = know->mNav.Nodes()[o.mTo];
            // (or a hoist down beside a shadow, which HoistDownStep steps him into: Zulag 9's sixth level, 512)
            bool beside = false;
            for (s32 j = 0; o.mKind == EdgeKind::eHoistDown && j < t.mEdgeCount; j++)
            {
                const NavEdge& w = know->mNav.Edges()[t.mFirstEdge + j];
                beside = beside || (w.mKind == EdgeKind::eWalk && (know->mNav.Nodes()[w.mTo].mHidden || know->mNav.Nodes()[w.mTo].mHiddenStill));
            }
            hiddenWay = hiddenWay || (&o != &e && t.mLine == to.mLine && (t.mHidden || t.mHiddenStill || beside) && (o.mKind == EdgeKind::eFall || o.mKind == EdgeKind::eHop || o.mKind == EdgeKind::eHoistDown));
        }
        // (under a security orb only: elsewhere the Slig can be chanted over, or got by in other ways)
        bool orbOver = false;
        for (const Entity& o : world->mEntities)
        {
            orbOver = orbOver || (o.mKind == EntityKind::eSecurityOrb && !o.mGone && know->mNav.CameraOf(o.mX1, o.mY1) == know->mNav.CameraOf(to.mX, to.mY - 5));
        }
        for (const std::array<s32, 4>& beat : orbOver && hiddenWay ? stayers : std::vector<std::array<s32, 4>>{})
        {
            if ((beat[3] != 0) == to.mHalf && std::abs(beat[2] - to.mY) * (to.mHalf ? 2 : 1) <= 30 && to.mX >= beat[0] - 50 && to.mX <= beat[1] + 50)
            {
                // (dearer than a far hop into the shadow, NavGraph::kFarHop)
                return e.mCost + NavGraph::kFarHop + 2000;
            }
        }
    }
    return std::nullopt;
}

// ----------------------------------------------------------------------------------------------------------------------
// ThingsThatWakeOrHuntHim: Fleeches, Slogs, plates and bird portals near where he goes.

// Up a hoist with a Fleech awake on the screen is dear (+2000): it is up after him in 25 frames.
inline std::optional<s32> EdgeRules::MakeAClimbWithAFleechAwakeOnTheScreenDear(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& world = ask.mSituation.mWorld;
    const NavNode& from = *ask.mFrom;

    // Up a hoist with a Fleech awake on the screen: it is up after him in 25 frames and has him as he hangs.
    // A well or a door on the same screen is the way to be rid of it. (A running jump up a hoist is a climb
    // like the other: with only the one made dear, Necrum's path 1 turned back from the hoist to its well.)
    if (!world->mInvisible && (e.mKind == EdgeKind::eHoistUp || (e.mKind == EdgeKind::eRunJump && e.mFeature >= 0 && know->mNav.Input().mFeatures[e.mFeature].mKind == FeatureKind::eHoist)))
    {
        for (const RockAt& f : world->mFleechesAwake)
        {
            if (f.mHalf == from.mHalf && know->mNav.CameraOf(f.mX, f.mY - 5) == know->mNav.CameraOf(from.mX, from.mY - 5))
            {
                return e.mCost + 2000;
            }
        }
    }
    return std::nullopt;
}

// A far hop down onto a floor a Slig walks is refused unless it lands in a shadow.
inline std::optional<s32> EdgeRules::RefuseAFarHopDownOntoAFloorASligWalks(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& world = ask.mSituation.mWorld;
    const auto& refused = ask.mSituation.mRefused;
    const NavNode& to = *ask.mTo;

    // (a far hop down, NavGraph::kFarHop, never onto a floor a Slig walks: unless into the shadow, where it does
    // not see him. Zulag 9's first screen, "hop off the edge of your platform to land in the shadows".)
    if (e.mKind == EdgeKind::eHop && e.mCost >= NavGraph::kFarHop && !to.mHidden && Domain::SligBeat(know->mNav, *world, e.mTo) >= 0)
    {
        *refused = __LINE__;
        return -1;
    }
    return std::nullopt;
}

// AE: down onto a floor with Slogs up on it is dear (+3000).
inline std::optional<s32> EdgeRules::MakeDownOntoAFloorWithSlogsUpOnItDear(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& world = ask.mSituation.mWorld;
    const NavNode& from = *ask.mFrom;
    const NavNode& to = *ask.mTo;

    // Down onto a floor with Slogs up on it: dear (see Domain's crossings: the pit of the brewery's fourth
    // Zulag, gone down into by the hoist at its side with five Slogs awake in it)
    if (know->mNav.Input().mIsAe && !world->mFleeing && (e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eHoistDown || e.mKind == EdgeKind::eHop) && to.mY > from.mY + 20)
    {
        for (const SlogAt& slog : world->mSlogs)
        {
            if (!slog.mAsleep && slog.mChasing && !world->SlogFed(slog) && std::abs(slog.mY - to.mY) <= 30 && std::abs(slog.mX - to.mX) < 700 && !Domain::WallBetween(know->mNav, slog.mX, to.mX, to.mY, to.mHalf) && !Domain::GateBetween(know->mNav, *world, slog.mX, to.mX, to.mY, to.mHalf))
            {
                return e.mCost + 3000;
            }
        }
    }
    return std::nullopt;
}

// AE: walked or run onto a plate that turns on a barrier ahead is dear (+3000), so that it is hopped over.
inline std::optional<s32> EdgeRules::MakeWalkingOntoAPlateThatTurnsOnABarrierAheadDear(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& world = ask.mSituation.mWorld;
    const NavNode& from = *ask.mFrom;
    const NavNode& to = *ask.mTo;

    // Walked or run onto a plate that turns on a barrier ahead (an electric wall that is off): dear, so that it is
    // hopped over. Zulag 13: the plate at 1175..1199,1140 turns on the electric wall at 1250 (both switch 117),
    // run into three times.
    if (know->mNav.Input().mIsAe && e.mKind == EdgeKind::eWalk && to.mHalf == from.mHalf && std::abs(to.mY - from.mY) <= 2)
    {
        const s32 cell = NavGraph::GridStep(to.mHalf);
        for (const NavFeature& plate : know->mNav.Input().mFeatures)
        {
            const s32 px = (plate.mX1 + plate.mX2) / 2;
            if (plate.mKind != FeatureKind::ePlate || plate.mHalf != to.mHalf || std::abs(plate.mY2 - to.mY) > 30 || std::abs(px - to.mX) > cell / 2 || plate.mSwitch <= 1)
            {
                continue;
            }
            const bool onNow = world->Switch(plate.mSwitch) != 0;
            const bool onAfter = plate.mA == 0 ? true : plate.mA == 1 ? false : !onNow;
            for (const NavFeature& wall : know->mNav.Input().mFeatures)
            {
                const s32 wx = (wall.mX1 + wall.mX2) / 2;
                if (wall.mKind != FeatureKind::eBarrier || wall.mSwitch != plate.mSwitch || wall.mHalf != to.mHalf || std::abs(wall.mY2 - to.mY) > 40 || std::abs(wx - px) > 10 * cell)
                {
                    continue;
                }
                // (on means shut for one that starts open, open for one that starts shut)
                const bool shutAfter = wall.mStartClosed ? !onAfter : onAfter;
                const bool shutNow = wall.mStartClosed ? !onNow : onNow;
                if (shutAfter && !shutNow && (wx - px) * (to.mX - from.mX) > 0)
                {
                    return e.mCost + 3000;
                }
            }
        }
    }
    return std::nullopt;
}

// A landing close by a Fleech asleep is dear (+3000): it wakes at the thud.
inline std::optional<s32> EdgeRules::MakeAFallBesideAFleechAsleepDear(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& world = ask.mSituation.mWorld;
    const NavNode& from = *ask.mFrom;
    const NavNode& to = *ask.mTo;

    // Coming down from a fall is heard (Abe::Motion_16_LandSoft: not after letting go of a ledge), and a Fleech
    // asleep close by wakes at it
    if (!world->mInvisible && (e.mKind == EdgeKind::eFall || (e.mKind == EdgeKind::eHop && to.mY > from.mY + 20)))
    {
        for (const RockAt& f : world->mFleechesAsleep)
        {
            if (f.mHalf == to.mHalf && std::abs(f.mY - to.mY) <= 90 && std::abs(f.mX - to.mX) < 150)
            {
                return e.mCost + 3000;
            }
        }
    }
    return std::nullopt;
}

// Close by a bird portal its birds fly off, and that is the end of it until the screen comes round again: dear
// (+3000).
inline std::optional<s32> EdgeRules::MakeAWayCloseByABirdPortalDear(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& world = ask.mSituation.mWorld;
    const NavNode& to = *ask.mTo;

    // Close by a bird portal its birds fly off, and that is the end of it until the screen comes round again
    // (however he gets there: a well that throws him out beside it does the same)
    {
        for (const Entity& p : world->mEntities)
        {
            if (p.mKind == EntityKind::eBirdPortal && p.mRescuePortal && p.mHalf == to.mHalf && std::abs(p.mY2 - to.mY) < 30 && std::abs(p.CentreX() - to.mX) < (to.mHalf ? 37 : 75))
            {
                return e.mCost + 3000;
            }
        }
    }
    return std::nullopt;
}

// On foot into the open floor in front of a still background Slig, too wide to run across before it shoots, is dear
// (+3000).
inline std::optional<s32> EdgeRules::MakeGoingOnFootIntoABackgroundSligsSightDear(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& sights = ask.mSituation.mSights;

    // On foot into the open floor in front of a still background Slig too wide to run across before it shoots: dear
    if (Domain::IntoZSight(know->mNav, sights, e))
    {
        return e.mCost + 3000;
    }
    return std::nullopt;
}

// ----------------------------------------------------------------------------------------------------------------------
// GettingOffTheBeastAndPassingSligs: Getting off the beast, and passing an awake Slig along a floor.

// Off the beast by a screen's edge is refused: it does not stop there.
inline std::optional<s32> EdgeRules::RefuseGettingOffTheBeastAtAScreensEdge(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& refused = ask.mSituation.mRefused;

    // (not off the beast by a screen's edge: it doesn't stop there, and it takes him back over; nor is he got off. Scrabania's
    // path 6, off at 2288,1756 "no reaction", then on foot by it at the edge with it in his way.)
    if (e.mKind == EdgeKind::eDismount && know->mNav.AtScreenEdge(e.mTo))
    {
        *refused = __LINE__;
        return -1;
    }
    return std::nullopt;
}

// Off the beast on the screen of a Slig asleep at its level, or of a background Slig that shoots into the foreground,
// is dear.
inline std::optional<s32> EdgeRules::MakeGettingOffTheBeastOnASligsScreenDear(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& world = ask.mSituation.mWorld;

    // (off the beast on the screen of a Slig asleep at its level: dear, Domain::DismountBySleeper)
    if (e.mKind == EdgeKind::eDismount)
    {
        const s32 bySleeper = Domain::DismountBySleeper(know->mNav, *world, e);
        if (bySleeper > 0)
        {
            return e.mCost + bySleeper;
        }
        // (AO: nor on the screen of a Slig in the background that shoots into the foreground, as the plan has it
        // (Domain's crossings): the way there is ridden on to a dismount off that screen. Scrabania's path 6, the
        // plan's "Cross dismount 2313": its region takes the floor of 1539..1639 too, so he got off at 1614 under the
        // Slig of 1321 and was shot off the beast, 12 deaths. Hand checked (build-bot/full3/hp3.txt): ridden on at a
        // run over the screen's edge, let go at 2326, stopped at 2388 and off there unhurt.)
        if (Domain::ZShotScreen(know->mNav, *world, e.mTo))
        {
            return e.mCost + 3000;
        }
    }
    return std::nullopt;
}

// AE: along a floor past an awake Slig that stands on it, or walks his way, is dear (+3000).
inline std::optional<s32> EdgeRules::MakePassingAnAwakeSligAlongAFloorDear(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& world = ask.mSituation.mWorld;
    const NavNode& from = *ask.mFrom;
    const NavNode& to = *ask.mTo;

    // Along a floor past an awake Slig that stands on it, or walks his way: dear. Past it he is in front of it,
    // and it hears him come up behind it (an awake Slig turns to a footstep, Slig::Brain_*). One that walks away
    // is followed, not passed: the plan is made again as it goes. Zulag 9's third executive office: to the
    // lever at 1662,879 along the floor past the one that stands at 1562 rather than up the ledge at 1412
    // ("Run and climb to the right upper ledge, jump the gap on the right").
    if (know->mNav.Input().mIsAe && !world->mInvisible && e.mKind == EdgeKind::eWalk)
    {
        const NavNode& from = know->mNav.Nodes()[e.mFrom];
        const NavNode& to = know->mNav.Nodes()[e.mTo];
        for (const SligAt& slig : world->mSligs)
        {
            // (and not to the end of its beat close ahead of where this goes, where it stands and turns: the one
            // walking off to 1562 there)
            const bool beat = slig.mBeatMax > slig.mBeatMin;
            const bool farEnd = !beat || (slig.mFacingLeft ? slig.mBeatMin < std::min(from.mX, to.mX) - 150 : slig.mBeatMax > std::max(from.mX, to.mX) + 150);
            const bool away = slig.mMotion == 2 && slig.mFacingLeft == (to.mX < from.mX) && farEnd;
            if (!slig.mAsleep && !slig.mPossessed && !slig.mZShoot && !away && slig.mHalf == from.mHalf && std::abs(slig.mY - from.mY) <= 30 && (slig.mX - from.mX) * (slig.mX - to.mX) < 0)
            {
                return e.mCost + 3000;
            }
        }
    }
    return std::nullopt;
}

// ----------------------------------------------------------------------------------------------------------------------
// How a way is asked

EdgeAsk::EdgeAsk(const EdgeSituation& situation)
    : mSituation(situation)
    , mSpans(EdgeSpans::Of(*situation.mKnow))
{
    mMadeInFrame = *situation.mFrameNow;
    mEntitiesThen = situation.mWorld->mEntities.data();
    mEntityCountThen = situation.mWorld->mEntities.size();
    mSligsThen = situation.mWorld->mSligs.data();
    mSligCountThen = situation.mWorld->mSligs.size();
    for (const Entity& thing : situation.mWorld->mEntities)
    {
        if (thing.mKind == EntityKind::eDrill)
        {
            mDrills.push_back(&thing);
        }
    }
    const NavGraph& nav = situation.mKnow->mNav;
    for (const SligAt& slig : situation.mWorld->mSligs)
    {
        if (!slig.mAsleep && !slig.mPossessed && slig.mSightDelay < World::kOutrunDelay)
        {
            AwakeSlig awake;
            awake.mHalf = slig.mHalf;
            awake.mY = slig.mY;
            awake.mCamera = nav.CameraOf(slig.mX, slig.mY - 5);
            mAwakeSligs.push_back(awake);
        }
    }
}

void EdgeAsk::Set(const NavEdge& e)
{
    // the drills and awake Sligs picked out when the cost function was made are those of this world: a frame later, or other lists, they are not
    assert(*mSituation.mFrameNow == mMadeInFrame && mSituation.mWorld->mEntities.data() == mEntitiesThen && mSituation.mWorld->mEntities.size() == mEntityCountThen &&
           mSituation.mWorld->mSligs.data() == mSligsThen && mSituation.mWorld->mSligs.size() == mSligCountThen);
    const NavGraph& nav = mSituation.mKnow->mNav;
    mEdge = &e;
    mIndex = static_cast<s32>(&e - nav.Edges().data());
    mFrom = &nav.Nodes()[e.mFrom];
    mTo = &nav.Nodes()[e.mTo];
    mCondSwitch = 0;
    mCondValue = 0;
    mUnseenNow = mSituation.mWorld->mInvisible || mSituation.mWorld->mInvisCharge || mSituation.mWorld->mInvisComing || mSituation.mChanted;
}

// The reasons a way is refused or dear, in the order they are asked: the order is the behaviour.  The first that has a word gives the cost.
// A rule that has a word only about some kinds of way is asked only for those (a bit of the way's kind in the rule's kinds).
// The rules are in this file so that the compiler can put them in line, one after the other, as they were.
EdgeRules::Answer EdgeRules::AskTheRules(EdgeAsk& ask)
{
    const u32 kind = 1u << static_cast<u32>(ask.mEdge->mKind);

    // WaysThatAreRuledOutAtOnce: Ways that are banned, or that a jump or a drop makes too risky, before anything else is asked.
    // A way that was banned (it killed him, or led nowhere) is refused.
    if (const Answer answer = RefuseAWayThatIsBanned(ask))
    {
        return answer;
    }
    // AO: a running jump that catches a rim is taken only where the plain jump to that cell lands by a Slig.
    if (const Answer answer = RefuseARunningJumpToACatchWhereThePlainJumpDoes(ask))
    {
        return answer;
    }
    // AE, saving Mudokons: up a hoist out of a shadow that a Slig walking its beat turns round near is dear (+6000).
    if ((kind & Kinds(EdgeKind::eHoistUp)) != 0)
    {
        if (const Answer answer = MakeAClimbOutOfAShadowDearWhereASligsBeatEnds(ask))
        {
            return answer;
        }
    }
    // AE, saving Mudokons: a running jump up to a ledge whose run-up is in the open along a floor awake Sligs walk is refused.
    if ((kind & Kinds(EdgeKind::eRunJump)) != 0)
    {
        if (const Answer answer = RefuseARunningJumpUpOverTheOpenFloorOfAwakeSligs(ask))
        {
            return answer;
        }
    }
    // A fall down to within three cells of a bird portal that is not open (it scares its doves) is refused.
    if (const Answer answer = RefuseAFallThatScaresABirdPortalsDoves(ask))
    {
        return answer;
    }
    // AE, saving Mudokons: a hop over a scrap of floor is refused while there are Mudokons on the floor it lands on.
    if (const Answer answer = RefuseAHopOverAScrapOfFloorBeforeItsMudokonsAreSaved(ask))
    {
        return answer;
    }
    // AO: a way the flying mines leave no time for, while they are about, is refused.
    if (const Answer answer = RefuseAWayTheFlyingMinesLeaveNoTimeFor(ask))
    {
        return answer;
    }

    // OnTheBeastAndOnTheRun: Getting on the beast he rides; a run from Slogs; the ways the plan limits the search to.
    // Getting on the beast: refused where it is not to be had, else dearer the farther it has to be called over.
    if ((kind & Kinds(EdgeKind::eMount)) != 0)
    {
        if (const Answer answer = PriceGettingOnTheBeast(ask))
        {
            return answer;
        }
    }
    // At a run from Slogs: any running jump to where the jump he was sent to goes is cheap (20).
    if ((kind & Kinds(EdgeKind::eRunJump)) != 0)
    {
        if (const Answer answer = TakeTheJumpToWhereTheFleeingJumpGoes(ask))
        {
            return answer;
        }
    }
    // At a run from Slogs: down onto their floor right by one of them is dear (+5000).
    if (const Answer answer = KeepOffTheFloorOfSlogsHeJustCameUpOff(ask))
    {
        return answer;
    }
    // At a run from Slogs: off the end of a floor a drill is on its way along, the running jump down is cheap (20).
    if ((kind & Kinds(EdgeKind::eRunJump)) != 0)
    {
        if (const Answer answer = MakeTheRunningJumpDownOffAFloorsEndCheapAlongADrill(ask))
        {
            return answer;
        }
    }
    // When the search is limited to some edges, any other way is refused.
    if (const Answer answer = RefuseWaysTheSearchWasNotLimitedTo(ask))
    {
        return answer;
    }

    // UnderSecurityOrbs: Walks and drops onto a screen where a Slig is awake under a security orb.
    // AE: through an open gate on a floor Sligs walk under a security orb, to the side its lever is on, is dear (+3000).
    if ((kind & Kinds(EdgeKind::eWalk, EdgeKind::eRoll)) != 0)
    {
        if (const Answer answer = MakeAWalkThroughAnOpenGateUnderAnOrbDear(ask))
        {
            return answer;
        }
    }
    // AE: a jump or a drop onto a screen where a Slig is awake under a security orb is dear (+4000) where a quiet way down is
    // near.
    if ((kind & Kinds(EdgeKind::eHop, EdgeKind::eFall, EdgeKind::eRunJump)) != 0)
    {
        if (const Answer answer = MakeAJumpOrDropOntoASligsScreenUnderAnOrbDear(ask))
        {
            return answer;
        }
    }

    // JumpsThatWakeOrNeedAFlyingSlig: Running jumps with no stop between, and running jumps that wake a Fleech.
    // Running jumps with no stop between are refused unless a flying Slig is about to get him where he stops.
    if (const Answer answer = RefuseRunningJumpsWithNoStopBetweenWithoutAFlyingSlig(ask))
    {
        return answer;
    }
    // A running jump that starts within nine cells of a Fleech asleep, with none awake to get away from, is refused.
    if ((kind & Kinds(EdgeKind::eRunJump)) != 0)
    {
        if (const Answer answer = RefuseARunningJumpThatWakesAFleech(ask))
        {
            return answer;
        }
    }

    // WaysThatAreShutNow: Ways that a switch, a mine or a trap door shuts for now.
    // A way whose switch is not as it needs to be is refused (dear, where Sligs walk it in pairs), unless it turns over by itself
    // or a lift is there.
    if (const Answer answer = RefuseAWayThatIsShutNow(ask))
    {
        return answer;
    }
    // AO: a way into a mine that is still there, where the beam of an electric wall reaches its cell, is refused.
    if (const Answer answer = RefuseAWayIntoAMineThatIsStillThere(ask))
    {
        return answer;
    }
    // AO: a running jump over several mines of different switches is refused while any of the others is still there.
    if (const Answer answer = RefuseAJumpOverSeveralMinesWhileAnyIsThere(ask))
    {
        return answer;
    }
    // Off a trap door that keeps opening: rolled off to hang from the ledge beyond (cheap), and a hop dear.
    if (const Answer answer = RollOffATrapDoorThatKeepsOpening(ask))
    {
        return answer;
    }

    // FloorsAScrabOrSligsWatch: Floors that a loose Scrab can get at him on, or that Sligs watch.
    // Onto a floor a loose Scrab can get at him on is refused (unless the stretch was timed against the Scrab).
    if (const Answer answer = RefuseOntoAFloorALooseScrabCanGetAtHimOn(ask))
    {
        return answer;
    }
    // AO: onto the cells by a Scrab that was stopped, and the low cells by it, is refused.
    if (const Answer answer = RefuseOntoACellByAScrabThatWasStopped(ask))
    {
        return answer;
    }
    // Onto a floor Sligs watch, with no shadow to go by, is refused where the power to go unseen can be had first.
    if (const Answer answer = RefuseOntoAFloorSligsWatchUnlessUnseen(ask))
    {
        return answer;
    }
    // AO: over a gap to land stood by an awake Slig is dear (+400) where a jump from the same floor catches the ledge instead.
    if (const Answer answer = MakeALandingByASligDearWhereAJumpCatchesTheLedge(ask))
    {
        return answer;
    }

    // ClimbsAndJumpsUp: Climbs and jumps up to a ledge: dear near a flying Slig, cheap where something is after him.
    // A climb that ends within a flying Slig's track is very dear (+30000).
    if ((kind & Kinds(EdgeKind::eRunJump, EdgeKind::eHop)) != 0)
    {
        if (const Answer answer = MakeAClimbByAFlyingSligsTrackDear(ask))
        {
            return answer;
        }
    }
    // AO: a running jump whose run-up starts on the first or last cell of a screen's floor is dear (+100).
    if ((kind & Kinds(EdgeKind::eRunJump)) != 0)
    {
        if (const Answer answer = MakeAJumpFromTheLastCellOfAScreenDear(ask))
        {
            return answer;
        }
    }
    // AE: under a thing that falls again before he is through is dear (+2000), so that the hop over where it lands is taken.
    if (const Answer answer = MakeAWayUnderThingsThatFallAgainDear(ask))
    {
        return answer;
    }
    // AO: the jump up to a ledge off a lift's platform is cheap (70) only for him on that lift.
    if ((kind & Kinds(EdgeKind::eRunJump)) != 0)
    {
        if (const Answer answer = MakeTheJumpOffALiftUpToALedgeCheapOnlyFromTheLift(ask))
        {
            return answer;
        }
    }
    // AO: a jump up a hoist from a stand, with a Scrab after him or over his floor, is cheap (20).
    if ((kind & Kinds(EdgeKind::eRunJump)) != 0)
    {
        if (const Answer answer = TakeAJumpFromAStandUpAHoistWithAScrabAbout(ask))
        {
            return answer;
        }
    }
    // A running jump up a hoist is cheap (20) when bats, a timed way, Slogs, a Scrab, a Slig, a Fleech or Paramites would catch
    // him in the stop and the climb.
    if ((kind & Kinds(EdgeKind::eRunJump)) != 0)
    {
        if (const Answer answer = TakeARunningJumpUpAHoistWhereTheStopAndClimbWouldBeCaught(ask))
        {
            return answer;
        }
    }

    // Lifts: Lifts: onto a platform only where the lift is, and not over a shaft while it is there.
    // Riding away from a lift that is kept at its floor (for a Glukkon, or for the plan) is refused.
    if ((kind & Kinds(EdgeKind::eLift)) != 0)
    {
        if (const Answer answer = RefuseRidingAwayFromALiftThatIsKept(ask))
        {
            return answer;
        }
    }
    // Onto a lift's platform from another shaft is refused where the lift is not at that stop.
    if (const Answer answer = RefuseOntoALiftsPlatformWhereTheLiftIsNot(ask))
    {
        return answer;
    }
    // A jump over the shaft of a lift is refused while the lift is there.
    if (const Answer answer = RefuseAJumpOverALiftShaftWhileTheLiftIsThere(ask))
    {
        return answer;
    }

    // Drills: Hops and jumps along a floor with a drill at work over it.
    // A running jump whose flight goes through where a drill travels is refused (it is timed a cell at a time).
    if ((kind & Kinds(EdgeKind::eRunJump)) != 0)
    {
        if (const Answer answer = RefuseAJumpWhoseFlightGoesThroughADrill(ask))
        {
            return answer;
        }
    }
    // A hop or running jump along a floor with a drill at work over a cell on the way is refused.
    if ((kind & Kinds(EdgeKind::eRunJump, EdgeKind::eHop)) != 0)
    {
        if (const Answer answer = RefuseAHopOverCellsADrillIsOver(ask))
        {
            return answer;
        }
    }

    // FallsAndHopsDown: Falls and hops down: dear where something hears the landing or waits below.
    // AE: a walk off a ledge into a shadow on a floor Sligs are awake on is dear (+300) where a hoist down is.
    if ((kind & Kinds(EdgeKind::eFall)) != 0)
    {
        if (const Answer answer = MakeAFallIntoAShadowDearWhereAHoistDownIs(ask))
        {
            return answer;
        }
    }
    // A standing hop along a floor with a flying Slig about is dear (+30): a running jump is the way.
    if ((kind & Kinds(EdgeKind::eHop)) != 0)
    {
        if (const Answer answer = MakeAStandingHopAlongAFloorWithAFlyingSligDear(ask))
        {
            return answer;
        }
    }
    // A hop off the end of a floor, unseen where Sligs watch, is dear (+60): the run off the end is the way.
    if ((kind & Kinds(EdgeKind::eHop)) != 0)
    {
        if (const Answer answer = MakeAHopOffTheEndOfAFloorDearWhenUnseen(ask))
        {
            return answer;
        }
    }
    // AO: in a timed run through a trap door, the hop off the end is dear (+60): the run off the end is the way.
    if ((kind & Kinds(EdgeKind::eHop)) != 0)
    {
        if (const Answer answer = MakeATimedHopDear(ask))
        {
            return answer;
        }
    }
    // A hop down within 150 px of a pack of Paramites is dear (+400).
    if ((kind & Kinds(EdgeKind::eHop)) != 0)
    {
        if (const Answer answer = MakeAHopDownAmongParamitesDear(ask))
        {
            return answer;
        }
    }
    // Past a drill takes waiting for it, and nerve: dear (+150).
    if (const Answer answer = MakeWaitingForADrillDear(ask))
    {
        return answer;
    }
    // Down onto a floor in front of an awake Slig that faces the landing is refused: it shoots before he is away.
    if (const Answer answer = RefuseDownOntoAFloorInFrontOfASligThatFacesTheLanding(ask))
    {
        return answer;
    }
    // AE: down right by an awake Slig, out of the shadows, where there are Brews to fart it with, is refused.
    if ((kind & Kinds(EdgeKind::eFall, EdgeKind::eHop, EdgeKind::eHoistDown, EdgeKind::eWell, EdgeKind::eRunJump)) != 0)
    {
        if (const Answer answer = RefuseDownRightByASligWhereBrewsAre(ask))
        {
            return answer;
        }
    }
    // AE: a fall or hop down that every Slig on that screen hears is dear (+400), where a hoist down is to be had.
    if ((kind & Kinds(EdgeKind::eFall, EdgeKind::eHop)) != 0)
    {
        if (const Answer answer = MakeALandingHeardByASligOnItsScreenDear(ask))
        {
            return answer;
        }
    }
    // AE: down onto the beat of an awake Slig that never leaves its screen, in the open, is very dear where a hidden cell of that
    // floor is to be had.
    if ((kind & Kinds(EdgeKind::eFall, EdgeKind::eHop, EdgeKind::eHoistDown)) != 0)
    {
        if (const Answer answer = MakeALandingOnTheBeatOfASligThatStaysOnItsScreenDear(ask))
        {
            return answer;
        }
    }

    // ThingsThatWakeOrHuntHim: Fleeches, Slogs, plates and bird portals near where he goes.
    // Up a hoist with a Fleech awake on the screen is dear (+2000): it is up after him in 25 frames.
    if ((kind & Kinds(EdgeKind::eHoistUp, EdgeKind::eRunJump)) != 0)
    {
        if (const Answer answer = MakeAClimbWithAFleechAwakeOnTheScreenDear(ask))
        {
            return answer;
        }
    }
    // A far hop down onto a floor a Slig walks is refused unless it lands in a shadow.
    if ((kind & Kinds(EdgeKind::eHop)) != 0)
    {
        if (const Answer answer = RefuseAFarHopDownOntoAFloorASligWalks(ask))
        {
            return answer;
        }
    }
    // AE: down onto a floor with Slogs up on it is dear (+3000).
    if ((kind & Kinds(EdgeKind::eFall, EdgeKind::eHoistDown, EdgeKind::eHop)) != 0)
    {
        if (const Answer answer = MakeDownOntoAFloorWithSlogsUpOnItDear(ask))
        {
            return answer;
        }
    }
    // AE: walked or run onto a plate that turns on a barrier ahead is dear (+3000), so that it is hopped over.
    if ((kind & Kinds(EdgeKind::eWalk)) != 0)
    {
        if (const Answer answer = MakeWalkingOntoAPlateThatTurnsOnABarrierAheadDear(ask))
        {
            return answer;
        }
    }
    // A landing close by a Fleech asleep is dear (+3000): it wakes at the thud.
    if ((kind & Kinds(EdgeKind::eFall, EdgeKind::eHop)) != 0)
    {
        if (const Answer answer = MakeAFallBesideAFleechAsleepDear(ask))
        {
            return answer;
        }
    }
    // Close by a bird portal its birds fly off, and that is the end of it until the screen comes round again: dear (+3000).
    if (const Answer answer = MakeAWayCloseByABirdPortalDear(ask))
    {
        return answer;
    }
    // On foot into the open floor in front of a still background Slig, too wide to run across before it shoots, is dear (+3000).
    if (const Answer answer = MakeGoingOnFootIntoABackgroundSligsSightDear(ask))
    {
        return answer;
    }

    // GettingOffTheBeastAndPassingSligs: Getting off the beast, and passing an awake Slig along a floor.
    // Off the beast by a screen's edge is refused: it does not stop there.
    if ((kind & Kinds(EdgeKind::eDismount)) != 0)
    {
        if (const Answer answer = RefuseGettingOffTheBeastAtAScreensEdge(ask))
        {
            return answer;
        }
    }
    // Off the beast on the screen of a Slig asleep at its level, or of a background Slig that shoots into the foreground, is
    // dear.
    if ((kind & Kinds(EdgeKind::eDismount)) != 0)
    {
        if (const Answer answer = MakeGettingOffTheBeastOnASligsScreenDear(ask))
        {
            return answer;
        }
    }
    // AE: along a floor past an awake Slig that stands on it, or walks his way, is dear (+3000).
    if ((kind & Kinds(EdgeKind::eWalk)) != 0)
    {
        if (const Answer answer = MakePassingAnAwakeSligAlongAFloorDear(ask))
        {
            return answer;
        }
    }
    return std::nullopt;
}

// What one way costs him: the first rule that has a word gives it
s32 EdgeRules::Cost(EdgeAsk& ask, const NavEdge& e)
{
    ask.Set(e);
    if (const Answer answer = AskTheRules(ask))
    {
        return *answer;
    }
    return e.mCost;
}

NavGraph::EdgeCost EdgeRules::AsCostFunction(const std::shared_ptr<const EdgeSituation>& situation)
{
    // one ask for all the ways: this function is not called from two places at once
    const std::shared_ptr<EdgeAsk> ask = std::make_shared<EdgeAsk>(*situation);
    return [situation, ask](const NavEdge& e) -> s32 { return Cost(*ask, e); };
}

} // namespace Bot
