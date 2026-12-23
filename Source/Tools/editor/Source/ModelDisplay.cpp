#include "Model.hpp"
#include "../../relive_lib/data_conversion/relive_tlvs.hpp"

// Where the game will put the objects the saved level does not place (DisplayPlacement.hpp): the typed TLV's fields as the rules read them (the json names), the
// path's lines and its trap doors and lifts. Display only.

static Placement::Game GameOf(GameType game)
{
    return game == GameType::eAo ? Placement::Game::eAo : Placement::Game::eAe;
}

static bool HalfScale(relive::reliveScale scale)
{
    return scale == relive::reliveScale::eHalf;
}

static std::string Bool(bool value)
{
    return value ? "true" : "false";
}

// The TLV's type name as the json has it, and its scale and facts. False for a type with no display rule or run time reason.
static bool DescribeObject(const Model& model, const MapObjectBase& object, std::string& type, bool& half, Placement::Facts& facts)
{
    const relive::Path_TLV* tlv = object.mBaseTlv;
    switch (tlv->mTlvType)
    {
        case ReliveTypes::eDoor:
        {
            const relive::Path_Door& door = *static_cast<const relive::Path_Door*>(tlv);
            type = "door";
            half = HalfScale(door.mScale);
            facts["theme"] = door.mTheme;
            facts["theme_y_adjust"] = std::to_string(model.ThemeFactsFor(ThemedType::eDoor, door.mTheme).mYAdjust);
            facts["door_offset_x"] = std::to_string(door.mDoorOffsetX);
            facts["door_offset_y"] = std::to_string(door.mDoorOffsetY);
            return true;
        }
        case ReliveTypes::eBirdPortal:
        {
            const relive::Path_BirdPortal& portal = *static_cast<const relive::Path_BirdPortal*>(tlv);
            type = "bird_portal";
            half = HalfScale(portal.mScale);
            facts["portal_type"] = portal.mPortalType == relive::Path_BirdPortal::PortalType::eAbe ? "abe" : (portal.mPortalType == relive::Path_BirdPortal::PortalType::eShrykull ? "shrykull" : "worker");
            return true;
        }
        case ReliveTypes::eMovingBomb:
            type = "moving_bomb";
            half = HalfScale(static_cast<const relive::Path_MovingBomb*>(tlv)->mScale);
            return true;
        case ReliveTypes::eFlyingSlig:
            type = "flying_slig";
            half = HalfScale(static_cast<const relive::Path_FlyingSlig*>(tlv)->mScale);
            return true;
        case ReliveTypes::eBat:
            type = "bat";
            half = HalfScale(static_cast<const relive::Path_Bat*>(tlv)->mScale);
            return true;
        case ReliveTypes::SlingMud:
            type = "sling_mudokon";
            half = HalfScale(static_cast<const relive::Path_SlingMudokon*>(tlv)->mScale);
            return true;
        case ReliveTypes::eParamiteWebLine:
            type = "paramite_web_line";
            half = HalfScale(static_cast<const relive::Path_ParamiteWebLine*>(tlv)->mScale);
            return true;
        case ReliveTypes::eFleech:
        {
            const relive::Path_Fleech& fleech = *static_cast<const relive::Path_Fleech*>(tlv);
            type = "fleech";
            half = HalfScale(fleech.mScale);
            facts["hanging"] = Bool(fleech.mHanging);
            return true;
        }
        case ReliveTypes::eTrapDoor:
        {
            const relive::Path_TrapDoor& door = *static_cast<const relive::Path_TrapDoor*>(tlv);
            type = "trap_door";
            half = HalfScale(door.mScale);
            facts["bound_min_y"] = std::to_string(model.ThemeFactsFor(ThemedType::eTrapDoor, door.mTheme).mBoundMinY);
            return true;
        }
        case ReliveTypes::eLiftPoint:
        {
            const relive::Path_LiftPoint& lift = *static_cast<const relive::Path_LiftPoint*>(tlv);
            type = "lift_point";
            half = HalfScale(lift.mScale);
            facts["lift_point_id"] = std::to_string(lift.mLiftPointId);
            facts["is_start_point"] = Bool(lift.mIsStartPoint);
            facts["bound_min_y"] = std::to_string(model.ThemeFactsFor(ThemedType::eLiftPoint, lift.mTheme).mBoundMinY);
            return true;
        }
        case ReliveTypes::eDrill:
        {
            const relive::Path_Drill& drill = *static_cast<const relive::Path_Drill*>(tlv);
            type = "drill";
            half = HalfScale(drill.mScale);
            facts["drill_direction"] = drill.mDrillDirection == relive::Path_Drill::DrillDirection::eDown ? "down" : drill.mDrillDirection == relive::Path_Drill::DrillDirection::eLeft ? "left" : "right";
            facts["start_position_bottom"] = Bool(drill.mStartPositionBottom);
            return true;
        }
        case ReliveTypes::ePullRingRope:
        {
            const relive::Path_PullRingRope& ring = *static_cast<const relive::Path_PullRingRope*>(tlv);
            type = "pull_ring_rope";
            half = HalfScale(ring.mScale);
            facts["rope_length"] = std::to_string(ring.mRopeLength);
            return true;
        }
        case ReliveTypes::eSecurityDoor:
        {
            const relive::Path_SecurityDoor& door = *static_cast<const relive::Path_SecurityDoor*>(tlv);
            type = "security_door";
            half = HalfScale(door.mScale);
            facts["xpos"] = std::to_string(door.mXPos);
            facts["ypos"] = std::to_string(door.mYPos);
            return true;
        }
        case ReliveTypes::eGlukkonSwitch:
        {
            const relive::Path_GlukkonSwitch& sw = *static_cast<const relive::Path_GlukkonSwitch*>(tlv);
            type = "glukkon_switch";
            half = HalfScale(sw.mScale);
            facts["xpos"] = std::to_string(sw.mXPos);
            facts["ypos"] = std::to_string(sw.mYPos);
            return true;
        }
        case ReliveTypes::eMotionDetector:
        {
            const relive::Path_MotionDetector& md = *static_cast<const relive::Path_MotionDetector*>(tlv);
            type = "motion_detector";
            half = HalfScale(md.mScale);
            facts["device_x"] = std::to_string(md.mDeviceX);
            facts["device_y"] = std::to_string(md.mDeviceY);
            return true;
        }
        case ReliveTypes::eMeatSaw:
        {
            const relive::Path_MeatSaw& saw = *static_cast<const relive::Path_MeatSaw*>(tlv);
            type = "meat_saw";
            half = HalfScale(saw.mScale);
            facts["y_travel_distance"] = std::to_string(saw.mYTravelDistance);
            return true;
        }
        case ReliveTypes::eStatusLight:
        {
            const relive::Path_StatusLight& light = *static_cast<const relive::Path_StatusLight*>(tlv);
            type = "status_light";
            half = HalfScale(light.mScale);
            facts["ignore_grid_snapping"] = Bool(light.mIgnoreGridSnapping);
            return true;
        }
        case ReliveTypes::eDoorFlame:
            type = "door_flame";
            half = HalfScale(static_cast<const relive::Path_DoorFlame*>(tlv)->mScale);
            return true;
        case ReliveTypes::eDove:
        {
            const relive::Path_Dove& dove = *static_cast<const relive::Path_Dove*>(tlv);
            type = "dove";
            half = HalfScale(dove.mScale);
            facts["pixel_perfect"] = Bool(dove.mPixelPerfect);
            return true;
        }
        case ReliveTypes::eParamite:
            type = "paramite";
            return true;
        case ReliveTypes::eScrab:
            type = "scrab";
            return true;
        case ReliveTypes::eFallingItem:
            type = "falling_item";
            return true;
        case ReliveTypes::eSligBoundLeft:
            type = "slig_bound_left";
            return true;
        case ReliveTypes::eSligBoundRight:
            type = "slig_bound_right";
            return true;
        case ReliveTypes::eSligSpawner:
            type = "slig_spawner";
            return true;
        case ReliveTypes::eSlogSpawner:
            type = "slog_spawner";
            return true;
        case ReliveTypes::eScrabSpawner:
            type = "scrab_spawner";
            return true;
        case ReliveTypes::eFlyingSligSpawner:
            type = "flying_slig_spawner";
            return true;
        default:
            return false;
    }
}

DisplayPlacement::Spot Model::DisplaySpot(const MapObjectBase& object) const
{
    DisplayPlacement::Object o;
    o.mGame = GameOf(mGame);
    if (!DescribeObject(*this, object, o.mType, o.mHalfScale, o.mFacts))
    {
        return DisplayPlacement::Spot();
    }
    std::string reason;
    if (!DisplayPlacement::HasRule(o.mGame, o.mType) && !DisplayPlacement::IsRuntime(o.mGame, o.mType, reason) && o.mType != "dove")
    {
        return DisplayPlacement::Spot();
    }
    o.mKey = object.mBaseTlv->mId.ToString();
    o.mRect = {object.XPos(), object.YPos(), ObjectWidth(object), ObjectHeight(object)};
    o.mLevel = mLevelName;
    const EditorCamera* pCamera = CameraForObject(object);
    o.mCameraX = pCamera ? pCamera->mX : 0;
    o.mCameraY = pCamera ? pCamera->mY : 0;

    DisplayPlacement::Scene scene;
    scene.mLines.reserve(mCollisions.size());
    for (const auto& line : mCollisions)
    {
        scene.mLines.push_back(line->mLine);
    }
    for (const auto& camera : mCameras)
    {
        for (const auto& other : camera->mMapObjects)
        {
            DisplayPlacement::PlatformTlv p;
            if (other->mBaseTlv->mTlvType == ReliveTypes::eTrapDoor)
            {
                const relive::Path_TrapDoor& door = *static_cast<const relive::Path_TrapDoor*>(other->mBaseTlv);
                p.mTlv.mHalfScale = HalfScale(door.mScale);
                p.mStartsOpen = door.mStartState == relive::Path_TrapDoor::StartState::eOpen;
                p.mBoundMinY = ThemeFactsFor(ThemedType::eTrapDoor, door.mTheme).mBoundMinY;
            }
            else if (other->mBaseTlv->mTlvType == ReliveTypes::eLiftPoint)
            {
                const relive::Path_LiftPoint& lift = *static_cast<const relive::Path_LiftPoint*>(other->mBaseTlv);
                p.mTlv.mHalfScale = HalfScale(lift.mScale);
                p.mTlv.mIsLift = true;
                p.mTlv.mLiftId = lift.mLiftPointId;
                p.mTlv.mIsStartPoint = lift.mIsStartPoint;
                p.mBoundMinY = ThemeFactsFor(ThemedType::eLiftPoint, lift.mTheme).mBoundMinY;
            }
            else
            {
                continue;
            }
            p.mTlv.mKey = other->mBaseTlv->mId.ToString();
            p.mTlv.mRect = {other->XPos(), other->YPos(), ObjectWidth(*other), ObjectHeight(*other)};
            p.mTlv.mCameraX = camera->mX;
            p.mTlv.mCameraY = camera->mY;
            scene.mPlatforms.push_back(p);
        }
    }
    return DisplayPlacement::Where(o, scene);
}
