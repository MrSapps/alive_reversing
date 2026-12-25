#pragma once
#include <optional>
#include "../Actions/TaskBase.hpp"
#include "../Actions/Items/Disarm.hpp"
#include "../Actions/Sligs/FlierClock.hpp"
#include "Go/WhenAsk.hpp"
#include "Hurry.hpp"

namespace Bot {

// Walk, hop, climb... to a cell the goal accepts, by the nav graph
enum class OneThreatVerdict;
class GoToTask final : public Task
{
public:
    // (how far past its bounds less 50 its walk goes on before it stands: measured on path 15, it turned at 537 and 887 in
    // bounds of 528..900)
    static const s32 kSligStopMin = 25;
    static const s32 kSligStopMax = 45;
    // (a Slig walks 25/9 of a pixel a frame; its turn takes some frames, and it faces the other way from early in it:
    // Slig::VIsFacingMe, from the turn's sixth frame on)
    static const s32 kSligWalk9 = 25;
    static const s32 kSligTurnMin = 6;
    static const s32 kSligTurnMax = 20;
    static const s32 kSligTurnFlip = 4;
    // Where he is a frame of a way: his feet, how tall he is then, and whether he is off the floor
    struct Body final
    {
        s32 mX = 0;
        s32 mY = 0;
        s32 mTall = 0;
        bool mHalf = false;
        // His box about his feet at full scale: how far up, and to the back and the front of the way he goes
        // (and how far down past them: hung from a ledge)
        s32 mUp = 53;
        s32 mDown = 0;
        s32 mBack = 14;
        s32 mFront = 14;
        bool mLeft = false;
        // Off the floor, in the air over it (a hop, a running jump)
        bool mAir = false;
    };
    // How tall he is to the mines standing, and at most along a roll (crouched as it starts and ends: RollClear)
    static const s32 kStandUp = 53;
    static const s32 kRollUp = 34;
    static constexpr s32 kSteadyCalls = 3;
    // The frames a walk (or run) from one cell to another along its floor takes, about
    static s32 WalkFrames(const NavGraph& nav, s32 from, s32 to, bool run = false);
    // The drill that reaches a cell and runs as things are, or null
    static const Entity* SweepOver(const NavGraph& nav, const World& world, s32 node);
    GoToTask(std::string name, std::function<bool(s32 node)> isGoal);
    // Got to the cell, or to the one beside it on its screen for a cell by a screen's edge (NavGraph::AtScreenEdge).
    // regions: the plan's (Domain::mRegions), when the cell is a crossing's end: the one beside it only in the same one
    // from: where he sets off from, if known (AO: whether the cell over a screen's edge is the side he goes to)
    static std::function<bool(s32 node)> CellGoal(const NavGraph& nav, s32 target, const std::vector<s32>* regions = nullptr, s32 from = -1);

    std::string Name() const override
    {
        return mName;
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // The frames a hang waits under a Slig that waits for a noise before it is given up (two rounds of a walker's beat), and under any other
    static constexpr s32 kNoiseHangWaitsMax = 600;
    // The frames after a run jump past a Slig that waits for a noise in which its one certain hit is expected
    static constexpr s32 kHitExpectedFrames = 90;
    static constexpr s32 kHangWaitsMax = 3000;
    static constexpr s32 kListenWaitMax = 600;
    static std::function<bool(s32 node)> PortalLandingGoal(const NavGraph& nav, s32 edge, s32 next, std::function<bool(s32 node)> goal, bool watched = false);
    static constexpr s32 kClimbHereBack = 20;
    static constexpr s32 kClimbTopBack = 60;
    static constexpr s32 kClimbSligWaitMax = 600;
    // (the frames a leg is shorter than the window by: the window is certain already (least stands seen, 1.5 px a frame at the most); measured windows are 12 wide, aimed 6 in)
    static constexpr s32 kLeadMargin = 5;
    static constexpr s32 kLeadLaps = 4;
    // (AO) The step of path (edges from the cell cur) that goes onto the screen of Slig spawners a claw's alarm lets out with
    // that alarm on now (Domain::AlarmLetsOut), along a floor from cur; -1 when none. frames: the alarm's length, when given.
    // What the Scrab's run covers while he stands in a landing: its 14 run frames are 100 px (Scrab.cpp's table), the landing is stood in 18 frames
    // (measured), and it has him within a box's reach (37) of where it is
    static constexpr s32 kScrabRunPx = 100;
    static constexpr s32 kScrabRunFrames = 14;
    static constexpr s32 kLandStandFrames = 18;
    static constexpr s32 kScrabBoxReach = 37;
    static constexpr s32 kLandRunReach = kLandStandFrames * kScrabRunPx / kScrabRunFrames + kScrabBoxReach;
    // The frames from hung to up (24) and to off its floor by a running jump (12), and some over
    static const s32 kUpAndOff = 60;
    static const s32 kTurnBacksMax = 6;
    // (calls, each two frames)
    static const s32 kLeadLiftWaitMax = 150;
    // AO, saving them: hung at this node he is done, whatever the holds for a hang (a greeting follows that times the climb itself)
    void ErrandHang(s32 node)
    {
        mErrandHang = node;
    }

private:

    // What GoToTask::Next has found by the time it comes to the step along the edge in hand
    struct Way final
    {
        const AbeState& mAbe;
        NavGraph& mNav;
        s32 mCur;
        std::vector<s32>& mPath;
        bool mAtGoal;
        bool mLed;
        bool mZOther;
        std::size_t mSweepStop;
        bool mSweepWalk;
        std::size_t mSweepRoll;
        bool mWasDucked;
        const NavEdge& mFirst;
        bool mOverGap;
    };

    // What the rules of Next hand on to each other: filled in the order of the rules, read only by the rules behind the one that fills it
    struct Going final
    {
        Bot& mBot;
        const std::string& mLastFailed;
        s32 mCur = -1;   // filled by FindWhereHeIs
        std::vector<s32> mPath;   // filled by FindTheWayTheFollowersCanTake
        bool mAtGoal = false;   // filled by FindTheWayTheFollowersCanTake
        bool mLed = false;   // filled by FindTheWayTheFollowersCanTake
        bool mZOther = false;   // filled by AvoidLeapsThatGotHimShot
        NavGraph::EdgeCost mGoCost;   // filled by FindTheWayToTheGoal
        bool mWindowOwnsCrossing = false;   // filled by StayInCoverWhileTheHoldLasts
        bool mStepInCover = false;   // filled by FindIfTheStepStaysInOneCover
        std::size_t mSweepStop = 0;   // filled by WorkOutHowFarPastTheDrills
        bool mSweepWalk = false;   // filled by WorkOutHowFarPastTheDrills
        std::size_t mSweepRoll = 0;   // filled by WorkOutHowFarPastTheDrills
        bool mWasDucked = false;   // filled by WorkOutHowFarPastTheDrills
        bool mRollingOn = false;   // filled by WorkOutHowFarPastTheDrills
        bool mHoistRun = false;   // filled by TimeTheStepForFlyingMines
        const NavEdge* mFirst = nullptr;   // filled by TakeTheFirstEdgeOfTheWay
        bool mOverGap = false;   // filled by WaitForTheScrabUnderTheLedge
        std::optional<Way> mWay;   // filled by GatherWhatTheStepIsWorkedOutFrom
    };

    // One rule of Next: gives a step, or nothing, and then the next rule looks
    struct Rule final
    {
        const char* mName;
        std::optional<TaskStep> (GoToTask::*mAsk)(Going&);
    };
    static const Rule kRules[];

    struct Walking;
    struct Walking;
    // end of parts of RunTheWayWhenChased
    struct OneThreat;
    // end of parts of WorkOutHowTheSligsOnTheFloorAreGotPast
    // end of the parts of WalkStep (written by cut_inner.py)
    // (the running jump told of last by WalkStep's run into it)
    s32 mRunIntoJumpTold = -1;
    // (AO, saving them: the walk was cut short by the run on into the portal's jump, and the step is done: the portal is the next step's)
    bool mRanOnThrough = false;
    std::string mName;
    std::function<bool(s32)> mIsGoal;
    Gait mTopGait = Gait::eRun;
    bool mQuiet = false;
    s32 mLastEdge = -1;
    // A lift ridden with the beast (RideLiftStep) that he has got off on to work: its edge, kept to until he is on again
    s32 mRideLiftEdge = -1;
    s32 mRideLiftSteps = 0;
    // (and the cell off its platform he gets on again from, where it stops at a floor: on the platform up works the lift)
    s32 mRideLiftOff = -1;
    // The last walk begun, from and to which cell and when, and how often one has gone straight back on it: see
    // GoToTask::Next, to and fro
    s32 mWalkedFrom = -1;
    s32 mWalkedTo = -1;
    s32 mWalkedAt = 0;
    // Presses to get on the beast that left him where he was (GoToTask::Next)
    s32 mMountPresses = 0;
    // When Elum was last called over to be got on
    s32 mCalledMount = -100000;
    s32 mToAndFro = 0;
    s32 mToAndFroWaits = 0;
    s32 mReflexes = -1;
    bool mPastScrabs = false;
    bool mHurry = false;
    bool mPlanSecond = false;
    bool mChased = false;
    bool mRollOff = false;
    bool mDropTimed = false;
    // Turned away from a running jump with a one-cell run-up, so that its run starts out of the turn
    bool mJumpTurned = false;
    // AO: stepped back a cell for a run up to a running jump whose takeoff is where he stood (RunJumpStep)
    bool mJumpBackedUp = false;
    // (AE, saving Mudokons: the running jump last told of in the log, with its run in the open under Sligs)
    s32 mJumpTold = -1;
    // AO: chants at a bird portal not open yet, before the way goes within three cells of it
    s32 mNearPortalChants = 0;
    // (AO, saving them: off the screen of a bird portal on the way whose doves are gone, and back, DovesOffStep)
    std::unique_ptr<GoToTask> mDovesOff;
    // (AO: let out by a bird portal onto the level of Paramites that team up there, with meat: a piece thrown down on his screen at
    // once, for them to go after, before he goes on. 0 none, 1 to face and take it in hand, 2 to throw, 3 until they are after it.)
    s32 mArrivalFeed = 0;
    s32 mArrivalFrames = 0;
    bool mArrivalLeft = false;
    s32 mArrivalKind = 0;
    // (AO, saving them: the frames the chant for a bird portal waited for the Slig on the screen to go)
    s32 mPortalSligWaits = 0;
    // The frames waited at the top of a hoist for the Sligs below to walk away
    s32 mDropWait = 0;
    s32 mLastFrom = -1;
    s32 mSameSpot = 0;
    s32 mOffGraph = 0;
    s32 mSteps = 0;
    bool mWaited = false;
    // Frames spent waiting for a Slig to look the other way
    s32 mHiding = 0;
    // (frames waited for a Scrab on the ledge over him to be behind him, AO)
    s32 mLedgeScrabWaits = 0;
    // How long the nearest Slig of his floor has stood with its face to him (the way out of a shadow)
    s32 mNearStood = 0;
    // A Slig that stands (where, and the way it faces): the frame it was first seen to, and the last it was
    struct Stood final
    {
        s32 mX = 0;
        bool mLeft = false;
        u32 mSince = 0;
        u32 mLast = 0;
    };
    std::vector<Stood> mStood;
    bool ZMove(Bot& bot, const NavGraph& nav, const std::vector<s32>& path, s32 cur, std::size_t far, TaskStep& step);
    s32 mZStanceAt = -1;
    // AE, saving them, the Barracks: steps back into a cover for a leap that would start in the open
    s32 mZStepBacks = 0;
    bool mZStanceUp = false;
    s32 mZStanceEdge = -1;
    s32 mZStanceUpEdge = -1;
    s32 mZStanceFlips = 0;
    std::string mZStanceSaid;
    // Such a way was made and the cover it was for is not reached yet
    bool mZLeapt = false;
    // Frames such a way has been held back for flying mines over it
    s32 mZBombWait = 0;
    // (AE, saving them, the Barracks: how often a leap out of a cover was decided at once from the same cell for the same
    // edge, with him still there: ZLeap)
    s32 mZGoCell = -1;
    s32 mZGoEdge = -1;
    s32 mZGoCount = 0;
    // Where such a way lands with another to make from there, and the cover a step or two aside of it to go to
    // first (0: none)
    s32 mZSideAt = -1;
    // The cover he is in and the frame he came into it on
    s32 mZCoverCur = -1;
    // AO: the one owner of the way over a screen with Sligs in the background (ZCrossing.hpp)
    ZCrossing mZCross;
    s32 mZArrived = 0;
    // Leaps out of the cover he is in that would get him shot, left out of the way while another is looked for,
    // and none other found: the best of them is made
    std::set<s32> mZAvoid;
    bool mZSettle = false;
    s32 mZBest = -1;
    s32 mZBestBursts = 0;
    // The frame the leap was last timed on
    s32 mZPlanned = 0;
    s32 mZSideX = 0;
    // The frames waited in cover for them with no period known, and what was last said of it
    s32 mZWaits = 0;
    s32 mZSaid = -1;
    // (AE, saving them, the Brewery: the frame the ones he leads were last told to follow while he waits in a cover, ZLeap)
    s32 mZLeadTalk = -1;
    // (AO: the cell where the ride past a flying mine before a screen of Sligs in the background was last said to be timed)
    s32 mMinesFirstSaid = -1;
    // (AO: where to run on to from the landing of a ridden jump over a screen of Sligs in the background, 0: none)
    s32 mRunOnTo = 0;
    std::string mZWhat;
    // The next roll as last worked out: for which cell, cover and periods, the frame to make it on and where to
    s32 mZFrom = -1;
    s32 mZPeriods = 0;
    s32 mZFar = 0;
    s32 mZGo = 0;
    s32 mZHold = 0;
    // The cell a leap ends at under a cover that only hides him crouched (as worked out, and as gone for)
    s32 mZLowLand = -1;
    s32 mZCrouchAt = -1;
    // With no beat known: the frames waited for each Slig of the background to walk away
    s32 mZAwayWaits = 0;
    s32 mZTo = 0;
    // Chants at a bird portal that has not opened yet
    s32 mPortalChants = 0;
    // (AE, saving them, the Barracks' path 14, Secret 20: frames waited, before going down onto its bird portal's screen, for
    // the flying Slig over it to be elsewhere)
    s32 mSecretWait = 0;
    s32 mSecretChants = 0;
    // Times he was sent to two cells before an open portal
    s32 mPortalBacks = 0;
    // Times he was sent off to chant at a portal not open yet
    s32 mPortalOffs = 0;
    // Tries at a teleporter that goes off when its plate is stood on
    s32 mPlateSteps = 0;
    // Steps spent waiting for a Slurg to get out of the way
    s32 mSlurgWaits = 0;
    s32 mHopWaits = 0;
    // (AO) the frames waited for a Slig that listens to a noise of his to be done (ListeningSligOnLevel)
    s32 mListenWaits = 0;
    // (AO) the frames waited under a hoist for the Sligs of both floors to have their backs turned (ClimbSortieWaits)
    s32 mClimbSligWaits = 0;
    // (AO: frames held off the screen of Slig spawners while a claw's alarm that lets them out is on, AlarmHold)
    s32 mAlarmWaits = 0;
    // (AE save_all: the steps an open piece was held for, OpenPieceGo)
    s32 mOpenWaits = 0;
    // (AE save_all: the steps in a row the Sligs of the landing's floor have been clear of it, HopLateGo)
    s32 mHopClearFor = 0;
    // (the older rule of the step is in use, logged once, OpenOwns)
    bool mOpenNeverLogged = false;
    s32 mFallSligWaits = 0;
    s32 mFallSweepWaits = 0;
    // Frames waited before an electric wall for the Mudokons following to be clear of the plates that work it
    s32 mWallWaits = 0;
    // Frames waited in a shadow for the Sligs of its floor to walk away
    s32 mShadowWaits = 0;
    // (AE save_all, the Brewery's path 15: frames waited in a shadow for a way to the next that no Slig sees, FloorLegSeen)
    // (AE save_all, the Brewery: frames stood below a hoist for Sligs that turn where they stand, TimedSligsClear)
    s32 mTimedWaits = 0;
    // Over what a switch that keeps turning over shuts (see Next): waits for it, and whether he is on it now
    s32 mHangSeenWaits = 0;
    s32 mCycleWaits = 0;
    // (AE, saving them, Zulag 1: frames waited on a switch only seen turning over before, for it to turn over now)
    s32 mCycledBeforeWaits = 0;
    s32 mCycleSwitch = -1;
    bool mCycleOn = false;
    // The dash over it: where to, which way, and where the step in hand was to end
    s32 mCycleDashTo = -1;
    s32 mCycleDashDir = 0;
    s32 mCycleGoalX = 0;
    // Frames a move through Sligs' sight was put off for a Greeter's beam
    s32 mGreeterWaits = 0;
    // For each Slig about (as World::mSligs has them): the frame it last did anything but stand
    std::vector<s32> mSligMoved;
    s32 mHopFaced = -1;
    s32 mFallerWaits = 0;
    s32 mFallerLeft = -1;
    s32 mDrillWaits = 0;
    // (the hoist timed with 3 either side of him, not 12: no time for it in a whole stroke the wider way)
    bool mHoistNarrow = false;
    s32 mHoistCommit = -1;
    s32 mSlogHangs = 0;
    // (AO: the frames hung from a ledge caught across a gap while a Slig awake is on the screen of its floor)
    s32 mSligScreenHangs = 0;
    // AO: the frames hung waiting for the pull up and the run on to be out of the Sligs' line
    s32 mRunHangs = 0;
    s32 mErrandHang = -1;
    // The retry's delay, kept for the hang that follows the first hop (a try after a death in the line of an awake Slig)
    s32 mHangDelay = 0;
    u32 mWindowTarget = 0;
    std::vector<u32> mWindowLevel;
    s32 mWindowHolds = 0;
    bool mWindowOpened = false;
    std::map<u32, std::pair<s32, s32>> mWindowStood;
    s32 mHopOverAt = -1;
    bool mFallerUnder = false;
    bool mFleechAwakeHere = false;
    s32 mLandWaits = 0;
    // Frames held back for AO's swinging balls and bats (AoSwingHold)
    s32 mSwingWaits = 0;
    // (down on purpose for them: not stood up again by the way on, AoSwingHold says when)
    bool mSwingDuck = false;
    // (AO: stopped on a foot switch whose rock comes down on the way on: where, and when the stop was asked for, WalkStep)
    s32 mPlateStopX = 0;
    u32 mPlateStopFrame = 0;
    // Steps spent at a door waiting for a lock's ghost to open it
    s32 mGhostWaits = 0;
    // Steps spent under a hoist until the Slig that walks the floor over it has its back to him
    s32 mSligWaits = 0;
    // (AE, saving Mudokons: the waits under a hoist up out of a shadow on a floor awake Sligs walk)
    s32 mShadeHoistWaits = 0;
    // AO: frames spent under a hoist for a Scrab running at him to start its slide to a stop (ClimbStep)
    s32 mScrabHoistWaits = 0;
    std::string mTeleWhy;
    // (where each Slig was seen to turn round: [0] its left end, [1] its right end, 0 while not seen; and the way it last faced)
    // (the frame a Slig of his own floor was first seen to face him as he waited, -1: none does)
    s32 mUrgentSince = -1;
    // (the way on from where the teleporter lets him out leaves its screen along that floor: run, not sneaked)
    bool mTeleOff = false;
    s32 mTeleOffDir = 0;
    // (the run off was begun at the goal of this GoTo: done when it is over, not back to the goal)
    bool mTeleRunOffAtGoal = false;
    // (that run, held off the end of the floor: Next)
    std::unique_ptr<Task> mTeleRunOff;
    // Under a ledge a Slig stands on: whether it has been seen with its face to him, has its back to him now and
    // since which frame, the waits for it to turn, and the times he went back to a shadow from there
    bool mLedgeToward = false;
    bool mLedgeAway = false;
    u32 mLedgeSince = 0;
    s32 mLedgeWaits = 0;
    // (AE, saving them: the height of the floor last said to have a Slig over the next hoist up)
    s32 mTopSligSaid = -1;
    s32 mLedgeRetreats = 0;
    // The last cell he was in that is in a shadow, and the way back to it
    s32 mSafeNode = -1;
    std::unique_ptr<GoToTask> mBack;
    // Waits at a teleporter for the Slig of the floor it goes to to leave
    s32 mTeleWaits = 0;
    // Waits for a Slig that faces where a drop on his way lands to turn or go
    s32 mFacingWaits = 0;
    // AO, saving them: waits in a shadow for a Slig walking its beat on that floor to be far enough off, BeatRoom
    s32 mBeatWaits = 0;
    // AE, saving them, the Barracks: the way's first walk, its way (-1 left, 1 right) and the cell it set out from, and
    // how often it has turned back from another cell (a way that changes as he walks it, back and forth)
    s32 mFlipDir = 0;
    s32 mFlipCur = -1;
    s32 mFlips = 0;
    // Waits for a Scrab loose under a ledge he is about to hang from to be gone from under it
    s32 mScrabUnderWaits = 0;
    // Waits over a floor a Slig walks for it to leave before he drops onto it
    s32 mFallWaits = 0;
    // The flying Slig of the screen he is about to drop onto out of a tunnel, and the frames waited for it to
    // have gone by under the tunnel's end
    FlierWatch mFlierWatch;
    s32 mFlierWaits = 0;
    // (AE, saving them: waited at the top of a hoist under a drill over his head for the walk on, RollStep)
    s32 mWalkInWaits = 0;
public:
    // AE: what a thing that falls over and over (FallingItem) says of the way ahead from the cell cur: go, wait
    // where he is, or walk to the cell beside where it comes down and wait there. His box's sides, whether he
    // stands settled, the frames it had left when last asked (-1: not asked) and how long he has waited.
    struct FallerCall final
    {
        enum Kind
        {
            eGo,
            eWait,
            eBeside
        };
        Kind mKind = eGo;
        // He stands under one: nothing is waited for, and he is to be out from under it at a run
        bool mUnder = false;
        // Go, because it is down before his box is in under it / because it has just smashed
        bool mAllButDown = false;
        bool mSmashed = false;
        s32 mBeside = 0;
        s32 mLeft = 0;
        s32 mNeed = 0;
        s32 mEnters = 0;
        s32 mFar = 0;
        const RockAt* mWhat = nullptr;
    };
    static FallerCall Faller(const NavGraph& nav, const World& world, const std::vector<s32>& path, s32 cur, s32 boxX1, s32 boxX2, bool settled, s32& lastLeft, s32 waits);


private:
    // The Slig on his level and screen that would hear him where he is hidden: the way it faced when last looked
    // at (-1: none there), the frame it turned that way, and whether that turn was seen (not just found so)
    s32 mHushFacing = -1;
    u32 mHushSince = 0;
    bool mHushKnown = false;
    bool mHushLogged = false;
    bool mChaseLogged = false;
    s32 mLureWaits = 0;
    // Frames waited for a Slog under the ledge to leap up, and whether it was in the air the frame before
    s32 mSlogWaits = 0;
    bool mSlogUp = false;
    // For each Slog of the world's list: how many frames it has been in its leap up (-1: not leaping)
    std::vector<s32> mLeapAge;
    // Frames waited at an electric wall that an angry Mudokon's lever turns on and off
    s32 mFenceWaits = 0;
    // The shadow cell to step into once let down beside it (HoistDownStep), where he lands, and steps so far
    s32 mShadeAfterDrop = -1;
    s32 mShadeFrom = -1;
    s32 mShadeSteps = 0;
    // Frames waited for a lift that is on its way to the stop he would walk onto, and where it was last
    // Pulling the lever that sends a lift to the stop the way goes onto
    // (also a lever pulled for a gate on the way, leading: mGateCalls)
    std::unique_ptr<Task> mLiftCall;
    s32 mLiftCalls = 0;
    s32 mGateCalls = 0;
    bool mPullGates = false;
    s32 mLiftComeWaits = 0;
    s32 mLiftComeY = -100000;
    s32 mUnseenWaits = 0;
    // Chants made to go invisible
    s32 mInvisChants = 0;
    s32 mInvisWaits = 0;
    // Frames spent waiting for a drill to be out of the way
    s32 mSweepWait = 0;
    // (AO, saving them) The drill being waited for has been logged
    bool mSweepSaid = false;
    // (AO, saving them, leading) Frame of the last hello to the ones following, said to keep them by him through the wait
    s32 mSweepHelloAt = -1;
    // (AE, saving them: under a row of drills too long to roll under in one, a cell or more at a time, crouched between
    // (LaneHop); and the frames waited so with no way through in sight)
    bool mLaneHop = false;
    s32 mLaneWait = 0;
    // Walking the stretch a drill sweeps is never clear in the frames ahead, as worked out when the wait began
    bool mWalkHopeless = false;
    s32 mDwell = 0;
    // Frames waited for a Slog to leave the landing of a fall, and the most waited
    s32 mLandingWait = 0;
    static const s32 kLandingWaitMax = 600;
    s32 mStand = 0;
    bool mStayDown = false;
    // Frames waited for a drill in a gap to be clear of a running jump over it
    s32 mJumpDrillWaits = 0;
    // (AE, saving them, the Brewery: frames waited to ride a lift through where a drill goes across its shaft)
    s32 mLiftDrillWaits = 0;
    // (and a ride down held short of it while its screen isn't on yet: 1 riding to mShaftHoldY, 2 held there, 0 none; the
    // ride's edge)
    s32 mShaftHold = 0;
    s32 mShaftHoldY = 0;
    s32 mShaftHoldEdge = -1;
    s32 mShaftHoldStill = 0;
    s32 mShaftHoldLastY = 0;
    // Frames waited for a door he is on his way through before it is judged
    s32 mDoorWaits = 0;
    // Frames a hop or a drop that comes down under a thing that falls was put off for it
    s32 mHopFallerWaits = 0;
    // Pulling the lever that stops the drill in the way
    std::unique_ptr<Task> mStop;
    s32 mStops = 0;
    bool mTrapTried = false;
    s32 mRetreats = 0;
    bool mLeading = false;
    // (AE, saving them: frames waited up there for a Greeter by where a leap lands)
    s32 mGreeterLandWaits = 0;
    // (and for a Greeter by a roll along its floor, ZWatched)
    s32 mGreeterRollSince = -1;
    // (AE, saving them, the Barracks: the frame he began waiting in a cover for the Sligs to let the Mudokons he leads
    // through the open, -1 when not)
    s32 mLeadZSince = -1;
    // (the Barracks owner: the frames of a run leg begun and its buttons; of a walk leg begun, nothing holds or times him till then)
    s32 mLeadBest = 0;
    s32 mLeadRunStopX = 0;
    s32 mLeadRunHeldNow = 6;
    s32 mLeadRunFrom = -1;
    s32 mLeadRunUntil = -1;
    u32 mLeadRunBits = 0;
    s32 mLeadGoUntil = -1;
    s32 mLeadGoFrom = -1;
    s32 mLeadWordAt = -1000000;
    // Leading: the ones seen following him, and how often one was told to again
    std::vector<u32> mFollowers;
    // Leading past a thing that falls over and over (AE saving them): 1 the ones following told to wait, he on his way past
    // it; 2 told to follow again, timed for it (RecruitTask). Its box, and the ones got past already.
    s32 mFallerLead = 0;
    // Leading (AE saving them, the Brewery): one of them shut away by a slam door, the foot switch on his side stepped on:
    // >0 the ones following told to wait, then the steps of his trip there and back (PlateTrip; counts them); how many times
    s32 mPlateStage = 0;
    s32 mPlateStep = 0;
    std::vector<std::array<s32, 3>> mPlateTrip;
    s32 mPlateOpens = 0;
    s32 mFallerLeadX1 = 0;
    s32 mFallerLeadX2 = 0;
    s32 mFallerLeadFrames = 0;
    // (AE, saving them, the Brewery: out of a cover under Sligs in the background, the ones following told to wait, he
    // over alone, then they are called: 1 told to wait, 2 called. Where from, when, and who.)
    s32 mBgSplit = 0;
    s32 mBgSplitFrom = -1;
    s32 mBgSplitX = 0;
    s32 mBgSplitSince = 0;
    std::vector<u32> mBgWaiters;
    // (the cover past the open he goes to alone and calls them from, and whether he was sent there)
    s32 mBgSplitCover = -1;
    s32 mBgSplitGos = 0;
    std::vector<s32> mFallersPast;
    s32 mRegains = 0;
    // Crouched before a drill, to roll through under it
    bool mSweepDuck = false;
    // A roll timed through drills that goes on past a drop: the cell it goes on to, and how many steps it has
    s32 mRollTo = -1;
    s32 mRollOn = 0;
    bool mHoistRun = false;
    // Frames waited, leading, for a way the ones following can come by
    s32 mLeadNoWay = 0;
    // (AO, saving them) the cell he was settled at, the one before, and the returns to the one before (TurnedBack); what the
    // last step of the walk was by, for the log of the second return
    s32 mTurnCell = -1;
    s32 mTurnPrev = -1;
    s32 mTurnBacks = 0;
    std::string mWalkFlags;
    // (AO, saving them) frames waited, leading, for the ones following to be on the lift's platform
    s32 mLeadLiftWaits = 0;
    // (AE, saving them, the Barracks: a lift on the way of the ones he leads, away from the stop they walk onto. 1 leading
    // them to the cell before it (mLiftBoard, the goal for now), 2 bringing the lift to its stop (mLiftStopAt), 3 done)
    // (AE, saving them, the Barracks: all o' ya said to the ones he leads, follow me next, and when; see the ones that stop)
    s32 mAllYaAt = -1;
    s32 mLiftStage = 0;
    s32 mLiftBoard = -1;
    s32 mLiftStopAt = -1;
    s32 mLiftBoardWaits = 0;
    // (and the words to them about it: 1 all o' ya said, at mLiftTalkAt)
    s32 mLiftTalk = 0;
    s32 mLiftTalkAt = 0;
    std::function<bool(s32)> mGoalAfterLift;
    // Lift stops seen without their lift while he was at this, when each lift last came to its stop, and the frames
    // waited for them all to have just come (WalkStep)
    std::set<s32> mLiftAway;
    std::map<s32, s32> mLiftCame;
    s32 mLiftWaits = 0;
    // (the frame watching them began, -1 not yet)
    s32 mLiftWatchFrom = -1;
    // That, from standing: at a run
    bool mRunOn = false;
    // Flying mines that only leave the time for the way on at a run (BombStep)
    bool mRunOnly = false;
    // Flying mines: frames spent watching them and waiting for them, and crouched where one goes over his head
    s32 mBombWatch = 0;
    s32 mBombWait = 0;
    // Up two hoists in one go (Next): frames since the press, the node he hangs from at the end, the waits for the mines hung
    s32 mChain = 0;
    s32 mChainTo = -1;
    s32 mChainWaits = 0;
    // Down a hoist and off the floor under it in one go (Next): frames since the press, the y of that floor, the way off its end, the waits for the mines
    s32 mDescend = 0;
    s32 mDescendFloor = 0;
    bool mDescendLeft = false;
    s32 mDescendWaits = 0;
    // (AE, saving them: a roll and the floor after it only leave the time rolled through (BombStep)
    bool mRollAlong = false;
    // (and that roll on under way: he stays down for it, see GoToTask::Next)
    bool mRollAlongOn = false;
    // (AO: and waiting for their laps to be known before a way they leave no time for is given up)
    s32 mBombUnknownWaits = 0;
    bool mBombDuck = false;
    // Hung from a far edge for the flying mines to go over (HangGap): up when they leave the time
    bool mMineHang = false;
    s32 mMineHangWaits = 0;
    // (hung from a ledge, the frames waited to let go onto a floor a Slig is on)
    s32 mHungDropWaits = 0;
    // (AE, saving them, FeeCo: the ones following split up at a fast drill: 1 told to wait, 2 one of them told to follow again)
    s32 mDrillSplit = 0;
    s32 mDrillSplitWaits = 0;
    s32 mDrillSplitTries = 0;
    // A Slig taken over and walked into a flying mine that is in the way (once a walk)
    std::unique_ptr<Task> mBombSlig;
    bool mBombSligTried = false;
    // The cell he is set to go on from when the mines were out of the way, and until when
    s32 mBombUp = -1;
    u32 mBombUpAt = 0;
    s32 mHangFails = 0;
    // The game's say on when to go (WhenToGo)
    WhenAsk mWhen;
    // Hung under a Slig that stands guard: the frames waited for it to turn its back, and whether that was said
    s32 mHangWaits = 0;
    bool mHangSaid = false;
    // (AE save_all: the way on from the ledge he hangs under, for the Sligs that turn where they stand, TimedSligsClear)
    s32 mHangRestTop = -1;
    std::vector<s32> mHangRest;
    s32 mLiftGlide = 0;
    // AE, saving Mudokons: the screen of a lift's stop last turned back from for its Sligs in the background, and when
    std::map<s32, s32> mLiftFaced;
    // Where the lift was a step ago, and the steps it has stood there between two stops
    s32 mLiftGlideY = -100000;
    s32 mLiftStood = 0;
    s32 mLiftHold = 0;
    // AE, saving them, the Brewery's path 9: the caged Slig whose floor a lift ride passes, timed (ShaftSligHold): seen facing
    // the shaft, the frame it was first seen with its back to it after that, frames waited
    bool mShaftSawFace = false;
    s32 mShaftBackSince = -1;
    s32 mShaftWaits = 0;
    s32 mLeadWaits = 0;
    std::function<bool(s32)> mRefuse;
    // (AO, saving them: one that follows called down off the end of its floor from the floor below: which, the calls so far, when the
    // last was, the wait for it to stand at the end, and where it was last)
    u32 mCallMud = 0;
    u32 mCallNone = 0;
    s32 mCallDowns = 0;
    s32 mCallAt = -1000;
    s32 mCallWaits = 0;
    s32 mCallMudX = 0;
    std::unique_ptr<DisarmTask> mDisarm;
    s32 mDisarms = 0;
    // After a drop with Mudokons in tow: the cell a few on from the ledge to wait in. They only walk off it after
    // Abe when he is more than two cells away, and lose interest if he stands under them for long.
    s32 mAwayNode = -1;
    s32 mAwayTries = 0;
};

} // namespace Bot
