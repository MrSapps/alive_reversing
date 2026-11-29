#include "FixedPositionInit.hpp"
#include "../data_conversion/relive_tlvs.hpp"
#include "../FixedPoint.hpp"
#include "../Grid.hpp"

static Placement::Rect RectOf(const relive::Path_TLV& tlv)
{
    return {tlv.mTopLeftX, tlv.mTopLeftY, tlv.mBottomRightX - tlv.mTopLeftX, tlv.mBottomRightY - tlv.mTopLeftY};
}

FixedSpotRaw PlatformInit::Position(const Placement::Rect& rect, bool halfScale, s32 boundDrop)
{
    FixedSpotRaw point;
    point.mXRaw = FP_FromInteger(rect.mX + rect.mW / 2).fpValue;
    const FP drop = FP_NoFractional(halfScale ? FP_FromRaw(FP_FromInteger(boundDrop).fpValue / 2) : FP_FromInteger(boundDrop));
    point.mYRaw = FP_FromInteger(rect.mY).fpValue + drop.fpValue;
    return point;
}

bool DoveInit::NeedsRandom(bool pixelPerfect)
{
    return !pixelPerfect;
}

FixedSpotRaw DoveInit::Position(const Placement::Rect& rect, bool pixelPerfect, s32 randomX, s32 randomY)
{
    FixedSpotRaw point;
    s32 x = rect.mX;
    s32 y = rect.mY;
    if (!pixelPerfect)
    {
        // The width and the height as the TLV's s16 holds them, times a number of 0 to 255, over 256
        x = rect.mX + static_cast<s16>(rect.mW) * randomX / 256;
        y = rect.mY + static_cast<s16>(rect.mH) * randomY / 256;
    }
    point.mXRaw = FP_FromInteger(x).fpValue;
    point.mYRaw = (FP_FromInteger(static_cast<s16>(y)) + FP_FromInteger(10)).fpValue;
    return point;
}

FixedSpotRaw MeatSawInit::Position(const Placement::Rect& rect, s32 yTravelDistance)
{
    FixedSpotRaw point;
    point.mXRaw = FP_FromInteger(rect.mX + 8).fpValue;
    point.mYRaw = FP_FromInteger(rect.mY - yTravelDistance).fpValue;
    return point;
}

FixedSpotRaw DoorFlameInit::Position(Placement::Game game, const Placement::Rect& rect, bool halfScale)
{
    FixedSpotRaw point;
    if (game == Placement::Game::eAo)
    {
        point.mXRaw = FP_FromInteger(rect.mX + 12).fpValue;
        point.mYRaw = FP_FromInteger(rect.mY + 15).fpValue;
        return point;
    }
    // A value times 1 or 0.5, as the game's fixed point multiplication has it for these two scales
    const auto scaled = [halfScale](s32 value)
    {
        return halfScale ? FP_FromInteger(value).fpValue / 2 : FP_FromInteger(value).fpValue;
    };
    point.mXRaw = FP_FromInteger(rect.mX).fpValue + scaled(12);
    point.mYRaw = FP_FromInteger(rect.mY).fpValue + scaled(15);
    return point;
}

FixedSpot PullRingRopeInit::Position(Placement::Game game, const Placement::Rect& rect, bool halfScale, s32 ropeLength)
{
    FixedSpot point;
    point.mY = rect.mY + 24 + ropeLength;
    if (game == Placement::Game::eAe)
    {
        // (left + right) / 2 as the game works it out, on the grid of the sprite scale
        point.mX = SnapToXGrid_AE(halfScale ? FP_FromDouble(0.5) : FP_FromInteger(1), (rect.mX + (rect.mX + rect.mW)) / 2);
    }
    else
    {
        point.mX = rect.mX + 12;
    }
    return point;
}

FixedSpot PullRingRopeInit::Position(const relive::Path_PullRingRope& tlv, Placement::Game game)
{
    return Position(game, RectOf(tlv), tlv.mScale == relive::reliveScale::eHalf, tlv.mRopeLength);
}

FixedSpot SecurityDoorInit::Position(Placement::Game game, const Placement::Rect& rect, s32 xpos, s32 ypos)
{
    FixedSpot point;
    point.mX = xpos;
    point.mY = ypos;
    if (game == Placement::Game::eAe)
    {
        if (point.mX <= 0)
        {
            point.mX = (rect.mX + (rect.mX + rect.mW)) / 2;
        }
        if (point.mY <= 0)
        {
            point.mY = (rect.mY + (rect.mY + rect.mH)) / 2;
        }
    }
    return point;
}

FixedSpot SecurityDoorInit::Position(const relive::Path_SecurityDoor& tlv, Placement::Game game)
{
    return Position(game, RectOf(tlv), tlv.mXPos, tlv.mYPos);
}

FixedSpot GlukkonSwitchInit::Position(const Placement::Rect& rect, s32 xpos, s32 ypos)
{
    return SecurityDoorInit::Position(Placement::Game::eAe, rect, xpos, ypos);
}

FixedSpot GlukkonSwitchInit::Position(const relive::Path_GlukkonSwitch& tlv)
{
    return Position(RectOf(tlv), tlv.mXPos, tlv.mYPos);
}

FixedSpot MotionDetectorInit::Position(Placement::Game game, const Placement::Rect& rect, s32 deviceX, s32 deviceY)
{
    FixedSpot point;
    if (game == Placement::Game::eAe && deviceX == 0)
    {
        point.mX = rect.mX;
        point.mY = rect.mY;
        return point;
    }
    point.mX = deviceX;
    point.mY = deviceY;
    return point;
}

FixedSpot MotionDetectorInit::Position(const relive::Path_MotionDetector& tlv, Placement::Game game)
{
    return Position(game, RectOf(tlv), tlv.mDeviceX, tlv.mDeviceY);
}
