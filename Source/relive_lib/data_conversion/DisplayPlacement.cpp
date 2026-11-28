#include "DisplayPlacement.hpp"
#include <algorithm>
#include <cstdlib>
#include "../CollisionRaycast.hpp"
#include "../FixedPoint.hpp"
#include "../Grid.hpp"

// Paths are relative to Source/. AE and AO have their own object classes for most types, so each rule says where they differ.
namespace DisplayPlacement
{
    using Placement::Game;

    static bool Fact(const Placement::Facts& facts, const char* name, const char* value)
    {
        const auto it = facts.find(name);
        return it != facts.end() && it->second == value;
    }

    static s32 IntFact(const Placement::Facts& facts, const char* name, s32 defaultValue = 0)
    {
        const auto it = facts.find(name);
        return it == facts.end() ? defaultValue : std::atoi(it->second.c_str());
    }

    static Spot At(s32 x, s32 y)
    {
        Spot spot;
        spot.mOutcome = Outcome::eAt;
        spot.mXRaw = FP_FromInteger(x).fpValue;
        spot.mYRaw = FP_FromInteger(y).fpValue;
        return spot;
    }

    static Spot AtFp(FP x, FP y)
    {
        Spot spot;
        spot.mOutcome = Outcome::eAt;
        spot.mXRaw = x.fpValue;
        spot.mYRaw = y.fpValue;
        return spot;
    }

    static Spot Miss(const Object& o, const std::string& reason)
    {
        Spot spot = At(o.mRect.mX, o.mRect.mY);
        spot.mOutcome = Outcome::eNoHit;
        spot.mReason = reason;
        return spot;
    }

    // The scale as the game's fixed point value
    static FP ScaleOf(const Object& o)
    {
        return o.mHalfScale ? FP_FromDouble(0.5) : FP_FromInteger(1);
    }

    // A ray against the lines; returns the index of the line hit (-1 if none) and where
    static s32 Cast(const std::vector<PathLine>& lines, FP x1, FP y1, FP x2, FP y2, const CollisionMask& mask, FP& hitX, FP& hitY)
    {
        hitX = {};
        hitY = {};
        return CollisionRaycast::Cast(lines.data(), static_cast<s32>(lines.size()), x1, y1, x2, y2, &hitX, &hitY, mask);
    }

    static const CollisionMask kTrackLines(eLineTypes::eTrackLine_8);

    static bool IsAe(const Object& o)
    {
        return o.mGame == Game::eAe;
    }

    // ---- the animation constants -------------------------------------------------------------------------------------------------------------------
    // The platform animations' first frame's bound min y (PlatformBase.cpp:117: y = top + FP_NoFractional(-boundMin.y * scale)). They are in the converted
    // animation json (frame 0, "bound_min"); the values here were read from there and are checked against the spawn dump by the dump test.

    s32 TrapDoorBoundMinY(Game game, const std::string& level)
    {
        if (game == Game::eAe)
        {
            // Trap_Door and Trap_Door_Tribal: -83
            return 83;
        }
        // AliveLibAO TrapDoor level table (relive_lib/GameObjects/TrapDoor.cpp:15-31, :61-100): R1 for the Rupture Farms levels, Desert for Scrabania, Lines otherwise
        if (level == "rupture_farms" || level == "rupture_farms_return" || level == "board_room")
        {
            return 81;
        }
        if (level == "scrabania" || level == "scrabania_temple" || level == "scrabania_temple_escape")
        {
            return 1;
        }
        return 23;
    }

    s32 LiftBoundMinY(Game game, const std::string& level)
    {
        if (game == Game::eAe)
        {
            // AliveLibAE/LiftPoint.cpp:55-80: LiftPlatform_Necrum (34) for Necrum and the vaults, LiftPlatform_Mines (66) for every other level
            if (level == "necrum" || level == "mudomo_vault" || level == "mudomo_vault_ender" || level == "mudanchee_vault" || level == "mudanchee_vault_ender")
            {
                return 34;
            }
            return 66;
        }
        // AliveLibAO/LiftPoint.cpp:32-48 (the platform animation by level): Rupture Farms 13, Lines 4, Desert and Desert2 -2, Forest (everything else) 1
        if (level == "rupture_farms" || level == "rupture_farms_return" || level == "board_room")
        {
            return 13;
        }
        if (level == "monsaic_lines")
        {
            return 4;
        }
        if (level == "scrabania" || level == "scrabania_temple" || level == "scrabania_temple_escape")
        {
            return -2;
        }
        return 1;
    }

    // y = top + FP_NoFractional(boundMin * scale), with the bound's sign as the game has it (it is -boundMin.y)
    // (The fixed point product is done on the raw values here: Math_FixedPoint_Multiply is the game's own code and the editor does not link it. A scale of 1 or 0.5
    // is the value or half of it, exactly.)
    static FP Scaled(s32 value, bool half)
    {
        return FP_FromRaw(half ? FP_FromInteger(value).fpValue / 2 : FP_FromInteger(value).fpValue);
    }

    static FP DropOf(s32 boundMinY, bool half)
    {
        return FP_NoFractional(Scaled(boundMinY, half));
    }

    // ---- the lists ---------------------------------------------------------------------------------------------------------------------------------

    bool HasRule(Game game, const std::string& type)
    {
        const bool ae = game == Game::eAe;
        if (type == "door" || type == "moving_bomb" || type == "trap_door" || type == "lift_point" || type == "pull_ring_rope" || type == "security_door" || type == "motion_detector")
        {
            return true;
        }
        if (ae)
        {
            return type == "flying_slig" || type == "paramite_web_line" || type == "fleech" || type == "drill" || type == "glukkon_switch" || type == "door_flame";
        }
        return type == "bat" || type == "sling_mudokon" || type == "meat_saw" || type == "door_flame";
    }

    bool IsRuntime(Game game, const std::string& type, std::string& reason)
    {
        if (type == "falling_item")
        {
            reason = "The game puts a falling item at the top of the screen when its camera is current if the rectangle is below it (a run time position)";
            return true;
        }
        if (type == "paramite" || type == "scrab")
        {
            // Placed by its rectangle; only the way it faces is decided at run time (AE Paramite.cpp:134, AO Paramite.cpp:144; Scrab: the Abe it first sees)
            reason = "Drawn facing right: the game turns it towards Abe at run time";
            return true;
        }
        if (type == "dove")
        {
            reason = "A dove that is not pixel perfect starts at a random place in its rectangle: the game decides at run time";
            return true;
        }
        if (type == "slig_bound_left" || type == "slig_bound_right")
        {
            reason = "A Slig bound makes no object itself: the game makes the Slig of the Slig TLV with its id, at run time";
            return true;
        }
        if (type == "slig_spawner" || type == "slog_spawner" || type == "scrab_spawner" || type == "flying_slig_spawner")
        {
            reason = "A spawner makes its creature when its switch is used: the game decides where and when at run time";
            return true;
        }
        if (type == "mudokon" && game == Game::eAo)
        {
            // Only the chant particle of a crouched Mudokon is random; the Mudokon itself is placed
            return false;
        }
        return false;
    }

    // ---- the rules ---------------------------------------------------------------------------------------------------------------------------------

    // MovingBomb: AE AliveLibAE/MovingBomb.cpp:72-73 (x = left, y = top) and :90-104 (a ray 24 across and down against the track lines; a hit puts the object ON the
    // hit point, both coordinates); AO AliveLibAO/MovingBomb.cpp the same.
    static Spot MovingBomb(const Object& o, const Scene& scene)
    {
        FP hitX;
        FP hitY;
        const FP x = FP_FromInteger(o.mRect.mX);
        const FP y = FP_FromInteger(o.mRect.mY);
        if (Cast(scene.mLines, x, y, x + FP_FromInteger(24), y + FP_FromInteger(24), kTrackLines, hitX, hitY) >= 0)
        {
            return AtFp(hitX, hitY);
        }
        return Miss(o, "No track line within 24 below and to the right of its top left");
    }

    // The ray of the flying Slig, the bat and the sling Mudokon: across the original rectangle, from its top left to its bottom right
    static s32 Diagonal(const Object& o, const Scene& scene, const CollisionMask& mask, FP& hitX, FP& hitY)
    {
        return Cast(scene.mLines, FP_FromInteger(o.mRect.mX), FP_FromInteger(o.mRect.mY), FP_FromInteger(o.mRect.mX + o.mRect.mW), FP_FromInteger(o.mRect.mY + o.mRect.mH), mask, hitX, hitY);
    }

    // FlyingSlig (AE): AliveLibAE/FlyingSlig.cpp:204-222. x = middle, y = top; the diagonal ray against the track lines; a hit puts it on the FIRST end of the line.
    static Spot FlyingSlig(const Object& o, const Scene& scene)
    {
        FP hitX;
        FP hitY;
        const s32 index = Diagonal(o, scene, kTrackLines, hitX, hitY);
        if (index >= 0)
        {
            return At(scene.mLines[index].mRect.x, scene.mLines[index].mRect.y);
        }
        Spot spot = At(o.mRect.MidX(), o.mRect.mY);
        spot.mOutcome = Outcome::eNoHit;
        spot.mReason = "No track line across its rectangle";
        return spot;
    }

    // Bat (AO): AliveLibAO/Bat.cpp:42-57. The diagonal ray against the track lines; a hit puts it on the first end of the line, a miss leaves it at (0, 0).
    static Spot Bat(const Object& o, const Scene& scene)
    {
        FP hitX;
        FP hitY;
        const s32 index = Diagonal(o, scene, kTrackLines, hitX, hitY);
        if (index >= 0)
        {
            return At(scene.mLines[index].mRect.x, scene.mLines[index].mRect.y);
        }
        return Miss(o, "No track line across its rectangle");
    }

    // SlingMudokon (AO): AliveLibAO/SlingMudokon.cpp:69-81. The diagonal ray, the foreground floor (the scale is not set yet when it runs), a hit puts it on the hit point.
    static Spot SlingMudokon(const Object& o, const Scene& scene)
    {
        FP hitX;
        FP hitY;
        if (Diagonal(o, scene, kFgFloor, hitX, hitY) >= 0)
        {
            return AtFp(hitX, hitY);
        }
        return Miss(o, "No floor across its rectangle");
    }

    // ParamiteWebLine (AE): AliveLibAE/ParamiteWebLine.cpp:54-88. x = left, y = top; a ray 20 across and down against the track lines; a hit: x = the line's first x, and y =
    // the line's second y, but no lower than the bottom of the screen the line is on (the camera's top + 240).
    static Spot ParamiteWebLine(const Object& o, const Scene& scene)
    {
        FP hitX;
        FP hitY;
        const FP x = FP_FromInteger(o.mRect.mX);
        const FP y = FP_FromInteger(o.mRect.mY);
        const s32 index = Cast(scene.mLines, x, y, x + FP_FromInteger(20), y + FP_FromInteger(20), kTrackLines, hitX, hitY);
        if (index < 0)
        {
            return Miss(o, "No track line within 20 below and to the right of its top left");
        }
        const PathLine& line = scene.mLines[index];
        const s32 screenBottom = o.mCameraY * 260 + 240;
        return At(line.mRect.x, std::min<s32>(line.mRect.h, screenBottom));
    }

    // A hanging Fleech (AE): AliveLibAE/Fleech.cpp:100-101 (x = left, y = top), Init :1546-1560 (a ray 24 down, the floor of its scale; a hit puts y on it, then the
    // x is put on the grid), :138-146 (a hanging one: y moves down by the rectangle's height, after the ray). The floors include the closed trap doors made before it.
    static Spot HangingFleech(const Object& o, const Scene& scene)
    {
        std::vector<Placement::PlatformTlv> tlvs;
        for (const PlatformTlv& p : scene.mPlatforms)
        {
            if (!p.mStartsOpen || p.mTlv.mIsLift)
            {
                tlvs.push_back(p.mTlv);
            }
        }
        const std::vector<Placement::Platform> platforms = Placement::PlatformsOf(o.mGame, tlvs);
        const std::vector<PathLine> lines = Placement::LinesSeenBy(scene.mLines, platforms, o.mKey, true);

        FP hitX;
        FP hitY;
        const FP scale = ScaleOf(o);
        const FP x = FP_FromInteger(o.mRect.mX);
        const FP y = FP_FromInteger(o.mRect.mY);
        FP floorY = y;
        std::string reason;
        if (Cast(lines, x, y, x, y + FP_FromInteger(24), o.mHalfScale ? kBgFloor : kFgFloor, hitX, hitY) >= 0)
        {
            floorY = hitY;
        }
        else
        {
            reason = "No floor within 24 below its top left (it hangs from the top of its rectangle)";
        }
        Spot spot = AtFp(FP_FromInteger(SnapToXGrid_AE(scale, o.mRect.mX)), floorY + FP_FromInteger(o.mRect.mH));
        if (!reason.empty())
        {
            // The game still hangs it there; it is only a failure of the floor lookup the game itself does not report, so it is not an error outline
            spot.mReason = reason;
        }
        return spot;
    }

    // LiftPoint: AE Factory.cpp:1805-1849 (which TLV makes the lift), PlatformBase.cpp:85-133 (x = the middle, y = top + the platform's bound), LiftPoint.cpp:140 (AE:
    // x on the grid); AO Factory.cpp:317-330, AliveLibAO/LiftPoint.cpp:154 (x on the grid only inside the camera it is made from).
    size_t LiftSourceOf(Game game, const Placement::PlatformTlv& lift, const std::vector<PlatformTlv>& platforms)
    {
        static const s32 rows[] = {0, 1, -1, 2, -2, 3, -3};
        size_t self = platforms.size();
        for (size_t i = 0; i < platforms.size(); i++)
        {
            if (platforms[i].mTlv.mKey == lift.mKey)
            {
                self = i;
            }
        }
        if (lift.mIsStartPoint)
        {
            return self;
        }
        for (s32 row : rows)
        {
            for (size_t j = 0; j < platforms.size(); j++)
            {
                const Placement::PlatformTlv& other = platforms[j].mTlv;
                if (other.mIsLift && other.mIsStartPoint && other.mCameraX == lift.mCameraX && other.mCameraY == lift.mCameraY + row
                    && std::abs(other.mRect.mX - lift.mRect.mX) < 5 && (game == Game::eAo || other.mLiftId == lift.mLiftId))
                {
                    return j;
                }
            }
        }
        return self;
    }

    static Spot LiftPoint(const Object& o, const Scene& scene)
    {
        Placement::PlatformTlv me;
        me.mKey = o.mKey;
        me.mRect = o.mRect;
        me.mHalfScale = o.mHalfScale;
        me.mIsLift = true;
        me.mLiftId = IntFact(o.mFacts, "lift_point_id");
        me.mIsStartPoint = Fact(o.mFacts, "is_start_point", "true");
        me.mCameraX = o.mCameraX;
        me.mCameraY = o.mCameraY;
        const size_t source = LiftSourceOf(o.mGame, me, scene.mPlatforms);
        const Placement::PlatformTlv& s = source < scene.mPlatforms.size() ? scene.mPlatforms[source].mTlv : me;
        const FP scale = s.mHalfScale ? FP_FromDouble(0.5) : FP_FromInteger(1);
        const s32 mid = s.mRect.mX + s.mRect.mW / 2;
        s32 x = mid;
        if (IsAe(o))
        {
            x = SnapToXGrid_AE(scale, mid);
        }
        else
        {
            const s32 camLeft = o.mCameraX * 1024;
            if (mid > camLeft && mid < camLeft + 1024)
            {
                x = camLeft + SnapToXGrid_AO(scale, mid - camLeft);
            }
        }
        const FP y = FP_FromInteger(s.mRect.mY) + DropOf(LiftBoundMinY(o.mGame, o.mLevel), s.mHalfScale);
        return AtFp(FP_FromInteger(x), y);
    }

    // TrapDoor: relive_lib/GameObjects/PlatformBase.cpp:117-118 (x = the middle, y = top + the closed animation's bound), TrapDoor.cpp:177-243.
    static Spot TrapDoor(const Object& o, const Scene&)
    {
        return AtFp(FP_FromInteger(o.mRect.MidX()), FP_FromInteger(o.mRect.mY) + DropOf(TrapDoorBoundMinY(o.mGame, o.mLevel), o.mHalfScale));
    }

    // Drill (AE): AliveLibAE/Drill.cpp:106-184. D = the length along the way it points; start at the bottom (or the far end) by start_position_bottom.
    static Spot Drill(const Object& o, const Scene&)
    {
        const bool down = Fact(o.mFacts, "drill_direction", "down");
        const bool left = Fact(o.mFacts, "drill_direction", "left");
        const s32 length = down ? o.mRect.mH : o.mRect.mW;
        const s32 offset = Fact(o.mFacts, "start_position_bottom", "true") ? 0 : length;
        if (down)
        {
            return At(o.mRect.mX + 12, o.mRect.Bottom() - offset);
        }
        if (left)
        {
            return At(o.mRect.mX + o.mRect.mW - 12 - offset, o.mRect.Bottom());
        }
        return At(o.mRect.mX + 12 + offset, o.mRect.Bottom());
    }

    // PullRingRope: AE AliveLibAE/PullRingRope.cpp:54-78 (x = the middle on the grid, y = top + 24 + rope length), AO AliveLibAO/PullRingRope.cpp:79-92 (x = left + 12, no grid).
    static Spot PullRingRope(const Object& o, const Scene&)
    {
        const s32 y = o.mRect.mY + 24 + IntFact(o.mFacts, "rope_length");
        if (IsAe(o))
        {
            return At(SnapToXGrid_AE(ScaleOf(o), o.mRect.MidX()), y);
        }
        return At(o.mRect.mX + 12, y);
    }

    // SecurityDoor (AE AliveLibAE/SecurityDoor.cpp:56-67, AO AliveLibAO/SecurityDoor.cpp:72-73) and GlukkonSwitch (AE GlukkonSwitch.cpp:54-65): the TLV's own xpos, ypos; AE
    // falls back to the middle of the rectangle for a value of 0 or less
    static Spot OwnPosition(const Object& o, const Scene&)
    {
        s32 x = IntFact(o.mFacts, "xpos");
        s32 y = IntFact(o.mFacts, "ypos");
        if (IsAe(o))
        {
            if (x <= 0)
            {
                x = o.mRect.MidX();
            }
            if (y <= 0)
            {
                y = o.mRect.mY + o.mRect.mH / 2;
            }
        }
        return At(x, y);
    }

    // MotionDetector (the flare; the laser is made from the rectangle): AE AliveLibAE/MotionDetector.cpp:74-83 (device_x of 0: the rectangle's top left), AO
    // AliveLibAO/MotionDetector.cpp:58-59 (always device_x, device_y)
    static Spot MotionDetector(const Object& o, const Scene&)
    {
        const s32 dx = IntFact(o.mFacts, "device_x");
        if (IsAe(o) && dx == 0)
        {
            return At(o.mRect.mX, o.mRect.mY);
        }
        return At(dx, IntFact(o.mFacts, "device_y"));
    }

    // MeatSaw (AO): AliveLibAO/MeatSaw.cpp:66-67,135: x = left + 8, y = top - the travel distance
    static Spot MeatSaw(const Object& o, const Scene&)
    {
        return At(o.mRect.mX + 8, o.mRect.mY - IntFact(o.mFacts, "y_travel_distance"));
    }

    // DoorFlame: AE AliveLibAE/DoorFlame.cpp:330-331 (x = left + 12 * scale, y = top + 15 * scale); AO AliveLibAO/DoorFlame.cpp:297-304 (left + 12, top + 15 at either scale)
    static Spot DoorFlame(const Object& o, const Scene&)
    {
        if (!IsAe(o))
        {
            return At(o.mRect.mX + 12, o.mRect.mY + 15);
        }
        return AtFp(FP_FromInteger(o.mRect.mX) + Scaled(12, o.mHalfScale), FP_FromInteger(o.mRect.mY) + Scaled(15, o.mHalfScale));
    }

    // Door: relive_lib/GameObjects/Door.cpp:261-360 (SetDoorPosition). A ray from (the middle, top) down to the bottom of the camera the TLV is in (AE camY * 260 + 240, AO camY * 480 + 480: the
    // end only quantises y) against the floor, ceilings and walls of the door's scale (AO: the other scale if that misses); a hit puts x on the grid (AE: SnapToXGrid_AE; AO: relative to the
    // camera) and y at the hit less 12 * scale, then the Barracks (14 * scale unless overlay 108) and Bonewerkz (10 * scale) adjustments, then the TLV's door offsets. No hit: the game aborts;
    // the door is shown at the bottom of its rectangle.
    static Spot Door(const Object& o, const Scene& scene)
    {
        const bool ae = IsAe(o);
        const s32 mid = o.mRect.MidX();
        const s32 camBottom = ae ? o.mCameraY * 260 + 240 : o.mCameraY * 480 + 480;
        FP hitX;
        FP hitY;
        bool half = o.mHalfScale;
        s32 index = Cast(scene.mLines, FP_FromInteger(mid), FP_FromInteger(o.mRect.mY), FP_FromInteger(mid), FP_FromInteger(camBottom), half ? kBgFloorCeilingOrWalls : kFgFloorCeilingOrWalls, hitX, hitY);
        if (index < 0 && !ae)
        {
            half = !half;
            index = Cast(scene.mLines, FP_FromInteger(mid), FP_FromInteger(o.mRect.mY), FP_FromInteger(mid), FP_FromInteger(camBottom), half ? kBgFloorCeilingOrWalls : kFgFloorCeilingOrWalls, hitX, hitY);
        }
        if (index < 0)
        {
            Spot spot = At(mid, o.mRect.Bottom());
            spot.mOutcome = Outcome::eNoHit;
            spot.mReason = "No floor under the middle of the door";
            return spot;
        }
        const FP scale = o.mHalfScale ? FP_FromDouble(0.5) : FP_FromInteger(1);
        s32 x = FP_GetExponent(hitX);
        if (ae)
        {
            x = SnapToXGrid_AE(scale, x);
        }
        else
        {
            const s32 camLeft = o.mCameraX * 1024;
            x = camLeft + SnapToXGrid_AO(scale, x - camLeft);
        }
        s32 hack = 0;
        const std::string theme = o.mFacts.count("theme") ? o.mFacts.at("theme") : std::string();
        const bool overlay108 = ae && IntFact(o.mFacts, "overlay_id", -1) == 108;
        if (theme == "Barracks" || theme == "BarracksMetal")
        {
            hack = overlay108 ? 0 : (o.mHalfScale ? 7 : 14);
        }
        else if (theme == "Bonewerkz")
        {
            hack = o.mHalfScale ? 5 : 10;
        }
        return AtFp(FP_FromInteger(x + IntFact(o.mFacts, "door_offset_x")), hitY - Scaled(12, o.mHalfScale) + FP_FromInteger(hack + IntFact(o.mFacts, "door_offset_y")));
    }

    Spot Where(const Object& o, const Scene& scene)
    {
        const bool ae = IsAe(o);
        const std::string& t = o.mType;
        if (t == "door")
        {
            return Door(o, scene);
        }
        if (t == "moving_bomb")
        {
            return MovingBomb(o, scene);
        }
        if (t == "trap_door")
        {
            return TrapDoor(o, scene);
        }
        if (t == "lift_point")
        {
            return LiftPoint(o, scene);
        }
        if (t == "pull_ring_rope")
        {
            return PullRingRope(o, scene);
        }
        if (t == "security_door" || (ae && t == "glukkon_switch"))
        {
            return OwnPosition(o, scene);
        }
        if (t == "motion_detector")
        {
            return MotionDetector(o, scene);
        }
        if (t == "door_flame")
        {
            return DoorFlame(o, scene);
        }
        if (ae)
        {
            if (t == "flying_slig")
            {
                return FlyingSlig(o, scene);
            }
            if (t == "paramite_web_line")
            {
                return ParamiteWebLine(o, scene);
            }
            if (t == "fleech" && Fact(o.mFacts, "hanging", "true"))
            {
                return HangingFleech(o, scene);
            }
            if (t == "drill")
            {
                return Drill(o, scene);
            }
        }
        else
        {
            if (t == "bat")
            {
                return Bat(o, scene);
            }
            if (t == "sling_mudokon")
            {
                return SlingMudokon(o, scene);
            }
            if (t == "meat_saw")
            {
                return MeatSaw(o, scene);
            }
        }
        if (t == "dove" && Fact(o.mFacts, "pixel_perfect", "true"))
        {
            // Dove.cpp (Factory.cpp:1865-1890 AE, :354-390 AO): a pixel perfect dove is at (left, top + 10)
            return At(o.mRect.mX, o.mRect.mY + 10);
        }
        Spot spot;
        std::string reason;
        if (IsRuntime(o.mGame, t, reason) || t == "dove")
        {
            spot = At(o.mRect.mX, o.mRect.mY);
            spot.mOutcome = Outcome::eRuntime;
            spot.mReason = reason.empty() ? "The game decides where at run time" : reason;
        }
        return spot;
    }
}
