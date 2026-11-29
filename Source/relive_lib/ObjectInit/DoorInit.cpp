#include "DoorInit.hpp"
#include "../data_conversion/relive_tlvs.hpp"
#include "../CollisionRaycast.hpp"
#include "../FixedPoint.hpp"
#include "../Grid.hpp"

Placement::FloorRule DoorInit::UsableRule(Placement::Game game, bool isDoor)
{
    const bool ae = game == Placement::Game::eAe;
    Placement::FloorRule rule;
    rule.mOnePosition = true;
    rule.mIsDoor = isDoor;
    rule.mDoorBottom = isDoor;
    rule.mRayLength = ae ? 240 : 480;
    rule.mFloorOptional = !isDoor;
    return rule;
}

DoorInit::Input DoorInit::InputOf(const relive::Path_Door& tlv, Placement::Game game, s32 themeYAdjust, s32 cameraLeft)
{
    Input input;
    input.mGame = game;
    input.mRect = {tlv.mTopLeftX, tlv.mTopLeftY, tlv.mBottomRightX - tlv.mTopLeftX, tlv.mBottomRightY - tlv.mTopLeftY};
    input.mHalfScale = tlv.mScale == relive::reliveScale::eHalf;
    input.mDoorOffsetX = tlv.mDoorOffsetX;
    input.mDoorOffsetY = tlv.mDoorOffsetY;
    input.mThemeYAdjust = themeYAdjust;
    input.mCameraLeft = cameraLeft;
    return input;
}

// A value times 1 or 0.5, as the game's fixed point multiplication has it for these two scales
static FP Scaled(s32 value, bool half)
{
    return FP_FromRaw(half ? FP_FromInteger(value).fpValue / 2 : FP_FromInteger(value).fpValue);
}

DoorInit::Result DoorInit::Run(const Input& input, const CollisionLineView& lines)
{
    if (!Placement::InRange(input.mRect))
    {
        // Not a door the game could have: nothing is cast
        Result outside;
        outside.mX = input.mRect.MidX();
        return outside;
    }
    const bool ae = input.mGame == Placement::Game::eAe;
    const s32 mid = input.mRect.MidX();

    // The floor under the door: the ray the game has always cast, from the top of the rectangle at its unsnapped middle down to the bottom of the camera cell the rectangle's top is in (AE 260 high
    // with its bottom 240 below the cell's top, AO 480 high with 480), the floor, ceiling and walls of the door's scale and, in AO, then the other scale's
    const s32 camY = input.mRect.mY / (ae ? 260 : 480);
    const FP rayEndY = FP_FromInteger(ae ? camY * 260 + 240 : camY * 480 + 480);

    FP hitX = {};
    FP hitY = {};
    bool half = input.mHalfScale;
    s32 index = CollisionRaycast::Cast(lines.mLines, lines.mCount, FP_FromInteger(mid), FP_FromInteger(input.mRect.mY), FP_FromInteger(mid), rayEndY, &hitX, &hitY, half ? kBgFloorCeilingOrWalls : kFgFloorCeilingOrWalls);
    if (index < 0 && !ae)
    {
        // Some AO doors are full scale but only have background floor under them (or the reverse)
        half = !half;
        index = CollisionRaycast::Cast(lines.mLines, lines.mCount, FP_FromInteger(mid), FP_FromInteger(input.mRect.mY), FP_FromInteger(mid), rayEndY, &hitX, &hitY, half ? kBgFloorCeilingOrWalls : kFgFloorCeilingOrWalls);
    }

    Result result;
    result.mFoundFloor = index >= 0;
    if (!result.mFoundFloor)
    {
        hitX = FP_FromInteger(mid);
        hitY = FP_FromInteger(input.mRect.Bottom());
    }
    result.mHitX = FP_GetExponent(hitX);
    result.mHitYFixed = hitY.fpValue;

    // Snap on X
    const FP scale = input.mHalfScale ? FP_FromDouble(0.5) : FP_FromInteger(1);
    s32 x = FP_GetExponent(hitX);
    if (ae)
    {
        x = SnapToXGrid_AE(scale, x);
    }
    else
    {
        x = SnapToXGrid_AO(scale, x - input.mCameraLeft) + input.mCameraLeft;
    }

    FP y = hitY;
    y -= Scaled(12, input.mHalfScale);
    y += Scaled(input.mThemeYAdjust, input.mHalfScale);
    result.mX = x + input.mDoorOffsetX;
    result.mYFixed = (y + FP_FromInteger(input.mDoorOffsetY)).fpValue;
    return result;
}
