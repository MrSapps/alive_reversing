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

// Where it throws from, across.
std::optional<TaskStep> FlierBombTask::FindWhereItThrowsFrom(Flying& fly)
{
    const FlierFlight::Shot& shot = *fly.mShot;

    // Up (or down) to where it throws from, and thrown the moment it is there
    // (when it can: not in the frames it ends its climb in, when the game takes no notice of the button)
    fly.mFromX = shot.mX + (shot.mFaceLeft ? -mNearer : mNearer) + mAimShift;
    return std::nullopt;
}

// In the lock's box and at rest: it says Hi, and then the code back to it.
std::optional<TaskStep> FlierBombTask::SayHiAndTheCodeAtTheLock(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const FlownAt& flown = *fly.mFlown;
    const std::map<u32, std::vector<s32>>::const_iterator& code = fly.mCode;
    const Entity*& lock = fly.mLock;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const bool& still = fly.mStill;
    const FlierFlight::Shot& shot = *fly.mShot;

    if (lock)
    {
        // In its box and at rest: it says "Hi", and then the code back to it
        const bool in = bx >= lock->mX1 + 6 && bx <= lock->mX2 - 6 && by >= lock->mY1 + 2 && by <= lock->mY2 - 2;
        if (in && std::abs(shot.mX - bx) <= 25 && std::abs(shot.mY - by) <= 12)
        {
            if (lock->mState != mLockState)
            {
                mLockState = lock->mState;
                bot.Log("SligLock#" + std::to_string(mLock) + ": state " + std::to_string(lock->mState) + ", the flying Slig at " + std::to_string(bx) + "," + std::to_string(by));
            }
            mSince = 0;
            const u32 say = SligLockTask::Say(lock->mState, code->second, still && flown.mMotion == 0, mHi, mSaid);
            return TaskStep::Do(Prim::Wait(2, say));
        }
        if (++mSince > 300)
        {
            mShot++;
            mState = FlierStage::eFindTheWay;
            mLegFrames = 0;
            return TaskStep::Do(Prim::Wait(1));
        }
        return SteerTo(fly, shot.mX, shot.mY);
    }
    return std::nullopt;
}

// Under the orb, within its blast: burst; with another flying Slig about, the chant is held until it is in the blast.
std::optional<TaskStep> FlierBombTask::BurstUnderTheOrb(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const FlownAt& flown = *fly.mFlown;
    const Entity*& orb = fly.mOrb;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const FlierFlight::Shot& shot = *fly.mShot;

    if (orb)
    {
        // (there, within its blast: burst)
        // (AE, saving them, the Barracks: another flying Slig about, the chant held until it will be in the blast,
        // and it dies with the orb. (A flying Slig chanted out of only gibs, FlyingSlig::BlowUp: no AirExplosion, and the orb
        // zaps only for Abe's own chant, so this chant does not burst the orb; a grenade does, above.) The Barracks' path 14: burst under orb #5001 with the one of 1186..1551 left, it shot every
        // Mudokon led onto its screen for portal #5002. "Release another flying Slig. Blow him and yourself up.")
        if (std::abs(shot.mX - bx) <= 20 && std::abs(shot.mY - by) <= 20 && bot.IsAe() && bot.SavesMudokons() && world.mBarracks && mBurstWait < 450)
        {
            const FlierAt* other = nullptr;
            for (const FlierAt& f : world.mFliers)
            {
                if (f.mHalf == flown.mHalf && (std::abs(f.mX - bx) > 20 || std::abs(f.mY - by) > 20) && std::abs(f.mX - bx) < 400 && std::abs(f.mY - by) < 200)
                {
                    other = &f;
                }
            }
            if (other)
            {
                const s32 fx = other->mX + other->mVelX * 21 / 256;
                const s32 fy = other->mY + other->mVelY * 21 / 256;
                const bool inBlast = std::abs(fx - bx) <= 50 && fy - (by - 5) >= -50 && fy - (by - 5) <= 25 && std::abs(other->mX - bx) <= 110;
                if (!inBlast)
                {
                    if (mBurstWait++ == 0)
                    {
                        bot.Log("at " + std::to_string(bx) + "," + std::to_string(by) + ": the chant held until the other flying Slig at " + std::to_string(other->mX) + "," + std::to_string(other->mY) + " will be in the blast");
                    }
                    return SteerTo(fly, shot.mX, shot.mY);
                }
                bot.Log("the other flying Slig at " + std::to_string(other->mX) + "," + std::to_string(other->mY) + " going " + std::to_string(other->mVelX) + "," + std::to_string(other->mVelY) + " will be in the blast: the chant");
            }
        }
        if (std::abs(shot.mX - bx) <= 20 && std::abs(shot.mY - by) <= 20)
        {
            bot.Log("at " + std::to_string(bx) + "," + std::to_string(by) + ": bursting the flying Slig by SecurityOrb#" + std::to_string(mOrb) + " at " + std::to_string(orb->mX1) + "," + std::to_string(orb->mY1));
            mPhase = 3;
            mLastHeld = 0;
            return TaskStep::Do(Prim::Wait(1, Btn::eChant));
        }
        if (++mSince > 300)
        {
            mShot++;
            mState = FlierStage::eFindTheWay;
            mLegFrames = 0;
            return TaskStep::Do(Prim::Wait(1));
        }
        return SteerTo(fly, shot.mX, shot.mY);
    }
    return std::nullopt;
}

// At rest at the lever: the action button, turned the right way.
std::optional<TaskStep> FlierBombTask::PullTheLever(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const FlownAt& flown = *fly.mFlown;
    const Entity*& lever = fly.mLever;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const bool& still = fly.mStill;
    const FlierFlight::Shot& shot = *fly.mShot;
    const s32& fromX = fly.mFromX;

    if (lever)
    {
        // (action, at rest: the game looks for a lever only then)
        if (std::abs(fromX - bx) <= 6 && std::abs(shot.mY - by) <= 6 && still && flown.mMotion == 0 && flown.mFacingLeft == shot.mFaceLeft)
        {
            bot.Log("at " + std::to_string(bx) + "," + std::to_string(by) + " (motion " + std::to_string(flown.mMotion) + ", facing " + (flown.mFacingLeft ? "left" : "right") + "): action, for Lever#" + std::to_string(mLever) + " at " + std::to_string(lever->CentreX()) + "," + std::to_string(lever->mY2 - 4));
            mState = FlierStage::eBackToTheWait;
            mSince = 0;
            return TaskStep::Do(Prim::Wait(1, Btn::eAction));
        }
        // (turned the other way, or past it: out and in again)
        if (++mSince > 90 || (still && flown.mMotion == 0 && flown.mFacingLeft != shot.mFaceLeft))
        {
            mState = FlierStage::eFindTheWay;
            mLegFrames = 0;
            return TaskStep::Do(Prim::Wait(1));
        }
        // (never a press the other way than it faces: that turns it round, and a lever is only pulled
        // facing it)
        return SteerTo(fly, fromX, shot.mY, shot.mFaceLeft ? Btn::eRight : Btn::eLeft);
    }
    return std::nullopt;
}

} // namespace BotAe
