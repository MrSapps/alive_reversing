#include "LinePlayer.hpp"

namespace BotAe {

void LinePlayer::Begin(const std::vector<LineStep>& steps)
{
    mSteps = steps;
    mIdx = 0;
    mStarted = false;
    mPending = false;
    mActive = false;
    mTurn = 0;
    mHoldEnd = 0;
}

PilotStatus LinePlayer::StartOfTurn(const AbeState& abe, u32& bits)
{
    if (mPending)
    {
        mPilot.Start(mSteps[mIdx].mPrim, abe);
        mPending = false;
        mActive = true;
    }
    if (mActive)
    {
        const PilotStatus status = mPilot.Step(abe, bits);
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
    return PilotStatus::eRunning;
}

PilotStatus LinePlayer::Turn(const AbeState& abe, u32& bits)
{
    bits = 0;
    if (StartOfTurn(abe, bits) == PilotStatus::eFailed)
    {
        return PilotStatus::eFailed;
    }
    return Commands(bits);
}

} // namespace BotAe
