#include "BirdPortalInit.hpp"
#include "../CollisionRaycast.hpp"
#include "../FixedPoint.hpp"

// (the sine table's functions of the game)
FP Math_Cosine(u8 v);
FP Math_Sine(u8 v);

BirdPortalInit::Result BirdPortalInit::Run(Placement::Game game, const Placement::Rect& rect, bool halfScale, const CollisionLineView& lines)
{
    Result result;
    const FP scale = halfScale ? FP_FromDouble(0.5) : FP_FromInteger(1);
    FP hitX = {};
    FP hitY = {};
    const CollisionMask& floors = game == Placement::Game::eAo ? (scale > FP_FromDouble(0.5) ? kFgFloorCeilingOrWalls : kBgFloorCeilingOrWalls) : (scale > FP_FromDouble(0.5) ? kFgFloor : kBgFloor);
    const s32 index = CollisionRaycast::Cast(lines.mLines, lines.mCount, FP_FromInteger(rect.mX), FP_FromInteger(rect.mY), FP_FromInteger(rect.mX + rect.mW), FP_FromInteger(rect.mY + rect.mH), &hitX, &hitY, floors);
    result.mFound = index >= 0;
    if (result.mFound)
    {
        result.mHitYRaw = hitY.fpValue;
    }
    // The game's mHitY stays 0 when the ray finds nothing
    result.mXRaw = FP_FromInteger(game == Placement::Game::eAo ? rect.mX : (rect.mX + (rect.mX + rect.mW)) / 2).fpValue;
    result.mYRaw = (FP_FromRaw(result.mHitYRaw) - (FP_FromInteger(55) * scale)).fpValue;
    return result;
}

FixedSpotRaw BirdPortalInit::RingPosition(s32 joinXRaw, s32 joinYRaw, s32 scaleRaw, u8 angle, s32 width)
{
    const FP scale = FP_FromRaw(scaleRaw);
    FixedSpotRaw point;
    point.mXRaw = (((Math_Sine(angle) * FP_FromInteger(width)) * scale) + FP_FromRaw(joinXRaw)).fpValue;
    point.mYRaw = (((Math_Cosine(angle) * FP_FromInteger(35)) * scale) + FP_FromRaw(joinYRaw)).fpValue;
    return point;
}

FixedSpotRaw BirdPortalInit::DoveAfterFirstUpdate(const Result& portal, bool halfScale, s32 abeWidth, int index)
{
    return DoveAfterUpdates(portal, halfScale, abeWidth, index, 1);
}

FixedSpotRaw BirdPortalInit::DoveAfterUpdates(const Result& portal, bool halfScale, s32 width, int index, int updates)
{
    const FP scale = halfScale ? FP_FromDouble(0.5) : FP_FromInteger(1);
    const s32 joinY = (FP_FromRaw(portal.mYRaw) + (scale * FP_FromInteger(30))).fpValue;
    return RingPosition(portal.mXRaw, joinY, scale.fpValue, static_cast<u8>(42 * index + 4 * updates), width);
}
