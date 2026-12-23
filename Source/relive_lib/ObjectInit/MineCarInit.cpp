#include "MineCarInit.hpp"
#include "../data_conversion/relive_tlvs.hpp"

Placement::FloorRule MineCarInit::Rule()
{
    // AliveLibAE/MineCar.cpp: x = left put on the grid (MapFollowMe(true)) BEFORE the ray, ray 24 from the top, the floor of its scale
    Placement::FloorRule rule;
    rule.mSnapBeforeRay = true;
    return rule;
}

bool MineCarInit::Result::IsHalfScale() const
{
    return mScale == relive::reliveScale::eHalf;
}

MineCarInit::Result MineCarInit::Run(const relive::Path_MineCar& tlv, Placement::Game game, const RunTime& runTime, const CollisionLineView& lines)
{
    Result result;
    result.mScale = tlv.mScale;
    const Placement::Rect rect = {tlv.mTopLeftX, tlv.mTopLeftY, tlv.mBottomRightX - tlv.mTopLeftX, tlv.mBottomRightY - tlv.mTopLeftY};
    result.mStanding = Placement::StandingOfLines(game, Rule(), result.IsHalfScale(), rect, runTime.mCameraLeft, lines);
    return result;
}
