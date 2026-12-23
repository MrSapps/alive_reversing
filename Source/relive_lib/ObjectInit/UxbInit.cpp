#include "UxbInit.hpp"
#include "../data_conversion/relive_tlvs.hpp"

Placement::FloorRule UxbInit::Rule(Placement::Game game)
{
    // AE: the middle of the top; AO: left + 12, 24 below the top
    Placement::FloorRule rule;
    // AE: x = (left + right) / 2, y = top, ray 24 down at x from the top, no snap.
    // AO: x = left + 12, y = top + 24 (it stays there with no floor), the same ray.
    const bool ae = game == Placement::Game::eAe;
    rule.mSnapsToGrid = false;
    rule.mOriginalXFromMiddle = ae;
    rule.mOriginalXOffset = ae ? 0 : 12;
    rule.mNoFloorDy = ae ? 0 : 24;
    rule.mFloorOptional = !ae;
    return rule;
}

bool UxbInit::Result::IsHalfScale() const
{
    return mScale == relive::reliveScale::eHalf;
}

UxbInit::Result UxbInit::Run(const relive::Path_UXB& tlv, Placement::Game game, const RunTime& runTime, const CollisionLineView& lines)
{
    Result result;
    result.mScale = tlv.mScale;
    const Placement::Rect rect = {tlv.mTopLeftX, tlv.mTopLeftY, tlv.mBottomRightX - tlv.mTopLeftX, tlv.mBottomRightY - tlv.mTopLeftY};
    result.mStanding = Placement::StandingOfLines(game, Rule(game), result.IsHalfScale(), rect, runTime.mCameraLeft, lines);
    return result;
}
