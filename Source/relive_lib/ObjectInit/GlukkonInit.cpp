#include "GlukkonInit.hpp"
#include "../data_conversion/relive_tlvs.hpp"

Placement::FloorRule GlukkonInit::Rule(bool spawnSwitchSet, bool spawnFacingLeft, bool spawnFacingRight)
{
    // AliveLibAE/Glukkon.cpp Init: x = (left + right) / 2, ray 79 from the top, the floor of its scale, no snap. One that waits for a switch to spawn starts a grid to the left or the right.
    Placement::FloorRule rule;
    rule.mRayLength = 79;
    rule.mSnapsToGrid = false;
    rule.mOriginalXFromMiddle = true;
    if (spawnSwitchSet)
    {
        if (spawnFacingLeft)
        {
            rule.mOriginalXShift = -25;
        }
        else if (spawnFacingRight)
        {
            rule.mOriginalXShift = 25;
        }
    }
    return rule;
}

bool GlukkonInit::Result::IsHalfScale() const
{
    return mScale == relive::reliveScale::eHalf;
}

GlukkonInit::Result GlukkonInit::Run(const relive::Path_Glukkon& tlv, Placement::Game game, const RunTime& runTime, const CollisionLineView& lines)
{
    Result result;
    result.mScale = tlv.mScale;
    const bool left = tlv.mSpawnType == relive::Path_Glukkon::SpawnType::eFacingLeft;
    const bool right = tlv.mSpawnType == relive::Path_Glukkon::SpawnType::eFacingRight;
    const Placement::Rect rect = {tlv.mTopLeftX, tlv.mTopLeftY, tlv.mBottomRightX - tlv.mTopLeftX, tlv.mBottomRightY - tlv.mTopLeftY};
    result.mStanding = Placement::StandingOfLines(game, Rule(tlv.mSpawnSwitchId.IsSet(), left, right), result.IsHalfScale(), rect, runTime.mCameraLeft, lines);
    result.mWaitsToSpawn = tlv.mSpawnSwitchId.IsSet();
    result.mFacingLeft = tlv.mFacing == relive::Path_Glukkon::Facing::eLeft;
    if (result.mWaitsToSpawn)
    {
        if (left)
        {
            result.mFacingLeft = false;
        }
        else if (right)
        {
            result.mFacingLeft = true;
        }
    }
    return result;
}
