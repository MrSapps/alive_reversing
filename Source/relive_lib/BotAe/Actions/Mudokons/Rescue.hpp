#pragma once
#include <optional>
#include "../TaskBase.hpp"
#include "Kill.hpp"
#include "Recruit.hpp"
#include "../Use/Use.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// What the rescue of a Mudokon is at.  (1, 2 and 6 were numbers of the old phases that nothing ever set: the last case of the switch, the default,
// would take them as it takes eChant.)
enum class RescuePhase
{
    eLeadItToThePortal = 0,   // to the portal
    eLetItCatchUp = 3,   // let it catch up
    eChant = 4,   // at the portal: chant (the default of the switch)
    eStartOverFromOffTheScreen = 5,   // back from off its screen: start over
    eWaitUntilItIsDownFromTheTrapDoors = 7,   // led onto the trap doors: until it is down on the portal's floor
    eGoBackOntoTheScreen = 8,   // off the portal's screen: back onto it
    eChantAfterComingBack = 9,   // back: chant
    eGoOffTheScreenOutOfReachOfTheDoves = 10,   // AE: out of reach of the doves with it
    eComeBackToACellOutOfReachOfTheDoves = 11,   // AE: off its screen: back to a cell out of reach, then chant
    eLeadItToTheLeverOfTheSwitchThatShutsTheWay = 12,   // AE, the Brewery: led to the lever of a switch that shuts the way
};

// Talk a Mudokon into following, lead it to a bird portal and chant it through
class RescueTask final : public Task
{
public:
    static s32 SafeLedge(const Bot& bot, bool half, s32 cam, s32 underX, s32 liveY);
    RescueTask(u32 mudId, u32 portalId)
        : mMud(mudId)
        , mPortal(portalId)
    {
    }
    std::string Name() const override
    {
        if (mOffDrill)
        {
            return "Lead Mudokon#" + std::to_string(mMud) + " from under Drill#" + std::to_string(mOffDrill);
        }
        if (mDownOnly)
        {
            return "Lead Mudokon#" + std::to_string(mMud) + " down to the floor of BirdPortal#" + std::to_string(mPortal);
        }
        return "Rescue Mudokon#" + std::to_string(mMud) + " via BirdPortal#" + std::to_string(mPortal);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // AE, killing them: a blind Mudokon does not follow, so it is killed where it stands before any chant for it, once
    // (and chanted for if there is no way to it)
    // (AO, saving them: what he does by a sack over a pack, each decision of the steps as a function of what he sees, for the tests: whether all the pack of his
    // floor is at the meat, when the wait for it is over, whether he waits for the meal before walking out to the sack, and whether the Mudokon led by x
    // counts as stood where it is)
    static bool PackAfterTheMeat(const World& world, const NavNode& to);
    static bool PackSackLeaves(bool after, s32 frames);
    static bool SackMealWaits(bool ae, s32 rocks, s32 phase, s32 waited, bool meal);
    static bool MudokonStood(bool there, bool packFed, s32 liveX, s32 byX);
    static bool KillBeforeChant(bool killsLed, s32 sw, bool blind, bool live, bool tried)
    {
        return killsLed && sw <= 1 && blind && live && !tried;
    }
    // AO, saving them: the bird portal of a Mudokon chanted for from a floor it can't be led from has lost its doves (a blast
    // or a shot on its screen as it waited: BirdPortal::IdlePortal_1, kEventShooting), so no chant opens it till its screen is
    // come back to (as GoToTask::DovesGone)
    static bool ChantPortalGone(const World& world, const NavGraph& nav, const Entity& portal, const AbeState& abe);
    // AO, saving them: whether a sweep may be over a Mudokon's way off the end of its floor at endX,endY down to landX,landY,
    // some 30 to 200 frames from now (its "follow me" said then): by its middle only for a meat saw (SweepAt::mByMiddle)
    static bool DropSwept(const SweepAt& sweep, s32 endX, s32 endY, s32 landX, s32 landY, bool half);
    // AO, saving them: whether a Mudokon following him, at mudX on the floor of floorY, may be under a sweep on its walk to toX
    // as he goes off from abeX, turning first or not (it sets off once he is more than two cells from it, a few frames
    // after, and walks at 2.9 a frame: FollowerSetOff)
    static bool FollowerSwept(const std::vector<SweepAt>& sweeps, s32 mudX, s32 toX, s32 floorY, bool half, s32 abeX, bool turns);
    // AO: a meat saw over a follower's walk from mudX to toX on the floor of floorY that rests not at all between its strokes as
    // its switch is now and some 30 frames or more the other way (MeatSaw's two ways): it never leaves a gap for it to walk
    // under, and the other way does. nullptr if none.
    bool SawFlipLever(Bot& bot, const SweepAt& saw);
    // AO, saving them: whether pulling a lever of leverSwitch, whose timer trigger turns flipSwitch, also turns a door or wall of
    // the floor between the Mudokon (mudX) and aheadX, open now, shut on it
    static bool TimedFlipShuts(const NavGraph& nav, const World& world, s32 leverSwitch, s32 flipSwitch, s32 mudX, s32 aheadX, s32 floorY, bool half);
    static const SweepAt* GaplessSaw(const std::vector<SweepAt>& sweeps, s32 mudX, s32 toX, s32 floorY, bool half);
    // AO, saving them: a saw over a follower's way that never rests as its switch is (GaplessSaw), behind another of that switch,
    // nearer the Mudokon, that rests as it is and would not once it is turned: the cell between the two he leads it from (abeCell,
    // next to the far saw) and the one it stops at, a cell back (mudCell), and the first cell past the far saw (pastCell); false if none such
    static bool PocketBeforeSaw(const NavGraph& nav, const std::vector<SweepAt>& sweeps, s32 mudX, s32 toX, s32 floorY, bool half, s32& abeCell, s32& mudCell, const SweepAt** far, s32* pastCell = nullptr);
    bool PocketStep(Bot& bot, const Entity& mud, const Entity& portal, const std::string& lastFailed, TaskStep& out);
    // As FollowerSwept, for a set off from earliest to latest frames after the press
    static bool FollowerSweptSetOff(const std::vector<SweepAt>& sweeps, s32 mudX, s32 toX, s32 floorY, bool half, s32 earliest, s32 latest);
    // (frames from "follow me" to its first step, said from more than two cells off to one listening: PocketStep)
    static const s32 kFarSetOff = 42;
    // The first frame from his first press that a Mudokon following him, two cells or less from him, sets off on (it may be
    // up to 6 later)
    static s32 FollowerSetOff(s32 mudX, s32 abeX, bool turns, bool half);
    // AO, saving them: where on his floor to wait for a sweep to be clear of a Mudokon's way, so that it is clear of him as
    // well over the next frames: his cell where that is out of the sweeps' way, else the nearest cell of his line that is
    // (the nearer to towardX of two as near), or -1 with none
    static s32 SweepFreeWait(const NavGraph& nav, const std::vector<SweepAt>& sweeps, s32 abeNode, s32 towardX, s32 frames);
    // (AO) Back on a bird portal's screen from a trip off it to bring its doves back, at the cell from: whether he chants from there
    // rather than going on to the cell he chants from (chantFrom), because his way there (the cheapest, by cost) goes through a cell
    // within its doves' reach (Domain::AoDovesScared), which scares them off again; from itself is out of that reach
    static bool ChantFromWhereBack(const NavGraph& nav, const NavGraph::EdgeCost& cost, s32 from, s32 chantFrom, s32 portalX1, s32 portalY2, bool half);
    // AO, saving them: off a bird portal's screen and back by a hoist up that takes him over the screens' edge, let go of as soon as
    // the screen has changed, so he never sets foot on the floor up there (an AO long hoist: the screen changes as he goes up past
    // its edge, some 10 frames before he hangs from the ledge). The cell at the foot of the nearest such hoist he gets to without
    // leaving the screen, or -1; only where that is nearer than any cell off the screen (the Stock Yards' path 2: from 5610,795
    // the way off the screen by the portal of 2338 is shorter than the way up to the hoist of 5660,694). RuptureFarms' return path 16: the doves of the portal of 3636,1276 scared off by the Slig asleep
    // 48 from it, and the only way off that screen up to the floor of 795, where the Slig of 3462 shot him as he came up, 3 times.
    static s32 HangTripFoot(const NavGraph& nav, s32 from, s32 cam, const NavGraph::EdgeCost& cost, s32* footCost = nullptr);
    // Only as far along its way to the portal as takes it out from under the drill, and left there
    void LeadOffDrill(u32 drillId)
    {
        mOffDrill = drillId;
    }
    // The way the car is to go (-1 left, 1 right): the Mudokon is led to the other side of it, behind it, from wherever it stands (one beside it
    // on the side it came from is led further back, not past it)
    void LeadBehindFor(s32 pushDir)
    {
        mBehindDir = pushDir;
    }
    // Whether a Mudokon at x is led off far enough behind the car
    bool LedBehind(const Entity& car, const Entity& mud, s32 x)
    {
        return OffDone(car, mud, x, 0, true);
    }
    // (AE save_all) Only as far as the portal's floor, and left there, not chanted through: one of a team of wheels there
    // (Domain's BlindWheelCrews, Key::LedDown)
    void LeadDownOnly()
    {
        mDownOnly = true;
    }
    // (AE save_all, the Brewery) Only as far as the cell node on its way, and left there: gathered there with others to be
    // led on together (Domain's BlindSlogEscorts)
    void LeadTo(s32 node)
    {
        mLeadTo = node;
        mDownOnly = true;
    }
    // (AE save_all, the Brewery) Every blind one of its screen hears him: hello is "all o' ya" (BlindEscortTask)
    void LeadAll()
    {
        mAllHear = true;
    }
    // (AE save_all, the Brewery) The blind Mudokons stood or walking on its floor within reach of it, it too
    static std::vector<const Entity*> BlindGroupBy(const World& world, const Entity& mud, s32 reach);
    // (AE save_all, FeeCo) Another blind Mudokon following him, on the floor of y and further on the way dir than mud (the
    // furthest on), or null
    static const Entity* BlindAheadOf(const World& world, const Entity& mud, s32 y, s32 dir);
    // (AE save_all, the Brewery's Zulag 7) Whether a blind Mudokon listening at mudX on the floor of mudY, told follow me
    // now and told wait so that it stops at stopX on that floor, walks under the drill (as it will be, sweep) without being
    // touched: off some 54 frames from now (48..62), at 2.4 to 3 a frame, hit only with its middle within 3 of the drill's
    // rectangle and the drill's bottom down to its head (Drill::DamageTouchingObjects)
    static bool BlindWalkClearOfSweep(const SweepAt& sweep, s32 mudX, s32 mudY, s32 stopX);
    // (AE save_all, the Brewery) Another Mudokon on the floor of y within reach of x, not following him (nor a ring giver,
    // nor gone), the nearest: one of a group that is to go into the portal with the others, or null
    static const Entity* StragglerBy(const World& world, const Entity& mud, s32 x, s32 y, s32 reach);
    // (AO save_all) Once mud has stepped off the end of its floor (endNode) on its way to the portal of backFrom: another Mudokon
    // left on that floor (walked to from endNode by walks alone, where it was last seen), at its ease, not blind, not following,
    // when he has no near way back up from backFrom (abeCost, NearWay): the one to send off that end too before he goes down, or
    // null. Each trip back up is another crossing.
    // (AO save_all) The cells of mudNode's screen, within 150 of it, off its floor, that it comes down to by walks and falls
    // (Domain::AoMudReach), from which the way back onto its floor is far (AoFarOnto)
    static constexpr s32 kNoX = -100000;
    static std::set<s32> AoFarTellCells(const NavGraph& nav, s32 mudNode, bool half, s32 portalX = kNoX, const World* world = nullptr);
    // (AO) Another Mudokon is the one led (its follower state of the one before cleared) / the cells he is told from are known
    void SwapMud(u32 id);
    void NoteFarTell(const std::set<s32>& farTell);
    // For the tests: the follower state, set and read
    void SetFollowerStateForTest(bool wasFollowing, s32 offWaits, bool underFar)
    {
        mWasFollowing = wasFollowing;
        mOffWaits = offWaits;
        mUnderFar = underFar;
    }
    bool FollowerStateClear() const
    {
        return !mWasFollowing && mOffWaits == 0 && !mUnderFar && !mUnderGo;
    }
    bool UnderFar() const
    {
        return mUnderFar;
    }
    static const Entity* AoLeftOnFloor(const World& world, const NavGraph& nav, const Entity& mud, s32 endNode, s32 backFrom, const NavGraph::EdgeCost& abeCost);
    // (AE save_all) Whether a portal is a Shrykull's, wanting more than one Mudokon at one chant: its group goes in together
    static bool ShrykullGroup(const World&, const Entity* portal)
    {
        return portal && portal->mShrykullCount > 1;
    }
    // Others standing with it go too ("all o' ya"): the place behind the car is that many cells further back
    void LeadGroup(s32 others)
    {
        mGroup = others;
    }
    // AE: it is on a floor he can't get to, on the portal's screen: chanted for from the cell node, and it goes by
    // itself (Domain's MudokonThing)
    void ChantFrom(s32 node)
    {
        mChantFrom = node;
    }

private:
    // A blind Mudokon is walked to the portal's floor a straight stretch at a time: talked to from the side it
    // is to walk to, told to wait where the stretch ends, and dropped through the trap door it stops on.
    // True once it is there, else step is what to do.
    bool LeadBlind(Bot& bot, const Entity& mud, const Entity& portal, const std::string& lastFailed, TaskStep& step);
    // (AE save_all, the Brewery's Zulag 7: the blind ones led all together onto a lift to be ridden, see LeadBlind)
    bool ZulagSevenGroupRide(const Bot& bot) const;

    // Led off far enough: out from under the drill, or behind the mine car (a cell past it, away from where it was; AE,
    // saving them: two, the car set off kills one a cell from it. The Mines' path 5: #9000 stood at 2212 behind the car of
    // 2237, and the car's first move right ran it over.)
    bool OffDone(const Entity& off, const Entity& mud, s32 x, s32 y, bool twoCells = false)
    {
        if (off.mKind == EntityKind::eMineCar)
        {
            const s32 carX = off.mLive ? off.mLiveX : off.CentreX();
            return mBehindDir != 0 && (x - carX) * mBehindDir <= -(twoCells ? 2 : 1) * NavGraph::GridStep(mud.mHalf);
        }
        return !Domain::UnderDrill(off, mud, x, y);
    }

    u32 mMud;
    u32 mPortal;
    // (AO, saving them) Called off the end of its floor down onto another screen from a cell of its own screen past that end
    // (Domain::AoScreenDropEdge): the edge, the cell he calls from, how often he has gone there and said it, when he last did, and
    // where it stood then
    std::unique_ptr<GoToTask> mDropGo;
    s32 mDropEdge = -1;
    s32 mDropCall = -1;
    s32 mDropGoes = 0;
    s32 mDropCalls = 0;
    s32 mDropAt = -1000;
    s32 mDropMudX = -1;
    s32 mDropWaits = 0;
    s32 mDropSweepWaits = 0;
    // (it is down: he goes down after it, his own way, before leading on)
    bool mDropAfter = false;
    // (down after it: the cell he goes down to, and the times another way was taken, a fall of it given up)
    s32 mDropLand = -1;
    s32 mDropAgain = 0;
    s32 mChantFrom = -1;
    s32 mChants = 0;
    s32 mChantGoes = 0;
    // (AO: times gone off the portal's screen and back to bring its doves back, ChantPortalGone)
    s32 mChantOffs = 0;
    // (and back on its screen from such a trip, not yet chanted from there: ChantFromWhereBack)
    bool mChantBack = false;
    // (AO, saving them: off the portal's screen and back by a hoist, HangTripFoot: 1 to its foot, 2 up it till the screen changes, 3 let
    // go and back down; the foot, the portal's screen, frames in the stage, and how many trips)
    s32 mHangStage = 0;
    s32 mHangFoot = -1;
    s32 mHangCam = -1;
    s32 mHangFrames = 0;
    s32 mHangTrips = 0;
    bool StartHangTrip(Bot& bot, s32 cam, bool sayWait);
    bool HangTripStep(Bot& bot, const std::string& lastFailed, TaskStep& out);
    // (AE, saving them: frames Abe has stood in a trance at the spot it is chanted for from, a Slig of his still taken over)
    s32 mTranceWaits = 0;
    u32 mOffDrill = 0;
    bool mDownOnly = false;
    // (AO, LeadDownOnly) Frames since "wait" was said to it by the portal, and how many times
    s32 mWaitSince = 0;
    s32 mWaitSaid = 0;
    s32 mLeadTo = -1;
    bool mAllHear = false;
    s32 mGroup = 0;
    s32 mBehindDir = 0;
    s32 mCarHeld = 0;
    std::unique_ptr<GoToTask> mLedgeGo;
    bool mLedgeGone = false;
    std::unique_ptr<GoToTask> mGo;
    std::unique_ptr<RecruitTask> mRecruit;
    // (AE, killing them: once it follows him on his floor, killed there, not led on to the portal: KillsLed)
    std::unique_ptr<KillTask> mKillLed;
    bool mKillBlind = false;
    bool mKillBlindTried = false;
    bool mKillWhyLogged = false;
    std::unique_ptr<UseTask> mUse;
    // (AE save_all: one that stays up on its floor, farted off it from beside it)
    std::unique_ptr<GoToTask> mPushGo;
    s32 mPushes = 0;
    s32 mPushGoes = 0;
    s32 mPushWait = 0;
    s32 mPushLastX = -1;
    s32 mPushLastY = -1;
    s32 mPushSince = 0;
    s32 mPushLine = -1;
    // (AE, saving them, the Barracks: onto the screen of one on a ledge he has no way onto, to tell it from there)
    std::unique_ptr<GoToTask> mUnderGo;
    s32 mUnderGoes = 0;
    s32 mRecruits = 0;
    // (AE, saving them, the Barracks: its GoTo was off bringing a lift for them (GoToTask::LiftStage): the talks so far not
    // counted once that is over)
    bool mLiftBringing = false;
    RescuePhase mPhase = RescuePhase::eLeadItToThePortal;
    s32 mWaits = 0;
    s32 mPortalLogs = 0;
    // (AE save_all, the Brewery's path 20: times the Mudokon led has been changed for one of the group not following)
    s32 mGroupSwaps = 0;
    s32 mLeftSwaps = 0;
    bool mUnderFar = false;
    // AE, saving them: the frames waited for a flying Slig over the way a Mudokon is led to go by
    s32 mFlierWaits = 0;
public:
    // A flying Slig over the stretch a Mudokon is led along (x1 to x2 at about y), its sight a screen either side
    static bool FlierOverLead(const std::vector<FlierAt>& fliers, s32 x1, s32 x2, s32 y);
    // (ae2) The frames to wait before a crossing from x1 to x2 along y is out of sight of every flying Slig on its round (their places a lap ahead,
    // from their tracks: FlierFlight::FoeRound): 0 go now, -1 no gap in the round long enough, -2 not known (one is not on a closed round)
    static s32 RoundGap(Bot& bot, s32 x1, s32 x2, s32 y);
    // Whether to wait this step for a flying Slig before a crossing, counting the frames waited (mFlierWaits); logs once
    bool WaitForFliers(Bot& bot, s32 x1, s32 x2, s32 y, const char* what);
    bool mGapSaid = false;
private:
    bool mDovesWait = false;
    bool mDovesWaitSaid = false;
    // AE, saving them, the Barracks: no cell level with the portal to come back to out of the doves' reach: one on another
    // floor of its screen will do (DovesSpotAny)
    bool mDovesAnyFloor = false;
    s32 mDovesRetries = 0;
    s32 mDovesSettle = 0;
    std::unique_ptr<Task> mShut;
    bool mShutTried = false;
    s32 mRespawns = 0;
    s32 mStandUps = 0; // presses up to stand from a crouch to chant
    bool mBlindThere = false;
    bool mNoStand = false;
    // Pulling the lever of a drill that is between a blind Mudokon and its portal
    std::unique_ptr<UseTask> mDrillStop;
    // (AO, saving them: a meat saw over the follower's way that leaves it no gap, turned the way that does by its lever: GaplessSaw)
    std::unique_ptr<UseTask> mSawFlip;
    s32 mSawFlips = 0;
    // (told to wait first: it would walk after him under the saw on his way to the lever)
    bool mSawFlipWait = false;
    // (PocketStep: 0 not looked at, 1 on the way to his cell, 2 there, 3 timing "follow me", 4 until it stands, 5 done, 6/7 on past the far saw once it is turned, 8/9 hello and a timed "follow me" from there, 11 done; -1 none)
    s32 mPocketStage = 0;
    s32 mPocketAbe = -1;
    s32 mPocketMud = -1;
    s32 mPocketPast = -1;
    s32 mPocketTarget = -1;
    s32 mPocketWaits = 0;
    s32 mPocketLastX = -1;
    std::unique_ptr<GoToTask> mPocketGo;
    // Where the lead of the blind Mudokon is: what is to be done next, the hello and the follow me being said, walking with it, waiting for it to stand (or to have fallen
    // through the trap door), on the trap door to open it, on the lift with it, bringing a lift to its stop, to where it is told to follow from, after a switch on its
    // way was flipped, a group facing their way before they ride a lift
    enum BlindPhase : s32
    {
        eBlindWhereToNext = 0,
        eBlindBeingTold = 1,
        eBlindWalkingWithIt = 2,
        eBlindWaitingUntilItStands = 3,
        eBlindOnTheTrapDoor = 4,
        eBlindWaitingUntilItHasFallen = 5,
        eBlindOnTheLiftWithIt = 6,
        eBlindBringingALift = 7,
        eBlindToWhereItIsToldFrom = 8,
        eBlindASwitchWasFlipped = 9,
        eBlindAGroupFacingTheirWay = 10,
    };
    s32 mBlindPhase = eBlindWhereToNext;
    s32 mBlindStop = -1;
    s32 mBlindDir = 0;
    s32 mBlindTrap = -1;
    s32 mBlindRide = -1;
    s32 mBlindTries = 0;
    s32 mBlindWaits = 0;
    s32 mBlindLastX = 0;
    // (AO: it was following, and is off his screen now: waited for a while to come on)
    bool mWasFollowing = false;
    // (AO, saving them: the Mudokon is brought onto its portal's floor by following his x along its own, him on his way to a cell of the
    // portal's screen its doves don't mind; where it last was)
    bool mLeadByX = false;
    // (AO: the way to chant from over a Scrab's floor, timed as a stint: ScrabWaryTask)
    std::unique_ptr<Task> mWary;
    // (AO: meat for Paramites that team up on the level he chants from, put down on his screen away from his way there before
    // he goes: 0 not wanted or done, 1 to face and take it in hand, 2 to throw, 3 until they are after it. PackMeatStep.)
    s32 mPackPhase = 0;
    s32 mPackFrames = 0;
    bool mPackLeft = false;
    bool mPackFed = false;
    bool mPackNoted = false;
    s32 mPackKind = 0;
    s32 mPackBy = -1;
    s32 mPackRescuedAt = -1;
    TaskStep PackMeatStep(Bot& bot, s32 by);
    // (AO: with no meat in hand, the sack over the pack's floor knocked down for them from its ledge: 0 not begun or done, 1 to the cell under it
    // and the jump up, 2 until they are after the meat. PackSackStep, Domain::KnockSack.)
    s32 mSackPhase = 0;
    s32 mSackFrames = 0;
    s32 mSackWaited = 0;
    TaskStep PackSackStep(Bot& bot, s32 by);
    s32 mByXMudX = -1;
    // (AO, saving them: chanted for with no hello, on its portal's floor in its reach already: how many times)
    s32 mAloneChants = 0;
    s32 mOffWaits = 0;
    s32 mBlindStill = 0;
    bool mBlindAhead = false;
    // (AE, saving them, FeeCo's path 5: the one led before the one ahead of it was taken on, while it may still follow, else 0)
    u32 mBlindBehind = 0;
    // (and whether that one has been gone back to: once, not back and forth between the two)
    bool mBlindBackTo = false;
    // (AE, saving them: a lift on its way brought to its stop first, and the times that was done)
    s32 mLiftFetches = 0;
    // (AE save_all, the Brewery) waits for the other blind ones of the group to come onto the lift it is to ride
    s32 mBlindLiftWaits = 0;
    // (AE save_all, the Brewery's Zulag 7) a group led onto a lift together: hellos said and frames waited for all of
    // them to listen and face the way they go before the follow me, see LeadBlind
    s32 mBlindFaceHellos = 0;
    s32 mBlindFaceWaits = 0;
    bool mBlindFaceHelloing = false;
    // (AE, saving them, the Brewery: the drill its stretch goes under, the follow me timed for it as it rises, and the
    // frames waited for that, see LeadBlind)
    u32 mBlindDrill = 0;
    s32 mBlindDrillWaits = 0;
    // (hellos said to it from the talk cell before a timed follow me, as it stopped listening)
    s32 mBlindDrillHellos = 0;
    // (AE, saving them: where it is talked to from when its floor has no cell for it ahead of it, see LeadBlind)
    s32 mBlindTalk = -1;
    // (AE, saving them: and told with "all o' ya" from there, the others behind the car with it, see LeadBlind)
    bool mBlindTalkAll = false;
    // (AE, saving them: where its hello is said from, when from mBlindTalk another Mudokon would answer it, see LeadBlind;
    // and that hello is being said)
    s32 mBlindHello = -1;
    bool mBlindHelloing = false;
    // (true but where it is to be seen to, see LeadBlind)
    bool mBlindHelloChecked = true;
    // (AE, saving them: a switch that shuts its way flipped with its lever between two stretches, and the times)
    std::unique_ptr<UseTask> mBlindFlip;
    s32 mFlips = 0;
    // (AE, saving them: a drill that nothing stops about to reach a Mudokon on his screen, and a lift near him that goes
    // off it: away by the lift and back, which puts the drills of the screen back up (Drill::VScreenChanged). 0 not
    // riding, 1 off the screen, 2 back. See DrillRide.)
    bool DrillRide(Bot& bot, TaskStep& out);
    s32 mRide = 0;
    s32 mRideFrom = -1;
    s32 mRideTo = -1;
    s32 mRides = 0;
    std::unique_ptr<GoToTask> mRideGo;
    // (and first, that Mudokon not with him: all o' ya and follow me from where he is, then down to the lift's lowest stop
    // on the screen for them to come onto: 3 calling, 4 on the way down)
    std::unique_ptr<RecruitTask> mRideCall;
    s32 mCalls = 0;
    // (and then 6, waiting at that stop for them to come onto the lift; and whether he has just come back by it, the
    // drills put back up)
    s32 mRideWait = 0;
    bool mFresh = false;
    // (the Mudokons with him on the lift left off it at its stop off the screen, once: 8 to there, 9 told to wait, 10 back
    // onto the lift)
    bool mParked = false;
    // (the ride off the screen and back is the one before a call)
    bool mCallNext = false;
    // (where they are left; 11 telling them to follow first)
    s32 mRidePark = -1;

    // What the rules of Next hand on to each other (Rescue/Rescuing.hpp)
    struct Rescuing;
    // One rule of Next: gives a step, or nothing, and then the next rule looks
    struct Rule final
    {
        const char* mName;
        std::optional<TaskStep> (RescueTask::*mAsk)(Rescuing&);
    };
    static const Rule kRules[];

    // rules of Next (written by cut_rescue.py from rescue_table.py)
    // MeatForTheParamites: AO: the meat that the Paramites are fed first, played out before anything else.
    // AO, saving them: the rescue the pack was fed for is done: noted, they are at their meat for a while.
    std::optional<TaskStep> NoteThatThePackHasBeenFed(Rescuing& r);
    // AO: the meat for the Paramites of the level he chants from, once begun, is played out first.
    std::optional<TaskStep> FinishFeedingThePackMeat(Rescuing& r);
    // AO: the same for the meat taken from a sack.
    std::optional<TaskStep> FinishFeedingThePackFromTheSack(Rescuing& r);
    // KnowWhoIsToBeRescued: Finds the Mudokon and its portal; ends the task when there is nothing to do.
    // Looks up the world, the Mudokon, its portal and Abe (fills world, mud, portal, abe).
    std::optional<TaskStep> FindTheMudokonAndItsPortal(Rescuing& r);
    // No such Mudokon or portal: the task fails.
    std::optional<TaskStep> FailWhenTheMudokonOrItsPortalIsGone(Rescuing& r);
    // The Mudokon is gone (saved or dead): the task is done.
    std::optional<TaskStep> FinishWhenTheMudokonIsGone(Rescuing& r);
    // SpecialWaysFirst: Ways of leading it that go before the plain one: by a hoist, a drill, a saw, a chant from where he is.
    // AO: off the portal's screen and back by a hoist up over the screens' edge, played out first.
    std::optional<TaskStep> FinishTheTripOverTheScreensEdgeByAHoist(Rescuing& r);
    // AE, killing them: one whose rescue sets a switch goes through the portal, and the log says so.
    std::optional<TaskStep> SayWhyAKilledMudokonIsLedToThePortal(Rescuing& r);
    // AE, killing them: once it follows him on his floor near him, it is slapped dead there.
    std::optional<TaskStep> SlapTheMudokonDeadWhereItFollowsHim(Rescuing& r);
    // AE: a ride on a drill, when the way to the portal is by one.
    std::optional<TaskStep> RideTheDrillWithTheMudokon(Rescuing& r);
    // On a floor he cannot get to, on the portal's screen: chanted for from the cell given, and it makes for the
    // portal by itself.
    std::optional<TaskStep> ChantForAMudokonOnAFloorHeCannotGetTo(Rescuing& r);
    // Led only out from under a drill: done once it stands clear of it.
    std::optional<TaskStep> LeadTheMudokonOutFromUnderADrill(Rescuing& r);
    // A saw between a blind Mudokon and its portal is being stopped: the Mudokon is told to wait.
    std::optional<TaskStep> WaitWhileASawIsTurned(Rescuing& r);
    // Plays out the task that turns the saw.
    std::optional<TaskStep> TurnTheSawThatNeverRests(Rescuing& r);
    // AO: a saw that never rests over its way: led past the near one onto the cells between the two, told to wait,
    // then the switch is turned.
    std::optional<TaskStep> LeadPastASawThatNeverRestsByTheCellsBetween(Rescuing& r);
    // Plays out the task that stops a drill in the way.
    std::optional<TaskStep> StopTheDrillBeforeLeadingOn(Rescuing& r);
    // A blind Mudokon: the drills between it and its portal are stopped first.
    std::optional<TaskStep> StopTheDrillsBetweenABlindMudokonAndItsPortal(Rescuing& r);
    // LeadingItOn: While it follows him, or is led: standing up, waiting for it, going on past what falls.
    // Crouched on his way where there is no room to stand: the way there knows when he can get up; otherwise he
    // stands up.
    std::optional<TaskStep> StandUpWhenCrouchedWithNoReasonTo(Rescuing& r);
    // A blind Mudokon is led to where it is to wait.
    std::optional<TaskStep> LeadABlindMudokonToItsPlace(Rescuing& r);
    // AO: notes that it follows him.
    std::optional<TaskStep> NoteThatTheMudokonFollowsHim(Rescuing& r);
    // AO: one that was following and is off his screen now comes after him through the gap between the screens:
    // waited for.
    std::optional<TaskStep> WaitForAMudokonThatFollowedHimOffTheScreen(Rescuing& r);
    // AE: not while he is on his way past a thing that falls over and over, or at a fast drill that splits them up.
    std::optional<TaskStep> LeadOnPastAThingThatFallsOrADrillThatSplitsThem(Rescuing& r);
    // Notes whether a lift is bringing them (fills bringing); once it is brought, they are talked round afresh.
    std::optional<TaskStep> NoteWhetherALiftIsBringingThem(Rescuing& r);
    // Notes whether the Mudokon is brought along its own floor by his x (fills byXThere).
    std::optional<TaskStep> NoteWhetherTheyAreBroughtAlongTheirOwnFloorByHisX(Rescuing& r);
    // AO: one already on its portal's floor in the reach it runs to an open portal from is not talked to: the chant,
    // from a cell of the floor.
    std::optional<TaskStep> LeaveAMudokonThatRunsToTheOpenPortalByItself(Rescuing& r);
    // CallingItAndTellingItToStepOff: Talking it round when it does not follow, and the ways that make it step off a floor.
    // Not with him (yet, or any more): talked round: told from a far cell, led under it, or the talk (recruit) itself
    // (second table: 4 parts).
    std::optional<TaskStep> TalkTheMudokonRound(Rescuing& r);
    // The talk is over: its task goes.
    std::optional<TaskStep> LetGoOfTheTalkWhenItIsDone(Rescuing& r);
    // AO: its way down off the end of its floor lands on another screen: it steps off only when told so there, while
    // it is on his screen (second table).
    std::optional<TaskStep> TellItToStepOffTheEndOfItsFloorWhereItLandsOnAnotherScreen(Rescuing& r);
    // AE: it is on a floor above his and won't walk off a drop: farted at from beside it, so that it steps away from
    // him (second table).
    std::optional<TaskStep> FartAtAMudokonThatStaysByItsWheelToMakeItStepOff(Rescuing& r);
    // TheStepOfTheWay: Takes the step of the way to the portal and sees to what makes it fail.
    // The step of the way, or of the wary task that goes before it (fills step).
    std::optional<TaskStep> TakeTheNextStepOfTheWay(Rescuing& r);
    // AO: a lead held up by a saw that never rests as its switch is: turned the way that rests by its lever first.
    std::optional<TaskStep> TurnTheSawThatHoldsUpTheLead(Rescuing& r);
    // AE: off the portal's screen alone and back, a way that went otherwise than planned is tried again.
    std::optional<TaskStep> TryTheWayBackOutOfReachOfTheDovesAgain(Rescuing& r);
    // A step that failed is the answer.
    std::optional<TaskStep> GiveBackAFailedStep(Rescuing& r);
    // ThePhase: What is done in each phase of the rescue (mPhase): the switch, one rule for each case.
    // The size of a cell of the floor the Mudokon stands on (fills cell).
    std::optional<TaskStep> NoteTheSizeOfACell(Rescuing& r);
    // Looks at the phase and does what it says: one rule for each phase (second table).
    std::optional<TaskStep> RunThePhaseOfTheRescue(Rescuing& r);
    // parts of RunThePhaseOfTheRescue (written by cut_inner.py from rescue_inner.py)
    // To the portal: the Mudokon is led to the portal's floor, by the cell it waits at, the doves' reach, the trap
    // doors, a lever of a switch.
    std::optional<TaskStep> LeadItToThePortal(Rescuing& r);
    // Let it catch up.
    std::optional<TaskStep> LetItCatchUp(Rescuing& r);
    // Back from off its screen: start over.
    std::optional<TaskStep> StartOverFromOffTheScreen(Rescuing& r);
    // Led onto the trap doors: until it is down on the portal's floor, then chant.
    std::optional<TaskStep> WaitUntilItIsDownFromTheTrapDoors(Rescuing& r);
    // Off the portal's screen: back onto it.
    std::optional<TaskStep> GoBackOntoTheScreen(Rescuing& r);
    // Back: chant.
    std::optional<TaskStep> ChantAfterComingBack(Rescuing& r);
    // AE: out of reach of the doves with it: it is told to wait, and he goes off the screen alone.
    std::optional<TaskStep> GoOffTheScreenOutOfReachOfTheDoves(Rescuing& r);
    // AE: off its screen: back to a cell out of reach, then chant.
    std::optional<TaskStep> ComeBackToACellOutOfReachOfTheDoves(Rescuing& r);
    // AE, the Brewery: led to the lever of a switch that shuts the way, with them all in by him.
    std::optional<TaskStep> LeadItToTheLeverOfTheSwitchThatShutsTheWay(Rescuing& r);
    // Chant: the Mudokon is at the portal, he chants (a shut trap door, the doves, standing up, the wait).
    std::optional<TaskStep> Chant(Rescuing& r);
    // end of parts of RunThePhaseOfTheRescue
    struct Chanting;
    // parts of Chant (written by cut_inner.py from rescue_inner.py)
    // AO, saving them, a Shrykull portal's group: one led to its floor only is told to wait there, not chanted for:
    // the chant for the last one takes it in too.
    std::optional<TaskStep> WaitByThePortalWhereAGroupIsLeftToTheLastOne(Rescuing& r, Chanting& chanting);
    // Crouched (come back onto the portal's screen with a roll) he can't chant: up first.
    std::optional<TaskStep> StandUpToChant(Rescuing& r, Chanting& chanting);
    // AO, saving them: its brain isn't read as AE's is, so an open portal of its own is taken for it being on its way
    // (Brain_6_Escape).
    std::optional<TaskStep> SeeWhetherItsPortalIsOpen(Rescuing& r, Chanting& chanting);
    // No portal: its birds have been scared off (Abe came too close): off its screen and back, or out of reach of the
    // doves with it.
    std::optional<TaskStep> BringItsBirdsHomeWhenNoPortalOpens(Rescuing& r, Chanting& chanting);
    // Chanting did not send the Mudokon through: gives up.
    std::optional<TaskStep> GiveUpWhenTheChantSendsItNowhere(Rescuing& r, Chanting& chanting);
    // Chants.
    std::optional<TaskStep> ChantForIt(Rescuing& r, Chanting& chanting);
    // end of parts of Chant
    struct Leading;
    // parts of LeadItToThePortal (written by cut_inner.py from rescue_inner.py)
    // The cell on the portal's floor he is to be at: none, and the rescue fails.
    std::optional<TaskStep> FindTheCellByThePortal(Rescuing& r, Leading& leading);
    // From now on it is let to catch up.
    std::optional<TaskStep> NoteThatItIsLedNow(Rescuing& r, Leading& leading);
    // AE: one on the portal's floor, in reach of the portal, with a teleporter's plate between: chanted for from
    // where he is.
    std::optional<TaskStep> ChantFromWhereHeIsOverATeleportersPlate(Rescuing& r, Leading& leading);
    // A blind one is chanted for from anywhere on the portal's screen that isn't close enough to scare its birds.
    std::optional<TaskStep> ChantForABlindOneFromItsScreen(Rescuing& r, Leading& leading);
    // AE, the Brewery: its way to the portal shut by a switch whose lever is on that way before the shut place: led
    // to the lever, and it flipped there with them in.
    std::optional<TaskStep> LeadItToTheLeverOfASwitchThatShutsTheWayToTheirPortal(Rescuing& r, Leading& leading);
    // AE: one on a floor over the portal's with trap doors along it that a zone opens by turns: led over them and
    // chanted for from there.
    std::optional<TaskStep> LeadItOverTheTrapDoorsToAChantFromPastThem(Rescuing& r, Leading& leading);
    // AE: its doves waiting for the chant fly off with him within 75 of them: led to its floor no nearer than that,
    // and chanted for from there.
    std::optional<TaskStep> ChantFromOutOfReachOfItsDoves(Rescuing& r, Leading& leading);
    // Either side of the portal will do: the one that doesn't mean walking through it.
    std::optional<TaskStep> FindTheCellsOnEitherSideOfThePortal(Rescuing& r, Leading& leading);
    // AO: to a side out of reach of its doves (75 from the TLV's left edge, not its middle), or by his x where there
    // is none.
    std::optional<TaskStep> LeadItToASideOutOfReachOfItsDovesInAo(Rescuing& r, Leading& leading);
    // AE: not to a side under a drill's stroke: up to three cells on toward the portal instead, the first where
    // neither he nor the one behind him is under one.
    std::optional<TaskStep> LeadItToACellNotUnderADrill(Rescuing& r, Leading& leading);
    // AE, the Brewery: the five into the Shrykull's portal at one chant, all of them following before any is led off.
    std::optional<TaskStep> LeadTheFiveOfAShrykullGroupAtOnce(Rescuing& r, Leading& leading);
    // A saw over its way to the portal that never rests as its switch is: turned the way that rests first.
    std::optional<TaskStep> TurnASawThatNeverRestsFirst(Rescuing& r, Leading& leading);
    // AE: not while a flying Slig is about over the stretch it is led along: it shoots the Mudokons.
    std::optional<TaskStep> WaitWhileAFlyingSligIsAbout(Rescuing& r, Leading& leading);
    // Leads it to the portal's cell.
    std::optional<TaskStep> LeadItToTheCell(Rescuing& r, Leading& leading);
    // end of parts of LeadItToThePortal
    struct Beside;
    // parts of LeadItToASideOutOfReachOfItsDovesInAo (written by cut_inner.py from rescue_inner.py)
    // The cells on either side that are clear of the doves, along four cells, and that he has a way to.
    std::optional<TaskStep> FindTheCellsClearOfWhatHeCannotStandOn(Rescuing& r, Beside& beside);
    // Says where the cells are, the first few times.
    std::optional<TaskStep> LogWhereTheSidesAreTheFirstFewTimes(Rescuing& r, Beside& beside);
    // Whether neither side is clear.
    std::optional<TaskStep> NoteWhetherNoCellOfItsFloorIsClear(Rescuing& r, Beside& beside);
    // With neither side clear along four cells: the nearest cell of the portal's floor on either side that is, with
    // one behind it for the one that follows.
    std::optional<TaskStep> LookForTheNearestClearCellOnEitherSide(Rescuing& r, Beside& beside);
    // S6b2. With no cell of the portal's floor clear of its doves: he goes to a cell of its screen on another floor,
    // and the Mudokon follows his x onto the floor by itself.
    std::optional<TaskStep> LeadItByHisXOntoItsFloorWhenNoCellIsClear(Rescuing& r, Beside& beside);
    // A clear cell on either side: led to it.
    std::optional<TaskStep> LeadItToTheClearCellOnEitherSide(Rescuing& r, Beside& beside);
    // end of parts of LeadItToASideOutOfReachOfItsDovesInAo
    struct OffTheScreen;
    // parts of GoOffTheScreenOutOfReachOfTheDoves (written by cut_inner.py from rescue_inner.py)
    // The chant played out first: said in the middle of it, the wait was never said.
    std::optional<TaskStep> LetHimSettleBeforeItIsToldToWait(Rescuing& r, OffTheScreen& away);
    // Tells it to wait.
    std::optional<TaskStep> TellItToWaitHere(Rescuing& r, OffTheScreen& away);
    // Heard: it stops following; told again if not.
    std::optional<TaskStep> WaitForItToStopFollowing(Rescuing& r, OffTheScreen& away);
    // Off the screen to where the way back to a cell out of reach of the doves keeps out of reach: where the portal
    // is, and where he is.
    std::optional<TaskStep> NoteWhereThePortalAndItsDovesAre(Rescuing& r, OffTheScreen& away);
    // AE, saving them: the ways onto the portal's screen from off it that land in a drill's reach are kept off from
    // the start, there and back.
    std::optional<TaskStep> KeepOffTheWaysIntoADrillsReach(Rescuing& r, OffTheScreen& away);
    // The cells off the portal's screen that have a way back to a cell out of reach of its doves; in the Barracks,
    // with none level with it, back to another floor of its screen.
    std::optional<TaskStep> FindTheCellsOffTheScreenToComeBackFrom(Rescuing& r, OffTheScreen& away);
    // He goes off the portal's screen alone.
    std::optional<TaskStep> GoOffTheScreenAlone(Rescuing& r, OffTheScreen& away);
    // end of parts of GoOffTheScreenOutOfReachOfTheDoves
    struct Talking;
    // parts of TalkTheMudokonRound (written by cut_inner.py from rescue_inner.py)
    // Not with Abe (yet, or any more): where the Mudokon stands, to talk it round.
    std::optional<TaskStep> FindWhereItStands(Rescuing& r, Talking& talking);
    // AO: one on a floor he has only a far way onto, told from a cell of its screen off its floor (AoFarTellCells).
    std::optional<TaskStep> FindTheCellsToTellItFromInAo(Rescuing& r, Talking& talking);
    // AE, the Barracks, and AO: one on a ledge or floor he has no way onto, off his screen: onto its screen first,
    // where it is told from.
    std::optional<TaskStep> GoOntoItsScreenFirst(Rescuing& r, Talking& talking);
    // Starts the Follow me that brings it along: said from where he is, or from under its ledge.
    std::optional<TaskStep> StartTellingItToFollow(Rescuing& r, Talking& talking);
    // Says it, and what comes of it.
    std::optional<TaskStep> TellItAndSeeWhatItDoes(Rescuing& r, Talking& talking);
    // end of parts of TalkTheMudokonRound
    struct Stepping;
    // parts of TellItToStepOffTheEndOfItsFloorWhereItLandsOnAnotherScreen (written by cut_inner.py from rescue_inner.py)
    // The graph of the floors.
    std::optional<TaskStep> NoteTheGraphItStepsOffOn(Rescuing& r, Stepping& stepping);
    // It has stepped off: he goes down after it, by his own way, and again by another when the first one doesn't
    // bring him there.
    std::optional<TaskStep> GoDownAfterItAgainWhenItHasStoodThere(Rescuing& r, Stepping& stepping);
    // Another Mudokon left on the floor it stepped off, that has no near way back up for him from below.
    std::optional<TaskStep> FindAnotherLeftOnTheFloorItSteppedOff(Rescuing& r, Stepping& stepping);
    // That one is sent off the same end first, and both are had from below on one visit.
    std::optional<TaskStep> SendThatOneOffTheSameEndFirst(Rescuing& r, Stepping& stepping);
    // It went off the end of its floor: he goes down after it; else it is called, from below, to step off.
    std::optional<TaskStep> StepItOffTheEndOrCallItDown(Rescuing& r, Stepping& stepping);
    // end of parts of TellItToStepOffTheEndOfItsFloorWhereItLandsOnAnotherScreen
    struct Calling;
    // parts of StepItOffTheEndOrCallItDown (written by cut_inner.py from rescue_inner.py)
    // The edge of its floor it is to step off over: the one found already, or the one it comes to as it follows him.
    std::optional<TaskStep> FindTheEdgeItIsToStepOffOver(Rescuing& r, Calling& calling);
    // An edge not called over yet: where he calls it from, a cell he gets to near by, on that screen or the next.
    std::optional<TaskStep> CallItFromBelowOverAnEdgeNotCalledOverYet(Rescuing& r, Calling& calling);
    // Called over an edge: waits for it, faces it, and tells it to step off.
    std::optional<TaskStep> TellItToStepOffTheEdge(Rescuing& r, Calling& calling);
    // end of parts of StepItOffTheEndOrCallItDown
    struct Farting;
    // parts of FartAtAMudokonThatStaysByItsWheelToMakeItStepOff (written by cut_inner.py from rescue_inner.py)
    // Walks to where he farts from.
    std::optional<TaskStep> RunTheWalkToWhereHeFarts(Rescuing& r, Farting& farting);
    // Waits while the Mudokon steps off.
    std::optional<TaskStep> WaitWhileItStepsAfterTheFart(Rescuing& r, Farting& farting);
    // Notes where the Mudokon is after it was farted at.
    std::optional<TaskStep> NoteWhereItStoodAfterTheFart(Rescuing& r, Farting& farting);
    // Its cell and the portal's.
    std::optional<TaskStep> FindTheCellsOfItAndItsPortal(Rescuing& r, Farting& farting);
    // Once begun, while it is on that floor: he is up there with it; when it left it, the push is over.
    std::optional<TaskStep> GiveUpWhenItLeftItsFloor(Rescuing& r, Farting& farting);
    // Walks to where it stands by its wheel and farts at it, to make it step off.
    std::optional<TaskStep> FartItOffTheWheel(Rescuing& r, Farting& farting);
    // end of parts of FartAtAMudokonThatStaysByItsWheelToMakeItStepOff
    // end of rules of Next

    // What the pieces of LeadBlind share: the Mudokon led, where it and Abe stand, the way found and what is worked out of it
    struct LeadingBlind final
    {
        Bot& mBot;
        const Entity& mMud;
        const Entity& mPortal;
        const std::string& mLastFailed;
        TaskStep& mStep;
        // the width of a cell of the floor it stands on
        s32 mCell{};
        // the place the Mudokon stands at
        s32 mMudNode{};
        // where the Mudokon stands
        s32 mMudX{};
        // the way to the portal, edge by edge
        std::vector<s32> mWay{};
        // the mine car it is behind, or none
        const Entity* mCar{};
        // where the mine car stands
        s32 mCarX{};
        // whether it is AE and the Mudokons are to be saved
        bool mAeSaves{};
        // whether the way as it will be could be led
        bool mLed{};
        // how far along the way it is open
        std::size_t mK{};
        // the switch that shuts the way, or none
        s32 mShutBy{};
        // the value of that switch that opens it
        s32 mShutValue{};
        // whether a lift on the way is at another stop
        bool mLiftAway{};
        // the drill that runs for good next on the way
        const Entity* mLiveDrill{};
        // the place it is to stop at, under the drill
        s32 mStopNode{};
        // how far along the way the stretch under the drill goes
        std::size_t mJ{};
        // the way it goes, left or right
        s32 mDir{};
        // the way Abe walks to where he tells it from
        std::vector<s32> mPath{};
        // the screen it stands on
        s32 mOwnCam{};
        // whether a cell ahead of it on its screen was found
        bool mSpot{};
        // the screen a cell ahead of it is on
        s32 mCam{};
        // how high the Mudokon stands
        s32 mMudY{};
        // the drill that sweeps on its way
        const SweepAt* mSweep{};
        // whether it listens now
        bool mListening{};
    };

    // pieces of LeadBlind (written by cut_task.py from blind_table.py)
    // The lever or ring used to open the trap door under it: its steps are given until it is done; then it waits for
    // the Mudokon to fall through.
    std::optional<bool> FinishOpeningTheTrapDoorUnderIt(LeadingBlind& leadingBlind);
    // The hello and the follow me being said to it (every blind one of its screen is led with it): its steps are
    // given until they are said; then on to walking with it, or to a group to wait for, or to where it is told from.
    std::optional<bool> FinishTheHelloAndTheFollowMe(LeadingBlind& leadingBlind);
    // Led only out from under a drill: it stands clear of it now, and the lead is done; or it is not on any floor the
    // way can start from, and the lead fails.
    std::optional<bool> StopWhenItIsOutFromUnderTheDrillOrIsNotOnAFloor(LeadingBlind& leadingBlind);
    // Which side of the car it stands on, and so the way back along its floor.
    std::optional<bool> WorkOutWhichWayItIsLedBackPastTheCar(LeadingBlind& leadingBlind);
    // Up to a ledge over its floor on its screen first, where there is one: led from there he is never in the Sligs'
    // sight; and down from a hang.
    std::optional<bool> GoUpToALedgeOverItsFloorFirst(LeadingBlind& leadingBlind);
    // AE, saving them: with a motion detector's beam between it and the car, told from the cell of its screen
    // furthest from it on the car's side that is out of the beam.
    std::optional<bool> TellItFromOutOfTheMotionDetectorsBeam(LeadingBlind& leadingBlind);
    // Begun only with quiet enough for all of it: hello, its answer, follow me, and its walk back past the car; off
    // the Slig's floor till then.
    std::optional<bool> WaitForQuietBeforeSpeakingNearTheSligs(LeadingBlind& leadingBlind);
    // The stop is two cells behind the car (AE, saving them: three, as it stops some 12 short); the hello and the
    // follow me, from the ledge over it if Abe is up there.
    std::optional<bool> StartLeadingItBackToTwoCellsPastTheCar(LeadingBlind& leadingBlind);
    // Behind a mine car: back along its floor to two cells past the car (AE, saving them: three, and from where it
    // hears him out of a motion detector's beam, or from a ledge).
    std::optional<bool> LeadItBackPastTheMineCar(LeadingBlind& leadingBlind);
    // Along the way, the first stretch that a lever shuts, that a lift left at another stop cuts, or where a drill
    // that runs rises or falls.
    std::optional<bool> FindWhatShutsTheWayOrRisesInIt(LeadingBlind& leadingBlind);
    // Whether a drill that runs for good is over the cell (the drill at it, or the one above).
    bool IsUnderADrillThatRunsForGood(LeadingBlind& leadingBlind, s32 n);
    // The stretch of the way under the drill, to the second cell clear past it: where it stops.
    std::optional<bool> FindTheStretchUnderTheDrill(LeadingBlind& leadingBlind);
    // Where Abe tells it from, further on, that is on its screen, off the drill and not under any: its way there.
    std::optional<bool> FindWhereItIsToldFromForTheDrill(LeadingBlind& leadingBlind);
    // The Brewery: a drill that runs for good next on its way: a stretch of its own under it to the second cell clear
    // past it, told from further on, the follow me timed for it as it rises.
    std::optional<bool> LeadItUnderADrillThatRunsForGood(LeadingBlind& leadingBlind);
    // The open stretch is led; else a lift is fetched to its stop, or the lever of what shuts the way is pulled.
    std::optional<bool> LeadItAlongTheOpenStretchOrOpenWhatShutsIt(LeadingBlind& leadingBlind);
    // AE, saving them: a lift on the way that is at another stop is brought there first; else the way as it will be,
    // led as far as it is open now; at what shuts it, that is opened with its lever first.
    std::optional<bool> LeadItAsFarAsTheWayIsOpenNow(LeadingBlind& leadingBlind);
    // No way for it to the portal's floor.
    std::optional<bool> FailWhenNoWayIsLeft(LeadingBlind& leadingBlind);
    // The way to the portal as it is now is not open: AE, saving them, the way as it will be, led as far as it is
    // open (a lift fetched, a lever pulled, a drill passed); else the lead fails.
    std::optional<bool> WorkOutTheWayToThePortal(LeadingBlind& leadingBlind);
    // AE save_all, the Brewery: led to the cell it is gathered at only (there, a cell either way on its floor, or the
    // way cut where it gets there); with no stretch left it is led to the end; after too many, the lead fails.
    std::optional<bool> WorkOutHowManyStretchesAreLeftToLead(LeadingBlind& leadingBlind);
    // The first straight stretch of the way: where it is to stop, the way it goes, and the trap door it falls through
    // or the lift it rides at the end of it.
    std::optional<bool> FindTheFirstStraightStretchOfTheWay(LeadingBlind& leadingBlind);
    // It stands where it is to fall through: on to opening the trap door.
    std::optional<bool> DropItAtOnceWhenItStandsOnTheTrapDoor(LeadingBlind& leadingBlind);
    // It stands at the lift it rides (or on another cell of it): any other blind one by the lift comes along too; Abe
    // goes to the lift and takes it up.
    std::optional<bool> TakeItAlongOnTheLift(LeadingBlind& leadingBlind);
    // A cell of its floor a cell and a half to two and a half ahead of it on its screen, or further along its way
    // (within a cell of the edge of its screen it hears him from the next one too).
    std::optional<bool> FindACellAheadOfItOnItsScreen(LeadingBlind& leadingBlind);
    // With none of its way to be got to: from any floor of its screen on that side of it (secret 6, the three on the
    // ledge told from the floor under it).
    std::optional<bool> FindAnyCellOnItsScreenOnThatSide(LeadingBlind& leadingBlind);
    // AE, saving them: no cell of its floor a cell or two ahead of it for him to talk from: from further on along its
    // way, on its screen, where it hears him; or from any floor of its screen on that side of it.
    std::optional<bool> WorkOutWhereItIsToldFromWhenNoCellAheadOfItIsFree(LeadingBlind& leadingBlind);
    // AE, saving them: by the edge of its screen the way it is to go, it is first led back off it, three cells the
    // other way: it does not hear him from the next screen.
    std::optional<bool> LeadItBackFromTheEdgeOfItsScreenFirst(LeadingBlind& leadingBlind);
    // The hello is not said yet: what was said is cleared and the lead is logged; where it is told from is gone to
    // first.
    std::optional<bool> SetOffToWhereItIsToldFromFirst(LeadingBlind& leadingBlind);
    // AE, saving them, the Brewery's Zulag 7: a group at the lift: all listening and facing their way first.
    std::optional<bool> WaitForTheGroupBeforeTheFollowMe(LeadingBlind& leadingBlind);
    // Where to next: out from under a drill, back past a mine car, or along the way to the portal as far as it goes
    // straight (or is open); and where it is told from.
    bool WorkOutWhereToLeadItNext(LeadingBlind& leadingBlind);
    // AE, saving them, the Brewery's Zulag 7: a group to ride a lift together: all listening and facing their way
    // before the follow me.
    bool WaitForAGroupToListenAndFaceTheirWay(LeadingBlind& leadingBlind);
    // A switch on its way was flipped: its steps are given, then a moment for what it sets through a timer.
    bool WaitForTheSwitchOnItsWayToTakeEffect(LeadingBlind& leadingBlind);
    // The walk there: its steps are given until it is done.
    std::optional<bool> GoOnWithTheWalkToTheSpot(LeadingBlind& leadingBlind);
    // A lift brought to its stop: back to working out where to lead it next.
    std::optional<bool> EndTheLiftBringingWhenItIsAtItsStop(LeadingBlind& leadingBlind);
    // AE, saving them: from where it is told, it hears the hello only in the line of Abe's voice (a cell on its
    // screen); with none, a better place is looked for.
    std::optional<bool> CheckThatItHearsTheHelloFromThere(LeadingBlind& leadingBlind);
    // The walk to where the hello is said from: its steps are given until it is done.
    std::optional<bool> GoOnWithTheWalkToTheCellItIsHelloedFrom(LeadingBlind& leadingBlind);
    // The hello, again, until it listens (at most six times).
    std::optional<bool> SayHelloUntilItListens(LeadingBlind& leadingBlind);
    // The follow me said at the moment its walk past the drill is clear of every rise and fall of it; with the drill
    // staying up over its way, a wait.
    std::optional<bool> SayFollowMeAsTheDrillRises(LeadingBlind& leadingBlind);
    // The Brewery: a drill that runs on its way: hello until it listens, then the follow me timed so that it passes
    // the drill as it rises.
    std::optional<bool> WaitForTheDrillBeforeTheFollowMe(LeadingBlind& leadingBlind);
    // AE, saving them, the Brewery's Zulag 7: a group at the lift: all listening and facing their way first.
    std::optional<bool> WaitForTheGroupToListenAndFaceTheirWay(LeadingBlind& leadingBlind);
    // Bringing a lift on its way to its stop, or going to where it is told to follow from: the way there; the hello
    // checked to be heard, a drill waited for, a group waited for; then the follow me.
    bool GoToWhereItIsToldFrom(LeadingBlind& leadingBlind);
    // The Mudokon is gone from the world.
    std::optional<bool> FailWhenItIsLost(LeadingBlind& leadingBlind);
    // It stops when it walks off the screen with its back to Abe: so on ahead of it, up to three cells past where it
    // is to stop, if it has far to go.
    std::optional<bool> GoOnAheadOfItWhenItHasFarToGo(LeadingBlind& leadingBlind);
    // The walk ahead of it: its steps are given until it is done.
    std::optional<bool> GoOnWithTheWalkAheadOfIt(LeadingBlind& leadingBlind);
    // AE, saving them, FeeCo's path 5: another blind one in front of it on the floor where it is to stop is the one
    // led from here on.
    std::optional<bool> LeadTheOneInFrontOfItAtTheFeeCoDepot(LeadingBlind& leadingBlind);
    // Waits while it follows and is still more than a cell and a half short of where it stops (half a cell, on a trap
    // door).
    std::optional<bool> KeepWalkingUntilItIsACellOrTwoFromTheStop(LeadingBlind& leadingBlind);
    // Wait, said to it as it follows.
    std::optional<bool> SayWaitToIt(LeadingBlind& leadingBlind);
    // Walking with it: Abe goes ahead of it, and says wait a cell or two before where it is to stop.
    bool WalkAheadOfItAndSayWaitBeforeItsStop(LeadingBlind& leadingBlind);
    // Until it stands (or has fallen through the trap door and stands): then on to the trap door, or to the next
    // stretch.
    bool WaitUntilItStandsStill(LeadingBlind& leadingBlind);
    // On the lift with it: the way to the lift's stop is gone, then on to the next stretch.
    bool RideTheLiftWithIt(LeadingBlind& leadingBlind);
    // On the trap door: the lever or ring that opens it is used (AE, saving them, also one a timer passes the switch
    // on to); with none, the lead fails.
    bool OpenTheTrapDoorUnderIt(LeadingBlind& leadingBlind);
    // end of the pieces of LeadBlind

};

} // namespace BotAe
