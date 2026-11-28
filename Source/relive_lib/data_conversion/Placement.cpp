#include "Placement.hpp"
#include <algorithm>
#include <cstdlib>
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

    static bool Fact(const Facts& facts, const char* name, const char* value)
    {
        const auto it = facts.find(name);
        return it != facts.end() && it->second == value;
    }

    // The rules, one per type and game, each from its constructor (the file:line is by the rule). Added one type at a time, each proven against the spawn dump.
    // A type that is not here is not placed: it is made at its rectangle as the game always did (see PLACEMENT_REVIEW.md for each and why).
    bool RuleFor(Game game, const std::string& name, const Facts& facts, FloorRule& rule)
    {
        rule = FloorRule();
        const bool ae = game == Game::eAe;
        if (name == "slig")
        {
            rule = SligRule();
        }
        else if (name == "slog")
        {
            // AE: AliveLibAE/Slog.cpp:134-190 and Init (:2720): ray 24 down from (left x, top y), the foreground floor whatever its scale, MapFollowMe(false): no snap.
            // AO: AliveLibAO/Slog.cpp:90 and Init (:481-495), the same but the floor by scale.
            rule.mFloorByScale = !ae;
            rule.mSnapsToGrid = false;
        }
        else if (name == "scrab")
        {
            // AE: AliveLibAE/Scrab.cpp:127 and OnFloor (:473): x = left + 12, ray 30 down from the top, floor by scale, no snap in the constructor.
            // AO: AliveLibAO/Scrab.cpp:64 and :99: the same.
            rule.mRayLength = 30;
            rule.mSnapsToGrid = false;
            rule.mOriginalXOffset = 12;
        }
        else if (name == "paramite")
        {
            // AE: AliveLibAE/Paramite.cpp:119 (x = left + 12), :148 (a spawn "slightly higher" starts 20 above the top), the ray 24 at :191, MapFollowMe(true) at :210.
            // AO: AliveLibAO/Paramite.cpp:90, ray 24 at :125, no snap.
            rule.mRayLength = 24;
            rule.mSnapsToGrid = ae;
            rule.mOriginalXOffset = ae ? 12 : 0;
            // One that comes in on a web starts in the air
            rule.mFloorOptional = !Fact(facts, "entrance_type", "patrol");
            if (ae && Fact(facts, "entrance_type", "slightly_higher_spawn_surprise_web"))
            {
                rule.mRayStartDy = -20;
                rule.mNoFloorDy = -20;
            }
        }
        else if (name == "mine" && !ae)
        {
            // AO: relive_lib/GameObjects/Mine.cpp:74-77: x = left + 12, y = top + 24, no floor.
            rule.mFixedOffset = true;
            rule.mFixedDx = 12;
            rule.mFixedDy = 24;
        }
        else if (name == "mine" && ae)
        {
            // AE: relive_lib/GameObjects/Mine.cpp:49-72: x = (left + right) / 2, ray 24 down from the top, floor by scale, no snap. (AO: a fixed offset, see FixedOffsetRule.)
            rule.mSnapsToGrid = false;
            rule.mOriginalXFromMiddle = true;
        }
        else if (name == "uxb")
        {
            // AE: AliveLibAE/UXB.cpp:170-196: x = (left + right) / 2, y = top, ray 24 down at x from the top, no snap.
            // AO: AliveLibAO/UXB.cpp:155-180: x = left + 12, y = top + 24 (it stays there with no floor), the same ray.
            rule.mSnapsToGrid = false;
            rule.mOriginalXFromMiddle = ae;
            rule.mOriginalXOffset = ae ? 0 : 12;
            rule.mNoFloorDy = ae ? 0 : 24;
            rule.mFloorOptional = !ae;
        }
        else if (name == "slurg" && ae)
        {
            // AliveLibAE/Slurg.cpp:70-107: x = (left + right) / 2, ray 24 from the top, floor by scale, no snap.
            rule.mSnapsToGrid = false;
            rule.mOriginalXFromMiddle = true;
        }
        else if (name == "crawling_slig" && ae)
        {
            // AliveLibAE/CrawlingSlig.cpp:117 and :150: x = (left + right) / 2, ray 37 from the top, no snap.
            rule.mRayLength = 37;
            rule.mSnapsToGrid = false;
            rule.mOriginalXFromMiddle = true;
        }
        else if (name == "greeter" && ae)
        {
            // AliveLibAE/Greeter.cpp:76-91: x = (left + right) / 2, ray 24 from the top, no snap.
            rule.mSnapsToGrid = false;
            rule.mOriginalXFromMiddle = true;
        }
        else if (name == "mine_car" && ae)
        {
            // AliveLibAE/MineCar.cpp:48-78: x = left, MapFollowMe(true) (:63) BEFORE the ray (24 from the top), floor by scale.
            rule.mSnapBeforeRay = true;
        }
        else if (name == "slam_door" && ae)
        {
            // AliveLibAE/SlamDoor.cpp:101-155: x = (left + right) / 2, ray 24 from the top, floor by scale, no snap.
            rule.mSnapsToGrid = false;
            rule.mOriginalXFromMiddle = true;
        }
        else if (name == "lever" && !ae)
        {
            // AO: AliveLibAO/Lever.cpp:98-103: x = (left + right) / 2, y = top, no floor.
            rule.mFixedOffset = true;
            rule.mFixedXMiddle = true;
            rule.mFixedDy = 0;
        }
        else if (name == "lever" && ae)
        {
            // AliveLibAE/Lever.cpp:68-85: x = (left + right) / 2 put on the grid (:69) BEFORE the ray (24 from the top). AO's lever has no floor: a fixed offset.
            rule.mSnapBeforeRay = true;
            rule.mOriginalXFromMiddle = true;
        }
        else if (name == "work_wheel" && ae)
        {
            // AliveLibAE/WorkWheel.cpp:34-78: x = (left + right) / 2, ray 24 from the top that also hits ceilings and walls; with no hit y = top + 20 * scale.
            rule.mSnapsToGrid = false;
            rule.mOriginalXFromMiddle = true;
            rule.mFloorCeilingOrWalls = true;
            rule.mNoFloorDy = 20;
            rule.mNoFloorDyScaled = true;
            rule.mFloorOptional = true;
        }
        else if (name == "door")
        {
            // Both games: relive_lib/GameObjects/Door.cpp SetDoorPosition (:261-360): the ray from (the middle of the rectangle, its top) down to the bottom of the camera,
            // floor, ceiling and walls of the door's scale; AO tries the other scale if it misses; x is the hit's x on the grid (AO relative to the camera, whatever x);
            // y = the hit - 12 * scale (the engine's own part, with the level adjustments and the TLV's offsets). The placed rectangle is one grid position wide with its
            // bottom on the floor, so the door's position and the positions Abe can use it from are the same thing.
            rule.mRayLength = ae ? 240 : 480;
            rule.mFloorCeilingOrWalls = true;
            rule.mOriginalXFromMiddle = true;
            rule.mRayToCameraBottom = true;
            rule.mRectOneGrid = true;
            rule.mSnapAlways = !ae;
            rule.mTryOtherScale = !ae;
        }
        else if (name == "well_local" || name == "well_express")
        {
            // Abe uses a well standing inside its rectangle (AE Abe.cpp:2490, 2866-2895; AO RunTryEnterWell :1101): with floors under its grid positions it is one of them
            rule.mWell = true;
            rule.mFloorOptional = true;
        }
        else if (name == "mudokon" && ae)
        {
            // AliveLibAE/Mudokon.cpp:560-591: x = (left + right) / 2, the ray goes across the rectangle from its top left to its bottom right, floor by scale.
            // :602: MapFollowMe(true) only for the chisel and the crouch scrub brains, which the job gives (:481-513) unless the emotion is wired (:538) or sick (:548).
            rule.mDiagonalRay = true;
            rule.mOriginalXFromMiddle = true;
            const bool snaps = (Fact(facts, "job", "chisle") || Fact(facts, "job", "sit_scrub")) && !Fact(facts, "emotion", "wired") && !Fact(facts, "emotion", "sick");
            rule.mSnapsToGrid = snaps;
        }
        else if (!ae && (name == "mudokon" || name == "ring_mudokon" || name == "lift_mudokon"))
        {
            // AO: AliveLibAO/Mudokon.cpp:299-345, one constructor for the three: x = (left + right) / 2, the ray across the rectangle from its top left to its
            // bottom right that also hits walls, floor by scale. :328 MapFollowMe(mSnapToGrid) for the brains 8 and 9, which are the standing and sitting scrub jobs of
            // a mudokon (:249-259); a ring mudokon that works a switch ("set_true") ends 8 to the right (:343).
            rule.mDiagonalRay = true;
            rule.mWallsOrFloor = true;
            rule.mOriginalXFromMiddle = true;
            rule.mSnapsToGrid = name == "mudokon" && (Fact(facts, "job", "stand_scrub") || Fact(facts, "job", "sit_scrub"));
            rule.mOriginalXShift = name == "ring_mudokon" && Fact(facts, "action", "set_true") ? 8 : 0;
        }
        else if (name == "status_light" && ae)
        {
            // AliveLibAE/StatusLight.cpp:56-86: x = (left + right) / 2, y = (top + bottom) / 2. Unless it ignores the grid: x is put on the grid, then the ray 56 *
            // scale long from (x, y), and if it hits, y = the hit - 56 * scale (the light is that high above the floor).
            if (Fact(facts, "ignore_grid_snapping", "true"))
            {
                rule.mFixedOffset = true;
                rule.mFixedXMiddle = true;
                rule.mFixedYMiddle = true;
            }
            else
            {
                rule.mSnapBeforeRay = true;
                rule.mOriginalXFromMiddle = true;
                rule.mRayStartFromMiddleY = true;
                rule.mYAboveFloor = 56;
                rule.mRayLength = 56;
                rule.mFloorOptional = true;
            }
        }
        else if (name == "fleech" && ae)
        {
            // AliveLibAE/Fleech.cpp:100, Init :1507-1567: x = left, ray 24 from the top, floor by scale, MapFollowMe(true) after.
            // A hanging one is NOT placed: the tongue hangs from the middle of the rectangle, and re-centring the rectangle on the Fleech would move it (up to 12 px).
            if (Fact(facts, "hanging", "true"))
            {
                return false;
            }
        }
        else if (name == "glukkon" && ae)
        {
            // AliveLibAE/Glukkon.cpp:1947-2016: x = (left + right) / 2, ray 79 from the top, floor by scale, no snap. One that waits for a switch to spawn starts
            // a grid (25: the sprite scale is not set yet) to the left or the right (:1963-1974).
            rule.mRayLength = 79;
            rule.mSnapsToGrid = false;
            rule.mOriginalXFromMiddle = true;
            const auto spawnSwitch = facts.find("spawn_switch_id");
            if (spawnSwitch != facts.end() && spawnSwitch->second != "0")
            {
                if (Fact(facts, "spawn_type", "facing_left"))
                {
                    rule.mOriginalXShift = -25;
                }
                else if (Fact(facts, "spawn_type", "facing_right"))
                {
                    rule.mOriginalXShift = 25;
                }
            }
        }
        else
        {
            return false;
        }
        return true;
    }

    // MapFollowMe(true): AE snaps always (BaseAliveGameObject.cpp:1094-1100). AO snaps only a thing whose level and path are the current ones and
    // whose x is strictly inside the current camera, relative to that camera's left (BaseAliveGameObject.cpp:982-1075); the TLV's own camera is
    // the one current when AO makes it.
    static s32 SnapX(Game game, bool halfScale, s32 x, s32 cameraLeft, bool always = false)
    {
        const FP scale = halfScale ? FP_FromDouble(0.5) : FP_FromInteger(1);
        if (game == Game::eAe)
        {
            return SnapToXGrid_AE(scale, x);
        }
        if (always || (x > cameraLeft && x < cameraLeft + 1024))
        {
            return cameraLeft + SnapToXGrid_AO(scale, x - cameraLeft);
        }
        return x;
    }

    // How far the ray goes: the rule's, or for a thing that hangs above its floor, that far scaled
    static s32 RayLength(const FloorRule& rule, bool halfScale)
    {
        return rule.mYAboveFloor ? (halfScale ? rule.mYAboveFloor / 2 : rule.mYAboveFloor) : rule.mRayLength;
    }

    static Result Find(Game game, const FloorRule& rule, bool halfScale, s32 rayX, s32 top, const Rect& shape, const Rect& onFailure, s32 rayExtra, s32 cameraLeft, const std::vector<PathLine>& lines, s32 rayLengthOverride = 0, const Rect* pDiagonal = nullptr, bool maskHalf = false, bool useMaskOverride = false)
    {
        const bool background = rule.mFloorByScale && (useMaskOverride ? maskHalf : halfScale);
        const CollisionMask& mask = rule.mFloorCeilingOrWalls ? (background ? kBgFloorCeilingOrWalls : kFgFloorCeilingOrWalls) : rule.mWallsOrFloor ? (background ? kBgWallsOrFloor : kFgWallsOrFloor) : (background ? kBgFloor : kFgFloor);

        FP hitX = {};
        FP hitY = {};
        const s32 index = CollisionRaycast::Cast(lines.data(), static_cast<s32>(lines.size()), FP_FromInteger(pDiagonal ? pDiagonal->mX : rayX), FP_FromInteger(top), pDiagonal ? FP_FromInteger(pDiagonal->mX + pDiagonal->mW) : FP_FromInteger(rayX), pDiagonal ? FP_FromInteger(pDiagonal->mY + pDiagonal->mH) : FP_FromInteger(top + (rayLengthOverride ? rayLengthOverride : RayLength(rule, halfScale)) + rayExtra), &hitX, &hitY, mask);

        const s32 x = rule.mSnapsToGrid ? SnapX(game, halfScale, rayX, cameraLeft, rule.mSnapAlways) : rayX;

        Result result;
        result.mRect.mW = rule.mRectOneGrid ? ((useMaskOverride ? maskHalf : halfScale) ? 13 : 25) : shape.mW;
        result.mRect.mH = shape.mH;
        result.mRect.mX = x - result.mRect.mW / 2;
        if (index < 0)
        {
            result.mPlaced = false;
            result.mRect = onFailure;
            result.mReason = "No floor within " + std::to_string(RayLength(rule, halfScale)) + " below";
            return result;
        }

        // y is a whole number in the level: the hit is cut to 1/32 by the game's fixed point, rounded to the nearest here
        const s32 y = rule.mRayToCameraBottom ? (hitY.fpValue + 0xFFFF) >> 16 : (hitY.fpValue + 0x8000) >> 16;
        result.mPlaced = true;
        const s32 above = rule.mYAboveFloor ? (halfScale ? rule.mYAboveFloor / 2 : rule.mYAboveFloor) : 0;
        result.mRect.mY = y - above - shape.mH;
        return result;
    }

    static Platform PlatformAt(const PlatformTlv& tlv, const std::string& key)
    {
        Platform platform;
        platform.mLine.mRect.x = static_cast<s16>(tlv.mRect.mX);
        platform.mLine.mRect.y = static_cast<s16>(tlv.mRect.mY);
        platform.mLine.mRect.w = static_cast<s16>(tlv.mRect.mX + tlv.mRect.mW);
        platform.mLine.mRect.h = static_cast<s16>(tlv.mRect.mY);
        platform.mLine.mLineType = tlv.mHalfScale ? eBackgroundDynamicCollision_36 : eDynamicCollision_32;
        platform.mLine.mPrevious = -1;
        platform.mLine.mNext = -1;
        platform.mLine.mLineLength = 0;
        platform.mOrderKey = key;
        return platform;
    }

    std::vector<Platform> PlatformsOf(Game game, const std::vector<PlatformTlv>& tlvs)
    {
        std::vector<Platform> platforms;
        // The lowest id of the TLVs that make each start point's lift, by the start point's index
        std::map<size_t, std::string> firstKeyOfLift;
        static const s32 rows[] = {0, 1, -1, 2, -2, 3, -3};
        for (size_t i = 0; i < tlvs.size(); i++)
        {
            const PlatformTlv& tlv = tlvs[i];
            if (!tlv.mIsLift)
            {
                platforms.push_back(PlatformAt(tlv, tlv.mKey));
                continue;
            }
            size_t source = i;
            if (!tlv.mIsStartPoint)
            {
                bool found = false;
                for (s32 row : rows)
                {
                    for (size_t j = 0; j < tlvs.size() && !found; j++)
                    {
                        const PlatformTlv& other = tlvs[j];
                        if (other.mIsLift && other.mIsStartPoint && other.mCameraX == tlv.mCameraX && other.mCameraY == tlv.mCameraY + row
                            && std::abs(other.mRect.mX - tlv.mRect.mX) < 5 && (game == Game::eAo || other.mLiftId == tlv.mLiftId))
                        {
                            source = j;
                            found = true;
                        }
                    }
                    if (found)
                    {
                        break;
                    }
                }
            }
            auto it = firstKeyOfLift.find(source);
            if (it == firstKeyOfLift.end() || tlv.mKey < it->second)
            {
                firstKeyOfLift[source] = tlv.mKey;
            }
        }
        for (const auto& lift : firstKeyOfLift)
        {
            platforms.push_back(PlatformAt(tlvs[lift.first], lift.second));
        }
        return platforms;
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

    static s32 OriginalX(const FloorRule& rule, const Rect& original)
    {
        return (rule.mOriginalXFromMiddle ? original.mX + original.mW / 2 : original.mX + rule.mOriginalXOffset) + rule.mOriginalXShift;
    }

    std::vector<GridFloor> GridFloors(Game game, bool halfScale, const Rect& rect, s32 cameraLeft, const std::vector<PathLine>& lines)
    {
        const CollisionMask& mask = halfScale ? kBgFloor : kFgFloor;
        std::vector<GridFloor> result;
        for (s32 x = rect.mX; x <= rect.mX + rect.mW; x++)
        {
            if (SnapX(game, halfScale, x, cameraLeft, true) != x)
            {
                continue;
            }
            FP hitX = {};
            FP hitY = {};
            if (CollisionRaycast::Cast(lines.data(), static_cast<s32>(lines.size()), FP_FromInteger(x), FP_FromInteger(rect.mY), FP_FromInteger(x), FP_FromInteger(rect.Bottom()), &hitX, &hitY, mask) >= 0)
            {
                result.push_back({x, (hitY.fpValue + 0xFFFF) >> 16});
            }
        }
        return result;
    }

    // A well: see FloorRule::mWell
    static Result PlaceWell(Game game, bool halfScale, const Rect& rect, s32 cameraLeft, const std::vector<PathLine>& lines)
    {
        const s32 middle = rect.mX + rect.mW / 2;
        bool found = false;
        GridFloor best;
        for (const GridFloor& floor : GridFloors(game, halfScale, rect, cameraLeft, lines))
        {
            if (!found || std::abs(floor.mX - middle) < std::abs(best.mX - middle))
            {
                found = true;
                best = floor;
            }
        }
        Result result;
        result.mRect = rect;
        if (!found)
        {
            // Entered by falling in: it keeps its rectangle and needs no floor
            result.mPlaced = false;
            result.mReason = "No floor under a grid position inside the well";
            return result;
        }
        result.mPlaced = true;
        result.mRect.mW = halfScale ? 13 : 25;
        result.mRect.mX = best.mX - result.mRect.mW / 2;
        result.mRect.mY = best.mY - rect.mH;
        return result;
    }

    Result PlaceOriginal(Game game, const FloorRule& rule, bool halfScale, const Rect& original, s32 cameraLeft, const std::vector<PathLine>& staticLines,
                         const std::vector<Platform>& platforms, const std::string& objectKey, bool asOriginalOrder, s32 cameraBottom)
    {
        if (rule.mWell)
        {
            return PlaceWell(game, halfScale, original, cameraLeft, LinesSeenBy(staticLines, platforms, objectKey, asOriginalOrder));
        }
        if (rule.mFixedOffset)
        {
            Result fixed;
            fixed.mPlaced = true;
            fixed.mRect = original;
            fixed.mRect.mX = original.mX + (rule.mFixedXMiddle ? original.mW / 2 : rule.mFixedDx) - original.mW / 2;
            fixed.mRect.mY = original.mY + (rule.mFixedYMiddle ? original.mH / 2 : rule.mFixedDy) - original.mH;
            return fixed;
        }

        const std::vector<PathLine> lines = LinesSeenBy(staticLines, platforms, objectKey, asOriginalOrder);
        const s32 originalX = OriginalX(rule, original);
        // With no floor the original game starts the thing at (x, top + the type's offset) and it falls: the rectangle is put there
        const s32 noFloorDy = rule.mNoFloorDyScaled && halfScale ? rule.mNoFloorDy / 2 : rule.mNoFloorDy;
        Rect falling = original;
        falling.mY = original.mY + noFloorDy - original.mH + (rule.mRayStartFromMiddleY ? original.mH / 2 : 0);
        falling.mX = (rule.mSnapsToGrid || rule.mSnapBeforeRay ? SnapX(game, halfScale, originalX, cameraLeft) : originalX) - original.mW / 2;

        const s32 top = original.mY + rule.mRayStartDy + (rule.mRayStartFromMiddleY ? original.mH / 2 : 0);
        const Rect diagonal = original;
        if (rule.mSnapBeforeRay)
        {
            // The floor is looked for at the snapped x
            return Find(game, rule, halfScale, SnapX(game, halfScale, originalX, cameraLeft), top, original, falling, 0, cameraLeft, lines);
        }

        // The original rule: the ray at the unsnapped x finds the floor, then x is put on the grid
        const s32 length = rule.mRayToCameraBottom && cameraBottom > top ? cameraBottom - top : 0;
        Result r = Find(game, rule, halfScale, originalX, top, original, falling, 0, cameraLeft, lines, length, rule.mDiagonalRay ? &diagonal : nullptr);
        bool maskHalf = halfScale;
        bool useMaskOverride = false;
        if (!r.mPlaced && rule.mTryOtherScale)
        {
            maskHalf = !halfScale;
            useMaskOverride = true;
            r = Find(game, rule, halfScale, originalX, top, original, falling, 0, cameraLeft, lines, length, nullptr, maskHalf, useMaskOverride);
        }
        if (!r.mPlaced && rule.mRayToCameraBottom)
        {
            // A door with no floor under it does not exist in the data (the game would stop): left as it is
            r.mRect = original;
        }
        if (!r.mPlaced)
        {
            return r;
        }

        // The game kept the y of the hit at the unsnapped x, so on a slope a thing stood slightly off its line. The rectangle says where it stands, so the
        // y is the line's at the x it stands at: the floor again, at the snapped x, near where the old rule put it (a slope moves it by slope * the snap).
        const s32 standingX = r.mRect.MidX();
        const s32 band = 12;
        Rect around = r.mRect;
        const Result onLine = Find(game, rule, halfScale, standingX, r.mRect.Bottom() - band, around, around, 0, cameraLeft, lines, 2 * band, nullptr, maskHalf, useMaskOverride);
        return onLine.mPlaced ? onLine : r;
    }

    Result Place(Game game, const FloorRule& rule, bool halfScale, const Rect& rect, s32 cameraLeft, const std::vector<PathLine>& staticLines, const std::vector<Platform>& platforms)
    {
        if (rule.mWell)
        {
            return PlaceWell(game, halfScale, rect, cameraLeft, LinesSeenBy(staticLines, platforms, std::string(), false));
        }
        if (rule.mFixedOffset)
        {
            Result fixed;
            fixed.mPlaced = true;
            fixed.mRect = rect;
            return fixed;
        }
        const std::vector<PathLine> lines = LinesSeenBy(staticLines, platforms, std::string(), false);
        // With no floor the rectangle stays where it was dropped (the editor shows it as an error). One more below than the original rule's reach:
        // the bottom of a placed rectangle is its floor's y rounded down, which can be just short of a sloped floor's y.
        // The ray starts at the top, or, for a rectangle taller than the ray is long, that far above the bottom (a placed rectangle has its bottom on the floor)
        const s32 start = rule.mYAboveFloor ? rect.Bottom() : std::max(rect.mY, rect.Bottom() - rule.mRayLength);
        Result r = Find(game, rule, halfScale, rect.MidX(), start, rect, rect, 1, cameraLeft, lines);
        if (!r.mPlaced && rule.mTryOtherScale)
        {
            r = Find(game, rule, halfScale, rect.MidX(), start, rect, rect, 1, cameraLeft, lines, 0, nullptr, !halfScale, true);
        }
        return r;
    }

    static std::string CheckStandingOn(Game game, const FloorRule& rule, bool halfScale, const Rect& rect, s32 cameraLeft, const std::vector<PathLine>& lines, const std::vector<Platform>& platforms)
    {
        const Result r = Place(game, rule, halfScale, rect, cameraLeft, lines, platforms);
        if (!r.mPlaced)
        {
            return rule.mFloorOptional ? std::string() : r.mReason;
        }
        // A pixel off is not worth a flag: a floor 1 below what the original found missing (it is within the one more of reach Place has)
        if (!(r.mRect == rect) && !(r.mRect.mX == rect.mX && std::abs(r.mRect.mY - rect.mY) <= 1))
        {
            return "Not standing on a floor: the floor is at y " + std::to_string(r.mRect.Bottom()) + ", the object is at y " + std::to_string(rect.Bottom());
        }
        return std::string();
    }

    std::string CheckStanding(Game game, const FloorRule& rule, bool halfScale, const Rect& rect, s32 cameraLeft, const std::vector<PathLine>& lines, const std::vector<Platform>& platforms)
    {
        const std::string problem = CheckStandingOn(game, rule, halfScale, rect, cameraLeft, lines, platforms);
        if (problem.empty() || platforms.empty())
        {
            return problem;
        }
        // The converter only counted the platforms the original game had made first, so a thing standing where it put it is also right without them
        return CheckStandingOn(game, rule, halfScale, rect, cameraLeft, lines, {}).empty() ? std::string() : problem;
    }
}
