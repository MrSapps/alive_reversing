#include "SpritePlacement.hpp"
#include "SpriteLoader.hpp"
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

bool SpritePlacement::SpecFor(const MapObjectBase& object, GameType game, SpriteSpec& spec, int cameraLeft)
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
