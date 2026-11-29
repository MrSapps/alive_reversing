#include "LiftInit.hpp"
#include "../Grid.hpp"
#include "../FixedPoint.hpp"
#include <cstdlib>

s32 LiftInit::Source(Placement::Game game, bool isStartPoint, s32 left, s32 liftId, const Candidate* candidates, s32 count)
{
    if (isStartPoint)
    {
        return -1;
    }
    static const s32 rows[] = {0, 1, -1, 2, -2, 3, -3};
    for (const s32 row : rows)
    {
        for (s32 i = 0; i < count; i++)
        {
            const Candidate& other = candidates[i];
            if (other.mIsStartPoint && other.mRowOffset == row && std::abs(other.mLeft - left) < 5 && (game == Placement::Game::eAo || other.mLiftId == liftId))
            {
                return i;
            }
        }
    }
    return -1;
}

s32 LiftInit::XOf(Placement::Game game, const Placement::Rect& startRect, bool halfScale, s32 cameraLeft)
{
    const FP scale = halfScale ? FP_FromDouble(0.5) : FP_FromInteger(1);
    const s32 mid = startRect.mX + startRect.mW / 2;
    if (game == Placement::Game::eAe)
    {
        return SnapToXGrid_AE(scale, mid);
    }
    if (mid > cameraLeft && mid < cameraLeft + 1024)
    {
        return cameraLeft + SnapToXGrid_AO(scale, mid - cameraLeft);
    }
    return mid;
}

FixedSpotRaw LiftInit::Position(Placement::Game game, const Placement::Rect& startRect, bool halfScale, s32 boundDrop, s32 cameraLeft)
{
    FixedSpotRaw point = PlatformInit::Position(startRect, halfScale, boundDrop);
    point.mXRaw = FP_FromInteger(XOf(game, startRect, halfScale, cameraLeft)).fpValue;
    return point;
}
