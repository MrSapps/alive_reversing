#pragma once
#include "../TaskBase.hpp"
#include "FlierClock.hpp"
#include "../../Moves/GoTo.hpp"

namespace Bot {

// What the Glukkon he is in has told the Sligs of its floor, for the orders that take several: a lift worked for
// it, a Slog shot for it
struct GlukkonOrders final
{
    // Frames nothing more is said for
    s32 mQuiet = 0;
    // "Hey" has been said to the Slig that is to do it
    bool mHey = false;
    s32 mSaid = 0;
    bool mLogged = false;
    // A Slig has been told to come along ("Come here" once it listens: it follows from then on)
    bool mFollow = false;
    s32 mWaited = 0;
    // The frame the Slig's shots last began, whether the order for after them has been given, and the frame of
    // the last order to shoot
    // Frames the Slig has stood still more than two cells behind
    s32 mBehind = 0;
    s32 mFireFrame = -1000;
    bool mFireOrdered = false;
    s32 mOrderFrame = -1000;
    // (AE, saving them, the Brewery's path 15, Secret 27: where the Slig it has along is, -1 for none known. Only that one is
    // called again and told to shoot: "Hey" is heard by the Slig nearest it alone (Slig::HeardGlukkonToListenTo), and
    // called again when the nearest was another, the Slig of 1205..1420 came along instead of Slig#3008, which it then
    // shot, and was left walking its beat in his way back for the ring, s27 builds 20 to 22)
    s32 mFollowX = -1;
    // (and frames waited for the Slig to be shot to have its back to the one that shoots)
    s32 mFaceWaits = 0;
};

// The stages of the flight to a throw (mState)
enum class FlierStage
{
    eFindTheWay,       // the way to where it waits is found anew
    eFlyThere,         // flying the way, a corner at a time
    eFaceTheSlig,      // arrived where it waits: facing the Slig until it is time
    eRiseAndThrow,     // up (or down) to where it throws from, and thrown
    eBackToTheWait,    // thrown: back to where it waited
};

// Sligs he can't take over, got rid of with a flying Slig: from a cell where he isn't seen he takes over the one
// its spawner makes, flies it (FlierFlight) to a place off each Slig's level and throws a grenade at it, then
// bursts it. A flying Slig that is shot is not the end: the spawner makes another as he stands there.
class FlierBombTask final : public Task
{
public:
    // lever: not for the Sligs, but to pull that lever with it
    // lock: nor for a lever, but to say that Slig lock's code back to it
    // orb: none of those, but to be burst by that security orb, which goes with it
    FlierBombTask(u32 spawner, s32 spot, u32 lever = 0, u32 lock = 0, u32 orb = 0)
        : mSpawner(spawner)
        , mSpot(spot)
        , mLever(lever)
        , mLock(lock)
        , mOrb(orb)
    {
    }
    ~FlierBombTask() override;
    // How long a spawner that went off with its flying Slig is waited for before its lever is asked of the plan again
    // (-1: not given up on). With a flying Slig about it is the other's to be waited for, when saving Mudokons.
    // The foe-fire rules (a grenade place and an ambush place out of the other flying Slig's fire) are for an errand to pull a
    // lever; one to burst a SecurityOrb or for Sligs keeps the plain pick.
    // (AE, saving them: the block for a flying Slig on its round is not for an errand to burst an orb: it took the loose flier for its own errand and left the
    // flown one standing where it found no place to hold, the Barracks' path 14)
    static bool RoundBlockApplies(bool orb)
    {
        return !orb;
    }
    static bool FireRulesApply(bool lever, bool orb)
    {
        return lever && !orb;
    }
    // (and for an errand with a spawner's flying Slig, a lever's or not: a foe on its way is a permanent danger, got out of its fire
    // or at the cost of the flier, the lever bringing the next)
    static bool FireRulesApplyTo(bool lever, bool fromSpawner, bool orb)
    {
        return (lever || fromSpawner) && !orb;
    }
    static s32 SpawnerOffWait(bool saves, bool fliersAbout, bool othersOnly)
    {
        if (!fliersAbout)
        {
            return saves ? 400 : 90;
        }
        return othersOnly ? 400 : -1;
    }
    // A foe that has not moved more than 12 either way for 90 frames hangs there: it is not waited for to turn or to come
    static bool FoeHangs(s32 hungFrames)
    {
        return hungFrames >= 90;
    }
    // What is left of the time a Slig of the background keeps its back to the flier (facing one way), the least of two things: the
    // least time a run that way has been seen to last (`least`) less how long this one has (`elapsed`), only when it was seen from its
    // start (`whole`); and the time it takes to walk to where its last run that way ended, its beat's end (`hasEnd`, `endX`), at 4
    // pixels a frame, which is faster than it walks. With neither, -1. Zulag 11's Slig at 1602,1420: "back 317" from least 375, and it
    // turned at its beat's end at 1584 some 24 frames on, shooting the flier on its hop (f1060610): the walk to 1584 is 4 frames.
    static s32 BackLeft(bool whole, s32 least, s32 elapsed, bool hasEnd, s32 slX, s32 endX)
    {
        const s32 byTime = whole && least >= 0 ? least - elapsed : -1;
        // (a Slig of the background walks 232 px in 202 frames, measured: 5 frames for 6 px)
        const s32 byWalk = hasEnd ? std::abs(slX - endX) * 5 / 6 : -1;
        if (byTime < 0 || byWalk < 0)
        {
            return byTime < 0 ? byWalk : byTime;
        }
        return std::min(byTime, byWalk);
    }
    // A hop that lost a flying Slig before is begun only with more of the Sligs' time away to spare: 30 frames a loss
    static s32 HopMargin(s32 need, s32 lost)
    {
        return need + 30 * lost;
    }
    // Saving them, with hops cut as lost and so no way from crate to crate: it stays in cover and waits rather than leaving at
    // once to fly on in the open, where the Sligs of the background shot it 22..46 frames after: until the Sligs give it the margin
    // of a hop that lost one (marginOk), or 3000 frames (it was a fixed 228, the frames the full run f_m16 waited, whatever the
    // Sligs' phase)
    static bool LeavesCoverWithNoPlan(bool saves, bool hopsCut, s32 waited, bool marginOk = false)
    {
        return !saves || !hopsCut || marginOk || waited >= 3000;
    }
    // One frame in cover with no plan: whether it waits, counting the wait on in held (never back to 0 here), so that the wait is
    // waited once and not begun again each time it ends
    static bool NoPlanWaitStep(bool saves, bool hopsCut, s32& held, bool marginOk = false)
    {
        if (LeavesCoverWithNoPlan(saves, hopsCut, held, marginOk))
        {
            return false;
        }
        held++;
        return true;
    }
    // AE save_all, the Brewery's path 3: not for any of those, but for the Slogs of floor y within 200 of x, thrown at as
    // mines are (Domain::SlogTargets; Domain::Builder::Fliers' Slog throws)
    void SetSlogBurst(s32 x, s32 y)
    {
        mBurstX = x;
        mBurstY = y;
    }
    std::string Name() const override
    {
        if (mBurstX != 0)
        {
            return "Throw at the Slogs at " + std::to_string(mBurstX) + "," + std::to_string(mBurstY) + " with the flying Slig of #" + std::to_string(mSpawner);
        }
        return mOrb ? "Burst the flying Slig of #" + std::to_string(mSpawner) + " by SecurityOrb#" + std::to_string(mOrb) : mLock ? "Open SligLock#" + std::to_string(mLock) + " with the flying Slig of #" + std::to_string(mSpawner) : mLever ? "Pull #" + std::to_string(mLever) + " with the flying Slig of #" + std::to_string(mSpawner) : "Bomb the Sligs with the flying Slig of #" + std::to_string(mSpawner);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    // (SetSlogBurst: where)
    s32 mBurstX = 0;
    s32 mBurstY = 0;
    // (frames waited for a pen's Mudokon to drop once its lever is pulled)
    s32 mPenWait = 0;
    // (the shot the flier last got no nearer to, and how many times running: see FlierBombTask::Next)
    s32 mStallShot = -1;
    s32 mStallsAt = 0;
    s32 mAimWaits = 0;
    // (given up on: the flying Slig burst first, so that Abe is himself again, as long as that takes)
    s32 mGiveUpChants = 0;
    // The Sligs of the background seen from the flying Slig: since when each has faced it or had its back to it,
    // and the least time it has had its back to it, start to end
    struct ZWatch final
    {
        s32 mSince = -1;
        s32 mFace = 0;
        bool mWhole = false;
        s32 mLeast[2] = {-1, -1};
        // where it was as its last run each way ended: its beat's end that way
        bool mHasEnd[2] = {false, false};
        s32 mEndX[2] = {0, 0};
    };
    std::map<u32, ZWatch> mZWatch;
    s32 mZRetries = 0;
    bool mRetarget = false;
    FlownAt mBoxSeen;
    s32 mZClock = 0;
    // The crossing (FlierFlight::ZCross): the stop a leg in the open is flown to (from, to), 0 frames when none; the look over the edge of the
    // next screen (where it began, the frames it has lasted); what was said
    bool mCrossLeg = false;
    std::vector<std::pair<s32, s32>> mCrossCorners;
    s32 mCrossX = 0;
    s32 mCrossY = 0;
    s32 mCrossFromX = 0;
    s32 mCrossFromY = 0;
    s32 mCrossFrames = 0;
    // where the leg was 120 frames ago, and the cells it was found pressed against (shut for the next way)
    s32 mCrossMarkX = 0;
    s32 mCrossMarkY = 0;
    std::vector<NavLine> mCrossBlocks;
    bool mCrossLooking = false;
    s32 mCrossLookX = 0;
    s32 mCrossLookY = 0;
    s32 mCrossBackX = 0;
    s32 mCrossBackY = 0;
    s32 mCrossLookFrames = 0;
    s32 mCrossLookCam = 0;
    std::vector<s32> mCrossLooked;
    s32 mCrossSaid = 0;
    std::vector<std::pair<s32, s32>> mCrossRoute;
    s32 mCrossRouteX = -100000;
    s32 mCrossRouteY = -100000;
    s32 mCrossRouteGoal = 0;
    // The other flying Slig's round, for the leg to a lever: its poses from the frame mFoeAt
    std::vector<FlierFlight::FoePose> mFoePoses;
    s32 mFoeAt = -100000;
    s32 mFoeLap = 0;
    s32 mAimShift = 0;
    // A Slig on a level the way goes through was seen to face this way (its back since is all ahead), and the
    // frames waited for one that only showed its back
    bool mSawFace = false;
    s32 mBackWait = 0;
    u32 mSpawner;
    s32 mSpot;
    u32 mLever;
    u32 mLock;
    u32 mOrb;
    // (the orb taken on once the lever, lock or Sligs were done, not planned as a step of its own)
    bool mOrbAfter = false;
    // For a lock: what was last said of another flying Slig on its screen (0 nothing, 1 behind it, 2 keeping
    // back, 3 thrown), and the grenades thrown at such
    s32 mFoeSaid = 0;
    // (AE, saving them: the chant protector orb it is flown to before it is burst, and the frames of that)
    // Another flying Slig on the next screen on the way, waited for from this one with a grenade: 0 none / 1 at the
    // place or on the way to it / 2 thrown at least once; the place; the frames of it; which track (the first
    // corner of its box) and the tracks done with
    s32 mAmbush = 0;
    s32 mAmbushX = 0;
    s32 mAmbushY = 0;
    s32 mAmbushFrames = 0;
    // (AE, saving them, the Barracks' path 14, Secret 20: the moving bombs its lever lets go, bombed where they wait first: frames
    // at it, grenades thrown, frames since the last, and the one the last was thrown at)
    s32 mInterceptFrames = 0;
    s32 mPhase75 = 0;
    s32 mParkKill = 0;
    s32 mParkTarget = 0;
    s32 mParkKillFrames = 0;
    s32 mParkFacing = 0;
    // (and where grenades were thrown from that missed the bomb parked now, and how many were: thrown again from a place that clears)
    std::vector<std::array<s32, 2>> mParkMissed;
    s32 mParkTries = 0;
    s32 mParkThrowX = 0;
    s32 mParkThrowY = 0;
    s32 mPhase75Frames = 0;
    s32 mBomb75X = 0;
    s32 mBomb75Y = 0;
    s32 mBomb75NextX = 0;
    s32 mBomb75NextY = 0;
    s32 mInterceptLeg = 0;
    bool mInterceptThrown = false;
    s32 mInterceptThrownAt = 0;
    std::vector<RockAt> mInterceptPrev;
    s32 mPreBombFrames = 0;
    s32 mPreBombThrows = 0;
    s32 mPreBombSince = 100;
    bool mPreBombLogged = false;
    s32 mPreBombKey = 0;
    s32 mPreBombStill = 0;
    s32 mPreBombLastX = 0;
    s32 mPreBombLastY = 0;
    s32 mPreBombStuck = 0;
    std::vector<s32> mPreBombSkip;
    FlierWatch mPreyWatch;
    // (where it left its way for that, to go back to: 3 is on the way back)
    s32 mAmbushFromX = 0;
    s32 mAmbushFromY = 0;
    // Held (pushing at something) at one place: how often there, and the way out along its own track
    s32 mHeldTimes = 0;
    s32 mHeldX = 0;
    s32 mHeldY = 0;
    s32 mEscape = 0;
    s32 mEscapeX = 0;
    s32 mEscapeY = 0;
    s32 mEscapes = 0;
    // (and how long it has been no nearer where it is going, and how far that was)
    s32 mProgressFrames = 0;
    s32 mProgressLeft = 0;
    // (the box of its track: what is found of a track differs with where the flying Slig is on it, so two are
    // the same track where their boxes meet)
    std::array<s32, 4> mAmbushKey{};
    std::vector<std::array<s32, 4>> mAmbushed;
    // (AE, saving them, the Barracks: held off the screen of the orb it is to burst by while another flying Slig is about there,
    // and the dash to it once that one is past it going away)
    bool mOrbDash = false;
    s32 mOrbDashFrames = 0;
    s32 mOrbHold = 0;
    s32 mOrbHoldX = 0;
    s32 mOrbHoldY = 0;
    // (AE, saving them, the Brewery's path 9: the same for the lever it is to pull, with the other flying Slig on its round
    // there)
    bool mLeverDash = false;
    // (saving them: the dash begun because a foe hangs and there is no place to throw at it from that it can not hit; and where the
    // flying Slig last was, for where it is lost)
    bool mDashHang = false;
    s32 mDashHangFrames = 0;
    s32 mLastFlownX = 0;
    s32 mLastFlownY = 0;
    bool mLastFlownSet = false;
    s32 mLeverDashFrames = 0;
    s32 mLeverHold = 0;
    // a flying Slig that sits on the lever's screen, met point-blank (FlierFlight::MeetPlace): where it sat, how long, how long held there
    s32 mMeetSitX = -100000;
    s32 mMeetSitY = 0;
    s32 mMeetSitFrames = 0;
    s32 mMeetFrames = 0;
    s32 mLeverHoldX = 0;
    s32 mLeverHoldY = 0;
    // (and at the orb, the chant held until the other flying Slig will be in the blast: AE, the Barracks)
    s32 mBurstWait = 0;
    // (AE, saving them: the orb got with the flying Slig's own grenade, which blows up on what it touches: where it is thrown
    // from, whether that is worked out, the throws, the frame of the last, the frames it has faced the orb, and that it
    // was given up. A chant makes no blast, so the orb is not burst by it. Said once when it is still there after the burst)
    bool mOrbThrowSet = false;
    bool mOrbThrowFound = false;
    s32 mOrbThrowX = 0;
    s32 mOrbThrowY = 0;
    bool mOrbThrowLeft = false;
    s32 mOrbThrows = 0;
    s32 mOrbThrownAt = -1000;
    s32 mOrbFacing = 0;
    bool mOrbGrenadeGaveUp = false;
    bool mOrbGrenaded = false;
    bool mOrbStillSaid = false;
    s32 mFoeThrown = 0;
    // The flying Slig taken over is a spawner's (a lever brings another): foes on its way are dealt with by the fire rules and may be spent on
    bool mFromSpawner = false;
    // The foe a grenade was thrown at (where it was, and when): seen gone within 90 frames it is counted killed, Bot::NoteFoeKilled
    u32 mFoeWatchEntity = 0;
    s32 mFoeWatchX = 0;
    s32 mFoeWatchY = 0;
    s32 mFoeWatchAt = -1000;
    // A foe on its round: the place held at and the way thrown from it (found once, for the foe's track), when the errand first dealt
    // with it, and what has been said; no look for it before mRoundNoneUntil
    // What could kill the flying Slig in its last frames (logged when it is gone)
    s32 mSeenShootAt = -1000;
    s32 mSeenShootSince = -1000;
    s32 mSeenFoeSince = -1000;
    s32 mSeenShootX = 0;
    s32 mSeenShootY = 0;
    bool mSeenShootZ = false;
    s32 mSeenFoeAt = -1000;
    s32 mSeenFoeX = 0;
    s32 mSeenFoeY = 0;
    s32 mSeenFoeBrain = 0;
    s32 mSeenFlownAt = -1000;
    s32 mSeenFlownX = 0;
    s32 mSeenFlownY = 0;
    bool mRoundHold = false;
    bool mRoundNoHold = false;
    bool mRoundLogged = false;
    s32 mRoundGoUntil = -1;
    u32 mRoundFoe = 0;
    bool mRoundFlyValid = false;
    s32 mRoundFlyX = 0;
    s32 mRoundFlyY = 0;
    s32 mRoundFlyDestX = 0;
    s32 mRoundFlyDestY = 0;
    s32 mRoundX = 0;
    s32 mRoundY = 0;
    bool mRoundLeft = true;
    s32 mRoundSince = -1;
    s32 mRoundNoneUntil = 0;
    s32 mRoundSaid = 0;
    // (AE, saving them: another flying Slig that hangs still is thrown at: the frames it has stayed within 12 of where it was
    // first seen, that place, the place found to throw from, and the grenades thrown at it so)
    s32 mFoeHung = 0;
    s32 mFoeHungX = 0;
    s32 mFoeHungY = 0;
    s32 mFoeSitThrows = 0;
    bool mFoeHangSet = false;
    bool mFoeHangFound = false;
    s32 mFoeHangPlaceX = 0;
    s32 mFoeHangPlaceY = 0;
    // (the place found is one to be got from over the foe's stand-off, which it comes to by itself: that stand-off)
    bool mFoeHangOver = false;
    s32 mFoeOverSX = 0;
    s32 mFoeOverSY = 0;
    // (steered out of where the other can hit him: said once)
    s32 mFoeClearSaid = 0;
    // (6b: backed off to a place out of the other's sight, held there while it is still about the stretch ahead, and the
    // frames after it is let go that the way on is crossed with no more heed of its reach)
    bool mFoeBackOff = false;
    s32 mFoeBackX = 0;
    s32 mFoeBackY = 0;
    s32 mFoeBackFrames = 0;
    s32 mFoeCrossUntil = 0;
    // The frame it last threw at another flying Slig, and where it was: held there while the grenade comes down
    s32 mFoeThrowAt = -1000;
    s32 mFoeThrowX = 0;
    s32 mFoeThrowY = 0;
    // Where it last was with no other on its screen (to go back to out of the other's sight), and the other as
    // last seen from in front: its place, the way it faced, and whether it is to be come at from behind
    s32 mSafeX = 0;
    s32 mSafeY = 0;
    bool mHasSafe = false;
    s32 mFoeX = 0;
    bool mFoeLeft = false;
    bool mFoeRound = false;
    s32 mFoeRoundFrames = 0;
    // What it has said to the lock so far (SligLockTask::Say)
    bool mHi = false;
    s32 mSaid = 0;
    s32 mLockState = -1;
    // What the lever's switch was when this began
    bool mLeverKnown = false;
    bool mOnToSecond = false;
    // (Zulag 2: #7002's or #7003's taken over for Lever#10000 bombs the mines first, the lever after: mLeverAfter)
    bool mBombFirst = false;
    bool mBombFirstDone = false;
    u32 mLeverAfter = 0;
    bool mSecondFirst = false;
    bool mOnToSligs = false;
    s32 mLeverWas = 0;
    std::unique_ptr<GoToTask> mGo;
    // 0 Abe to the cell, 1 chanting, 2 flying, 3 bursting it, 4 Abe again
    s32 mPhase = 0;
    s32 mFrames = 0;
    s32 mWaits = 0;
    s32 mAfter = 0;
    s32 mLost = 0;
    // When the last one was lost
    u32 mLostAt = 0;
    // The Sligs to get (Domain::FlierTargets), the frames until they are looked for again, and how many things
    // were known dead when they last were
    std::vector<Domain::FlierTarget> mTargets;
    // (Sligs a grenade missed where they stood still, and where: thrown at there from then on)
    std::map<u32, s32> mStoodAt;
    s32 mTargetsIn = 0;
    std::size_t mKilled = 0;
    // The frames the flying Slig has been off his screen while he chants
    s32 mAway = 0;
    // The Slig it is after, which of the places to throw from, how often all of them have been gone through,
    // and the Sligs given up on
    u32 mTarget = 0;
    std::size_t mShot = 0;
    s32 mRounds = 0;
    std::vector<u32> mGivenUp;
    // 0 the way to where it waits to be found, 1 on the way, 2 waiting there for the moment, 3 to where it
    // throws from, 4 thrown: waiting for it to go off
    FlierStage mState = FlierStage::eFindTheWay;
    s32 mStuck = 0;
    s32 mUnstick = 0;
    s32 mLastX = 0;
    s32 mLastY = 0;
    s32 mSince = 0;
    s32 mHeld = 0;
    // How much nearer the Slig than the place to throw from it throws this time (FlierFlight::Shot::mNearer)
    s32 mNearer = 0;
    // The direction buttons it held last frame
    u32 mLastHeld = 0;
    // The frames it has been on the run in to where it waits
    // (AE save_all, the Brewery: the frames the electric wall it waits at has been off, Domain::FlierGates)
    // How long each electric wall of a cycled zone has been off, by its x: the two of Zulag 2's switch 8 go on and off by turns
    std::map<s32, s32> mWallOff;
    s32 mFoeWaitFrames = 0;
    s32 mFoeIgnoreFrames = 0;
    s32 mRunInFrames = 0;
    // The frames since the way to where it throws from was last found
    s32 mLegFrames = 0;
    std::vector<std::pair<s32, s32>> mWay;
    std::size_t mCorner = 0;
    // Where the Slig was a frame ago: where it will be when the grenade comes down
    s32 mLastSligX = 0;
    bool mHasLastSlig = false;
    // The parts of Next, by hand (Actions/Sligs/FlierBomb/Steering.cpp):
    struct Flying;
    // steered to (x, y), never pressing the buttons in never
    TaskStep SteerTo(Flying& fly, s32 x, s32 y, u32 never = 0);
    // whether a Slig of the world sees what is on level y from where the flying Slig is, and whether it has its back to it
    bool SeenAt(Flying& fly, s32 y);
    bool BackAt(Flying& fly, s32 y);
    bool FoeHangStep(Flying& fly, const FlierAt& f, TaskStep& out);
    bool ClearTo(Flying& fly, s32 x, s32 y, bool left, s32 frames, s32& gx, s32& gy);
    // What a way through the air is on the way over a screen with a Slig of the background
    struct LegInfo final
    {
        s32 mOpen = 0;
        std::vector<s32> mCams;
        s32 mX1 = 1 << 30;
        s32 mX2 = -(1 << 30);
        s32 mEndX = 0;
        bool mUnseen = false;
        s32 mEdge = 0;
        s32 mEdgeCam = 0;
        s32 mLength = 0;
        // the screens it is in the open on
        std::vector<s32> mOpenCams;
        s32 mEndCam = 0;
        s32 mStartCam = 0;
    };
    bool Covered(Flying& fly, s32 x, s32 y);
    bool Faced(Flying& fly, s32 x, s32 y);
    s32 BackFor(Flying& fly, const std::vector<s32>& on, s32 x1, s32 x2, s32 fromX, s32 toX);
    bool UnseenCamOf(Flying& fly, s32 cam);
    LegInfo LegInfoOf(Flying& fly, const std::vector<std::pair<s32, s32>>& pts);
    struct Flying;
    // parts of Next (written by cut_inner.py from flier_inner.py)
    // The spawner, and whether the flying Slig is the spawner's (AE, saving them).
    std::optional<TaskStep> FindTheSpawner(Flying& fly);
    // Found anew every so often and when one is dead: a way through the air for every place to throw from; the
    // targets that can be got at and have not been given up.
    std::optional<TaskStep> WorkOutTheWaysToThrowFromAndKeepTheTargetsThatCanBeGotAt(Flying& fly);
    // After 15000 frames the flying Slig is burst first, then it fails.
    std::optional<TaskStep> GiveUpAfter15000Frames(Flying& fly);
    // With a lever to pull that is all it is for, done when the lever's switch has changed; with a security orb to
    // burst it by, done when the orb is gone.
    std::optional<TaskStep> FindTheLeverOrTheOrbItIsFor(Flying& fly);
    // The one flying Slig does all a flying Slig is wanted for before it is burst: sent first to a shut Slig lock it
    // can get to.
    std::optional<TaskStep> TakeAShutLockTheFlyingSligCanGetTo(Flying& fly);
    // With a Slig lock: that until it is open; whether nothing is left; burst for a lever it did not get pulled: the
    // end of it.
    std::optional<TaskStep> FindTheLockAndWhetherNothingIsLeft(Flying& fly);
    // What could kill it, as it was in the last frames it lived: a Slig in its shoot motion, the other flying Slig
    // after him.
    std::optional<TaskStep> NoteWhatCouldKillTheFlyingSlig(Flying& fly);
    // Abe before it is his or after it is gone: note it lost, wait, walk to the spot, chant at one that is about, or
    // wait for another to come.
    std::optional<TaskStep> StayAbeUntilAFlyingSligIsAboutAndTakeItOver(Flying& fly);
    // The flying Slig: its first frame, the chant let go first or it would burst.
    std::optional<TaskStep> LetGoOfTheChantInTheFirstFrameInTheFlyingSlig(Flying& fly);
    // AE, saving them, the Brewery's Zulag 2: the first flying Slig, taken over for Lever#10000, gets the mines in
    // its reach first.
    std::optional<TaskStep> TakeZulagTwosMinesBeforeLever10000(Flying& fly);
    // Where the flying Slig is, and whether it is still.
    std::optional<TaskStep> NoteWhereTheFlyingSligIs(Flying& fly);
    // When nothing is left for it: the errands that go on, the plan's next step, the burst.
    std::optional<TaskStep> FinishWhatNothingIsLeftFor(Flying& fly);
    // The target of the lock, lever or orb pull; otherwise the nearest Slig still to get.
    std::optional<TaskStep> ChooseWhatToFlyTo(Flying& fly);
    // The Slig itself, if it is to be seen; where it is off its place the places are worked out again; after three
    // rounds no grenade gets it: left.
    std::optional<TaskStep> FindTheSligItselfAndGiveItUpAfterThreeRounds(Flying& fly);
    // The shot to fly to, its fuse, and what it held a frame ago.
    std::optional<TaskStep> TakeTheShot(Flying& fly);
    // Another flying Slig on its screen, on the way to a lock, lever or orb: that one bombs the one he flies as soon
    // as it faces it.
    std::optional<TaskStep> BombTheOtherFlyingSligOnTheWayToTheLockLeverOrOrb(Flying& fly);
    // Another flying Slig on the way: held where it threw from while the grenade comes down, kept out of its sight,
    // thrown at, gone round.
    std::optional<TaskStep> KeepClearOfTheFlyingSligsOnTheWay(Flying& fly);
    // Thrown: back to where it waited until it has gone off, then whether the Slig is still there.
    std::optional<TaskStep> GoBackToTheWaitAfterTheThrow(Flying& fly);
    // Up (or down) to where it throws from, and thrown the moment it is there.
    std::optional<TaskStep> RiseAndThrow(Flying& fly);
    // The way to where it waits is found anew every so often from where it is.
    std::optional<TaskStep> FindTheWayToWhereItWaits(Flying& fly);
    // Flying the way to where it waits, a corner at a time.
    std::optional<TaskStep> FlyTheWayToWhereItWaits(Flying& fly);
    // Where it waits: facing the Slig, until nothing sees it where it throws from and the Slig is where the grenade
    // lands.
    std::optional<TaskStep> FaceTheSligAtTheWaitAndGoUpToThrow(Flying& fly);
    // The spawner, the places to throw from, the end of the flight at 15000 frames; whether it is for a lever, a
    // security orb or a Slig lock, and whether nothing is left.
    std::optional<TaskStep> SetUpTheFlightAndFindWhatItIsFor(Flying& fly);
    // What could kill the flying Slig; when Abe is not in one: after it is lost, walk to the spot, chant at one that
    // is about, wait for one to come; its first frame.
    std::optional<TaskStep> GetIntoTheFlyingSlig(Flying& fly);
    // Zulag 2 (AE, saving them): the first flying Slig bombs the mines in its reach before Lever#10000; and where the
    // flying Slig is.
    std::optional<TaskStep> TakeZulagTwosMinesFirstAndNoteWhereItIs(Flying& fly);
    // When nothing is left for it (or it is bursting): the Zulag 2 and Barracks errands that go on, the plan's next
    // step, and the burst by the chant.
    std::optional<TaskStep> SeeWhetherItIsOverAndGoOnToWhatIsNext(Flying& fly);
    // The place to fly to: the lock's box, the lever's pull place, the orb or the nearest Slig; the Slig itself; the
    // shot and the way to steer it.
    std::optional<TaskStep> ChooseTheTargetAndTheShot(Flying& fly);
    // Another flying Slig on the screen on the way to a lock, lever or orb: bombed first, ambushed, waited for, kept
    // clear of.
    std::optional<TaskStep> KeepClearOfTheOtherFlyingSligs(Flying& fly);
    // The stages of the flight to a throw: the way found, flown, arrived at, the throw, back to the wait.
    std::optional<TaskStep> FlyItThroughItsStages(Flying& fly);
    // end of parts of Next
    // parts of StayAbeUntilAFlyingSligIsAboutAndTakeItOver (written by cut_inner.py from flier_inner.py)
    // It was Abe's a moment ago and is gone: how it was lost and who got it, the hop it was lost on, the look for
    // another.
    std::optional<TaskStep> NoteTheFlyingSligLostAndWhoGotIt(Flying& fly);
    // Wait 45 frames after it is gone; done when nothing is left; fail after nine lost.
    std::optional<TaskStep> WaitAfterItIsGoneAndFinishOrFail(Flying& fly);
    // Not at the spot yet: on to it by the way the plan gave, in a hurry when its own flying Slig is by.
    std::optional<TaskStep> WalkToTheSpotTheFlyingSligIsTakenOverFrom(Flying& fly);
    // Hanging from the hoist or crouched: up first; then settled before the chant.
    std::optional<TaskStep> GetUpFromAHangOrACrouchAndSettle(Flying& fly);
    // One on his screen to chant at: chant at it; none: wait for one, and give up when the spawner is off or none
    // comes.
    std::optional<TaskStep> ChantAtAFlyingSligThatIsAboutOrWaitForOne(Flying& fly);
    // end of parts of StayAbeUntilAFlyingSligIsAboutAndTakeItOver
    // parts of FinishWhatNothingIsLeftFor (written by cut_inner.py from flier_inner.py)
    // Zulag 2: Lever#2002 is pulled, on to the lever after.
    std::optional<TaskStep> GoOnFromLever2002ToTheLeverAfterInZulagTwo(Flying& fly);
    // Zulag 2: the mines are got, on to the lever (and Lever#2002 on the way).
    std::optional<TaskStep> GoOnFromTheMinesToTheLeverInZulagTwo(Flying& fly);
    // A pen's lever is pulled: its Mudokon is waited for to drop before the flying Slig is burst.
    std::optional<TaskStep> WaitForAPensMudokonToDropOnceItsLeverIsPulled(Flying& fly);
    // Zulag 2: #2005's lever pulled, on to Lever#2002 before it is burst.
    std::optional<TaskStep> GoOnToLever2002BeforeItIsBurstInZulagTwo(Flying& fly);
    // Zulag 2: Lever#2002 pulled, on to the Sligs over the portal for the pair.
    std::optional<TaskStep> GoOnToTheSligsOverThePortalAfterLever2002InZulagTwo(Flying& fly);
    // Saving them: kept only when the plan's very next step is its own; otherwise the flight is done.
    std::optional<TaskStep> FinishWhenThePlansNextStepIsItsOwn(Flying& fly);
    // The Barracks: burst by a security orb on the screen of a bird portal it can get to.
    std::optional<TaskStep> GoOnToASecurityOrbByABirdPortalInTheBarracks(Flying& fly);
    // After a grenade at the orb the chant is held a while for the other flying Slig about; then the flying Slig is
    // burst by the chant.
    std::optional<TaskStep> HoldTheChantForTheOtherFlyingSligThenBurstByIt(Flying& fly);
    // end of parts of FinishWhatNothingIsLeftFor
    // parts of KeepClearOfTheFlyingSligsOnTheWay (written by cut_inner.py from flier_inner.py)
    // The grenade at the other flying Slig: seen gone, it is killed; held where it was thrown from while it comes
    // down.
    std::optional<TaskStep> NoteTheGrenadeAtTheOtherFlyingSligAndHoldWhereItWasThrownFrom(Flying& fly);
    // A flying Slig on its round: waited for where it never sees him, thrown at when it passes under the grenade.
    std::optional<TaskStep> TakeTheRoundOfAFlyingSligOnItsRound(Flying& fly);
    // The other flying Slig on this screen that is in the way.
    std::optional<TaskStep> FindTheOtherFlyingSligOnTheScreen(Flying& fly);
    // The Barracks: on the way to an orb, another flying Slig on its screen: held on the screen before, out of its
    // sight, until it is past.
    std::optional<TaskStep> WaitOnTheScreenBeforeTheOrbInTheBarracks(Flying& fly);
    // A flying Slig of the map sitting on the lever's screen: held beside it until one of them is gone; 600 frames at
    // most.
    std::optional<TaskStep> HoldBesideTheLeverWhileAMapsFlyingSligSitsOnItsScreen(Flying& fly);
    // Zulag 11 (AE, saving them): the lever's flying Slig on its round: dashed past to the lever.
    std::optional<TaskStep> DashPastTheFlyingSligToTheLeverInZulagEleven(Flying& fly);
    // The dash hung for 500 frames or is not on: let go.
    std::optional<TaskStep> LetGoOfTheDashHang(Flying& fly);
    // On a dash to the orb or the lever: no heed of the other flying Slig.
    std::optional<TaskStep> HeedNoFlyingSligInADash(Flying& fly);
    // Zulag 2 (AE, saving them): one waited for that never comes is let be after ten seconds, for twenty.
    std::optional<TaskStep> LetBeAFlyingSligThatNeverComesInZulagTwo(Flying& fly);
    // A place the other can hit from is left for the nearest one it cannot.
    std::optional<TaskStep> GoToAPlaceClearOfTheOtherFlyingSligsReach(Flying& fly);
    // One on its round by the lever that faces it: kept out of its height until it has its back to it.
    std::optional<TaskStep> KeepUnderTheOtherOnItsRoundByTheLever(Flying& fly);
    // The other flying Slig on the screen: hung for, ambushed, thrown at, or gone round.
    std::optional<TaskStep> DealWithTheOtherFlyingSligInTheWay(Flying& fly);
    // A lever's errand: backed off out of the other's sight, kept there while it is about, 900 frames at most.
    std::optional<TaskStep> BackOffOutOfTheOthersSight(Flying& fly);
    // None on the screen: what was said and done about it is reset.
    std::optional<TaskStep> ForgetWhatWasDoneAboutTheOtherFlyingSlig(Flying& fly);
    // end of parts of KeepClearOfTheFlyingSligsOnTheWay
    // parts of BombTheOtherFlyingSligOnTheWayToTheLockLeverOrOrb (written by cut_inner.py from flier_inner.py)
    // Where the flying Slig is going, across, and the screen it is on.
    std::optional<TaskStep> FindWhereItIsGoingAndWhichScreen(Flying& fly);
    // The Barracks' path 14 (AE, saving them): the lever 70's moving bomb parked at the end of its track: a grenade
    // at it from the corridor under the block.
    std::optional<TaskStep> BombTheParkedBombsInTheBarracksPathFourteen(Flying& fly);
    // The Barracks' path 14 (AE, saving them): lever 70 pulled, the moving bomb let out: through the gap ahead of it,
    // and a grenade at it head on.
    std::optional<TaskStep> InterceptTheMovingBombInTheBarracksPathFourteen(Flying& fly);
    // Another flying Slig on another screen whose track crosses the way: the one to ambush.
    std::optional<TaskStep> FindTheOtherFlyingSligThatCouldBeAmbushed(Flying& fly);
    // A prey found: the place to wait for it and the way there.
    std::optional<TaskStep> StartTheAmbushOfThePrey(Flying& fly);
    // The ambush is done: back the way it came.
    std::optional<TaskStep> GoBackFromTheAmbush(Flying& fly);
    // The prey is gone or moved to another track: the ambush is let go.
    std::optional<TaskStep> LetTheAmbushGoWhenThePreyIsGone(Flying& fly);
    // Waiting for the prey where it will pass, and a grenade at it when it is in the way.
    std::optional<TaskStep> WaitForThePreyAndThrowAtIt(Flying& fly);
    // end of parts of BombTheOtherFlyingSligOnTheWayToTheLockLeverOrOrb
    // parts of FlyTheWayToWhereItWaits (written by cut_inner.py from flier_inner.py)
    // The corner it flies to (the last is where it waits); reached, the next.
    std::optional<TaskStep> FindTheNextCornerAndGoOnWhenItIsReached(Flying& fly);
    // On the last leg the frames of the leg are counted from the start.
    std::optional<TaskStep> TimeTheRunInToTheWait(Flying& fly);
    // Zulag 2 (AE, saving them): an electric wall on its leg that the zone turns on and off: held short of it until
    // it has just gone off.
    std::optional<TaskStep> HoldShortOfZulagTwosElectricWall(Flying& fly);
    // The run in has gone on for 90 frames: it has arrived.
    std::optional<TaskStep> GiveUpTheRunInAfter90Frames(Flying& fly);
    // At rest where it waits: arrived.
    std::optional<TaskStep> ArriveWhereItWaits(Flying& fly);
    // The frames the Sligs of the background have been seen for, and what each is seen to shoot at.
    std::optional<TaskStep> KeepTheClockOfTheSligsOfTheBackground(Flying& fly);
    // Covered from the Sligs of the background, and watched by them: not yet known.
    std::optional<TaskStep> NoteWhetherItIsCoveredAndWatched(Flying& fly);
    // Its box as it is seen; the cover and the faces of the Sligs; how to cross a screen with a Slig of the
    // background.
    std::optional<TaskStep> CrossAScreenWithASligOfTheBackground(Flying& fly);
    // Off every Slig's level now, the next leg is not begun while it leads onto the level of one that faces this way.
    std::optional<TaskStep> WaitForASligsBackBeforeTheNextLeg(Flying& fly);
    // Held at the same place a third time: off another way for a bit.
    std::optional<TaskStep> TurnBackOnceHeldAtTheSamePlaceAThirdTime(Flying& fly);
    // Not moving: counted, and told when it is stuck.
    std::optional<TaskStep> NoteWhetherItIsStuck(Flying& fly);
    // Stuck: a nudge; otherwise steered to the corner.
    std::optional<TaskStep> UnstickAndSteerToTheCorner(Flying& fly);
    // end of parts of FlyTheWayToWhereItWaits
    // parts of CrossAScreenWithASligOfTheBackground (written by cut_inner.py from flier_inner.py)
    // Its box as it is now, moved to there; the most of each way it has been seen to reach.
    std::optional<TaskStep> NoteTheBoxSeen(Flying& fly);
    // The screens of the Sligs of the background: those the map has of the other size from the flying Slig, and those
    // seen there.
    std::optional<TaskStep> FindTheScreensOfTheSligsOfTheBackground(Flying& fly);
    // Where it flies next; whether it is covered there, and which Sligs of the background face it.
    std::optional<TaskStep> NoteWhetherItIsCoveredAndWhichSligsFaceIt(Flying& fly);
    // A Slig of the background within a screen.
    std::optional<TaskStep> FindWhetherASligOfTheBackgroundIsNear(Flying& fly);
    // How to cross a screen with a Slig of the background does not depend on what is wanted.
    std::optional<TaskStep> CrossTheScreenOfASligOfTheBackground(Flying& fly);
    // end of parts of CrossAScreenWithASligOfTheBackground
    // parts of CrossTheScreenOfASligOfTheBackground (written by cut_inner.py from flier_inner.py)
    // Where it is going; whether it is covered where it is.
    std::optional<TaskStep> FindWhereItIsGoingAndWhetherItIsCovered(Flying& fly);
    // A look over the edge of the next screen: until its Slig is in the world, then back to the stop.
    std::optional<TaskStep> LookOverTheEdgeOfTheNextScreen(Flying& fly);
    // On a leg of the way through the air: steered along it, held where the Sligs would see it.
    std::optional<TaskStep> FlyTheLegOfTheWayThroughTheAir(Flying& fly);
    // The ways over the screen, what each costs in the open and in frames; the cheapest.
    std::optional<TaskStep> WorkOutTheWayThroughTheAir(Flying& fly);
    // The first point of the way is reached: the next.
    std::optional<TaskStep> TakeTheFirstPointOfTheWayWhenItIsReached(Flying& fly);
    // A way found: its first leg is begun, when it is time for it.
    std::optional<TaskStep> BeginTheLegOfTheWayThroughTheAir(Flying& fly);
    // end of parts of CrossTheScreenOfASligOfTheBackground
    // parts of TakeTheRoundOfAFlyingSligOnItsRound (written by cut_inner.py from flier_inner.py)
    // The screen of a point.
    std::optional<TaskStep> TakeTheScreenOfAPoint(Flying& fly);
    // A Slig of the background on a screen near: the crossing owns the moves.
    std::optional<TaskStep> NoteWhetherASligOfTheBackgroundIsNearHere(Flying& fly);
    // The lines, the bounds of the Sligs, the Mudokons, the size of a screen.
    std::optional<TaskStep> NoteTheLinesTheSligsBoundsAndTheMudokons(Flying& fly);
    // The other flying Slig on its round, on this screen or one next to it, and its track.
    std::optional<TaskStep> FindTheFlyingSligOnItsRound(Flying& fly);
    // The way to a place by the gates, a corner at a time.
    std::optional<TaskStep> MakeTheWayToAPlaceOfTheRound(Flying& fly);
    // One the map has that is not made yet, for its screen has not been shown.
    std::optional<TaskStep> FindARoundThatIsNotMadeYet(Flying& fly);
    // None to be had: what was kept of it is reset.
    std::optional<TaskStep> ForgetTheRoundWhenThereIsNone(Flying& fly);
    // The frame it was first met; given up after 1500.
    std::optional<TaskStep> GiveUpTheRoundAfter1500Frames(Flying& fly);
    // To a place on the screen of one not made yet, out of its sight.
    std::optional<TaskStep> GoToTheScreenOfARoundNotMadeYet(Flying& fly);
    // Where it will be on its round: waited for where it never sees him, thrown at when it passes under the grenade.
    std::optional<TaskStep> WaitForTheRoundAndThrowAtIt(Flying& fly);
    // end of parts of TakeTheRoundOfAFlyingSligOnItsRound
    // parts of InterceptTheMovingBombInTheBarracksPathFourteen (written by cut_inner.py from flier_inner.py)
    // The moving bomb of lever 70 that is going fastest, and how fast.
    std::optional<TaskStep> FindTheFastestMovingBomb(Flying& fly);
    // The moving bombs as they were; the frames since the lever was pulled.
    std::optional<TaskStep> NoteTheMovingBombsAndCountTheFrames(Flying& fly);
    // The moving bombs the invisible switches on the way to lever 61 set going: set going on purpose with the flying
    // Slig out of its way until it is past.
    std::optional<TaskStep> SetOffTheMovingBombsOfTheInvisibleSwitchesInTurn(Flying& fly);
    // After the throw: where it is until the bomb is gone, or past.
    std::optional<TaskStep> HoldAfterTheThrowUntilTheMovingBombIsGoneOrPast(Flying& fly);
    // The moving bomb on the floor going right, or up the column: a grenade at it head on.
    std::optional<TaskStep> ThrowAtTheMovingBombWhereItComesAlongTheFloor(Flying& fly);
    // Through the gap ahead of it at its top speed, to 742,357.
    std::optional<TaskStep> FlyThroughTheGapAheadOfTheMovingBomb(Flying& fly);
    // end of parts of InterceptTheMovingBombInTheBarracksPathFourteen
    // parts of RiseAndThrow (written by cut_inner.py from flier_inner.py)
    // Where it throws from, across.
    std::optional<TaskStep> FindWhereItThrowsFrom(Flying& fly);
    // In the lock's box and at rest: it says Hi, and then the code back to it.
    std::optional<TaskStep> SayHiAndTheCodeAtTheLock(Flying& fly);
    // AE, saving them: the orb is blown up by the flying Slig's grenade, from beside it and over it, never from under
    // it.
    std::optional<TaskStep> BlowUpTheOrbWithAGrenadeInAE(Flying& fly);
    // Under the orb, within its blast: burst; with another flying Slig about, the chant is held until it is in the
    // blast.
    std::optional<TaskStep> BurstUnderTheOrb(Flying& fly);
    // At rest at the lever: the action button, turned the right way.
    std::optional<TaskStep> PullTheLever(Flying& fly);
    // At the height and the place, facing the right way: thrown, once the Slig is where it will be when it comes
    // down.
    std::optional<TaskStep> ThrowTheGrenadeWhenItIsThere(Flying& fly);
    // end of parts of RiseAndThrow
    // parts of DealWithTheOtherFlyingSligInTheWay (written by cut_inner.py from flier_inner.py)
    // One that hangs still is thrown at from beside it, or passed.
    std::optional<TaskStep> HangForTheOtherFlyingSligThatHangsStill(Flying& fly);
    // Zulag 2 (AE, saving them): the patrol over the cage, which #2005's flying Slig on its way to #2002 is not to
    // bomb out of turn.
    std::optional<TaskStep> NoteWhetherItIsZulagTwosCagePatrol(Flying& fly);
    // Where it waits for the other without being hit: a place it cannot hit from, out of its fire.
    std::optional<TaskStep> AmbushTheOtherFlyingSligWhereItCannotHitIt(Flying& fly);
    // In reach of the other with its back turned: the grenade is thrown; otherwise the way is found anew.
    std::optional<TaskStep> ThrowAtTheOtherWhereTheGrenadeMeetsIt(Flying& fly);
    // Behind it or coming at it: on past, or kept under.
    std::optional<TaskStep> FlyBehindTheOtherAndThrowWhereTheGrenadeComesDownOnIt(Flying& fly);
    // It is coming: a place to wait that is safe.
    std::optional<TaskStep> BackOffRoundToComeOntoTheOthersScreenFromBehind(Flying& fly);
    // What is done about the other flying Slig, said once.
    std::optional<TaskStep> SayWhatIsDone(Flying& fly);
    // At rest and turned away from it: turned.
    std::optional<TaskStep> TurnToTheOther(Flying& fly);
    // The cage patrol: waited at; otherwise steered past.
    std::optional<TaskStep> StayAtTheCagePatrolOrSteerPast(Flying& fly);
    // end of parts of DealWithTheOtherFlyingSligInTheWay
    // end of the parts of Next (written by cut_inner.py)
};

} // namespace Bot
