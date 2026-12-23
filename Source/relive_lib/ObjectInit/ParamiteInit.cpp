#include "ParamiteInit.hpp"
#include "../data_conversion/relive_tlvs.hpp"

Placement::FloorRule ParamiteInit::Rule(Placement::Game game, bool patrol, bool slightlyHigher)
{
    // AE and AO
    Placement::FloorRule rule;
    // AE: x = left + 12, a spawn "slightly higher" starts 20 above the top, the ray 24, then MapFollowMe(true): x on the grid. AO: x = left, ray 24, no snap.
    // One that comes in on a web (not patrol) starts in the air with no floor.
    const bool ae = game == Placement::Game::eAe;
    rule.mRayLength = 24;
    rule.mSnapsToGrid = ae;
    rule.mOriginalXOffset = ae ? 12 : 0;
    rule.mFloorOptional = !patrol;
    if (ae && slightlyHigher)
    {
        rule.mRayStartDy = -20;
        rule.mNoFloorDy = -20;
    }
    return rule;
}

bool ParamiteInit::Result::IsHalfScale() const
{
    return mScale == relive::reliveScale::eHalf;
}

ParamiteInit::Result ParamiteInit::Run(const relive::Path_Paramite& tlv, Placement::Game game, const RunTime& runTime, const CollisionLineView& lines)
{
    Result result;
    result.mScale = tlv.mScale;
    const Placement::Rect rect = {tlv.mTopLeftX, tlv.mTopLeftY, tlv.mBottomRightX - tlv.mTopLeftX, tlv.mBottomRightY - tlv.mTopLeftY};
    result.mStanding = Placement::StandingOfLines(game, Rule(game, tlv.mEntranceType == relive::Path_Paramite::EntranceType::ePatrol, tlv.mEntranceType == relive::Path_Paramite::EntranceType::eSlightlyHigherSpawnSurpriseWeb), result.IsHalfScale(), rect, runTime.mCameraLeft, lines);
    return result;
}
