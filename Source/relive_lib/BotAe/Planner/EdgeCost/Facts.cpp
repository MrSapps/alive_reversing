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

namespace BotAe {

// What the path is, the world, the edges the plan limits it to, whether a way is timed, where he is, and the switch a
// danger let pass.
void Bot::TakeThePlainFacts(EdgeSituation& situation) const
{
    const PathKnowledge* know = mKnow;
    const World* world = &mWorld;
    const std::set<s32>* only = &mOnlyEdges;
    const bool timedRun = TimedRunOn();
    const s32 abeX = mAbe.mX;
    const s32 dangerLet = mAbe.mFrame <= mDangerLetUntil && mDangerLetUntil <= mAbe.mFrame + 10 ? mDangerLet : 0;

    situation.mKnow = know;
    situation.mWorld = world;
    situation.mOnly = only;
    situation.mTimedRun = timedRun;
    situation.mAbeX = abeX;
    situation.mDangerLet = dangerLet;
}

// The switches that turn over by themselves (or that an angry Mudokon at the lever turns over): what they shut is no
// bar.
void Bot::FindTheSwitchesThatKeepTurningOver(EdgeSituation& situation) const
{
    // (switches that keep turning over by themselves, or that an angry Mudokon at the lever turns over as he comes
    // near: what they shut is no bar, it is crossed just after they shut, GoToTask. Zulag 1's trap doors.)
    std::set<s32> cycling;
    // (a switch with no flips seen cycles only through a zone he is in)
    std::array<bool, 256> zoneHere{};
    if (SavesMudokons() && mKnow && IsAe())
    {
        zoneHere = ZonesOver(mKnow->mNav.Input(), mAbe.mX, mAbe.mY);
    }
    for (s32 i = 2; i < 256; i++)
    {
        if (mSwitchFlips[i].empty() && !zoneHere[static_cast<std::size_t>(i)])
        {
            continue;
        }
        if (SwitchCycles(i, nullptr))
        {
            cycling.insert(i);
        }
    }
    for (const Entity& lever : mWorld.mEntities)
    {
        for (const Entity& mud : lever.mKind == EntityKind::eLever ? mWorld.mEntities : NoneOf<Entity>())
        {
            if (mud.mKind == EntityKind::eMudokon && !mud.mGone && Domain::AngryWorker(mud) && std::abs((mud.mLive ? mud.mLiveX : mud.CentreX()) - lever.CentreX()) < 60 && std::abs((mud.mLive ? mud.mLiveY : mud.mY2) - lever.mY2) < 40)
            {
                cycling.insert(lever.mSwitch);
            }
        }
    }

    situation.mCycling = std::move(cycling);
}

// The jump a run from Slogs was sent to, if it was sent in the last 300 frames.
void Bot::FindTheEdgeHeWasSentToFleeBy(EdgeSituation& situation) const
{
    const auto& know = situation.mKnow;

    const s32 fleeEdge = mFleeEdge >= 0 && mAbe.mFrame - mFleeFrame < 300 && mFleeEdge < static_cast<s32>(know->mNav.Edges().size()) ? mFleeEdge : -1;

    situation.mFleeEdge = fleeEdge;
}

// Whether the power to go unseen is in hand for use now, was just chanted, and is used to cross a floor Sligs watch.
void Bot::FindWhetherHeHasThePowerToGoUnseen(EdgeSituation& situation) const
{
    // (the power to go unseen in hand makes a Scrab's floor a way like any other, unless it is kept for a step of
    // the plan that is not at hand yet)
    const bool charged = !(mInvisSaved && !mInvisChantNow);
    const bool chanted = mChargeFrame != 0 && mAbe.mFrame - mChargeFrame < 60;
    // (unseen for a crossing over a floor Sligs watch: the quick ways are the cheap ones)
    const bool unseenRun = mWorld.mInvisible && InvisRun();

    situation.mCharged = charged;
    situation.mChanted = chanted;
    situation.mUnseenRun = unseenRun;
}

// Whether the power to go unseen can be had before a floor Sligs watch is crossed: a lock that gives it, reached with
// no watched floor on the way.
void Bot::FindWhetherThePowerToGoUnseenCanBeHadFirst(EdgeSituation& situation) const
{
    const auto& know = situation.mKnow;

    // A floor Sligs watch is kept off for the power to go unseen only where that power can be had first: a
    // lock that gives it, got to with no watched floor on the way. Where every such lock is past the Sligs
    // they are got by as anywhere else, behind their backs. The Barracks' path 9 (the trophy room): its three
    // ghost locks are at the far end, past the three Sligs by the door.
    bool powerFirst = mWorld.mInvisible || mWorld.mInvisCharge || mWorld.mInvisComing;
    if (!powerFirst && mOnlyEdges.empty())
    {
        const NavGraph& nav = know->mNav;
        std::vector<s32> locks;
        for (const Entity& e : mWorld.mEntities)
        {
            if (e.mKind == EntityKind::eSlapLock && e.mInputs[0] > 0)
            {
                locks.push_back(Domain::UseNode(nav, e, nullptr));
            }
        }
        const s32 start = locks.empty() ? -1 : nav.NodeAt(mAbe.mX, mAbe.mY, mAbe.mHalfScale, 12);
        if (start >= 0)
        {
            std::vector<char> seen(nav.Nodes().size(), 0);
            std::vector<s32> open{start};
            seen[start] = 1;
            while (!open.empty() && !powerFirst)
            {
                const s32 at = open.back();
                open.pop_back();
                powerFirst = std::find(locks.begin(), locks.end(), at) != locks.end();
                const NavNode& from = nav.Nodes()[at];
                for (s32 k = 0; k < from.mEdgeCount; k++)
                {
                    const NavEdge& e = nav.Edges()[from.mFirstEdge + k];
                    const NavNode& to = nav.Nodes()[e.mTo];
                    s32 sw = 0;
                    s32 value = 0;
                    if (seen[e.mTo] || know->mBannedEdges.count(from.mFirstEdge + k) || (nav.Condition(e, &sw, &value) && mWorld.Switch(sw) != value) ||
                        (Domain::SligWatched(nav, mWorld, to.mX, to.mY, to.mHalf) && !Domain::SligWatched(nav, mWorld, from.mX, from.mY, from.mHalf)))
                    {
                        continue;
                    }
                    seen[e.mTo] = 1;
                    open.push_back(e.mTo);
                }
            }
        }
        else
        {
            powerFirst = !locks.empty();
        }
    }

    situation.mPowerFirst = powerFirst;
}

// The boxes of the tracks that flying Sligs fly (and that spawners which are on will let them fly).
void Bot::FindWhereFlyingSligsFly(EdgeSituation& situation) const
{
    const auto& know = situation.mKnow;

    // Where flying Sligs that are about fly (the boxes of their tracks): a climb that ends hung from a ledge by
    // one is dear, he is still there for a second with it over him. The Barracks' path 14: up to the ledge at
    // 787,1420, at the end of the track of the one from the spawner at 775, he was bombed; the way under that
    // ledge is rolled.
    std::vector<std::array<s32, 5>> flierBoxes;
    for (const FlierAt& f : mWorld.mFliers)
    {
        s32 x1 = 0;
        s32 y1 = 0;
        s32 x2 = 0;
        s32 y2 = 0;
        if (Domain::FlierTrack(know->mNav.Input(), f.mX, f.mY - 15, x1, y1, x2, y2, nullptr, nullptr, 3))
        {
            flierBoxes.push_back({x1, y1, x2, y2, f.mHalf ? 1 : 0});
        }
    }
    // (and of the ones spawners that are on have let out, whose screens have not been seen yet: decided a screen
    // off, the jump to that ledge was under way before the flying Slig there was to be seen)
    for (const Entity& spawner : mWorld.mEntities)
    {
        s32 x1 = 0;
        s32 y1 = 0;
        s32 x2 = 0;
        s32 y2 = 0;
        if (spawner.mKind == EntityKind::eFlierSpawner && spawner.mSwitch > 1 && mWorld.Switch(spawner.mSwitch) != 0 && mWorld.mNoFlier.count(spawner.mId) == 0 &&
            Domain::FlierTrack(know->mNav.Input(), spawner.CentreX(), (spawner.mY1 + spawner.mY2) / 2, x1, y1, x2, y2, nullptr, nullptr, 3))
        {
            flierBoxes.push_back({x1, y1, x2, y2, spawner.mHalf ? 1 : 0});
        }
    }

    situation.mFlierBoxes = std::move(flierBoxes);
}

// Where the line that refused the last way is noted, for the log of a way that is not found.
void Bot::FindWhereARefusalIsNoted(EdgeSituation& situation) const
{
    // (which of the reasons below ruled the last edge out, by its line here: for the log of a way not found)
    s32* refused = &mRefusedAt;

    situation.mRefused = refused;
}

// The floors a lift is kept at for a summoned Glukkon whose errand is still to come.
void Bot::FindTheLiftsKeptForAGlukkon(EdgeSituation& situation) const
{
    // (the floors a lift is kept at for a summoned Glukkon whose errand is still to come: not ridden away from by Abe.
    // Zulag 1: brought down for the third one, he rode it back up as his way to where he takes it over.)
    std::vector<s32> keepLiftAt;
    for (const std::string& step : mWorld.mGlukkonSpawn.empty() ? NoneOf<std::string>() : mKeptPlan)
    {
        if (step.find("with the Glukkon") != std::string::npos || step.find("Slig under it") != std::string::npos)
        {
            for (const GlukkonSpawn& spawn : mWorld.mGlukkonSpawn)
            {
                keepLiftAt.push_back(spawn.mY);
            }
            break;
        }
    }

    situation.mKeepLiftAt = std::move(keepLiftAt);
}

// AO: the lifts that wait at a stop the plan needs them at.
void Bot::FindTheLiftsThePlanNeeds(EdgeSituation& situation) const
{
    const auto& know = situation.mKnow;

    // (and the lifts at a stop the plan needs them at: mPlanLiftStops, AO only)
    std::vector<s32> keepShafts;
    for (const s32 stop : mIsAe || !know ? std::vector<s32>{} : mPlanLiftStops)
    {
        if (stop < 0 || stop >= static_cast<s32>(know->mNav.Input().mFeatures.size()))
        {
            continue;
        }
        const NavFeature& f = know->mNav.Input().mFeatures[stop];
        for (const NavNode& n : know->mNav.Nodes())
        {
            if (n.mLiftStop == stop)
            {
                if (mWorld.LiftAtStop(f.mX1, f.mX2, n.mY, f.mA != 0))
                {
                    keepShafts.push_back(stop);
                }
                break;
            }
        }
    }

    situation.mKeepShafts = std::move(keepShafts);
}

// The Sligs whose beat never leaves their screen, with the ends of the beat.
void Bot::FindTheSligsThatNeverLeaveTheirScreen(EdgeSituation& situation) const
{
    // (the Sligs whose beat never leaves his screen, with its ends: Zulag 9's landings onto such a beat)
    std::vector<std::array<s32, 4>> stayers;
    for (const SligAt& slig : mWorld.mSligs)
    {
        s32 lo = 0;
        s32 hi = 0;
        if (!slig.mAsleep && !slig.mPossessed && mKnow && BeatStaysOnScreen(slig) && BeatOf(slig, lo, hi))
        {
            stayers.push_back({lo, hi, slig.mY, slig.mHalf ? 1 : 0});
        }
    }
    // (and by the map's bounds for them: a short beat is not told from watching. Zulag 9's first screen, 512..576.)
    for (const Entity& ent : mKnow ? mWorld.mEntities : NoneOf<Entity>())
    {
        if (ent.mKind == EntityKind::eSlig && !ent.mGone && ent.mSwitch <= 1 && ent.mState != 1 && ent.mBeatMax > ent.mBeatMin &&
            mKnow->mNav.CameraOf(ent.mBeatMin, ent.mY2 - 5) == mKnow->mNav.CameraOf(ent.mBeatMax, ent.mY2 - 5))
        {
            stayers.push_back({ent.mBeatMin, ent.mBeatMax, ent.mY2, ent.mHalf ? 1 : 0});
        }
    }

    situation.mStayers = std::move(stayers);
}

// Where the beast he rides is, and what the Sligs in the background see.
void Bot::FindTheBeastAndTheBackgroundSligs(EdgeSituation& situation) const
{
    // The beast he rides (AO's Elum): got on where it is (Domain::MountFrom), called over to him at a walk's 9 frames a
    // cell (GoToTask::MountStep)
    const s32 mountX = mWorld.mMount.mX;
    // (on foot into the open in front of a still background Slig, too wide to run across before it shoots: Domain::ZSights)
    const std::vector<Domain::ZSight> sights = mKnow ? Domain::ZSights(mKnow->mNav, mWorld) : std::vector<Domain::ZSight>{};

    situation.mMountX = mountX;
    situation.mSights = sights;
}

// AO: the switches of the Sligs that walk a floor of one screen in pairs.
void Bot::FindTheSligsThatWalkInPairs(EdgeSituation& situation) const
{
    // (AO: the switches of the Sligs that walk a floor of one screen in pairs, GameView's MarkAoSligPairs: their stretch is
    // walked dearly with them alive, as Domain plans it (kSligPairWalkCost). The Stock Yards' path 1, the pair of
    // 1289..1639,796 on the only way to the exit: planned through, the way there was refused, "no route", and he stood on
    // the floor of the woken Slig at 4586,218 until it came back and shot him.)
    std::set<s32> sligPairs;
    for (const Entity& slig : !mIsAe && mKnow ? mWorld.mEntities : NoneOf<Entity>())
    {
        if (slig.mKind != EntityKind::eSlig || slig.mGone)
        {
            continue;
        }
        for (const Entity& other : mWorld.mEntities)
        {
            if (&other != &slig && other.mKind == EntityKind::eSlig && !other.mGone && other.mSwitch <= 1 && other.mHalf == slig.mHalf && std::abs(other.mY2 - slig.mY2) <= 10 &&
                other.CentreX() / mKnow->mNav.Input().mCamW == slig.CentreX() / mKnow->mNav.Input().mCamW && other.mY2 / mKnow->mNav.Input().mCamH == slig.mY2 / mKnow->mNav.Input().mCamH)
            {
                sligPairs.insert(World::HazardSwitch(slig.mId));
            }
        }
    }

    situation.mSligPairs = std::move(sligPairs);
}

// AO: the Scrabs that were stopped, facing a wall or a ceiling too low for them, with Abe about.
void Bot::FindTheScrabsThatWereStopped(EdgeSituation& situation) const
{
    // AO: a Scrab that waits before it strikes (ScrabReaches leaves those out: they are timed or run from), after him
    // and stood still facing a wall or a ceiling too low for it on its floor: it was stopped there, and it stays so,
    // facing that way, while he is anywhere about. It has him at once by it, its wait spent, so the cells by it are not
    // gone to from elsewhere; a way round is. The Scrabanian Temple's path 2 (the guide's door #1): after the torch's
    // lever at 1589,798 the Scrab stood at 1489 by the low way of 1514..1564, and had him at the hoist of 1514 on the
    // way to the bells 54 times in a run. Round by the hoist at 340 and the ledges of 706 and 698 he got there with no
    // death: "climb where you see the falling debris. Hang from the ledge until the Scrab moves to the right then climb
    // up and run to the right jumping and grabbing the ledge". (Not by where he is: worked out from him, the cells
    // were left out near it and not far off, and he went to and fro between the two ways for good.)
    std::vector<std::array<s32, 3>> guards;
    for (const ScrabAt& scrab : mIsAe || !mKnow ? NoneOf<ScrabAt>() : mWorld.mScrabs)
    {
        const Entity* en = scrab.mId != 0 ? mWorld.Find(scrab.mId) : nullptr;
        const bool stood = scrab.mMotion == 0 || scrab.mMotion == 26 || scrab.mMotion == 122;
        if (!en || en->mInputs[0] < 30 || !scrab.mChasing || !stood || scrab.mPossessed || scrab.mFighting)
        {
            continue;
        }
        const NavGraph& nav = mKnow->mNav;
        const s32 step = NavGraph::GridStep(scrab.mHalf);
        const s32 dir = scrab.mFacesLeft ? -1 : 1;
        bool stopped = Domain::WallBetween(nav, scrab.mX, scrab.mX + dir * 4 * step, scrab.mY, scrab.mHalf);
        for (s32 k = 1; k <= 3 && !stopped; k++)
        {
            const s32 n = nav.NodeAt(scrab.mX + dir * k * step, scrab.mY, scrab.mHalf, 10);
            stopped = n >= 0 && nav.Nodes()[n].mLow;
        }
        if (stopped)
        {
            guards.push_back({scrab.mX, scrab.mY, scrab.mHalf ? 1 : 0});
        }
    }

    situation.mGuards = std::move(guards);
}

// AE: whether lifts are called back with their levers on this path, and whether this run saves Mudokons.
void Bot::FindWhetherLiftsAreCalledBack(EdgeSituation& situation) const
{
    const auto& know = situation.mKnow;

    // (AE, with lifts called back with their levers here, World::mCallLifts: onto a stop of a lift's mover with the lift there is
    // open whichever way the mover's switch is, as Domain has it)
    const bool callLifts = mIsAe && know && know->mCallLifts;
    const bool savesAe = mIsAe && SavesMudokons();

    situation.mCallLifts = callLifts;
    situation.mSavesAe = savesAe;
}

// Whether any Slig shoots from the background.
void Bot::FindTheSligsThatShootFromTheBackground(EdgeSituation& situation) const
{
    // Sligs that shoot from the background: a cell they see him on costs more than one in cover, and one on
    // their beat (seen whichever way they face) more again, so that of two ways the one with less of the open in
    // it is gone
    bool zSligs = false;
    for (const SligAt& slig : mWorld.mSligs)
    {
        zSligs = zSligs || (slig.mZShoot && !slig.mPossessed);
    }

    situation.mZSligs = zSligs;
}

} // namespace BotAe
