#include "GreeterInit.hpp"
#include "../data_conversion/relive_tlvs.hpp"

Placement::FloorRule GreeterInit::Rule()
{
    // AliveLibAE/Greeter.cpp: x = (left + right) / 2, ray 24 from the top, the floor of its scale, no snap
    Placement::FloorRule rule;
    rule.mSnapsToGrid = false;
    rule.mOriginalXFromMiddle = true;
    return rule;
}

bool GreeterInit::Result::IsHalfScale() const
{
    return mScale == relive::reliveScale::eHalf;
}

GreeterInit::Result GreeterInit::Run(const relive::Path_Greeter& tlv, Placement::Game game, const RunTime& runTime, const CollisionLineView& lines)
{
    Result result;
    result.mScale = tlv.mScale;
    const Placement::Rect rect = {tlv.mTopLeftX, tlv.mTopLeftY, tlv.mBottomRightX - tlv.mTopLeftX, tlv.mBottomRightY - tlv.mTopLeftY};
    result.mStanding = Placement::StandingOfLines(game, Rule(), result.IsHalfScale(), rect, runTime.mCameraLeft, lines);
    result.mFacingLeft = tlv.mFacing == relive::reliveXDirection::eLeft;
    return result;
}
