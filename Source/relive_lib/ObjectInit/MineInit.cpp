#include "MineInit.hpp"
#include "../data_conversion/relive_tlvs.hpp"

Placement::FloorRule MineInit::Rule(Placement::Game game)
{
    // AE: a ray from the middle of the top; AO: a fixed offset
    Placement::FloorRule rule;
    if (game == Placement::Game::eAo)
    {
        // AO: relive_lib/GameObjects/Mine.cpp: x = left + 12, y = top + 24, no floor
        rule.mFixedOffset = true;
        rule.mFixedDx = 12;
        rule.mFixedDy = 24;
        return rule;
    }
    // AE: x = (left + right) / 2, ray 24 down from the top, the floor of its scale, no snap
    rule.mSnapsToGrid = false;
    rule.mOriginalXFromMiddle = true;
    return rule;
}

bool MineInit::Result::IsHalfScale() const
{
    return mScale == relive::reliveScale::eHalf;
}

MineInit::Result MineInit::Run(const relive::Path_Mine& tlv, Placement::Game game, const RunTime& runTime, const CollisionLineView& lines)
{
    Result result;
    result.mScale = tlv.mScale;
    const Placement::Rect rect = {tlv.mTopLeftX, tlv.mTopLeftY, tlv.mBottomRightX - tlv.mTopLeftX, tlv.mBottomRightY - tlv.mTopLeftY};
    result.mStanding = Placement::StandingOfLines(game, Rule(game), result.IsHalfScale(), rect, runTime.mCameraLeft, lines);
    return result;
}
