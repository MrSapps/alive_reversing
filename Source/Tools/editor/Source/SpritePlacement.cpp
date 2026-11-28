#include "SpritePlacement.hpp"
#include "SpriteLoader.hpp"
#include "Model.hpp"
#include "../../relive_lib/data_conversion/EditorMapObjects.hpp"
#include "../../relive_lib/Grid.hpp"

// Each case reads the object's rectangle the way the game's constructor does. In the editor the
// TLV's bottom right fields hold the size (Model::ObjectWidth), so the game's bottom right corner is
// (x + width, y + height) and its "mid X" is x + width / 2.
//
// Paths are relative to Source/. AE and AO have their own object classes for most things, so each
// type notes both where they differ.

static double ScaleOf(relive::reliveScale scale)
{
    return scale == relive::reliveScale::eHalf ? 0.5 : 1.0;
}

static double GridSizeOf(double scale)
{
    // ScaleToGridSize (relive_lib/Grid.cpp:3)
    return scale == 0.5 ? 13.0 : 25.0;
}

bool SpritePlacement::SpecFor(const MapObjectBase& object, GameType game, SpriteSpec& spec, int cameraLeft, const Model* pModel)
{
    const relive::Path_TLV& base = *object.mBaseTlv;
    const bool isAe = game == GameType::eAe;
    const double x = base.mTopLeftX;
    const double y = base.mTopLeftY;
    const double w = base.mBottomRightX;
    const double h = base.mBottomRightY;
    const double midX = x + static_cast<int>(w) / 2;

    switch (base.mTlvType)
    {
        case ReliveTypes::eSlig:
        {
            // Slig_Idle: AE AliveLibAE/Slig.cpp:325, AO AliveLibAO/Slig.cpp:220. Its rectangle is its placement (Placement.hpp): it stands at the bottom
            // centre (AE Slig.cpp:357-358, AO Slig.cpp:244-245 after this change; before it the constructor worked that out with a raycast).
            // Scale: AE Slig.cpp:369-383, AO Slig.cpp:259-265. Faces left when mFacing is left: AE Slig.cpp:4400, AO Slig.cpp:414.
            const auto& tlv = static_cast<const relive::Path_Slig&>(base);
            spec = {"slig", "Slig_Idle", x + static_cast<int>(w) / 2, y + h, ScaleOf(tlv.mScale), tlv.mFacing == relive::reliveXDirection::eLeft};
            return true;
        }
        case ReliveTypes::eSlog:
        {
            // Slog_Idle: AE AliveLibAE/Slog.cpp:2691 (Init), AO AliveLibAO/Slog.cpp:444. Position = bottom centre of the placed rectangle
            // (Placement.hpp). Scale: != full is half (AE Slog.cpp:142-148). Flip: AE Slog.cpp:162, AO Slog.cpp:111.
            // (An asleep Slog starts on Slog_Sleeping; the idle frame is shown.)
            const auto& tlv = static_cast<const relive::Path_Slog&>(base);
            spec = {"slog", "Slog_Idle", midX, y + h, ScaleOf(tlv.mScale), tlv.mFacing == relive::reliveXDirection::eLeft};
            return true;
        }
        case ReliveTypes::eMudokon:
        {
            // Mudokon_Idle: AE AliveLibAE/Mudokon.cpp:448, AO AliveLibAO/Mudokon.cpp:157. X = mid X (AE :585, AO :309).
            // Y comes from a raycast along the rectangle's diagonal (AE :573-580, AO :296-299), which the editor does not repeat:
            // the Mudokon is drawn standing on the bottom of the rectangle. Flip: AE :533, AO :265.
            const auto& tlv = static_cast<const relive::Path_Mudokon&>(base);
            spec = {"abe", "Mudokon_Idle", midX, y + h, ScaleOf(tlv.mScale), tlv.mFacing == relive::reliveXDirection::eLeft};
            return true;
        }
        case ReliveTypes::eScrab:
        {
            // Scrab_Idle: AE AliveLibAE/Scrab.cpp:106, AO AliveLibAO/Scrab.cpp:48. Position = the bottom centre of the placed rectangle.
            // It faces the way the Abe it first sees is, not a saved direction, so it is drawn facing right.
            const auto& tlv = static_cast<const relive::Path_Scrab&>(base);
            spec = {"scrab", "Scrab_Idle", midX, y + h, ScaleOf(tlv.mScale), false};
            return true;
        }
        case ReliveTypes::eParamite:
        {
            // Paramite_Idle: AE AliveLibAE/Paramite.cpp:100, AO AliveLibAO/Paramite.cpp:77.
            // Position: the bottom centre of the placed rectangle (a web paramite, with no floor, is drawn there too).
            // Faces Abe (AE Paramite.cpp:134, AO :144), no saved direction: drawn facing right.
            const auto& tlv = static_cast<const relive::Path_Paramite&>(base);
            spec = {"paramite", "Paramite_Idle", midX, y + h, ScaleOf(tlv.mScale), false};
            return true;
        }
        case ReliveTypes::eMine:
        {
            // Mine: relive_lib/GameObjects/Mine.cpp:31. The bottom centre of the placed rectangle in both games (AE on its floor, AO at its fixed offset).
            const auto& tlv = static_cast<const relive::Path_Mine&>(base);
            spec = {"ungrouped", "Mine", midX, y + h, ScaleOf(tlv.mScale), false};
            return true;
        }
        case ReliveTypes::eDoor:
        {
            // Door_Open or Door_Closed of the door's theme (a field of the TLV: relive_lib/GameObjects/Door.cpp:37-38, Factory.cpp:1728), the one the start state says:
            // Door.cpp:134-140 (a switch can turn that round, which the editor does not know). Position: x = the snapped middle of the rectangle (the game raycasts at the middle,
            // Door.cpp SetDoorPosition: AE SnapToXGrid_AE, AO camera relative), y = the rectangle's bottom (the floor) - 12 * scale, then the level adjustments (a Barracks theme
            // 14 * scale unless the path is overlay 108, which the editor cannot know; Bonewerkz 10 * scale) and the TLV's offsets.
            const auto& tlv = static_cast<const relive::Path_Door&>(base);
            const double scale = ScaleOf(tlv.mScale);
            const FP fpScale = scale == 0.5 ? FP_FromDouble(0.5) : FP_FromInteger(1);
            const s32 mid = static_cast<s32>(x) + static_cast<s32>(w) / 2;
            const double doorX = isAe ? SnapToXGrid_AE(fpScale, mid) : cameraLeft + SnapToXGrid_AO(fpScale, mid - cameraLeft);
            double hack = 0.0;
            if (tlv.mTheme == "Barracks" || tlv.mTheme == "BarracksMetal")
            {
                hack = 14.0 * scale;
            }
            else if (tlv.mTheme == "Bonewerkz")
            {
                hack = 10.0 * scale;
            }
            spec.mGroupStorage = "doors/" + tlv.mTheme;
            spec.mGroup = spec.mGroupStorage.c_str();
            spec.mAnim = tlv.mStartState == relive::Path_Door::DoorStates::eClosed ? "Door_Closed" : "Door_Open";
            spec.mObjX = doorX + tlv.mDoorOffsetX;
            spec.mObjY = y + h - 12.0 * scale + hack + tlv.mDoorOffsetY;
            spec.mScale = scale;
            spec.mFlipX = false;
            return true;
        }
        case ReliveTypes::eBoomMachine:
        {
            // BoomMachine_Button_Off: relive_lib/GameObjects/BoomMachine.cpp:29. Position = (x + gridSize / 2, y): BoomMachine.cpp:43-44.
            const auto& tlv = static_cast<const relive::Path_BoomMachine&>(base);
            const double scale = ScaleOf(tlv.mScale);
            spec = {"boom_machine", "BoomMachine_Button_Off", x + GridSizeOf(scale) / 2.0, y, scale, false};
            return true;
        }
        default:
            break;
    }

    // ---- types the saved rectangle does not place: drawn where the game will put them (Model::DisplaySpot, relive_lib/data_conversion/DisplayPlacement.cpp) ----
    if (pModel)
    {
        const DisplayPlacement::Spot spot = pModel->DisplaySpot(object);
        const std::string& level = pModel->LevelName();
        if (spot.mOutcome == DisplayPlacement::Outcome::eAt || spot.mOutcome == DisplayPlacement::Outcome::eNoHit)
        {
            const double sx = spot.X();
            const double sy = spot.Y();
            switch (base.mTlvType)
            {
                case ReliveTypes::eTrapDoor:
                {
                    // Trap_Door_<theme>_Open/Closed: relive_lib/GameObjects/TrapDoor.cpp:33-56 (AE: the tribal one in the vaults) and :15-31 (AO by level: R1, Desert, Lines),
                    // the one the start state says (:177-185). Flipped when it opens to the right (:211-214).
                    const auto& tlv = static_cast<const relive::Path_TrapDoor&>(base);
                    const bool open = tlv.mStartState == relive::Path_TrapDoor::StartState::eOpen;
                    const char* name = nullptr;
                    if (isAe)
                    {
                        const bool tribal = level.rfind("mudomo_vault", 0) == 0 || level.rfind("mudanchee_vault", 0) == 0;
                        name = tribal ? (open ? "Trap_Door_Tribal_Open" : "Trap_Door_Tribal_Closed") : (open ? "Trap_Door_Open" : "Trap_Door_Closed");
                    }
                    else
                    {
                        const s32 kind = DisplayPlacement::TrapDoorBoundMinY(Placement::Game::eAo, level);
                        name = kind == 81 ? (open ? "R1_TrapDoor_Open" : "R1_TrapDoor_Closed") : kind == 1 ? (open ? "Desert_TrapDoor_Open" : "Desert_TrapDoor_Closed") : (open ? "Lines_TrapDoor_Open" : "Lines_TrapDoor_Closed");
                    }
                    spec = {"trap_doors", name, sx, sy, ScaleOf(tlv.mScale), tlv.mDirection == relive::reliveXDirection::eRight};
                    return true;
                }
                case ReliveTypes::eLiftPoint:
                {
                    // The platform animation by level: AE AliveLibAE/LiftPoint.cpp:55-80, AO AliveLibAO/LiftPoint.cpp:32-48. Position: the source TLV's, PlatformBase.cpp:117.
                    const auto& tlv = static_cast<const relive::Path_LiftPoint&>(base);
                    const s32 k = DisplayPlacement::LiftBoundMinY(isAe ? Placement::Game::eAe : Placement::Game::eAo, level);
                    const char* name = "LiftPlatform_Mines";
                    if (isAe)
                    {
                        name = k == 34 ? "LiftPlatform_Necrum" : "LiftPlatform_Mines";
                    }
                    else
                    {
                        name = k == 13 ? "LiftPlatform_RuptureFarms" : k == 4 ? "LiftPlatform_Lines" : k == -2 ? (level == "scrabania" ? "LiftPlatform_Desert" : "LiftPlatform_Desert2") : "LiftPlatform_Forest";
                    }
                    spec = {"lifts", name, sx, sy, ScaleOf(tlv.mScale), false};
                    return true;
                }
                case ReliveTypes::eMovingBomb:
                    // MovingBomb: AliveLibAE/MovingBomb.cpp:52-53, AliveLibAO/MovingBomb.cpp:41
                    spec = {"ungrouped", "MovingBomb", sx, sy, ScaleOf(static_cast<const relive::Path_MovingBomb&>(base).mScale), false};
                    return true;
                case ReliveTypes::eDoorFlame:
                    // Fire: AliveLibAE/DoorFlame.cpp:316 (position :330-331), AliveLibAO/DoorFlame.cpp:297-304
                    spec = {"ungrouped", "Fire", sx, sy, ScaleOf(static_cast<const relive::Path_DoorFlame&>(base).mScale), false};
                    return true;
                case ReliveTypes::ePullRingRope:
                {
                    // AE PullRingRope_Idle: AliveLibAE/PullRingRope.cpp:37,49. AO: Pullring_Farms_Idle in the Rupture Farms levels, Pullring_Desert_Idle in Scrabania (AliveLibAO/PullRingRope.cpp:24-65)
                    const auto& tlv = static_cast<const relive::Path_PullRingRope&>(base);
                    const char* name = isAe ? "PullRingRope_Idle" : level.rfind("scrabania", 0) == 0 ? "Pullring_Desert_Idle" : "Pullring_Farms_Idle";
                    spec = {"pull_ring_rope", name, sx, sy, ScaleOf(tlv.mScale), false};
                    return true;
                }
                case ReliveTypes::eMotionDetector:
                    // MotionDetector_Flare at the device position: AliveLibAE/MotionDetector.cpp:42,74-83, AliveLibAO/MotionDetector.cpp:31-32,58-59
                    spec = {"motion_detector", "MotionDetector_Flare", sx, sy, ScaleOf(static_cast<const relive::Path_MotionDetector&>(base).mScale), false};
                    return true;
                case ReliveTypes::eMeatSaw:
                    // MeatSaw_Idle: AliveLibAO/MeatSaw.cpp:37,48, position :66-67
                    spec = {"meat_saw", "MeatSaw_Idle", sx, sy, ScaleOf(static_cast<const relive::Path_MeatSaw&>(base).mScale), false};
                    return true;
                case ReliveTypes::eBat:
                    // Bat: AliveLibAO/Bat.cpp:23,42-57
                    spec = {"bat", "Bat", sx, sy, ScaleOf(static_cast<const relive::Path_Bat&>(base).mScale), false};
                    return true;
                case ReliveTypes::SlingMud:
                    // Mudokon_Sling_Idle: AliveLibAO/SlingMudokon.cpp:59, position :69-81
                    spec = {"abe", "Mudokon_Sling_Idle", sx, sy, ScaleOf(static_cast<const relive::Path_SlingMudokon&>(base).mScale), false};
                    return true;
                case ReliveTypes::eDrill:
                {
                    // Drill_Vertical_Off for a drill that points down, Drill_Horizontal_Off otherwise: AliveLibAE/Drill.cpp:42-61,106-184 (left flips :158)
                    const auto& tlv = static_cast<const relive::Path_Drill&>(base);
                    const bool down = tlv.mDrillDirection == relive::Path_Drill::DrillDirection::eDown;
                    spec = {"drill", down ? "Drill_Vertical_Off" : "Drill_Horizontal_Off", sx, sy, ScaleOf(tlv.mScale), tlv.mDrillDirection == relive::Path_Drill::DrillDirection::eLeft};
                    return true;
                }
                case ReliveTypes::eFlyingSlig:
                {
                    // FlyingSlig_Idle (AliveLibAE/FlyingSlig.cpp:125, flip :185) at the first end of its track line (:204-222)
                    const auto& tlv = static_cast<const relive::Path_FlyingSlig&>(base);
                    spec = {"flying_slig", "FlyingSlig_Idle", sx, sy, ScaleOf(tlv.mScale), tlv.mFacing == relive::reliveXDirection::eLeft};
                    return true;
                }
                case ReliveTypes::eFleech:
                {
                    // A hanging Fleech: Fleech_SleepingWithTongue (AliveLibAE/Fleech.cpp:138-146), at the floor under its top plus its height
                    const auto& tlv = static_cast<const relive::Path_Fleech&>(base);
                    spec = {"fleech", "Fleech_SleepingWithTongue", sx, sy, ScaleOf(tlv.mScale), tlv.mFacing == relive::reliveXDirection::eLeft};
                    return true;
                }
                default:
                    break;
            }
        }
    }

    // ---- placed types that stand at the bottom centre of their rectangle ----
    {
        const char* group = nullptr;
        const char* anim = nullptr;
        double scale = 1.0;
        double ox = midX;
        double oy = y + h;
        switch (base.mTlvType)
        {
            case ReliveTypes::eLever:
                // Lever_Idle: AliveLibAE/Lever.cpp:36,47 (AO: AliveLibAO/Lever.cpp:51-59 by level: RuptureFarms_/Lines_ prefix)
                if (isAe)
                {
                    group = "lever";
                    anim = "Lever_Idle";
                    scale = ScaleOf(static_cast<const relive::Path_Lever&>(base).mScale);
                }
                break;
            case ReliveTypes::eUXB:
                // UXB_Active: AliveLibAE/UXB.cpp:46,83 (a disabled one starts on UXB_Disabled)
                group = "uxb";
                anim = "UXB_Active";
                scale = ScaleOf(static_cast<const relive::Path_UXB&>(base).mScale);
                break;
            case ReliveTypes::eWorkWheel:
                // Work_Wheel_Idle: AliveLibAE/WorkWheel.cpp:17,30
                if (isAe)
                {
                    group = "work_wheel";
                    anim = "Work_Wheel_Idle";
                    scale = ScaleOf(static_cast<const relive::Path_WorkWheel&>(base).mScale);
                }
                break;
            case ReliveTypes::eElectricWall:
                // Electric_Wall at the top left of the rectangle: relive_lib/GameObjects/ElectricWall.cpp:27-28
                group = "electric_wall";
                anim = "Electric_Wall";
                scale = ScaleOf(static_cast<const relive::Path_ElectricWall&>(base).mScale);
                ox = x;
                oy = y;
                break;
            default:
                break;
        }
        if (group)
        {
            spec = {group, anim, ox, oy, scale, false};
            return true;
        }
    }

    if (!isAe)
    {
        return false;
    }

    switch (base.mTlvType)
    {
        case ReliveTypes::eGreeter:
        {
            // Greeter_Moving: AliveLibAE/Greeter.cpp:42. Position = the bottom centre of the placed rectangle. Flip: Greeter.cpp:62-68.
            const auto& tlv = static_cast<const relive::Path_Greeter&>(base);
            spec = {"greeter", "Greeter_Moving", midX, y + h, ScaleOf(tlv.mScale), tlv.mFacing == relive::reliveXDirection::eLeft};
            return true;
        }
        case ReliveTypes::eBoneBag:
        {
            // BoneBag_Idle: AliveLibAE/BoneBag.cpp:58. Position = (mid X, bottom): BoneBag.cpp:62-63.
            const auto& tlv = static_cast<const relive::Path_BoneBag&>(base);
            spec = {"bone_bag", "BoneBag_Idle", midX, y + h, ScaleOf(tlv.mScale), false};
            return true;
        }
        case ReliveTypes::eCrawlingSlig:
        {
            // CrawlingSlig_Idle: AliveLibAE/CrawlingSlig.cpp:96. Position = the bottom centre of the placed rectangle. It crawls a random way (:139), drawn facing right.
            const auto& tlv = static_cast<const relive::Path_CrawlingSlig&>(base);
            spec = {"crawling_slig", "CrawlingSlig_Idle", midX, y + h, ScaleOf(tlv.mScale), false};
            return true;
        }
        case ReliveTypes::eFleech:
        {
            // Fleech_Idle: AliveLibAE/Fleech.cpp:1509 (Init, called at :115). Position = the bottom centre of the placed rectangle. A hanging Fleech is not placed:
            // the game makes it at the left of its rectangle, its y below that, and the picture shows it there (Fleech.cpp:140-143). Scale: != full is half,
            // :105-112. Flip: Fleech.cpp:117.
            const auto& tlv = static_cast<const relive::Path_Fleech&>(base);
            spec = {"fleech", "Fleech_Idle", tlv.mHanging ? x : midX, tlv.mHanging ? y + h : y + h, ScaleOf(tlv.mScale), tlv.mFacing == relive::reliveXDirection::eLeft};
            return true;
        }
        case ReliveTypes::eGlukkon:
        {
            // Glukkon_<type>_Idle: AliveLibAE/Glukkon.cpp:296-323 (the animation by glukkon_type). Position = the bottom centre of the placed rectangle (a grid to the
            // side for one that waits for a switch is in it already). Flip: Glukkon.cpp:1958-1961 (facing left; a waiting one faces its spawn type).
            const auto& tlv = static_cast<const relive::Path_Glukkon&>(base);
            const char* anim = "Glukkon_Normal_Idle";
            switch (tlv.mGlukkonType)
            {
                case relive::Path_Glukkon::GlukkonTypes::eStoryAslik:
                    anim = "Glukkon_Aslik_Idle";
                    break;
                case relive::Path_Glukkon::GlukkonTypes::eStoryDripik:
                    anim = "Glukkon_Dripik_Idle";
                    break;
                case relive::Path_Glukkon::GlukkonTypes::eStoryPhleg:
                    anim = "Glukkon_Phleg_Idle";
                    break;
                default:
                    break;
            }
            spec = {"glukkons", anim, midX, y + h, ScaleOf(tlv.mScale), tlv.mFacing == relive::Path_Glukkon::Facing::eLeft};
            return true;
        }
        case ReliveTypes::eFlyingSlig:
        {
            // FlyingSlig_Idle: AliveLibAE/FlyingSlig.cpp:125. Position = (mid X, y), FlyingSlig.cpp:204-205 (a raycast along the
            // diagonal can move it, :209-222). Flip: FlyingSlig.cpp:185.
            const auto& tlv = static_cast<const relive::Path_FlyingSlig&>(base);
            spec = {"flying_slig", "FlyingSlig_Idle", midX, y, ScaleOf(tlv.mScale), tlv.mFacing == relive::reliveXDirection::eLeft};
            return true;
        }
        default:
            break;
    }
    return false;
}

QRectF SpritePlacement::SceneRect(const SpriteSpec& spec, const SpriteFrame& frame, GameType game)
{
    // relive_lib/Animation.cpp:49-195 (VRender). The picture is PC pixels, the level is PSX units: x * 23 / 40.
    const double k = 23.0 / 40.0;
    const double width = frame.mWidth * k * spec.mScale;
    const double height = frame.mHeight * spec.mScale;

    // AE offsets are in picture pixels (Animation.cpp:100-101, 150-161: added after the object's x is converted),
    // AO's are already in level units (the whole x is converted at the end, :177-181).
    const double xOffset = (game == GameType::eAe ? frame.mXOffset * k : frame.mXOffset) * spec.mScale;
    // A scaled animation is also moved up by one (Animation.cpp:140).
    const double yOffset = frame.mYOffset * spec.mScale - (spec.mScale != 1.0 ? 1.0 : 0.0);

    const double left = spec.mFlipX ? spec.mObjX - (xOffset + width) : spec.mObjX + xOffset;
    return QRectF(left, spec.mObjY + yOffset, width, height);
}
