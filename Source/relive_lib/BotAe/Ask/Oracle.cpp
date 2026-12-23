#include "Oracle.hpp"
#include "../MudokonCounts.hpp"
#include "../../BaseMap.hpp"
#include "../../logger.hpp"
#include "../../GameObjects/BaseGameObject.hpp"
#include "../../../AliveLibAE/Input.hpp"
#include "../../data_conversion/relive_tlvs.hpp"
#include <cstdio>

namespace BotAe {

std::string Oracle::ReportLine() const
{
    char buf[256] = {};
    snprintf(buf, sizeof(buf), "oracle asks=%u tries=%u restores=%u restore_diffs=%u prediction_diffs=%u cant_ask=%u over_budget=%u frames=%llu watchdog=%u inferred_fails=%u", mCount.mAsks, mCount.mTries, mCount.mRestores, mCount.mRestoreDiffs, mCount.mPredictionDiffs, mCount.mCantAsk, mCount.mOverBudget,
             static_cast<unsigned long long>(mCount.mFrames), mCount.mWatchdog, mCount.mInferredFails);
    return buf;
}

void Oracle::Begin(BaseMap& map, const Ask& ask)
{
    mAnswer = Answer();
    mAsk = ask;
    mCount.mAsks++;
    mBase.mT0 = std::chrono::steady_clock::now();
    mPhase = Phase::eDone;
    if (mAsk.mLine.empty() || mAsk.mStarts.mLast < mAsk.mStarts.mFirst)
    {
        mAnswer.mVerdict = Verdict::eNoWay;
        return;
    }
    const s32 reason = Checkpoint::CantSaveReason(map);
    if (reason != 0)
    {
        mAnswer.mVerdict = Verdict::eCantAsk;
        mAnswer.mCantAskReason = reason;
        mCount.mCantAsk++;
        return;
    }
    mBase.mCheckpoint.Save(map);
    mBase.mFrame = sGnFrame;
    const AbeState abe = GameView::ReadAbe(map);
    const MudokonCounts counts = MudokonCounts::Read();
    mBase.mHealth = abe.mHealthFp;
    mBase.mCamera = abe.mCamera;
    mBase.mKilled = counts.mKilled;
    mBase.mRescued = counts.mRescued;
    mBase.mMudokons = counts.mLive;
    mBase.mHash = StateHash::Compute(map, false).mTotalNoAnimOrder;
    mSearch.Begin(mAsk.mStarts.mFirst, mAsk.mStarts.mLast, mAsk.mStarts.mStep, mAsk.mStarts.mCoarse, mAsk.mStarts.mAll);
    mChain.mStart = -1;
    mState = AskState();
    mState.mWorldAtBase = true;
    mWatch.mPhaseTurns = 0;
    mRec.mOn = false;
    mPhase = Phase::eTryStart;
    // This turn is the first of the first try: the world is as saved
    Step(map, true);
}

void Oracle::StartRestore(BaseMap& map, bool toBase, bool final)
{
    mState.mToBase = toBase;
    mState.mFinalRestore = final;
    Input().mAutomationInput = 0;
    (toBase ? mBase.mCheckpoint : mChain.mCheckpoint).Load(map);
    mPhase = Phase::eRestoring;
}

void Oracle::Finish(BaseMap& map)
{
    mAnswer.mTried = mSearch.Tried();
    const s32 chosen = mSearch.Chosen();
    if (chosen < 0)
    {
        mAnswer.mVerdict = mState.mOverBudget ? Verdict::eOverBudget : Verdict::eNoWay;
        mCount.mOverBudget += mState.mOverBudget ? 1 : 0;
        StartRestore(map, true, true);
        return;
    }
    // The chosen start once more from the ask's world, with the hash of each frame kept (and the buttons)
    mAnswer.mVerdict = Verdict::ePass;
    mAnswer.mStart = chosen;
    mAnswer.mRunLen = mSearch.ChosenRun(&mAnswer.mRunCoarse);
    mTry.mStart = chosen;
    mRec.mOn = true;
    StartRestore(map, true, false);
}

void Oracle::PlayTurn(BaseMap& map, bool betweenFrames)
{
    if (!betweenFrames || (mTry.mHaveLastFrame && sGnFrame == mTry.mLastFrame))
    {
        return;
    }
    mTry.mHaveLastFrame = true;
    mTry.mLastFrame = sGnFrame;
    const std::size_t i = static_cast<std::size_t>(mPlay.mIdx);
    if (i < mAnswer.mHashes.size())
    {
        const StateHash now = StateHash::Compute(map, true);
        if (now.mTotalNoAnimOrder != mAnswer.mHashes[i])
        {
            mCount.mPredictionDiffs++;
            LOG_ERROR("[oracle] frame %zu of the chosen start %d played for real is not what the try saw: %s", i, mAnswer.mStart, mRec.mStates[i].Differences(now, {}).c_str());
            Input().mAutomationInput = 0;
            mPhase = Phase::eDone;
            return;
        }
    }
    if (i >= mAnswer.mButtons.size())
    {
        Input().mAutomationInput = 0;
        mPhase = Phase::eDone;
        return;
    }
    Input().mAutomationInput = mAnswer.mButtons[i];
    mPlay.mNow = true;
    mPlay.mBits = mAnswer.mButtons[i];
    mPlay.mIdx++;
    mCount.mFrames++;
}

// A try that goes on for ever, or a restore that never comes back, is let go. True when it was (the turn is over).
bool Oracle::Watchdog(BaseMap& map)
{
    if (mPhase != mWatch.mPhaseSeen)
    {
        mWatch.mPhaseSeen = mPhase;
        mWatch.mPhaseTurns = 0;
        return false;
    }
    if (!Active())
    {
        return false;
    }
    mWatch.mPhaseTurns++;
    if (mWatch.mPhaseTurns % 2000 == 0)
    {
        LOG_ERROR("[oracle] phase %d for %d turns at frame %u, start %d, base frame %u", static_cast<s32>(mPhase), mWatch.mPhaseTurns, sGnFrame, mTry.mStart, mBase.mFrame);
    }
    // (a try is a few hundred frames, a restore some 50 turns: far past that, the game is not going on)
    const s32 limit = mPhase == Phase::eRestoring ? 3000 : 30 * mAsk.mHorizon + 5000;
    if (mWatch.mPhaseTurns <= limit)
    {
        return false;
    }
    mCount.mWatchdog++;
    LOG_ERROR("[oracle] phase %d for %d turns at frame %u, start %d: let go", static_cast<s32>(mPhase), mWatch.mPhaseTurns, sGnFrame, mTry.mStart);
    Input().mAutomationInput = 0;
    mAnswer.mVerdict = Verdict::eCantAsk;
    mAnswer.mCantAskReason = 9;
    if (mPhase == Phase::eRestoring)
    {
        // The world is not coming back: nothing more is asked
        mWatch.mBroken = true;
        mPhase = Phase::eDone;
        return true;
    }
    mRec.mOn = false;
    mAsk.mPlay = false;
    StartRestore(map, true, true);
    return true;
}

void Oracle::StepTryStart(BaseMap& map, bool betweenFrames)
{
    if (!betweenFrames)
    {
        return;
    }
    s32 start = -1;
    if (mState.mTries >= mAsk.mMaxTries && !mState.mGaveUp)
    {
        mState.mOverBudget = true;
    }
    else if (!mState.mGaveUp)
    {
        start = mSearch.Next();
    }
    if (start < 0)
    {
        Finish(map);
        return;
    }
    mTry.mStart = start;
    mRec.mOn = false;
    if (mState.mWorldAtBase)
    {
        mState.mWorldAtBase = false;
        BeginRun(0);
        RunTurn(map);
        return;
    }
    StartRestore(map, !(mChain.mStart >= 0 && mChain.mStart <= start), false);
}

void Oracle::StepRestoring(BaseMap& map, bool betweenFrames)
{
    Checkpoint& ck = mState.mToBase ? mBase.mCheckpoint : mChain.mCheckpoint;
    if (ck.Loading(map, betweenFrames))
    {
        return;
    }
    mCount.mRestores++;
    if (StateHash::Compute(map, false).mTotalNoAnimOrder != (mState.mToBase ? mBase.mHash : mChain.mHash))
    {
        mCount.mRestoreDiffs++;
        LOG_ERROR("[oracle] the restored world is not the one saved (%s checkpoint, frame %u)", mState.mToBase ? "base" : "chain", sGnFrame);
    }
    if (!mState.mFinalRestore)
    {
        BeginRun(mState.mToBase ? 0 : mChain.mStart);
        RunTurn(map);
        return;
    }
    mAnswer.mWallUs = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - mBase.mT0).count();
    mRec.mOn = false;
    if (mAsk.mPlay && mAnswer.mVerdict == Verdict::ePass)
    {
        mPlay.mIdx = 0;
        mTry.mHaveLastFrame = false;
        mPhase = Phase::ePlay;
        // This turn is the first of the play: the world is the one the try began from
        PlayTurn(map, true);
        return;
    }
    mPhase = Phase::eDone;
}

void Oracle::Step(BaseMap& map, bool betweenFrames)
{
    if (Watchdog(map))
    {
        return;
    }
    switch (mPhase)
    {
        case Phase::eIdle:
        case Phase::eDone:
        case Phase::eRecordStart:
            return;
        case Phase::eTryStart:
            StepTryStart(map, betweenFrames);
            return;
        case Phase::eRestoring:
            StepRestoring(map, betweenFrames);
            return;
        case Phase::eRun:
            if (betweenFrames)
            {
                RunTurn(map);
            }
            return;
        case Phase::ePlay:
            PlayTurn(map, betweenFrames);
            return;
    }
}

} // namespace BotAe
