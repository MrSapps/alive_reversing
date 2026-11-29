#include "SlurgInit.hpp"
#include "../data_conversion/relive_tlvs.hpp"

Placement::FloorRule SlurgInit::Rule()
{
    // AliveLibAE/Slurg.cpp: x = (left + right) / 2, ray 24 from the top, the floor of its scale, no snap
    Placement::FloorRule rule;
    rule.mSnapsToGrid = false;
    rule.mOriginalXFromMiddle = true;
    return rule;
}

bool SlurgInit::Result::IsHalfScale() const
{
    return mScale == relive::reliveScale::eHalf;
}

SlurgInit::Result SlurgInit::Run(const relive::Path_Slurg& tlv, Placement::Game game, const RunTime& runTime, const CollisionLineView& lines)
{
    Result result;
    result.mScale = tlv.mScale;
    const Placement::Rect rect = {tlv.mTopLeftX, tlv.mTopLeftY, tlv.mBottomRightX - tlv.mTopLeftX, tlv.mBottomRightY - tlv.mTopLeftY};
    result.mStanding = Placement::StandingOfLines(game, Rule(), result.IsHalfScale(), rect, runTime.mCameraLeft, lines);
    return result;
}
