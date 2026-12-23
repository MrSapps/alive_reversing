#pragma once

#include <optional>
#include <functional>

#include <array>

#include "BotRng.hpp"
#include "Checkpoint.hpp"
#include "Lookahead.hpp"
#include "Domain.hpp"
#include "ThrowArc.hpp"
#include "Profile.hpp"
#include "World.hpp"
#include "GameView.hpp"
#include "LevelGraph.hpp"
#include "NavGraph.hpp"
#include "Ask/AskDesk.hpp"
#include "Pilot.hpp"
#include "Effect.hpp"
#include "SligCycle.hpp"
#include "BombCycle.hpp"
#include "Actions/TaskBase.hpp"
#include "Actions/Sligs/FlierClock.hpp"
#include "Moves/Hurry.hpp"
#include <array>
#include <map>
#include <memory>
#include <set>
#include <tuple>
#include <string>
#include <vector>

class BaseMap;

namespace Bot {

class ClearSligTask;
class StepOnTask;

struct UpdateNotes;

struct EdgeSituation;
struct EdgeSpans;

// What the bot has worked out about one path: where Abe can go, and what turned out not to work
struct PathKnowledge final
{
    NavGraph mNav;
    // What each way of the graph passes over, worked out once from the graph when it is first asked about (Planner/EdgeCost/EdgeSpans.hpp)
    mutable std::shared_ptr<const EdgeSpans> mEdgeSpans;
    std::set<s32> mBannedEdges;
    // AO: ways the flying mines leave no time for, and the moving bombs of their screen (World::mMineBlocked)
    std::map<s32, std::vector<u32>> mMineBlocked;
    // How often each way out (an index into the graph's exits) has been gone for
    std::map<s32, s32> mExitUses;
    // With no plan otherwise, Sligs may be taken over across scales here (World::mTakeOverAcross)
    bool mAcrossScales = false;
    // Something was given up here after Abe died at it again and again, and lifts away may be called back with their
    // levers here (World::mCallLifts)
    bool mDeathGiveUp = false;
    bool mCallLifts = false;
    // AE, saving them, the Brewery's path 5: Sligs a flashing wall was pulsed at in vain (ZapPulseTask): not again (World::mZapFailed)
    std::set<u32> mZapFailed;
    // AO, saving them: Sligs that faced where a way down lands and never turned in the wait for it (GoToTask): that way down is
    // then only with them dead (World::mSligNeverTurns)
    std::set<u32> mSligNeverTurns;
    // Throws at a mine (its id, the cell thrown from, how) that missed or killed Abe: not tried again
    std::set<std::tuple<u32, s32, s32>> mBadThrows;
    // AO: throws at a group of mines (the cell thrown from, how) and the mines (their switches) each set off when last
    // thrown (World::mGroupThrowsSeen)
    std::map<std::pair<s32, s32>, std::vector<s32>> mGroupThrowsSeen;
    // Edges kept off once as they go into cells of a drill whose screen was not about yet (GoToTask)
    std::set<s32> mBlindDrillEdges;
    // AE, saving Mudokons: the floors (lines) from which the ways down by a bird portal that scare its doves off are let
    // after all: he was left there with no other way on (FallScaresPortal, Bot::NoWayOut)
    std::set<s32> mDovesLet;
    // AO, saving them: the bird portals (their x) he was sent off the screen of to bring their doves back and has not been off it
    // since, nor had the world put back (Bot::AskDovesOff)
    std::set<s32> mDovesOffAsked;
    // and those he was sent off the screen of whose doves have not been seen back since (a trip made, no doves on his return)
    std::set<s32> mDovesTripped;
    // what scattered the doves of the portal (its x) when they were seen to go, with him on its screen (BirdPortalFacts::ScattersNow then)
    std::map<s32, std::string> mDovesCause;
};

enum class BotState : u8
{
    eIdle,    // nothing to do
    eRunning,
    eDone,    // what it was asked is done
    eStuck,   // it can't go on: see Why()
};

// What the bot remembers of the run so far: what it has seen of the world, where it has been, what it has found
// to work and not. Looking ahead, it is put back with a save (see Lookahead): what a try that was taken back showed
// did not happen. What it learns from failing (a throw that misses, where he keeps dying) is not here: that stays.
// A hop of the flying Slig from cover to cover that lost it
struct FlierLostHop
{
    s32 mFromX = 0;
    s32 mFromY = 0;
    s32 mToX = 0;
    s32 mToY = 0;
};

// A goal set out on: which, from which cell, and what the path's state was (Bot::PathEntrySeen)
// A goal the planner is to plan for: its text (for the log and as the map keys the bot keeps), its facts, and what it is
struct GoalSpec final
{
    std::string first;
    std::vector<Goap::Fact> second;
    GoalId mId;
};

struct GoalStart final
{
    std::string mGoal;
    GoalId mId;
    s32 mNode = -1;
    u64 mSeen = 0;
};

struct BotMemory
{
    s32 mRestFrames = 0;
    u32 mChasedFrame = 0;
    s32 mPackFedFrame = -100000;
    s32 mChasedPath = -1;
    World mWorld;
    // How often each action has failed in all, forgiven or not
    std::map<std::string, s32> mFailedTotal;
    std::map<std::string, s32> mFailedActions;
    // The plan being followed, by its actions' names, and what it is for: kept while it still holds (see Replan)
    std::vector<std::string> mKeptPlan;
    // The lift stops the kept plan needs a lift at (Key::LiftAt in its steps' needs): a lift that is there is not ridden
    // away from on the way (EdgeCostFn). Scrabania's path 6: the lift of 4576 brought down to 1281 for the beast to come
    // down onto, then ridden back up as his way to the beast, again and again.
    std::vector<s32> mPlanLiftStops;
    std::vector<Goap::Fact> mKeptGoal;
    std::string mKeptGoalName;
    GoalId mKeptGoalId;
    bool mKeptForMudokon = false;
    // How many Mudokons could be got at when it was made
    std::size_t mKeptOpen = 0;
    // AO, saving them: the frame it was made on, and whether it was made with a Mudokon's rescue left unplanned (Bot::DropLaterWayOut)
    u32 mKeptMadeAt = 0;
    bool mKeptLeftSaves = false;
    // AE, with every Mudokon to save: the Mudokons (their rescue's fact key) that could be got at and were left as they
    // were for something else when it was made
    std::set<u32> mKeptWanted;
    // ... and those of them (and the ones that stood by them) that have come free since: gone for before any other
    // Mudokon while they can be got at
    std::set<u32> mFreed;
    // AE, killing them: set by Think when it held a kill back for a sad hand (KillWaitsForHand); and the path (level * 1000
    // + path) where that was let after all because nothing else was left to do there
    bool mGriefWaited = false;
    s32 mGriefLet = -1;
    // AE, saving Mudokons: the drills that Mudokons under them were told to step out from under (DrillOffTask)
    std::set<u32> mDrillOffs;
    std::set<std::pair<s32, s32>> mVisitedPaths;
    LevelGraph mLevel;
    FlierClock mFlierClock;
    s32 mFlierClockPath = -1;
    // AE, saving them: each drill's kill box as seen every frame on this path, by its entity (GoToTask::LaneHop finds the
    // stroke's period in it)
    std::map<u32, std::vector<SweepSeen>> mSweepSeen;
    // (the reason there was no getting away from a woken Slig is logged once)
    s32 mFleeWhy = 0;
    // The levels he has been in: going back to one is not getting on
    std::set<s32> mLevelsBeen;
    // The frame each was first come into (not the ones the profile says he has been in): a rewind to before it takes it back
    std::map<s32, u32> mLevelBeenAt;
    // Switches (by path and fact key) that have changed during the run, and the one being tried now
    // (the level and the path, level x 1000 + path: by the path alone, what was tried in FeeCo's path 4 was taken
    // for tried in Bonewerkz' path 4, whose second boiler was left for last in the run from the Mines)
    std::set<std::pair<s32, u32>> mExplored;
    // How often each was planned for and not got (the path, the key)
    std::map<std::pair<s32, u32>, s32> mExploreTries;
    // AE, saving them: how often each Mudokon goal was set out on (the path, the goal) since the last one saved, and
    // the ones given up on for that (Bot::Replan)
    std::map<std::pair<s32, std::string>, s32> mGoalStarts;
    std::set<std::pair<s32, std::string>> mGoalsGivenUp;
    // AO, saving them: the goals set out on of late (the goal, his cell, Bot::PathEntrySeen), for two that undo each other with
    // nothing changed (Bot::GoalsPingPong); the Save goals held back for the other to be done first (the path, the goal), what
    // PathEntrySeen was then, and the ones that were held once already
    // AO, saving them: pulls and through at once that ended with the door shut (the path, the thing pulled): Bot::TimedPullMissed
    std::map<std::pair<s32, std::string>, s32> mTimedMissed;
    std::vector<GoalStart> mGoalStartLog;
    s32 mGoalStartLogPath = -1;
    std::set<std::pair<s32, std::string>> mGoalsHeld;
    u64 mGoalsHeldSeen = 0;
    std::set<std::pair<s32, std::string>> mGoalsOrdered;
    // AE, saving them, the Barracks: the screens (the path, the camera) where a task ran out of steps under Sligs in the
    // background: those Sligs are taken over and burst first there (Bot::PlanGoals)
    std::set<std::pair<s32, s32>> mZStalled;
    // (the edges BanZEdge banned, by level*1000+path and camera)
    std::map<std::pair<s32, s32>, std::set<s32>> mZBans;
    // (the rescued count when given-up goals were last looked at again: Bot::PlanGoals)
    s32 mRevivedAtRescued = -1;
    s32 mGoalStartsRescued = -1;
    // The regions (level x 1000 + path, kRegion value) he has stood in, and how often each has been made for
    std::set<std::pair<s32, s32>> mRegionsBeen;
    // The cells (path, node) he has stood on: the region of each counts as been in, whatever it was then (a
    // trap door's cells are a region of their own once it is shut, and he may have walked over them)
    std::set<std::pair<s32, s32>> mCellsBeen;
    std::map<std::pair<s32, s32>, s32> mRegionTries;
    std::pair<s32, s32> mRegionGoal{0, 0};
    // The path in which any path not yet visited became good enough to leave by
    s32 mNewPathFor = -1;
    // The path in which a door into one not yet been in was found to have all it wants (NoWayOut): on into it,
    // errands open or not
    s32 mNewPathWanted = -1;
    // Where he came into the path he is in. Of two ways out to the same place, the one he has just come in by
    // is not the one meant (a vault's own door is), until nothing else is left to try (mBackFor: in that path)
    std::pair<s32, s32> mArrivedKey{-1, -1};
    s32 mArrivedX = 0;
    s32 mArrivedY = 0;
    s32 mBackFor = -1;
    // How often each path (level, path) has been backed out of
    std::map<std::pair<s32, s32>, s32> mBackOuts;
    // Times all that failed in a path was allowed once more before the end (the level, the path)
    std::map<std::pair<s32, s32>, s32> mLastChances;
    // Times he stood a while with no plan at all before the end (the level, the path)
    std::map<std::pair<s32, s32>, s32> mNoPlanWaits;
    // Scrabs set on each other (ScrabFightTask) in a path (the level, the path), and the most a visit
    std::map<std::pair<s32, s32>, s32> mScrabFights;
    static constexpr s32 kScrabFights = 6;
    u32 mRingDueBy = 0;
    bool mInvisSaved = false;
    bool mInvisChantNow = false;
    bool mInvisChantSoon = false;
    bool mInvisAtOnce = false;
    bool mInvisCross = false;
    bool mInvisRun = false;
    // AE, saving them all: the task at hand is a run of crossings that want him unseen gone in one go (MakeTask's merge)
    bool mUnseenMerged = false;
    bool mWasInvisible = false;
    SligCycle mSligCycle;
    s32 mWarySligKey = -1;
    BombCycle mBombCycle;
    // The rocks lying about to be picked up when he last stood (World::mLooseRocks)
    std::size_t mLooseRocksSeen = 0;
    // Paths (level x 1000 + path) where all there is to look into without leaving the beast behind has been
    std::set<s32> mLookedForMount;
    // Actions with no way for a lift being away, and where the lifts were then (LiftsKey): not tried again before they move
    std::map<std::string, std::string> mLiftAwayFails;
    u32 mDashUntil = 0;
    bool mHoldInvis = false;
    // The frame the power to go unseen was last seen in hand (0: never)
    u32 mChargeFrame = 0;
    u32 mUnseenUse = 0;
    // The path for which why no way out is known has been logged
    s32 mWhyNoWayOut = -1;
    // (and how many things there were to do other than cross when that was last said: said again when it changes)
    s32 mWhyCount = -1;
    u32 mExploring = 0;
    std::string mLastSligs;
    s32 mLastAwakeSligs = 0;
    // Waits in a row for a Glukkon he is in to be done with before something of Abe's own is begun (Replan)
    s32 mGlukkonWaits = 0;
    // Looks in a row at a trance with nothing to be seen that he is in (Replan)
    s32 mTranceWaits = 0;
    // Chants in a row to burst an AO Slig he is in that no task has (Replan)
    s32 mStraySligChants = 0;
    // The frame he was last knocked off his feet (AE's knockback motions)
    u32 mKnockFrame = 0;
    bool mKnocked = false;
    // The frame Hurry's naked Slig was last seen on its way
    u32 mHurryFrame = 0;
    bool mHurrySeen = false;
    // AE, saving them: run until this frame, after a teleporter onto a floor a Slig walks (TeleRun)
    u32 mTeleRunUntil = 0;
    s32 mTeleOffDir = 0;
    u32 mTeleRunFrom = 0;
    u32 mTeleOffDoneAt = 0;
    s32 mTeleLandX = 0;
    s32 mTeleLandY = 0;
    // AE, saving them: where each Slig was seen to turn round (left end, right end) and which way it last faced, kept over
    // rewinds (its beat is the same each time): GoToTask::TeleBehind
    mutable std::map<u32, std::array<s32, 2>> mSligTurnsSeen;
    mutable std::map<u32, bool> mSligFacesSeen;
    s32 mLastMines = 0;
    std::map<s32, s32> mBlockedWalks;
    s32 mLastKilled = 0;
    s32 mLastRescued = 0;
    // What each path off the way was found to be worth, by path
    std::map<s32, SideTrip> mSideTrips;
    // The ways out UsableActions last let through as side trips, by action name
    std::set<std::string> mSideTripExits;
    // A switch a door of another path wants that he left its path without setting (path, switch): no reason to
    // go there again. And the path he was last in, to tell when he leaves one.
    // (level x 1000 + path, switch)
    std::set<std::pair<s32, s32>> mErrandsLeft;
    s32 mErrandPath = -1;
    s32 mErrandLevel = -1;
    s32 mLogicWaits = 0;
    std::map<u32, s32> mReflexTries;
    s32 mSlogTraps = 0;
    // AO: stocking up on rocks before leaving a path with a sack hopped into (PlanAndAct): the rocks thrown down for the
    // sack to give again and the hops into it (SackHopTask) in this path (which one)
    s32 mStockRounds = 0;
    s32 mSackHops = 0;
    // and a rock out of his hands waited for before stocking up (thought again once it is gone)
    bool mStockWaitOut = false;
    s32 mStockPath = -1;
    // AO: when the ring was first set out for before leaving a path for one that wants one brought (by (level x 1000 + path) x 1000
    // + the path it leads to): given up 5000 frames on
    std::map<s32, s32> mRingFetches;
    // AO: out of path mBack (of level mLevel) for the ring of path mVia's giver (Domain's eRingFetch), since frame mSince; mLeft once
    // he is out of mBack. Back in mBack it is done (PlanRingErrand).
    struct RingErrand final
    {
        s32 mLevel = -1;
        s32 mBack = -1;
        s32 mVia = -1;
        s32 mSince = 0;
        bool mLeft = false;
        // WorldStateKey in mBack when he set out
        u64 mKey = 0;
    };
    RingErrand mRingErrand;
    // AO: ring errands given up, by RingErrandKey: the WorldStateKey of the path they were set out from then. Not planned
    // again from that path until something there has changed (RingErrandSpent).
    std::map<s32, u64> mRingErrandsGivenUp;
    static s32 RingErrandKey(s32 level, s32 back, s32 via) { return (level * 1000 + back) * 1000 + via; }
    static bool RingErrandSpent(const std::map<s32, u64>& givenUp, s32 key, u64 stateNow);
    // An action of domain that is a ring errand given up from path back of level, nothing changed since (stateNow): left out
    static bool RingFetchGivenUp(const Domain& domain, const Goap::Action& a, const std::map<s32, u64>& givenUp, s32 level, s32 back, u64 stateNow);
    static constexpr s32 kRingErrandFrames = 8000;
    // AO: out of path mBack (of level mLevel) for grenades from a boom machine some paths off, by way of path mVia (Domain's
    // eGrenadeFetch), since frame mSince; mLeft once he is out of mBack. Back in mBack with grenades it is done (PlanGrenadeErrand).
    // mDry: paths with a boom machine gone to on it and left with none.
    struct GrenadeErrand final
    {
        s32 mLevel = -1;
        s32 mBack = -1;
        s32 mVia = -1;
        s32 mSince = 0;
        bool mLeft = false;
        u64 mKey = 0;
        std::set<s32> mDry;
    };
    GrenadeErrand mGrenadeErrand;
    // Grenade errands given up, by RingErrandKey: as mRingErrandsGivenUp
    std::map<s32, u64> mGrenadeErrandsGivenUp;
    // Paths (level x 1000 + path) whose boom machine was found no way to and back on a grenade errand: not gone to again
    std::set<s32> mGrenadeDryPaths;
    // AO: the paths he has been in (level * 1000 + path): a grenade errand stocks up and goes only where he has been or no Mudokon is
    std::set<s32> mGrenadeBeen;
    static constexpr s32 kGrenadeErrandFrames = 30000;
    s32 mAmbushes = 0;
    // AE: the frame to which a leg begun in a window that is certain that long is not broken off by the flee reflex (MakeFlee)
    u32 mKeepOnUntil = 0;
    s32 mSlogFlees = 0;
    s32 mSlogGuards = 0;
    // Flying Sligs: which way along its track one was last seen to go (it stops at the ends), where the plan's next
    // things to do are, and whether one is to be kept out of the sight of where Abe stands now
    s32 mFlierDir = 0;
    s32 mFlierAt = -1;
    s32 mFlierHides = 0;
    // (AE, saving them: how often a hide in the invisible zone he stood in, at each cell of each path, ended with the flying
    // Slig never gone by: after three it is not begun there again, and the plan is gone on with)
    std::map<std::pair<s32, s32>, s32> mHideFails;
    // (AE, the Brewery's Zulag 13: GateShepherdTask's goes at each pair of doors, since the rescue count was mShepherdRescued)
    std::map<s32, s32> mShepherdRuns;
    s32 mShepherdRescued = -1;
    s32 mFlierLooseNode = -1;
    std::map<std::string, s32> mFlierStuck;
    // (and the things left out for it, with the frame)
    std::map<std::string, s32> mFlierHeld;
    // The name of the plan's next thing to do (its first step not a crossing)
    std::string mPlanThing;
    s32 mPerchKills = 0;
    // (AE, saving them: so many in each path (level*1000+path), not in the whole run: the Barracks used the six by Block 3's
    // path 7, and Suite C's Slig was waited out under its floor until the Mudokons wandered off)
    std::map<s32, s32> mPerchKillsIn;
    std::vector<SligBeat> mBeats;
    u32 mForgaveFrame = 0;
    // Where Abe was when an action last failed: it is left out only while he is still about there
    std::map<std::string, std::pair<s32, s32>> mFailedWhere;
    // (AE, saving them: when a 'no route' failure of an action last counted toward its total, mFailedTotal: the same
    // again from about the same place soon after is the same failure, not another one)
    std::map<std::string, std::pair<u32, std::pair<s32, s32>>> mNoRouteCounted;
    u32 mSeenByScrabAt = 0;
    // AO: Scrabs seen jumping a gap (a chase over floors): they keep after him over gaps, no beat of theirs to time
    std::set<u32> mScrabJumpers;
    // (the height each was at as its jump began)
    std::map<u32, s32> mScrabJumpFrom;
    // By Scrab: where it was last, and the frame it came to stand there (0 while it moves or is not known to have)
    std::map<u32, std::pair<s32, u32>> mScrabStill;
    // (LiftSeenStill: (level and path, lift stop) to the movers' switches then)
    std::map<std::pair<s32, s32>, s32> mLiftsStill;
    std::set<u32> mScrabMoved;
    std::map<u32, std::pair<s32, s32>> mScrabBeat;
    // By Scrab: where it was last frame, and its pace while it goes, in tenths of a pixel a frame
    std::map<u32, std::pair<s32, s32>> mScrabPace;
    // AE: the Sligs seen to stand out a pause facing left (bit 1) and right (bit 2), by path and id (SligAt::mSeenToTurn).
    // Memory, so a try taken back takes the note back too
    std::map<std::pair<s32, u32>, s32> mSligsTurn;
};

// Plays the game: see BOT_DESIGN.md. Updated once per main loop iteration, like Automation, and only ever acts
// between frames by choosing the pad buttons for the next one.
struct Replanning;
struct Stocking;
enum class StockingVerdict;
struct Leaving;
struct Weighing;
enum class WeighingVerdict;
class Bot final : private BotMemory, public AskDesk
{
public:
    // (AE, saving them: a hide that ended three times with the flying Slig never gone by is spent: neither it nor a walk to a shadow is begun there again.
    // The walk from a cell that is itself the shadow ended at once, same frame, again and again, until the stack ran out: the Barracks' path 14, s4 r80)
    static bool HideIsSpent(bool savesMudokons, s32 fails)
    {
        return savesMudokons && fails >= 3;
    }
    // The plan sets the switch of a Slig spawner that has not let its Slig out yet
    static bool PlanLetsOutSligs(const Goap::Plan& plan, const std::vector<Goap::Action>& actions, const World& world);
    // (AE, saving them) No checkpoint while he crouches in a corner under a drill for Fleeches: it could only replay the same death
    static bool NoSaveInShelter(bool saves)
    {
        return false;
    }
    // (AO, saving them) The Mudokons still here whose own rescue was tried and failed (a "Rescue Mudokon#id" in failed), and that
    // goable (no way to it now, or nothing to do for it) does not pass: the ones a round before leaving the path tries again, with the ways ruled out allowed again.
    static std::vector<u32> AoFailedRescuesLeft(const World& world, const std::map<std::string, s32>& failed, const std::function<bool(u32)>& goable);
    static constexpr s32 kAoLeaveRetries = 2;
    static bool NearPortalLanding(const NavGraph& nav, s32 to, s32 n);
    static bool DangerAtLanding(const NavGraph& nav, const std::vector<SlogAt>& slogs, s32 to);
    static bool ZoneRunStartCell(const NavGraph& nav, s32 from, s32 jump, s32 n);
    // (AO) Whether a plan, with the ring's power held, lets it go on a chant for something else (a take-over, a rescue) and
    // blows nothing up with it (no eRingBlast step)
    // The plan of a ring errand where he is (into best), false if there is none (PlanRingErrand)
    bool PlanRingErrand(const Domain& domain, const std::vector<Goap::Action>& actions, Goap::Plan& best);
    // The ring errand in hand given up, and kept in mRingErrandsGivenUp
    void GiveUpRingErrand();
    // The plan of a grenade errand where he is (into best), false if there is none (PlanGrenadeErrand)
    bool PlanGrenadeErrand(const Domain& domain, const std::vector<Goap::Action>& actions, Goap::Plan& best, std::vector<Goap::Fact>& facts);
    void GiveUpGrenadeErrand();
    // The paths of this level a grenade errand is not to go to for a boom machine (mGrenadeDryPaths and the errand's own)
    std::set<s32> GrenadeDry() const;
    // (AO) Paths of the level with Mudokons not yet been in (withMudokons less been), other than here and back: a grenade errand
    // doesn't go into them. The Rupture Farms return's path 15, gone into from 16 for its boom machines before its Mudokons were
    // seen to: 5 of them lost; and Rupture Farms' path 16 from 15 at the start.
    // AO: the paths of level levelName the profile says were been in (been=<level>/<path>)
    static std::set<s32> BeenPaths(const Profile& profile, const std::string& levelName);
    // Whether he is on a ring or grenade errand that is to end back in path `path` of level `level` (a path test is not over while he is)
    bool OnErrandBackTo(s32 level, s32 path) const;
    static std::set<s32> GrenadeNoStock(const std::set<s32>& withMudokons, const std::set<s32>& been, s32 here, s32 back);
    // (AO) The path a grenade errand goes on into from here: towards the nearest boom machine with none in hand (-1 while one of
    // this path is to be got: machineHere), towards the path it is for with some; -1 with no errand
    static s32 GrenadeErrandHop(const LevelGraph& level, s32 path, s32 back, bool have, bool machineHere, const std::set<s32>& dry);
    // (AO) For each path an exit of `path` leads into, how many paths off the nearest boom machine is by way of it (World::mGrenadePaths)
    static std::map<s32, s32> GrenadePaths(const LevelGraph& level, s32 path, const std::vector<s32>& exitPaths, const std::set<s32>& dry = {});
    // (AO) Whether exit `exit` (an index into the graph's exits) of an eExit step leads into backPath: the only way out on a ring errand
    static bool RingErrandExit(const NavGraph& nav, s32 exit, s32 backPath, StepKind kind);
    // (AO) Whether the plan has him take on the Shrykull's power from none (a bird portal's group rescue)
    static bool PlanGainsShrykull(const Goap::Plan& plan, const std::vector<Goap::Action>& actions, const Domain& domain);
    // (AO) The lift stops the plan's steps want their lifts kept at (a lift's Key::LiftAt wanted, a crossing onto a stop)
    static std::vector<s32> PlanLiftStops(const std::vector<s32>& steps, const std::vector<Goap::Action>& actions, const Domain& domain, const NavGraph* nav, bool saves);
    static bool PlanWastesRing(const Goap::Plan& plan, const std::vector<Goap::Action>& actions, const Domain& domain);
    // Saving them: what a save goal's plan is weighed by against another's, tier by tier (SaveGoalBefore)
    struct SaveGoalTiers final
    {
        // (AO) its plan leaves another save goal that has a plan now with none (Domain::StrandsSaves)
        bool mStrandsSaves = false;
        // (AO) its plan goes one way away from a save that is one step from here now (Domain::LeavesAtHand)
        bool mLeavesAtHand = false;
        bool mWastesRing = false;
        bool mGainsShrykull = false;
        bool mLetsOut = false;
        bool mFreed = false;
        s32 mCost = 0;
    };
    // Whether a save goal's plan of tiers a is taken before one of tiers b
    static bool SaveGoalBefore(const SaveGoalTiers& a, const SaveGoalTiers& b);
    // AO, saving them: a take-over by the chant (StepKind::eBurstSlig) by what it is, whatever else its name says it does after:
    // the Slig chanted at and the cell chanted from (0: not one). Each such death counts for all the actions of that take-over,
    // and after kTakeOverDeaths they are all given up in this path: the chant there is what kills him, not what comes after.
    // (The Rupture Farms return's path 16: the take-overs of Slig#9010 from 3537,695 and #9018 from 3487,795 had six deaths
    // under each of their names, "and shoot Slig#10002 and Slig#10016 with it", "and shoot Slig#10016 and Slig#10002", "for
    // Slig#9018 to shoot, then that one", ..., some 760 deaths in four runs.)
    static u64 TakeOverKey(const Domain& domain, const Goap::Action& action);
    static constexpr s32 kTakeOverDeaths = 6;
    // (AO) The plan's walks along a floor lead to a walk into a zone that lets out a Slig to take over: the index into actions of
    // that step, which goes the walks itself, so that the zone set off on the way still has its Slig taken over; else -1
    // AO: whether the Slig of the map's entity id is still asleep: its map state is asleep and no Slig of that id has been seen awake. The map's state
    // stays "asleep" for one that has woken (a hello, a noise), which must not be woken again by a run from its far end. The Stock Yards' path 1: after
    // the word to Slig#8007, Slig#8006 on its beat was "woken" by a run to 4711,1174, along the top floor where it walks.
    static bool SligAsleepNow(const World& world, u32 id);
    // AO, saving them: for a crossing by a hoist up that a greeting from its end follows (its Slig walked off the floor's end, GreetOffTask), the
    // hang it starts from (the hoist's start): the crossing is made as any, the greeting takes over once he hangs there. -1 for any other.
    static s32 ErrandHangOf(const NavGraph& nav, s32 crossEdge, const DomainStep* next);
    static s32 ZoneTakeOverAfterWalks(const Goap::Plan& plan, const std::vector<Goap::Action>& actions, const Domain& domain, const NavGraph& nav);
    Bot();
    ~Bot();

    // Sets one up by hand for the tests of the tasks (BotTests.cpp)
    friend struct BotTestAccess;

    void Update(BaseMap& map, bool betweenFrames);

    void SetSeed(u64 seed)
    {
        mRng.Seed(seed);
    }

    // One Prim at a time, for scripts and tests
    void Do(const Prim& prim);
    void KeepOnUntil(u32 frame)
    {
        mKeepOnUntil = frame;
    }
    // (AE, saving them) An open piece that began with an edge was held for 4,000 frames and no window of it came (OpenPiece, kNoWindow): a typed
    // answer, NoWindowStops, is kept for the edge: the world it was found in. The edge is closed (dear for the planner: another way is taken if
    // there is one) until the world changes in a typed way, not after a time: one of the stops (the awake Sligs of the floor it goes onto) gone,
    // asleep or possessed, a switch changed, another item in hand, or he stands elsewhere. A step that still takes it is not held for a window
    // again: the older rule of the step decides.
    // (AE, saving them) the edges (from node, to node) an open piece found no window for, MarkNoWindow: the world it was found in
    struct NoWindowStops final
    {
        // The awake Slig ids (an index past 1<<20 for one with none) of the floor the edge goes onto
        std::vector<s32> mSligs;
        std::vector<s8> mSwitches;
        s32 mItems = 0;
        s32 mAbeX = 0;
        s32 mAbeY = 0;
        bool Holds(const NoWindowStops& now) const
        {
            return mSligs == now.mSligs && mSwitches == now.mSwitches && mItems == now.mItems && std::abs(mAbeX - now.mAbeX) <= 25 && std::abs(mAbeY - now.mAbeY) <= 20;
        }
    };
    std::map<std::pair<s32, s32>, NoWindowStops> mNoWindow;
    static constexpr s32 kNoWindowCost = 4000;
    static std::vector<s32> OpenSligKey(const World& world, const NavNode& to);
    // The world as the answer reads it, for the edge e of nav, Abe at x, y
    static NoWindowStops NoWindowStopsNow(const NavGraph& nav, const World& world, const NavEdge& e, s32 x, s32 y);
    static bool NoWindowMarkHolds(const std::map<std::pair<s32, s32>, NoWindowStops>& marks, const NavGraph& nav, const World& world, const NavEdge& e, s32 x, s32 y);
    void MarkNoWindow(const NavEdge& e);
    bool NoWindowMarked(const NavEdge& e) const
    {
        return NoWindowMarkHolds(mNoWindow, mKnow->mNav, mWorld, e, mAbe.mX, mAbe.mY);
    }
    // One turn of the bot: a question to the game (Ask/AskDesk) under way is worked on, else Update (Run/BotAsk.cpp)
    void Turn(BaseMap& map, bool betweenFrames);
    bool PilotBusy() const
    {
        return mPilotActive || mPilotPending;
    }
    PilotStatus PilotResult() const
    {
        return mPilotResult;
    }
    const std::string& PilotWhy() const
    {
        return mPilot.Why();
    }

    // Play by a profile until the game is won or the bot is stuck
    void Start(const Profile& profile);
    // Stop playing: the buttons are let go and it does nothing more
    void Stop();
    // What it is doing and what is around, in a few lines: for the log, a stuck report, a person
    std::string Report() const;

    // One task, then idle again
    void Run(std::unique_ptr<Task> task);
    // Go to the floor cell at a world position (made into a task once the path's nav graph is there)
    void GoTo(s32 x, s32 y, bool half);
    BotState State() const
    {
        return mState;
    }
    const std::string& Why() const
    {
        return mWhy;
    }

    // A line per frame from now on: frame, position, motion, buttons
    void StartTrace()
    {
        mTracing = true;
    }
    const std::string& Trace() const
    {
        return mTrace;
    }
    const std::string& LogText() const
    {
        return mLog;
    }
    // The buttons of every frame that counted (what was tried and taken back isn't in it), one "<bits hex>" a line
    // after a "start <game frame>" line. A line with the top bit set was held while a movie ran, to skip it.
    std::string InputsText() const;

    // For tasks
    const AbeState& Abe() const
    {
        return mAbe;
    }
    NavGraph& Nav()
    {
        return mKnow->mNav;
    }
    const NavGraph& Nav() const
    {
        return mKnow->mNav;
    }
    BotRng& Rng()
    {
        return mRng;
    }
    // The Glukkon he is in is sent to its end on purpose (onto a mine): its death is no death of his
    void LetGlukkonGo()
    {
        mGlukkonLetGo = true;
    }
    // A bone tossed over a ring's trap door for a Slog to eat beyond it (SlogRingTask): kept over a replan, which
    // the bone gone from his hand brings
    void NoteRingBone(u32 ring)
    {
        mRingBone = ring;
        mRingBoneFrame = mAbe.mFrame;
    }
    bool RingBoneRecent(u32 ring) const
    {
        return mRingBone == ring && mAbe.mFrame >= mRingBoneFrame && mAbe.mFrame - mRingBoneFrame < 400;
    }
    const World& GetWorld() const
    {
        return mWorld;
    }
    // AO: a Slig he would wait for under the hoist at cell `under` is in the way of the crossing (BeatWayTask::Wanted); the beat way has been asked for from there
    void NoteSligInTheWay(u32 slig, s32 under)
    {
        mWorld.mSligsInTheWay.insert(slig);
        mWorld.mBeatWayAsked.insert(under);
    }
    // AE, a run that saves Mudokons: what has been seen of the map's flying Sligs on this path, every frame, to know
    // their rounds by (WorkTogetherTask, from below)
    const FlierClock& Fliers() const
    {
        return mFlierClock;
    }
    // ... and the drills: what was seen of each, a frame at a time up to now
    const std::map<u32, std::vector<SweepSeen>>& SweepsSeen() const
    {
        return mSweepSeen;
    }
    void LockSlapped(u32 id)
    {
        mWorld.mLocksSlapped.insert(id);
        // (one that gives the power: its ring is with him within some 80 frames, wherever he has got to)
        const Entity* lock = mWorld.Find(id);
        if (lock && lock->mKind == EntityKind::eSlapLock && lock->mInputs[0] > 0 && !mWorld.mInvisCharge && !mWorld.mInvisible)
        {
            mRingDueBy = mAbe.mFrame + 150;
            mWorld.mInvisComing = true;
        }
    }
    // The power to go invisible is being kept for a step of the plan (not used on Fleeches met before it), and
    // the time to use it has come: that step is this one or the next
    bool InvisSaved() const
    {
        return mInvisSaved;
    }
    bool InvisChantNow() const
    {
        return mInvisChantNow;
    }
    // The step that wants him unseen is the one after the step at hand
    // The step at hand wants him unseen in a path of security orbs: the power is got and used at once
    bool InvisAtOnce() const
    {
        return mInvisAtOnce;
    }
    bool InvisChantSoon() const
    {
        return mInvisChantSoon;
    }
    // The thing that step uses (0: it is a crossing, or there is none)
    // The step the power to go unseen is kept for is a crossing (not a thing to be used unseen)
    bool InvisForCrossing() const
    {
        return mInvisCross;
    }
    // AE, saving them all: the task at hand is a run of crossings that want him unseen, gone in one go
    bool UnseenMerged() const
    {
        return mUnseenMerged;
    }
    // He is unseen by a chant made for a crossing: the way is run against the power's clock
    bool InvisRun() const
    {
        // (or he has just become unseen, and the frame's note of it is not made yet)
        return mInvisRun || (mWorld.mInvisible && !mWasInvisible && mInvisCross);
    }
    // A sortie is on (ClearSligTask): while the Slig of a floor is off his screen and walking away, the way
    // along it is taken at a run or a roll with nothing held back for it. Set a few frames at a time.
    // On his way past a Greeter: until that frame nothing is held for a beam, and no rest is taken in cover
    void GreeterGo(u32 untilFrame)
    {
        mGreeterDashUntil = untilFrame;
    }
    bool GreeterGoing() const
    {
        return mAbe.mFrame <= mGreeterDashUntil;
    }
    // On his way into the stretch of a flying Slig to take it over: until that frame the edges that wait for
    // that Slig to be gone (its switch) are open to him
    // AO: running from a Slog to a ledge (RunJumpUp): until that frame, while the running jump's Prim is on, no flight from it
    void SlogRun(u32 untilFrame)
    {
        mSlogRunUntil = untilFrame;
    }
    void LetDanger(s32 sw, u32 untilFrame)
    {
        mDangerLet = sw;
        mDangerLetUntil = untilFrame;
    }
    void Dash(u32 untilFrame)
    {
        mDashUntil = untilFrame;
    }
    bool Dashing() const
    {
        return mAbe.mFrame <= mDashUntil && mDashUntil - mAbe.mFrame < 10;
    }
    // What the Sligs that shoot from the background of his screen have been seen to do
    const BombCycle& GetBombCycle() const
    {
        return mBombCycle;
    }
    // The least frames each Slig of the background has been SEEN to stand (motion 0) before it turned round, 0 until one has been seen
    // (ZWindow's mLeastStand: the data's pause is not used, it begins while the Slig still walks on to its stand)
    s32 LeastStandOf(const SligAt& s) const
    {
        const auto it = mStands.find(StandKey(s));
        return it == mStands.end() ? 0 : it->second.second;
    }
    // The frames it has stood so far in the stand it is in (0 when it is not standing)
    s32 StoodNowOf(const SligAt& s) const
    {
        const auto it = mStands.find(StandKey(s));
        return it == mStands.end() ? 0 : it->second.first;
    }
    static s32 StandKey(const SligAt& s)
    {
        return s.mId != 0 ? static_cast<s32>(s.mId) : -1 - s.mX / 40;
    }
    // One frame of the stand watch: (frames stood so far, the least stand ended in a turn)
    static void NoteStand(std::pair<s32, s32>& t, s32 motion);
    void NoteStands();
    const SligCycle& GetSligCycle() const
    {
        return mSligCycle;
    }
    u32 UnseenUse() const
    {
        return mUnseenUse;
    }
    void ScrabKilled(u32 id)
    {
        mWorld.mScrabsKilled.insert(id);
    }
    void ScrabParked(u32 id, s32 x)
    {
        mWorld.mScrabParked[id] = x;
    }
    // Something has been after him in this path within the last half minute (a pack of Paramites, a crowd of
    // Fleeches): a path that sets them on him once does it again on the next screen, and there is no walking
    // anywhere in it
    // AO: a sack of rocks hopped into (SackHopTask), counted for the stock-up before leaving a path
    void NoteSackHop()
    {
        mSackHops++;
    }
    // AO, saving them: a rescue that Paramites were fed for is done; they are at their meat for a while (Domain::KnockSack)
    void NotePackFed()
    {
        mPackFedFrame = static_cast<s32>(mAbe.mFrame);
    }
    void NoteChased()
    {
        mChasedFrame = mAbe.mFrame;
        mChasedPath = mAbe.mPath;
    }
    // Looking ahead as the profile has it, for all levels or for the one he is in
    bool LookNow() const;
    bool RecentlyChased() const
    {
        return mChasedFrame != 0 && mChasedPath == mAbe.mPath && mAbe.mFrame - mChasedFrame < 900;
    }
    // A wired Mudokon that tags along is slapped from a cell beside it: not gone for where he has no way to one.
    // (Else the reflex throws away the task he is at for a Recruit that fails at once.)
    static bool WiredInReach(const NavGraph& nav, s32 from, s32 mudX, s32 mudY, bool half, const NavGraph::EdgeCost& cost);
    // Not waiting to stand for the first save (there is nothing to go back to before it) with an awake Slig on his screen:
    // no save is made with one near, and standing he is shot.
    // Nor with an awake Slog as near as holds a save off (SlogHoldsSaveOff): the wait can't end in a save, and it comes for him.
    // AE: Abe gone in the final Zulag is the end of the game, for every ending the bot is told to play for (the film plays whatever
    // was saved or killed). Only the Mudokon-saving profiles used to stop there, and an `any` run waited in brewery_ender with no Abe,
    // replayed the Exit 12 times and reported stuck with 1429 deaths.
    static bool GameEndedWithAbeGone(Ending ending, bool automatic, bool running, bool restoring, bool abeValid)
    {
        return false;
    }
    // The first save is not waited for standing still while he is moving on a mount (AO's Elum at a run) or a flying mine is on his screen
    // that can reach where he would stop: what moves comes to him there. AO's Scrabania path 3, loaded riding Elum at a run through
    // three moving bombs: no input for 24 frames, Elum stopped at 490 under one, dead at frame 24, "died with nothing to go back to".
    static bool NoWaitForFirstSaveForWhatMoves(bool riding, const std::vector<BombCycle::Seen>& bombs, s32 x, s32 y, bool half);
    // With no save of its own, a death is waited out for the game's restart (it puts him back at its own continue point), for this many
    // 30-frame looks (600 frames) before the run is called stuck
    static bool WaitsForTheGamesRestart(bool haveCheckpoint, s32 looks)
    {
        return !haveCheckpoint && looks <= 20;
    }
    static bool NoWaitForFirstSave(const NavGraph& nav, const std::vector<SligAt>& sligs, const std::vector<SlogAt>& slogs, s32 x, s32 y, bool half);
    // An awake Slog this near him: no save is made (MaybeCheckpoint), one from there would be gone back to with it at him
    static bool SlogHoldsSaveOff(const SlogAt& slog, s32 x, s32 y);
    // (saving them: nothing to do with no task and no plan is stuck at once, other timings change nothing)
    static bool TryLadderHelps(bool saves, bool hasTask, StuckWhy why);
    // (saving them: an action that failed twice the same way from the same cell is not planned a third time)
    static bool SameFailureAgain(s32 count)
    {
        return count >= 2;
    }
    // The spare bone of a Slogs' floor (Refeed) waits: one still lies, he is on their floor, and the plan's next thing
    // is on that floor at another cell. Thrown there, facing the work, not from where a walk to it happens to end.
    static bool SpareBoneWaits(s32 lying, bool onFloor, bool thingOnFloor, bool atThing)
    {
        return lying >= 1 && onFloor && thingOnFloor && !atThing;
    }
    // Which game he is in
    bool IsAe() const
    {
        return false;
    }
    // A Fleech (its entity) a Scrab was made to kill
    void NoBomb(u32 id)
    {
        mWorld.mNoBomb.insert(id);
    }
    // A switch something else turns over (below 256): how long it was as it is now, the last time it was (0: not
    // seen yet)
    s32 SwitchLasted(s32 sw) const
    {
        if (sw < 0 || sw >= 256 || mSwitchFlips[sw].size() < 3)
        {
            return 0;
        }
        const std::vector<u32>& f = mSwitchFlips[sw];
        const s32 lasted = static_cast<s32>(f[f.size() - 2] - f[f.size() - 3]);
        return lasted > 0 && lasted < 600 && static_cast<s32>(mAbe.mFrame) - static_cast<s32>(f.back()) < 600 ? lasted : 0;
    }
    // A switch something else turns over (below 256): its last turn and the frames between its last two
    bool SwitchRhythm(s32 sw, s32* last, s32* period) const
    {
        if (sw < 0 || sw >= 256 || mSwitchFlips[sw].size() < 2)
        {
            return false;
        }
        const std::vector<u32>& f = mSwitchFlips[sw];
        *last = static_cast<s32>(f.back());
        *period = static_cast<s32>(f.back() - f[f.size() - 2]);
        return *period > 0 && *period < 600 && static_cast<s32>(mAbe.mFrame) - *last < 600;
    }
    // A switch (below 256) that something other than him keeps turning over: three changes or more in the last 600
    // frames. sinceChange: frames since its last. (Zulag 1: the angry Mudokon at its lever opens the trap doors
    // of switch 158 again and again.)
    bool SwitchCycles(s32 sw, s32* sinceChange) const
    {
        if (sw < 0 || sw >= 256)
        {
            return false;
        }
        s32 recent = 0;
        s32 last = -1;
        for (u32 at : mSwitchFlips[sw])
        {
            recent += at <= mAbe.mFrame && mAbe.mFrame - at < 600 ? 1 : 0;
            last = at <= mAbe.mFrame ? static_cast<s32>(at) : last;
        }
        if (sinceChange)
        {
            *sinceChange = last < 0 ? 100000 : static_cast<s32>(mAbe.mFrame) - last;
        }
        return recent >= 3 || ZoneCyclesHere(sw);
    }
    // AE, saving them, Zulag 1: a switch seen to turn over three times within 600 frames, however long ago. What turns
    // it over is only there while its camera is: back from the far side of the level, it had not turned over lately
    // and he was hopped onto the doors of switch 167 (1625..1775) as they opened, 300 times over.
    bool SwitchCycledBefore(s32 sw) const
    {
        return false;
        const std::vector<u32>& f = mSwitchFlips[sw];
        for (std::size_t i = 0; i + 2 < f.size(); i++)
        {
            if (f[i + 2] <= mAbe.mFrame && f[i + 2] - f[i] < 600)
            {
                return true;
            }
        }
        return false;
    }
    // AE, saving them: a switch that the zone he is in toggles over and over (Domain::ZoneCycled), from the moment he is
    // in it, before it has been seen to turn over
    bool ZoneCyclesHere(s32 sw) const;
    // The switches (below 256) with an AE switch zone over x, y: a necessary condition of Domain::ZoneCycled
    static std::array<bool, 256> ZonesOver(const NavInput& in, s32 x, s32 y);
    // AE: the motion detectors' beams about him are all of Greeters a shut slam door keeps from him (BeamHolds)
    bool PennedGreeterBeams() const;
    // AO, saving them: whether he may be sent off the screen of the bird portal at x to bring its doves back. A portal is made anew
    // each time its screen is loaded (BirdPortal's destructor calls TLV_Reset), so a trip off the screen and back always brings its
    // doves back, as many times as it is asked. What is not asked is the same again with no trip made: he has not been off its
    // screen (ForgetDovesOff, on the change of screen) nor had the game put back (DovesOffPutBack).
    // And not a second trip when the first brought no doves back and what scatters them (why: BirdPortalFacts::ScattersNow) is still there.
    bool AskDovesOff(s32 x, const std::string& why = "")
    {
        if (!mKnow || (mKnow->mDovesTripped.count(x) != 0 && !why.empty()))
        {
            return false;
        }
        if (!mKnow->mDovesOffAsked.insert(x).second)
        {
            return false;
        }
        mKnow->mDovesTripped.insert(x);
        return true;
    }
    // The doves of the portal at x are seen to go: what scatters them now, noted. (Gone while he was away: none; the screen made them anew.)
    void NoteDovesGone(s32 x, const std::string& cause)
    {
        if (mKnow)
        {
            mKnow->mDovesCause[x] = cause;
        }
    }
    // What was noted when they went (see NoteDovesGone), "" for none
    std::string DovesCause(s32 x) const
    {
        const auto it = mKnow ? mKnow->mDovesCause.find(x) : decltype(mKnow->mDovesCause.end()){};
        return mKnow && it != mKnow->mDovesCause.end() ? it->second : std::string();
    }
    // The portal at x is seen with its doves: what scattered them is not there
    void DovesSeen(s32 x)
    {
        if (mKnow)
        {
            mKnow->mDovesTripped.erase(x);
            mKnow->mDovesCause.erase(x);
        }
    }
    void ForgetDovesOff(s32 x)
    {
        if (mKnow)
        {
            mKnow->mDovesOffAsked.erase(x);
        }
    }
    // The world put back to a save (a death, a rewind): the portals are as they were saved, doves and all
    void DovesOffPutBack()
    {
        if (mKnow)
        {
            mKnow->mDovesOffAsked.clear();
            mKnow->mDovesTripped.clear();
        }
    }
    // Whether an edge of this path's graph is one he was stopped on and keeps off
    bool Banned(s32 edge) const
    {
        return mKnow && mKnow->mBannedEdges.count(edge) != 0;
    }
    // AE, saving them: a hop of the flying Slig from cover to cover that lost it, for this level and path, kept past
    // the rewinds
    void NoteFlierLostHop(s32 fromX, s32 fromY, s32 toX, s32 toY)
    {
        mFlierLostHops[{mAbe.mLevel, mAbe.mPath}].push_back(FlierLostHop{fromX, fromY, toX, toY});
    }
    const std::vector<FlierLostHop>& FlierLostHops() const
    {
        static const std::vector<FlierLostHop> kNone;
        const auto it = mFlierLostHops.find({mAbe.mLevel, mAbe.mPath});
        return it == mFlierLostHops.end() ? kNone : it->second;
    }
    // AE, saving them: where the flying Slig he had was when it was lost, for this level and path, kept past the rewinds: a place
    // within 40 of one is not a throw or a waiting place again
    void NoteFlierLostAt(s32 x, s32 y)
    {
        mFlierLostAts[{mAbe.mLevel, mAbe.mPath}].push_back({x, y});
    }
    const std::vector<std::pair<s32, s32>>& FlierLostAts() const
    {
        static const std::vector<std::pair<s32, s32>> kNone;
        const auto it = mFlierLostAts.find({mAbe.mLevel, mAbe.mPath});
        return it == mFlierLostAts.end() ? kNone : it->second;
    }
    static bool PlaceWasLost(const std::vector<std::pair<s32, s32>>& lost, s32 x, s32 y, s32 tol = 40)
    {
        for (const auto& p : lost)
        {
            if (std::abs(p.first - x) <= tol && std::abs(p.second - y) <= tol)
            {
                return true;
            }
        }
        return false;
    }
    // Whether a hop from (fromX, fromY) to (toX, toY) is one of these, both ends within tol (that direction only)
    static bool HopWasLost(const std::vector<FlierLostHop>& lost, s32 fromX, s32 fromY, s32 toX, s32 toY, s32 tol = 30)
    {
        for (const FlierLostHop& h : lost)
        {
            if (std::abs(h.mFromX - fromX) <= tol && std::abs(h.mFromY - fromY) <= tol && std::abs(h.mToX - toX) <= tol && std::abs(h.mToY - toY) <= tol)
            {
                return true;
            }
        }
        return false;
    }
    // How many times a hop from (fromX, fromY) to (toX, toY) lost a flying Slig: the match of HopWasLost, counted
    static s32 HopLostCount(const std::vector<FlierLostHop>& lost, s32 fromX, s32 fromY, s32 toX, s32 toY, s32 tol = 30)
    {
        s32 count = 0;
        for (const FlierLostHop& h : lost)
        {
            if (std::abs(h.mFromX - fromX) <= tol && std::abs(h.mFromY - fromY) <= tol && std::abs(h.mToX - toX) <= tol && std::abs(h.mToY - toY) <= tol)
            {
                count++;
            }
        }
        return count;
    }
    // A spawner of flying Sligs (its entity) that he waited at and none came
    void NoFlier(u32 id)
    {
        mWorld.mNoFlier.insert(id);
    }
    void FleechKilled(u32 id)
    {
        mWorld.mFleechKilled.insert(id);
    }
    // Of saves (path key, rescued so far), the newest of those at the end of them in path key: the first after the last
    // rescue there (one with more saved than the one before it), or -1. Where a stuck Zulag 13 goes back to, RewindStuck.
    static s32 FirstSaveAfterRescue(const std::vector<std::pair<s32, s32>>& saves, s32 key);
    // Of saves' path keys, the first of those at the end of them in path key (where he came into it), or -1
    static s32 FirstSaveOfPath(const std::vector<s32>& keys, s32 key);
    // Of saves' path keys, how many are kept when what he was doing is ruled out in path key for good (Bot::Died,
    // RuleOutTheDeadlyAction): up to the first save of the path (where he came into it), so the run goes on from there
    // with another plan; all of them where none is of that path
    static std::size_t RuledOutSavesKept(const std::vector<s32>& keys, s32 key);
    // Into a path again with nothing changed (Bot's path entries, 3rd to 5th time): what was ruled out there for good
    // (RuleOutTheDeadlyAction) is let go with what else was given up, as the only way on may be what it was. The Scrabania
    // temple's path 6 on seed 1: lever 7005 ruled out, the path was gone into 4 times with no plan and the run was STUCK,
    // where without it it went on. The number let go.
    static s32 ForgetRuledOut(std::set<std::pair<s32, std::string>>& ruledOut, s32 key);
    // A save made not looking ahead holds a blank memory: the levels he has been in (and when) are not what it knew
    // then, they are kept from now. RewindTo's ForgetLevelsSince takes back the ones come into since.
    static void KeepLevelsBeen(BotMemory& put, const BotMemory& now, bool hasMemory)
    {
        if (!hasMemory)
        {
            put.mLevelsBeen = now.mLevelsBeen;
            put.mLevelBeenAt = now.mLevelBeenAt;
        }
    }
    // A rewind to `frame`: the levels first come into after it are not ones he has been in
    static void ForgetLevelsSince(std::set<s32>& been, std::map<s32, u32>& at, u32 frame)
    {
        for (auto it = at.begin(); it != at.end();)
        {
            if (it->second > frame)
            {
                been.erase(it->first);
                it = at.erase(it);
            }
            else
            {
                ++it;
            }
        }
    }
    // AE, saving them, Zulag 1 (the Brewery's path 1): its rescue tried for this many failed tries or frames (rewound ones
    // too) is spent: given up, back to where he came in, and the path is left as a run to the ending leaves it
    static constexpr s32 kZulagOneTries = 300;
    static constexpr u32 kZulagOneFrames = 100000;
    static bool ZulagOneSpent(s32 tries, u32 frames);
    // The buttons that say hello and follow me in this game
    u32 SpeakHello() const;
    u32 SpeakFollow() const;
    // AE, a secret: the word due to its Mudokons before the next leg, said where they stand (null if none); SecretWordPending: one is due
    // and he is not yet at rest to say it
    std::unique_ptr<Task> SecretWordStep()
    {
        return SecretMudsStep(true);
    }
    bool SecretWordPending() const
    {
        return mSecretWordPending;
    }
    u32 SpeakSorry() const;
    u32 SpeakSlap() const;
    u32 SpeakWork() const;
    u32 SpeakAll() const;
    u32 SpeakWait() const;
    // (AE, saving them, the Brewery's path 5: Slig sligId was not got by the flashes of its wall: not tried again here, World::mZapFailed)
    void ZapFailed(u32 sligId);
    // AO, saving them: Slig sligId faces where a way down lands and never turned: not waited for again here (World::mSligNeverTurns)
    void SligNeverTurns(u32 sligId);
    // The cell Abe stands in, or -1
    s32 AbeNode() const;
    // (AO) A moving bomb may meet him where he stands within kMineSaveClear frames, or one whose way isn't known yet can:
    // no save is taken then
    bool MineNearSave() const;
    static const s32 kMineSaveClear = 60;
    void BanEdge(s32 edge);
    // A banned edge a way again (one under a saw whose timing a lever has just changed)
    void UnbanEdge(s32 edge);
    // (saving them) That Mudokon's goal given up for the rest of this visit of the path, with why in the log
    void GiveUpMudokon(u32 id, const std::string& why);
    // AE, saving them: banned for the Sligs in the background of the screen of cell `at` (ZWatched), and open again once those
    // are gone (Replan)
    void BanZEdge(s32 edge, s32 at);
    // AO: a way the flying mines leave no time for: kept for the planner as one that wants them gone (World::mMineBlocked)
    // where there are moving bombs on its screen to throw rocks at, else banned. True when it was kept.
    bool MineBlockEdge(s32 edge);
    // (AO, saving them) With no plan at all: the ways the flying mines left no time for are ways again, to be timed afresh. False when there were none.
    bool ForgiveMineBlocks();
    // The Sligs in the background of this screen are timed against by where they are on their beats from now on, SligCycle::SetWary
    void WaryOfTheseSligs()
    {
        mWarySligKey = mSligCycle.Key();
        mSligCycle.SetWary(SavesMudokons());
    }
    void KeepDeadly();
    void BanTheWayIn(StuckWhy why);
    // The first time only for that edge: banned as one that goes into cells of a drill not about yet
    bool BanBlindDrill(s32 edge)
    {
        if (!mKnow || edge < 0 || !mKnow->mBlindDrillEdges.insert(edge).second)
        {
            return false;
        }
        BanEdge(edge);
        return true;
    }
    // The line of EdgeCostFn that ruled the last edge out (for the log)
    s32 RefusedAt() const
    {
        return mRefusedAt;
    }
    // AO: the leg ZCrossing began that goes on past the goal of its task, for the next task's (ZCrossing::Leg)
    ZCrossing::Leg& ZLeg()
    {
        return mZLeg;
    }
    // RefusedAt for onto the stop of a lift that isn't there
    static const s32 kRefusedLiftAway = 1;
    // The edges a way has to keep to for now, and no others (empty: any). For a stretch that was timed edge by edge.
    void KeepTo(const std::set<s32>& edges)
    {
        mOnlyEdges = edges;
    }
    bool KeepsTo() const
    {
        return !mOnlyEdges.empty();
    }
    // AO: the task in hand is out of the shadow in a window it timed against the Slig's beat (DisarmTask's slap): the reflex off a Slig's
    // floor stands down for the next 40 frames (the steps it takes are long), the task aborts on its own facts
    void HoldWindow()
    {
        mWindowUntil = mAbe.mFrame + 40;
    }
    bool InWindow() const
    {
        return mWindowUntil != 0 && mAbe.mFrame <= mWindowUntil;
    }
    // AO: nothing held while the camera changes, so he comes onto the next screen standing (ScrabWellLureTask's dash
    // to a hoist he turns for, just past the screen's edge)
    void LetGoOnScreenChange(bool letGo)
    {
        mLetGoOnScreenChange = letGo;
    }
    // The power to go unseen is not chanted for on the way: the task at hand does that itself, where it wants it
    void HoldInvis(bool hold)
    {
        mHoldInvis = hold;
    }
    bool HoldsInvis() const
    {
        return mHoldInvis;
    }
    // The frame Abe was last where a Scrab that waits before it strikes could see him (0: never). For 210 frames
    // after that it is still after him, and strikes without waiting (Scrab::Brain_1_ChasingEnemy).
    u32 SeenByScrabAt() const
    {
        return mSeenByScrabAt;
    }
    // AO: whether this Scrab has been seen to jump a gap after him (mScrabJumpers)
    bool ScrabJumps(u32 id) const
    {
        return mScrabJumpers.count(id) != 0;
    }
    // The ends of a Scrab's beat as seen: the last two places it has stopped at while it was not after him. False
    // until it has been seen to stop at both.
    bool ScrabBeat(u32 id, s32& lo, s32& hi) const
    {
        const auto it = mScrabBeat.find(id);
        if (it == mScrabBeat.end() || std::abs(it->second.second - it->second.first) < 100)
        {
            return false;
        }
        lo = std::min(it->second.first, it->second.second);
        hi = std::max(it->second.first, it->second.second);
        return true;
    }
    // A lift stop a mover works, watched a while with its lift staying put, as the movers' switches were then
    // (GoToTask): not watched again for every walk that looks ahead to it. (The final Zulag: the lifts of
    // 1237,1240, watched 130 frames on the way to the Mudokons and 130 again leading them.)
    bool LiftSeenStill(s32 stop, s32 switches) const
    {
        const auto it = mLiftsStill.find({mAbe.mLevel * 1000 + mAbe.mPath, stop});
        return it != mLiftsStill.end() && it->second == switches;
    }
    void NoteLiftStill(s32 stop, s32 switches)
    {
        mLiftsStill[{mAbe.mLevel * 1000 + mAbe.mPath, stop}] = switches;
    }
    // The frame from which a Scrab has stood where it is (0: not known, or it moves)
    // How fast a Scrab goes about its beat, in tenths of a pixel a frame (0: not seen to go yet)
    s32 ScrabPace10(u32 id) const
    {
        const auto it = mScrabPace.find(id);
        return it == mScrabPace.end() ? 0 : it->second.second;
    }
    u32 ScrabStillSince(u32 id) const
    {
        const auto it = mScrabStill.find(id);
        return it == mScrabStill.end() ? 0 : it->second.second;
    }
    // A walk along an edge got nowhere: true from the second time on
    bool NoteBlocked(s32 edge)
    {
        return ++mBlockedWalks[edge] >= 2;
    }
    // A rock is about to be thrown at a mine: what comes of it is kept. A death before one of the other two is
    // called is put down to the throw.
    // Setting off past a drill now. A death soon after is put down to the timing, which the next try shifts.
    void SweepBegun()
    {
        mSweepPending = true;
        mSweepFrame = mAbe.mFrame;
        mSweepScreen = SweepScreen();
    }
    // Going for a drill's lever: no going for another's on the way there
    void StoppingSweep()
    {
        mSweepStopFrame = static_cast<s32>(mAbe.mFrame);
    }
    // AO, in a timed run: a hop down off the end of a floor, which the run off the end beats by the hop's crouch and spring
    static bool AoTimedHopSlow(bool timedRun, const NavEdge& e, const NavNode& from, const NavNode& to)
    {
        return timedRun && e.mKind == EdgeKind::eHop && to.mY > from.mY + 20;
    }
    // "Stop it!" for Mudokons upset between slaps (StopItTask::Angry): a fight only when he is saving them. Killing them,
    // the ones upset are upset at him for a kill, and the reflex took ~1,190 of every 1,500 frames, so the kill never got done
    // (kill_all, the Bonewerkz ender's path 12: 2,258 rounds). Slapping and showered ones are stopped under both.
    static bool AngerBetweenSlapsIsAFight(Ending ending)
    {
        return ending != Ending::eKillAll;
    }
    // AE, the ending played for wants every Mudokon dead: one led as for a rescue is killed once it follows (RescueTask)
    bool KillsLed() const
    {
        return false;
    }
    // AE, killing them: a Mudokon's death is heard by every sad one on its screen (Mudokon.cpp: kEventMudokonDied ->
    // eSuicidal_4, same camera and scale, Events.cpp IsEventInRange), which then beats itself dead. So a kill waits while
    // one of those is still wanted as it is (a hand for a set of wheels, a lever): the Barracks' path 13, #15005 slapped dead
    // and #15003, the third hand for the wheels of 165, dead with it, ka/k10.
    static bool KillWaitsForHand(bool kills, bool victimWanted, bool handSad, bool sameScale, s32 victimCam, s32 handCam)
    {
        return kills && !victimWanted && handSad && sameScale && victimCam >= 0 && victimCam == handCam;
    }
    // A task that goes where one hit is certain (a run past a Slig that hears it): the first hit of his health in the next `frames` is no
    // failed try, whether looking ahead or not. A second one is.
    void ExpectAHit(s32 frames)
    {
        mHitExpectedUntil = mAbe.mFrame + static_cast<u32>(frames);
    }
    // Whether a hit at this frame is the one expected (until: ExpectAHit's end, 0 when none): it is used up whether it is or not
    static bool HitExpected(u32 frame, u32& until)
    {
        const bool expected = until != 0 && frame <= until;
        until = 0;
        return expected;
    }
    // The ending played for wants every Mudokon alive
    // (AE, killing them too: the ways found for saving them all, through every path and its secrets, are the ways for
    // killing them all as well. Off, kill_all was stuck in the Mines' path 1 and died at Mudomo vault 12's Paramite.)
    bool SavesMudokons() const
    {
        return mProfile.mEnding == Ending::eSaveAll;
    }
    // AE, saving them: the ways down onto node's floor that a bird portal's doves keep him from (FallScaresPortal) let
    // for the rest of the visit (PathKnowledge::mDovesLet), for a task whose lever is down there and off the portal's
    // screen again after (WallFryTask)
    void LetDovesDownTo(s32 node);
    bool LetDovesFromHere();
    void SayStandUp(const Prim& prim, const std::string& who);
    std::string mStandUpSaid;
    // In a secret gone into by a bird portal past a Scrab (mSecretPortal; not one gone into by a well)
    bool InScrabSecret() const
    {
        return mSecretPortal >= 0 && mSecretPortal != kSecretByWell;
    }
    bool MayStopSweep() const
    {
        const s32 since = static_cast<s32>(mAbe.mFrame) - mSweepStopFrame;
        return since > 600 || since < 0;
    }
    // Frames Abe is taken to be later (negative: sooner) past a drill than worked out: what the tries so far taught
    s32 SweepLate() const;
    // A throw that missed is taken back (the game put back to before it), so the rock isn't lost: what was
    // learnt from it stays
    void WantMissRewind()
    {
        mMissRewind = true;
    }
    // A Mudokon the task can't do without has been killed: taken back to before it died, to be gone about a
    // little later (RewindLoss)
    // A way out of the path is being gone for (ExitTask)
    void ExitTaken(s32 exit)
    {
        if (mKnow)
        {
            mKnow->mExitUses[exit]++;
        }
    }
    // A flying Slig lost with its spawner off: rewound to before the loss when the plan made after it has fewer Mudokons to
    // save than the plan before (nothing of his turns the spawner on again), and there are tries left
    static bool LossCostsMudokons(s32 saveGoalsWithNoPlanBefore, s32 saveGoalsWithNoPlanNow, s32 rewindsUsed, s32 cap)
    {
        return saveGoalsWithNoPlanNow > saveGoalsWithNoPlanBefore && rewindsUsed < cap;
    }
    // The lifts' places after a rewind: the save's, one that is not in it is dropped (LiftAtStop then takes its start)
    static std::vector<LiftAt> LiftsAfterRewind(const std::vector<LiftAt>& saved)
    {
        return saved;
    }
    // The loss rewinds are counted by path when saving them (8 a path), else all together under 0
    // and by the action that lost it: a flying Slig lost for one lever no longer takes a try from the next one's
    static s32 LossRewindKey(bool saves, s32 level, s32 path, const std::string& action = std::string())
    {
        if (!saves)
        {
            return 0;
        }
        u32 hash = 2166136261u;
        for (const char c : action)
        {
            hash = (hash ^ static_cast<u8>(c)) * 16777619u;
        }
        return level * 1000 + path + (action.empty() ? 0 : static_cast<s32>(hash % 10000u + 1u) * 100000);
    }
    // The save a loss is rewound to: the last made 20 frames or more before it, and one further back for each try before
    // that ended on the same frame (the hold of the tries did nothing, the lost thing came at the same frame: it was the same
    // try over again). -1 when there is none.
    // (notAfter, when not 0: a save made inside the task that lost it holds the world half-way through it and the plan from
    // there is another one, so the last save made at or before the frame the task began, the first if none is, and the tries
    // that ended on the same frame further back from that)
    static s32 LossRewindTarget(const std::vector<s32>& saveFrames, s32 killFrame, s32 sameKillTries, s32 notAfter = 0)
    {
        s32 at = -1;
        for (size_t i = 0; i < saveFrames.size(); i++)
        {
            if (saveFrames[i] + 20 <= killFrame && (notAfter == 0 || saveFrames[i] <= notAfter))
            {
                at = static_cast<s32>(i);
            }
        }
        if (at < 0 && notAfter != 0 && !saveFrames.empty() && saveFrames[0] + 20 <= killFrame)
        {
            at = 0;
        }
        return at < 0 ? -1 : std::max(0, at - sameKillTries);
    }
    // The frame the last flying Slig went from the world, when none of them was his (0: none gone, or one still about, or
    // possessed): `was` kept while there are none, set to `frame` on the frame the last one went
    static u32 FliersGoneAt(u32 was, bool anyBefore, bool anyNow, bool flownNow, u32 frame)
    {
        if (anyNow || flownNow)
        {
            return 0;
        }
        return anyBefore ? frame : was;
    }
    u32 FliersGoneAt() const
    {
        return mFliersGoneAt;
    }
    // A flying Slig seen to go: a use of its spawner's lever that has been counted since is not done over and over (UsesDoneAfter)
    void NoteFlierSeenGone()
    {
        mFliersSeenGone++;
    }
    // (AE, saving them) What a path cost on the last visit is forgotten as it is come into anew: its goals given up, the uses
    // counted, the stuck rewinds
    void ForgetVisit(s32 level, s32 path);
    // One more use of the action counted (UsesDoneAfter): the count now
    s32 CountUse(const std::string& key);
    // (AE, saving them) A flying Slig that a spawner's lever replaces may be spent on another flying Slig that is a permanent danger on
    // the way, when none place that is out of its fire can be found: ours dies with it, the lever gives the next. Never one that
    // no lever brings again (the map's own flying Slig, of no spawner).
    static bool FlierMaySpend(bool fromSpawnerOfLever, bool noSafePlace)
    {
        return fromSpawnerOfLever && noSafePlace;
    }
    // A foe seen to go (its entity, or 0) after our grenade: stays out of the plan until the world is put back by a rewind
    void NoteFoeKilled(u32 entity)
    {
        mFoesKilled[entity] = mRestores;
    }
    bool FoeKilled(u32 entity) const
    {
        const auto at = mFoesKilled.find(entity);
        return entity != 0 && at != mFoesKilled.end() && at->second == mRestores;
    }
    void NoteFlierLoss(u32 at)
    {
        mFlierLossAt = at;
        mFlierLossAction = mTaskAction;
        mFlierLossMisses = mSaveMissesAtTaskStart;
        mFlierLossTaskBegan = mTaskBeganAt;
    }
    // (at: when it was lost, where that is not a Mudokon's death, which is seen as it happens; notAfter: the frame of the task
    // that lost it, which the rewind goes back to before, 0 for none)
    void WantLossRewind(u32 at = 0, u32 notAfter = 0)
    {
        mLossRewind = true;
        mLossAction = mTaskAction;
        mLossNotAfter = notAfter;
        if (at != 0)
        {
            mKillFrame = at;
        }
    }
    // It is over with nothing learnt from it
    void ThrowOver()
    {
        mThrowPending = false;
    }
    void ThrowBegun(u32 mine, const ThrowSpot& spot);
    // A motion detector's beam would come over Abe before what the pilot is at is done: he keeps still (or comes
    // to a stop) until it has gone by
    bool BeamHolds() const;
    // Held up by a beam for a long time (a step never fits between its passes): a roll of a few cells right
    // behind it instead. True if one was begun.
    bool BeamRoll();
    s32 mBeamHeld = 0;
    bool mBeamRolling = false;
    s32 mBeamToX = 0;
    void ThrowMissed();
    // AO: the throw at a group of mines from that cell, that way, set off the mines of these switches: what it is planned
    // to do from then on in this path (whichever of its mines it is aimed at: it is the same throw)
    void GroupThrowSeen(s32 node, s32 kind, std::vector<s32> gone)
    {
        if (mKnow)
        {
            mKnow->mGroupThrowsSeen[{node, kind}] = std::move(gone);
        }
    }
    void ThrowHit();
    bool ThrowIsBad(u32 mine, const ThrowSpot& spot) const;
    // The frames a failed try is charged: those since the newest save, or since the try began when that is more (a stall of thousands
    // of frames takes a save every 30, each of them a few frames old at the failure)
    static s32 TryCost(s32 sinceSave, u32 now, u32 began)
    {
        return std::max(sinceSave, began > 0 && now > began ? static_cast<s32>(now - began) : 0);
    }
    // A grenade thrown at a Slig from a cell, that way, missed it: kept in the path's memory, which a rewind leaves alone
    void NoteSligThrowMissed(u32 slig, s32 node, ThrowSpot::Kind kind)
    {
        if (mKnow)
        {
            mKnow->mBadThrows.insert(std::make_tuple(slig, node, static_cast<s32>(kind)));
        }
    }
    bool SligThrowIsBad(u32 slig, s32 node, ThrowSpot::Kind kind) const
    {
        return mKnow && mKnow->mBadThrows.count(std::make_tuple(slig, node, static_cast<s32>(kind))) != 0;
    }
    // The edge Abe is on his way along (-1: none), so a death can be laid at its door: two and it is banned
    void SetCurrentEdge(s32 edge)
    {
        mCurrentEdge = edge;
        // (AO, saving them: a portal, well, teleporter, door or drop with no way back, as the one-way step he took last
        // in this path: Bot::RewindStuck)
        if (SavesMudokons() && mKnow && edge >= 0)
        {
            const NavEdge& e = mKnow->mNav.Edges()[static_cast<std::size_t>(edge)];
            if (e.mKind == EdgeKind::ePortal || e.mKind == EdgeKind::eWell || e.mKind == EdgeKind::eTeleport || e.mKind == EdgeKind::eDoor || e.mKind == EdgeKind::eFall)
            {
                std::vector<s32> back;
                if (!mKnow->mNav.FindPath(e.mTo, e.mFrom, [](const NavEdge& x) { return x.mCost; }, back))
                {
                    mLastOneWay = {mAbe.mLevel * 1000 + mAbe.mPath, edge};
                }
            }
        }
    }
    // pastScrabs: without the rule that keeps him off a floor a loose Scrab can get at him on
    // (`inTheOpen`: with what the Sligs in the background see of a way added to it, for the way GoToTask goes)
    // (pastFacing: with the drops down in front of a Slig that faces the landing let be, to tell a way that is
    // only shut for now from none)
    NavGraph::EdgeCost EdgeCostFn(bool pastScrabs = false, bool inTheOpen = false, bool pastFacing = false) const;
    // The same cost, each edge of the nav graph worked out once: for a stretch of code that runs many searches over a world that does not change
    // in it (nothing in it may change the Bot or the world: it is the callers' const Bot&). The line EdgeCostFn left in RefusedAt() by an edge
    // is left again when the edge is asked a second time, so the last refusal is the same as with no memo.
    NavGraph::EdgeCost MemoEdgeCost(NavGraph::EdgeCost inner) const;
    // AE: the cells of a running jump's run-up out in the open on a screen whose floor an awake Slig walks
    static s32 OpenRunUnderSligs(const NavGraph& nav, const World& world, const NavEdge& e);
    static bool OntoDovesScreen(const NavGraph& nav, const World& world, s32 node);
    // A way down by a bird portal not open that scares its doves off (AO: or a hoist onto its floor where another doesn't)
    static bool FallScaresPortal(const NavGraph& nav, const World& world, const NavEdge& e, const std::set<s32>* let, bool* dear = nullptr);
    static bool BeatEndsBy(const NavGraph& nav, const World& world, s32 node);
    void Log(const std::string& text);
    // What the presses of the pad were seen to do (EffectCheck): fed each frame with the buttons that go in
    const EffectCheck& Effects() const
    {
        return mEffects;
    }
    // AE, saving them: a save let be made over the next frames with a Slog awake near and Sligs on the screen, a task's
    // that has just got its Mudokon through from where they always are (SlogPenTask: the pen's Slog under him, the
    // Sligs of the background over it; with no save after it, a death on the next goal went back to before the pen)
    void SaveSoon(s32 frames)
    {
        mSaveSoonUntil = mAbe.mFrame + frames;
    }
    // AE, saving them: no save while a task holds them (one with Mudokons in tow that a death would put back to without them):
    // set each frame by the task, to the frame it holds until
    void HoldCheckpoints(u32 untilFrame)
    {
        mHoldCheckpointsUntil = untilFrame;
    }
    static bool CheckpointsHeld(u32 frame, u32 until)
    {
        return until != 0 && frame <= until;
    }
    // AE, saving them: the frames a task stands where it goes for (the floor's Sligs are to leave him unseen that long there), 0 none
    void SetGoalStandFrames(s32 n)
    {
        mGoalStandFrames = n;
    }
    s32 GoalStandFrames() const
    {
        return mGoalStandFrames;
    }
    // See World::QuietFrames, with the beats this run has seen
    s32 QuietFrames(s32 x, s32 y, bool half) const;
    // AE: the frames before a Slig of that floor has its point on the screen shown (World::QuietForWord)
    s32 QuietForWord(s32 y, bool half) const;
    // Whether a flying Slig is coming Abe's way, is on his screen, or is on the side of him he has to go to
    bool FlierThreat() const;
    // A move as it is made with a flying Slig near: run, and keenly
    Prim Keen(Prim prim) const;
    // A naked Slig on his screen and his floor is on its way to a locker for a gun (its panic switch is on), or
    // was a moment ago: what there is to do on that floor is done at a run before it has one, or as it has just
    // come by it (armed, it stands 15 frames and shoots only at what is a cell in front of it: Slig's
    // Brain_32_Inactive)
    bool Hurry() const;
    // AE, saving them: what is walked is run until that frame (a teleporter onto a floor a Slig walks: off it at a run,
    // Bonewerkz' Secret 22)
    // (dir: -1 or 1, the way on from where it lets him out is off its screen that way along that floor: off the end of it at
    // a run as he lands, whatever the step after; 0 none)
    void TeleRun(u32 until, s32 dir = 0, s32 landX = 0, s32 landY = 0)
    {
        mTeleRunFrom = mAbe.mFrame;
        mTeleRunUntil = until;
        mTeleOffDir = dir;
        mTeleLandX = landX;
        mTeleLandY = landY;
    }
    s32 TeleOffDir() const
    {
        return TeleRunning() ? mTeleOffDir : 0;
    }
    s32 TeleLandX() const
    {
        return mTeleLandX;
    }
    s32 TeleLandY() const
    {
        return mTeleLandY;
    }
    void TeleOffTaken()
    {
        mTeleOffDir = 0;
    }
    // (that run off is over, at this frame: the step of the teleporter itself, whichever task ran it, is done)
    void TeleOffDone(u32 frame)
    {
        mTeleOffDoneAt = frame;
    }
    u32 TeleOffDoneAt() const
    {
        return mTeleOffDoneAt;
    }
    std::map<u32, std::array<s32, 2>>& SligTurnsSeen() const
    {
        return mSligTurnsSeen;
    }
    std::map<u32, bool>& SligFacesSeen() const
    {
        return mSligFacesSeen;
    }
    bool TeleRunning() const
    {
        // (not after a rewind to before it was set)
        return mTeleRunUntil != 0 && mAbe.mFrame >= mTeleRunFrom && mAbe.mFrame < mTeleRunUntil;
    }
    // He was knocked off his feet within this many frames (an orb's bolt at a chant does that): a move that came
    // to nothing then says nothing about the way
    bool KnockedLately(u32 frames) const
    {
        return mKnocked && mAbe.mFrame - mKnockFrame <= frames;
    }
    // A flying Slig that stays on his screen is not hidden from any more, for as long as it is on it: what there is
    // to do is done at a run between its grenades (HideTask)
    // AE, saving them, Zulag 2: a spawner's flying Sligs after him (Bot::MakeReflex, the bans of ways he died on)
    bool Zulag2Chase() const;
    void FlierDash(bool on)
    {
        mFlierDash = on;
    }
    // Through something that shuts by itself (TimedDoorTask): the ways are weighed by how long they take
    void TimedRun(bool on)
    {
        mTimedRun = on;
    }
    // In a hurry for the next frames: a bone thrown to Slogs is eaten in that time, and the way on is
    // through what it keeps them from
    // (slogs: it is a bone's time, see BoneRunOn)
    void RunFor(s32 frames, bool slogs = false)
    {
        mRunUntil = Hurry::Until(static_cast<s32>(mAbe.mFrame), frames);
        mRunSetAt = static_cast<s32>(mAbe.mFrame);
        mRunPath = mAbe.mLevel * 1000 + mAbe.mPath;
        mRunSlogs = slogs;
    }
    // A switch that keeps turning over, or whose lever an angry Mudokon works
    bool SwitchTurns(s32 sw) const;
    // One whose lever an angry Mudokon works
    bool WorkerTurns(s32 sw) const;
    // A cell that is no place to stop on: on a trap door of such a switch, or within reach of an electric wall of
    // one (Zulag 6)
    bool NoStopAt(s32 node) const;
    // AO: a cell in the gap past a screen's edge, where he can't stand, that a walk goes on from to the next screen: the cell
    // that walk comes out at. Any other: the cell itself.
    s32 PastScreenGap(s32 node, bool log);
    s32 PastRunningDrills(s32 to, s32 fromX);
    // The cell a walk to `to` from fromX goes on to along the same floor so as not to end where a drill or saw at work gets
    // him, or `to`. AE, saving them: under a drill that runs (GoToTask::SweepOver). AO, saving them: where a meat saw seen
    // about (World::mSweeps) comes down on him standing in the next 200 frames.
    static s32 PastSweptCells(const NavGraph& nav, const World& world, bool ae, bool saves, s32 to, s32 fromX);
    // Only the time a bone thrown to Slogs is eaten in (RunFor)
    bool BoneRunOn() const
    {
        return mRunSlogs && Hurry::On(static_cast<s32>(mAbe.mFrame), mRunUntil, mRunPath, mAbe.mLevel * 1000 + mAbe.mPath);
    }
    bool TimedRunOn() const
    {
        return mTimedRun || mFlierRun || Hurry::On(static_cast<s32>(mAbe.mFrame), mRunUntil, mRunPath, mAbe.mLevel * 1000 + mAbe.mPath);
    }
    // The cell he waits in for a flying Slig to have gone by (GoToTask, out of a tunnel): not hidden from there
    // AE, saving them: the plan node whose way on after it is not waited for to be clear of the flying Slig (HideTask,
    // after a long hide): only the thing itself is
    // and stuck hidden from it with the way on after the plan's next thing never clear: true when that thing has been
    // given up on from here (another order to be planned), else the thing alone is minded from now on (FlierLooseAt)
    bool FlierStuck();
    void FlierTimedAt(s32 node)
    {
        mFlierTimedNode = node;
    }
    // Whether the step of the plan right after the one at hand has this in its name
    static bool PlanNextNames(const std::vector<std::string>& plan, const std::string& what)
    {
        return plan.size() > 1 && plan[1].find(what) != std::string::npos;
    }
    bool PlanNext(const std::string& what) const
    {
        return PlanNextNames(mKeptPlan, what);
    }
    // Abe is still in a flying Slig, the task at hand is not one for it and no step of the plan is: let go of first
    static bool FlierLeftOver(bool flownLive, const std::string& task, const std::vector<std::string>& plan)
    {
        if (!flownLive || task.find("flying Slig") != std::string::npos)
        {
            return false;
        }
        for (const std::string& s : plan)
        {
            if (s.find("flying Slig") != std::string::npos)
            {
                return false;
            }
        }
        return true;
    }
    // Whether a step of the plan after the one at hand has this in its name
    bool PlanLater(const std::string& what) const
    {
        for (std::size_t i = 1; i < mKeptPlan.size(); i++)
        {
            if (mKeptPlan[i].find(what) != std::string::npos)
            {
                return true;
            }
        }
        return false;
    }
    // Where the next thing to do is (-1: none known), and what it is done to (0: nothing)
    s32 PlanNode() const
    {
        return mPlanNodes.empty() ? -1 : mPlanNodes[0];
    }
    s32 PlanNodeAt(std::size_t i) const
    {
        return i < mPlanNodes.size() ? mPlanNodes[i] : -1;
    }
    u32 PlanEntity() const
    {
        return mPlanEntity;
    }
    // Why the last answer of FlierThreat was yes, for the log
    const std::string& FlierWhy() const
    {
        return mFlierWhy;
    }
    // (and whether it was with a way on of the thing to do after it, FlierWhy's ", way on of ")
    bool FlierWayOn() const
    {
        return mFlierWayOn;
    }
    // Whether the last prim of his that failed did for nothing coming of the press
    bool LastPrimNoReaction() const
    {
        return mLastPrimNoReaction;
    }
    // How many reflexes (things done at once, between the steps of a task) have run
    s32 Reflexes() const
    {
        return mReflexesRun;
    }
    // Its beat has been watched from one end to the other (or far enough to count on)
    // A Slig whose whole beat is on the screen Abe is on: it is never off it, so there is never quiet there
    bool BeatStaysOnScreen(const SligAt& slig) const;
    // The ends of a Slig's beat, by the map or as watched (false: not known)
    bool BeatOf(const SligAt& slig, s32& lo, s32& hi) const;
    // A save with a Slig awake on his screen is made only in cover: in a hidden cell, or off the height of each of them
    // The save is not made now: AE, a Slig awake on his screen (watched), not a door's save, and he is not in cover
    static bool SaveWaitsForCover(bool ae, bool watched, bool doorSave, bool hidden, s32 abeY, bool half, const std::vector<const SligAt*>& awake);
    static bool SaveInCover(bool hidden, s32 abeY, bool half, const std::vector<const SligAt*>& awake);
    // The frames waited in a path for a way along a floor out of the sight of its Sligs (GoToTask), over every task and
    // plan there and kept over a rewind: once there are too many, that way is given up for good. (The Brewery's path 15,
    // Secret 27: kept by the task, it started over at each plan, and he waited at 2037,460 for 60,000 frames, s27 build 8.)
    s32& FloorWaits(s32 level, s32 path)
    {
        return mFloorWaitsIn[level * 1000 + path];
    }
    bool KnowsBeat(const SligAt& slig) const
    {
        for (const SligBeat& beat : mBeats)
        {
            if (beat.mHalf == slig.mHalf && std::abs(beat.mY - slig.mY) <= 45 && slig.mX >= beat.mMinX - 30 && slig.mX <= beat.mMaxX + 30 && beat.mMaxX - beat.mMinX >= 150)
            {
                return true;
            }
        }
        return false;
    }
    // How many tries from the newest checkpoint ended in a death
    s32 Attempt() const
    {
        return mAttempt;
    }
    // Frames to hold back before this try
    s32 RetryDelay();
    Gait GaitFor(s32 cells);

    s32 Deaths() const
    {
        return mDeaths;
    }
    s32 Restores() const
    {
        return mRestores;
    }
    // How often the action the task at hand is for has failed in all, forgiven or not (-1: a task for no action)
    s32 TaskActionFails() const
    {
        if (mTaskAction.empty())
        {
            return -1;
        }
        const auto it = mFailedTotal.find(mTaskAction);
        return it == mFailedTotal.end() ? 0 : it->second;
    }

private:
    // pieces of EdgeCostFn (written by cut_cost.py from cut_cost_table.py)
    // What the path is, the world, the edges the plan limits it to, whether a way is timed, where he is, and the
    // switch a danger let pass.
    void TakeThePlainFacts(EdgeSituation& situation) const;
    // The switches that turn over by themselves (or that an angry Mudokon at the lever turns over): what they shut is
    // no bar.
    void FindTheSwitchesThatKeepTurningOver(EdgeSituation& situation) const;
    // The jump a run from Slogs was sent to, if it was sent in the last 300 frames.
    void FindTheEdgeHeWasSentToFleeBy(EdgeSituation& situation) const;
    // Whether the power to go unseen is in hand for use now, was just chanted, and is used to cross a floor Sligs
    // watch.
    void FindWhetherHeHasThePowerToGoUnseen(EdgeSituation& situation) const;
    // Whether the power to go unseen can be had before a floor Sligs watch is crossed: a lock that gives it, reached
    // with no watched floor on the way.
    void FindWhetherThePowerToGoUnseenCanBeHadFirst(EdgeSituation& situation) const;
    // The boxes of the tracks that flying Sligs fly (and that spawners which are on will let them fly).
    void FindWhereFlyingSligsFly(EdgeSituation& situation) const;
    // Where the line that refused the last way is noted, for the log of a way that is not found.
    void FindWhereARefusalIsNoted(EdgeSituation& situation) const;
    // The floors a lift is kept at for a summoned Glukkon whose errand is still to come.
    void FindTheLiftsKeptForAGlukkon(EdgeSituation& situation) const;
    // AO: the lifts that wait at a stop the plan needs them at.
    void FindTheLiftsThePlanNeeds(EdgeSituation& situation) const;
    // The Sligs whose beat never leaves their screen, with the ends of the beat.
    void FindTheSligsThatNeverLeaveTheirScreen(EdgeSituation& situation) const;
    // Where the beast he rides is, and what the Sligs in the background see.
    void FindTheBeastAndTheBackgroundSligs(EdgeSituation& situation) const;
    // AO: the switches of the Sligs that walk a floor of one screen in pairs.
    void FindTheSligsThatWalkInPairs(EdgeSituation& situation) const;
    // AO: the Scrabs that were stopped, facing a wall or a ceiling too low for them, with Abe about.
    void FindTheScrabsThatWereStopped(EdgeSituation& situation) const;
    // AE: whether lifts are called back with their levers on this path, and whether this run saves Mudokons.
    void FindWhetherLiftsAreCalledBack(EdgeSituation& situation) const;
    // AE, lifts called back with levers: a cell he has died at six times or more is dear to go to (+5000).
    NavGraph::EdgeCost MakeCellsHeDiedAtOftenDear(const EdgeSituation& situation, const NavGraph::EdgeCost& previous) const;
    // AO, saving Mudokons: a way that lands him within reach of the doves of a Mudokons' bird portal is dear.
    NavGraph::EdgeCost MakeLandingsByADovesScreenDear(const EdgeSituation& situation, const NavGraph::EdgeCost& previous) const;
    // AE, saving Mudokons, in the Brewery: down onto an awake Slig's floor by the fall instead of the hoist is dear
    // (+1000), and refused beside one that stands and turns.
    NavGraph::EdgeCost MakeDropsOntoASligsFloorInTheBreweryDearOrRefused(const EdgeSituation& situation, const NavGraph::EdgeCost& previous) const;
    // AE, saving Mudokons, FeeCo Depot's path 10: a fall onto a floor Greeters patrol is dear (+1000): the hoist is
    // the way.
    NavGraph::EdgeCost MakeAFallOntoGreetersDearInFeeCoDepotPath10(const EdgeSituation& situation, const NavGraph::EdgeCost& previous) const;
    // AE, saving Mudokons, FeeCo's lobby: the hop onto the ledge a Slig walks under is dear (+1000): the hop to hang
    // from the far ledge is the way.
    NavGraph::EdgeCost MakeTheHopOntoASligsLedgeInFeeCoLobbyDear(const EdgeSituation& situation, const NavGraph::EdgeCost& previous) const;
    // AE, saving Mudokons: the plate of a teleporter is not walked on from, nor run over, on the way to anywhere else
    // (+2000); a teleporter down by a portal's doves is dear.
    NavGraph::EdgeCost MakeWalkingOnATeleportersPlateDear(const EdgeSituation& situation, const NavGraph::EdgeCost& previous) const;
    // AE, saving Mudokons, the Brewery's path 20: a hop that comes down by an electric wall whose switch the Mudokons
    // turn over on their plates is dear (+1000).
    NavGraph::EdgeCost MakeAHopByAnElectricWallThatPlatesTurnOnDear(const EdgeSituation& situation, const NavGraph::EdgeCost& previous) const;
    // Whether any Slig shoots from the background.
    void FindTheSligsThatShootFromTheBackground(EdgeSituation& situation) const;
    // AO, saving Mudokons: a step onto another floor with an awake Slig on it, on that floor's screen, is dear.
    NavGraph::EdgeCost MakeAStepOntoAFloorWithAnAwakeSligDearInAo(const EdgeSituation& situation, const NavGraph::EdgeCost& previous) const;
    // AE, saving Mudokons: an edge an open piece found no window for is dear (+4000).
    NavGraph::EdgeCost MakeAWayAnOpenPieceFoundNoWindowForDear(const EdgeSituation& situation, const NavGraph::EdgeCost& previous) const;
    // AE, saving Mudokons: the way down onto a Slig's floor with the fewest open frames to the next safe place is the
    // cheapest.
    NavGraph::EdgeCost PreferTheWayDownWithTheFewestOpenFrames(const EdgeSituation& situation, const NavGraph::EdgeCost& previous) const;
    // For the way GoToTask goes: a cell the Sligs in the background see him on costs more than one in cover.
    NavGraph::EdgeCost MakeCellsInTheOpenOfBackgroundSligsDear(const EdgeSituation& situation, const NavGraph::EdgeCost& previous) const;
    // end of the pieces of EdgeCostFn
    void EnsureKnowledge(BaseMap& map);
    void Think(BaseMap& map);
    // pieces of Update (written by cut_update.py from cut_update_table.py)
    // A rewind was asked for: carry on loading the checkpoint; once it is loaded, take the notes of the gates, lifts
    // and locks as it had them and start the task over.
    bool RestoreAfterARewind(BaseMap& map, bool betweenFrames);
    // Between two frames of the game there is nothing to read: a movie is skipped, as a player who has seen it does,
    // and the frame is over.
    bool SkipAMovieBetweenFrames(BaseMap& map, bool betweenFrames);
    // Which game it is, what the path knows, and what the world looks like now.
    void LookAtTheGame(BaseMap& map);
    // Note, for each Slig, which way it has been seen to turn.
    void NoteWhichWayEachSligTurns();
    // The brewery's first Zulag has been tried for too many frames: give it up (the frame is over).
    bool GiveUpZulagOneWhenItTakesTooLong(BaseMap& map);
    // AE, saving Mudokons: the clock of the flying Sligs, when they were gone, and where each drill was seen, frame
    // by frame.
    void WatchTheFlyingSligsAndTheDrills();
    // For each switch, the frames it was seen to turn over (the last eight).
    void NoteWhenEachSwitchTurnedOver();
    // Whether he is on a run from Slogs: it goes on for as long as they are about, wherever they are.
    void KeepRunningFromSlogsWhileTheyAreAbout();
    // The gates of the path that stood open and were not shut again by their switch are gone for good.
    void NoteWhichGatesAreGoneForGood();
    // The Sligs that shoot from the background of his screen are watched, to know when they look away.
    void WatchTheSligsInTheBackground();
    // The flying mines are watched, to know where each will be.
    void WatchTheFlyingMines();
    // On the ground: the cell he is on has been been to.
    void NoteTheCellHeIsOn();
    // The switch that is being tried for the sake of it has changed, if only for a moment: it has been tried.
    void NoteASwitchThatWasTriedForItsOwnSake();
    // For each Scrab: whether it jumps over gaps, how fast it goes, how long it stands at the ends of its beat, and
    // so where its beat is.
    void LearnWhatTheScrabsDo();
    // Note when a Scrab that is loose, on his floor and with nothing between, has seen him.
    void NoteWhenALooseScrabHasSeenHim();
    // Whether the power to go unseen is on its way, and where a thrown rock really went.
    void NoteTheRingComingAndTheRocksInTheAir();
    // Which way along its track the first flying Slig goes (kept while it waits at an end of it).
    void FollowTheWayAFlyingSligGoes();
    // Where the Sligs walk, as it shows: the beats.
    void LearnWhereTheSligsWalk();
    // The beat of a Slig the map gives none for is handed to what plans, as walked.
    void HandOnWhatWasLearnedOfTheBeats();
    // Looking ahead, hurt is as good as dead: the try is over (unless the hit was gone for).
    void CountBeingHurtAsDyingWhileLookingAhead();
    // A try that goes about it another way (every step sneaked, or run) is started.
    void StartThePendingTry();
    // When the power to go unseen was last in hand, and whether a run was chanted for.
    void NoteWhenHeIsUnseen();
    // AO, saving Mudokons: the bird portals on his screen are told once when their doves are gone, and what made them
    // go.
    void TellWhenABirdPortalsDovesAreGone();
    // AE, saving Mudokons: a Mudokon given up on that dies (by Fleeches, or off his screen in a fight of Mudokons) is
    // no failure to go back from.
    void FindWhetherAMudokonGivenUpOnDied(UpdateNotes& notes);
    // AE, the Brewery: where each Mudokon was seen last, kept for a while after it is gone.
    void NoteWhereTheMudokonsAreInTheBrewery();
    // AO, saving Mudokons: one that dies again and again while he is at other things is lost, no going back for it
    // (and who was rescued is named).
    void FindWhetherAMudokonDiedThatDiesWhateverHeDoes(UpdateNotes& notes);
    // AE, saving Mudokons: which Mudokons are gone now, read before the list is made again.
    void NoteWhichMudokonsAreGone();
    // Which Mudokons of this path are alive now.
    void NoteWhichMudokonsAreAlive();
    // AO, saving Mudokons: the ones left behind in a level, counted as killed by the way out of it, are no death to
    // go back from.
    void FindWhetherTheWayOutWroteMudokonsOff(UpdateNotes& notes);
    // Saving them all: a Mudokon lost is as bad as Abe lost, so back and try again (the frame is over).
    bool GoBackWhenAMudokonDied(BaseMap& map, UpdateNotes& notes);
    // When the count of Mudokons killed or rescued has changed: say so, and let what a rescue changes (saves,
    // given-up ways, side trips) take it.
    void NoteRescuesAndKillsOfMudokons();
    // Which Sligs and Slogs are about and asleep, and how many Sligs are awake: a Slig that was not there a moment
    // ago means think again.
    void NoteWhichSligsAndSlogsAreAbout(UpdateNotes& notes);
    // AE: knocked down, or getting up from it: noted with the frame.
    void NoteBeingKnockedDown();
    // A naked Slig on his floor that can get to a locker for its pants: he is in a hurry.
    void NoteThatACrawlingSligWithALockerToGetToIsAboutHurry();
    // A rock has come to rest to be picked up, that was not when the plan was made: think again at once.
    void ThinkAgainWhenARockCameToRest();
    // How many loose rocks there were when last he was on the ground.
    void NoteHowManyRocksAreLoose();
    // AO: the stock-up before leaving waited for a rock out of his hands that is now gone: think again at once.
    void ThinkAgainWhenTheRockWaitedForIsGone();
    // Bees after him: on at a run, a walk under way too.
    void HurryWhenBeesAreAfterHim();
    // A Slig has woken while he is on his way: wait a moment (not out of the run-up of a running jump), and note how
    // many are awake.
    void WaitAMomentWhenASligWakes(UpdateNotes& notes);
    // What the task won't wait for the end of its move for: it cuts in.
    void CutInWhereTheTaskWontWait();
    // A Slog (or a Scrab) is after him while he is on his way: what he waits out gives way to the run away from it
    // that has to start.
    void RunFromASlogOrAScrabThatIsAfterHim();
    // AO: at a run along a floor at a Scrab on it, over it with a running jump as it comes, and on.
    void RunOverAScrabWithARunningJump();
    // AE, the Brewery: at a run along a floor at a Sloggie that runs at him, over it with a running jump.
    void RunOverASloggieWithARunningJump();
    // The Sligs and Slogs about have changed: say where they are.
    void SayWhereTheSligsAndSlogsAre(UpdateNotes& notes);
    // The buttons for this frame: the move under way is stepped (held still for a motion detector, or let go on a
    // screen change).
    void StepThePilot();
    // Nothing is being done: think what to do (if that took a rewind, the frame is over), and the first buttons go in
    // this frame.
    bool ThinkWhenNothingIsBeingDone(BaseMap& map);
    // What the buttons did is checked, and they go in for the game, and into the record of the run.
    void PutTheButtonsIn();
    // Where he is, the move under way, in a line of the trace.
    void TraceWhereHeIs();
    // His health while it is down.
    void TraceHisHealth();
    // What of him the Sligs in the background have to see (and riding: his box is then the beast's with his).
    void TraceHisBox();
    // The flying mines about: the box of each.
    void TraceTheFlyingMines();
    // The flying Sligs about: where, which way they face and how fast they go.
    void TraceTheFlyingSligs();
    // The Paramites near him: where, doing what, facing which way.
    void TraceTheParamites();
    // The bats near him.
    void TraceTheBats();
    // The Scrabs near him: where, doing what, facing which way.
    void TraceTheScrabs();
    // The Sligs near him, or near the one he has taken over, and the Mudokons of the map near the view.
    void TraceTheSligsAndMudokonsNearTheView();
    // The Fleeches near him (awake, asleep).
    void TraceTheFleeches();
    // The Slurgs near him.
    void TraceTheSlurgs();
    // The invisibility he has or can chant for.
    void TraceTheInvisibility();
    // The Mudokons, Greeters, beams, lifts, things that fall, mines, Sligs, Slogs and drills on the screen: where and
    // in which state.
    void TraceTheWholeScreen();
    // end of the pieces of Update
    void OnDeath(BaseMap& map);
    bool GoBackFromTriesUsed();
    // AO, saving them: the errand ruled out from a floor left no way out (stuck, no plan): the rule is taken back and the saves are put aside as far as the
    // newest one before the floor, and not the path's first (RewindStuck). False where it is not that case. The rescue made again on the way sets a new floor.
    bool UndoFloorRule(StuckWhy why);
    // What was ruled out from a floor: the path, the floor's frame and the action
    struct FloorRule final
    {
        bool mSet = false;
        s32 mKey = 0;
        u32 mFrame = 0;
        std::string mAction;
    };
    FloorRule mFloorRule;
    // And how often it was taken back in a path: three times, then it is the old way
    std::map<s32, s32> mFloorUndone;
    static constexpr s32 kFloorUndoneMax = 3;
    void RewindMiss(BaseMap& map);
    // AO, saving them: a rescue or a kill that failed for good where it was gone to (a Slig that can't be taken over watches it and
    // never leaves its screen), not by a death, with the goal set out on from another screen: taken back to before the goal was set
    // out on, as a death there would have been, so that the way gone for it is not paid for (StrandTakeBack)
    void RewindStrand(BaseMap& map);
    void RewindLoss(BaseMap& map);
    // Stuck without looking ahead: back past the newest save of this path instead (see Stuck)
    void RewindStuck(BaseMap& map);
    static bool TripOnTheWay(const LevelGraph& level, s32 path, s32 entryPath);
    // AE: note what a Slig does now in the bits of the turns seen of it (1 facing left, 2 facing right in a stand), and
    // whether that makes it one that turns by its timer. One that waits for a noise has no timer running: it is seen again
    static void NoteSligTurn(s32& bits, SligAt& slig)
    {
        bits |= slig.mIdleLeftNow > 0 ? (slig.mFacingLeft ? 1 : 2) : 0;
        bits = slig.mWaitsForNoise ? 0 : bits;
        slig.mSeenToTurn = bits == 3;
    }
    bool GiveUpTrip(BaseMap& map, const std::string& why);
    // AE, saving them: Zulag 1's rescue under way (its Mudokons not all out, not given up on yet)
    bool ZulagOneTrying() const;
    // and given up: back to the first save in the path, its Mudokons left as before (ZulagOneSpent). False with no such save.
    bool GiveUpZulagOne(BaseMap& map, const std::string& why);
    // AO, the last resort of a death that would leave the bot stuck: the newest save again, each try held back two
    // frames more (mResort tries so far, 0 while none). False when that is spent too.
    bool SweepInstead(BaseMap& map, const std::string& why);
    // The screen Abe is on: (level x 1000 + path) x 1000 + the nav graph's camera of where he stands
    s32 ScreenKey() const;
    s32 mResort = 0;
    // The save it goes back to, and the screen of the death (ScreenKey): a save made on
    // that screen is past the race and ends the sweep, a death on another screen is not swept
    u32 mResortFrame = 0;
    // How long after that save the death came, in the try that began the sweep
    u32 mResortDeath = 0;
    s32 mResortScreen = -1;
    void MaybeCheckpoint(BaseMap& map);
    // AE: hurt, between two things to do, and nothing about that could hurt him more where he stands: he waits
    // for his health to come back (180 frames after the last shot) before he goes on. A shot takes a third.
    bool Resting();
    void Stuck(StuckWhy kind, const std::string& why);
    // Nothing to do for now: a look round and a plan again in a moment. True, for Replan to return.
    // Where the lifts about are, as a key
    std::string LiftsKey() const;
    bool ThinkAgain();
    // The stages of Replan before the planning itself
    void NoteGrenadeTargets(const PathKnowledge* know, s32 abeNode);
    Domain BuildDomain(const PathKnowledge* know, s32 abeNode);
    // (AO, saving them: what a save planned only by a guess (World::mFarGuess) costs on top, Replan: after every plan of its own)
    static constexpr s32 kGuessedWayCost = 100000;
    std::vector<Goap::Action> UsableActions(BaseMap& map, const Domain& domain);
    // AO: the way out into a path of the level not yet been in, with mines and no sack of rocks, made to keep a rock for it
    // where the plan out would leave him none and there is a plan that keeps one. True: wait for a rock out of his hands
    // first (the sack gives nothing until it is gone).
    bool RockReserve(const Domain& domain, std::vector<Goap::Action>& actions);
    Goap::Plan KeptPlan(const Domain& domain, const std::vector<Goap::Action>& actions, std::size_t openGoals);
    s32 NoWayOut(const Domain& domain, const std::vector<Goap::Action>& actions, const Goap::Plan& plan, bool errandOpen, s32& plansFound, Goap::Plan& best, std::string& bestGoal, GoalId& bestGoalId,
                 std::vector<Goap::Fact>& bestFacts, std::string& misses, bool& missedSave);
    // Replan with no plan for anything: the last things to try (plan: the one for the way out, for its miss)
    bool NoPlanAtAll(const Domain& domain, const Goap::Plan& plan, const std::string& misses);
    // The next task by the profile's goals. False with mState set when there's nothing more to do or no way to.
    bool Replan(BaseMap& map);
    // rules of Replan (written by cut_replan.py from replan_table.py)
    // (a rule gives true or false to be the answer of Replan, or nothing, and then the next rule looks)
    // LookAtHimself: Notes what changed since the last look, and waits when he is not in a state to plan.
    // AE: in a side trip, remember how many Mudokons were rescued when he came in (gives no plan).
    std::optional<bool> NoteTheSideTripRescueCount(Replanning& re);
    // Finds his cell on the map and notes the targets worth a grenade (fills know, abeNode).
    std::optional<bool> FindWhereHeIsAndNoteGrenadeTargets(Replanning& re);
    // AE: loaded from a save made in a secret: act as if he had gone in by its bird portal.
    std::optional<bool> GoIntoTheSecretASaveBelongsTo(Replanning& re);
    // AE: the plan in hand is for a Mudokon of a secret given up on: drop it.
    std::optional<bool> ThinkAgainAboutAGivenUpSecret(Replanning& re);
    // AE: he is in a Paramite that no task has: chant out of it.
    std::optional<bool> ChantOutOfAParamiteNoTaskHas(Replanning& re);
    // AE: in a trance and what he is in is out of sight (on its way somewhere): look again shortly.
    std::optional<bool> WaitWhileTheThingHeIsInIsOnItsWay(Replanning& re);
    // AO: he is in a Slig that no task has: chant out of it.
    std::optional<bool> ChantOutOfASligNoTaskHas(Replanning& re);
    // In the air, on a lift or in a door: wait and look again shortly, or give up (STUCK) when it takes too long.
    std::optional<bool> WaitToLandOrToComeOutOfADoor(Replanning& re);
    // A mine has gone since the last look: throws that had only the mine to hit may work now.
    std::optional<bool> AllowThrowsAgainWhenAMineIsGone(Replanning& re);
    // A switch tried for the sake of it has changed: do not try it again (unless a checkpoint put it back).
    std::optional<bool> NoteSwitchesThatChanged(Replanning& re);
    // WorkOutWhatCanBeDone: Builds the domain and the actions he can use, and lets given up goals have another try.
    // Builds the domain (what exists and what each action does) and the actions he can use now (fills domain,
    // actions).
    std::optional<bool> BuildWhatCanBeDone(Replanning& re);
    // Waits for the rocks held back for later to be put back (see RockReserve).
    std::optional<bool> WaitForTheRockReserve(Replanning& re);
    // AE: a Mudokon given up on is tried again when Mudokons were rescued on its screen.
    std::optional<bool> TryAGivenUpMudokonAgainWhenOthersWereRescuedNearIt(Replanning& re);
    // AE, Brewery: the first path's two angry workers are left once their rescue is spent (out by the way a run to
    // the ending takes); where none is left to go for but some could be with the rules eased, a few more tries (every
    // 5,000 frames at most) before the way out.
    std::optional<bool> SettleWhichBreweryMudokonsAreGivenUpOrTriedAgain(Replanning& re);
    // AO: rescues that failed with ways ruled out: those ways allowed again and the rescues tried once more before
    // leaving.
    std::optional<bool> TryTheFailedRescuesAgainBeforeLeaving(Replanning& re);
    // AE: remember how many Mudokons are left on this path and the switches as they are, for a return later.
    std::optional<bool> NoteHowManyMudokonsAreLeftHere(Replanning& re);
    // AE, Barracks: a flying Slig was let out on his screen and the plan has one to take over: no Mudokon first
    // (fills flierFirst).
    std::optional<bool> LookForAFlyingSligLetOutOnHisScreen(Replanning& re);
    // ListTheGoals: What he could want, in the order it looks nearest.
    // Lists the Mudokons this run saves (or kills), the cheapest first (fills goals).
    std::optional<bool> ListTheMudokonsToSaveOrKill(Replanning& re);
    // AE, Barracks: ways banned for Sligs in the background open again once none is left on the screen.
    std::optional<bool> OpenTheBannedWaysAgainOnceNoBackgroundSligIsLeft(Replanning& re);
    // A Slig in the background on a screen where a task ran out of steps: burst it first, while that can be done.
    std::optional<bool> BurstTheBackgroundSligsFirst(Replanning& re);
    // AE, Barracks: with a flying Slig to take over, the orb over a rescue portal is burst first.
    std::optional<bool> BurstTheOrbOverARescuePortalFirst(Replanning& re);
    // Estimates each goal and orders them nearest first (fills order, misses); a goal with no way is noted.
    std::optional<bool> PutTheGoalsInOrderOfHowNearTheyLook(Replanning& re);
    // AE, Barracks: of the Mudokons saved at one bird portal, not the higher one first when another lies well below
    // (lifts are ridden up).
    std::optional<bool> NotTheHigherMudokonOfAPortalWhenAnotherLiesFarBelow(Replanning& re);
    // KeepOrDropThePlanInHand: The plan made before is kept while it still holds.
    // Keeps the plan in hand (fills best, wantedNow); a Mudokon that was left as it was for something else and is
    // free now is weighed again.
    std::optional<bool> KeepThePlanInHandUnlessAMudokonIsFreeNow(Replanning& re);
    // Mudokons that came free are weighed first, while they are still to be got at.
    std::optional<bool> PutTheFreedMudokonsFirst(Replanning& re);
    // AE, Brewery: a kept way out that is not the path off the way worth the detour is thought out again.
    std::optional<bool> DropAWayOutThatIsNotThePathOffTheWay(Replanning& re);
    // Notes what the plan in hand is for (fills bestGoal, bestGoalId, keptOn); a plan in hand empties the goal list.
    std::optional<bool> NoteWhatTheKeptPlanIs(Replanning& re);
    // FindAWayOut: The ways out as things stand: with a bag of bones, riding, ending the game, a side trip.
    // Out of a path with a bag of bones he has none of, with them where that can be had.
    std::optional<bool> LookForABagOfBonesWayOut(Replanning& re);
    // With the beast he rides about in this path: out on it if there is a way.
    std::optional<bool> LookForAWayOutRiding(Replanning& re);
    // With no way out on the beast yet: look into what is on foot first (fills lookFirst).
    std::optional<bool> DecideToLookRoundBeforeLeavingWithTheBeast(Replanning& re);
    // AO: where the game ends comes before any way out.
    std::optional<bool> LookForTheEndOfTheGame(Replanning& re);
    // AE: a path off the way worth the detour before the way on, wherever he is in this path.
    std::optional<bool> LookForASideTripWayOut(Replanning& re);
    // Picks the way out: end the game, riding, bones, side trip, or none (fills leave, wayOut).
    std::optional<bool> ChooseTheWayOut(Replanning& re);
    // No way out as things stand: look for one with Sligs taken over from a floor of the other size.
    std::optional<bool> TryTheWayOutWithSligsTakenOverFromOtherScales(Replanning& re);
    // AE: no way out after Abe was killed into giving something up: look for one with a lift called back by its
    // lever.
    std::optional<bool> TryTheWayOutWithLiftsCalledBack(Replanning& re);
    // PrepareToWeighTheGoals: What the weighing of each goal needs to know.
    // AO: the goals one plan's Slig kills are weighed against, and the Sligs there are.
    std::optional<bool> FindTheGoalsOneSligsKillsAreWeighedAgainst(Replanning& re);
    // AO: a save with no plan only for being further than a screen off: planned again with those Slig facings
    // trusted.
    std::optional<bool> PlanAgainWithFarPairsOfSligsTrusted(Replanning& re);
    // AE, Brewery: what a Mudokon is wanted for is had another way only by actions that have not failed yet.
    std::optional<bool> LeaveOutActionsThatFailedBefore(Replanning& re);
    // WeighTheGoals: Finds a plan for each goal in turn and takes the best.
    // For each goal, nearest first, up to three plans: find the plan and check it does not strand a rescue, waste a
    // ring or let Sligs out (to be cut again: see the top).
    std::optional<bool> WeighEachGoal(Replanning& re);
    // AfterWeighing: What is added to or taken out of the plan found.
    // AE: the plan rides a lift, or leaves the blind Mudokons that are to be led down behind: a rescue that this plan
    // would put out of reach goes first, if the plan can still be done after it.
    std::optional<bool> RescueFirstWhatARideOrAnEscortWouldLeaveOutOfReach(Replanning& re);
    // AE, Barracks: the plan is a rescue by the secret's flying Slig: a door's errand that can be done goes before it
    // (fills secretBest).
    std::optional<bool> NoteWhenThePlanIsASecretsFlyingSligRescue(Replanning& re);
    // AO: out for a spirit ring for another path: got here, and back with it.
    std::optional<bool> FetchTheRingForAnotherPath(Replanning& re);
    // AO: out for grenades for another path: on to a boom machine, stocked up there, and back with them.
    std::optional<bool> FetchGrenadesForAnotherPath(Replanning& re);
    // What a door of another path wants and can be set here is what he is in this path for: the switch is planned
    // for, and taken if cheaper than the plan found.
    std::optional<bool> SetTheSwitchADoorOfAnotherPathWants(Replanning& re);
    // AO: a Bell Song to learn here, nearer than the door's errand, goes first: the way out is by its bells.
    std::optional<bool> LearnTheBellSongFirst(Replanning& re);
    // AO: the moving bombs a grenade can get at their stoppers are got first, one at a time, the cheapest first,
    // where the door's errand is still to come.
    std::optional<bool> BlowUpTheMovingBombsBeforeTheErrand(Replanning& re);
    // AO: with a grenade in hand, a Slig asleep by a boom machine is killed first with one thrown from a floor above
    // (it never wakes, the machine is his then).
    std::optional<bool> KillTheSligAsleepByTheBoomMachineWithAGrenadeFirst(Replanning& re);
    // While a switch that a door of this path wants is still to be set, the way out is not what he wants: he looks
    // for a way to the switch (fills errandOpen).
    std::optional<bool> NoteWhetherADoorsSwitchIsStillToBeSet(Replanning& re);
    // Electric walls are on across a floor of Sligs they have not got yet: waiting for that comes first, whatever
    // else there is to do.
    std::optional<bool> LetTheElectricWallsGetTheSligsFirst(Replanning& re);
    // No goal has a plan: take the way out (after stocking up grenades, rocks or a ring where it needs them), or
    // explore a switch (to be cut again: see the top).
    std::optional<bool> DecideTheWayOutOrExplore(Replanning& re);
    // RememberTheDecision: Writes down what was decided.
    // Not trying a switch any more: exploring is over.
    std::optional<bool> StopExploringWhenTheGoalIsNotASwitch(Replanning& re);
    // A new goal (not the plan kept from before): remember it, its name, its facts, and since when.
    std::optional<bool> RememberTheGoalWhenItIsNew(Replanning& re);
    // The power to go invisible is kept for a step ahead that wants him unseen, and chanted as late as can be (not in
    // a path with security orbs: there it is used where it is got).
    std::optional<bool> KeepTheInvisibilityForTheStepThatWantsHimUnseen(Replanning& re);
    // AE: in a path with orbs, invisibility is got and used at once when the step at hand wants him unseen; and
    // levers one flying Slig is to pull one after the other: the one that lets another flying Slig out is pulled
    // last.
    std::optional<bool> PutTheLeverThatLetsAFlyingSligOutLast(Replanning& re);
    // A bone for Slogs is eaten in a couple of seconds: thrown just before the step that wants them fed, later by as
    // many steps as do nothing to where he is.
    std::optional<bool> ThrowTheBoneJustBeforeTheStepThatWantsTheSlogsFed(Replanning& re);
    // AE, Brewery: a lever that has a Slig made is pulled after the farts the plan flies, where the plan can still be
    // done that way.
    std::optional<bool> PutTheBreweryLeversAfterTheFartsTheSligWalksInto(Replanning& re);
    // AE, Brewery: at a Brew machine the plan farts from, a Brew left over goes on a Slig awake by where a drop lands
    // (a drop the walk will not take): added to the plan as a step.
    std::optional<bool> KillTheSligAwakeWhereAFartDropLands(Replanning& re);
    // Writes down the plan's steps, its lift stops, and where the next two things to do are (what the walk and the
    // tasks look at).
    std::optional<bool> WriteDownThePlan(Replanning& re);
    // Takes the plan's first action (fills first); notes whether giving the goal up would leave something to do, and
    // whether the plan lost a flying Slig and cost Mudokons (then rewinds).
    std::optional<bool> NoteWhetherGivingTheGoalUpWouldLeaveSomething(Replanning& re);
    // StartTheTask: The first step of the plan becomes the task.
    // A new action begins: say the goal and the plan in the log and note when it began; hold back one of two goals
    // that undo each other (AO); give a goal up that was set out on too many times with no Mudokon saved (AE).
    std::optional<bool> NoteTheGoalBegunAndGiveUpGoalsSetOutOnTooOften(Replanning& re);
    // In a Glukkon, and the next thing is Abe's to do: wait until he is himself again (the Glukkon's last errand may
    // be the end of it), then chant out of it.
    std::optional<bool> WaitUntilHeIsHimselfAgainWhenHeIsInAGlukkon(Replanning& re);
    // The old task goes; the secret's Mudokons are called and led first where he is in a secret, else the task for
    // the plan's first step is made.
    std::optional<bool> MakeTheTaskForTheFirstStep(Replanning& re);
    // Crossings on foot that follow one another the same way along a floor are gone in one go, not a stop at each.
    std::optional<bool> JoinTheWalksThatFollowOneAnother(Replanning& re);
    // With a crowd after him (three Fleeches, Paramites on the hunt) or a run of crossings that want him unseen:
    // every crossing that follows is gone in the same go (fills doing).
    std::optional<bool> JoinTheCrossingsWhenACrowdIsAfterHim(Replanning& re);
    // AE, in every profile: the power is held or on and the action wants him unseen: the crossings that want it are one go
    bool UnseenRunWanted(const Goap::Action& first) const;
    // Crossings that only take him to where wheels are worked together from: straight on to that, its task leads the
    // Mudokons there by the same way.
    std::optional<bool> GoStraightOnToWheelsWorkedTogether(Replanning& re);
    // AO: walks that lead into a zone that lets out a Slig to take over: straight on to the take-over, so that it is
    // taken over however soon the zone is set off.
    std::optional<bool> GoStraightOnToTheZoneThatLetsASligOut(Replanning& re);
    // Notes the task as begun: its action, since when, whether it is optional.
    std::optional<bool> NoteTheTaskBegun(Replanning& re);
    // No task for the step (a switch that follows from others, a door a lock opens): wait for it, at the way out if
    // that is the next step.
    std::optional<bool> WaitWhenThereIsNoTask(Replanning& re);
    // (two lambdas of Replan that two of its rules use)
    bool WithHand(const Goap::Fact& hand, const Goap::Fact& goal);
    bool HandForExit(const Domain& domain, const Goap::Fact& goal);
    // parts of WeighEachGoal (written by cut_inner.py from replan_inner.py)
    // Three goals have plans: the rest are not looked at.
    std::optional<WeighingVerdict> StopWhenThreeGoalsHavePlans(Replanning& re, Weighing& weighing);
    // The goal to weigh next, nearest first.
    std::optional<WeighingVerdict> TakeTheNextGoal(Replanning& re, Weighing& weighing);
    // AE, killing them: not while its death would take a sad Mudokon's hand with it.
    std::optional<WeighingVerdict> SkipAKillWhoseDeathWouldBeHeardByASadMudokon(Replanning& re, Weighing& weighing);
    // Something else has a use for this Mudokon as it is (its rescue sets a switch, or it is a hand for wheels): it
    // is left for that.
    std::optional<WeighingVerdict> SkipAMudokonSomethingElseNeedsAsItIs(Replanning& re, Weighing& weighing);
    // Looks for the plan that makes the goal true.
    std::optional<WeighingVerdict> FindThePlanForTheGoal(Replanning& re, Weighing& weighing);
    // AO, saving them: a goal with no plan and a guessed way: planned by the guess, after any plan of its own.
    std::optional<WeighingVerdict> PlanByTheGuessWhereTheGoalHasNoWay(Replanning& re, Weighing& weighing);
    // AO, saving them: the plan is made again so that it does not kill Sligs that other goals need alive.
    std::optional<WeighingVerdict> SpareTheSligsOtherGoalsWantAlive(Replanning& re, Weighing& weighing);
    // AE, saving them, where the search gave up after 5,000 states: looked for again in 200,000, not again for a
    // while if that failed too.
    std::optional<WeighingVerdict> SearchLongerWhereTheFirstSearchGaveUp(Replanning& re, Weighing& weighing);
    // AE, saving them: a plan that goes down where there is no coming back from is made again with the way back in
    // its goal.
    std::optional<WeighingVerdict> NotDownWhereThereIsNoComingBackUnlessTheWayBackIsPlanned(Replanning& re, Weighing& weighing);
    // AE, saving them: with a Slog loose, a rescue that leaves no way out is planned again with the Slog seen to
    // first.
    std::optional<WeighingVerdict> SeeToTheLooseSlogBeforeARescueThatLeavesNoWayOut(Replanning& re, Weighing& weighing);
    // A rescue that leaves him with no way out is planned again with the way out in its goal, so that what the way
    // out needs is done on the way.
    std::optional<WeighingVerdict> PlanWithTheWayOutWhereARescueLeavesNone(Replanning& re, Weighing& weighing);
    // Notes what the plan does: the goal came free, gains the Shrykull's power, lets Sligs out, wastes a spirit ring.
    std::optional<WeighingVerdict> NoteWhatThePlanDoesToTheRest(Replanning& re, Weighing& weighing);
    // AO, saving them: the other rescues that have a plan, which this plan must not leave with no way to them.
    std::optional<WeighingVerdict> ListTheOtherRescuesThePlanMustNotStrand(Replanning& re, Weighing& weighing);
    // AO, saving them: the rescues planned only by a guess.
    std::optional<WeighingVerdict> ListTheOtherRescuesOnlyAGuessHasAWayTo(Replanning& re, Weighing& weighing);
    // AO, saving them: a plan after which another rescue has no way to it comes after every plan that strands
    // nothing.
    std::optional<WeighingVerdict> PutAPlanAfterTheOthersWhenItLeavesARescueWithNoWay(Replanning& re, Weighing& weighing);
    // AO, saving them: the same where it is the way a guessed rescue starts by that is gone.
    std::optional<WeighingVerdict> PutAPlanAfterTheOthersWhenItLeavesAGuessedWayWithNoWay(Replanning& re, Weighing& weighing);
    // AO, saving them: the same where the plan kills a Slig and another rescue's plan is gone after it.
    std::optional<WeighingVerdict> PutAPlanThatKillsASligAfterTheOthersWhenItLeavesARescueWithNoPlan(Replanning& re, Weighing& weighing);
    // AO, saving them: a plan that goes one way only, away from a rescue that is one step from here, comes after the
    // plans that do not.
    std::optional<WeighingVerdict> PutAPlanThatGoesAwayFromANearbySaveAfterTheOthers(Replanning& re, Weighing& weighing);
    // The plan becomes the best so far if it comes before it (by what it does to the rest, then by its cost); with no
    // plan, the log says why not.
    std::optional<WeighingVerdict> TakeThePlanIfItIsTheBestSoFarOrSayWhyThereIsNone(Replanning& re, Weighing& weighing);
    // end of parts of WeighEachGoal
    // parts of NoteTheGoalBegunAndGiveUpGoalsSetOutOnTooOften (written by cut_inner.py from replan_inner.py)
    // The log says the goal and the plan; a new goal notes when and where it began.
    std::optional<bool> SayWhatIsBeginningAndNoteWhenItBegan(Replanning& re);
    // AO, saving them: two goals whose plans undo each other, set out on by turns with nothing changed: one is held
    // back until something changes, then given up.
    std::optional<bool> HoldBackOneOfTwoGoalsThatUndoEachOther(Replanning& re);
    // AE, saving them: a Mudokon goal set out on too many times with no Mudokon saved meanwhile is given up in this
    // path.
    std::optional<bool> GiveUpAGoalSetOutOnTooOftenWithNoMudokonSaved(Replanning& re);
    // end of parts of NoteTheGoalBegunAndGiveUpGoalsSetOutOnTooOften
    // parts of DecideTheWayOutOrExplore (written by cut_inner.py from replan_inner.py)
    // AO, saving them: a way out planned on this visit whose last step is an exit into another level is noted
    // (ShutGoesBack).
    std::optional<bool> NoteThatAWayOutOfTheLevelWasPlanned(Replanning& re, Leaving& leaving);
    // The way out is the plan: to end the game, to leave riding, or to leave the path.
    std::optional<bool> TakeTheWayOutAsThePlan(Replanning& re, Leaving& leaving);
    // AO: with no ring, a giver of it here and the way out into a path that has mines and no giver of its own: the
    // ring is got first.
    std::optional<bool> GetTheRingFirstWhereTheNextPathHasMinesAndNoGiverOfIt(Replanning& re, Leaving& leaving);
    // Notes this path, forgets the stock-up of another, and whether stocking up here has killed him often.
    std::optional<bool> NoteWhereStockingUpHasKilledHim(Replanning& re, Leaving& leaving);
    // AO: with no grenades, a boom machine here is stocked up at first; with no rocks, a sack of rocks is hopped
    // into.
    std::optional<bool> StockUpGrenadesOrRocksBeforeLeaving(Replanning& re, Leaving& leaving);
    // AO: with no grenades, a boom machine kept from by a Slig asleep by it: the Slig is got rid of first, and the
    // stock-up comes after that.
    std::optional<bool> TakeOverTheSligAsleepByABoomMachineBeforeLeaving(Replanning& re, Leaving& leaving);
    // AO: with no rocks, where a sack of rocks is: a rock lying about on his screen or the next is picked up first.
    std::optional<bool> PickUpALooseRockBeforeLeavingWhereASackIs(Replanning& re, Leaving& leaving);
    // AO: with a rock in hand, a flying mine round the screen of the sack hopped into is blown up first.
    std::optional<bool> BlowUpTheFlyingMineByTheRockSackFirst(Replanning& re, Leaving& leaving);
    // end of parts of DecideTheWayOutOrExplore
    // parts of StockUpGrenadesOrRocksBeforeLeaving (written by cut_inner.py from replan_inner.py)
    // The action to look at, and what it does.
    std::optional<StockingVerdict> TakeTheStepOfTheStockUp(Replanning& re, Stocking& stocking);
    // A sack kept from giving by a rock in the air: thought again once it has come down or is gone.
    std::optional<StockingVerdict> WaitForARockInTheAirToComeDown(Replanning& re, Stocking& stocking);
    // A rock at rest, the sack's own or the one thrown down: picked up, up to what the sack gives at a time.
    std::optional<StockingVerdict> PickUpTheRockThatCameToRest(Replanning& re, Stocking& stocking);
    // Only the actions that give rocks or grenades are looked at.
    std::optional<StockingVerdict> SkipAnActionThatStocksUpNothing(Replanning& re, Stocking& stocking);
    // How many the step gives.
    std::optional<StockingVerdict> CountWhatTheStepGives(Replanning& re, Stocking& stocking);
    // Whether the sack is a boom machine or a plain sack of rocks.
    std::optional<StockingVerdict> FindWhatKindOfSackItIs(Replanning& re, Stocking& stocking);
    // Whether the step is a hop into a sack.
    std::optional<StockingVerdict> NoteWhetherTheStepHopsIntoASack(Replanning& re, Stocking& stocking);
    // He has enough already: grenades in hand and not too few, or the sack's rocks.
    std::optional<StockingVerdict> SkipWhenHeHasEnoughAlready(Replanning& re, Stocking& stocking);
    // What the stock-up is to make true; the way out spends first what it needs, and a rock in hand is thrown down
    // first.
    std::optional<StockingVerdict> WorkOutWhatToStockUpFor(Replanning& re, Stocking& stocking);
    // When a rock is thrown down first: the actions that spend a rock are left out, except for that one.
    std::optional<StockingVerdict> LeaveOutTheActionsThatSpendARockWhenOneIsThrownDown(Replanning& re, Stocking& stocking);
    // Looks for the plan that stocks up.
    std::optional<StockingVerdict> FindThePlanToStockUp(Replanning& re, Stocking& stocking);
    // A rock lying where it cannot be got to: the sack again, not nothing.
    std::optional<StockingVerdict> HopIntoTheSackAgainWhereTheRockLiesOutOfReach(Replanning& re, Stocking& stocking);
    // AO: a boom machine or plain sack, which is only a hedge, is not gone for if its way crosses the floor of a Slig
    // that is awake.
    std::optional<StockingVerdict> SkipAStockUpWhoseWayCrossesTheFloorOfAnAwakeSlig(Replanning& re, Stocking& stocking);
    // AO: nor one whose way is a run from a Slog it wakes.
    std::optional<StockingVerdict> SkipAStockUpWhoseWayRunsFromASlog(Replanning& re, Stocking& stocking);
    // AO: nor a plain sack of rocks whose way goes on foot over the screen of a Slig in the background that shoots
    // into the foreground.
    std::optional<StockingVerdict> SkipARockSackWhoseWayGoesOverTheScreenOfABackgroundSlig(Replanning& re, Stocking& stocking);
    // The stock-up is the plan: grenades before leaving, or rocks.
    std::optional<StockingVerdict> TakeTheStockUpAsThePlan(Replanning& re, Stocking& stocking);
    // end of parts of StockUpGrenadesOrRocksBeforeLeaving
    // end of rules of Replan
    std::unique_ptr<Task> MakeTask(const Domain& domain, const Goap::Action& action);
    // (the task of the action's step itself: MakeTask puts what goes before it in front)
    std::unique_ptr<Task> MakeStepTask(const Domain& domain, const Goap::Action& action);
    // (a zone's step, eZone: its switch set by walking into it, and the Slig it lets out taken over)
    std::unique_ptr<Task> ZoneTask(const Goap::Action& action, const DomainStep& step);
    // The parts of MakeStepTask: what a step needs more than its line for (MakeTask.cpp and Planner/Making)
    // A crossing: the cheapest of the ways below that fit the edge, else a walk to the cell it ends at.
    std::unique_ptr<Task> CrossTheEdge(const Domain& domain, const Goap::Action& action, const DomainStep& step);
    // A fall onto a floor an awake Slig walks: gone by the hoist down instead (AE, saving them, in the Brewery).
    std::unique_ptr<Task> GoDownByTheHoistWhereASligWalksUnder(const Goap::Action& action, const DomainStep& step, s32 to);
    // A bird portal on the floors of a Scrab (AE, saving them): by the wells, or a dash in from a ledge.
    std::unique_ptr<Task> GoIntoABirdPortalOnAScrabsFloor(const Goap::Action& action, const DomainStep& step);
    // Running jumps one after another with a mine about to come after him: all in one go.
    std::unique_ptr<Task> RunTheJumpsOneAfterAnother(const Domain& domain, const Goap::Action& action, const DomainStep& step);
    // Hops one after another along a floor: all in one go.
    std::unique_ptr<Task> HopAfterHopAlongTheFloor(const Domain& domain, const Goap::Action& action, const DomainStep& step);
    // AO: more than one Scrab on the floor the way leads over: the one on his screen is set on the next first.
    std::unique_ptr<Task> FightTheScrabsOfTheFloorFirst(s32 to);
    // Crossings that follow, gone through in one run when he is hunted or in a hurry: the end moves on to the last of them.
    void JoinTheCrossingsThatFollowInOneRun(const Domain& domain, const Goap::Action& action, const DomainStep& step, s32& to);
    // Hunted: on onto the plate that is stepped on next, where that is along the same floor the same way.
    void ContinueOntoThePlateSteppedOnNext(const Domain& domain, bool hunted, std::size_t i, s32 dir, s32& to);
    // On to the cell a lever is used from, where that is next and along the same floor the same way.
    void ContinueOntoTheLeverUsedNext(const Domain& domain, std::size_t i, s32 dir, s32& to);
    // A Scrab on the way: timed against it, led away by a well, or run past (AO).
    std::unique_ptr<Task> TimeTheWayPastTheScrabs(const Domain& domain, const Goap::Action& action, const DomainStep& step, s32 to);
    // AO: a cell by a screen's edge, gone to over that edge from the screen before.
    std::unique_ptr<Task> GoOverAScreensEdge(const Domain& domain, const Goap::Action& action, const DomainStep& step, s32 to);
    // The cells the crossing counts as done on.
    std::function<bool(s32)> GoalOfTheCrossing(const Domain& domain, const Goap::Action& action, const DomainStep& step, s32 to);
    // AO, saving them: through a bird portal, done where it lets him out. True when the goal was changed so.
    bool EndWhereTheBirdPortalLetsHimOut(const Domain& domain, const Goap::Action& action, const DomainStep& step, std::function<bool(s32)>& goal);
    // AO, saving them: a hoist up that a greeting from its end follows: the greeting, once he hangs at its start.
    std::unique_ptr<Task> HoistUpThatAGreetingFollows(const Domain& domain, const Goap::Action& action, const DomainStep& step, s32& errandHang);
    // Pull a lever or read a stone, past the Scrabs and Sligs that watch it.
    std::unique_ptr<Task> PullALeverOrReadAStone(const Goap::Action& action, const DomainStep& step);
    // AO: a lever with a spawner on its screen that makes a Slig: the Slig is chanted at as soon as it comes.
    std::unique_ptr<Task> UseALeverThatMakesASlig(const Goap::Action& action, const DomainStep& step, u32 entity, s32 value);
    // A Mudokon led or chanted for to its portal.
    std::unique_ptr<Task> RescueAMudokon(const DomainStep& step);
    // To the exit, timed past a Scrab or the Sligs' beats on the way, then out.
    std::unique_ptr<Task> WalkToTheExit(const Goap::Action& action, const DomainStep& step);
    // Walk to the cell, then chant to take the Slig over and burst it.
    std::unique_ptr<Task> TakeOverASligAndBurstIt(const Domain& domain, const Goap::Action& action, const DomainStep& step);
    // The chant at a Slig on its beat, set up from the step: who to shoot, what to pull, where to walk.
    std::unique_ptr<ClearSligTask> AmbushToTakeOver(const DomainStep& step);
    // AO: a Slig asleep on another screen is woken first, by a run that gets it after him.
    std::unique_ptr<Task> WakeTheSligWithARunFirst(const Goap::Action& action, const DomainStep& step, s32 at);
    // AO: a pair: the first taken over is shot by the other, however that goes, and the other taken over next.
    std::unique_ptr<Task> ThenTheOtherOfAPair(const Goap::Action& action, const DomainStep& step, std::unique_ptr<Task>& go, std::unique_ptr<ClearSligTask>& take);
    // AO: a Slig on a screen it can't be taken over on: led off that screen at a run, and taken over where it follows.
    std::unique_ptr<Task> LureASligOffItsScreenToTakeItOver(const Goap::Action& action, const DomainStep& step);
    // AO: at a run over the screen's edge past a Slig, off the end of the floor and on; or to a door and in.
    std::unique_ptr<Task> RunPastASligOverAScreensEdge(const Goap::Action& action, const DomainStep& step);
    // Lead a blind Mudokon out from under a drill, down to the portal's floor, or to a cell.
    std::unique_ptr<Task> LeadABlindMudokonOutFromUnderADrill(const DomainStep& step);
    // Throw bones onto the Slogs' floor, away from their stretch, so that the Slogs after him go for them.
    std::unique_ptr<Task> ThrowBonesToDrawTheSlogsOffTheirStretch(const DomainStep& step);
    // Step on a plate, with the Paramites waiting at the gates it opens set aside first.
    std::unique_ptr<Task> StepOnAPlate(const Domain& domain, const Goap::Action& action, const DomainStep& step);
    // Paramites wait at the gates the plate opens, one on the way on: that one is taken off to the end of its floor first.
    std::unique_ptr<Task> ParamitesAtTheGatesAreSetAside(const Goap::Action& action, const DomainStep& step, const Entity* plate, s32 dir, std::unique_ptr<StepOnTask>& stepOn);
    // Into a zone that sets a switch, after a run up to its ledge where the plan has one.
    std::unique_ptr<Task> WalkIntoATriggerZone(const Goap::Action& action, const DomainStep& step);
    // The bells rung from a cell, timed past a Scrab on the floor the way leads over.
    std::unique_ptr<Task> RingTheBells(const Goap::Action& action, const DomainStep& step);
    // AO: a grenade thrown onto a trap door from by its lever, which is then pulled so that it drops on the Slig.
    std::unique_ptr<Task> ThrowAGrenadeOntoATrapDoor(const Goap::Action& action, const DomainStep& step);
    // Slap a Mudokon until it is dead, past the Sligs that watch it.
    std::unique_ptr<Task> SlapAMudokonDead(const DomainStep& step);
    // A rock sack hopped into, or rocks picked up.
    std::unique_ptr<Task> RocksOrSackHop(const DomainStep& step);
    // Pull a lever so that what it drops lands on a Slig walking under it.
    std::unique_ptr<Task> PullTheLeverThatDropsOnASlig(const DomainStep& step);
    // Turn a UXB off (or on, for a trap) with a slap, crouched beside it.
    std::unique_ptr<Task> SlapAUxbOffOrOn(const DomainStep& step);
    // Hang over a UXB until a Greeter's beam is on him.
    std::unique_ptr<Task> LureAGreeterOntoAUxb(const DomainStep& step);
    // AE: rolled past a Slig whose screen is not loaded: off a ledge in front of it, or in behind its back.
    std::unique_ptr<Task> RollPastASligWhoseScreenIsNotLoaded(const Goap::Action& action, const DomainStep& step);
    // Through a door onto the floor of Sligs, seen, back through it; the first that comes is taken over.
    std::unique_ptr<Task> DrawSligsThroughADoorAndTakeOneOver(const Goap::Action& action, const DomainStep& step);
    // Say sorry to a Mudokon and nothing else.
    std::unique_ptr<Task> SaySorryToAMudokon(const DomainStep& step);
    // A bone thrown to lie under a thing that falls over and over, for the Slog after him.
    std::unique_ptr<Task> ThrowABoneUnderAFallingThing(const DomainStep& step);
    // Take over a flying Slig and pull a lever with it; or burst a security orb, or the Slogs of a floor, with its bomb.
    std::unique_ptr<Task> PullALeverOrBurstAnOrbWithAFlyingSlig(const DomainStep& step);
    // Take over a Slig, walk it to a Slig lock and say the lock's code with it.
    std::unique_ptr<Task> OpenASligLockWithASlig(const DomainStep& step);
    // AO: rocks thrown at the flying mines that leave no time for the way past them.
    std::unique_ptr<Task> ThrowRocksAtTheFlyingMines(const Goap::Action& action, const DomainStep& step);
    // AO: out to the next path for its ring, and back: the errand is Bot's.
    void NoteTheErrandForTheRing(const DomainStep& step);
    // AO: out through the level to a boom machine, and back with grenades: the errand is Bot's.
    void NoteTheErrandForGrenades(const DomainStep& step);

    AbeState mAbe;
    BotRng mRng;
    Pilot mPilot;
    // The presses whose effect is still to be seen (not in BotMemory: back at an earlier frame it lets them all go itself)
    EffectCheck mEffects;
    // Each frame, once the buttons are known: what earlier presses were to do and did not is logged (without counting as
    // something new said: the log's own clocks are left as they were)
    void CheckEffects();
    // Presses of t's whose effect did not come (CheckEffects), kEffectMisses of them running with none that did between:
    // taken, as the failure t's next step is instead (true), so that what it meant is tried again or planned anew; pressing
    // the key is not its success. (One miss is let be: a task that presses again by itself, as a Glukkon's "help" called
    // till a Slig comes, gets its own retry. Three is a task pressing into nothing: AO's look-out let go too soon, said
    // every 90 frames and never heard, fails at the third, some 220 frames on, before it would fire through the Mudokons.)
    bool TakeEffectFailure(const Task* t, TaskStep& out);
    static constexpr s32 kEffectMisses = 3;
    Expect mEffectFail;
    bool mEffectFailed = false;
    s32 mEffectMisses = 0;
    std::uintptr_t mEffectMissBy = 0;
    Prim mPendingPrim;
    bool mPilotPending = false;
    bool mPilotActive = false;
    // The pilot is being driven by a task, not by Do()
    bool mPilotForTask = false;
    PilotStatus mPilotResult = PilotStatus::eDone;
    std::string mLastPrimFailed;
    bool mLastPrimNoReaction = false;
    u32 mBits = 0;
    bool mWasDriving = false;

    Profile mProfile;
    bool mAuto = false;
    // What the current task was planned as, and how often a planned action has failed
    std::string mTaskAction;
    // (the hang a greeting follows a crossing from, the greeting's action, and whether he has hung there on this task: a failure from then on is the greeting's)
    s32 mErrandHangNode = -1;
    std::string mErrandAction;
    bool mErrandHandedOver = false;
    // AO: the action of the take-over whose run is to the ledge a lever's spawner Slig walks under (no reflex off its floor meanwhile)
    std::string mWalkOffAction;
    // It is a rescue or a kill: the run goes on without it
    bool mTaskOptional = false;
    // Deaths while at each action
    std::map<std::string, s32> mActionDeaths;
    // AO, saving them: where and when the last death at each action was (frame, x, y), and how often a death at that very frame
    // and place again was left uncounted (SameDeathAgain)
    std::map<std::string, std::array<s32, 3>> mActionDeathAt;
    std::map<std::string, s32> mActionSameDeaths;
    // AO, saving them: a death at the very frame and place of the last one at that action: the save gone back to was too late to
    // change anything, and the next is an earlier one. It is no further try of the action, up to kSameDeathsFree times.
    static constexpr s32 kSameDeathsFree = 2;
    static bool SameDeathAgain(bool ae, bool saves, const std::array<s32, 3>& last, s32 frame, s32 x, s32 y, s32 uncounted);
    // Saving them: a death is Abe's to count against a place, a crossing or an action unless a Mudokon's died under the task or
    std::map<u32, s32> mVictimDeaths;
    std::map<s32, std::pair<s32, s32>> mStands;
    std::string MudokonKillerNote();


    // it is the very death again (frame and place) of the last, kSameDeathsFree times at most per place
    static bool CountsAsAbesDeath(bool saves, bool mudokonDied, const std::array<s32, 3>& last, s32 frame, s32 x, s32 y, s32 uncounted);
    std::array<s32, 3> mLastDeathAt{0, 0, 0};
    std::map<std::pair<s32, s32>, s32> mCellSameDeaths;
    // AO, saving them: the rescues and kills given up for killing Abe three times or for the reflex off a floor turning him back
    // from them three times, by path (level * 1000 + path), and the ones tried again on a later visit (DeathGiveUpsAgain)
    std::map<s32, std::set<std::string>> mDeathGiveUps;
    std::set<std::string> mDeathRetried;
    // The ones given up in path key for killing Abe that are tried once more on coming back into it from another path, marked tried
    static std::vector<std::string> DeathGiveUpsAgain(const std::map<s32, std::set<std::string>>& giveUps, std::set<std::string>& retried, s32 key);
    // Back in this path from another: the rescues and kills given up here for what a Slig did then (mDeathGiveUps) are tried once more
    void RetryGiveUpsHere();
    // AO, saving them: deaths by take-over (TakeOverKey), per path (level * 1000 + path), and the one the task is
    std::map<std::pair<s32, u64>, s32> mTakeOverDeaths;
    u64 mTaskTakeOver = 0;
    // (AE, every Mudokon to save: of those, the ones that were a Mudokon's, not Abe's; the rescues given up for those
    // alone, tried once more after the next Mudokon saved, as what killed it may be over by then; and those tried again.
    // The Mines' path 1: #6001's rescue given up for #33006 shot three times in the raid on its Slig, and never gone back
    // to, with that raid over and #33006 saved a moment later.)
    std::map<std::string, s32> mActionMudDeaths;
    // AE, saving them: the Mudokons that died with the kill counter's last rise (those of mMudsAlive that are gone now)
    std::vector<u32> mDeadMudIds;
public:
    // Whether a death is the task's own, for the count toward giving its action up: a Mudokon died and the action is not about any that did
    // (a rescue of A, B dies in the blast) is not. Not known which died (none read): as before, the task's.
    // (a death with another's of a Mudokon is the action's own when Abe died on this very spot in it before, with a Mudokon's too: he
    // is the one shot at, so it is not endless. Barracks 5: a rescue where a Slig's shot took another with him at 1362,1224, six times.)
    static bool DeathIsTasks(bool ae, bool saves, bool mudDeath, const std::string& action, const std::vector<u32>& dead, bool diedHereBefore);
    std::map<std::string, std::array<s32, 2>> mActionNotOwnAt;
private:
    std::set<std::string> mMudGiveUps;
    std::set<std::string> mMudRetried;
    bool mMudDeath = false;
    std::string mPlanText;
    s8 mLastSwitches[256] = {};
    // Each switch as it was last frame, and the frames it changed on (the last few: SwitchCycles)
    s8 mSeenSwitches[256] = {};
    std::vector<u32> mSwitchFlips[256];
    // He is in a Glukkon (or was a moment ago, and is in his trance still: it is in a teleporter)
    // Until this frame nothing is held for a beam: he is on a run past a Greeter (GreeterDash)
    u32 mGreeterDashUntil = 0;
    bool mInGlukkon = false;
    // The bot chanted him out of it itself: its going is no loss
    bool mGlukkonLetGo = false;
    u32 mRingBone = 0;
    u32 mRingBoneFrame = 0;
    s32 mDeadFrames = 0;
    s32 mNoSaveDeadLooks = 0;
    s32 mStartWaits = 0;
    bool mThrowPending = false;
    u32 mThrowFrame = 0;
    u32 mLastLogFrame = 0;
    // AO: the frame of the last thing said other than "quiet for a while", and whether that is being said: a task that has
    // gone 2,000 frames with nothing else said fails (Think)
    u32 mLastRealLog = 0;
    // AE, saving them, the Barracks: the cell Abe has stood on since that frame, while a switch is tried for what it may do
    s32 mTryStillNode = -1;
    s32 mFlierLetGo = 0;
    u32 mTryStillSince = 0;
    // AO: the task last done, where and when, and how many times in a row at once (a done that goes nowhere)
    std::string mDoneAgainName;
    u32 mDoneAgainFrame = 0;
    s32 mDoneAgainX = 0;
    s32 mDoneAgainY = 0;
    s32 mDoneAgain = 0;
    // AE, a run that saves Mudokons: how often each planned use has been done in each path (Bot::Update's eDone)
    std::map<std::string, s32> mUsesDone;
    // (and the flying Sligs seen to go when each was last counted, and how many have been seen to go in all)
    std::map<std::string, s32> mUsesDoneGone;
    s32 mFliersSeenGone = 0;
    std::map<u32, s32> mFoesKilled;
    // (AE, saving them: whether another goal or leaving had a plan at the last planning pass, for MayGiveUp)
    bool mOthersHavePlans = true;
    // (and the actions Abe has died doing, and for the action of the plan being gone for, whether the goal has a plan without it)
    std::set<std::string> mDiedDoing;
    std::string mAltFor;
    bool mAltHas = true;
    bool mQuietLogging = false;
    bool mMissRewind = false;
    // (AO, saving them: RewindStrand wanted; the goal being gone for, the frame and the screen it was set out on from, and the take-backs
    // by path)
    bool mStrandRewind = false;
    std::string mGoalBegun;
    u32 mGoalBegunFrame = 0;
    s32 mGoalBegunScreen = 0;
    std::map<s32, s32> mStrandRewinds;
    u32 mStrandFrame = 0;
    std::string mStrandGoal;
    bool mLossRewind = false;
    // Stuck, and to go back past the newest save rather than stop (why it was stuck, and how often per path)
    std::string mStuckRewind;
    StuckWhy mStuckRewindKind = StuckWhy::eOther;
    std::map<s32, s32> mStuckRewinds;
    // AO, saving them: the path (level x 1000 + path) a plan out of the level was found in on this visit (-1: none since he came
    // into the path he is in), and how often a way out shut since was gone back to the visit's first save for, by path (Bot::
    // ShutGoesBack). Outside BotMemory: no rewind puts them back.
    s32 mWayOutPlanned = -1;
    std::map<s32, s32> mShutRewinds;
    // AO, saving them: the Mudokons given up on a path by a stuck with no plan (path key, ids). Outside BotMemory, so that no
    // rewind puts it back: PutMemoryBack makes them given up goals again
    std::map<s32, std::set<u32>> mStuckGoals;
    // and what shut the way on at those stucks (path key; switch key and the value wanted): the switches the actions at the edge
    // of his reach needed there, less any that held at a later one. The give-ups stand until one of those holds.
    std::map<s32, std::set<std::pair<u32, s32>>> mStuckOpeners;
    // AO, saving them: the last timed trap door he got through (the path, the thing pulled, the y he came down at), and the ones
    // that led into a dead end (the path, the thing): Bot::TimedThroughDeadEnd. Outside BotMemory: the stuck's rewind would put
    // the ban back, and he went in again 12 times (RuptureFarms' path 15).
    std::tuple<s32, std::string, s32> mTimedThrough{-1, std::string(), 0};
    // and the frame he was first seen back up above where he came down since (-1: not yet), TimedThroughLeftAt
    s32 mTimedLeftAt = -1;
    std::set<std::pair<s32, std::string>> mTimedDeadEnds;
    // AO, saving them: the run from a Slog to a ledge taken last ({path key, its running jump + 1}, Domain's ZoneSlogRunIns), and those
    // after which there was no plan: not taken again in that path (RewindStuck; kept over rewinds, as mTimedDeadEnds)
    std::pair<s32, s32> mRunInTaken{-1, 0};
    std::set<std::pair<s32, s32>> mRunInDeadEnds;
    // AO, saving them: each bird portal feature on his screen: 0 open, 1 waiting, 2 gone (told once on the change)
    std::map<s32, s32> mPortalState;
    // AO, saving them: the one-way step he took last (path key, edge; -1: none) and the ones kept ruled out after a stuck
    // with no plan (level, path), not put back by a rewind
    std::pair<s32, s32> mLastOneWay{-1, -1};
    std::map<std::pair<s32, s32>, std::set<s32>> mPocketBans;
    // Each coming into a path not after a death (level, path, and what is set then: the switches and his rocks), with how
    // often: the same again and again is going back and forth between paths with nothing done (EnterPath)
    std::map<std::tuple<s32, s32, u64>, s32> mPathEntries;
    s32 mPathEntryRestores = -1;
    // What he was at when the Mudokon was lost: taken back, it has not failed
    std::string mLossAction;
    // (by path when saving them, under key 0 for all otherwise: LossRewindKey)
    std::map<s32, s32> mLossRewinds;
    // (the frame of the last loss rewound and the tries in a row that came at that same frame, by the same key)
    std::map<s32, s32> mLossRewindKillFrame;
    std::map<s32, s32> mLossRewindSame;
    // (AE, saving them: the Save goals that had no plan in the last planning pass, and as they were when the task began; a flying
    // Slig lost with its spawner off, where and what it was doing, and the goals with no plan then)
    s32 mSaveMisses = 0;
    s32 mSaveMissesAtTaskStart = 0;
    u32 mFlierLossAt = 0;
    u32 mFlierLossTaskBegan = 0;
    u32 mLossNotAfter = 0;
    // The frame the task now at began, and the frame the last flying Slig of the world went with none of them his
    u32 mTaskBeganAt = 0;
    u32 mFliersGoneAt = 0;
    bool mAnyFliersBefore = false;
    std::string mFlierLossAction;
    s32 mFlierLossMisses = 0;
    // The frame the count of Mudokons killed last went up
    u32 mKillFrame = 0;
    s32 mMissRewinds = 0;
    bool mSweepPending = false;
    // The last frame a rock or grenade was seen in the air, and where (OwnThrowAtDeath)
    u32 mFlyingSeenAt = 0;
    s32 mFlyingSeenX = 0;
    s32 mFlyingSeenY = 0;
    u32 mSweepFrame = 0;
    // Deaths under drills per screen (level and path, camera): what one screen's drills taught is not another's.
    // (Kept for the whole run, three deaths under the brewery's final Zulag's UXB-room drills had his timing at the
    // three drills of 1650..1774,1500 a screen on 12 frames out, and he ran into the one at 1712 at the bottom of
    // its stroke.)
    std::map<std::pair<s32, s32>, s32> mSweepDeaths;
    std::pair<s32, s32> mSweepScreen;
    std::pair<s32, s32> SweepScreen() const;
    s32 mSweepStopFrame = -100000;
    // Deaths per cell (x, y): the same place over and over is not a matter of luck
    std::map<std::pair<s32, s32>, s32> mDeathCells;
    // AO, saving them: how often each Mudokon (path key, id) has died while he was at something other than its rescue.
    // Kept past every rewind.
    std::map<std::pair<s32, u32>, s32> mAoMudDeaths;
public:
    static s32 StuckBackAt(bool ae, bool saves, StuckWhy why);
    // AO, saving them: the level's way out from this path (its level graph distance 0), planned on this visit, is to be shut now
    // (LevelGraph::Shut, tried on a copy of level): what was done here since shut it, so the visit is done again from the last save
    // before it, a stuck (Bot::RewindStuck, why "level shut"), rather than on through the level's other paths, which leaves it shut
    // for good. Only while the newest saves (saveKeys, oldest first) are of this path (key) with one of another before them, and
    // fewer than twice here before.
    static bool ShutGoesBack(bool ae, bool saves, const LevelGraph& level, s32 path, bool planned, const std::vector<s32>& saveKeys, s32 key, s32 shutRewinds);
    // AO, saving them: stuck with no plan (why "no_plan") in a pocket of the path (key: one region in reach and nothing in it to do but
    // cross), with the newest saves (saveKeys, oldest first) of this path and one of another path of the level before them: that
    // path's key, gone back to, and this path not gone into from it again (Bot::mPocketExits). -1 otherwise.
    // AO: a Slog after him (mChasing) that stands still (idle, scratching, growling, barking) on another screen than his, half a
    // screen off or more: not run from yet, he goes on his way. It comes when it sees him, and the run from it is then. Scrabania's
    // path 9: the portal's Slog lost him in the well and stood by the portal, 1095 off; each time he set off for the portal he
    // was turned back into the well, and the way out was given up after 3 (aosa/by4).
    static bool AoSlogStandsOff(bool ae, const SlogAt& slog, s32 abeX, bool otherScreen);
    // A pocket of a path: one region in reach (regions), under a quarter of its cells, and he still where he came in (arrivedX, Y).
    // Scrabania's path 7 from path 8's left end: 6 of 348 cells. Not the Scrabanian Temple's hub (path 10, 57 of 72, all its doors
    // shut but the one back), nor path 6 after its portal took him up to a ledge away from where he came in (30 of 298).
    static bool IsPocket(s32 regions, s32 cellsInReach, s32 cells, s32 abeX, s32 abeY, s32 arrivedX, s32 arrivedY);
    static s32 DeadEndGoesBack(bool ae, bool saves, StuckWhy why, bool pocket, const std::vector<s32>& saveKeys, s32 key);
    // (AO, saving them) A Slig he is in is on the Mudokon's screen
    static bool SligHeIsInSees(const World& world, const NavGraph& nav, const Entity& mud)
    {
        for (const SligAt& s : world.mSligs)
        {
            if (s.mPossessed && nav.CameraOf(s.mX, s.mY - 5) == nav.CameraOf(mud.CentreX(), mud.mY2 - 5))
            {
                return true;
            }
        }
        return false;
    }
    // (AO) Died that often with him elsewhere, going back each time: no rewind averts it
    static bool AoMudDeathIsFate(s32 deathsElsewhere)
    {
        return deathsElsewhere >= 4;
    }
    // (AO) Whether a death (his, or a Mudokon's) is of what he threw himself: a rock or grenade of his was in the air at that frame or a few before (the
    // thing flying is gone when it goes off). The Rupture Farms return's path 16: #10012 killed 4 times by his own grenades that came back off a claw and
    // fell down onto its floor, and given up as one that dies whatever he does.
    static constexpr u32 kOwnThrowFrames = 12;
    static bool OwnThrowAtDeath(u32 frame, u32 flyingSeenAt)
    {
        return flyingSeenAt != 0 && frame >= flyingSeenAt && frame - flyingSeenAt <= kOwnThrowFrames;
    }
    // A Mudokon's death counts to the ones he dies of while he is at other things unless he was at it (the rescue) or it is of his own Slig's shot or his own throw
    // AO, saving them: whether a save is the first after a rescue (the Mudokons rescued then are more than at the save before it)
    static bool RescueFloor(bool saves, s32 rescuedBefore, s32 rescued)
    {
        return saves && rescued > rescuedBefore;
    }
    // Whether the tries of the newest save being used up takes it off for the one before it: not a floor (the rescues before it are not given back for
    // a later errand's deaths), and only into the same path
    static bool PopsForTries(bool isFloor, s32 attempts, s32 limit, bool samePathBefore)
    {
        return !isFloor && attempts >= limit && samePathBefore;
    }
    static s32 AoMudDeathCount(bool atIt, bool ownSlig, bool ownThrow)
    {
        return atIt || ownSlig || ownThrow ? 0 : 1;
    }
    // (AO, saving them) An action's failures from one spot with the world as it was: by path (level*1000+path) and FailKey
    struct SpotFail { s32 mX = 0; s32 mY = 0; s32 mCount = 0; u64 mState = 0; };
    static constexpr s32 kSpotFails = 4;
    // What was "left until something does" in a path is let go: how many
    static s32 ForgetSpotFailsOf(std::map<std::pair<s32, std::string>, SpotFail>& fails, s32 path)
    {
        s32 gone = 0;
        for (auto it = fails.begin(); it != fails.end();)
        {
            gone += it->first.first == path ? 1 : 0;
            it = it->first.first == path ? fails.erase(it) : std::next(it);
        }
        return gone;
    }
    // Failed again at x,y with the world at state: one more if it is about the same spot (UsableActions' 400/150) and
    // nothing has changed since, else the first of a new count
    static void NoteSpotFail(SpotFail& f, s32 x, s32 y, u64 state)
    {
        const bool same = f.mCount > 0 && f.mState == state && std::abs(f.mX - x) <= 400 && std::abs(f.mY - y) <= 150;
        f.mCount = same ? f.mCount + 1 : 1;
        f.mX = x;
        f.mY = y;
        f.mState = state;
    }
    // Whether a failure counts toward giving the action up for good (six of them). AO, saving them: not one where another Mudokon
    // is nearer to him wherever he can talk from, which holds only until that one is rescued; it is left alone from where he
    // is until something changes, as any failure is (SpotBanned). The Rupture Farms return's path 8: #5012 by #5003.
    // (AO, saving them: whether a failed rescue or kill is taken back to before its goal was set out on, RewindStrand)
    static bool StrandTakeBack(bool saves, bool optional, u32 failFlags, s32 screenNow, s32 screenAtGoal, s32 tries);
    static bool CountsTowardGivingUp(bool saves, u32 flags)
    {
        return !saves || (flags & FailFlag::kOtherMudNearer) == 0;
    }
    // (AE, saving them) A goal or a use is given up only in favour of something: another goal has a plan, or leaving does. With
    // neither, giving it up leaves nothing to do and the run STUCK: it is kept at, and a try that fails is a try that is made anew.
    static bool PlanWithout(const Goap::State& start, const std::vector<Goap::Fact>& goal, const std::vector<Goap::Action>& actions, std::size_t skip);
    // Brewery path 9 (Zulag 11): the errand of the flying Slig given up at the end of its budgets, no plan left, STUCK.
    static bool MayGiveUp(s32 otherPlans, bool leaveHasPlan)
    {
        return otherPlans > 0 || leaveHasPlan;
    }
    // (AE, saving them) The count of a use done again and again: one use more, but a use after which a flying Slig was seen to go
    // (`goneNow` of them seen so far, `goneAtLast` when the count was last made) is not a use done over and over, its effect was
    // taken back by something seen: the count starts again. A spawner's lever, whose flier dies each time.
    static s32 UsesDoneAfter(s32 count, s32 goneAtLast, s32 goneNow)
    {
        return (goneNow != goneAtLast ? 0 : count) + 1;
    }
    // Left alone wherever he stands (he would only go back to that spot), until something changes
    static bool SpotBanned(const SpotFail& f, u64 state)
    {
        return f.mCount >= kSpotFails && f.mState == state;
    }

    // One more forgiving at x,y with the world at state: false once that has been kSpotFails times there with nothing changed
    static bool ForgiveAgain(SpotFail& f, s32 x, s32 y, u64 state)
    {
        NoteSpotFail(f, x, y, state);
        return f.mCount <= kSpotFails;
    }

private:
    std::map<std::pair<s32, std::string>, SpotFail> mSpotFails;
    // (AO, saving them) NoPlanAtAll's "trying again what failed before", counted as an action's failures are: from one
    // spot with nothing changed it is spent after kSpotFails times
    SpotFail mForgaveSpot;
    // What "something changed" is: a switch, or a thing of the path gone (a claw blown up, a Slig dead, a Mudokon saved)
    u64 WorldStateKey() const;
    // AE, saving them, in the Brewery: deaths per task action, wherever they were, optional or not
    std::map<std::string, s32> mBreweryActionDeaths;
    u32 mThrowMine = 0;
    ThrowSpot mThrowSpot;
    // Where the rock thrown last was on each frame
    std::vector<ThrowArc::Point> mThrowSeen;
    s32 mCurrentEdge = -1;
    bool mLooked = false;
    // Deaths on each drop and jump. (By the edge alone, which is any path's edge of that number: the run to the
    // Brewery was built with it so, and keyed by path it dies on in the Paramite vaults.)
    std::map<s32, s32> mEdgeDeaths;
    // Looking ahead, the moments (hold-backs) it killed at by path (level x 1000 + path, edge), and the ones ruled out for good by them (level
    // and path, edges): a look-ahead save puts the bans back as they were, and these after them
    std::map<std::pair<s32, s32>, std::set<s32>> mLookEdgeDeaths;
    // The paths (level x 1000 + path) looking ahead gave up in: played on without it there
    std::set<s32> mLookGivenUp;
    // AE, saving them: and the places (path key, x / 25, y / 20 of the newest save) it was given up at. Looking ahead comes back at a
    // save somewhere that is not one of those (TakeLookBack), so one bad obstacle does not leave the rest of the path without it;
    // giving up at one of them again is the end.
    std::set<std::tuple<s32, s32, s32>> mLookGaveUpAt;
    bool TakeLookBack(s32 key, s32 x, s32 y);
    // AE save_all: the side trips (level x 1000 + path) given up after he was stuck in them: gone back to before he went in,
    // and not gone into again (RewindStuck)
    std::set<s32> mTripsGivenUp;
    // (deaths in each side trip's path, by level * 1000 + path: not put back by a rewind)
    std::map<s32, s32> mTripDeaths;
    // (the most rescued yet in each side trip's path: a new best there starts its deaths over, Bot's rescued count)
    std::map<s32, s32> mTripBestRescued;
    // (the rescued count as he came into each side trip's path: given up for nothing to be had, only if none were saved there)
    std::map<s32, s32> mTripRescued;
    std::map<std::pair<s32, s32>, std::set<s32>> mDeadlyEdges;
    // AE, saving them: where he was stuck (path key, cell): a second time there keeps its bans (Bot::Stuck)
    std::map<std::tuple<s32, s32, s32>, s32> mStuckSpots;
    // AE, saving them: how often an action failed the same way (path key, action name, Abe's node): Bot::SameFailureAgain
    std::map<std::tuple<s32, std::string, s32>, s32> mSameFailures;
    // AE, saving them: the hops from cover to cover that lost the flying Slig, by level and path, past the rewinds
    // (FlierBombTask: a hop that lost it is not flown again)
    std::map<std::pair<s32, s32>, std::vector<FlierLostHop>> mFlierLostHops;
    std::map<std::pair<s32, s32>, std::vector<std::pair<s32, s32>>> mFlierLostAts;
    // AO: deaths while stocking up before leaving, by path (level x 1000 + path), past the rewinds: a stock that keeps
    // killing him is done without (PlanAndAct). And whether the goal in hand is such a stock.
    std::map<s32, s32> mStockDeaths;
    // AO: the stocks (level x 1000 + path, entity) whose way crosses the floor of a Slig that is awake, logged once (PlanAndAct)
    std::set<std::pair<s32, u32>> mStockPastSligs;
    // AO: the paths (level x 1000 + path) a rock is kept for leaving into, logged once (RockReserve)
    std::set<s32> mRockReserveLogged;
    // (and the waits for a rock out of his hands before such a way out, by path)
    std::map<s32, s32> mRockReserveWaits;
    // AO: whether the rock reserve shaped the plan of the moment (a death then counts as one of the stock-up's)
    bool mRockReserveOn = false;
    // AO: the times the reflex off a Slig's floor has turned him back from each step of a plan, by path (level x 1000 +
    // path) and the step's name, past the rewinds (MakeReflex)
    std::map<std::pair<s32, std::string>, s32> mFleeTurns;
    bool mStockGoal = false;
    // Another way from where the edge starts to where it leads, by neither it nor what a switch has shut (theirs: by the
    // ways a Mudokon following him takes only, walks, falls and lifts)
    bool OtherWayThan(s32 edge, bool theirs = false) const;
    // Whether deaths on the edge may rule it out: there is another way for him, and (AO, saving them, with one following him)
    // for the ones he leads too where the edge is one of theirs
    bool DeathsMayBan(s32 edge) const;
    // DeathsMayBan by what it asks: led, one follows him; theirs, the edge is a walk, fall or lift; hisOther, theirOther: another
    // way for him, and by their ways only
    static bool DeathsMayBanBy(bool ae, bool saves, bool led, bool theirs, bool hisOther, bool theirOther);
    // Whether the run may take an exit to that path now
    bool ExitAllowed(BaseMap& map, const NavFeature& exit, bool* sideTrip);
    // Whether the errand to path errand is still open from this path: a feature of it leads there. saves (AE, saving them): and a feature
    // that is not a door only if one of the nav graph's exits is it (a well the nav graph makes no exit of leads nowhere)
    static bool ErrandOpenHere(const NavGraph& nav, const World& world, s32 errand, s32 level, const std::set<s32>& givenUp, bool saves);
    // The human option's last dawdle, so two don't follow each other
    // Off the beast he rode where a mine or a Slig asleep is about at its level: it is told to stay where he left it (left to itself it
    // walks after him to where he leaves that floor: Scrabania's path 7, after him to the hoist down to the lever at
    // 1389,2216, where the mine the lever sets going came round onto it). Elsewhere it is let follow him, which the
    // ways back onto it were found with. mWasRiding: he rode the frame before.
    bool mSayStay = false;
    bool mWasRiding = false;
    bool FollowingEndangers() const;
    bool mDawdled = false;
    bool mSkipPulse = false;
    bool mIsAe = false;

    BotState mState = BotState::eIdle;
    std::string mWhy;
    std::unique_ptr<Task> mTask;
    // The frames a task may run before it is given up as failed, whatever it waits for: the Barracks' path 1, a
    // grenade for the orb by the boom machine waited for in the shadow at 262,1240 from f=286,361 to the end of the
    // run 390,000 frames later, with nothing in the log.
    static constexpr u32 kTaskFrames = 20000;
    // Something that can't wait, done before the task goes on: a wired Mudokon tagging along slapped out of it
    std::unique_ptr<Task> mReflex;
    std::vector<s32> mPlanNodes;
    u32 mPlanEntity = 0;
    bool mFlierDash = false;
    s32 mFlierTimedNode = -1;
    bool mTimedRun = false;
    // A flying Slig of his size is on his screen in a path with nowhere to be unseen: everything at a run (it gets
    // him where he stands; run from, its grenades come down where he was)
    bool mFlierRun = false;
    s32 mDangerLet = 0;
    u32 mDangerLetUntil = 0;
    u32 mSlogRunUntil = 0;
    s32 mRunUntil = 0;
    // (the frame RunFor was last asked at: a rewind to before it lets that hurry go, ForgetTimedRun)
    s32 mRunSetAt = 0;
    s32 mRunPath = -1;
    bool mRunSlogs = false;
    // Bones thrown to Slogs on their own floor, beyond the plan's
    s32 mRefeeds = 0;
    // AE save_all: times he has gone to crouch under a drill for Fleeches after him (DrillShelterTask)
    s32 mDrillShelters = 0;
    // AE save_all, the Brewery: the last frame he said "Stop it!" to Mudokons slapping each other on his screen
    u32 mStopItAt = 0;
    // and the last frame he began it for Mudokons angry on his screen between slaps (StopItTask::Angry)
    u32 mStopItAngryAt = 0;
    // and the Mudokons (path, id) made angry by a switch (its shower) that he has begun it for since, with the frame
    std::map<std::pair<s32, u32>, u32> mShowerCalmed;
    s32 mLooseFeeds = 0;
    // Ways out (level, path, feature) that led to a part of a path with no way on
    std::set<std::tuple<s32, s32, s32>> mDeadExits;
    // (level, path, path): out of the first into the second not again, its way in a pocket with no way on (DeadEndGoesBack)
    std::set<std::tuple<s32, s32, s32>> mPocketExits;
    // The path (level * 1000 + path) whose last no-plan was in a pocket, or -1
    s32 mPocketKey = -1;
    // AE save_all: ways out (level, path, feature) that did not lead out of the path at all, for the rest of the run
    std::set<std::tuple<s32, s32, s32>> mExitsNowhere;
    // (the thousand-frame block the flying-Slig-first rule was last said in, see Bot::Think)
    s32 mFlierFirstSaid = -1;
    // AE save_all: the Mudokons left in each path (level*1000+path) and the switches when he was last in it, the switches of
    // its doors, gates and walls, and the returns made or said for a way those are (ExitAllowed)
    struct PathLeft final
    {
        s32 mMudokons = 0;
        std::array<u8, 256> mSwitches{};
        // (the cameras he has come into it in: a way in to another is a way to a part of it not seen. Come in by, not been
        // in: Suite B's door of the Barracks' path 15 took him along its top floor into Suite A's camera, where nothing of
        // Suite A can be done, and Suite A's own door was then one into a camera been in.)
        std::set<s32> mCams;
        // (and how often he has come into it: no more such returns after six)
        s32 mArrivals = 0;
    };
    s32 mPathLeftLast = -1;
    // (diag: the rescue actions of a Mudokon that can't be had, said once a path)
    std::set<std::pair<s32, std::string>> mCantBeHadSaid;
    std::map<s32, PathLeft> mPathLeft;
    std::map<s32, std::vector<s32>> mPathDoorSwitches;
    std::set<std::pair<s32, u64>> mReturnSaid;
    u64 DoorsHash(const std::vector<s32>& switches) const;
    mutable std::string mFlierWhy;
    mutable bool mFlierWayOn = false;
    // Whether an invisible zone can be got to from a cell on foot in so many moves; way: how, cost: in about
    // how many frames
    bool ShadowNear(s32 node, s32 maxEdges, std::vector<s32>* way, s32* cost) const;
    s32 mReflexesRun = 0;
    std::unique_ptr<Task> MakeReflex();
    // The reflex for a Slig that has woken beside Abe: off its floor, if a way is at hand
    std::unique_ptr<Task> MakeFlee();
    // Off the floor of a Slog that is after him (or, in the air, that he is coming down next to)
    std::unique_ptr<Task> MakeSlogFlee();
    // AO: from a Scrab after him on his floor, to where it can't get at him
    std::unique_ptr<Task> MakeScrabFlee();
    s32 mScrabFlees = 0;
    // The nearest way off a Slog's floor that leads away from it, from a cell of that floor; which way it starts,
    // and whether he would be off before the Slog has him
    bool SlogRefuge(const SlogAt& slog, s32 from, s32& refuge, bool& left, bool& inTime, s32& fromX, s32* lastEdge = nullptr) const;
    // The running jump at a hoist a run from a Slog was sent to, and the frame it was: cheap for that run
    s32 mSlogStuckWaits = 0;
    u32 mSlogStuckFrame = 0;
    s32 mFleeEdge = -1;
    u32 mFleeFrame = 0;
    bool mGoToPending = false;
    s32 mGoToX = 0;
    s32 mGoToY = 0;
    bool mGoToHalf = false;

    // Per level and path
    std::map<std::pair<s32, s32>, PathKnowledge> mKnowledge;
    PathKnowledge* mKnow = nullptr;
    // (AE, saving them, the Brewery: how often the Mudokons given up on in a path were tried again before leaving it, over
    // the whole run: not BotMemory, which a lookahead's rewind puts back)
    std::map<s32, s32> mGiveUpRetries;
    std::map<s32, u32> mGiveUpRetryFrame;
    // (AE, saving them, the Brewery's path 20: per Mudokon's rescue fact, the frame the longer search for it last failed)
    std::map<u32, u32> mLongSearchFailed;
    bool mZulagOneSaid = false;
    // (Zulag 1's rescue: the failed tries and frames spent on it, rewinds and all, and whether it was given up)
    s32 mZulagOneTries = 0;
    u32 mZulagOneFrames = 0;
    bool mZulagOneGivenUp = false;

    struct Saved final
    {
        // The gates taken for gone for good as it was made (World::mGatesGone)
        std::map<s32, s32> mGatesGone;
        // Where the lifts were last seen as it was made (World::mLiftsSeen)
        std::vector<LiftAt> mLiftsSeen;
        // The slap locks taken for slapped as it was made (World::mLocksSlapped)
        std::set<u32> mLocksSlapped;
        Checkpoint mCheckpoint;
        // The path it was made in (level x 1000 + path)
        s32 mPathKey = 0;
        // Mudokons rescued when it was made (RewindStuck)
        s32 mRescued = 0;
        // And killed (RewindStuck, AO)
        s32 mKilled = 0;
        // AO, saving them: the first save after a rescue, a floor (RescueFloor): a death at a later errand does not go back before it
        bool mFloor = false;
        // And the screen (Bot::ScreenKey) and where he was
        s32 mScreenKey = -1;
        s32 mX = 0;
        s32 mY = 0;
        std::size_t mInputCount = 0;
        s32 mAttempts = 0;
        // The frame the last try from here died on: the same one again and nothing done from here changes it
        s32 mLastDeathFrame = -1;
        // Looking ahead: the tries made from here, and the bot's dice as they were
        Lookahead::Stretch mStretch;
        u64 mRng = 0;
        // What he pressed, a frame at a time, in the first try from here, up to where it failed: the later tries
        // press the same, begun later
        std::vector<u32> mPressed;
        bool mHasPressed = false;
        // What the bot remembered then (see BotMemory), and the edges it had ruled out, by path
        BotMemory mMemory;
        // (made looking ahead: only then is mMemory what he remembered, else it is a blank one)
        bool mHasMemory = false;
        std::map<std::pair<s32, s32>, std::set<s32>> mBanned;
        // And the edges it had learnt, by path (NavGraph::Learnt)
        std::map<std::pair<s32, s32>, std::map<s32, s32>> mLearnt;
    };
    std::vector<Saved> mCheckpoints;
    // The game put back to a save, and the inputs since it let go
    void RewindTo(BaseMap& map, Saved& saved);
    // AE, save_all: TimedRun off, for a rewind (which drops the TimedDoorTask that would have turned it off)
    void ForgetTimedRun(u32 toFrame);
    // What the bot knew as a save was made put back: its memory, and the edges ruled out and learnt by path
    void PutMemoryBack(const Saved& saved);
    void GiveUpUnsaved(s32 key);
    // AO, saving them: those Mudokons goals again once a switch holds that shut the way on at one of the path's stucks with no plan
    void StuckGoalsAgain(const Domain& domain);
    // A stuck with no plan: the switches at the edge of his reach go in, the ones held as he got stuck all the same come out
    static void NoteStuckOpeners(std::set<std::pair<u32, s32>>& openers, const Domain& domain);
    // The first of openers that holds in start (key 0: none)
    static Goap::Fact OpenerHeld(const std::set<std::pair<u32, s32>>& openers, const Goap::State& start);
    // Save goals: one not to be planned (given up on, ...), the hash of an entry into a path, and why a goal can't be had
    bool SaveGoalSkipped(const Entity& e) const;
    static Goap::Plan PlanSparingWantedSligs(const Goap::State& start, const std::vector<Goap::Fact>& facts, const std::vector<Goap::Action>& actions, const Goap::Plan& plan,
                                             const std::vector<std::vector<Goap::Fact>>& others, const std::set<u32>& sligKeys, std::string* spared);
    static s32 PathEntryLimit(bool ae, bool saves);
    static bool ReentryForgivesMineBlocks(bool ae, bool saves, s32 times);
    // AO: the goals before which the moving bombs a grenade can get are blown up first (the door's errand, a rescue)
    static bool MovingBombsFirstFor(bool ae, const std::string& goal, GoalId id);
    static bool KeepsPathsBeenOverABlankSave(bool saves, bool hasMemory);
    // AO, saving them: a way out kept from a try that died, made after the save gone back to while a rescue had no plan, is
    // thought out again there (what left the rescue no plan may have come after that save)
    static bool KeptWayOutStale(bool ae, bool saves, bool leftSaves, u32 madeAt, u32 backTo);
    static std::string TimedPullMissed(const std::string& task, const std::string& why, FailWhy fail);
    // AO: the reflex off a floor (a Slig's, a Slog's, a Scrab's) turned him back from a step of a plan (action) turns times in
    // this path, and the step isn't given up already (failed: mFailedActions): it is now. NoteFleeTurn, between steps and on the way.
    static bool FleeTurnsGiveUp(bool ae, const std::string& action, s32 turns, s32 failed);
    // (AO, saving them) What a step onto another floor costs more when an awake Slig not taken over is on that floor, on its screen (EdgeCostFn)
    static s32 AoSligFloorCost(const NavGraph& nav, const NavEdge& e, const std::vector<SligAt>& sligs);
    // (AE, saving them) The extra cost of a way down onto a Slig's floor when another way down from that cell onto it has fewer frames in the
    // open to the next safe place (OpenPiece): by what fits, not by the cost of the walk (EdgeCostFn)
    // -1: not offered (the piece can never fit, and a way with fewer open frames is there)
    static s32 AeOpenWayCost(const NavGraph& nav, const World& world, const std::vector<SligBeat>& beats, const NavEdge& e);
    static bool BeatIn(const std::vector<SligBeat>& beats, const SligAt& slig, s32& lo, s32& hi);
    static constexpr s32 kOpenWayCost = 4000;
    static constexpr s32 kOpenWayGap = 15;
    static constexpr s32 kSligFloorCost = 3000;
    void NoteFleeTurn();
    // The thing a "Use #6000 and through at once" task pulls ("#6000"), else nothing
    static std::string TimedPullThing(const std::string& task);
    // AO, saving them: stuck with no plan (why) in the path (key) he went into through a timed trap door (through: the path, the
    // thing pulled, the y he came down at), and still down there (abeY): that door led into a dead end
    // (and not seen back up above where he came down since, leftAt, TimedThroughLeftAt: out of there again, what he is stuck in
    // now is not where that door let him in)
    static bool TimedThroughDeadEnd(bool ae, bool saves, s32 key, const std::tuple<s32, std::string, s32>& through, s32 abeY, StuckWhy why, s32 leftAt = -1, s32 now = 0);
    // The frame he was first seen back up above where a timed trap door let him down (through) in that path (key), given the one
    // known (leftAt; -1: not yet) and where he is now (abeY) at the frame now. A rewind to before it has him down there again:
    // TimedThroughDeadEnd counts it only once the frame is reached.
    static s32 TimedThroughLeftAt(s32 key, const std::tuple<s32, std::string, s32>& through, s32 abeY, s32 now, s32 leftAt);
    // AO, saving them: stuck with no plan in the path where a run from a Slog to a ledge was taken: that run is a dead end
    static bool RunInDeadEnd(bool ae, bool saves, s32 key, const std::pair<s32, s32>& runIn, StuckWhy why);
    static bool TimedPullOf(const std::string& action, const std::string& thing);
    static constexpr s32 kTimedMissesMax = 2;
    static bool GoalsPingPong(const std::vector<GoalStart>& starts);
    static std::string GoalToHold(const std::string& other, GoalId otherId, const std::string& current, GoalId currentId);
    static bool GivenByAnother(const std::vector<Goap::Action>& actions, const Goap::Action& a);
    // AO, saving them: actions that killed him at every moment tried, by path: out of the plans there for good
    bool RuleOutTheDeadlyAction();
    std::set<std::pair<s32, std::string>> mRuledOut;
    // AO, saving them: how often an action left alone for failing from one spot was gone for anyway, being the only one to its facts
    std::map<std::pair<s32, std::string>, s32> mSpotAllowed;
    // Saving them: the plan for the facts with the way out in its goal, cut after the last step that makes them true, if there
    // is a way out after it (not found otherwise)
    static Goap::Plan PlanWithWayOut(const Goap::State& start, const std::vector<Goap::Fact>& facts, const std::vector<Goap::Action>& actions, bool outAfterGoal = true);
    u64 PathEntrySeen() const;
    // AO, saving them: what the way out of a rescue lacks, planned as a goal of its own before the rescue
    static std::vector<Goap::Fact> FrontierLacks(const Goap::State& s, const std::vector<Goap::Action>& actions);
    static Goap::Plan PlanLackedFirst(const Goap::State& start, const std::vector<Goap::Fact>& facts, const Goap::Plan& plain, const std::vector<Goap::Action>& actions);
    static std::string FrontierDiag(const Goap::State& s, const std::vector<Goap::Action>& actions);
    void CantBeHadDiag(const std::string& goal, GoalId goalId, const std::vector<Goap::Action>& actions, const Domain& domain);
    void PutStuckCountsBack(const Saved& saved);
    bool mRestoring = false;
    s32 mAttempt = 0;
    // A checkpoint has just been put back: the switches it changed back are not ones that were tried
    // (until that frame, and at the first look after it whenever that is)
    u32 mSwitchesPutBackUntil = 0;
    bool mSwitchesPutBackSeen = true;
    s32 mDeaths = 0;
    s32 mRestores = 0;
    u32 mLastCheckpointFrame = 0;
    u32 mSaveSoonUntil = 0;
    u32 mHoldCheckpointsUntil = 0;
    s32 mGoalStandFrames = 0;
    // Looking ahead (see Lookahead): the frames still to hold back in the try under way, his health a frame ago,
    // whether the try has just failed, how many have, how many since a save was last taken further on than any
    // before, and whether being hurt is put up with for now (nothing got through unhurt)
    s32 mHold = 0;
    // The buttons of the try under way that are still to be pressed (see Saved::mPressed), and how far it is
    std::vector<u32> mRepeat;
    std::size_t mRepeatAt = 0;
    s32 mLastHealthFp = 0;
    u32 mLastHurtFrame = 0;
    // Until when the next hit is expected (ExpectAHit), 0 when none is
    u32 mHitExpectedUntil = 0;
    bool mTryFailed = false;
    // What it failed by, when not by his being hurt
    std::string mTryWhy;
    s32 mTries = 0;
    s32 mTriesSince = 0;
    s32 mTryFrames = 0;
    // The frame the try now running began at: the save it was put back to, or where he last got on (0: not known)
    u32 mTryBeganFrame = 0;
    // AE, saving them, the Barracks: switches given up after a stall of 5,000 frames on one cell (path key, switch + 1000): a rewind
    // puts mExplored back, and the stall then comes again, 81 rounds of it; these are put into it again
    std::set<std::pair<s32, u32>> mStallExplored;
    // A switch given up after a stall (true if it was not already), kept past rewinds
    bool NoteStallGivenUp(s32 key, u32 sw)
    {
        mStallExplored.insert({key, sw});
        return mExplored.insert({key, sw}).second;
    }
    bool mTolerant = false;
    // AE, saving them: a secret gone into by a bird portal past a Scrab (ScrabPortalTask), with no way back out but
    // through what is in it: no save is made in it until its Mudokons are saved or he is out of it (a save in it, after
    // the drills over the Mudokons were started, was a save they always died from), and after a few deaths in it its
    // Mudokons are given up on, from the save before it (kept here, not in BotMemory: going back puts that back too).
    // The Mudanchee vault's path 2, Secret 15.
    // (and by ScrabPortalDashTask: the Mudanchee hub's Secret 13, whose Fleeches are let out some 800 frames after he
    // drops in by the trap door; a save in it was one the Mudokons always died from, and each death a rewind, for good)
    s32 mSecretPortal = -1;
    s32 mSecretPath = -1;
    s32 mSecretDeaths = 0;
    std::set<u32> mSecretMuds;
    std::set<std::pair<s32, u32>> mSecretsGivenUp;
    // (AE, saving them: the deaths in a secret past a Scrab whose rewind went back to a save in another path, by the
    // secret's path: counted on when it is gone into again, IntoSecret, and the way into its path from there taken as not
    // gone for. The Mudanchee vault's Secret 15 from the hub, sa11s1: dead in the Scrab pen once, back in the hub, and its
    // door to path 2 now dearer than the well to path 3 (PathKnowledge::mExitUses): never gone back to, 4 Mudokons lost.)
    std::map<s32, s32> mSecretOutDeaths;
    // (the secret was gone into by the wells into the bird portal, ScrabPortalTask: only such a one is gone back into.
    // Not the hub's Secret 13, ScrabPortalDashTask: its path is the hub, gone back into from path 6 anyway.)
    bool mSecretByWells = false;
    // (AE, saving them, by the wells: the last save in another path as it is gone into, one is made at once where he
    // stands, the door of the secret's path, as it is gone into: Secret 15 from the hub, sa11s1, f4. Dead in it, the
    // rewind went back to the hub, and back in path 2 the way to the portal over the Scrab's floors was not planned
    // again: where the Scrab #5011 was then, they were cut off. MaybeCheckpoint.)
    bool mSecretDoorSave = false;
    s32 mSecretDoorX = 0;
    s32 mSecretDoorY = 0;
    u32 mSecretDoorFrame = 0;
    void SecretFailed();
    // Into the secret by the bird portal crossing through: its Mudokons (the ones on the portal's far screen's column,
    // from its screen down, not on Abe's: notHere). False if none.
    bool IntoSecret(s32 through, bool notHere);
    // (the secret's path and Mudokons as it was gone into, kept after mSecretPortal is let go of: its way out is gone by
    // after they are saved; what SecretMudsStep has done there; where the first of them was)
    s32 mSecretDashPath = -1;
    std::set<u32> mSecretDashMuds;
    s32 mSecretMudX = 0;
    s32 mSecretOutX = 0;
    s32 mSecretOutY = 0;
    s32 mSecretMudY = 0;
    bool mSecretCalled = false;
    bool mSecretLed = false;
    bool mSecretFetched = false;
    bool mSecretWordPending = false;
    s32 mSecretDrawn = 0;
    // What is done with a secret's Mudokons and Fleeches that the plan has no steps for (SecretMudsTask), before the
    // plan's first step; null if nothing
    // waitOnly: only the word to followers where they stand, from a reflex (nothing of the rest)
    std::unique_ptr<Task> SecretMudsStep(bool waitOnly = false, bool fetchOnly = false);

    // The cell a secret's Mudokon is chanted for from, as it waits on its portal's floor with a clear way there (-1: none)
    s32 SecretChantFrom(u32 mudId, u32 portalId) const;
    // (a path off the way gone into by an express well that a switch turns to it, ExitAllowed: as a secret, mSecretPortal
    // being kSecretByWell. mSideTripWellPath: the one the last plan let through (level x 1000 + path), its deaths so far
    // over every time it is gone into, and the ones given up)
    static constexpr s32 kSecretByWell = 1 << 30;
    s32 mSideTripWellPath = -1;
    std::map<s32, s32> mSecretPathDeaths;
    std::set<s32> mSecretPathsGivenUp;
    // Chants in a row to get out of a Paramite that no task has (AE, saving them: Replan)
    s32 mStrayParamiteChants = 0;
    // (the Mudokons alive the frame before, of the path seen then: which one a death was)
    std::set<u32> mMudsAlive;
    // The Mudokons of the path gone, not killed, and not yet named as saved (id, frame); the saved the count has risen by and the log has
    // not named; the frame the count rose at (NameRescued)
    std::vector<std::pair<u32, s32>> mMudsLeft;
    s32 mRescuePending = 0;
    s32 mRescuePendingSince = 0;
    void NameRescued();
    s32 mMudsAlivePath = -1;
    // (AE, saving them, the Brewery: the Mudokons that had an object last frame, as they were then: its brain state
    // before any death brain (5), whether it followed him, where it was. One gone from it as the killed count goes up
    // is the one killed: the count is kept when its object is destroyed, its body gone.)
    struct MudSeen final
    {
        s32 mState = 0;
        bool mFollowing = false;
        s32 mX = 0;
        s32 mY = 0;
        // (the frame its object was last there, while it is kept on after: a dead one's object is marked dead, and
        // it is counted killed only some frames on, as the object is destroyed)
        u32 mLastSeen = 0;
        // (sad or angry: the slapping leaves both it and the one slapping it so)
        bool mUpset = false;
    };
    std::map<u32, MudSeen> mMudsSeen;
    // How many saves there have to be left when it goes back one: two fewer than at the first failure since it
    // last got somewhere new (0: none has failed since)
    std::size_t mPopFloor = 0;
    s32 mTolerantSaves = 0;
    // What the try under way does differently from how the bot would play it (Lookahead::Way), whether it is a
    // try again at all, and how many saves somewhere new there have been since
    Lookahead::Way mVary = Lookahead::Way::eSame;
    bool mTryingAgain = false;
    s32 mVarySaves = 0;
    void StuckNow(const std::string& why);
    // Where the last saves were taken: one somewhere new is the tries having got him on
    std::set<std::tuple<s32, s32, s32, s32>> mSavePlaces;
    void TryFailed(BaseMap& map, const std::string& what);

    std::vector<u32> mInputs;
    u32 mInputsStartFrame = 0;
    bool mInputsStarted = false;

    bool mTracing = false;
    std::string mTrace;
    // The move last written to it (written again only when it changes)
    std::string mTraceMove;
    std::string mLog;
    std::set<s32> mOnlyEdges;
    u32 mWindowUntil = 0;
    bool mLetGoOnScreenChange = false;
    mutable s32 mRefusedAt = 0;
    ZCrossing::Leg mZLeg;

    std::map<s32, s32> mFloorWaitsIn;
};

} // namespace Bot
