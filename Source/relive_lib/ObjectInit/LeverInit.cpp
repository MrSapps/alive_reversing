#include "LeverInit.hpp"
#include "../data_conversion/relive_tlvs.hpp"

Placement::FloorRule LeverInit::Rule(Placement::Game game)
{
    // AE: a ray; AO: a fixed offset
    Placement::FloorRule rule;
    if (game == Placement::Game::eAo)
    {
        // AO: AliveLibAO/Lever.cpp: x = (left + right) / 2, y = top, no floor
        rule.mFixedOffset = true;
        rule.mFixedXMiddle = true;
        rule.mFixedDy = 0;
        return rule;
    }
    // AE: AliveLibAE/Lever.cpp: x = (left + right) / 2 put on the grid BEFORE the ray, ray 24 from the top, the floor of its scale
    rule.mSnapBeforeRay = true;
    rule.mOriginalXFromMiddle = true;
    return rule;
}

bool LeverInit::Result::IsHalfScale() const
{
    return mScale == relive::reliveScale::eHalf;
}

LeverInit::Result LeverInit::Run(const relive::Path_Lever& tlv, Placement::Game game, const RunTime& runTime, const CollisionLineView& lines)
{
    Result result;
    result.mScale = tlv.mScale;
    const Placement::Rect rect = {tlv.mTopLeftX, tlv.mTopLeftY, tlv.mBottomRightX - tlv.mTopLeftX, tlv.mBottomRightY - tlv.mTopLeftY};
    result.mStanding = Placement::StandingOfLines(game, Rule(game), result.IsHalfScale(), rect, runTime.mCameraLeft, lines);
    return result;
}
