#include "LinePlayer.hpp"

namespace Bot {

void LinePlayer::Begin(const std::vector<LineStep>& steps)
{
    mSteps = steps;
    mIdx = 0;
    mStarted = false;
    mPending = false;
    mActive = false;
    mTimedOut = false;
    mTimedOutFact.clear();
    mTurn = 0;
    mHoldEnd = 0;
}

PilotStatus LinePlayer::StartOfTurn(const AbeState& abe, u32& bits)
{
    if (mPending)
    {
        if (mSteps[mIdx].mDrive)
        {
            mSteps[mIdx].mDrive->Start(abe);
        }
        else
        {
            mPilot.Start(mSteps[mIdx].mPrim, abe);
        }
        mPending = false;
        mActive = true;
    }
    if (mActive)
    {
        const PilotStatus status = mSteps[mIdx].mDrive ? mSteps[mIdx].mDrive->Step(abe, bits) : mPilot.Step(abe, bits);
        if (status != PilotStatus::eRunning)
        {
            mActive = false;
            bits = 0;
            return status;
        }
    }
    return PilotStatus::eRunning;
}

bool LinePlayer::NextCommand(u32& bits)
{
    const LineStep& step = mSteps[mIdx];
    if (step.mUntil)
    {
        // Wait for the fact with no buttons: it is looked at in the turn the step is reached, then each turn
        if (!mStarted)
        {
            mStarted = true;
            mHoldEnd = mTurn + step.mUntilMax;
        }
        bits = step.mUntilBits | (step.mPullsUp && mHangs ? static_cast<u32>(Btn::eUp) : 0);
        if (step.mUntil())
        {
            bits = 0;
            mIdx++;
            mStarted = false;
            return true;
        }
        if (!mTimedOut && mTurn >= mHoldEnd)
        {
            mTimedOut = true;
            mTimedOutFact = step.mUntilName;
        }
        return false;
    }
    if (!mStarted)
    {
        mStarted = true;
        if (step.mHold)
        {
            mHoldEnd = mTurn + step.mPrim.mFrames;
            bits = step.mPrim.mBits;
            return true;
        }
        mPending = true;
        return false;
    }
    if (step.mHold)
    {
        if (mTurn >= mHoldEnd)
        {
            bits = 0;
            mIdx++;
            mStarted = false;
            return true;
        }
        bits = step.mPrim.mBits;
        return false;
    }
    if (mActive || mPending)
    {
        return false;
    }
    mIdx++;
    mStarted = false;
    return true;
}

PilotStatus LinePlayer::Commands(u32& bits)
{
    for (;;)
    {
        if (mIdx >= mSteps.size())
        {
            mTurn++;
            return PilotStatus::eDone;
        }
        if (!NextCommand(bits))
        {
            break;
        }
    }
    mTurn++;
    return mTimedOut ? PilotStatus::eFailed : PilotStatus::eRunning;
}

PilotStatus LinePlayer::Turn(const AbeState& abe, u32& bits)
{
    bits = 0;
    mHangs = abe.mMove == Move::eHang;
    if (StartOfTurn(abe, bits) == PilotStatus::eFailed)
    {
        return PilotStatus::eFailed;
    }
    return Commands(bits);
}

} // namespace Bot
