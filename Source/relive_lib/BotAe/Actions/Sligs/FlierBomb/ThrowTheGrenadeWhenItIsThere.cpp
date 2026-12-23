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

// At the height and the place, facing the right way: thrown, once the Slig is where it will be when it comes down.
std::optional<TaskStep> FlierBombTask::ThrowTheGrenadeWhenItIsThere(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const FlownAt& flown = *fly.mFlown;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const Domain::FlierTarget*& target = fly.mTarget;
    const SligAt*& live = fly.mLive;
    const FlierFlight::Shot& shot = *fly.mShot;
    const s32& fuse = fly.mFuse;
    const s32& fromX = fly.mFromX;

    // (and only as the Slig will be where it comes down: one that walks a beat is waited for. Zulag 11's at 1662,
    // thrown at as soon as he was there, was never under the grenade.)
    // (or a little under it, once it has got no nearer to it: something over it keeps it from there. The
    // Barracks' path 1, to throw from 2040,472 at the Slig of 1937, held at 484 for 15,000 frames and again.)
    const bool atHeight = std::abs(shot.mY - by) <= 3 || (mStallsAt >= 1 && mStallShot == mShot && by > shot.mY && by - shot.mY <= 16);
    if (std::abs(fromX - bx) <= 4 && atHeight && flown.mFacingLeft == shot.mFaceLeft && flown.mCanThrow && mAimWaits < 600)
    {
        const s32 landX = shot.mLandX + bx - shot.mX;
        const SligAt* live = nullptr;
        for (const SligAt& sl : world.mSligs)
        {
            if (!sl.mPossessed && std::abs(sl.mY - target->mFloorY) <= 30 && std::abs(sl.mX - target->mX) <= 250 && (!live || std::abs(sl.mX - landX) < std::abs(live->mX - landX)))
            {
                live = &sl;
            }
        }
        if (live)
        {
            const s32 ahead = live->mX + (live->mMotion == 2 ? (live->mFacingLeft ? -1 : 1) * fuse * 12 / 5 : 0);
            if (std::abs(ahead - landX) > 15)
            {
                if (mAimWaits++ == 0)
                {
                    bot.Log("at " + std::to_string(bx) + "," + std::to_string(by) + ": waiting for Slig#" + std::to_string(mTarget) + " to come under " + std::to_string(landX));
                }
                // (one stood still a while somewhere else: over to where it stands, the grenade thrown as from the
                // place planned. Zulag 11's at 1762, stood there as the grenade came down at 1660.)
                // (not into the sight of another Slig level with it: there, the one on the ledge at 1688,1420. With
                // none, the grenade is thrown where planned, and a miss has it thrown at where its Slig stood.)
                bool watched = false;
                const s32 newX = bx + live->mX - landX;
                for (const SligAt& sl : world.mSligs)
                {
                    watched = watched || (&sl != live && !sl.mPossessed && !sl.mAsleep && sl.mHalf == flown.mHalf && by <= sl.mY + FlierFlight::kLevelUnder + 20 && by >= sl.mY - FlierFlight::kLevelOver - 20 &&
                                          std::abs(sl.mX - newX) < 375);
                    // (nor out from in front of its crate with a Slig of the background on the screen)
                    watched = watched || (!sl.mPossessed && !sl.mAsleep && sl.mZShoot && nav.CameraOf(sl.mX, sl.mY - 5) == nav.CameraOf(bx, by));
                }
                if (!watched && live->mMotion == 0 && mAimWaits % 90 == 0 && std::abs(mAimShift + live->mX - landX) <= 160)
                {
                    mAimShift += live->mX - landX;
                    bot.Log("Slig#" + std::to_string(mTarget) + " stands at " + std::to_string(live->mX) + ": the throw moved by " + std::to_string(mAimShift));
                }
                return SteerTo(fly, fromX, shot.mY);
            }
        }
    }
    if (std::abs(fromX - bx) <= 4 && atHeight && flown.mFacingLeft == shot.mFaceLeft && flown.mCanThrow)
    {
        mAimWaits = 0;
        bot.Log("at " + std::to_string(bx) + "," + std::to_string(by) + ": a grenade for Slig#" + std::to_string(mTarget) + ", to come down at " + std::to_string(shot.mLandX + bx - shot.mX) + " in " + std::to_string(fuse) + " frames");
        mState = FlierStage::eBackToTheWait;
        mSince = 0;
        return TaskStep::Do(Prim::Wait(1, Btn::eThrow));
    }
    if (++mSince > 90)
    {
        mState = FlierStage::eFindTheWay;
        mLegFrames = 0;
    }
    return SteerTo(fly, fromX, shot.mY);
    return std::nullopt;
}

} // namespace BotAe
