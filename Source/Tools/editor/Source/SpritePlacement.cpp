#include "SpritePlacement.hpp"
#include "../../relive_lib/LightLayout.hpp"
#include "../../relive_lib/SpriteDrawOffset.hpp"
#include "SpriteLoader.hpp"
#include "../../relive_lib/ObjectInit/SligInit.hpp"
#include "../../relive_lib/ObjectInit/BirdPortalInit.hpp"
#include "../../relive_lib/FixedPoint.hpp"
#include "../../relive_lib/ObjectInit/SlogInit.hpp"
#include "../../relive_lib/ObjectInit/GreeterInit.hpp"
#include "../../relive_lib/ObjectInit/MudokonInit.hpp"
#include "../../relive_lib/ObjectInit/FleechInit.hpp"
#include "../../relive_lib/ObjectInit/GlukkonInit.hpp"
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


// The background animation a TLV names: its animation id is the resource id of AnimResources.cpp's table (the rows marked as background animations), which
// relive_lib/GameObjects/BackgroundAnimation.cpp:35 looks up with PerGameBgAnimRec. The converter wrote each as animations/background_animation/<AnimId name>.
struct BgAnim final
{
    int mResId;
    const char* mName;
};
static const BgAnim kAeBgAnims[] = {
    {1201, "BG_Mine_Fan"},
    {1202, "BG_Feeco_Small_Fan"},
    {1204, "BG_Heat_Extractor_Fan"},
    {1206, "BG_Brewery_Barrel1"},
    {1207, "BG_Brewery_Barrel2"},
};
static const BgAnim kAoBgAnims[] = {
    {1017, "BG_Well57"},
    {1018, "BG_Well56"},
    {1023, "BG_Windmill1"},
    {1024, "BG_Windmill2"},
    {1031, "BG_Windmill3"},
    {1038, "BG_Well58"},
    {1039, "BG_Well59"},
    {1050, "BG_Well55"},
    {1200, "BG_Well54"},
    {2013, "BG_Well60"},
    {2014, "BG_Well61"},
    {2020, "BG_RedEyes1"},
    {2021, "BG_RedEyes2"},
    {2022, "BG_Well66"},
    {2029, "BG_Well65"},
    {2030, "BG_Well63"},
    {2031, "BG_Well64"},
    {2036, "BG_Well62"},
    {2040, "BG_Well69"},
    {2041, "BG_Well67"},
    {2042, "BG_Well68"},
    {2043, "BG_Well70"},
    {2044, "BG_Well71"},
    {2045, "BG_Well72"},
    {2046, "BG_Well73"},
    {2047, "BG_Well75"},
    {2048, "BG_Well76"},
    {2049, "BG_Well74"},
    {2050, "BG_Well79"},
    {2051, "BG_Well77"},
    {2052, "BG_Well78"},
    {2053, "BG_Well80"},
    {2054, "BG_Well81"},
    {3016, "BG_Well12"},
    {3017, "BG_Well13"},
    {3018, "BG_Well14"},
    {3027, "BG_Well18"},
    {3031, "BG_Well22"},
    {3032, "BG_Well23"},
    {3033, "BG_Well84"},
    {3034, "BG_Well82"},
    {3036, "BG_Well83"},
    {3037, "BG_Well25"},
    {3038, "BG_Well24"},
    {3039, "BG_Well10"},
    {3040, "BG_Well11"},
    {3041, "BG_Well17"},
    {3047, "BG_Well19"},
    {3048, "BG_Well20"},
    {3049, "BG_Well21"},
    {3050, "BG_Well16"},
    {3051, "BG_Well15"},
    {3052, "BG_Well9"},
    {4006, "BG_Well45"},
    {4007, "BG_Well46"},
    {4008, "BG_Well47"},
    {4009, "BG_Well31"},
    {4010, "BG_Well36"},
    {4011, "BG_Well32"},
    {4012, "BG_Well28"},
    {4013, "BG_Well29"},
    {4014, "BG_Well39"},
    {4015, "BG_Well38"},
    {4016, "BG_Well43"},
    {4017, "BG_Well40"},
    {4018, "BG_Well41"},
    {4019, "BG_Well42"},
    {4021, "BG_Well44"},
    {4022, "BG_Well26"},
    {4023, "BG_Well27"},
    {4024, "BG_Well33"},
    {4025, "BG_Well34"},
    {4026, "BG_Well35"},
    {4027, "BG_Well30"},
    {4028, "BG_Well37"},
    {4029, "BG_Well49"},
    {4030, "BG_Well48"},
    {4031, "BG_Well50"},
    {4032, "BG_Well51"},
    {4033, "BG_Well52"},
    {4034, "BG_Well53"},
    {5000, "BG_Well8"},
    {5001, "BG_Well7"},
    {5002, "BG_Well1"},
    {5003, "BG_Well4"},
    {5004, "BG_Well6"},
    {5005, "BG_Well5"},
    {5006, "BG_Well2"},
    {5007, "BG_Well3"},
    {6014, "BG_PinkFlame1"},
    {6015, "BG_PinkFlame2"},
    {6016, "BG_RuptureFarms_Barrel1"},
    {6017, "BG_RuptureFarms_Barrel2"},
    {6018, "BG_RuptureFarms_Barrel3"},
    {6019, "BG_RuptureFarms_Barrel4"},
    {6020, "BG_RuptureFarms_Barrel5"},
    {6021, "BG_RuptureFarms_Barrel6"},
    {6022, "BG_RuptureFarms_Barrel7"},
    {6023, "BG_RuptureFarms_Barrel8"},
    {6024, "BG_RuptureFarms_Barrel9"},
    {6025, "BG_RuptureFarms_Barrel10"},
    {6026, "BG_RuptureFarms_Barrel11"},
    {7000, "BG_Campfire1"},
    {7001, "BG_Campfire2"},
    {7002, "BG_Campfire9"},
    {7003, "BG_Campfire3"},
    {7004, "BG_Campfire4"},
    {7006, "BG_Campfire5"},
    {7007, "BG_Campfire7"},
    {7008, "BG_Campfire8"},
    {7010, "BG_Campfire6"},
};

static const char* BgAnimName(bool isAe, int resId)
{
    const BgAnim* begin = isAe ? kAeBgAnims : kAoBgAnims;
    const BgAnim* end = isAe ? kAeBgAnims + sizeof(kAeBgAnims) / sizeof(BgAnim) : kAoBgAnims + sizeof(kAoBgAnims) / sizeof(BgAnim);
    for (const BgAnim* p = begin; p != end; ++p)
    {
        if (p->mResId == resId)
        {
            return p->mName;
        }
    }
    return nullptr;
}

// The group (directory under animations/) of a themed type's animations: <type>/<the theme whose animations are used> (relive_lib/Themes.hpp: a theme that says imagesFrom
// uses another's)
static std::string ThemedGroup(const Model* pModel, ThemedType type, const std::string& theme)
{
    const ThemeFacts facts = pModel ? pModel->ThemeFactsFor(type, theme) : ThemeFacts();
    return std::string(Themes::TypeName(type)) + "/" + (facts.mImages.empty() ? theme : facts.mImages);
}

// The group of a sack, bone bag or other giver: the same rule as the game's (Themes::SackThemeName, then its own kind's look where this game's data has no art for what the path
// gives), by the path's Throwable in the model
static std::string SackGroup(const Model* pModel, const std::string& tlvTheme, PathThrowable ownKind)
{
    PathThrowable throwable = PathThrowable::eNone;
    if (pModel)
    {
        PathThrowableByName(pModel->Properties().mThrowable, throwable);
    }
    std::string theme = Themes::SackThemeName(tlvTheme, throwable, ownKind);
    if (tlvTheme.empty() && (!pModel || pModel->ThemeFactsFor(ThemedType::eSack, theme).mImages.empty()))
    {
        theme = Themes::SackThemeName("", ownKind, ownKind);
    }
    return ThemedGroup(pModel, ThemedType::eSack, theme);
}

static bool SpecForRectangle(const MapObjectBase& object, GameType game, SpriteSpec& spec, int cameraLeft, const Model* pModel, int gameFrame);

bool SpritePlacement::SpecFor(const MapObjectBase& object, GameType game, SpriteSpec& spec, int cameraLeft, const Model* pModel, int gameFrame)
{
    if (!SpecForRectangle(object, game, spec, cameraLeft, pModel, gameFrame))
    {
        return false;
    }
    // A placed type is drawn where the game puts it (Placement::StandingOf), not at its rectangle's bottom centre: the rectangle keeps its left, right and top as authored.
    // The sprites above are worked out from the rectangle's bottom centre; that anchor is replaced here. (A Scrab then puts its x on the grid when it starts.)
    if (pModel)
    {
        const MapObjectBase& o = object;
        const double midX = o.mBaseTlv->mTopLeftX + static_cast<int>(o.mBaseTlv->mBottomRightX) / 2;
        const double bottom = o.mBaseTlv->mTopLeftY + static_cast<double>(o.mBaseTlv->mBottomRightY);
        const std::optional<Placement::Standing> standing = pModel->StandingOf(o);
        if (standing && (spec.mObjY == bottom && (spec.mObjX == midX || o.mBaseTlv->mTlvType == ReliveTypes::eScrab)))
        {
            double x = standing->mX;
            if (o.mBaseTlv->mTlvType == ReliveTypes::eScrab)
            {
                const bool half = static_cast<const relive::Path_Scrab&>(*o.mBaseTlv).mScale == relive::reliveScale::eHalf;
                const FP fpScale = half ? FP_FromDouble(0.5) : FP_FromInteger(1);
                x = game == GameType::eAe ? SnapToXGrid_AE(fpScale, standing->mX) : ((standing->mX > cameraLeft && standing->mX < cameraLeft + 1024) ? cameraLeft + SnapToXGrid_AO(fpScale, standing->mX - cameraLeft) : standing->mX);
            }
            spec.mObjX = x;
            spec.mObjY = standing->mY;
        }
    }
    // AO draws an animated object's picture a few units lower than its y (5, or 0 for the classes that reset it): the same function the game objects take their value from. Not for the lights, whose
    // picture is drawn from explicit coordinates (DoorLight::VRender).
    if (game == GameType::eAo && object.mBaseTlv->mTlvType != ReliveTypes::eLightEffect)
    {
        spec.mDrawYOffset = SpriteDrawOffset::AoY(object.mBaseTlv->mTlvType);
    }
    else if (game == GameType::eAe)
    {
        spec.mDrawYOffset = SpriteDrawOffset::AeY(object.mBaseTlv->mTlvType, spec.mScale < 0.75);
    }
    return true;
}

static bool SpecForRectangle(const MapObjectBase& object, GameType game, SpriteSpec& spec, int cameraLeft, const Model* pModel, int gameFrame)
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
            // What the constructor makes of the TLV is the shared SligInit's: the scale, which way it faces, whether it starts asleep (Slig_Sleeping) or standing. Without lines the floor is not asked
            // (the rectangle is already its placement: the bottom centre).
            SligInit::RunTime runTime;
            const SligInit::Result init = SligInit::Run(tlv, isAe ? Placement::Game::eAe : Placement::Game::eAo, runTime, CollisionLineView());
            spec = {"slig", init.mAsleep ? "Slig_Sleeping" : "Slig_Idle", x + static_cast<int>(w) / 2, y + h, ScaleOf(tlv.mScale), init.mFacingLeft};
            return true;
        }
        case ReliveTypes::eSlog:
        {
            // Slog_Idle: AE AliveLibAE/Slog.cpp:2691 (Init), AO AliveLibAO/Slog.cpp:444. Position = bottom centre of the placed rectangle
            // (Placement.hpp). Scale: != full is half (AE Slog.cpp:142-148). Flip: AE Slog.cpp:162, AO Slog.cpp:111.
            // An asleep Slog starts on Slog_Sleeping: AE Slog.cpp:172-174, AO Slog.cpp:118-121.
            const auto& tlv = static_cast<const relive::Path_Slog&>(base);
            // The asleep, facing and scale are SlogInit's (the constructor's): without lines the floor is not asked (the rectangle is already its placement)
            const SlogInit::Result init = SlogInit::Run(tlv, isAe ? Placement::Game::eAe : Placement::Game::eAo, SlogInit::RunTime(), CollisionLineView());
            spec = {"slog", init.mAsleep ? "Slog_Sleeping" : "Slog_Idle", midX, y + h, ScaleOf(tlv.mScale), init.mFacingLeft};
            return true;
        }
        case ReliveTypes::eMudokon:
        {
            // Mudokon_Idle: AE AliveLibAE/Mudokon.cpp:448, AO AliveLibAO/Mudokon.cpp:157. X = mid X (AE :585, AO :309).
            // Y comes from a raycast along the rectangle's diagonal (AE :573-580, AO :296-299), which the editor does not repeat:
            // the Mudokon is drawn standing on the bottom of the rectangle. Flip: AE :533, AO :265.
            const auto& tlv = static_cast<const relive::Path_Mudokon&>(base);
            // The first animation by job and emotion. AE (Mudokon.cpp:455-560): a wired one listens to Abe (Idle), a sick one crouches (CrouchIdle, :549-553), the others
            // start on Idle and their brain moves them to the job's animation on the first update (Chisel, CrouchScrub; the dump shows both, by update order), which is
            // the one drawn; angry workers and ring givers stay Idle. AO (Mudokon.cpp:141-240): crouch scrub, stand scrub and crouch chant start on their job's animation.
            const char* mudAnim = "Mudokon_Idle";
            using Job = relive::Path_Mudokon::MudJobs;
            if (isAe)
            {
                if (tlv.mEmotion == relive::Path_Mudokon::Mud_TLV_Emotion::eSick)
                {
                    mudAnim = "Mudokon_CrouchIdle";
                }
                else if (tlv.mEmotion != relive::Path_Mudokon::Mud_TLV_Emotion::eWired)
                {
                    mudAnim = tlv.mJob == Job::eChisle ? "Mudokon_Chisel" : tlv.mJob == Job::eSitScrub ? "Mudokon_CrouchScrub" : "Mudokon_Idle";
                }
            }
            else
            {
                mudAnim = tlv.mJob == Job::eSitScrub ? "Mudokon_CrouchScrub" : tlv.mJob == Job::eStandScrub ? "Mudokon_StandScrubLoop" : tlv.mJob == Job::eSitChant ? "Mudokon_CrouchChant" : "Mudokon_Idle";
            }
            // Which way it faces and its scale are MudokonInit's (the constructor's): the floor is not asked (the rectangle is its placement here)
            const MudokonInit::Result init = isAe ? MudokonInit::RunAe(tlv, MudokonInit::RunTime(), CollisionLineView()) : MudokonInit::RunAo(tlv, MudokonInit::RunTime(), CollisionLineView());
            spec = {"abe", mudAnim, midX, y + h, ScaleOf(init.mScale), init.mFacingLeft};
            return true;
        }
        case ReliveTypes::eRingMudokon:
        case ReliveTypes::eLiftMudokon:
        {
            // AO's ring giver and lift Mudokon are a Mudokon (AliveLibAO/Mudokon.cpp:176-232) that starts in Mudokon_Idle, facing as its TLV says, at the bottom centre of its rectangle
            const bool lift = base.mTlvType == ReliveTypes::eLiftMudokon;
            const MudokonInit::Result init = lift ? MudokonInit::RunAo(static_cast<const relive::Path_LiftMudokon&>(base), MudokonInit::RunTime(), CollisionLineView()) : MudokonInit::RunAo(static_cast<const relive::Path_RingMudokon&>(base), MudokonInit::RunTime(), CollisionLineView());
            spec = {"abe", "Mudokon_Idle", midX, y + h, ScaleOf(init.mScale), init.mFacingLeft};
            return true;
        }
        case ReliveTypes::eScrab:
        {
            // Scrab_Idle: AE AliveLibAE/Scrab.cpp:106, AO AliveLibAO/Scrab.cpp:48. Position = the bottom centre of the placed rectangle.
            // It faces the way the Abe it first sees is, not a saved direction, so it is drawn facing right.
            const auto& tlv = static_cast<const relive::Path_Scrab&>(base);
            // The Scrab puts its x on the grid when it starts (MapFollowMe(true): AE AliveLibAE/Scrab.cpp:1563 and the like, AO AliveLibAO/Scrab.cpp:380; AO only inside the camera
            // it is made from, the conditional snap of PLACEMENT_TYPE_RULES.md), so it is drawn there; its rectangle (the placement) is not moved. The same for an original
            // rectangle that the editor placed on load and for a placed one, as both give the same middle.
            const FP fpScale = tlv.mScale == relive::reliveScale::eHalf ? FP_FromDouble(0.5) : FP_FromInteger(1);
            const s32 mid = static_cast<s32>(x) + static_cast<s32>(w) / 2;
            double scrabX = SnapToXGrid_AE(fpScale, mid);
            if (!isAe)
            {
                scrabX = (mid > cameraLeft && mid < cameraLeft + 1024) ? cameraLeft + SnapToXGrid_AO(fpScale, mid - cameraLeft) : mid;
            }
            spec = {"scrab", "Scrab_Idle", scrabX, y + h, ScaleOf(tlv.mScale), false};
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
            // Door.cpp SetDoorPosition: AE SnapToXGrid_AE, AO camera relative), y = the rectangle's bottom (the floor) - 12 * scale, then the theme's yAdjust times the scale (its theme.json: Barracks 14, Bonewerkz 10) and the TLV's offsets.
            const auto& tlv = static_cast<const relive::Path_Door&>(base);
            const double scale = ScaleOf(tlv.mScale);
            const FP fpScale = scale == 0.5 ? FP_FromDouble(0.5) : FP_FromInteger(1);
            const s32 mid = static_cast<s32>(x) + static_cast<s32>(w) / 2;
            const double doorX = isAe ? SnapToXGrid_AE(fpScale, mid) : cameraLeft + SnapToXGrid_AO(fpScale, mid - cameraLeft);
            const double hack = pModel ? pModel->ThemeFactsFor(ThemedType::eDoor, tlv.mTheme).mYAdjust * scale : 0.0;
            spec.mGroupStorage = ThemedGroup(pModel, ThemedType::eDoor, tlv.mTheme);
            spec.mGroup = spec.mGroupStorage.c_str();
            spec.mAnim = tlv.mStartState == relive::Path_Door::DoorStates::eClosed ? "Door_Closed" : "Door_Open";
            spec.mObjX = doorX + tlv.mDoorOffsetX;
            spec.mObjY = y + h - 12.0 * scale + hack + tlv.mDoorOffsetY;
            if (pModel)
            {
                // Where the game's ray from the middle of the rectangle's top finds the floor (DisplayPlacement::Door)
                const DisplayPlacement::Spot spot = pModel->DisplaySpot(object);
                if (spot.mOutcome == DisplayPlacement::Outcome::eAt)
                {
                    spec.mObjX = spot.X();
                    spec.mObjY = spot.Y();
                }
            }
            spec.mScale = scale;
            spec.mFlipX = false;
            return true;
        }
        case ReliveTypes::ePulley:
        {
            // The wheel at the top of a lift's ropes: Lift_TopWheel of the lift's theme, at the x between the lift's two ropes and the pulley TLV's top (AliveLibAE/LiftPoint.cpp:645-700, PulleyInit). The pulley
            // has no picture of its own: the lift that finds it draws it, so a pulley no lift uses shows none.
            if (!pModel)
            {
                return false;
            }
            const auto lifts = pModel->Pulleys().LiftsOf(&object);
            if (lifts.empty())
            {
                return false;
            }
            const auto& lift = static_cast<const relive::Path_LiftPoint&>(*lifts.front()->mBaseTlv);
            const PulleyPairs::LiftEnd* end = pModel->Pulleys().ForLift(lifts.front());
            spec.mGroupStorage = ThemedGroup(pModel, ThemedType::eLiftPoint, lift.mTheme);
            spec.mGroup = spec.mGroupStorage.c_str();
            spec.mAnim = "Lift_TopWheel";
            spec.mObjX = end->mFound.mWheelX;
            spec.mObjY = end->mFound.mWheelY;
            spec.mScale = ScaleOf(lift.mScale);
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

    // ---- types the saved rectangle does not place: drawn where the game will put them (Model::DisplaySpot, relive_lib/ObjectInit/DisplayPlacement.cpp) ----
    if (pModel)
    {
        const DisplayPlacement::Spot spot = pModel->DisplaySpot(object);
        if (spot.mOutcome == DisplayPlacement::Outcome::eAt || spot.mOutcome == DisplayPlacement::Outcome::eNoHit)
        {
            const double sx = spot.X();
            const double sy = spot.Y();
            switch (base.mTlvType)
            {
                case ReliveTypes::eTrapDoor:
                {
                    // TrapDoor_Open/Closed of the door's theme, the one the start state says (relive_lib/GameObjects/TrapDoor.cpp). Flipped when it opens to the right.
                    const auto& tlv = static_cast<const relive::Path_TrapDoor&>(base);
                    const bool open = tlv.mStartState == relive::Path_TrapDoor::StartState::eOpen;
                    spec.mGroupStorage = ThemedGroup(pModel, ThemedType::eTrapDoor, tlv.mTheme);
                    spec.mGroup = spec.mGroupStorage.c_str();
                    spec.mAnim = open ? "TrapDoor_Open" : "TrapDoor_Closed";
                    spec.mObjX = sx;
                    spec.mObjY = sy;
                    spec.mScale = ScaleOf(tlv.mScale);
                    spec.mFlipX = tlv.mDirection == relive::reliveXDirection::eRight;
                    return true;
                }
                case ReliveTypes::eLiftPoint:
                {
                    // Lift_Platform of the lift's theme. Position: the source TLV's, PlatformBase.cpp:117.
                    const auto& tlv = static_cast<const relive::Path_LiftPoint&>(base);
                    spec.mGroupStorage = ThemedGroup(pModel, ThemedType::eLiftPoint, tlv.mTheme);
                    spec.mGroup = spec.mGroupStorage.c_str();
                    spec.mAnim = "Lift_Platform";
                    spec.mObjX = sx;
                    spec.mObjY = sy;
                    spec.mScale = ScaleOf(tlv.mScale);
                    spec.mFlipX = false;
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
                    // PullRingRope_Idle of the ring's theme: AliveLibAE/PullRingRope.cpp, AliveLibAO/PullRingRope.cpp
                    const auto& tlv = static_cast<const relive::Path_PullRingRope&>(base);
                    spec.mGroupStorage = ThemedGroup(pModel, ThemedType::ePullRingRope, tlv.mTheme);
                    spec.mGroup = spec.mGroupStorage.c_str();
                    spec.mAnim = "PullRingRope_Idle";
                    spec.mObjX = sx;
                    spec.mObjY = sy;
                    spec.mScale = ScaleOf(tlv.mScale);
                    spec.mFlipX = false;
                    return true;
                }
                case ReliveTypes::eBirdPortal:
                {
                    // The ring of six doves the portal makes on its first update (IBirdPortal.cpp CreateDovesAndShrykullNumber, Dove.cpp): a static frame, dimmed, since the game makes them
                    // later (when the portal's switch says so). Their places are BirdPortalInit's, from the portal's place. An Abe portal's ring is as wide as sAbePortalWidth (0 to 30, moving): the middle is shown.
                    // Animated (gameFrame > 0): each dove goes on 4 of the 256 of the circle a game frame (Dove.cpp eCircle_3), and an Abe portal's ring widens and narrows by one a game frame
                    // between 0 and 30 (eAlmostACircle_4), starting from the middle and widening.
                    const auto& tlv = static_cast<const relive::Path_BirdPortal&>(base);
                    const bool half = tlv.mScale == relive::reliveScale::eHalf;
                    const FP scale = half ? FP_FromDouble(0.5) : FP_FromInteger(1);
                    BirdPortalInit::Result portal;
                    portal.mXRaw = FP_FromDouble(sx).fpValue;
                    portal.mYRaw = FP_FromDouble(sy).fpValue;
                    s32 width = BirdPortalInit::kRingWidth;
                    if (tlv.mPortalType == relive::Path_BirdPortal::PortalType::eAbe)
                    {
                        const int phase = (BirdPortalInit::kRingWidth / 2 + std::max(gameFrame, 0)) % (2 * BirdPortalInit::kRingWidth);
                        width = phase <= BirdPortalInit::kRingWidth ? phase : 2 * BirdPortalInit::kRingWidth - phase;
                    }
                    for (int i = 0; i < BirdPortalInit::kDoves; ++i)
                    {
                        const FixedSpotRaw dove = BirdPortalInit::DoveAfterUpdates(portal, half, width, i, 1 + std::max(gameFrame, 0) % 64);
                        const double dx = FP_FromRaw(dove.mXRaw).fpValue / 65536.0;
                        const double dy = FP_FromRaw(dove.mYRaw).fpValue / 65536.0;
                        if (i == 0)
                        {
                            // (not dimmed: the doves are the portal as the user sees it; the later start is in the tooltip, not in the picture)
                            spec = {"dove", "Dove_Flying", dx, dy, static_cast<double>(scale.fpValue) / 65536.0, false};
                        }
                        else
                        {
                            spec.mExtra.push_back({dx, dy});
                        }
                    }
                    return true;
                }
                case ReliveTypes::eGlukkonSwitch:
                    // The glukkon switch draws Security_Door_Idle at its X and Y (GlukkonSwitchInit, AliveLibAE/GlukkonSwitch.cpp:31,57-58)
                    spec = {"security_door", "Security_Door_Idle", sx, sy, ScaleOf(static_cast<const relive::Path_GlukkonSwitch&>(base).mScale), false};
                    return true;
                case ReliveTypes::eSecurityDoor:
                    // Security_Door_Idle at the TLV's own X and Y (the middle of the rectangle where one is 0 or less in AE): SecurityDoorInit, AliveLibAE/SecurityDoor.cpp:53-60,
                    // AliveLibAO/SecurityDoor.cpp. The game draws it only while Abe is near; the editor always shows it.
                    spec = {"security_door", "Security_Door_Idle", sx, sy, ScaleOf(static_cast<const relive::Path_SecurityDoor&>(base).mScale), false};
                    return true;
                case ReliveTypes::eStatusLight:
                    // Status_Light_Red at the place StatusLightInit works out (AliveLibAE/StatusLight.cpp:53-64). The game draws it only while its switches say so (red or green); the editor shows the red one.
                    spec = {"status_light", "Status_Light_Red", sx, sy, ScaleOf(static_cast<const relive::Path_StatusLight&>(base).mScale), false};
                    return true;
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
                case ReliveTypes::eFlyingSligSpawner:
                {
                    // FlyingSlig_Idle (AliveLibAE/FlyingSlig.cpp:125, flip :185) at the first end of its track line (:204-222). A spawner makes the same slig from its TLV
                    // (AliveLibAE/FlyingSligSpawner.cpp), so what it will make is shown, dimmed, where it would start.
                    const auto& tlv = static_cast<const relive::Path_FlyingSlig&>(base);
                    spec = {"flying_slig", "FlyingSlig_Idle", sx, sy, ScaleOf(tlv.mScale), tlv.mFacing == relive::reliveXDirection::eLeft};
                    spec.mDimmed = base.mTlvType == ReliveTypes::eFlyingSligSpawner;
                    return true;
                }
                case ReliveTypes::eFleech:
                {
                    // A hanging Fleech: Fleech_SleepingWithTongue (AliveLibAE/Fleech.cpp:138-146), at the floor under its top plus its height
                    const auto& tlv = static_cast<const relive::Path_Fleech&>(base);
                    const FleechInit::Result init = FleechInit::Run(tlv, Placement::Game::eAe, FleechInit::RunTime(), CollisionLineView());
                    spec = {"fleech", "Fleech_SleepingWithTongue", sx, sy, ScaleOf(init.mScale), init.mFacingLeft};
                    return true;
                }
                default:
                    break;
            }
        }
    }

    // ---- types that stand at a fixed anchor of their rectangle (the placed ones at the bottom centre, the objects with a position of their own at the top left or the top
    // middle: the anchor of each was checked against every row of the spawn dump by tests/DisplayDumpTests.cpp) ----
    {
        std::string themedGroup;
        const char* group = nullptr;
        const char* anim = nullptr;
        double scale = 1.0;
        double ox = midX;
        double oy = y + h;
        bool flip = false;
        double stretchW = 0.0;
        double stretchH = 0.0;
        bool ignoreOffset = false;
        int blend = -1;
        std::string groupStorage;
        std::string animStorage;
        auto topLeft = [&]
        { ox = x; oy = y; };
        auto topMiddle = [&]
        { oy = y; };
        switch (base.mTlvType)
        {
            case ReliveTypes::eLever:
                // Lever_Idle of the lever's theme (AliveLibAE/Lever.cpp, AliveLibAO/Lever.cpp); the lever's position is the top middle of its rectangle in AO
                scale = ScaleOf(static_cast<const relive::Path_Lever&>(base).mScale);
                themedGroup = ThemedGroup(pModel, ThemedType::eLever, static_cast<const relive::Path_Lever&>(base).mTheme);
                group = themedGroup.c_str();
                anim = "Lever_Idle";
                break;
            case ReliveTypes::eUXB:
                // UXB_Active: AliveLibAE/UXB.cpp:46,83 (a disabled one starts on UXB_Disabled)
                // A bomb that starts off is UXB_Disabled; the TLV's saved meaning (it was changed by the player) turns that round: AE UXB.cpp:125-165, AO UXB.cpp:114-150
                group = "uxb";
                anim = (static_cast<const relive::Path_UXB&>(base).mStartState == relive::Path_UXB::StartState::eOn) == (base.mTlvSpecificMeaning != 0) ? "UXB_Disabled" : "UXB_Active";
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
                topLeft();
                break;
            case ReliveTypes::eSecurityOrb:
                // Security_Orb at the top left: AE AliveLibAE/SecurityOrb.cpp:47-65, AO AliveLibAO/SecurityOrb.cpp:30-45 (the scale is the TLV's)
                group = "security_orb";
                anim = "Security_Orb";
                scale = ScaleOf(static_cast<const relive::Path_SecurityOrb&>(base).mScale);
                topLeft();
                break;
            case ReliveTypes::eSlurg:
                // Slurg_Move: AliveLibAE/Slurg.cpp:25,65, scale :71-77; faces mFacing
                if (isAe)
                {
                    const auto& tlv = static_cast<const relive::Path_Slurg&>(base);
                    group = "slurg";
                    anim = "Slurg_Move";
                    scale = ScaleOf(tlv.mScale);
                    // (it is never flipped when made: AliveLibAE/Slurg.cpp:93-99 only sets its direction, the flip comes when it turns, :336-348)
                    flip = false;
                }
                break;
            case ReliveTypes::eSlapLock:
                // SlapLock_Initiate: AliveLibAE/SlapLock.cpp:21,40
                group = "slap_lock";
                anim = "SlapLock_Initiate";
                scale = ScaleOf(static_cast<const relive::Path_SlapLock&>(base).mScale);
                break;
            case ReliveTypes::eFootSwitch:
                // FootSwitch_Idle of the switch's theme (AE bottom centre, AO top middle: AliveLibAE/FootSwitch.cpp, AliveLibAO/FootSwitch.cpp)
                themedGroup = ThemedGroup(pModel, ThemedType::eFootSwitch, static_cast<const relive::Path_FootSwitch&>(base).mTheme);
                group = themedGroup.c_str();
                scale = ScaleOf(static_cast<const relive::Path_FootSwitch&>(base).mScale);
                anim = "FootSwitch_Idle";
                if (!isAe)
                {
                    topMiddle();
                }
                break;
            case ReliveTypes::eMineCar:
                // Mine_Car_Open: AliveLibAE/MineCar.cpp:29,44
                group = "mine_car";
                anim = "Mine_Car_Open";
                scale = ScaleOf(static_cast<const relive::Path_MineCar&>(base).mScale);
                break;
            case ReliveTypes::eRockSack:
                // Sack_Idle of the sack's theme (the path's throwable, SackLook.hpp): AE AliveLibAE/RockSack.cpp (bottom centre); AO the top left
                themedGroup = SackGroup(pModel, static_cast<const relive::Path_RockSack&>(base).mTheme, PathThrowable::eRock);
                group = themedGroup.c_str();
                anim = "Sack_Idle";
                scale = ScaleOf(static_cast<const relive::Path_RockSack&>(base).mScale);
                if (!isAe)
                {
                    topLeft();
                }
                break;
            case ReliveTypes::eMeatSack:
                // MeatSack_Idle at the top left: AE AliveLibAE/MeatSack.cpp:37,47, AO AliveLibAO/MeatSack.cpp
                themedGroup = SackGroup(pModel, static_cast<const relive::Path_MeatSack&>(base).mTheme, PathThrowable::eMeat);
                group = themedGroup.c_str();
                anim = "Sack_Idle";
                scale = ScaleOf(static_cast<const relive::Path_MeatSack&>(base).mScale);
                topLeft();
                break;
            case ReliveTypes::eTrainDoor:
                // Door_Train_Closing: AliveLibAE/Door.cpp:554 / relive_lib/GameObjects/Door.cpp:27; no scale field
                if (isAe)
                {
                    group = "doors";
                    anim = "Door_Train_Closing";
                    // (the picture faces the other way round: a right door is the flipped one, as the dump's facing column says)
                    flip = static_cast<const relive::Path_TrainDoor&>(base).mDirection == relive::reliveXDirection::eRight;
                }
                break;
            case ReliveTypes::eSligGetPants:
            case ReliveTypes::eSligGetWings:
                // CrawlingSligLocker_Closed: AliveLibAE/SligGetPantsAndWings.cpp:14,25
                group = "crawling_slig_locker";
                anim = "CrawlingSligLocker_Closed";
                break;
            case ReliveTypes::eCrawlingSligButton:
                // CrawlingSligButton: AliveLibAE/CrawlingSligButton.cpp:33,49
                group = "crawling_slig_button";
                anim = "CrawlingSligButton";
                scale = ScaleOf(static_cast<const relive::Path_CrawlingSligButton&>(base).mScale);
                break;
            case ReliveTypes::eDoorBlocker:
                // Door_Lock_Idle at the top middle: AliveLibAE/DoorBlocker.cpp:20,55
                group = "door_lock";
                anim = "Door_Lock_Idle";
                scale = ScaleOf(static_cast<const relive::Path_DoorBlocker&>(base).mScale);
                topMiddle();
                break;
            case ReliveTypes::eBrewMachine:
                // BrewMachine_Button at the top middle: AliveLibAE/BrewMachine.cpp:22,23
                group = "ungrouped";
                anim = "BrewMachine_Button";
                topMiddle();
                break;
            case ReliveTypes::eTorturedMud:
                // Tortured_Mudokon at the top left: AliveLibAE/TorturedMudokon.cpp:20
                group = "tortured_mudokon";
                anim = "Tortured_Mudokon";
                topLeft();
                break;
            case ReliveTypes::eWater:
                // WaterDrop at the top left: AliveLibAE/Water.cpp:21,24
                group = "ungrouped";
                anim = "WaterDrop";
                topLeft();
                break;
            case ReliveTypes::eSlamDoor:
            {
                // The slam door's theme, closed or opening by its start state: AliveLibAE/SlamDoor.cpp
                const auto& tlv = static_cast<const relive::Path_SlamDoor&>(base);
                themedGroup = ThemedGroup(pModel, ThemedType::eSlamDoor, tlv.mTheme);
                group = themedGroup.c_str();
                anim = tlv.mStartClosed ? "SlamDoor_Closed" : "SlamDoor_Opening";
                scale = ScaleOf(tlv.mScale);
                break;
            }
            case ReliveTypes::eBackgroundAnimation:
            {
                // The animation the TLV names, at the top left: relive_lib/GameObjects/BackgroundAnimation.cpp:30-45. Blended as the TLV says (semi transparent with its mode); its layer is not drawn
                const auto& tlv = static_cast<const relive::Path_BackgroundAnimation&>(base);
                const char* name = BgAnimName(isAe, tlv.mAnimId);
                group = "background_animation";
                anim = name ? name : "BG_unknown_animation_id";
                blend = tlv.mIsSemiTrans ? static_cast<int>(tlv.mSemiTransMode) : -1;
                topLeft();
                break;
            }
            case ReliveTypes::eLightEffect:
            {
                // AO's lights: LightLayout says which, the same call the game's DoorLight makes. The Star is made but never drawn (LightEffect::VRender is empty): no sprite
                if (isAe)
                {
                    break;
                }
                const auto& tlv = static_cast<const relive::Path_LightEffect&>(base);
                const LightLayout::Light light = LightLayout::For(static_cast<s32>(tlv.mType), false, tlv.mDirection == relive::reliveXDirection::eLeft, static_cast<s32>(x), static_cast<s32>(y), tlv.mSize);
                if (!light.mDrawn)
                {
                    break;
                }
                groupStorage = light.mAnimGroup;
                animStorage = light.mAnimName;
                group = groupStorage.c_str();
                anim = animStorage.c_str();
                stretchW = light.mWidth;
                stretchH = light.mHeight;
                ox = light.mX - light.mWidth / 2;
                oy = light.mY - light.mHeight / 2;
                flip = light.mFlipX;
                ignoreOffset = light.mIgnorePosOffset;
                blend = light.mSemiTrans ? light.mBlendMode : -1;
                break;
            }
            case ReliveTypes::eHintFly:
                // HintFly at the top left: AliveLibAO/HintFly.cpp:70-71
                group = "ungrouped";
                anim = "HintFly";
                topLeft();
                break;
            case ReliveTypes::eFlintLockFire:
                // FlintLock_Hammers_Disabled at the top left: AliveLibAO/FlintLockFire.cpp:31-38
                group = "flint_lock";
                anim = "FlintLock_Hammers_Disabled";
                scale = ScaleOf(static_cast<const relive::Path_FlintLockFire&>(base).mScale);
                topLeft();
                break;
            case ReliveTypes::eHoneySack:
                // HoneySack_Hanging at the top left: AliveLibAO/HoneySack.cpp:22,34
                group = "honey_sack";
                anim = "HoneySack_Hanging";
                scale = ScaleOf(static_cast<const relive::Path_HoneySack&>(base).mScale);
                topLeft();
                break;
            case ReliveTypes::eZBall:
                // Swinging_Ball_Normal at the top left: AliveLibAO/ZBall.cpp:66-67
                group = "swinging_ball";
                anim = "Swinging_Ball_Normal";
                scale = ScaleOf(static_cast<const relive::Path_ZBall&>(base).mScale);
                topLeft();
                break;
            case ReliveTypes::eRollingBallStopper:
                // Stone_Ball_Stopper at the top left: relive_lib/GameObjects/RollingBallStopper.cpp:19-20
                group = "ungrouped";
                anim = "Stone_Ball_Stopper";
                scale = ScaleOf(static_cast<const relive::Path_RollingBallStopper&>(base).mScale);
                flip = static_cast<const relive::Path_RollingBallStopper&>(base).mStopDirection == relive::reliveXDirection::eLeft;
                topLeft();
                break;
            case ReliveTypes::eTimedMine:
                // TimedMine_Idle: relive_lib/GameObjects/TimedMine.cpp:47,64. AO: (left + 12, top + 24) whatever the rectangle (:86-90); AE: the middle of the top, then a ray (:92-109)
                group = "timed_mine";
                anim = "TimedMine_Idle";
                scale = ScaleOf(static_cast<const relive::Path_TimedMine&>(base).mScale);
                if (!isAe)
                {
                    ox = x + 12;
                    oy = y + 24;
                }
                break;
            case ReliveTypes::eSecurityClaw:
                // AO: the upper claw (Security_Claw_Upper_Rotating) two to the right of the left edge: AliveLibAO/SecurityClaw.cpp:57,73. AE: the claw TLV makes a
                // SecurityOrb at the top left (the dump's class for it), AliveLibAE/SecurityOrb.cpp:47-65
                scale = ScaleOf(static_cast<const relive::Path_SecurityClaw&>(base).mScale);
                group = isAe ? "security_orb" : "security_claw";
                anim = isAe ? "Security_Orb" : "Security_Claw_Upper_Rotating";
                ox = isAe ? x : x + 2;
                oy = y;
                break;
            case ReliveTypes::eBellHammer:
            {
                // BellHammer_Idle at (left + 82, top + 94), flipped when it points right: AliveLibAO/BellHammer.cpp:15,35-36,54-57
                const auto& tlv = static_cast<const relive::Path_BellHammer&>(base);
                group = "bell_hammer";
                anim = "BellHammer_Idle";
                scale = ScaleOf(tlv.mScale);
                flip = tlv.mDirection == relive::reliveXDirection::eRight;
                ox = x + 82;
                oy = y + 94;
                break;
            }
            case ReliveTypes::eChimeLock:
                // Chime_Ball at (left, top + 40): AliveLibAO/ChimeLock.cpp:36-37,114-115 (the bells around it are made by the lock, not drawn)
                group = "chime";
                anim = "Chime_Ball";
                scale = ScaleOf(static_cast<const relive::Path_ChimeLock&>(base).mScale);
                topLeft();
                oy = y + 40;
                break;
            case ReliveTypes::eBackgroundGlukkon:
                // Background_Glukkon_Idle at the top left, its scale a percentage: AliveLibAO/BackgroundGlukkon.cpp:35,48
                group = "glukkons";
                anim = "Background_Glukkon_Idle";
                scale = static_cast<const relive::Path_BackgroundGlukkon&>(base).mScalePercent / 100.0;
                topLeft();
                break;
            default:
                break;
        }
        if (group)
        {
            spec.mGroupStorage = group;
            spec.mGroup = spec.mGroupStorage.c_str();
            spec.mObjX = ox;
            spec.mObjY = oy;
            spec.mScale = scale;
            spec.mFlipX = flip;
            spec.mStretchW = stretchW;
            spec.mStretchH = stretchH;
            spec.mIgnoreOffset = ignoreOffset;
            spec.mBlend = blend;
            // anim points at storage that goes with this function: keep its own copy
            spec.mAnimStorage = anim;
            spec.mAnim = spec.mAnimStorage.c_str();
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
            const GreeterInit::Result init = GreeterInit::Run(tlv, Placement::Game::eAe, GreeterInit::RunTime(), CollisionLineView());
            spec = {"greeter", "Greeter_Moving", midX, y + h, ScaleOf(tlv.mScale), init.mFacingLeft};
            return true;
        }
        case ReliveTypes::eBoneBag:
        {
            // BoneBag_Idle: AliveLibAE/BoneBag.cpp:58. Position = (mid X, bottom): BoneBag.cpp:62-63.
            const auto& tlv = static_cast<const relive::Path_BoneBag&>(base);
            const std::string sackGroup = SackGroup(pModel, tlv.mTheme, PathThrowable::eBone);
            spec = {"", "Sack_Idle", midX, y + h, ScaleOf(tlv.mScale), false};
            spec.mGroupStorage = sackGroup;
            spec.mGroup = spec.mGroupStorage.c_str();
            return true;
        }
        case ReliveTypes::eCrawlingSlig:
        {
            // CrawlingSlig_Idle: AliveLibAE/CrawlingSlig.cpp:96. Position = the bottom centre of the placed rectangle. It crawls a random way (:139), drawn facing right.
            const auto& tlv = static_cast<const relive::Path_CrawlingSlig&>(base);
            spec = {"crawling_slig", tlv.mStartState == relive::Path_CrawlingSlig::StartState::eAwake ? "CrawlingSlig_Idle" : "CrawlingSlig_Snoozing", midX, y + h, ScaleOf(tlv.mScale), false};
            return true;
        }
        case ReliveTypes::eFleech:
        {
            // Fleech_Idle: AliveLibAE/Fleech.cpp:1509 (Init, called at :115). Position = the bottom centre of the placed rectangle. A hanging Fleech is not placed:
            // the game makes it at the left of its rectangle, its y below that, and the picture shows it there (Fleech.cpp:140-143). Scale: != full is half,
            // :105-112. Flip: Fleech.cpp:117.
            const auto& tlv = static_cast<const relive::Path_Fleech&>(base);
            const FleechInit::Result init = FleechInit::Run(tlv, Placement::Game::eAe, FleechInit::RunTime(), CollisionLineView());
            spec = {"fleech", tlv.mAsleep ? "Fleech_Sleeping" : "Fleech_Idle", tlv.mHanging ? x : midX, y + h, ScaleOf(init.mScale), init.mFacingLeft};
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
            // facing (the spawn type overrides it) and scale: GlukkonInit's
            const GlukkonInit::Result init = GlukkonInit::Run(tlv, Placement::Game::eAe, GlukkonInit::RunTime(), CollisionLineView());
            spec = {"glukkons", anim, midX, y + h, ScaleOf(init.mScale), init.mFacingLeft};
            return true;
        }
        case ReliveTypes::eFlyingSlig:
        case ReliveTypes::eFlyingSligSpawner:
        {
            // FlyingSlig_Idle: AliveLibAE/FlyingSlig.cpp:125. Position = (mid X, y), FlyingSlig.cpp:204-205 (a raycast along the
            // diagonal can move it, :209-222). Flip: FlyingSlig.cpp:185. A spawner makes it (dimmed here).
            const auto& tlv = static_cast<const relive::Path_FlyingSlig&>(base);
            spec = {"flying_slig", "FlyingSlig_Idle", midX, y, ScaleOf(tlv.mScale), tlv.mFacing == relive::reliveXDirection::eLeft};
            spec.mDimmed = base.mTlvType == ReliveTypes::eFlyingSligSpawner;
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
    const double width = spec.mStretchW > 0 ? spec.mStretchW : frame.mWidth * k * spec.mScale;
    const double height = spec.mStretchH > 0 ? spec.mStretchH : frame.mHeight * spec.mScale;
    if (spec.mIgnoreOffset)
    {
        // Drawn from its own corner, with no frame offsets (Animation::VRender with IgnorePosOffset)
        return QRectF(spec.mFlipX ? spec.mObjX - width : spec.mObjX, spec.mObjY + spec.mDrawYOffset, width, height);
    }

    // AE offsets are in picture pixels (Animation.cpp:100-101, 150-161: added after the object's x is converted),
    // AO's are already in level units (the whole x is converted at the end, :177-181).
    const double xOffset = (game == GameType::eAe ? frame.mXOffset * k : frame.mXOffset) * spec.mScale;
    // A scaled animation is also moved up by one (Animation.cpp:140).
    const double yOffset = frame.mYOffset * spec.mScale - (spec.mScale != 1.0 ? 1.0 : 0.0);

    const double left = spec.mFlipX ? spec.mObjX - (xOffset + width) : spec.mObjX + xOffset;
    return QRectF(left, spec.mObjY + yOffset + spec.mDrawYOffset, width, height);
}
