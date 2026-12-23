#include "Oracle.hpp"
#include "../MudokonCounts.hpp"
#include "../../BaseMap.hpp"
#include "../../logger.hpp"
#include "../../GameObjects/BaseAliveGameObject.hpp"
#include "../../../AliveLibAE/Input.hpp"
#include "../../data_conversion/relive_tlvs.hpp"
#include <cstdlib>

namespace BotAe {

void Oracle::BeginRun(s32 fromOffset)
{
    mTry.mFromChain = fromOffset;
    mTry.mTurns = 0;
    mTry.mHaveLastFrame = false;
    mTry.mLine = LineProgress();
    mTry.mButtons.clear();
    if (mRec.mOn)
    {
        mRec.mHashes.clear();
        mRec.mStates.clear();
    }
    mPhase = Phase::eRun;
}

// The nearest of the things that hurt, to him (what killed him, as far as a look tells), and the step of the line he was in
void Oracle::NoteStop(StopKind kind)
{
    Answer::Stop stop;
    stop.mStart = mTry.mStart;
    stop.mKind = kind;
    stop.mFrame = mTry.mFromChain + mTry.mTurns;
    stop.mPrim = mTry.mLine.mBegun ? mTry.mPlayer.Index() : -1;
    s32 best = 0x7fffffff;
    BaseAliveGameObject* pAbe = sControlledCharacter;
    for (s32 i = 0; i < gBaseAliveGameObjects->Size() && pAbe; i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (!pObj || pObj == pAbe || pObj->GetDead() || !DangerousType(pObj->Type()))
        {
            continue;
        }
        const s32 d = std::abs(FP_GetExponent(pObj->mXPos) - FP_GetExponent(pAbe->mXPos)) + std::abs(FP_GetExponent(pObj->mYPos) - FP_GetExponent(pAbe->mYPos));
        if (d < best)
        {
            best = d;
            stop.mBy = pObj->Type();
            stop.mById = pObj->mBaseGameObjectId;
        }
    }
    mAnswer.mStops.push_back(stop);
}

// The chosen start played again from the ask's world ended. The middle of a run of passing starts is not itself tried (only the ends
// and the coarse starts are), so a start that fails here was inferred, not asked: it is marked as failed and the choice is made again.
// One that was tried and passed and now fails is a real difference between a try and its replay.
void Oracle::EndRecording(BaseMap& map, bool pass, StopKind kind)
{
    if (!pass)
    {
        if (mSearch.WasTriedPassing(mTry.mStart))
        {
            mCount.mPredictionDiffs++;
            LOG_ERROR("[oracle] the chosen start %d passed, and played again it did not (stop %d at frame %d)", mTry.mStart, static_cast<s32>(kind), mTry.mFromChain + mTry.mTurns);
        }
        else
        {
            mCount.mInferredFails++;
        }
        mSearch.Result(mTry.mStart, false);
        mRec.mOn = false;
        Finish(map);
        return;
    }
    mAnswer.mHashes = mRec.mHashes;
    mAnswer.mButtons = mTry.mButtons;
    StartRestore(map, true, true);
}

void Oracle::EndTry(BaseMap& map, bool pass, StopKind kind)
{
    Input().mAutomationInput = 0;
    if (!pass)
    {
        NoteStop(kind);
    }
    if (mRec.mOn)
    {
        EndRecording(map, pass, kind);
        return;
    }
    mSearch.Result(mTry.mStart, pass);
    mCount.mTries++;
    mState.mTries++;
    if (!mAsk.mStarts.mAll && Alike(mAnswer.mStops, mState.mTries, mAsk.mGiveUpAlike))
    {
        mState.mGaveUp = true;
    }
    mPhase = Phase::eTryStart;
}

// Whether Abe is hurt or dead, or a Mudokon killed or lost: the try ends. True when it did.
bool Oracle::StopsFor(BaseMap& map, const AbeState& abe)
{
    const MudokonCounts counts = MudokonCounts::Read();
    const StopKind kind = Judge(abe.mValid, abe.mMove == Move::eDead, abe.mHealthFp, mBase.mHealth, counts.mKilled, mBase.mKilled);
    if (kind != StopKind::eNone)
    {
        EndTry(map, false, kind);
        return true;
    }
    // A Mudokon of the path gone or killed: each one that is not there any more is a rescued one, or it is lost
    if (mAsk.mWatchMudokons && abe.mCamera == mBase.mCamera && counts.mLive + (counts.mRescued - mBase.mRescued) < mBase.mMudokons)
    {
        EndTry(map, false, StopKind::eMudokonGone);
        return true;
    }
    return false;
}

// One turn of the line, from the start on: its buttons. False when the try ended in it.
bool Oracle::LineTurn(BaseMap& map, const AbeState& abe, u32& bits)
{
    LineProgress& line = mTry.mLine;
    if (!line.mBegun)
    {
        line.mBegun = true;
        // The world standing at this start is where the next start from here goes on
        if (!mRec.mOn && mTry.mFromChain + mTry.mTurns == mTry.mStart && mTry.mStart != mChain.mStart && Checkpoint::CanSave(map))
        {
            mChain.mCheckpoint.Save(map);
            mChain.mStart = mTry.mStart;
            mChain.mHash = StateHash::Compute(map, false).mTotalNoAnimOrder;
        }
        mTry.mPlayer.Begin(mAsk.mLine);
    }
    const PilotStatus status = mTry.mPlayer.Turn(abe, bits);
    line.mTurns++;
    StopKind stop = status == PilotStatus::eFailed ? StopKind::ePilotFailed : StopKind::eNone;
    line.mEndTurn = !line.mOver && status == PilotStatus::eDone ? line.mTurns : line.mEndTurn;
    line.mOver = line.mOver || status == PilotStatus::eDone;
    if (!line.mGoalDone && GoalHolds(abe, line.mOver))
    {
        line.mGoalDone = true;
        line.mGoalTurn = line.mTurns;
    }
    if (stop == StopKind::eNone && line.mOver && !line.mGoalDone && line.mTurns - line.mEndTurn >= mAsk.mSettle)
    {
        stop = StopKind::eGoalNotReached;
    }
    if (stop == StopKind::eNone && line.mGoalDone && line.mOver && line.mTurns - line.mGoalTurn >= mAsk.mSafeAfter)
    {
        EndTry(map, true, StopKind::eNone);
        return false;
    }
    stop = stop == StopKind::eNone && line.mTurns > mAsk.mHorizon ? StopKind::eHorizon : stop;
    if (stop != StopKind::eNone)
    {
        EndTry(map, false, stop);
        return false;
    }
    return true;
}

void Oracle::RunTurn(BaseMap& map)
{
    if (mTry.mHaveLastFrame && sGnFrame == mTry.mLastFrame)
    {
        return;
    }
    mTry.mHaveLastFrame = true;
    mTry.mLastFrame = sGnFrame;
    const AbeState abe = GameView::ReadAbe(map);
    if (mRec.mOn)
    {
        StateHash h = StateHash::Compute(map, true);
        mRec.mHashes.push_back(h.mTotalNoAnimOrder);
        mRec.mStates.push_back(std::move(h));
    }
    if (StopsFor(map, abe))
    {
        return;
    }
    u32 bits = 0;
    if (mTry.mFromChain + mTry.mTurns >= mTry.mStart && !LineTurn(map, abe, bits))
    {
        return;
    }
    mTry.mButtons.push_back(bits);
    Input().mAutomationInput = bits;
    mTry.mTurns++;
    mCount.mFrames++;
}

} // namespace BotAe
