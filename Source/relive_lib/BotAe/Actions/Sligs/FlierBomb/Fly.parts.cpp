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

// The corner it flies to (the last is where it waits); reached, the next.
std::optional<TaskStep> FlierBombTask::FindTheNextCornerAndGoOnWhenItIsReached(Flying& fly)
{
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const bool& still = fly.mStill;
    const FlierFlight::Shot& shot = *fly.mShot;

    // (the last leg is the run in to where it waits)
    fly.mLast = mCorner >= mWay.size();
    const bool& last = fly.mLast;
    fly.mTx = last ? shot.mWaitX : mWay[mCorner].first;
    const s32& tx = fly.mTx;
    fly.mTy = last ? shot.mWaitY : mWay[mCorner].second;
    const s32& ty = fly.mTy;
    // (the last corner is where the run in begins: from rest there, so that it comes to the place slowly
    // and the right way round)
    fly.mRunIn = mCorner + 1 == mWay.size();
    const bool& runIn = fly.mRunIn;
    if (!last && std::abs(tx - bx) <= (runIn ? 5 : 10) && std::abs(ty - by) <= (runIn ? 5 : 10) && (!runIn || still))
    {
        mCorner++;
        mLegFrames = 0;
        mRunInFrames = 0;
        return TaskStep::Do(Prim::Wait(1));
    }
    return std::nullopt;
}

// On the last leg the frames of the leg are counted from the start.
std::optional<TaskStep> FlierBombTask::TimeTheRunInToTheWait(Flying& fly)
{
    const bool& last = fly.mLast;
    const bool& runIn = fly.mRunIn;

    if (last || runIn)
    {
        mLegFrames = 0;
    }
    return std::nullopt;
}

// The run in has gone on for 90 frames: it has arrived.
std::optional<TaskStep> FlierBombTask::GiveUpTheRunInAfter90Frames(Flying& fly)
{
    const bool& last = fly.mLast;

    if (last && ++mRunInFrames > 90)
    {
        // (not there after three seconds: past it, or turned round. Out and in again)
        mState = FlierStage::eFindTheWay;
        mLegFrames = 1;
        return TaskStep::Do(Prim::Wait(1));
    }
    return std::nullopt;
}

// At rest where it waits: arrived.
std::optional<TaskStep> FlierBombTask::ArriveWhereItWaits(Flying& fly)
{
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const bool& still = fly.mStill;
    const bool& last = fly.mLast;
    const s32& tx = fly.mTx;
    const s32& ty = fly.mTy;

    // (a little past it will do: it is not steered back, which would turn it round)
    if (last && still && std::abs(tx - bx) <= 6 && std::abs(ty - by) <= 3)
    {
        mState = FlierStage::eFaceTheSlig;
        mSince = 0;
        mHeld = 0;
        mHasLastSlig = false;
        return TaskStep::Do(Prim::Wait(1));
    }
    return std::nullopt;
}

// The frames the Sligs of the background have been seen for, and what each is seen to shoot at.
std::optional<TaskStep> FlierBombTask::KeepTheClockOfTheSligsOfTheBackground(Flying& fly)
{
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;

    // The Sligs of the background shoot it anywhere on their screen while they face it, unless it is wholly in
    // front of a crate (Slig::ToZShoot, Bullet::InZBulletCover). From cover it goes on into the open only while
    // none of them on that screen faces where it goes, and caught in the open by one it goes back to the cover it
    // came from. Zulag 11: "Hide from the Sligs in the background by staying in front of crates as you move to
    // the right" (the one standing at 1417,1399, the one walking 1631..1688,1420).
    mZClock++;
    for (const SligAt& sl : world.mSligs)
    {
        if (!sl.mZShoot || sl.mPossessed)
        {
            continue;
        }
        // (which way it faces, 2 while it turns: how long it keeps facing each way is its own, wherever the
        // flying Slig is)
        const s32 face = sl.mMotion == 5 ? 2 : sl.mFacingLeft ? 0 : 1;
        // (known by its screen and its floor: the Sligs have no id here, and one of the background to a floor of
        // a screen is what there is)
        ZWatch& w = mZWatch[static_cast<u32>(nav.CameraOf(sl.mX, sl.mY - 5)) * 4096u + static_cast<u32>(sl.mY & 4095)];
        if (w.mSince < 0)
        {
            w.mSince = mZClock;
            w.mFace = face;
            w.mWhole = false;
        }
        else if (w.mFace != face)
        {
            if (w.mFace < 2)
            {
                w.mHasEnd[w.mFace] = true;
                w.mEndX[w.mFace] = sl.mX;
            }
            if (w.mFace < 2 && w.mWhole && (w.mLeast[w.mFace] < 0 || mZClock - w.mSince < w.mLeast[w.mFace]))
            {
                w.mLeast[w.mFace] = mZClock - w.mSince;
            }
            w.mFace = face;
            w.mSince = mZClock;
            w.mWhole = true;
        }
    }
    return std::nullopt;
}

// Covered from the Sligs of the background, and watched by them: not yet known.
std::optional<TaskStep> FlierBombTask::NoteWhetherItIsCoveredAndWatched(Flying& fly)
{
    fly.mZCovered = false;
    fly.mZWatched = false;
    return std::nullopt;
}

// Stuck: a nudge; otherwise steered to the corner.
std::optional<TaskStep> FlierBombTask::UnstickAndSteerToTheCorner(Flying& fly)
{
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const FlierFlight::Shot& shot = *fly.mShot;
    const bool& last = fly.mLast;
    const s32& tx = fly.mTx;
    const s32& ty = fly.mTy;

    if (mUnstick > 0 && !last)
    {
        mUnstick--;
        return SteerTo(fly, std::abs(tx - bx) > 20 ? tx : bx + (shot.mFaceLeft ? -40 : 40), by);
    }
    if (last)
    {
        // (on the run in never a press the other way than it is to face: that turns it round)
        return SteerTo(fly, tx, ty, shot.mFaceLeft ? Btn::eRight : Btn::eLeft);
    }
    return SteerTo(fly, tx, ty);
    return std::nullopt;
}

} // namespace BotAe
