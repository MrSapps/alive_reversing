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

// The Barracks' path 14 (AE, saving them): the lever 70's moving bomb parked at the end of its track: a grenade at it
// from the corridor under the block.
std::optional<TaskStep> FlierBombTask::BombTheParkedBombsInTheBarracksPathFourteen(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const Entity*& spawner = fly.mSpawner;
    const FlownAt& flown = *fly.mFlown;
    const Entity*& lever = fly.mLever;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const Domain::FlierTarget*& target = fly.mTarget;

    // (AE, saving them, the Barracks' path 14, Secret 20: lever 70 lets the moving bomb of 424,369 out of its pocket by the slam
    // door of 500..524,340 (sw70: no grenade gets in before), and it goes at 6 a frame up to 313, along to 607, down to 377, on
    // through the gap of 625..675,340..400 to 700, down and along the floor to the Mudokons. Up the column of 606 after the
    // pull the flying Slig met it there 79 frames on, s20/runs/m14_s2. So first, at its top speed, through that gap ahead of
    // it to 742,357 at the right of its screen, and a grenade at it head on as it comes along 377 (a grenade goes off on what
    // it touches that can blow up, Grenade::OnCollision_InstantExplode, and its blast takes a moving bomb, MovingBomb::
    // VTakeDamage). Kept on its screen: off the screen shown, a grenade does not go off.)
    // (then the moving bomb of sw76, parked at the end of its track at 1673,459 over the floor the Mudokons are led along to
    // the bird portal of 1713: left alive it is made again at 974,314 when Abe's screen takes it in, and with 76 on it comes
    // straight down the column of 975 and blew up by him at 962,480, i15_s2. A grenade at it from the corridor under the
    // block of 1625..1675,380..400 (from over that block it comes down on the block): thrown from 1565,416 (from 1571,397 it hit the side of that block at 389) it comes down by
    // it at 1652..1678 or meets it, 90 and more off the flying Slig, and over 100 off the Mudokons of 1775..1824.)
    if (lever && spawner->mKind == EntityKind::eFlier && bot.IsAe() && bot.SavesMudokons() && world.mBarracks && nav.Input().mPath == 14 &&
        mInterceptFrames >= 400 && mPhase75 == 0 && mParkKill < 2 && world.Switch(lever->mSwitch) == 0)
    {
        // (and first the one of sw75 parked at the end of its track at 1348,464 under the block of 1325..1350,340..420: Abe
        // walks the floor under it to 1512 and it took him at 1312, i15_s2. From 1225,395 a grenade comes down by it at 1320..
        // 1347 or meets it, under that block's foot at 420, 95 and more off the flying Slig.)
        struct ParkedBomb final
        {
            s32 mX;
            s32 mY;
            s32 mThrowX;
            s32 mThrowY;
            s32 mFromX;
            s32 mToX;
        };
        static constexpr ParkedBomb kParked[2] = {{1348, 464, 1225, 395, 1100, 1300}, {1673, 459, 1565, 416, 1480, 1640}};
        const ParkedBomb& target = kParked[mParkTarget];
        const RockAt* parked = nullptr;
        for (const RockAt& m : world.mAeMovingBombs)
        {
            if (m.mMotion == 0 && !m.mHalf && std::abs(m.mX - target.mX) <= 15 && std::abs(m.mY - target.mY) <= 15)
            {
                parked = &m;
            }
        }
        if (mParkKill == 1)
        {
            mParkKillFrames++;
            if ((!parked && mParkKillFrames > 10) || mParkKillFrames > 90)
            {
                // (AE, saving them: a bomb looked for and not seen gone is not gone on from: the grenade that did not get it, bounced
                // off what was short of it (1573,414: 1585,400, 1623,397, back to 1609,427 in b14_s2t), is thrown again from a place
                // the arc clears, up to three throws, as one that missed is not thrown from twice.)
                if (FlierFlight::ThrowAgain(parked != nullptr, mParkTries))
                {
                    bot.Log("the parked moving bomb at " + std::to_string(target.mX) + "," + std::to_string(target.mY) + " still there after the grenade from " + std::to_string(mParkThrowX) + "," + std::to_string(mParkThrowY) + ": thrown at again from a place that clears");
                    mParkMissed.push_back({mParkThrowX, mParkThrowY});
                    mParkTries++;
                    mParkKill = 0;
                    mParkKillFrames = 0;
                    mParkFacing = 0;
                    return TaskStep::Do(Prim::Wait(1));
                }
                bot.Log("the parked moving bomb at " + std::to_string(target.mX) + "," + std::to_string(target.mY) + (parked ? " still there after the grenade" : " gone") + ": on for the lever");
                mParkTarget++;
                mParkMissed.clear();
                mParkTries = 0;
                mParkKill = mParkTarget >= 2 ? 2 : 0;
                mParkKillFrames = 0;
                mParkFacing = 0;
                mState = FlierStage::eFindTheWay;
                mLegFrames = 0;
                mWay.clear();
                mCorner = 0;
            }
            return TaskStep::Do(Prim::Wait(1));
        }
        if (parked && bx >= target.mFromX && bx <= target.mToX && by >= 330 && by <= 470)
        {
            // (the usual place, or where a grenade comes down by the bomb with its arc clear of the lines, and not where one missed from)
            const auto arcClear = [&](s32 x, s32 y)
            {
                s32 gx = 0;
                s32 gy = 0;
                return ClearTo(fly, x, y, false, 18, gx, gy);
            };
            s32 kThrowX = target.mThrowX;
            s32 kThrowY = target.mThrowY;
            if (bot.SavesMudokons())
            {
                FlierFlight::ParkedBombSpot(target.mThrowX, target.mThrowY, parked->mX, parked->mY, mParkMissed, mParkTries, arcClear, kThrowX, kThrowY);
            }
            if (mParkKillFrames == 0)
            {
                bot.Log("the moving bomb parked at " + std::to_string(parked->mX) + "," + std::to_string(parked->mY) + ": a grenade at it from " + std::to_string(kThrowX) + "," + std::to_string(kThrowY) + " first");
            }
            mParkKillFrames++;
            // (AE, saving them: or wherever the grenade comes down by the bomb, not only from the spot steered to: it came to rest
            // 11 right of it and hung there 300 frames, the only way nearer left being the one stripped below, nec/f_m5)
            const bool slow = std::abs(flown.mVelX100) <= 60 && std::abs(flown.mVelY100) <= 60;
            const bool missedFrom = bot.SavesMudokons() && FlierFlight::NearMissed(mParkMissed, bx, by);
            const bool there = slow && !missedFrom && ((std::abs(bx - kThrowX) <= 8 && std::abs(by - kThrowY) <= 6) || (bot.SavesMudokons() && FlierFlight::GrenadeComesDownBy(bx, by, false, 18, parked->mX, parked->mY, 20, 20) && arcClear(bx, by)));
            mParkFacing = flown.mFacingLeft ? 0 : mParkFacing + 1;
            if (there && mParkFacing >= 3)
            {
                s32 gx = 0;
                s32 gy = 0;
                FlierFlight::GrenadeAt(bx, by, false, 18, gx, gy);
                bot.Log("a grenade at the parked moving bomb from " + std::to_string(bx) + "," + std::to_string(by) + ", down by " + std::to_string(gx) + "," + std::to_string(gy) + (arcClear(bx, by) ? "" : " (the arc meets a line)"));
                mParkKill = 1;
                mParkKillFrames = 0;
                mParkThrowX = bx;
                mParkThrowY = by;
                return TaskStep::Do(Prim::Wait(1, Btn::eThrow));
            }
            // (there facing left, turned by a press of left on the way: a tap of right turns it, 1569,415 in i15_s2)
            if (there && flown.mFacingLeft && (mParkKillFrames % 12) == 0)
            {
                return TaskStep::Do(Prim::Wait(1, Btn::eRight));
            }
            if (there)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            if (mParkKillFrames > 300)
            {
                bot.Log("not at the place for a grenade at the parked moving bomb: on for the lever");
                mParkTarget++;
                mParkKill = mParkTarget >= 2 ? 2 : 0;
                mParkKillFrames = 0;
                mParkFacing = 0;
            }
            else
            {
                s32 velX = flown.mVelX100;
                s32 velY = flown.mVelY100;
                FlierFlight::Step(velX, velY, mLastHeld);
                mLastHeld = FlierFlight::Steer(flown.mX100 + velX, flown.mY100 + velY, velX, velY, kThrowX, kThrowY);
                // (never pressing left near it: pressed left it turns)
                if (std::abs(bx - kThrowX) <= 12 && std::abs(by - kThrowY) <= 20 && (mLastHeld & Btn::eLeft) != 0)
                {
                    mLastHeld &= ~static_cast<u32>(Btn::eLeft);
                }
                return TaskStep::Do(Prim::Wait(1, mLastHeld));
            }
        }
    }
    return std::nullopt;
}

} // namespace BotAe
