#include "FleechInit.hpp"
#include "../data_conversion/relive_tlvs.hpp"

Placement::FloorRule FleechInit::Rule()
{
    // AliveLibAE/Fleech.cpp Init: x = left, ray 24 from the top, the floor of its scale, then MapFollowMe(true): x on the grid
    Placement::FloorRule rule;
    return rule;
}

bool FleechInit::IsPlaced(bool hanging)
{
    return !hanging;
}

bool FleechInit::Result::IsHalfScale() const
{
    return mScale == relive::reliveScale::eHalf;
}

FleechInit::Result FleechInit::Run(const relive::Path_Fleech& tlv, Placement::Game game, const RunTime& runTime, const CollisionLineView& lines)
{
    Result result;
    result.mScale = tlv.mScale;
    const Placement::Rect rect = {tlv.mTopLeftX, tlv.mTopLeftY, tlv.mBottomRightX - tlv.mTopLeftX, tlv.mBottomRightY - tlv.mTopLeftY};
    result.mStanding = Placement::StandingOfLines(game, Rule(), result.IsHalfScale(), rect, runTime.mCameraLeft, lines);
    result.mFacingLeft = tlv.mFacing == relive::reliveXDirection::eLeft;
    return result;
}
