#include "TrackLineInit.hpp"
#include "../data_conversion/relive_tlvs.hpp"
#include "../CollisionRaycast.hpp"
#include "../FixedPoint.hpp"

static const CollisionMask kTrackLine(eLineTypes::eTrackLine_8);

static Placement::Rect RectOf(const relive::Path_TLV& tlv)
{
    return {tlv.mTopLeftX, tlv.mTopLeftY, tlv.mBottomRightX - tlv.mTopLeftX, tlv.mBottomRightY - tlv.mTopLeftY};
}

static TrackPoint Cast(const CollisionLineView& lines, FP x1, FP y1, FP x2, FP y2, const CollisionMask& mask)
{
    TrackPoint point;
    FP hitX = {};
    FP hitY = {};
    point.mLineIndex = CollisionRaycast::Cast(lines.mLines, lines.mCount, x1, y1, x2, y2, &hitX, &hitY, mask);
    point.mFound = point.mLineIndex >= 0;
    point.mXRaw = hitX.fpValue;
    point.mYRaw = hitY.fpValue;
    return point;
}

TrackPoint MovingBombInit::Run(const Placement::Rect& rect, const CollisionLineView& lines)
{
    const FP x = FP_FromInteger(rect.mX);
    const FP y = FP_FromInteger(rect.mY);
    return Cast(lines, x, y, x + FP_FromInteger(24), y + FP_FromInteger(24), kTrackLine);
}

TrackPoint MovingBombInit::Run(const relive::Path_MovingBomb& tlv, const CollisionLineView& lines)
{
    return Run(RectOf(tlv), lines);
}

static TrackPoint FirstEndOfDiagonal(const Placement::Rect& rect, const CollisionLineView& lines)
{
    TrackPoint point = Cast(lines, FP_FromInteger(rect.mX), FP_FromInteger(rect.mY), FP_FromInteger(rect.mX + rect.mW), FP_FromInteger(rect.mY + rect.mH), kTrackLine);
    if (point.mFound)
    {
        point.mXRaw = FP_FromInteger(lines.mLines[point.mLineIndex].mRect.x).fpValue;
        point.mYRaw = FP_FromInteger(lines.mLines[point.mLineIndex].mRect.y).fpValue;
    }
    return point;
}

TrackPoint FlyingSligInit::Run(const Placement::Rect& rect, const CollisionLineView& lines)
{
    return FirstEndOfDiagonal(rect, lines);
}

TrackPoint FlyingSligInit::Run(const relive::Path_FlyingSlig& tlv, const CollisionLineView& lines)
{
    return FirstEndOfDiagonal(RectOf(tlv), lines);
}

TrackPoint BatInit::Run(const Placement::Rect& rect, const CollisionLineView& lines)
{
    return FirstEndOfDiagonal(rect, lines);
}

TrackPoint BatInit::Run(const relive::Path_Bat& tlv, const CollisionLineView& lines)
{
    return FirstEndOfDiagonal(RectOf(tlv), lines);
}

TrackPoint SlingMudokonInit::Run(const Placement::Rect& rect, const CollisionLineView& lines)
{
    return Cast(lines, FP_FromInteger(rect.mX), FP_FromInteger(rect.mY), FP_FromInteger(rect.mX + rect.mW), FP_FromInteger(rect.mY + rect.mH), kFgFloor);
}

TrackPoint SlingMudokonInit::Run(const relive::Path_SlingMudokon& tlv, const CollisionLineView& lines)
{
    return Run(RectOf(tlv), lines);
}

ParamiteWebLineInit::Result ParamiteWebLineInit::Run(const Placement::Rect& rect, s32 cameraTopRaw, const CollisionLineView& lines)
{
    Result result;
    const FP x = FP_FromInteger(rect.mX);
    const FP y = FP_FromInteger(rect.mY);
    const TrackPoint point = Cast(lines, x, y, x + FP_FromInteger(20), y + FP_FromInteger(20), kTrackLine);
    if (!point.mFound)
    {
        return result;
    }
    const PathLine& line = lines.mLines[point.mLineIndex];
    const FP screenTop = FP_FromRaw(cameraTopRaw);
    result.mFound = true;
    result.mX = line.mRect.x;
    result.mTop = FP_FromInteger(line.mRect.y) >= screenTop ? line.mRect.y : FP_GetExponent(screenTop);
    const FP screenBottom = screenTop + FP_FromInteger(240);
    result.mBottom = FP_FromInteger(line.mRect.h) <= screenBottom ? line.mRect.h : FP_GetExponent(screenBottom);
    return result;
}

ParamiteWebLineInit::Result ParamiteWebLineInit::Run(const relive::Path_ParamiteWebLine& tlv, s32 cameraTopRaw, const CollisionLineView& lines)
{
    return Run(RectOf(tlv), cameraTopRaw, lines);
}
