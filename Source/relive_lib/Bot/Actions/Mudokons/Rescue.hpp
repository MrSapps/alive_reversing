#pragma once
#include "../TaskBase.hpp"
#include "Kill.hpp"
#include "Recruit.hpp"
#include "../Use/Use.hpp"
#include "../../Moves/GoTo.hpp"

namespace Bot {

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
    s32 mPhase = 0;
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
    s32 mBlindPhase = 0;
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
};

} // namespace Bot
