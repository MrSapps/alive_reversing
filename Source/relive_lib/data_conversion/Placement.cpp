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
        else if (name == "door" || name == "well_local" || name == "well_express")
        {
            // Abe uses a door standing inside its rectangle with Up (AE Abe.cpp:2465, AO :3605; AO RunTryEnterDoor and RunTryEnterWell running or jumping), a well likewise
            // (AE :2490, 2866-2895). The door object itself is made from the rectangle's middle and top by the game, which is why they are left as they are.
            rule.mOnePosition = true;
            // (mWellOnFloor is not set: wells keep their authored rectangles, baked or not; the rule is for the rectangle rework, see Source/Tools/editor/WELL_BAKE_NOTES.md)
            rule.mWellOnFloor = false;
            rule.mIsDoor = name == "door";
            rule.mDoorBottom = rule.mIsDoor;
            rule.mRayLength = ae ? 240 : 480;
            rule.mFloorOptional = !rule.mIsDoor;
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

    static Result Find(Game game, const FloorRule& rule, bool halfScale, s32 rayX, s32 top, const Rect& shape, const Rect& onFailure, s32 rayExtra, s32 cameraLeft, const std::vector<PathLine>& lines, s32 rayLengthOverride = 0, const Rect* pDiagonal = nullptr)
    {
        const bool background = rule.mFloorByScale && halfScale;
        const CollisionMask& mask = rule.mFloorCeilingOrWalls ? (background ? kBgFloorCeilingOrWalls : kFgFloorCeilingOrWalls) : rule.mWallsOrFloor ? (background ? kBgWallsOrFloor : kFgWallsOrFloor) : (background ? kBgFloor : kFgFloor);

        FP hitX = {};
        FP hitY = {};
        const s32 index = CollisionRaycast::Cast(lines.data(), static_cast<s32>(lines.size()), FP_FromInteger(pDiagonal ? pDiagonal->mX : rayX), FP_FromInteger(top), pDiagonal ? FP_FromInteger(pDiagonal->mX + pDiagonal->mW) : FP_FromInteger(rayX), pDiagonal ? FP_FromInteger(pDiagonal->mY + pDiagonal->mH) : FP_FromInteger(top + (rayLengthOverride ? rayLengthOverride : RayLength(rule, halfScale)) + rayExtra), &hitX, &hitY, mask);

        const s32 x = rule.mSnapsToGrid ? SnapX(game, halfScale, rayX, cameraLeft) : rayX;

        Result result;
        result.mRect.mW = shape.mW;
        result.mRect.mH = shape.mH;
        result.mRect.mX = x - shape.mW / 2;
        if (index < 0)
        {
            result.mPlaced = false;
            result.mRect = onFailure;
            result.mReason = "No floor within " + std::to_string(RayLength(rule, halfScale)) + " below";
            return result;
        }

        // y is a whole number in the level: the hit is cut to 1/32 by the game's fixed point, rounded to the nearest here
        const s32 y = (hitY.fpValue + 0x8000) >> 16;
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

    std::vector<UsablePosition> UsablePositions(Game game, bool isDoor, bool halfScale, const Rect& rect, s32 cameraLeft, const std::vector<PathLine>& lines)
    {
        std::vector<UsablePosition> result;
        const s32 doorX = SnapX(game, halfScale, rect.mX + rect.mW / 2, cameraLeft, true);
        for (const bool half : {false, true})
        {
            if (!isDoor && half != halfScale)
            {
                continue;
            }
            const CollisionMask& mask = half ? kBgFloor : kFgFloor;
            for (s32 x = rect.mX; x <= rect.mX + rect.mW; x++)
            {
                if (SnapX(game, half, x, cameraLeft, true) != x || (isDoor && game == Game::eAe && std::abs(x - doorX) >= 15))
                {
                    continue;
                }
                // A floor of the scale whose y is inside the rectangle (the lookup is the point where Abe's feet are)
                FP hitX = {};
                FP hitY = {};
                if (CollisionRaycast::Cast(lines.data(), static_cast<s32>(lines.size()), FP_FromInteger(x), FP_FromInteger(rect.mY), FP_FromInteger(x), FP_FromInteger(rect.Bottom()), &hitX, &hitY, mask) >= 0)
                {
                    result.push_back({x, half});
                }
            }
        }
        return result;
    }

    // A well with no picture of its own: see FloorRule::mWellOnFloor
    static Result PlaceWellOnFloor(Game game, bool halfScale, const Rect& rect, s32 cameraLeft, const std::vector<PathLine>& lines)
    {
        const CollisionMask& mask = halfScale ? kBgFloor : kFgFloor;
        const s32 middle = rect.mX + rect.mW / 2;
        bool found = false;
        s32 bestX = 0;
        s32 bestY = 0;
        for (s32 x = rect.mX; x <= rect.mX + rect.mW; x++)
        {
            if (SnapX(game, halfScale, x, cameraLeft, true) != x)
            {
                continue;
            }
            FP hitX = {};
            FP hitY = {};
            if (CollisionRaycast::Cast(lines.data(), static_cast<s32>(lines.size()), FP_FromInteger(x), FP_FromInteger(rect.mY), FP_FromInteger(x), FP_FromInteger(rect.Bottom()), &hitX, &hitY, mask) < 0)
            {
                continue;
            }
            if (!found || std::abs(x - middle) < std::abs(bestX - middle))
            {
                found = true;
                bestX = x;
                bestY = (hitY.fpValue + 0xFFFF) >> 16;
            }
        }
        Result result;
        result.mRect = rect;
        if (!found)
        {
            result.mPlaced = false;
            result.mReason = "No floor under a grid position inside the well";
            return result;
        }
        result.mPlaced = true;
        result.mRect.mW = halfScale ? 13 : 25;
        result.mRect.mX = bestX - result.mRect.mW / 2;
        result.mRect.mY = bestY - rect.mH;
        return result;
    }

    // A door or a well: see FloorRule::mOnePosition
    static Result PlaceOne(Game game, const FloorRule& rule, bool halfScale, const Rect& rect, s32 cameraLeft, const std::vector<PathLine>& lines)
    {
        Result result;
        result.mPlaced = true;
        result.mRect = rect;
        const std::vector<UsablePosition> positions = UsablePositions(game, rule.mIsDoor, halfScale, rect, cameraLeft, lines);
        std::vector<s32> xs;
        for (const UsablePosition& p : positions)
        {
            if (std::find(xs.begin(), xs.end(), p.mX) == xs.end())
            {
                xs.push_back(p.mX);
            }
        }
        if (xs.size() <= 1)
        {
            return result;
        }
        // The one that stays: the door's own x, or the position nearest the middle of a well
        const s32 target = rule.mIsDoor ? SnapX(game, halfScale, rect.mX + rect.mW / 2, cameraLeft, true) : rect.mX + rect.mW / 2;
        s32 chosen = xs[0];
        for (s32 x : xs)
        {
            if (std::abs(x - target) < std::abs(chosen - target))
            {
                chosen = x;
            }
        }
        for (s32 x : xs)
        {
            if (x < chosen)
            {
                result.mRect.mW -= std::max(0, x + 1 - result.mRect.mX);
                result.mRect.mX = std::max(result.mRect.mX, x + 1);
            }
        }
        for (s32 x : xs)
        {
            if (x > chosen)
            {
                const s32 right = result.mRect.mX + result.mRect.mW;
                result.mRect.mW = std::min(right, x - 1) - result.mRect.mX;
            }
        }
        return result;
    }

    // The line the door constructor finds: a short ray from three above the rectangle's bottom to half a pixel below it, at the middle of the rectangle, the floor, ceiling
    // and walls of the door's scale (AO: then the other scale's); the same lookup is in relive_lib/GameObjects/Door.cpp
    static bool DoorLookup(bool halfScale, bool tryOther, s32 x, s32 bottom, const std::vector<PathLine>& lines, bool& otherScale)
    {
        for (const bool other : {false, true})
        {
            if (other && !tryOther)
            {
                break;
            }
            const bool half = other ? !halfScale : halfScale;
            FP hitX = {};
            FP hitY = {};
            if (CollisionRaycast::Cast(lines.data(), static_cast<s32>(lines.size()), FP_FromInteger(x), FP_FromInteger(bottom - 3), FP_FromInteger(x), FP_FromInteger(bottom) + FP_FromDouble(0.5), &hitX, &hitY, half ? kBgFloorCeilingOrWalls : kFgFloorCeilingOrWalls) >= 0)
            {
                otherScale = other;
                return true;
            }
        }
        return false;
    }

    // A door: see FloorRule::mDoorBottom. Left, right and top stay as authored (but for the cut of PlaceOne), the bottom is the floor under the middle.
    static Result PlaceDoor(Game game, const FloorRule& rule, bool halfScale, const Rect& rect, s32 cameraLeft, const std::vector<PathLine>& lines, s32 rayEnd)
    {
        Result result = PlaceOne(game, rule, halfScale, rect, cameraLeft, lines);
        const s32 x = result.mRect.mX + result.mRect.mW / 2;
        const bool tryOther = game == Game::eAo;
        bool found = false;
        FP hitY = {};
        for (const bool other : {false, true})
        {
            if (other && !tryOther)
            {
                break;
            }
            FP hitX = {};
            const bool half = other ? !halfScale : halfScale;
            if (CollisionRaycast::Cast(lines.data(), static_cast<s32>(lines.size()), FP_FromInteger(x), FP_FromInteger(result.mRect.mY), FP_FromInteger(x), FP_FromInteger(rayEnd), &hitX, &hitY, half ? kBgFloorCeilingOrWalls : kFgFloorCeilingOrWalls) >= 0)
            {
                found = true;
                break;
            }
        }
        if (!found)
        {
            result.mPlaced = false;
            result.mReason = "No floor under the door";
            return result;
        }
        // The long ray cuts its hit towards its start by up to a pixel or two: the floor is the whole number from there on that the constructor's short lookup finds. Abe
        // stands on the grid position of the door, which on a slope is a little lower than at the middle: the bottom has to reach it too, or he is outside the rectangle.
        const auto floorOf = [&](s32 atX, s32 from, bool& ok)
        {
            ok = false;
            FP y = {};
            for (const bool other : {false, true})
            {
                if (other && !tryOther)
                {
                    break;
                }
                FP hx = {};
                const bool half = other ? !halfScale : halfScale;
                if (CollisionRaycast::Cast(lines.data(), static_cast<s32>(lines.size()), FP_FromInteger(atX), FP_FromInteger(result.mRect.mY), FP_FromInteger(atX), FP_FromInteger(rayEnd), &hx, &y, half ? kBgFloorCeilingOrWalls : kFgFloorCeilingOrWalls) >= 0)
                {
                    ok = true;
                    break;
                }
            }
            (void) from;
            return ok ? ((y.fpValue + 0xFFFF) >> 16) : 0;
        };
        const s32 first = (hitY.fpValue + 0xFFFF) >> 16;
        s32 bottom = 0;
        for (s32 b = first; b <= first + 3 && !bottom; b++)
        {
            bool other = false;
            if (DoorLookup(halfScale, tryOther, x, b, lines, other))
            {
                bottom = b;
            }
        }
        if (bottom)
        {
            bool ok = false;
            const s32 snapped = SnapX(game, halfScale, x, cameraLeft, true);
            const s32 atSnapped = floorOf(snapped, 0, ok);
            if (ok && atSnapped > bottom && atSnapped <= bottom + 3)
            {
                bottom = atSnapped;
            }
            result.mPlaced = true;
            result.mRect.mH = bottom - result.mRect.mY;
            return result;
        }
        result.mPlaced = false;
        result.mReason = "No floor under the door";
        return result;
    }

    Result PlaceOriginal(Game game, const FloorRule& rule, bool halfScale, const Rect& original, s32 cameraLeft, const std::vector<PathLine>& staticLines,
                         const std::vector<Platform>& platforms, const std::string& objectKey, bool asOriginalOrder, s32 cameraBottom)
    {
        if (rule.mWellOnFloor)
        {
            return PlaceWellOnFloor(game, halfScale, original, cameraLeft, LinesSeenBy(staticLines, platforms, objectKey, asOriginalOrder));
        }
        if (rule.mDoorBottom)
        {
            return PlaceDoor(game, rule, halfScale, original, cameraLeft, LinesSeenBy(staticLines, platforms, objectKey, asOriginalOrder), cameraBottom > original.mY ? cameraBottom : original.mY + rule.mRayLength);
        }
        if (rule.mOnePosition)
        {
            return PlaceOne(game, rule, halfScale, original, cameraLeft, LinesSeenBy(staticLines, platforms, objectKey, asOriginalOrder));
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
        Result r = Find(game, rule, halfScale, originalX, top, original, falling, 0, cameraLeft, lines, 0, rule.mDiagonalRay ? &diagonal : nullptr);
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
        if (rule.mWellOnFloor)
        {
            return PlaceWellOnFloor(game, halfScale, rect, cameraLeft, LinesSeenBy(staticLines, platforms, std::string(), false));
        }
        if (rule.mDoorBottom)
        {
            return PlaceDoor(game, rule, halfScale, rect, cameraLeft, LinesSeenBy(staticLines, platforms, std::string(), false), rect.mY + rule.mRayLength);
        }
        if (rule.mOnePosition)
        {
            return PlaceOne(game, rule, halfScale, rect, cameraLeft, LinesSeenBy(staticLines, platforms, std::string(), false));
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
        return Find(game, rule, halfScale, rect.MidX(), start, rect, rect, 1, cameraLeft, lines);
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
