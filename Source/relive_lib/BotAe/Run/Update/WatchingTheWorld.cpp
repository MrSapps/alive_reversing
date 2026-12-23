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
#include "../../Actions/Sligs/Hide.hpp"
#include "../../NavGraph.hpp"
#include "../../BombCycle.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <queue>
#include "../BotHelpers.hpp"
#include "../../World/NavGraphHelpers.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"

#include "UpdateNotes.hpp"

namespace BotAe {

// AE, saving Mudokons: the clock of the flying Sligs, when they were gone, and where each drill was seen, frame by
// frame.
void Bot::WatchTheFlyingSligsAndTheDrills()
{
    if (mIsAe && SavesMudokons())
    {
        const s32 path = mAbe.mLevel * 1000 + mAbe.mPath;
        if (path != mFlierClockPath)
        {
            mFlierClock.Clear();
            mFlierClockPath = path;
            mFliersGoneAt = 0;
            mAnyFliersBefore = false;
            mFlierLooseNode = -1;
            mFlierHeld.clear();
            mSweepSeen.clear();
        }
        mFlierClock.See(static_cast<s32>(mAbe.mFrame), mWorld.mFliers);
        mFliersGoneAt = FliersGoneAt(mFliersGoneAt, mAnyFliersBefore, !mWorld.mFliers.empty(), mWorld.mFlown.mLive, static_cast<u32>(mAbe.mFrame));
        mAnyFliersBefore = !mWorld.mFliers.empty();
        for (const SweepAt& sweep : mWorld.mSweeps)
        {
            if (sweep.mId == 0)
            {
                continue;
            }
            std::vector<SweepSeen>& seen = mSweepSeen[sweep.mId];
            // (a rewind takes the frame back: what was after it never happened)
            while (!seen.empty() && seen.back().mFrame >= static_cast<s32>(mAbe.mFrame))
            {
                seen.pop_back();
            }
            SweepSeen now;
            now.mFrame = static_cast<s32>(mAbe.mFrame);
            now.mX1 = sweep.mX1;
            now.mY1 = sweep.mY1;
            now.mX2 = sweep.mX2;
            now.mY2 = sweep.mY2;
            now.mMoving = sweep.mPhase != 0;
            now.mMode = sweep.Mode();
            seen.push_back(now);
            if (seen.size() > 800)
            {
                seen.erase(seen.begin(), seen.begin() + 200);
            }
        }
    }
}

// For each switch, the frames it was seen to turn over (the last eight).
void Bot::NoteWhenEachSwitchTurnedOver()
{
    for (s32 i = 0; i < 256; i++)
    {
        std::vector<u32>& flips = mSwitchFlips[i];
        // (a rewind takes the frame back: what was after it never happened)
        while (!flips.empty() && flips.back() > mAbe.mFrame)
        {
            flips.pop_back();
        }
        if (mWorld.mSwitches[i] != mSeenSwitches[i])
        {
            mSeenSwitches[i] = mWorld.mSwitches[i];
            flips.push_back(mAbe.mFrame);
            if (flips.size() > 8)
            {
                flips.erase(flips.begin());
            }
        }
    }
}

// Whether he is on a run from Slogs: it goes on for as long as they are about, wherever they are.
void Bot::KeepRunningFromSlogsWhileTheyAreAbout()
{
    mWorld.mFleeing = mFleeFrame != 0 && mAbe.mFrame - mFleeFrame < 300;
    // (and for as long as they are still about, wherever they are: up on a ledge over them the run is not over.
    // Bonewerkz' Executive Office: off their floor at 1637,100, with a drill set going by his coming up and the
    // way on down past them again.)
    if (mWorld.mFleeing && mAbe.mFrame - mFleeFrame > 100)
    {
        for (const SlogAt& slog : mWorld.mSlogs)
        {
            if ((!slog.mAsleep || slog.mWaking) && !mWorld.SlogFed(slog) && std::abs(slog.mX - mAbe.mX) < 700 && std::abs(slog.mY - mAbe.mY) < 260)
            {
                mFleeFrame = mAbe.mFrame - 100;
                break;
            }
        }
    }
}

// The gates of the path that stood open and were not shut again by their switch are gone for good.
void Bot::NoteWhichGatesAreGoneForGood()
{
    if (mKnow)
    {
        for (const NavFeature& f : mKnow->mNav.Input().mFeatures)
        {
            // (not where a door of the path waits for the same switch: that has to be seen as it is. The
            // Barracks' path 5: switch 125 is a gate's by the laughing gas, and the wheel's that opens the
            // way out, which he turned and took for not turned.)
            bool doors = false;
            for (const NavFeature& g : mKnow->mNav.Input().mFeatures)
            {
                doors = doors || (g.mKind == FeatureKind::eDoor && g.mSwitch == f.mSwitch && f.mSwitch > 1);
            }
            // (AE, saving them, Zulag 2: nor one a flying Slig spawner's switch is too, which the spawner turns off again when its
            // flying Slig is gone. The slam door of 1600,960 and spawner #2005 are both switch 4: taken for on for good, #2005 was
            // planned for Lever#2002 with its switch off, "no flying Slig came to be taken over", z2/runs/d2.end.json.)
            bool spawners = false;
            if (IsAe() && SavesMudokons() && mKnow->mNav.Input().mZulag2)
            {
                for (const Entity& e : mWorld.mEntities)
                {
                    spawners = spawners || (e.mKind == EntityKind::eFlierSpawner && e.mSwitch == f.mSwitch);
                }
            }
            if (!doors && !spawners && f.mKind == FeatureKind::eBarrier && f.mSolid && f.mA == 1 && f.mSwitch > 1 && mWorld.mGatesGone.count(f.mSwitch) == 0 && (mWorld.Switch(f.mSwitch, true) != 0) == f.mStartClosed)
            {
                mWorld.mGatesGone[f.mSwitch] = mWorld.Switch(f.mSwitch, true);
            }
        }
    }
}

// The Sligs that shoot from the background of his screen are watched, to know when they look away.
void Bot::WatchTheSligsInTheBackground()
{
    // The Sligs that shoot from the background of his screen: watched, to know when they look away
    {
        std::vector<SligCycle::Seen> seen;
        s32 key = -1;
        for (const SligAt& slig : mWorld.mSligs)
        {
            if (slig.mZShoot && !slig.mPossessed && mKnow && mKnow->mNav.CameraOf(slig.mX, slig.mY - 5) == mKnow->mNav.CameraOf(mAbe.mX, mAbe.mY - 5))
            {
                SligCycle::Seen s;
                s.mX = slig.mX;
                s.mFacingLeft = slig.mFacingLeft;
                // (Slig.hpp: Motion_5_TurnAroundStanding)
                s.mBlind = slig.mMotion == 5;
                s.mMotion = slig.mMotion;
                seen.push_back(s);
                key = mAbe.mPath * 65536 + mKnow->mNav.CameraOf(slig.mX, slig.mY - 5);
            }
        }
        // (AO, saving them: wary of the Sligs of a screen he has had to time a lever against from a cover, UseTask: the ways on
        // from that cover are in their sight too. Not of every screen's: that is as it was.)
        mSligCycle.SetWary(!mIsAe && SavesMudokons() && key >= 0 && key == mWarySligKey);
        mSligCycle.Observe(mAbe.mFrame, key, seen);
        NoteStands();
    }
}

// The flying mines are watched, to know where each will be.
void Bot::WatchTheFlyingMines()
{
    // The flying mines: watched, to know where each will be
    if (mKnow && !mBombCycle.HasTracks(mAbe.mLevel * 1000 + mAbe.mPath))
    {
        mBombCycle.SetTracks(mAbe.mLevel * 1000 + mAbe.mPath, BombCycle::Tracks(mKnow->mNav.Input()));
    }
    // (AO: one that has gone off is on its track no more. Scrabania's path 6: the circling mine the ring blew up was
    // "missing" from its track, and waited for on the beast under the fire of the Sligs in the background)
    for (const Entity& e : mKnow && !mKnow->mNav.Input().mIsAe ? mWorld.mEntities : NoneOf<Entity>())
    {
        if (e.mKind == EntityKind::eMovingBomb)
        {
            mBombCycle.SetGone(e.mId, e.mGone);
        }
    }
    // (not one still where it waits for a switch that a zone of the way sets: that is gone along with from the frame
    // the zone sets it going, BombCycle::Sleepers. Scrabania's path 7, the one of 35 over the floor by the first gap.)
    std::vector<BombCycle::Seen> bombs;
    for (const BombCycle::Seen& seen : mWorld.mBombs)
    {
        bool zoned = false;
        for (const NavFeature& f : mKnow->mNav.Input().mFeatures)
        {
            if (f.mKind != FeatureKind::eFlyingMine || f.mA <= 1 || mWorld.Switch(f.mA, true) != 0 || std::abs(seen.mX / 256 - f.mX1) > 40 || std::abs(seen.mY / 256 - f.mY1) > 40)
            {
                continue;
            }
            for (const NavFeature& z : mKnow->mNav.Input().mFeatures)
            {
                zoned = zoned || (z.mKind == FeatureKind::eSwitchZone && z.mSwitch == f.mA);
            }
        }
        if (!zoned)
        {
            bombs.push_back(seen);
        }
    }
    mBombCycle.Observe(mAbe.mFrame, mAbe.mLevel * 1000 + mAbe.mPath, bombs, mAbe.mRiding || mKnow->mNav.Input().mMapLaps);
    for (const NavFeature& f : mKnow->mNav.Input().mFeatures)
    {
        if (f.mKind == FeatureKind::eFlyingMine && f.mA > 1)
        {
            mBombCycle.SetSwitch(f.mA, mWorld.Switch(f.mA, true) != 0);
        }
    }
}

// On the ground: the cell he is on has been been to.
void Bot::NoteTheCellHeIsOn()
{
    if (mAbe.mOnGround)
    {
        const s32 on = AbeNode();
        if (on >= 0)
        {
            mCellsBeen.insert({mAbe.mLevel * 1000 + mAbe.mPath, on});
        }
    }
}

// The switch that is being tried for the sake of it has changed, if only for a moment: it has been tried.
void Bot::NoteASwitchThatWasTriedForItsOwnSake()
{
    // The switch that is being tried for the sake of it has changed, if only for a moment (a trap door that
    // shuts itself again): it has been tried
    // (not when a checkpoint has just put it back)
    if (mAbe.mFrame > mSwitchesPutBackUntil && mSwitchesPutBackSeen && mExploring >= 1000 && mExploring < 1256 && mWorld.mSwitches[mExploring - 1000] != mLastSwitches[mExploring - 1000])
    {
        mExplored.insert({mAbe.mLevel * 1000 + mAbe.mPath, mExploring});
    }
}

// Note when a Scrab that is loose, on his floor and with nothing between, has seen him.
void Bot::NoteWhenALooseScrabHasSeenHim()
{
    if (mKnow && mAbe.mValid && mAbe.mMove != Move::eHang)
    {
        std::vector<Domain::LooseScrab> scrabs = Domain::LooseScrabs(mWorld, true);
        const std::vector<Domain::LooseScrab> atOnce = Domain::LooseScrabs(mWorld, false);
        scrabs.insert(scrabs.end(), atOnce.begin(), atOnce.end());
        for (const Domain::LooseScrab& scrab : scrabs)
        {
            if (scrab.mHalf == mAbe.mHalfScale && std::abs(scrab.mY - mAbe.mY) * (scrab.mHalf ? 2 : 1) < 45 && !Domain::GateBetween(mKnow->mNav, mWorld, scrab.mX, mAbe.mX, scrab.mY, scrab.mHalf) && !Domain::WallBetween(mKnow->mNav, scrab.mX, mAbe.mX, scrab.mY, scrab.mHalf))
            {
                mSeenByScrabAt = mAbe.mFrame;
                // (what it does now is the chase, not its beat: that is learnt again after)
                mScrabBeat.erase(scrab.mId);
            }
        }
    }
}

// Whether the power to go unseen is on its way, and where a thrown rock really went.
void Bot::NoteTheRingComingAndTheRocksInTheAir()
{
    mWorld.mInvisComing = mAbe.mFrame < mRingDueBy && !mWorld.mInvisCharge && !mWorld.mInvisible;
    if (!mWorld.mRocksFlying.empty())
    {
        mFlyingSeenAt = mAbe.mFrame;
        mFlyingSeenX = mWorld.mRocksFlying[0].mX;
        mFlyingSeenY = mWorld.mRocksFlying[0].mY;
    }
    // Where a thrown rock really went, to hold against where it was to go if it misses
    if (mThrowPending && !mWorld.mRocksFlying.empty() && mThrowSeen.size() < 60)
    {
        mThrowSeen.push_back({mWorld.mRocksFlying[0].mX, mWorld.mRocksFlying[0].mY});
    }
}

} // namespace BotAe
