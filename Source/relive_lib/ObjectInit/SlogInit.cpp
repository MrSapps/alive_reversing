#include "SlogInit.hpp"
#include "../data_conversion/relive_tlvs.hpp"

Placement::FloorRule SlogInit::Rule(Placement::Game game)
{
    // AE: AliveLibAE/Slog.cpp Init: ray 24 down from (left x, top y), the foreground floor whatever the scale, MapFollowMe(false): no snap.
    // AO: AliveLibAO/Slog.cpp Init: the same but the floor by scale.
    Placement::FloorRule rule;
    rule.mFloorByScale = game == Placement::Game::eAo;
    rule.mSnapsToGrid = false;
    return rule;
}

bool SlogInit::Result::IsHalfScale() const
{
    return mScale != relive::reliveScale::eFull;
}

Placement::Standing SlogInit::StandAt(Placement::Game game, FP x, FP y, bool halfScale, const CollisionLineView& lines)
{
    return Placement::StandingBelow(Rule(game), halfScale, x, y, lines);
}

SlogInit::Result SlogInit::Run(const relive::Path_Slog& tlv, Placement::Game game, const RunTime&, const CollisionLineView& lines)
{
    Result result;
    result.mScale = tlv.mScale;
    result.mStanding = StandAt(game, FP_FromInteger(tlv.mTopLeftX), FP_FromInteger(tlv.mTopLeftY), result.IsHalfScale(), lines);
    result.mFacingLeft = tlv.mFacing == relive::reliveXDirection::eLeft;
    result.mAsleep = tlv.mAsleep;
    return result;
}
