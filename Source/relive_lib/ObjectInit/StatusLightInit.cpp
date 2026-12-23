#include "StatusLightInit.hpp"
#include "../data_conversion/relive_tlvs.hpp"

Placement::FloorRule StatusLightInit::Rule(bool ignoreGrid)
{
    // AliveLibAE/StatusLight.cpp: x = (left + right) / 2, y = (top + bottom) / 2. Unless it ignores the grid: x is put on the grid, then the ray 56 * scale long from (x, y), and if it hits,
    // y = the hit - 56 * scale (the light is that high above the floor).
    Placement::FloorRule rule;
    if (ignoreGrid)
    {
        rule.mFixedOffset = true;
        rule.mFixedXMiddle = true;
        rule.mFixedYMiddle = true;
        return rule;
    }
    rule.mSnapBeforeRay = true;
    rule.mOriginalXFromMiddle = true;
    rule.mRayStartFromMiddleY = true;
    rule.mYAboveFloor = 56;
    rule.mRayLength = 56;
    rule.mFloorOptional = true;
    return rule;
}

bool StatusLightInit::Result::IsHalfScale() const
{
    return mScale == relive::reliveScale::eHalf;
}

StatusLightInit::Result StatusLightInit::Run(const relive::Path_StatusLight& tlv, Placement::Game game, const RunTime& runTime, const CollisionLineView& lines)
{
    Result result;
    result.mScale = tlv.mScale;
    const Placement::Rect rect = {tlv.mTopLeftX, tlv.mTopLeftY, tlv.mBottomRightX - tlv.mTopLeftX, tlv.mBottomRightY - tlv.mTopLeftY};
    result.mStanding = Placement::StandingOfLines(game, Rule(tlv.mIgnoreGridSnapping), result.IsHalfScale(), rect, runTime.mCameraLeft, lines);
    return result;
}
