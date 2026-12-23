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

// Which way along its track the first flying Slig goes (kept while it waits at an end of it).
void Bot::FollowTheWayAFlyingSligGoes()
{
    // The way a flying Slig goes along its track (kept while it waits at an end of it)
    if (mWorld.mFliers.empty())
    {
        mFlierDir = 0;
        mFlierAt = -1;
    }
    else
    {
        s32 at = 0;
        s32 total = 0;
        if (TrackAt(mKnow->mNav.Input(), mWorld.mFliers[0].mX, mWorld.mFliers[0].mY, at, total))
        {
            if (mFlierAt >= 0 && at != mFlierAt)
            {
                mFlierDir = at > mFlierAt ? 1 : -1;
            }
            mFlierAt = at;
        }
    }
}

// Where the Sligs walk, as it shows: the beats.
void Bot::LearnWhereTheSligsWalk()
{
    // Where the Sligs walk, as it shows
    for (const SligAt& slig : mWorld.mSligs)
    {
        if (slig.mAsleep || slig.mPossessed)
        {
            continue;
        }
        bool known = false;
        for (SligBeat& beat : mBeats)
        {
            if (beat.mHalf == slig.mHalf && std::abs(beat.mY - slig.mY) <= 45 && slig.mX >= beat.mMinX - 60 && slig.mX <= beat.mMaxX + 60)
            {
                beat.mMinX = std::min(beat.mMinX, slig.mX);
                beat.mMaxX = std::max(beat.mMaxX, slig.mX);
                known = true;
                break;
            }
        }
        if (!known)
        {
            mBeats.push_back({slig.mY, slig.mHalf, slig.mX, slig.mX});
        }
    }
}

// The beat of a Slig the map gives none for is handed to what plans, as walked.
void Bot::HandOnWhatWasLearnedOfTheBeats()
{
    // (and handed to what plans: the beat of one the map gives none, as walked)
    for (SligAt& slig : mWorld.mSligs)
    {
        s32 lo = 0;
        s32 hi = 0;
        slig.mLearnedMin = 0;
        slig.mLearnedMax = 0;
        if (!slig.mAsleep && !slig.mPossessed && BeatOf(slig, lo, hi))
        {
            slig.mLearnedMin = lo;
            slig.mLearnedMax = hi;
        }
    }
}

// Looking ahead, hurt is as good as dead: the try is over (unless the hit was gone for).
void Bot::CountBeingHurtAsDyingWhileLookingAhead()
{
    // Looking ahead, hurt is as good as dead: the try is over
    if (mAuto && LookNow() && mState == BotState::eRunning && mAbe.mValid)
    {
        if (mLastHealthFp > 0 && mAbe.mHealthFp > 0 && mAbe.mHealthFp < mLastHealthFp)
        {
            mLastHurtFrame = mAbe.mFrame;
            // (a hit a task went for is no failed try: the first only)
            const bool expected = HitExpected(mAbe.mFrame, mHitExpectedUntil);
            if (!expected && !mTolerant && !mProfile.mHurtOk && !mCheckpoints.empty())
            {
                mTryFailed = true;
                mPilotActive = false;
                mBits = 0;
            }
        }
        mLastHealthFp = mAbe.mHealthFp;
    }
}

// A try that goes about it another way (every step sneaked, or run) is started.
void Bot::StartThePendingTry()
{
    if (mPilotPending)
    {
        // A try that goes about it another way: every step of it sneaked, or run
        if (mPendingPrim.mKind == Prim::Kind::eMoveTo && !mPendingPrim.mSlide && mPendingPrim.mRunUp == 0 && mPendingPrim.mGait != Gait::eRoll)
        {
            if (mVary == Lookahead::Way::eQuiet)
            {
                mPendingPrim.mGait = Gait::eSneak;
            }
            else if (mVary == Lookahead::Way::eFast)
            {
                mPendingPrim.mGait = Gait::eRun;
            }
        }
        mPilot.Start(Keen(mPendingPrim), mAbe);
        mPilotPending = false;
        mPilotActive = true;
    }
}

} // namespace BotAe
