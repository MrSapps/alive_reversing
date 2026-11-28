#include "Placement.hpp"
#include "SligInit.hpp"
#include "SlogInit.hpp"
#include <algorithm>
#include <cstdlib>
#include "../CollisionRaycast.hpp"
#include "../FixedPoint.hpp"
#include "../Grid.hpp"

namespace Placement
{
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
            rule = SligInit::Rule();
        }
        else if (name == "slog")
        {
            rule = SlogInit::Rule(game);
        }
        else if (name == "scrab")
        {
            // AE: AliveLibAE/Scrab.cpp:127 and OnFloor (:473): x = left + 12, ray 30 down from the top, floor by scale.
            // AO: AliveLibAO/Scrab.cpp:64 and :99: the same.
            // x is put on the grid when the floor is found (OnFloor, then ToStand: AliveLibAE/Scrab.cpp:3297, AliveLibAO/Scrab.cpp:388 end with MapFollowMe): the original levels
            // had their Scrabs on the grid already, so only a Scrab placed in the editor shows it.
            rule.mRayLength = 30;
            rule.mSnapsToGrid = true;
            rule.mSnapOnlyWithFloor = true;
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

    static s32 OriginalX(const FloorRule& rule, const Rect& original)
    {
        return (rule.mOriginalXFromMiddle ? original.mX + original.mW / 2 : original.mX + rule.mOriginalXOffset) + rule.mOriginalXShift;
    }

    static const CollisionMask& MaskOf(const FloorRule& rule, bool halfScale)
    {
        const bool background = rule.mFloorByScale && halfScale;
        return rule.mFloorCeilingOrWalls ? (background ? kBgFloorCeilingOrWalls : kFgFloorCeilingOrWalls) : rule.mWallsOrFloor ? (background ? kBgWallsOrFloor : kFgWallsOrFloor) : (background ? kBgFloor : kFgFloor);
    }

    static s32 Rounded(FP y)
    {
        // The hit is cut to 1/32 by the game's fixed point, rounded to the nearest whole number here
        return (y.fpValue + 0x8000) >> 16;
    }

    // What the game's constructor does with a rectangle: the floor ray from where its rule starts it (the rectangle as it is: an original is as authored). The game keeps the
    // y of the hit; this is it, to the bit.
    struct Spawn final
    {
        bool mFound = false;
        FP mHitY = {};
        s32 mLineIndex = -1;
    };

    static Spawn SpawnOf(Game game, const FloorRule& rule, bool halfScale, const Rect& rect, s32 cameraLeft, const PathLine* pLines, s32 lineCount, s32 extraReach = 0, s32 startBack = 0)
    {
        const s32 originalX = OriginalX(rule, rect);
        const s32 rayX = rule.mSnapBeforeRay ? SnapX(game, halfScale, originalX, cameraLeft) : originalX;
        const s32 top = rect.mY + rule.mRayStartDy + (rule.mRayStartFromMiddleY ? rect.mH / 2 : 0) - startBack;
        FP hitX = {};
        Spawn spawn;
        const s32 index = rule.mDiagonalRay ? CollisionRaycast::Cast(pLines, lineCount, FP_FromInteger(rect.mX), FP_FromInteger(top), FP_FromInteger(rect.mX + rect.mW), FP_FromInteger(rect.Bottom()), &hitX, &spawn.mHitY, MaskOf(rule, halfScale))
                                           : CollisionRaycast::Cast(pLines, lineCount, FP_FromInteger(rayX), FP_FromInteger(top), FP_FromInteger(rayX), FP_FromInteger(top + RayLength(rule, halfScale) + extraReach + startBack), &hitX, &spawn.mHitY, MaskOf(rule, halfScale));
        spawn.mFound = index >= 0;
        spawn.mLineIndex = index;
        return spawn;
    }

    // A rule whose rectangle is not changed to put its bottom on the floor, because the ray itself uses more of the rectangle than its top and its x: a Mudokon's runs across it
    // from corner to corner, a status light's starts at its middle
    static bool KeepsRect(const FloorRule& rule)
    {
        return rule.mDiagonalRay || rule.mYAboveFloor != 0;
    }

    static std::string NoFloorReason(const FloorRule& rule, bool halfScale)
    {
        return "No floor within " + std::to_string(RayLength(rule, halfScale)) + " below";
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

    // How far below its floor an original door's rectangle ends, most often (AE 289 of 452, AO 82 of 137 are 5; they run from 1 to 15): the door's exit ray (Abe.cpp, from the TLV's top
    // to its bottom) is cut towards its start by up to its length / 256, so a rectangle placed here gives Abe the exit y an original door gives.
    static const s32 kDoorBottomBelowFloor = 5;

    // The floor the door constructor finds: the long ray from the top of the rectangle at its middle (AO: then the other scale's), as Door.cpp casts it
    static bool DoorFloor(Game game, bool halfScale, const Rect& rect, s32 rayEnd, const std::vector<PathLine>& lines, s32& floorY)
    {
        const s32 x = rect.mX + rect.mW / 2;
        for (const bool other : {false, true})
        {
            if (other && game != Game::eAo)
            {
                break;
            }
            FP hitX = {};
            FP hitY = {};
            const bool half = other ? !halfScale : halfScale;
            if (CollisionRaycast::Cast(lines.data(), static_cast<s32>(lines.size()), FP_FromInteger(x), FP_FromInteger(rect.mY), FP_FromInteger(x), FP_FromInteger(rayEnd), &hitX, &hitY, half ? kBgFloorCeilingOrWalls : kFgFloorCeilingOrWalls) >= 0)
            {
                floorY = (hitY.fpValue + 0xFFFF) >> 16;
                return true;
            }
        }
        return false;
    }

    // A door: see FloorRule::mDoorBottom. An original keeps its rectangle (but for the cut of PlaceOne, which the converter only uses for the authoring fixes) and is placed if the
    // game finds a floor under it. A rectangle dropped in the editor gets its bottom kDoorBottomBelowFloor below the floor under its middle.
    static Result PlaceDoor(Game game, const FloorRule& rule, bool halfScale, const Rect& rect, s32 cameraLeft, const std::vector<PathLine>& lines, s32 rayEnd, bool original)
    {
        Result result = PlaceOne(game, rule, halfScale, rect, cameraLeft, lines);
        s32 floorY = 0;
        if (!DoorFloor(game, halfScale, result.mRect, rayEnd, lines, floorY))
        {
            result.mPlaced = false;
            result.mReason = "No floor under the door";
            return result;
        }
        result.mPlaced = true;
        if (!original)
        {
            result.mRect.mH = floorY + kDoorBottomBelowFloor - result.mRect.mY;
        }
        return result;
    }

    Result PlaceOriginal(Game game, const FloorRule& rule, bool halfScale, const Rect& original, s32 cameraLeft, const std::vector<PathLine>& staticLines,
                         const std::vector<Platform>& platforms, const std::string& objectKey, bool asOriginalOrder, s32 cameraBottom)
    {
        if (rule.mDoorBottom)
        {
            return PlaceDoor(game, rule, halfScale, original, cameraLeft, LinesSeenBy(staticLines, platforms, objectKey, asOriginalOrder), cameraBottom > original.mY ? cameraBottom : original.mY + rule.mRayLength, true);
        }
        if (rule.mOnePosition)
        {
            return PlaceOne(game, rule, halfScale, original, cameraLeft, LinesSeenBy(staticLines, platforms, objectKey, asOriginalOrder));
        }
        // The rectangle stays as authored but for its bottom, which goes to the floor the game's ray finds: the game finds it again from the same left, right and top, so
        // everything it works out from them (x, the snap, the y with the fixed point's cut) comes out as it always did
        Result result;
        result.mRect = original;
        if (rule.mFixedOffset)
        {
            // No floor is looked for: the thing is at a fixed offset from the rectangle, which says nothing more
            result.mPlaced = true;
            return result;
        }
        const std::vector<PathLine> seenLines = LinesSeenBy(staticLines, platforms, objectKey, asOriginalOrder);
        const Spawn spawn = SpawnOf(game, rule, halfScale, original, cameraLeft, seenLines.data(), static_cast<s32>(seenLines.size()));
        if (!spawn.mFound)
        {
            result.mPlaced = false;
            result.mReason = NoFloorReason(rule, halfScale);
            return result;
        }
        result.mPlaced = true;
        return result;
    }

    Result Place(Game game, const FloorRule& rule, bool halfScale, const Rect& rect, s32 cameraLeft, const std::vector<PathLine>& staticLines, const std::vector<Platform>& platforms)
    {
        if (rule.mDoorBottom)
        {
            return PlaceDoor(game, rule, halfScale, rect, cameraLeft, LinesSeenBy(staticLines, platforms, std::string(), false), rect.mY + rule.mRayLength, false);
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
        // Where the game will put it from this rectangle, on the grid if its rule snaps. The rectangle made has that x from its left, its middle or its offset as the rule
        // has it, and the floor is looked for at that x
        const s32 x0 = OriginalX(rule, rect);
        const s32 x = rule.mSnapsToGrid || rule.mSnapBeforeRay ? SnapX(game, halfScale, x0, cameraLeft) : x0;
        const s32 length = RayLength(rule, halfScale);
        // From the top, as the game's ray starts (an original rectangle's bottom can be anywhere: it is not looked at); one more than the game's reach, because the bottom of a placed
        // rectangle is its floor's y rounded, which can be just short of a sloped floor's y
        const s32 start = rule.mYAboveFloor ? rect.Bottom() : rect.mY;
        FP hitX = {};
        FP hitY = {};
        Result result;
        result.mRect = rect;
        if (CollisionRaycast::Cast(lines.data(), static_cast<s32>(lines.size()), FP_FromInteger(x), FP_FromInteger(start), FP_FromInteger(x), FP_FromInteger(start + length + 1), &hitX, &hitY, MaskOf(rule, halfScale)) < 0)
        {
            result.mPlaced = false;
            result.mReason = NoFloorReason(rule, halfScale);
            return result;
        }
        result.mPlaced = true;
        const s32 floorY = Rounded(hitY);
        const s32 shiftAndOffset = rule.mOriginalXShift + (rule.mOriginalXFromMiddle ? rect.mW / 2 : rule.mOriginalXOffset);
        result.mRect.mX = x - shiftAndOffset;
        if (rule.mYAboveFloor)
        {
            // The light is that far above the floor; the game's ray starts at the middle of the rectangle, which is put one above the light so the floor is within its reach
            const s32 above = halfScale ? rule.mYAboveFloor / 2 : rule.mYAboveFloor;
            result.mRect.mY = floorY - above + 1 - rect.mH / 2;
        }
        else if (rule.mDiagonalRay)
        {
            // The ray goes from the top left to the bottom right: the bottom is just below the floor so it crosses it
            result.mRect.mY = floorY + 2 - rect.mH;
        }
        else
        {
            // The bottom on the floor, the top as far above as the rectangle is tall, but no further than the game's ray reaches from there
            const s32 reach = std::max(2, length + rule.mRayStartDy);
            const s32 height = std::min(rect.mH, reach - 1);
            result.mRect.mY = floorY - height;
            result.mRect.mH = height;
        }
        return result;
    }

    Standing StandingOf(Game game, const FloorRule& rule, bool halfScale, const Rect& rect, s32 cameraLeft, const std::vector<PathLine>& staticLines, const std::vector<Platform>& platforms)
    {
        Standing standing;
        if (rule.mFixedOffset)
        {
            standing.mFound = true;
            standing.mX = rect.mX + (rule.mFixedXMiddle ? rect.mW / 2 : rule.mFixedDx);
            standing.mY = rect.mY + (rule.mFixedYMiddle ? rect.mH / 2 : rule.mFixedDy);
            standing.mYFixed = standing.mY << 16;
            return standing;
        }
        if (rule.mDoorBottom)
        {
            // The door object (Door.cpp SetDoorPosition): x is the snapped middle, y the long ray's hit (its end is the bottom of the camera cell the TLV's top is in) less 12 * scale.
            // The level's adjustments (Barracks +14, Bonewerkz +10, times the scale) and the TLV's door offsets are not here: they are not in a rectangle.
            const std::vector<PathLine> seen = LinesSeenBy(staticLines, platforms, std::string(), false);
            const s32 cell = game == Game::eAe ? 260 : 480;
            const s32 rayEnd = (rect.mY / cell) * cell + (game == Game::eAe ? 240 : 480);
            standing.mX = SnapX(game, halfScale, rect.mX + rect.mW / 2, cameraLeft, true);
            standing.mY = rect.mY;
            standing.mYFixed = standing.mY << 16;
            for (const bool other : {false, true})
            {
                if (other && game != Game::eAo)
                {
                    break;
                }
                FP hitX = {};
                FP hitY = {};
                const bool half = other ? !halfScale : halfScale;
                if (CollisionRaycast::Cast(seen.data(), static_cast<s32>(seen.size()), FP_FromInteger(rect.mX + rect.mW / 2), FP_FromInteger(rect.mY), FP_FromInteger(rect.mX + rect.mW / 2), FP_FromInteger(rayEnd), &hitX, &hitY, half ? kBgFloorCeilingOrWalls : kFgFloorCeilingOrWalls) >= 0)
                {
                    standing.mFound = true;
                    standing.mYFixed = hitY.fpValue - ((halfScale ? 6 : 12) << 16);
                    standing.mY = (standing.mYFixed + 0x8000) >> 16;
                    break;
                }
            }
            return standing;
        }
        const std::vector<PathLine> seenLines = LinesSeenBy(staticLines, platforms, std::string(), false);
        return StandingOfLines(game, rule, halfScale, rect, cameraLeft, CollisionLineView{seenLines.data(), static_cast<s32>(seenLines.size())});
    }

    Standing StandingBelow(const FloorRule& rule, bool halfScale, FP x, FP y, const CollisionLineView& lines)
    {
        Standing standing;
        standing.mX = FP_GetExponent(x);
        standing.mY = FP_GetExponent(y);
        standing.mYFixed = y.fpValue;
        FP hitX = {};
        FP hitY = {};
        const s32 index = CollisionRaycast::Cast(lines.mLines, lines.mCount, x, y, x, y + FP_FromInteger(RayLength(rule, halfScale)), &hitX, &hitY, MaskOf(rule, halfScale));
        if (index >= 0)
        {
            standing.mFound = true;
            standing.mLineIndex = index;
            standing.mYFixed = hitY.fpValue;
            standing.mY = Rounded(hitY);
        }
        return standing;
    }

    // The ray rules (everything but a door and a fixed offset) on the lines as they are: what the game's constructors call (the game's own collision array, with its platforms in it)
    Standing StandingOfLines(Game game, const FloorRule& rule, bool halfScale, const Rect& rect, s32 cameraLeft, const CollisionLineView& lines)
    {
        Standing standing;
        const s32 x0 = OriginalX(rule, rect);
        standing.mX = (rule.mSnapsToGrid && !rule.mSnapOnlyWithFloor) || rule.mSnapBeforeRay ? SnapX(game, halfScale, x0, cameraLeft) : x0;
        standing.mY = rect.mY + (rule.mNoFloorDyScaled && halfScale ? rule.mNoFloorDy / 2 : rule.mNoFloorDy) + (rule.mRayStartFromMiddleY ? rect.mH / 2 : 0);
        standing.mYFixed = standing.mY << 16;
        const Spawn spawn = SpawnOf(game, rule, halfScale, rect, cameraLeft, lines.mLines, lines.mCount);
        if (spawn.mFound)
        {
            standing.mFound = true;
            standing.mLineIndex = spawn.mLineIndex;
            if (rule.mSnapOnlyWithFloor)
            {
                standing.mX = SnapX(game, halfScale, x0, cameraLeft);
            }
            standing.mY = Rounded(spawn.mHitY) - (rule.mYAboveFloor ? (halfScale ? rule.mYAboveFloor / 2 : rule.mYAboveFloor) : 0);
            standing.mYFixed = spawn.mHitY.fpValue - ((rule.mYAboveFloor ? (halfScale ? rule.mYAboveFloor / 2 : rule.mYAboveFloor) : 0) << 16);
        }
        return standing;
    }

    static std::string CheckStandingOn(Game game, const FloorRule& rule, bool halfScale, const Rect& rect, s32 cameraLeft, const std::vector<PathLine>& lines)
    {
        if (rule.mFixedOffset)
        {
            return std::string();
        }
        if (rule.mDoorBottom)
        {
            // A door stands where the game's ray finds a floor, which is no lower than the rectangle's bottom (a pixel of slack)
            s32 floorY = 0;
            if (!DoorFloor(game, halfScale, rect, rect.mY + rule.mRayLength, lines, floorY))
            {
                return "No floor under the door";
            }
            if (floorY > rect.Bottom() + 1)
            {
                return "Not standing on a floor: the floor is at y " + std::to_string(floorY) + ", the door ends at y " + std::to_string(rect.Bottom());
            }
            return std::string();
        }
        if (rule.mOnePosition)
        {
            return std::string();
        }
        // A floor one beyond the game's reach, or one just above the top of the rectangle, is a pixel off, not worth a flag (the game found none and the thing falls that pixel)
        Spawn spawn = SpawnOf(game, rule, halfScale, rect, cameraLeft, lines.data(), static_cast<s32>(lines.size()));
        if (!spawn.mFound)
        {
            spawn = SpawnOf(game, rule, halfScale, rect, cameraLeft, lines.data(), static_cast<s32>(lines.size()), 1, 1);
        }
        if (!spawn.mFound)
        {
            return rule.mFloorOptional ? std::string() : NoFloorReason(rule, halfScale);
        }
        // The game's ray finds a floor from the rectangle as it is: the thing stands on it there, wherever the rectangle's bottom is (it is the top that the ray starts at)
        return std::string();
    }

    std::string CheckStanding(Game game, const FloorRule& rule, bool halfScale, const Rect& rect, s32 cameraLeft, const std::vector<PathLine>& lines, const std::vector<Platform>& platforms)
    {
        const std::string problem = CheckStandingOn(game, rule, halfScale, rect, cameraLeft, LinesSeenBy(lines, platforms, std::string(), false));
        if (problem.empty() || platforms.empty())
        {
            return problem;
        }
        // The converter only counted the platforms the original game had made first, so a thing standing where it put it is also right without them; if it is not,
        // it is what it would be without them that is said
        return CheckStandingOn(game, rule, halfScale, rect, cameraLeft, lines);
    }
}
