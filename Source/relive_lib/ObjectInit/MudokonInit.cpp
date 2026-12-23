#include "MudokonInit.hpp"
#include "../data_conversion/relive_tlvs.hpp"

Placement::FloorRule MudokonInit::RuleAe(bool chiselOrSitScrub, bool wiredOrSick)
{
    Placement::FloorRule rule;
    rule.mDiagonalRay = true;
    rule.mOriginalXFromMiddle = true;
    rule.mSnapsToGrid = chiselOrSitScrub && !wiredOrSick;
    return rule;
}

Placement::FloorRule MudokonInit::RuleAo(AoKind kind, bool scrubJob, bool setTrue)
{
    Placement::FloorRule rule;
    rule.mDiagonalRay = true;
    rule.mWallsOrFloor = true;
    rule.mOriginalXFromMiddle = true;
    rule.mSnapsToGrid = kind == AoKind::eMudokon && scrubJob;
    rule.mOriginalXShift = kind == AoKind::eRingMudokon && setTrue ? 8 : 0;
    return rule;
}

bool MudokonInit::Result::IsHalfScale() const
{
    return mScale == relive::reliveScale::eHalf;
}

static Placement::Rect RectOf(const relive::Path_TLV& tlv)
{
    return {tlv.mTopLeftX, tlv.mTopLeftY, tlv.mBottomRightX - tlv.mTopLeftX, tlv.mBottomRightY - tlv.mTopLeftY};
}

MudokonInit::Result MudokonInit::RunAe(const relive::Path_Mudokon& tlv, const RunTime& runTime, const CollisionLineView& lines)
{
    Result result;
    result.mScale = tlv.mScale;
    const bool chiselOrSit = tlv.mJob == relive::Path_Mudokon::MudJobs::eChisle || tlv.mJob == relive::Path_Mudokon::MudJobs::eSitScrub;
    const bool wiredOrSick = tlv.mEmotion == relive::Path_Mudokon::Mud_TLV_Emotion::eWired || tlv.mEmotion == relive::Path_Mudokon::Mud_TLV_Emotion::eSick;
    const Placement::FloorRule rule = RuleAe(chiselOrSit, wiredOrSick);
    result.mSnapsToGrid = rule.mSnapsToGrid;
    result.mStanding = Placement::StandingOfLines(Placement::Game::eAe, rule, result.IsHalfScale(), RectOf(tlv), runTime.mCameraLeft, lines);
    result.mFacingLeft = tlv.mFacing == relive::reliveXDirection::eLeft;
    return result;
}

MudokonInit::Result MudokonInit::RunAo(const relive::Path_Mudokon& tlv, const RunTime& runTime, const CollisionLineView& lines)
{
    Result result;
    result.mScale = tlv.mScale;
    const bool scrub = tlv.mJob == relive::Path_Mudokon::MudJobs::eStandScrub || tlv.mJob == relive::Path_Mudokon::MudJobs::eSitScrub;
    const Placement::FloorRule rule = RuleAo(AoKind::eMudokon, scrub, false);
    result.mSnapsToGrid = rule.mSnapsToGrid;
    result.mStanding = Placement::StandingOfLines(Placement::Game::eAo, rule, result.IsHalfScale(), RectOf(tlv), runTime.mCameraLeft, lines);
    result.mFacingLeft = tlv.mFacing == relive::reliveXDirection::eLeft;
    return result;
}

MudokonInit::Result MudokonInit::RunAo(const relive::Path_RingMudokon& tlv, const RunTime& runTime, const CollisionLineView& lines)
{
    Result result;
    result.mScale = tlv.mScale;
    const Placement::FloorRule rule = RuleAo(AoKind::eRingMudokon, false, tlv.mAction == relive::reliveSwitchOp::eSetTrue);
    result.mSnapsToGrid = rule.mSnapsToGrid;
    result.mStanding = Placement::StandingOfLines(Placement::Game::eAo, rule, result.IsHalfScale(), RectOf(tlv), runTime.mCameraLeft, lines);
    return result;
}

MudokonInit::Result MudokonInit::RunAo(const relive::Path_LiftMudokon& tlv, const RunTime& runTime, const CollisionLineView& lines)
{
    Result result;
    result.mScale = tlv.mScale;
    const Placement::FloorRule rule = RuleAo(AoKind::eLiftMudokon, false, false);
    result.mSnapsToGrid = rule.mSnapsToGrid;
    result.mStanding = Placement::StandingOfLines(Placement::Game::eAo, rule, result.IsHalfScale(), RectOf(tlv), runTime.mCameraLeft, lines);
    return result;
}
