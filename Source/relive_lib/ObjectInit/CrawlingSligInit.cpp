#include "CrawlingSligInit.hpp"
#include "../data_conversion/relive_tlvs.hpp"

Placement::FloorRule CrawlingSligInit::Rule()
{
    // AliveLibAE/CrawlingSlig.cpp: x = (left + right) / 2, ray 37 from the top, the floor of its scale, no snap
    Placement::FloorRule rule;
    rule.mRayLength = 37;
    rule.mSnapsToGrid = false;
    rule.mOriginalXFromMiddle = true;
    return rule;
}

bool CrawlingSligInit::Result::IsHalfScale() const
{
    return mScale == relive::reliveScale::eHalf;
}

CrawlingSligInit::Result CrawlingSligInit::Run(const relive::Path_CrawlingSlig& tlv, Placement::Game game, const RunTime& runTime, const CollisionLineView& lines)
{
    Result result;
    result.mScale = tlv.mScale;
    const Placement::Rect rect = {tlv.mTopLeftX, tlv.mTopLeftY, tlv.mBottomRightX - tlv.mTopLeftX, tlv.mBottomRightY - tlv.mTopLeftY};
    result.mStanding = Placement::StandingOfLines(game, Rule(), result.IsHalfScale(), rect, runTime.mCameraLeft, lines);
    return result;
}
