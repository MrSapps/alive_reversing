#include "ScrabInit.hpp"
#include "../data_conversion/relive_tlvs.hpp"

Placement::FloorRule ScrabInit::Rule(s32 spawnShift)
{
    // AE: AliveLibAE/Scrab.cpp (the constructor) and OnFloor: x = left + 12, ray 30 down from the top, floor by scale. AO: AliveLibAO/Scrab.cpp the same.
    // x is put on the grid when the floor is found (ToStand ends with MapFollowMe): a Scrab that falls keeps its x.
    Placement::FloorRule rule;
    rule.mRayLength = 30;
    rule.mSnapsToGrid = true;
    rule.mSnapOnlyWithFloor = true;
    rule.mOriginalXOffset = 12;
    rule.mOriginalXShift = spawnShift;
    return rule;
}

bool ScrabInit::Result::IsHalfScale() const
{
    return mScale == relive::reliveScale::eHalf;
}

ScrabInit::Result ScrabInit::Run(const relive::Path_Scrab& tlv, Placement::Game game, const RunTime& runTime, const CollisionLineView& lines)
{
    Result result;
    result.mScale = tlv.mScale;
    // A grid is 13 at half scale, 25 at full (Grid.cpp ScaleToGridSize)
    const s32 grid = result.IsHalfScale() ? 13 : 25;
    const s32 shift = runTime.mSpawnDirection == SpawnDirection::eLeft ? -grid : runTime.mSpawnDirection == SpawnDirection::eRight ? grid : 0;
    const Placement::Rect rect = {tlv.mTopLeftX, tlv.mTopLeftY, tlv.mBottomRightX - tlv.mTopLeftX, tlv.mBottomRightY - tlv.mTopLeftY};
    result.mStanding = Placement::StandingOfLines(game, Rule(shift), result.IsHalfScale(), rect, runTime.mCameraLeft, lines);
    return result;
}
