#include "DrillPreview.hpp"
#include <cstdlib>

DrillMotion::Params DrillPreview::ParamsOf(const relive::Path_Drill& tlv)
{
    // The same fields the game's Drill::MakeMotion reads
    // In the editor's TLV the bottom right fields hold the rectangle's SIZE, in the game's they are the corner: the game's values are made here
    const s32 right = tlv.mTopLeftX + tlv.mBottomRightX;
    const s32 bottom = tlv.mTopLeftY + tlv.mBottomRightY;
    DrillMotion::Params params;
    params.mDirection = static_cast<DrillMotion::Direction>(tlv.mDrillDirection);
    params.mLeft = tlv.mTopLeftX;
    params.mRight = right;
    params.mBottom = bottom;
    params.mDistance = static_cast<s16>(tlv.mDrillDirection == relive::Path_Drill::DrillDirection::eDown ? bottom - tlv.mTopLeftY : right - tlv.mTopLeftX);
    params.mStartPositionBottom = tlv.mStartPositionBottom;
    params.mOnSpeed = tlv.mOnSpeed;
    params.mOffSpeed = tlv.mOffSpeed;
    params.mOnMinPause = tlv.mOnMinPauseTime;
    params.mOnMaxPause = tlv.mOnMaxPauseTime;
    params.mOffMinPause = tlv.mOffMinPauseTime;
    params.mOffMaxPause = tlv.mOffMaxPauseTime;
    params.mUseSwitch = tlv.mDrillBehavior == relive::Path_Drill::DrillBehavior::eToggle || tlv.mDrillBehavior == relive::Path_Drill::DrillBehavior::eUse;
    params.mToggle = tlv.mDrillBehavior == relive::Path_Drill::DrillBehavior::eUse;
    params.mStartOff = !tlv.mStartStateOn;
    return params;
}

static double FromRaw(s32 raw)
{
    return raw / 65536.0;
}

DrillPreview::Result DrillPreview::Compute(const relive::Path_Drill& tlv, bool switchOn, Pause pause, int frames)
{
    const DrillMotion::Params params = ParamsOf(tlv);
    DrillMotion drill(params, switchOn);
    Result result;
    result.mUsesSwitch = params.mUseSwitch;
    result.mPauseMin = params.mOnMinPause;
    result.mPauseMax = params.mOnMaxPause;
    result.mX0 = FromRaw(drill.PosXRawAt(0));
    result.mY0 = FromRaw(drill.PosYRawAt(0));
    const s32 farOffset = static_cast<s32>(static_cast<u32>(params.mDistance) << 16);
    result.mX1 = FromRaw(drill.PosXRawAt(farOffset));
    result.mY1 = FromRaw(drill.PosYRawAt(farOffset));

    std::vector<int> starts;
    std::vector<int> parks;
    for (int frame = 1; frame <= frames; frame++)
    {
        const DrillMotion::Events events = drill.Step(frame, switchOn);
        if (events.mStartedStroke)
        {
            starts.push_back(frame);
        }
        if (events.mParked)
        {
            parks.push_back(frame);
            const int pauseFrames = pause == Pause::eMinimum ? events.mPauseMin : events.mPauseMax;
            result.mPauseUsed = pauseFrames;
            result.mPauseMin = events.mPauseMin;
            result.mPauseMax = events.mPauseMax;
            drill.SetOffTimer(frame + pauseFrames);
            if (events.mSetSwitch)
            {
                // A drill that uses its switch as a toggle writes it when it parks, and so reads its own write
                switchOn = events.mSwitchValue;
                result.mWritesSwitch = true;
            }
        }
        Sample sample;
        sample.mX = FromRaw(drill.PosXRaw());
        sample.mY = FromRaw(drill.PosYRaw());
        sample.mMoving = drill.Moving();
        result.mSamples.push_back(sample);
    }
    if (!starts.empty())
    {
        result.mFirstStart = starts.front();
    }
    if (starts.size() >= 3)
    {
        result.mPeriodFrames = starts[starts.size() - 1] - starts[starts.size() - 2];
    }
    else if (starts.size() == 2)
    {
        result.mPeriodFrames = starts[1] - starts[0];
    }
    if (!starts.empty() && !parks.empty())
    {
        result.mStrokeFrames = parks.front() - starts.front();
        if (starts.size() >= 2)
        {
            result.mPauseFrames = starts[1] - parks.front();
        }
    }
    return result;
}
