#include "WellInit.hpp"
#include "../data_conversion/relive_tlvs.hpp"
#include "../PsxDisplay.hpp"

WellInit::Result WellInit::Run(Placement::Game game, const Placement::Rect& rect, bool halfScale, bool emitLeaves, s32 leafX, s32 leafY)
{
    Result result;
    result.mHalfScale = halfScale;
    result.mX = rect.mX;
    // AliveLibAE Factory.cpp WellAE: the Well is 5 below the top; AO Factory.cpp WellAO: at the top
    result.mY = rect.mY + (game == Placement::Game::eAe ? 5 : 0);
    result.mEmitLeaves = emitLeaves;
    if (emitLeaves)
    {
        result.mLeafX = leafX;
        // AE: 0 or less takes the middle (the width as the PC screen has it); AO: 0 takes the left plus half of the width (the PSX width plus 11)
        if (game == Placement::Game::eAe)
        {
            if (leafX <= 0)
            {
                result.mLeafX = (PsxToPCX(rect.mW) / 2) + rect.mX;
            }
            result.mLeafY = leafY <= 0 ? result.mY : leafY;
        }
        else
        {
            if (leafX == 0)
            {
                result.mLeafX = rect.mX + (PsxToPCX(rect.mW, 11) / 2);
            }
            result.mLeafY = leafY == 0 ? result.mY : leafY;
        }
    }
    return result;
}

static Placement::Rect RectOf(const relive::Path_TLV& tlv)
{
    return {tlv.mTopLeftX, tlv.mTopLeftY, tlv.mBottomRightX - tlv.mTopLeftX, tlv.mBottomRightY - tlv.mTopLeftY};
}

// AE takes anything but full scale for half, AO only half
static bool IsHalf(relive::reliveScale scale, Placement::Game game)
{
    return game == Placement::Game::eAe ? scale != relive::reliveScale::eFull : scale == relive::reliveScale::eHalf;
}

WellInit::Result WellInit::Run(const relive::Path_WellLocal& tlv, Placement::Game game)
{
    return Run(game, RectOf(tlv), IsHalf(tlv.mScale, game), tlv.mEmitLeaves, tlv.mLeafX, tlv.mLeafY);
}

WellInit::Result WellInit::Run(const relive::Path_WellExpress& tlv, Placement::Game game)
{
    return Run(game, RectOf(tlv), IsHalf(tlv.mScale, game), tlv.mEmitLeaves, tlv.mLeafX, tlv.mLeafY);
}
