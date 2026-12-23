#include "SligInit.hpp"
#include "../data_conversion/relive_tlvs.hpp"

Placement::FloorRule SligInit::Rule()
{
    Placement::FloorRule rule;
    rule.mRayLength = 24;
    rule.mFloorByScale = true;
    rule.mSnapsToGrid = true;
    return rule;
}

bool SligInit::Result::IsHalfScale() const
{
    return mScale == relive::reliveScale::eHalf;
}

SligInit::Result SligInit::Run(const relive::Path_Slig& tlv, Placement::Game game, const RunTime& runTime, const CollisionLineView& lines)
{
    Result result;
    result.mScale = tlv.mScale;
    const Placement::Rect rect = {tlv.mTopLeftX, tlv.mTopLeftY, tlv.mBottomRightX - tlv.mTopLeftX, tlv.mBottomRightY - tlv.mTopLeftY};
    result.mStanding = Placement::StandingOfLines(game, Rule(), result.IsHalfScale(), rect, runTime.mCameraLeft, lines);
    result.mFacingLeft = tlv.mFacing == relive::reliveXDirection::eLeft;
    result.mAsleep = tlv.mStartState == relive::Path_Slig::StartState::Sleeping && !(tlv.mTlvSpecificMeaning && tlv.mStayAwake);
    return result;
}
