#include <cmath>
#include "../../TaskBase.hpp"
#include "../FlierBomb.hpp"
#include "../SligLock.hpp"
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

#include "Flying.hpp"

namespace BotAe {

// The spawner, and whether the flying Slig is the spawner's (AE, saving them).
std::optional<TaskStep> FlierBombTask::FindTheSpawner(Flying& fly)
{
    Bot& bot = *fly.mBot;

    fly.mWorld = &bot.GetWorld();
    const World& world = *fly.mWorld;
    fly.mNav = &bot.Nav();
    fly.mSpawner = world.Find(mSpawner);
    const Entity*& spawner = fly.mSpawner;
    if (!spawner)
    {
        return TaskStep::Failed("no such entity");
    }
    mFromSpawner = spawner->mKind == EntityKind::eFlierSpawner && bot.IsAe() && bot.SavesMudokons();
    return std::nullopt;
}

// Found anew every so often and when one is dead: a way through the air for every place to throw from; the targets
// that can be got at and have not been given up.
std::optional<TaskStep> FlierBombTask::WorkOutTheWaysToThrowFromAndKeepTheTargetsThatCanBeGotAt(Flying& fly)
{
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const Entity*& spawner = fly.mSpawner;

    // (found anew every so often and when one is dead: a way through the air for every place to throw from is
    // a lot to look for)
    if (mTargetsIn <= 0 || mKilled != world.mFleechKilled.size() || mState == FlierStage::eBackToTheWait)
    {
        // (a Slig a grenade has missed where it stood still, away from where the map puts it: where it stood. Zulag
        // 11's at 1762, thrown at at 1660 where it starts.)
        World here = world;
        for (Entity& e : here.mEntities)
        {
            const auto shift = mStoodAt.find(e.mId);
            if (shift != mStoodAt.end())
            {
                const s32 dx = shift->second - e.CentreX();
                e.mX1 += dx;
                e.mX2 += dx;
            }
        }
        // (Zulag 2's first flying Slig, the mines first: all of them, as the guide has it, the row of 1975..2149 too, 1354 from
        // the spawner of #7002)
        mTargets = Domain::FlierTargets(nav.Input(), here, *spawner, mBombFirst && !mBombFirstDone ? 1500 : 0);
        // (AE, saving them, the Brewery's path 3: for the Slogs of a stretch of the floor under Zulag 8's pens, and only
        // them, thrown at as mines are. "Take him back along your path, killing the Sloggie and Slogs".)
        if (mBurstX != 0)
        {
            mTargets = Domain::SlogTargets(nav.Input(), world, mBurstX, mBurstY);
        }
        mTargetsIn = 30;
        mKilled = world.mFleechKilled.size();
    }
    mTargetsIn--;
    fly.mTargets = mTargets;
    std::vector<Domain::FlierTarget>& targets = fly.mTargets;
    // (the ones that can be got at as things are, and have not been given up on)
    targets.erase(std::remove_if(targets.begin(), targets.end(), [this](const Domain::FlierTarget& t)
                                 { return t.mShots.empty() || std::find(mGivenUp.begin(), mGivenUp.end(), t.mSlig) != mGivenUp.end(); }),
                  targets.end());
    return std::nullopt;
}

// After 15000 frames the flying Slig is burst first, then it fails.
std::optional<TaskStep> FlierBombTask::GiveUpAfter15000Frames(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;

    fly.mFlown = &world.mFlown;
    const FlownAt& flown = *fly.mFlown;
    if (++mFrames > 15000)
    {
        // (the flying Slig burst first: left in it, Abe stood in his trance at the spawner and nothing he was told to do
        // after got done. Zulag 9 (Brewery path 9), the flying Slig held in cover at 1598,1474 by the Sligs of the
        // background on its way to the lever at 2008,1173, and "walk from 762,460 stuck" for the rest of the run.)
        if (flown.mLive && mGiveUpChants < 600)
        {
            if (mGiveUpChants++ == 0)
            {
                bot.Log("the Sligs are still there after 15000 frames: bursting the flying Slig");
            }
            return TaskStep::Do(Prim::Wait(1, Btn::eChant));
        }
        return TaskStep::Failed("the Sligs are still there after 15000 frames");
    }
    return std::nullopt;
}

// With a lever to pull that is all it is for, done when the lever's switch has changed; with a security orb to burst
// it by, done when the orb is gone.
std::optional<TaskStep> FlierBombTask::FindTheLeverOrTheOrbItIsFor(Flying& fly)
{
    const World& world = *fly.mWorld;

    // With a lever to pull: that is all it is for, and it is done when the lever's switch has changed
    fly.mLever = mLever ? world.Find(mLever) : nullptr;
    const Entity*& lever = fly.mLever;
    if (mLever && !lever)
    {
        return TaskStep::Failed("no such lever");
    }
    if (lever && !mLeverKnown)
    {
        mLeverKnown = true;
        mLeverWas = world.Switch(lever->mSwitch);
    }
    // With a security orb to burst it by: that, and it is done when the orb is gone
    fly.mOrb = mOrb ? world.Find(mOrb) : nullptr;
    const Entity*& orb = fly.mOrb;
    if (orb && orb->mGone)
    {
        orb = nullptr;
    }
    return std::nullopt;
}

// The one flying Slig does all a flying Slig is wanted for before it is burst: sent first to a shut Slig lock it can
// get to.
std::optional<TaskStep> FlierBombTask::TakeAShutLockTheFlyingSligCanGetTo(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const FlownAt& flown = *fly.mFlown;

    // The one flying Slig does all a flying Slig is wanted for before it is burst (there may be no other): sent
    // for the Sligs, a Slig lock that is shut and near is opened first; sent for a lock, the Sligs are bombed
    // after. (The walkthrough of the Barracks' Slig bunks: "Talk to the Slig Lock... then fly your Slig all
    // the way to the bottom, then left, then up the middle of this area. Kill the Sligs along the way".)
    if (!mLock && !mLever && !mOrb && flown.mLive)
    {
        for (const Entity& e : world.mEntities)
        {
            if (!mLock && e.mKind == EntityKind::eSligLock && e.mSwitch > 1 && world.Switch(e.mSwitch) == 0 && world.mLockCodes.count(e.mId) != 0 && e.mHalf == flown.mHalf &&
                std::abs(e.CentreX() - flown.mX100 / 100) + std::abs((e.mY1 + e.mY2) / 2 - flown.mY100 / 100) <= 1200)
            {
                std::vector<std::pair<s32, s32>> corners;
                const std::vector<NavLine> gatesNow = FartFlight::Gates(nav.Input(), flown.mHalf, &world);
                if (Domain::FlierWay(nav.Input(), flown.mHalf, flown.mX100 / 100, flown.mY100 / 100, e.CentreX(), (e.mY1 + e.mY2) / 2, &gatesNow, corners, &bot.GetWorld()))
                {
                    mLock = e.mId;
                    bot.Log("SligLock#" + std::to_string(e.mId) + " is shut and the flying Slig can get to it: that first");
                }
            }
        }
    }
    return std::nullopt;
}

// With a Slig lock: that until it is open; whether nothing is left; burst for a lever it did not get pulled: the end
// of it.
std::optional<TaskStep> FlierBombTask::FindTheLockAndWhetherNothingIsLeft(Flying& fly)
{
    const World& world = *fly.mWorld;
    std::vector<Domain::FlierTarget>& targets = fly.mTargets;
    const FlownAt& flown = *fly.mFlown;
    const Entity*& lever = fly.mLever;
    const Entity*& orb = fly.mOrb;

    // With a Slig lock: that until it is open
    const Entity* lockEntity = mLock ? world.Find(mLock) : nullptr;
    fly.mCode = world.mLockCodes.find(mLock);
    const std::map<u32, std::vector<s32>>::const_iterator& code = fly.mCode;
    if (mLock && (!lockEntity || code == world.mLockCodes.end()))
    {
        return TaskStep::Failed("no such lock");
    }
    fly.mLock = lockEntity && world.Switch(lockEntity->mSwitch) == 0 ? lockEntity : nullptr;
    const Entity*& lock = fly.mLock;
    fly.mNothingLeft = mOrb ? !orb : mLock ? !lock && targets.empty() : lever ? world.Switch(lever->mSwitch) != mLeverWas : targets.empty();
    const bool& nothingLeft = fly.mNothingLeft;
    // (burst for a lever it did not get pulled, below: that is the end of it)
    if (!flown.mLive && lever && !nothingLeft && mShot >= 8 && mGiveUpChants > 0)
    {
        return TaskStep::Failed("the flying Slig does not get the lever pulled");
    }
    return std::nullopt;
}

// What could kill it, as it was in the last frames it lived: a Slig in its shoot motion, the other flying Slig after
// him.
std::optional<TaskStep> FlierBombTask::NoteWhatCouldKillTheFlyingSlig(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const FlownAt& flown = *fly.mFlown;

    // (what could kill it, as it was in the last frames it lived: a Slig in its shoot motion, the other flying Slig after him. At a loss,
    // what is known of the killer is logged: Zulag 11's losses were put down to the Sligs of the background and to the other one
    // without a word of which)
    if (flown.mLive)
    {
        const s32 seenAt = static_cast<s32>(bot.Abe().mFrame);
        for (const SligAt& sl : world.mSligs)
        {
            if (sl.mShooting && !sl.mPossessed)
            {
                // (since when it has been shooting: a new spell when it was not the frame before)
                mSeenShootSince = seenAt - mSeenShootAt > 1 ? seenAt : mSeenShootSince;
                mSeenShootAt = seenAt;
                mSeenShootX = sl.mX;
                mSeenShootY = sl.mY;
                mSeenShootZ = sl.mZShoot;
            }
        }
        for (const FlierAt& f : world.mFliers)
        {
            if (f.mBrain == FlierBrain::eChasing || f.mBrain == FlierBrain::eSawHim)
            {
                mSeenFoeSince = seenAt - mSeenFoeAt > 1 ? seenAt : mSeenFoeSince;
                mSeenFoeAt = seenAt;
                mSeenFoeX = f.mX;
                mSeenFoeY = f.mY;
                mSeenFoeBrain = static_cast<s32>(f.mBrain);
            }
        }
        mSeenFlownAt = seenAt;
        mSeenFlownX = flown.mX100 / 100;
        mSeenFlownY = flown.mY100 / 100;
    }
    return std::nullopt;
}

// The flying Slig: its first frame, the chant let go first or it would burst.
std::optional<TaskStep> FlierBombTask::LetGoOfTheChantInTheFirstFrameInTheFlyingSlig(Flying& fly)
{
    Bot& bot = *fly.mBot;
    std::vector<Domain::FlierTarget>& targets = fly.mTargets;
    const FlownAt& flown = *fly.mFlown;
    const Entity*& lever = fly.mLever;
    const Entity*& orb = fly.mOrb;

    // The flying Slig
    mWaits = 0;
    if (mPhase != 2 && mPhase != 3)
    {
        mPhase = 2;
        mState = FlierStage::eFindTheWay;
        mCrossLeg = false;
        mCrossLooking = false;
        mCrossRouteGoal = 0;
        mLeverDash = false;
        mDashHang = false;
        mLeverHold = 0;
        bot.Log("in the flying Slig at " + std::to_string(flown.mX100 / 100) + "," + std::to_string(flown.mY100 / 100) + ": " + (orb ? "SecurityOrb#" + std::to_string(mOrb) + " to burst it by" : lever ? "Lever#" + std::to_string(mLever) + " to pull" : std::to_string(targets.size()) + " Sligs to get"));
        // (the chant let go first, or it would burst)
        return TaskStep::Do(Prim::Wait(2));
    }
    return std::nullopt;
}

// AE, saving them, the Brewery's Zulag 2: the first flying Slig, taken over for Lever#10000, gets the mines in its
// reach first.
std::optional<TaskStep> FlierBombTask::TakeZulagTwosMinesBeforeLever10000(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const Entity*& lever = fly.mLever;

    // (AE, saving them, the Brewery's Zulag 2: the first flying Slig, #7002's or #7003's, taken over for Lever#10000, gets the
    // mines in its reach first, while it is by its spawner: "Use him to blow up the other Slig ... and all of the mines, then
    // fly left past Abe. Fly past the lower electric gate and go down to pull a lever". The row of 2783..2849 is in no
    // other's reach and Abe has no grenades in the path; burst at #10000, there was none left for it and the pair #2004
    // and #2006, who need it gone, were "can't be had" for good, z2/runs/r40_s1.)
    const bool zulag2 = bot.IsAe() && bot.SavesMudokons() && world.mBrewery && nav.Input().mZulag2;
    if (zulag2 && !mBombFirst && mPhase == 2 && mLever == 10000 && (mSpawner == 7002 || mSpawner == 7003) && lever && world.Switch(lever->mSwitch) == 0)
    {
        mBombFirst = true;
        mLeverAfter = mLever;
        mLever = 0;
        mLeverKnown = false;
        mTargetsIn = 0;
        mShot = 0;
        mState = FlierStage::eFindTheWay;
        mLegFrames = 0;
        mWay.clear();
        mCorner = 0;
        bot.Log("the mines in reach first, then Lever#10000");
        return TaskStep::Do(Prim::Wait(1));
    }
    return std::nullopt;
}

// Where the flying Slig is, and whether it is still.
std::optional<TaskStep> FlierBombTask::NoteWhereTheFlyingSligIs(Flying& fly)
{
    const FlownAt& flown = *fly.mFlown;

    fly.mBx = flown.mX100 / 100;
    const s32& bx = fly.mBx;
    fly.mBy = flown.mY100 / 100;
    const s32& by = fly.mBy;
    mLastFlownX = bx;
    mLastFlownY = by;
    mLastFlownSet = true;
    fly.mStill = flown.mVelX100 == 0 && flown.mVelY100 == 0;
    return std::nullopt;
}

// The Slig itself, if it is to be seen; where it is off its place the places are worked out again; after three rounds
// no grenade gets it: left.
std::optional<TaskStep> FlierBombTask::FindTheSligItselfAndGiveItUpAfterThreeRounds(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const FlownAt& flown = *fly.mFlown;
    const Domain::FlierTarget*& target = fly.mTarget;

    // The Slig itself, if it is to be seen: it walks its floor
    fly.mLive = nullptr;
    const SligAt*& live = fly.mLive;
    for (const SligAt& s : world.mSligs)
    {
        if (target && s.mSeen && !s.mPossessed && s.mHalf == flown.mHalf && std::abs(s.mY - target->mFloorY) <= 25 && std::abs(s.mX - target->mX) <= 150 && (!live || std::abs(s.mX - target->mX) < std::abs(live->mX - target->mX)))
        {
            live = &s;
        }
    }
    // (none there: one of its floor further off that is no nearer another of the Sligs still to get, gone off
    // there on its beat. Zulag 11: Slig#7000 of 1662 walks to 1937 once the one by it is got.)
    for (const SligAt& s : world.mSligs)
    {
        if (!target || live == &s || !s.mSeen || s.mPossessed || s.mHalf != flown.mHalf || std::abs(s.mY - target->mFloorY) > 25 || std::abs(s.mX - target->mX) <= 150 || (live && std::abs(live->mX - target->mX) <= 150))
        {
            continue;
        }
        bool other = false;
        for (const Domain::FlierTarget& t : mTargets)
        {
            other = other || (t.mSlig != target->mSlig && !t.mMine && std::abs(t.mFloorY - target->mFloorY) <= 25 && std::abs(s.mX - t.mX) < std::abs(s.mX - target->mX));
        }
        if (!other && (!live || std::abs(s.mX - target->mX) < std::abs(live->mX - target->mX)))
        {
            live = &s;
        }
    }
    // (found off its place: its places to throw from are worked out again for where it is now. Zulag 11: the last
    // of the three walking 1934..2012, grenades still planned for its place at 1662)
    if (target && live && std::abs(live->mX - target->mX) > 150 && mStoodAt[mTarget] != live->mX && std::abs(mStoodAt[mTarget] - live->mX) > 60)
    {
        mStoodAt[mTarget] = live->mX;
        mTargetsIn = 0;
        mShot = 0;
        mState = FlierStage::eFindTheWay;
        mLegFrames = 0;
        bot.Log("Slig#" + std::to_string(mTarget) + " is off its place, at " + std::to_string(live->mX) + ": thrown at there");
        return TaskStep::Do(Prim::Wait(1));
    }
    if (target && mShot >= target->mShots.size())
    {
        mShot = 0;
        if (++mRounds >= 3)
        {
            bot.Log("no grenade gets Slig#" + std::to_string(mTarget) + ": left");
            mGivenUp.push_back(mTarget);
            bot.NoBomb(mTarget);
            mTarget = 0;
            return TaskStep::Do(Prim::Wait(1));
        }
    }
    return std::nullopt;
}

// The shot to fly to, its fuse, and what it held a frame ago.
std::optional<TaskStep> FlierBombTask::TakeTheShot(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const FlownAt& flown = *fly.mFlown;
    const Entity*& lever = fly.mLever;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const Domain::FlierTarget*& target = fly.mTarget;
    FlierFlight::Shot& pull = fly.mPull;

    fly.mShot = &(target ? target->mShots[mShot] : pull);
    const FlierFlight::Shot& shot = *fly.mShot;
    fly.mFuse = shot.mFrames;
    // What is held now is not seen in its speed until the frame after next (measured: the run in to where it
    // waits went 10 pixels too far with each frame's buttons chosen for the speed it had then). So the buttons
    // are chosen for where it will be once the ones held last frame have had their effect. keep: never the
    // button that would turn it round (the way it is not to face).
    fly.mPending = mLastHeld;
    mLastHeld = 0;
    // (AE, saving them, Zulag 2: never down onto the rows of mines on its floor. r16: the first flying Slig taken over there,
    // held at 2104,1153, went down onto the mine of 2100..2149 at 2107,1226 and was blown up)
    fly.mOverMines = bot.IsAe() && bot.SavesMudokons() && world.mBrewery && nav.Input().mZulag2;
    if (mFrames % 300 == 0)
    {
        bot.Log("the flying Slig is at " + std::to_string(bx) + "," + std::to_string(by) + " going " + std::to_string(flown.mVelX100) + "," + std::to_string(flown.mVelY100) + ", state " + std::to_string(static_cast<s32>(mState)) + (lever ? " for the lever from " : " for Slig#" + std::to_string(mTarget) + " from ") + std::to_string(shot.mX) + "," + std::to_string(shot.mY));
    }
    return std::nullopt;
}

// The way to where it waits is found anew every so often from where it is.
std::optional<TaskStep> FlierBombTask::FindTheWayToWhereItWaits(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const FlownAt& flown = *fly.mFlown;
    const Entity*& lever = fly.mLever;
    const Entity*& orb = fly.mOrb;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const Domain::FlierTarget*& target = fly.mTarget;
    const FlierFlight::Shot& shot = *fly.mShot;

    // The way to where it waits is found anew every so often from where it is: it drifts as it is taken over, and
    // off a straight leg it can come up under a ledge it then pushes at for good
    if (mState == FlierStage::eFlyThere && ++mLegFrames >= 40)
    {
        mState = FlierStage::eFindTheWay;
    }
    if (mState == FlierStage::eFindTheWay)
    {
        // (not the electric walls a zone it is in turns on and off: waited at, below)
        const std::vector<NavLine> gates = Domain::FlierGates(nav.Input(), flown.mHalf, &world);
        // (to a little way out from where it waits: it faces the way it flies, so it is to come to that place
        // flying at the Slig)
        // (a lever pulled from nearer in, Domain::FlierLeverPull: a shorter run in)
        const s32 runIn = lever && !orb && std::abs(shot.mX - lever->CentreX()) < FlierFlight::kLeverAlong ? Domain::kNearRunIn : kFlierRunIn;
        bool way = Domain::FlierWay(nav.Input(), flown.mHalf, bx, by, shot.mWaitX + (shot.mFaceLeft ? runIn : -runIn), shot.mWaitY, &gates, mWay, &bot.GetWorld());
        // (AE, saving them: none from where it hangs, tucked in under the end of a ledge, but one from a little way out:
        // out there first. The Barracks' path 7: waiting at 867,642 under the ledge of 620 for Slig#5005, there was no way
        // from there to anywhere, every throw of all three rounds was given up in six frames, and Slig#5005 was left.)
        static const s32 kNudges[8][2] = {{0, 15}, {15, 0}, {-15, 0}, {0, -15}, {0, 30}, {30, 0}, {-30, 0}, {0, -30}};
        for (s32 i = 0; !way && bot.IsAe() && bot.SavesMudokons() && i < 8; i++)
        {
            const s32 nx = bx + kNudges[i][0];
            const s32 ny = by + kNudges[i][1];
            if (Domain::FlierWay(nav.Input(), flown.mHalf, nx, ny, shot.mWaitX + (shot.mFaceLeft ? runIn : -runIn), shot.mWaitY, &gates, mWay, &bot.GetWorld()))
            {
                way = true;
                mWay.insert(mWay.begin(), {nx, ny});
                bot.Log("no way through the air from " + std::to_string(bx) + "," + std::to_string(by) + ", but one from " + std::to_string(nx) + "," + std::to_string(ny) + ": out there first");
            }
        }
        if (!way)
        {
            bot.Log("no way through the air from " + std::to_string(bx) + "," + std::to_string(by) + " to " + std::to_string(shot.mWaitX) + "," + std::to_string(shot.mWaitY));
            mShot++;
            mLegFrames = 0;
            return TaskStep::Do(Prim::Wait(1));
        }
        mCorner = 0;
        mState = FlierStage::eFlyThere;
        if (mLegFrames == 0)
        {
            mHeld = 0;
            mStuck = 0;
            bot.Log((target ? "Slig#" + std::to_string(mTarget) + " at " + std::to_string(target->mX) + "," + std::to_string(target->mFloorY) : "Lever#" + std::to_string(mLever)) + ": " + std::to_string(mWay.size()) + " legs to " + std::to_string(shot.mWaitX) + "," + std::to_string(shot.mWaitY) + ", to throw from " + std::to_string(shot.mX) + "," + std::to_string(shot.mY));
        }
        mLegFrames = 0;
    }
    return std::nullopt;
}

// Where it waits: facing the Slig, until nothing sees it where it throws from and the Slig is where the grenade
// lands.
std::optional<TaskStep> FlierBombTask::FaceTheSligAtTheWaitAndGoUpToThrow(Flying& fly)
{
    const FlownAt& flown = *fly.mFlown;
    const Entity*& lever = fly.mLever;
    const Entity*& orb = fly.mOrb;
    const Entity*& lock = fly.mLock;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const Domain::FlierTarget*& target = fly.mTarget;
    const SligAt*& live = fly.mLive;
    const FlierFlight::Shot& shot = *fly.mShot;
    const s32& fuse = fly.mFuse;

    // Where it waits: facing the Slig, until nothing sees it where it throws from and the grenade would come
    // down where the Slig will be
    if (std::abs(shot.mWaitX - bx) > 6 || std::abs(shot.mWaitY - by) > 6)
    {
        mState = FlierStage::eFindTheWay;
        mLegFrames = 1;
        return SteerTo(fly, shot.mWaitX, shot.mWaitY);
    }
    if (flown.mFacingLeft != shot.mFaceLeft)
    {
        // (it turns by flying that way: out and in again)
        mState = FlierStage::eFindTheWay;
        mLegFrames = 1;
        return TaskStep::Do(Prim::Wait(1));
    }
    // (and an orb, which there is no Slig for: target is null. The Barracks' path 14, the dash to the orb of 1275 put
    // it back to state 0, and it came here.)
    if (lever || lock || orb)
    {
        mNearer = 0;
        mState = FlierStage::eRiseAndThrow;
        mSince = 0;
        return SteerTo(fly, shot.mX, shot.mY);
    }
    // (the frames it takes from here to there are a few more for the Slig to walk in)
    const s32 rise = std::abs(shot.mY - shot.mWaitY) / 4 + (shot.mY != shot.mWaitY ? 4 : 0);
    s32 sligX = target->mX;
    if (live)
    {
        sligX = live->mX + (mHasLastSlig ? (live->mX - mLastSligX) * (fuse + rise) : 0);
        mLastSligX = live->mX;
        mHasLastSlig = true;
    }
    // (not for its back: it is on the Slig's level for the few frames it takes to go up, throw and come down
    // again, which is less than a Slig takes to turn and shoot. Measured in the Barracks' path 1: thrown at
    // once it was not shot at, waiting for a back it never got one long enough.)
    // (from nearer the Slig if it stands further on than the grenade comes down)
    const s32 further = shot.mFaceLeft ? shot.mLandX - sligX : sligX - shot.mLandX;
    mNearer = std::max(0, std::min(shot.mNearer, further));
    const s32 lands = shot.mLandX + (shot.mFaceLeft ? -mNearer : mNearer);
    if (++mSince < 600 && std::abs(sligX - lands) > kFlierBlast)
    {
        return SteerTo(fly, shot.mWaitX, shot.mWaitY);
    }
    mState = FlierStage::eRiseAndThrow;
    mSince = 0;
    return SteerTo(fly, shot.mX + (shot.mFaceLeft ? -mNearer : mNearer), shot.mY);
    return std::nullopt;
}

} // namespace BotAe
