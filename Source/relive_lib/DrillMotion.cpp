#include "DrillMotion.hpp"

s32 DrillMotion::SpeedRaw(s32 tlvSpeed)
{
    if (tlvSpeed == 250)
    {
        // juicy OWI hack to allow 0.2 speed by setting the value 250 in the tlv data
        return static_cast<s32>(0.2 * 0x10000);
    }
    return static_cast<s32>(static_cast<u32>(tlvSpeed) << 16);
}

DrillMotion::DrillMotion(const Params& params, bool switchOnAtStart)
    : mParams(params)
{
    mToggleStartOn = switchOnAtStart && params.mStartOff;
    mInitialSpeedRaw = SpeedRaw(params.mOnSpeed);
    mCurrentSpeedRaw = mInitialSpeedRaw;
    mOffSpeedRaw = SpeedRaw(params.mOffSpeed);

    switch (params.mDirection)
    {
        case Direction::eLeft:
            mAdjustedX = params.mRight - 12;
            break;
        default:
            mAdjustedX = params.mLeft + 12;
            break;
    }
    mAdjustedY = params.mBottom;
    mOffsetRaw = params.mStartPositionBottom ? 0 : static_cast<s32>(static_cast<u32>(params.mDistance) << 16);
    // The constructor sets the state going when the drill starts on, then puts it back to the start of its cycle
    mState = State::eRestartCycle;
}

s32 DrillMotion::PosXRaw() const
{
    return PosXRawAt(mOffsetRaw);
}

s32 DrillMotion::PosXRawAt(s32 offsetRaw) const
{
    const s32 base = static_cast<s32>(static_cast<u32>(mAdjustedX) << 16);
    switch (mParams.mDirection)
    {
        case Direction::eRight:
            return static_cast<s32>(static_cast<u32>(base) + static_cast<u32>(offsetRaw));
        case Direction::eLeft:
            return static_cast<s32>(static_cast<u32>(base) - static_cast<u32>(offsetRaw));
        default:
            return base;
    }
}

s32 DrillMotion::PosYRaw() const
{
    return PosYRawAt(mOffsetRaw);
}

s32 DrillMotion::PosYRawAt(s32 offsetRaw) const
{
    const s32 base = static_cast<s32>(static_cast<u32>(mAdjustedY) << 16);
    if (mParams.mDirection == Direction::eDown)
    {
        return static_cast<s32>(static_cast<u32>(base) - static_cast<u32>(offsetRaw));
    }
    return base;
}

void DrillMotion::ResetOffsetIfMoving()
{
    if (mState != State::eRestartCycle)
    {
        mOffsetRaw = mParams.mStartPositionBottom ? 0 : static_cast<s32>(static_cast<u32>(mParams.mDistance) << 16);
    }
}

DrillMotion::Events DrillMotion::Step(s32 frame, bool switchOn)
{
    Events events;
    switch (mState)
    {
        case State::eRestartCycle:
        {
            const bool expired = frame > mOffTimer;
            if (expired || mParams.mToggle)
            {
                if (StartsOnSwitch(switchOn))
                {
                    mState = State::eGoingDown;
                    mSpeedChange = false;
                    mCurrentSpeedRaw = mInitialSpeedRaw;
                    events.mStartedStroke = true;
                    return events;
                }
            }

            if (mParams.mUseSwitch && !mParams.mToggle && (mOffSpeedRaw >> 16) > 0 && expired)
            {
                mState = State::eGoingDown;
                mSpeedChange = true;
                mCurrentSpeedRaw = mOffSpeedRaw;
                events.mStartedStroke = true;
                events.mStartedOnOffSpeed = true;
            }
            break;
        }

        case State::eGoingDown:
            mOffsetRaw = static_cast<s32>(static_cast<u32>(mOffsetRaw) - static_cast<u32>(mCurrentSpeedRaw));
            if (mOffsetRaw <= 0)
            {
                mState = State::eGoingUp;
                events.mTurned = true;
            }
            break;

        case State::eGoingUp:
            mOffsetRaw = static_cast<s32>(static_cast<u32>(mCurrentSpeedRaw) + static_cast<u32>(mOffsetRaw));
            if (mOffsetRaw >= static_cast<s32>(static_cast<u32>(mParams.mDistance) << 16))
            {
                mState = State::eRestartCycle;
                events.mParked = true;
                events.mPauseMin = mSpeedChange ? mParams.mOffMinPause : mParams.mOnMinPause;
                events.mPauseMax = mSpeedChange ? mParams.mOffMaxPause : mParams.mOnMaxPause;
                if (mParams.mToggle)
                {
                    events.mSetSwitch = true;
                    events.mSwitchValue = !mParams.mStartOff;
                }
            }
            break;
    }
    return events;
}

s32 DrillMotion::StrokeSpeedRaw(bool switchOn) const
{
    if (mState != State::eRestartCycle)
    {
        return mCurrentSpeedRaw;
    }
    return StartsOnSwitch(switchOn) ? mInitialSpeedRaw : mOffSpeedRaw;
}

bool DrillMotion::WillStart(bool switchOn) const
{
    if (StartsOnSwitch(switchOn))
    {
        return true;
    }
    return !mParams.mToggle && (mOffSpeedRaw >> 16) > 0;
}

s32 DrillMotion::PauseLeft(s32 frame) const
{
    if (mParams.mToggle || frame > mOffTimer)
    {
        return 0;
    }
    return mOffTimer - frame + 1;
}
