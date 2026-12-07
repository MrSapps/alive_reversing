#include "WorkWheelInit.hpp"
#include "../data_conversion/relive_tlvs.hpp"

Placement::FloorRule WorkWheelInit::Rule()
{
    // AliveLibAE/WorkWheel.cpp: x = (left + right) / 2, ray 24 from the top that also hits ceilings and walls; with no hit y = top + 20 * scale
    Placement::FloorRule rule;
    rule.mSnapsToGrid = false;
    rule.mOriginalXFromMiddle = true;
    rule.mFloorCeilingOrWalls = true;
    rule.mNoFloorDy = 20;
    rule.mNoFloorDyScaled = true;
    rule.mFloorOptional = true;
    return rule;
}

bool WorkWheelInit::Result::IsHalfScale() const
{
    return mScale == relive::reliveScale::eHalf;
}

WorkWheelInit::Result WorkWheelInit::Run(const relive::Path_WorkWheel& tlv, Placement::Game game, const RunTime& runTime, const CollisionLineView& lines)
{
    Result result;
    result.mScale = tlv.mScale;
    const Placement::Rect rect = {tlv.mTopLeftX, tlv.mTopLeftY, tlv.mBottomRightX - tlv.mTopLeftX, tlv.mBottomRightY - tlv.mTopLeftY};
    result.mStanding = Placement::StandingOfLines(game, Rule(), result.IsHalfScale(), rect, runTime.mCameraLeft, lines);
    return result;
}
