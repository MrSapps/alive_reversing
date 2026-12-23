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

namespace Bot {

// One that hangs still is thrown at from beside it, or passed.
std::optional<TaskStep> FlierBombTask::HangForTheOtherFlyingSligThatHangsStill(Flying& fly)
{
    const FlierAt*& foe = fly.mFoe;

    TaskStep hangStep;
    if (FoeHangStep(fly, *foe, hangStep))
    {
        return hangStep;
    }
    return std::nullopt;
}

// Zulag 2 (AE, saving them): the patrol over the cage, which #2005's flying Slig on its way to #2002 is not to bomb
// out of turn.
std::optional<TaskStep> FlierBombTask::NoteWhetherItIsZulagTwosCagePatrol(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const FlierAt*& foe = fly.mFoe;

    // (AE, saving them, Zulag 2: the one by #13000, to be got before the cage by #2005's kept on from there)
    fly.mCagePatrolFoe = mOnToSecond && mSpawner == 2005 && bot.IsAe() && bot.SavesMudokons() && world.mBrewery && nav.Input().mZulag2 &&
                               foe->mX >= 2050 && foe->mX <= 2650 && foe->mY >= 250 && foe->mY <= 460;
    return std::nullopt;
}

// In reach of the other with its back turned: the grenade is thrown; otherwise the way is found anew.
std::optional<TaskStep> FlierBombTask::ThrowAtTheOtherWhereTheGrenadeMeetsIt(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const FlownAt& flown = *fly.mFlown;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const FlierAt*& foe = fly.mFoe;
    const bool& cagePatrolFoe = fly.mCagePatrolFoe;

    const s32 throwFrom = cagePatrolFoe ? 80 : bot.IsAe() && bot.SavesMudokons() && world.mBrewery && !nav.Input().mZulag2 ? 76 : kFoeThrowFrom;
    if (flown.mCanThrow && flown.mFacingLeft == (foe->mX < bx))
    {
        for (s32 t = 3; t <= 18; t++)
        {
            s32 gx = 0;
            s32 gy = 0;
            FlierFlight::GrenadeAt(bx, by, flown.mFacingLeft, t, gx, gy);
            const s32 fx = foe->mX + foe->mVelX * t / 256;
            const s32 fy = foe->mY + foe->mVelY * t / 256;
            if (std::abs(gx - fx) <= 16 && gy >= fy - 22 && gy <= fy + 8 && std::abs(fx - bx) >= throwFrom)
            {
                mFoeThrown++;
                mFoeWatchEntity = foe->mEntity;
                mFoeWatchX = foe->mX;
                mFoeWatchY = foe->mY;
                mFoeWatchAt = static_cast<s32>(bot.Abe().mFrame);
                mFoeSaid = 3;
                mFoeThrowAt = static_cast<s32>(bot.Abe().mFrame);
                mFoeThrowX = bx;
                mFoeThrowY = by;
                bot.Log("another flying Slig at " + std::to_string(foe->mX) + "," + std::to_string(foe->mY) + ": a grenade from " + std::to_string(bx) + "," + std::to_string(by) + " to meet it in " + std::to_string(t) + " frames");
                return TaskStep::Do(Prim::Wait(1, Btn::eThrow));
            }
        }
    }
    // (the way to the lock is found anew when it is gone)
    mState = FlierStage::eFindTheWay;
    mLegFrames = 0;
    return std::nullopt;
}

// It is coming: a place to wait that is safe.
std::optional<TaskStep> FlierBombTask::BackOffRoundToComeOntoTheOthersScreenFromBehind(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const FlierAt*& foe = fly.mFoe;
    const bool& behind = fly.mBehind;

    // In front of it, and it is not coming at him (then it is waited for with a grenade, at about its
    // height): back off its screen, and round to come onto it from behind where it was
    const bool coming = (foe->mVelX > 0) == (bx > foe->mX) && foe->mVelX != 0;
    if (!behind && !coming && mHasSafe && (!FireRulesApplyTo(mLever != 0 || mLeverAfter != 0, mFromSpawner, mOrb != 0) ? !(bot.SavesMudokons() && std::abs(mSafeX - bx) + std::abs(mSafeY - by) <= 12) : !bot.SavesMudokons()))
    {
        if (mFoeSaid != 4)
        {
            mFoeSaid = 4;
            bot.Log("another flying Slig at " + std::to_string(foe->mX) + "," + std::to_string(foe->mY) + " facing " + (foe->mFacingLeft ? "left" : "right") + ": in front of it at " + std::to_string(bx) + "," + std::to_string(by) + ", back to " + std::to_string(mSafeX) + "," + std::to_string(mSafeY));
        }
        mFoeX = foe->mX;
        mFoeLeft = foe->mFacingLeft;
        mFoeRound = true;
        mFoeRoundFrames = 0;
        return SteerTo(fly, mSafeX, mSafeY);
    }
    return std::nullopt;
}

// What is done about the other flying Slig, said once.
std::optional<TaskStep> FlierBombTask::SayWhatIsDone(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const FlierAt*& foe = fly.mFoe;
    const bool& behind = fly.mBehind;

    if (mFoeSaid != 2)
    {
        mFoeSaid = 2;
        bot.Log("another flying Slig at " + std::to_string(foe->mX) + "," + std::to_string(foe->mY) + (behind ? ": no way behind it, staying at " : ": coming at him, waited for at ") + std::to_string(bx) + "," + std::to_string(by));
    }
    return std::nullopt;
}

// At rest and turned away from it: turned.
std::optional<TaskStep> FlierBombTask::TurnToTheOther(Flying& fly)
{
    const FlownAt& flown = *fly.mFlown;
    const s32& bx = fly.mBx;
    const bool& still = fly.mStill;
    const FlierAt*& foe = fly.mFoe;
    const u32& towards = fly.mTowards;

    // (where it is, about the other's height if that is a way off, and facing it)
    if (still && flown.mMotion == 0 && flown.mFacingLeft != (foe->mX < bx) && std::abs(foe->mX - bx) > 30)
    {
        return TaskStep::Do(Prim::Wait(1, towards));
    }
    return std::nullopt;
}

// The cage patrol: waited at; otherwise steered past.
std::optional<TaskStep> FlierBombTask::StayAtTheCagePatrolOrSteerPast(Flying& fly)
{
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const FlierAt*& foe = fly.mFoe;
    const bool& cagePatrolFoe = fly.mCagePatrolFoe;

    // (the one by #13000 from where it is, not gone down to its height: from 2572,305 a grenade comes down on it at 2470,358,
    // from 343 it falls past, and it got this one there, z2/runs/f55_s1)
    if (cagePatrolFoe)
    {
        return SteerTo(fly, bx, by);
    }
    return SteerTo(fly, bx, std::abs(foe->mX - bx) >= 45 ? foe->mY - 15 : by);
    return std::nullopt;
}

} // namespace Bot
