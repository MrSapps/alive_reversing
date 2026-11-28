#include "Placement.hpp"
#include "../CollisionRaycast.hpp"
#include "../FixedPoint.hpp"
#include "../Grid.hpp"

namespace Placement
{
    FloorRule SligRule()
    {
        FloorRule rule;
        rule.mRayLength = 24;
        rule.mFloorByScale = true;
        rule.mSnapsToGrid = true;
        return rule;
    }

    // MapFollowMe(true): AE snaps always (BaseAliveGameObject.cpp:1094-1100). AO snaps only a thing whose level and path are the current ones and
    // whose x is strictly inside the current camera, relative to that camera's left (BaseAliveGameObject.cpp:982-1075); the TLV's own camera is
    // the one current when AO makes it.
    static s32 SnapX(Game game, bool halfScale, s32 x, s32 cameraLeft)
    {
        const FP scale = halfScale ? FP_FromDouble(0.5) : FP_FromInteger(1);
        if (game == Game::eAe)
        {
            return SnapToXGrid_AE(scale, x);
        }
        if (x > cameraLeft && x < cameraLeft + 1024)
        {
            return cameraLeft + SnapToXGrid_AO(scale, x - cameraLeft);
        }
        return x;
    }

    static Result Find(Game game, const FloorRule& rule, bool halfScale, s32 rayX, s32 top, const Rect& shape, const Rect& onFailure, s32 rayExtra, s32 cameraLeft, const std::vector<PathLine>& lines, s32 rayLengthOverride = 0)
    {
        const bool background = rule.mFloorByScale && halfScale;
        const CollisionMask& mask = background ? kBgFloor : kFgFloor;

        FP hitX = {};
        FP hitY = {};
        const s32 index = CollisionRaycast::Cast(lines.data(), static_cast<s32>(lines.size()), FP_FromInteger(rayX), FP_FromInteger(top), FP_FromInteger(rayX), FP_FromInteger(top + (rayLengthOverride ? rayLengthOverride : rule.mRayLength) + rayExtra), &hitX, &hitY, mask);

        const s32 x = rule.mSnapsToGrid ? SnapX(game, halfScale, rayX, cameraLeft) : rayX;

        Result result;
        result.mRect.mW = shape.mW;
        result.mRect.mH = shape.mH;
        result.mRect.mX = x - shape.mW / 2;
        if (index < 0)
        {
            result.mPlaced = false;
            result.mRect = onFailure;
            result.mReason = "No floor within " + std::to_string(rule.mRayLength) + " below";
            return result;
        }

        // y is a whole number in the level: the hit is cut to 1/32 by the game's fixed point, rounded to the nearest here
        const s32 y = (hitY.fpValue + 0x8000) >> 16;
        result.mPlaced = true;
        result.mRect.mY = y - shape.mH;
        return result;
    }

    std::vector<PathLine> LinesSeenBy(const std::vector<PathLine>& lines, const std::vector<Platform>& platforms, const std::string& objectKey, bool asOriginalOrder)
    {
        if (platforms.empty())
        {
            return lines;
        }
        std::vector<PathLine> seen = lines;
        for (const Platform& platform : platforms)
        {
            if (!asOriginalOrder || platform.mOrderKey < objectKey)
            {
                seen.push_back(platform.mLine);
            }
        }
        return seen;
    }

    Result PlaceOriginal(Game game, const FloorRule& rule, bool halfScale, const Rect& original, s32 cameraLeft, const std::vector<PathLine>& staticLines,
                         const std::vector<Platform>& platforms, const std::string& objectKey, bool asOriginalOrder)
    {
        const std::vector<PathLine> lines = LinesSeenBy(staticLines, platforms, objectKey, asOriginalOrder);
        // With no floor the original game starts the thing at (snapped x, top) and it falls: the rectangle is put there
        Rect falling = original;
        falling.mY = original.mY - original.mH;
        falling.mX = SnapX(game, halfScale, original.mX + rule.mOriginalXOffset, cameraLeft) - original.mW / 2;

        // The original rule: the ray at the unsnapped x finds the floor, then x is put on the grid
        Result r = Find(game, rule, halfScale, original.mX + rule.mOriginalXOffset, original.mY, original, falling, 0, cameraLeft, lines);
        if (!r.mPlaced)
        {
            return r;
        }

        // The game kept the y of the hit at the unsnapped x, so on a slope a thing stood slightly off its line. The rectangle says where it stands, so the
        // y is the line's at the x it stands at: the floor again, at the snapped x, near where the old rule put it (a slope moves it by slope * the snap).
        const s32 standingX = r.mRect.MidX();
        const s32 band = 12;
        Rect around = r.mRect;
        const Result onLine = Find(game, rule, halfScale, standingX, r.mRect.Bottom() - band, around, around, 0, cameraLeft, lines, 2 * band);
        return onLine.mPlaced ? onLine : r;
    }

    Result Place(Game game, const FloorRule& rule, bool halfScale, const Rect& rect, s32 cameraLeft, const std::vector<PathLine>& staticLines, const std::vector<Platform>& platforms)
    {
        const std::vector<PathLine> lines = LinesSeenBy(staticLines, platforms, std::string(), false);
        // With no floor the rectangle stays where it was dropped (the editor shows it as an error). One more below than the original rule's reach:
        // the bottom of a placed rectangle is its floor's y rounded down, which can be just short of a sloped floor's y.
        return Find(game, rule, halfScale, rect.MidX(), rect.mY, rect, rect, 1, cameraLeft, lines);
    }

    std::string CheckStanding(Game game, const FloorRule& rule, bool halfScale, const Rect& rect, s32 cameraLeft, const std::vector<PathLine>& lines, const std::vector<Platform>& platforms)
    {
        const Result r = Place(game, rule, halfScale, rect, cameraLeft, lines, platforms);
        if (!r.mPlaced)
        {
            return r.mReason;
        }
        if (!(r.mRect == rect))
        {
            return "Not standing on a floor: the floor is at y " + std::to_string(r.mRect.Bottom()) + ", the object is at y " + std::to_string(rect.Bottom());
        }
        return std::string();
    }
}
