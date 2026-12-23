#include <array>
#include "../GameView.hpp"
#include "../BombCycle.hpp"
#include "../TrapCycle.hpp"
#include "../../GameObjects/TrapDoor.hpp"
#include "../Domain.hpp"
#include "../../GameObjects/IBirdPortal.hpp"
#include "../../BaseMap.hpp"
#include "../../BinaryPath.hpp"
#include "../../Collisions.hpp"
#include "../../data_conversion/relive_tlvs.hpp"
#include "../../Engine.hpp"
#include "../../GameType.hpp"
#include "../../GameObjects/BaseAliveGameObject.hpp"
#include "../../data_conversion/EnumSerialization.hpp"
#include "../../../AliveLibAE/Abe.hpp"
#include "../../../AliveLibAE/BrewMachine.hpp"
#include "../../../AliveLibAE/Input.hpp"
#include "../../../AliveLibAO/Abe.hpp"
#include "../../../AliveLibAO/Bat.hpp"
#include "../../../AliveLibAO/ZBall.hpp"
#include "../../../AliveLibAO/FallingItem.hpp"
#include "../../../AliveLibAO/MovingBomb.hpp"
#include "../../../AliveLibAO/Rock.hpp"
#include "../../../AliveLibAE/FallingItem.hpp"
#include "../../../AliveLibAO/Slig.hpp"
#include "../../../AliveLibAO/Slog.hpp"
#include "../../../AliveLibAE/Mudokon.hpp"
#include "../../../AliveLibAE/Greeter.hpp"
#include "../../../AliveLibAE/UXB.hpp"
#include "../../../AliveLibAO/UXB.hpp"
#include "../../../AliveLibAE/Drill.hpp"
#include "../../GameObjects/GasCountDown.hpp"
#include "../../../AliveLibAE/MovingBomb.hpp"
#include "../../../AliveLibAE/MotionDetector.hpp"
#include "../../../AliveLibAE/Slig.hpp"
#include "../../../AliveLibAE/Glukkon.hpp"
#include "../../../AliveLibAE/EvilFart.hpp"
#include "../../../AliveLibAE/FlyingSlig.hpp"
#include "../../../AliveLibAE/Slog.hpp"
#include "../../GameObjects/BaseThrowable.hpp"
#include "../../GameObjects/ThrowableArray.hpp"
#include "../../../AliveLibAE/Fleech.hpp"
#include "../../../AliveLibAE/Paramite.hpp"
#include "../../../AliveLibAE/SlapLock.hpp"
#include "../../../AliveLibAE/SecurityDoor.hpp"
#include "../../../AliveLibAE/GameSpeak.hpp"
#include "../../../AliveLibAO/GameSpeak.hpp"
#include "../../../AliveLibAE/DDCheat.hpp"
#include "../../../AliveLibAO/Mudokon.hpp"
#include "../../../AliveLibAO/DDCheat.hpp"
#include "../../../AliveLibAO/MotionDetector.hpp"
#include "../../../AliveLibAO/Scrab.hpp"
#include "../../../AliveLibAO/Paramite.hpp"
#include "../../../AliveLibAO/SlingMudokon.hpp"
#include "../../../AliveLibAO/ChimeLock.hpp"
#include "../../../AliveLibAO/Elum.hpp"
#include "../../../AliveLibAO/BeeSwarm.hpp"
#include "../../../AliveLibAO/MeatSaw.hpp"
#include "../../../AliveLibAO/SecurityDoor.hpp"
#include "../../../AliveLibAO/SecurityClaw.hpp"
#include "../../SwitchStates.hpp"
#include "../../GameObjects/PlatformBase.hpp"
#include "GameViewHelpers.hpp"
extern s16 gNumCamSwappers; // Engine.cpp

namespace BotAe {

Through GameView::ThroughOf(bool isAe, s16 motion)
{
    if (isAe)
    {
        switch (static_cast<eAbeMotions>(motion))
        {
            case eAbeMotions::Motion_114_DoorEnter:
            case eAbeMotions::Motion_115_DoorExit:
                return Through::eDoor;
            case eAbeMotions::Motion_75_JumpIntoWell_45C7B0:
            case eAbeMotions::Motion_76_ToInsideOfAWellLocal_45CA40:
            case eAbeMotions::Motion_77_ToWellShotOut_45D130:
            case eAbeMotions::Motion_78_WellBegin_45C810:
            case eAbeMotions::Motion_79_InsideWellLocal_45CA60:
            case eAbeMotions::Motion_80_WellShotOut_45D150:
            case eAbeMotions::jMotion_81_WellBegin_45C7F0:
            case eAbeMotions::Motion_82_InsideWellExpress_45CC80:
            case eAbeMotions::Motion_83_WellExpressShotOut_45CF70:
                return Through::eWell;
            case eAbeMotions::Motion_13_HoistBegin_452B20:
            case eAbeMotions::Motion_14_HoistIdle_452440:
            case eAbeMotions::Motion_15_HoistLand_452BA0:
            case eAbeMotions::Motion_65_LedgeAscend_4548E0:
            case eAbeMotions::Motion_66_LedgeDescend_454970:
            case eAbeMotions::Motion_67_LedgeHang_454E20:
            case eAbeMotions::Motion_68_ToOffScreenHoist_454B80:
            case eAbeMotions::Motion_69_LedgeHangWobble_454EF0:
            case eAbeMotions::Motion_70_RingRopePullHang_455AF0:
            case eAbeMotions::Motion_92_ForceDownFromHoist:
                return Through::eHoist;
            case eAbeMotions::Motion_121_LiftGrabBegin:
            case eAbeMotions::Motion_122_LiftGrabEnd:
            case eAbeMotions::Motion_123_LiftGrabIdle:
            case eAbeMotions::Motion_124_LiftUseUp:
            case eAbeMotions::Motion_125_LiftUseDown:
                return Through::eLift;
            case eAbeMotions::Motion_99_LeverUse:
                return Through::eLever;
            case eAbeMotions::Motion_126_TurnWheelBegin:
            case eAbeMotions::Motion_127_TurnWheelLoop:
            case eAbeMotions::Motion_128_TurnWheelEnd:
                return Through::eWheel;
            case eAbeMotions::Motion_111_PickupItem:
                return Through::ePickUp;
            case eAbeMotions::Motion_104_RockThrowStandingHold:
            case eAbeMotions::Motion_105_RockThrowStandingThrow:
            case eAbeMotions::Motion_106_RockThrowStandingEnd:
            case eAbeMotions::Motion_107_RockThrowCrouchingHold:
            case eAbeMotions::Motion_108_RockThrowCrouchingThrow:
                return Through::eThrow;
            case eAbeMotions::Motion_116_MineCarEnter:
            case eAbeMotions::Motion_117_InMineCar:
            case eAbeMotions::Motion_118_MineCarExit:
                return Through::eMineCar;
            case eAbeMotions::Motion_88_GrenadeMachineUse:
            case eAbeMotions::Motion_89_BrewMachineBegin:
            case eAbeMotions::Motion_90_BrewMachineEnd:
                return Through::eMachine;
            case eAbeMotions::Motion_86_HandstoneBegin:
            case eAbeMotions::Motion_87_HandstoneEnd:
                return Through::eHandStone;
            case eAbeMotions::Motion_100_SlapBomb:
                return Through::eSlap;
            default:
                return Through::eNone;
        }
    }
    switch (static_cast<AO::eAbeMotions>(motion))
    {
        case AO::eAbeMotions::Motion_156_DoorEnter:
        case AO::eAbeMotions::Motion_157_DoorExit:
            return Through::eDoor;
        case AO::eAbeMotions::Motion_74_JumpIntoWell:
        case AO::eAbeMotions::Motion_75_ToInsideOfAWellLocal:
        case AO::eAbeMotions::Motion_76_ToWellShotOut:
        case AO::eAbeMotions::Motion_77_WellBegin:
        case AO::eAbeMotions::Motion_78_InsideWellLocal:
        case AO::eAbeMotions::Motion_79_WellShotOut:
        case AO::eAbeMotions::Motion_80_430EF0:
        case AO::eAbeMotions::Motion_81_InsideWellExpress:
        case AO::eAbeMotions::Motion_82_WellExpressShotOut:
        case AO::eAbeMotions::Motion_83_430F00:
        case AO::eAbeMotions::Motion_84_ToInsideWellLocal:
        case AO::eAbeMotions::Motion_85_ToWellShotOut:
            return Through::eWell;
        case AO::eAbeMotions::Motion_16_HoistBegin:
        case AO::eAbeMotions::Motion_17_HoistIdle:
        case AO::eAbeMotions::Motion_18_HoistLand:
        case AO::eAbeMotions::Motion_64_LedgeAscend:
        case AO::eAbeMotions::Motion_65_LedgeDescend:
        case AO::eAbeMotions::Motion_66_LedgeHang:
        case AO::eAbeMotions::Motion_67_ToOffScreenHoist:
        case AO::eAbeMotions::Motion_68_LedgeHangWobble:
        case AO::eAbeMotions::Motion_69_RingRopePullHang:
        case AO::eAbeMotions::Motion_92_ForceDownFromHoist:
        case AO::eAbeMotions::Motion_99_HoistBeginLong:
            return Through::eHoist;
        case AO::eAbeMotions::Motion_131_LiftUseUp:
        case AO::eAbeMotions::Motion_132_LiftUseDown:
        case AO::eAbeMotions::Motion_133_LiftGrabBegin:
        case AO::eAbeMotions::Motion_134_LiftGrabEnd:
        case AO::eAbeMotions::Motion_135_LiftGrabIdle:
            return Through::eLift;
        case AO::eAbeMotions::Motion_101_LeverUse:
            return Through::eLever;
        case AO::eAbeMotions::Motion_149_PickupItem:
            return Through::ePickUp;
        case AO::eAbeMotions::Motion_142_RockThrowStandingHold:
        case AO::eAbeMotions::Motion_143_RockThrowStandingThrow:
        case AO::eAbeMotions::Motion_144_RockThrowStandingEnd:
        case AO::eAbeMotions::Motion_145_RockThrowCrouchingHold:
        case AO::eAbeMotions::Motion_146_RockThrowCrouchingThrow:
            return Through::eThrow;
        case AO::eAbeMotions::Motion_90_GrenadeMachineUse:
            return Through::eMachine;
        case AO::eAbeMotions::Motion_88_HandstoneBegin:
        case AO::eAbeMotions::Motion_89_HandstoneEnd:
            return Through::eHandStone;
        case AO::eAbeMotions::Motion_127_SlapBomb:
            return Through::eSlap;
        case AO::eAbeMotions::Motion_136_ElumMountEnd:
        case AO::eAbeMotions::Motion_137_ElumUnmountBegin:
        case AO::eAbeMotions::Motion_138_ElumUnmountEnd:
        case AO::eAbeMotions::Motion_139_ElumMountBegin:
            return Through::eMount;
        default:
            return Through::eNone;
    }
}

static NavFeature MakeFeature(FeatureKind kind, const relive::Path_TLV& tlv, s32 camera, u32 id)
{
    NavFeature f;
    f.mKind = kind;
    f.mX1 = tlv.mTopLeftX;
    f.mY1 = tlv.mTopLeftY;
    f.mX2 = tlv.mBottomRightX;
    f.mY2 = tlv.mBottomRightY;
    f.mCamera = camera;
    f.mId = id;
    return f;
}

NavInput GameView::BuildNavInput(BinaryPath& path, s32 level, s32 pathId)
{
    NavInput in;
    in.mPath = pathId;
    const std::set<s32> cycling = CyclingTrapSwitches(path);
    s32 brews = 0;
    std::vector<std::array<s32, 3>> movers;
    std::set<s32> setters;
    // The lift points a lift starts at (x, id), the ones that only say so too
    std::vector<std::pair<s32, s32>> liftStarts;
    // (AO's moving bombs that wait for a switch to set them going: their feature, that switch, and their own box)
    std::vector<std::array<s32, 6>> stillBombs;
    std::vector<NavFeature> aoTracks;
    // (the hazards of flying mines that wait for a switch: their feature, and that switch)
    std::vector<std::array<s32, 2>> sleeperHazards;
    // (the points a lift only starts at, between its stops: x, y, id)
    std::vector<std::array<s32, 3>> startOnly;
    // (the stops a lift mover takes the lift past, middle ones that say so: x, y, id)
    std::set<std::array<s32, 3>> moverPasses;
    // The switches of the path's voice locks (what a Glukkon's "Do it" sets)
    std::vector<s32> voice;
    const bool isAe = GetGameType() == GameType::eAe;
    in.mIsAe = isAe;
    in.mLiftsStay = !isAe;
    in.mMapLaps = !isAe;
    in.mSligsPullLevers = !isAe;
    in.mHopHighWallRay = !isAe;
    in.mZBodyScale = isAe ? 100 : 170;
    in.mStandRoom = isAe ? 45 : 60;
    in.mFallForgive = isAe ? 0 : 240;
    in.mCamW = isAe ? 375 : 1024;
    in.mCamH = isAe ? 260 : 480;

    for (const PathLine& line : path.GetCollisions())
    {
        NavLine l;
        l.mX1 = line.mRect.x;
        l.mY1 = line.mRect.y;
        l.mX2 = line.mRect.w;
        l.mY2 = line.mRect.h;
        l.mType = static_cast<s32>(line.mLineType);
        l.mNext = line.mNext;
        in.mLines.push_back(l);
    }

    const auto setDest = [&](NavFeature& f, EReliveLevelIds destLevel, s32 destPath, s32 destCamera)
    {
        f.mDestCamera = destCamera;
        if (static_cast<s32>(destLevel) != level || destPath != pathId)
        {
            f.mDestLevel = static_cast<s32>(destLevel);
            f.mDestPath = destPath;
        }
    };

    for (auto& cam : path.GetCameras())
    {
        if (!cam)
        {
            continue;
        }
        const s32 camera = std::atoi(cam->mName.c_str());
        u32 idx = 0;
        for (auto& upTlv : cam->mTlvs.mTlvs)
        {
            const relive::Path_TLV& tlv = *upTlv;
            const u32 id = static_cast<u32>(camera) * 1000 + idx++;
            // (the switches something of the path sets: what a lift mover's switch can be)
            switch (tlv.mTlvType)
            {
                case ReliveTypes::eLever:
                    setters.insert(static_cast<const relive::Path_Lever&>(tlv).mSwitchId);
                    break;
                case ReliveTypes::ePullRingRope:
                    setters.insert(static_cast<const relive::Path_PullRingRope&>(tlv).mSwitchId);
                    break;
                case ReliveTypes::eInvisibleSwitch:
                    setters.insert(static_cast<const relive::Path_InvisibleSwitch&>(tlv).mSwitchId);
                    break;
                case ReliveTypes::eTimerTrigger:
                {
                    const auto& t = static_cast<const relive::Path_TimerTrigger&>(tlv);
                    setters.insert({t.mOutputSwitchId1, t.mOutputSwitchId2, t.mOutputSwitchId3, t.mOutputSwitchId4});
                    break;
                }
                default:
                    break;
            }
            switch (tlv.mTlvType)
            {
                case ReliveTypes::eHoist:
                {
                    const auto& t = static_cast<const relive::Path_Hoist&>(tlv);
                    NavFeature f = MakeFeature(FeatureKind::eHoist, tlv, camera, id);
                    f.mDir = DirOf(static_cast<s32>(t.mGrabDirection));
                    f.mHalf = t.mScale == relive::reliveScale::eHalf;
                    f.mAnyScale = !isAe;
                    f.mA = t.mHoistType == relive::Path_Hoist::Type::eOffScreen ? 1 : 0;
                    in.mFeatures.push_back(f);
                    break;
                }
                case ReliveTypes::eInvisibleSwitch:
                {
                    const auto& t = static_cast<const relive::Path_InvisibleSwitch&>(tlv);
                    NavFeature f = MakeFeature(FeatureKind::eSwitchZone, tlv, camera, id);
                    f.mSwitch = t.mSwitchId;
                    f.mA = t.mAction == relive::reliveSwitchOp::eSetTrue ? 0 : t.mAction == relive::reliveSwitchOp::eSetFalse ? 1 : 2;
                    f.mHalf = t.mScale == relive::Path_InvisibleSwitch::InvisibleSwitchScale::eHalf;
                    f.mAnyScale = t.mScale == relive::Path_InvisibleSwitch::InvisibleSwitchScale::eAny;
                    f.mB = t.mActivationDelay;
                    in.mFeatures.push_back(f);
                    break;
                }
                case ReliveTypes::eEdge:
                {
                    const auto& t = static_cast<const relive::Path_Edge&>(tlv);
                    NavFeature f = MakeFeature(FeatureKind::eEdge, tlv, camera, id);
                    f.mDir = DirOf(static_cast<s32>(t.mGrabDirection));
                    f.mHalf = t.mScale == relive::reliveScale::eHalf;
                    f.mAnyScale = !isAe;
                    f.mA = t.mCanGrab ? 1 : 0;
                    in.mFeatures.push_back(f);
                    break;
                }
                case ReliveTypes::eDoor:
                {
                    const auto& t = static_cast<const relive::Path_Door&>(tlv);
                    NavFeature f = MakeFeature(FeatureKind::eDoor, tlv, camera, id);
                    f.mHalf = t.mScale == relive::reliveScale::eHalf;
                    f.mA = t.mDoorId;
                    f.mB = t.mTargetDoorId;
                    f.mSwitch = t.mSwitchId;
                    f.mStartClosed = t.mStartState == relive::Path_Door::eClosed;
                    // (AO: a temple's trial and hub doors are gone through at either scale: the game takes the TLV's
                    // rectangle alone (Abe.cpp), and the Paramonian Temple's hub has full-scale doors over its floors of
                    // the background, where Abe is at half scale)
                    f.mAnyScale = !isAe && (t.mDoorType == relive::Path_Door::eTrialDoor || t.mDoorType == relive::Path_Door::eHubDoor);
                    // (AO's hub door the same: the final door of a temple, its hubs the torches of its doors)
                    if ((isAe && (t.mDoorType == relive::Path_Door::eTasksDoor || t.mDoorType == relive::Path_Door::eTasksDoorWithSecretMusic)) ||
                        (!isAe && t.mDoorType == relive::Path_Door::eHubDoor))
                    {
                        // Its switch is "all its hubs' switches are on" (the door sets its own switch then, but only
                        // while it is on the screen). One that starts shut opens with that; one that starts open
                        // shuts with it (Door.cpp: an open door shuts when its switch comes on). Bonewerkz' path 4:
                        // the door to boilers 3 and 4 is open until both their wheels are turned, and was taken
                        // for shut until then.
                        f.mSwitch = World::DoorSwitch(id);
                    }
                    setDest(f, t.mNextLevel, t.mNextPath, t.mNextCamera);
                    in.mFeatures.push_back(f);
                    break;
                }
                case ReliveTypes::eBirdPortal:
                {
                    const auto& t = static_cast<const relive::Path_BirdPortal&>(tlv);
                    if (t.mPortalType == relive::Path_BirdPortal::PortalType::eAbe)
                    {
                        NavFeature f = MakeFeature(FeatureKind::ePortal, tlv, camera, id);
                        f.mHalf = t.mScale == relive::reliveScale::eHalf;
                        f.mDir = t.mEnterSide == relive::Path_BirdPortal::PortalSide::eLeft ? 0 : 1;
                        f.mSwitch = t.mCreatePortalSwitchId;
                        f.mA = t.mDeletePortalSwitchId;
                        setDest(f, t.mExitLevel, t.mExitPath, t.mExitCamera);
                        in.mFeatures.push_back(f);
                    }
                    break;
                }
                case ReliveTypes::eBirdPortalExit:
                {
                    const auto& t = static_cast<const relive::Path_BirdPortalExit&>(tlv);
                    NavFeature f = MakeFeature(FeatureKind::ePortalExit, tlv, camera, id);
                    f.mHalf = t.mScale == relive::reliveScale::eHalf;
                    in.mFeatures.push_back(f);
                    break;
                }
                case ReliveTypes::eWellLocal:
                {
                    const auto& t = static_cast<const relive::Path_WellLocal&>(tlv);
                    NavFeature f = MakeFeature(FeatureKind::eWellLocal, tlv, camera, id);
                    f.mHalf = t.mScale == relive::reliveScale::eHalf;
                    f.mB = t.mOtherWellId;
                    // (switch 1 is always on: such a well only ever throws to its "on" place)
                    f.mC = t.mSwitchId == 1 ? t.mOnDestX : t.mOffDestX;
                    f.mD = t.mSwitchId == 1 ? t.mOnDestY : t.mOffDestY;
                    f.mOnC = t.mOnDestX;
                    f.mOnD = t.mOnDestY;
                    f.mSwitch = t.mSwitchId;
                    // (AO's: speeds, a hundred times over, and the exit's for one come into from an express well)
                    f.mThrowSpeed = !isAe;
                    f.mExitC = t.mExitX;
                    f.mExitD = t.mExitY;
                    in.mFeatures.push_back(f);
                    break;
                }
                case ReliveTypes::eGlukkonSwitch:
                    voice.push_back(static_cast<const relive::Path_GlukkonSwitch&>(tlv).mOkSwitchId);
                    break;
                case ReliveTypes::eTeleporter:
                {
                    const auto& t = static_cast<const relive::Path_Teleporter&>(tlv);
                    NavFeature f = MakeFeature(FeatureKind::eTeleporter, tlv, camera, id);
                    f.mHalf = t.mScale == relive::reliveScale::eHalf;
                    f.mA = t.mTeleporterId;
                    f.mB = t.mOtherTeleporterId;
                    f.mSwitch = t.mSwitchId;
                    f.mDestCamera = t.mDestCamera;
                    in.mFeatures.push_back(f);
                    break;
                }
                case ReliveTypes::eWellExpress:
                {
                    const auto& t = static_cast<const relive::Path_WellExpress&>(tlv);
                    NavFeature f = MakeFeature(FeatureKind::eWellExpress, tlv, camera, id);
                    f.mHalf = t.mScale == relive::reliveScale::eHalf;
                    f.mA = t.mOffOtherWellId;
                    f.mB = t.mOtherWellId;
                    f.mSwitch = t.mSwitchId;
                    // (shot out of it, he is thrown at its own exit point)
                    f.mC = t.mExitX;
                    f.mD = t.mExitY;
                    f.mThrowSpeed = !isAe;
                    setDest(f, t.mOffDestLevel, t.mOffDestPath, t.mOffDestCamera);
                    f.mOnA = t.mOnOtherWellId;
                    f.mOnDestCamera = t.mOnDestCamera;
                    if (static_cast<s32>(t.mOnDestLevel) != level || t.mOnDestPath != pathId)
                    {
                        f.mOnDestLevel = static_cast<s32>(t.mOnDestLevel);
                        f.mOnDestPath = t.mOnDestPath;
                    }
                    in.mFeatures.push_back(f);
                    break;
                }
                case ReliveTypes::eDeathDrop:
                    in.mFeatures.push_back(MakeFeature(FeatureKind::eDeathDrop, tlv, camera, id));
                    break;
                case ReliveTypes::eStartController:
                    if (!in.mIsAe)
                    {
                        in.mFeatures.push_back(MakeFeature(FeatureKind::eStartController, tlv, camera, id));
                    }
                    break;
                case ReliveTypes::eBat:
                    in.mFeatures.push_back(MakeFeature(FeatureKind::eBat, tlv, camera, id));
                    break;
                // (AO's Elum goes where these are: it is brought by the bell, and follows him from path to path)
                case ReliveTypes::eBellHammer:
                case ReliveTypes::eElum:
                case ReliveTypes::eElumStart:
                case ReliveTypes::eElumWall:
                case ReliveTypes::eElumPathTrans:
                    in.mRide = true;
                    break;
                case ReliveTypes::eSoftLanding:
                {
                    NavFeature f = MakeFeature(FeatureKind::eSoftLanding, tlv, camera, id);
                    f.mAnyScale = true;
                    in.mFeatures.push_back(f);
                    break;
                }
                case ReliveTypes::eMine:
                {
                    NavFeature f = MakeFeature(FeatureKind::eHazard, tlv, camera, id);
                    f.mHalf = static_cast<const relive::Path_Mine&>(tlv).mScale == relive::reliveScale::eHalf;
                    // (a rock gets rid of it)
                    f.mSwitch = World::HazardSwitch(id);
                    in.mFeatures.push_back(f);
                    break;
                }
                case ReliveTypes::eDrill:
                {
                    const auto& t = static_cast<const relive::Path_Drill&>(tlv);
                    NavFeature f = MakeFeature(FeatureKind::eSweep, tlv, camera, id);
                    f.mHalf = t.mScale == relive::reliveScale::eHalf;
                    // (one that is still until its switch is on: Domain::SligWay goes under it while it is off)
                    f.mSwitch = t.mDrillBehavior == relive::Path_Drill::DrillBehavior::eToggle && !t.mStartStateOn ? t.mSwitchId.Resolve() : 0;
                    in.mFeatures.push_back(f);
                    break;
                }
                case ReliveTypes::eMovingBomb:
                {
                    NavFeature f = MakeFeature(FeatureKind::eFlyingMine, tlv, camera, id);
                    f.mHalf = static_cast<const relive::Path_MovingBomb&>(tlv).mScale == relive::reliveScale::eHalf;
                    {
                        const s32 sw = static_cast<const relive::Path_MovingBomb&>(tlv).mStartMovingSwitchId;
                        f.mA = !isAe && sw > 1 && SwitchStates_Get(sw) == 0 ? sw : 0;
                        f.mB = static_cast<const relive::Path_MovingBomb&>(tlv).mStartSpeed;
                        f.mC = static_cast<const relive::Path_MovingBomb&>(tlv).mSpeed;
                    }
                    // (AO's that goes round its track from the start is a flying mine as AE's are, timed (BombCycle):
                    // Scrabania's path 3, "3 mines circling this screen with a gap just big enough for you and your Elum
                    // to slip into. Get the timing down then run across")
                    const auto& bombTlv = static_cast<const relive::Path_MovingBomb&>(tlv);
                    // (but one whose track goes on to another screen comes after him along it, as a flying mine does, once its
                    // switch sets it going: Scrabania's path 7, the one in the gap at 3594,1793 that the zone of 98 sets
                    // going up out of it and along the floor over him to the gap at 4474..4575)
                    if (!isAe && bombTlv.mStartSpeed == 0 && !SwitchStates_Get(bombTlv.mStartMovingSwitchId) && !TrackLeavesScreen(in, f))
                    {
                        // (AO's goes to and fro along the floor it is on, and goes off as he comes near: that floor is a
                        // hazard for as long as it is about. Only the ring's pulse, an explosion or the Shrykull get rid of
                        // it (MovingBomb::VTakeDamage). Scrabania's path 2, the one by the lever of 58: "head right and
                        // chant to eliminate the mine".)
                        // (it goes round the track lines by it: the floor under them, as high as he is tall, is where it
                        // gets him)
                        f.mKind = FeatureKind::eHazard;
                        f.mSwitch = World::HazardSwitch(id);
                        // (one that waits for its switch to set it going is only where it stands until then: the two
                        // of the bottom of Scrabania's path 2, which the sentry's lever of 41 sets going)
                        const auto& t = static_cast<const relive::Path_MovingBomb&>(tlv);
                        if (t.mStartSpeed == 0 && t.mStartMovingSwitchId > 1 && SwitchStates_Get(t.mStartMovingSwitchId) == 0)
                        {
                            stillBombs.push_back({static_cast<s32>(in.mFeatures.size()), t.mStartMovingSwitchId, f.mX1, f.mX2, f.mY1, f.mY2});
                            // (and its track for BombCycle, for when its switch sets it going: Zulag 3's Door #2, path 5,
                            // the mine of 604 that the lever of 329 sets going round the ledge of 565, where it was taken
                            // to be still)
                            NavFeature track = MakeFeature(FeatureKind::eFlyingMine, tlv, camera, id);
                            track.mHalf = f.mHalf;
                            track.mA = t.mStartMovingSwitchId;
                            track.mB = t.mStartSpeed;
                            track.mC = t.mSpeed;
                            aoTracks.push_back(track);
                        }
                        for (const NavLine& line : in.mLines)
                        {
                            if (line.mType == 8 && std::max(line.mX1, line.mX2) >= tlv.mTopLeftX - 40 && std::min(line.mX1, line.mX2) <= tlv.mBottomRightX + 40 &&
                                std::max(line.mY1, line.mY2) >= tlv.mTopLeftY - 40 && std::min(line.mY1, line.mY2) <= tlv.mBottomRightY + 40)
                            {
                                f.mX1 = std::min(f.mX1, std::min(line.mX1, line.mX2));
                                f.mX2 = std::max(f.mX2, std::max(line.mX1, line.mX2));
                                f.mY1 = std::min(f.mY1, std::min(line.mY1, line.mY2));
                                f.mY2 = std::max(f.mY2, std::max(line.mY1, line.mY2));
                            }
                        }
                        // (and a cell either way: its box meets his before its middle is over him)
                        f.mY2 += f.mHalf ? 30 : 60;
                        f.mX1 -= f.mHalf ? 13 : 25;
                        f.mX2 += f.mHalf ? 13 : 25;
                    }
                    // (AO: a flying mine has the switch the world gives once it has gone off, as a still one has: what a ridden
                    // way under its round waits for where the beast can't stop for it, NavGraph's ride layer. Scrabania's path 6,
                    // the one by the rock at 3474..3628,1715..1752.)
                    if (!isAe && f.mKind == FeatureKind::eFlyingMine)
                    {
                        f.mSwitch = World::HazardSwitch(id);
                    }
                    in.mFeatures.push_back(f);
                    // (a flying mine that waits for its switch is a hazard where it waits until then, as the ones above:
                    // Scrabania's path 7, the one of 52 in the gap at 5607,1740 that its lever sends off ("pull the lever.
                    // After the shockwaves subside you can get back on your Elum and continue"). Not one a zone of the way
                    // sets going: that is gone along with, BombCycle::Sleepers.)
                    if (f.mKind == FeatureKind::eFlyingMine && f.mA > 1)
                    {
                        NavFeature still = MakeFeature(FeatureKind::eHazard, tlv, camera, id);
                        still.mHalf = f.mHalf;
                        still.mSwitch = World::HazardSwitch(id);
                        still.mB = 1;
                        sleeperHazards.push_back({static_cast<s32>(in.mFeatures.size()), f.mA});
                        stillBombs.push_back({static_cast<s32>(in.mFeatures.size()), f.mA, still.mX1, still.mX2, still.mY1, still.mY2});
                        in.mFeatures.push_back(still);
                    }
                    break;
                }
                case ReliveTypes::eMovingBombStopper:
                {
                    // (mA, mB: the frames a mine waits there, at least and at most)
                    NavFeature f = MakeFeature(FeatureKind::eBombStopper, tlv, camera, id);
                    f.mA = static_cast<const relive::Path_MovingBombStopper&>(tlv).mMinStopTime;
                    f.mB = static_cast<const relive::Path_MovingBombStopper&>(tlv).mMaxStopTime;
                    in.mFeatures.push_back(f);
                    break;
                }
                case ReliveTypes::eFlyingSlig:
                {
                    NavFeature f = MakeFeature(FeatureKind::eDanger, tlv, camera, id);
                    f.mHalf = static_cast<const relive::Path_FlyingSlig&>(tlv).mScale == relive::reliveScale::eHalf;
                    f.mSwitch = World::HazardSwitch(id);
                    in.mFeatures.push_back(f);
                    break;
                }
                case ReliveTypes::eBrewMachine:
                    brews++;
                    break;
                case ReliveTypes::eUXB:
                {
                    NavFeature f = MakeFeature(FeatureKind::eHazard, tlv, camera, id);
                    f.mHalf = static_cast<const relive::Path_UXB&>(tlv).mScale == relive::reliveScale::eHalf;
                    // (a slap turns it off: then it is floor)
                    f.mSwitch = World::HazardSwitch(id);
                    in.mFeatures.push_back(f);
                    break;
                }
                case ReliveTypes::eFootSwitch:
                {
                    if (GetGameType() == GameType::eAe)
                    {
                        const auto& t = static_cast<const relive::Path_FootSwitch&>(tlv);
                        NavFeature f = MakeFeature(FeatureKind::ePlate, tlv, camera, id);
                        f.mHalf = t.mScale == relive::reliveScale::eHalf;
                        f.mSwitch = t.mSwitchId;
                        f.mA = OpOf(t.mAction);
                        in.mFeatures.push_back(f);
                    }
                    break;
                }
                case ReliveTypes::eSlamDoor:
                {
                    const auto& t = static_cast<const relive::Path_SlamDoor&>(tlv);
                    NavFeature f = MakeFeature(FeatureKind::eBarrier, tlv, camera, id);
                    f.mHalf = t.mScale == relive::reliveScale::eHalf;
                    f.mSwitch = t.mSwitchId;
                    f.mStartClosed = t.mStartClosed;
                    f.mSolid = true;
                    // (one that is gone for good once it has opened)
                    f.mA = t.mDelete ? 1 : 0;
                    in.mFeatures.push_back(f);
                    break;
                }
                case ReliveTypes::eElectricWall:
                {
                    const auto& t = static_cast<const relive::Path_ElectricWall&>(tlv);
                    NavFeature f = MakeFeature(FeatureKind::eBarrier, tlv, camera, id);
                    f.mHalf = t.mScale == relive::reliveScale::eHalf;
                    f.mSwitch = t.mSwitchId;
                    f.mStartClosed = t.mStartState == relive::Path_ElectricWall::eOn;
                    f.mBeam = true;
                    // (it is drawn up from where it is put, which can be under the floor it shuts: Feeco's path
                    // 3 has one at 2059 in the crawl gap of the floor at 2020)
                    f.mY1 -= 40;
                    in.mFeatures.push_back(f);
                    break;
                }
                case ReliveTypes::eInvisibleZone:
                {
                    NavFeature f = MakeFeature(FeatureKind::eInvisibleZone, tlv, camera, id);
                    f.mAnyScale = true;
                    in.mFeatures.push_back(f);
                    break;
                }
                case ReliveTypes::eZSligCover:
                {
                    // (AO's stops the shots of one in the background as AE's does: Bullet::InZBulletCover)
                    {
                        NavFeature f = MakeFeature(FeatureKind::eZCover, tlv, camera, id);
                        f.mAnyScale = true;
                        f.mCell = cam->mX + cam->mY * 256;
                        in.mFeatures.push_back(f);
                    }
                    break;
                }
                case ReliveTypes::eLiftPoint:
                {
                    if (static_cast<const relive::Path_LiftPoint&>(tlv).mIsStartPoint)
                    {
                        liftStarts.push_back({tlv.mTopLeftX, static_cast<const relive::Path_LiftPoint&>(tlv).mLiftPointId});
                    }
                    // (not one that only says where the lift starts: it is no floor, and the lift does not stop
                    // there again. The brewery's first hub: its lift starts at 820 between the floors at 980 and
                    // 420, and a ride "to 820" went past it for 2,000 frames.)
                    if (static_cast<const relive::Path_LiftPoint&>(tlv).mLiftPointStopType == relive::Path_LiftPoint::LiftPointStopType::eStartPointOnly)
                    {
                        startOnly.push_back({tlv.mTopLeftX, tlv.mTopLeftY, static_cast<const relive::Path_LiftPoint&>(tlv).mLiftPointId});
                        break;
                    }
                    NavFeature f = MakeFeature(FeatureKind::eLiftStop, tlv, camera, id);
                    f.mHalf = static_cast<const relive::Path_LiftPoint&>(tlv).mScale == relive::reliveScale::eHalf;
                    if (static_cast<const relive::Path_LiftPoint&>(tlv).mIgnoreLiftMover)
                    {
                        moverPasses.insert({tlv.mTopLeftX, tlv.mTopLeftY, static_cast<const relive::Path_LiftPoint&>(tlv).mLiftPointId});
                    }
                    // (where the lift is to start with)
                    f.mA = static_cast<const relive::Path_LiftPoint&>(tlv).mIsStartPoint ? 1 : 0;
                    f.mB = static_cast<const relive::Path_LiftPoint&>(tlv).mLiftPointId;
                    // (the end of the ride: he cannot take the lift on past it, though a lift mover can)
                    {
                        const auto type = static_cast<const relive::Path_LiftPoint&>(tlv).mLiftPointStopType;
                        f.mC = type == relive::Path_LiftPoint::LiftPointStopType::eTopFloor ? 1 : (type == relive::Path_LiftPoint::LiftPointStopType::eBottomFloor ? 2 : 0);
                    }
                    in.mFeatures.push_back(f);
                    break;
                }
                case ReliveTypes::eLiftMover:
                {
                    const auto& t = static_cast<const relive::Path_LiftMover&>(tlv);
                    movers.push_back({t.mLiftMoverSwitchId, t.mTargetLiftPointId, t.mMoveDirection == relive::Path_LiftMover::YDirection::eUp ? 1 : 0});
                    break;
                }
                case ReliveTypes::eMeatSaw:
                {
                    // (the one a switch brings down once; those that go by themselves are timed as a drill is, AO: a
                    // sweep down through its box, GoToTask's drill timing. The Rupture Farms return's path 18.)
                    const auto& t = static_cast<const relive::Path_MeatSaw&>(tlv);
                    if (!isAe && t.mType != relive::Path_MeatSaw::Type::eSwitchId)
                    {
                        NavFeature f = MakeFeature(FeatureKind::eSweep, tlv, camera, id);
                        f.mHalf = t.mScale == relive::reliveScale::eHalf;
                        // (the map has it at the bottom of its stroke: it is drawn that far up, MeatSaw's constructor)
                        f.mY1 = std::min<s32>(f.mY1, tlv.mTopLeftY - t.mYTravelDistance);
                        in.mFeatures.push_back(f);
                    }
                    if (t.mType == relive::Path_MeatSaw::Type::eSwitchId && t.mSwitchId > 1 && t.mStartState == relive::Path_MeatSaw::StartState::eOff)
                    {
                        NavFeature f = MakeFeature(FeatureKind::eSaw, tlv, camera, id);
                        f.mHalf = t.mScale == relive::reliveScale::eHalf;
                        f.mSwitch = t.mSwitchId;
                        in.mFeatures.push_back(f);
                    }
                    break;
                }
                case ReliveTypes::eTrapDoor:
                {
                    const auto& t = static_cast<const relive::Path_TrapDoor&>(tlv);
                    NavFeature f = MakeFeature(FeatureKind::eTrapDoor, tlv, camera, id);
                    f.mHalf = t.mScale == relive::reliveScale::eHalf;
                    f.mSwitch = t.mSwitchId;
                    f.mStartClosed = t.mStartState == relive::Path_TrapDoor::StartState::eClosed;
                    // (one that shuts by itself: the frames it stays open, and it puts its switch back)
                    // (AO's engine holds every one open 20 frames, whatever its TLV says: TrapDoor's constructor. The Rupture Farms'
                    // path 15, the trap door of ring #6000 read as open 1 frame, "shut again before he can be through it".)
                    f.mB = t.mSelfClosing ? GameView::TrapDoorOpenFrames(in.mIsAe, t.mStayOpenTime) : 0;
                    f.mCycles = cycling.count(t.mSwitchId) != 0;
                    in.mFeatures.push_back(f);
                    break;
                }
                case ReliveTypes::eLevelLoader:
                {
                    const auto& t = static_cast<const relive::Path_LevelLoader&>(tlv);
                    NavFeature f = MakeFeature(FeatureKind::eLevelLoader, tlv, camera, id);
                    f.mAnyScale = true;
                    f.mSwitch = t.mSwitchId;
                    setDest(f, t.mDestLevel, t.mDestPath, t.mDestCamera);
                    in.mFeatures.push_back(f);
                    break;
                }
                case ReliveTypes::ePathTransition:
                {
                    const auto& t = static_cast<const relive::Path_PathTransition&>(tlv);
                    NavFeature f = MakeFeature(FeatureKind::ePathExit, tlv, camera, id);
                    f.mAnyScale = true;
                    setDest(f, t.mNextLevel, t.mNextPath, t.mNextCamera);
                    in.mFeatures.push_back(f);
                    break;
                }
                case ReliveTypes::eKillUnsavedMuds:
                {
                    in.mKillUnsaved = static_cast<s32>(static_cast<const relive::Path_KillUnsavedMuds&>(tlv).mMudsToKillCount);
                    break;
                }
                default:
                    break;
            }
        }
    }
    // A teleporter whose switch is a voice lock's goes when a Glukkon answers that lock, with the Glukkon: no way of
    // Abe's (the Glukkon's own way has it from the world's things, Domain::GlukkonWayTo). FeeCo's Executive
    // Offices: by the teleporter at 1687,1500 the well beside the Security Fone was taken to be in reach, and he
    // set off back to it.
    in.mFeatures.erase(std::remove_if(in.mFeatures.begin(), in.mFeatures.end(), [&voice](const NavFeature& f)
                                      { return f.mKind == FeatureKind::eTeleporter && f.mSwitch > 1 && std::find(voice.begin(), voice.end(), f.mSwitch) != voice.end(); }),
                       in.mFeatures.end());
    // A lift mover sends its lift all the way up or down once its switch is on: that stop then has the lift
    // A moving bomb still till its switch is set, by a lever or the like, is a hazard only where it stands; one that his
    // walking into a place sets going (an invisible switch) is about its track as he gets there (Scrabania's path 2: the
    // one by the lever of 58, set going by the switch of 31 on its floor)
    for (const std::array<s32, 6>& bomb : stillBombs)
    {
        bool walkedOn = false;
        for (const NavFeature& z : in.mFeatures)
        {
            walkedOn = walkedOn || (z.mKind == FeatureKind::eSwitchZone && z.mSwitch == bomb[1]);
        }
        if (!walkedOn)
        {
            // (and a cell either way, as on its track: the two by the bottom lift, at 2330..2354, got him on the lift's
            // platform at 2363 as he took a run at the gap)
            NavFeature& f = in.mFeatures[bomb[0]];
            f.mX1 = bomb[2] - (f.mHalf ? 13 : 25);
            f.mX2 = bomb[3] + (f.mHalf ? 13 : 25);
            f.mY1 = bomb[4];
            f.mY2 = bomb[5] + (f.mHalf ? 30 : 60);
        }
    }
    in.mFeatures.insert(in.mFeatures.end(), aoTracks.begin(), aoTracks.end());
    // (one a zone sets going is gone along with instead: no hazard)
    for (const std::array<s32, 2>& sleeper : sleeperHazards)
    {
        for (const NavFeature& z : in.mFeatures)
        {
            if (z.mKind == FeatureKind::eSwitchZone && z.mSwitch == sleeper[1])
            {
                in.mFeatures[static_cast<std::size_t>(sleeper[0])].mSwitch = -1;
            }
        }
    }
    in.mFeatures.erase(std::remove_if(in.mFeatures.begin(), in.mFeatures.end(), [](const NavFeature& f)
                                      { return f.mKind == FeatureKind::eHazard && f.mSwitch == -1; }),
                       in.mFeatures.end());
    for (const std::array<s32, 3>& mover : movers)
    {
        // (AO: not one whose switch nothing of the path sets: it never moves the lift, which is where it is ridden to.
        // The Scrabanian Temple's door 8, the lift of 28 with movers of 27 down, a lever's, and 41 up, nothing's: its
        // top stop was taken to want 41, and with it the way back over the shaft. LiftMover.cpp takes the lift back
        // when its switch goes off.)
        if (!isAe && setters.count(mover[0]) == 0)
        {
            continue;
        }
        NavFeature* end = nullptr;
        // (and a stop of id 0 in the same shaft as one of its id: any lift's. The Scrabanian Temple's door 8, the lift of
        // 32 at 3526 whose top stop at 218 is of id 0, raised to it by the invisible switch of 31)
        s32 shaftX = -100000;
        for (const NavFeature& f : in.mFeatures)
        {
            shaftX = f.mKind == FeatureKind::eLiftStop && f.mB == mover[1] ? f.mX1 : shaftX;
        }
        for (NavFeature& f : in.mFeatures)
        {
            const bool its = f.mB == mover[1] || (!isAe && f.mB == 0 && std::abs(f.mX1 - shaftX) <= 4);
            if (f.mKind == FeatureKind::eLiftStop && its && (!end || (mover[2] ? f.mY1 < end->mY1 : f.mY1 > end->mY1)))
            {
                end = &f;
            }
        }
        // (one that moves the lift of a point it only starts at, between stops: to the next stop that way in its shaft.
        // Scrabania's path 2, the lift waiting at 916 that the lever of 58 brings up to 798, "pull the lever to raise the
        // next elevator")
        for (const std::array<s32, 3>& start : end ? std::vector<std::array<s32, 3>>{} : startOnly)
        {
            for (NavFeature& f : in.mFeatures)
            {
                if (start[2] == mover[1] && f.mKind == FeatureKind::eLiftStop && std::abs(f.mX1 - start[0]) <= 4 && (mover[2] ? f.mY1 < start[1] : f.mY1 > start[1]) &&
                    (!end || (mover[2] ? f.mY1 > end->mY1 : f.mY1 < end->mY1)))
                {
                    end = &f;
                }
            }
        }
        if (end)
        {
            end->mSwitch = mover[0];
            // (AE: the stop it really stops at, from where the lift starts: the first of its way a lift mover can stop at,
            // a middle one not set to be passed (LiftMover.cpp, LiftPoint::OnAFloorLiftMoverCanUse), for the runs that
            // save Mudokons (NavGraph::Build). FeeCo's path 4: the lever of 175 takes the lift of 176 from its top stop at
            // 680 down to 920, where the blind Mudokons #12000 and #12001 wait, not on to 1140.)
            const NavFeature* first = nullptr;
            for (const NavFeature& f : in.mFeatures)
            {
                first = isAe && f.mKind == FeatureKind::eLiftStop && f.mB == mover[1] && f.mA != 0 ? &f : first;
            }
            const NavFeature* stop = nullptr;
            for (std::size_t k = 0; first && k < in.mFeatures.size(); k++)
            {
                const NavFeature& f = in.mFeatures[k];
                const bool between = mover[2] ? (f.mY1 < first->mY1 && f.mY1 > end->mY1) : (f.mY1 > first->mY1 && f.mY1 < end->mY1);
                if (f.mKind == FeatureKind::eLiftStop && f.mB == mover[1] && f.mC == 0 && f.mA == 0 && between && std::abs(f.mX1 - first->mX1) <= 4 &&
                    moverPasses.count({f.mX1, f.mY1, f.mB}) == 0 && (!stop || std::abs(f.mY1 - first->mY1) < std::abs(stop->mY1 - first->mY1)))
                {
                    stop = &f;
                }
            }
            if (stop)
            {
                in.mMoverStops.push_back({static_cast<s32>(end - in.mFeatures.data()), static_cast<s32>(stop - in.mFeatures.data())});
            }
        }
    }
    // A lift none of whose points says it starts there is made at the first of them the game loads, which is the
    // one he comes to (Factory::LiftPointAE, "default to original"): unseen, it is taken to be at any of them.
    // (Zulag 7's lift at 800 from 200 down to 380, come to from above.)
    for (NavFeature& f : in.mFeatures)
    {
        if (f.mKind != FeatureKind::eLiftStop)
        {
            continue;
        }
        // (a start point in its shaft says where the lift is, whatever its id: Scrabania's path 2, the lift of the shaft at
        // 2351 starts at the point of 66 at 916, its stops at 798, 1279 and 1658 are of id 0)
        bool started = false;
        for (const std::pair<s32, s32>& start : liftStarts)
        {
            started = started || std::abs(start.first - f.mX1) < 5;
        }
        if (!started)
        {
            f.mA = 1;
        }
    }
    // A flying Slig's stretch is what its track goes along, down to the floor under it. Only where a Brew is to
    // be had is one something to get rid of first (a fart is flown at it): elsewhere it is got by as it is.
    // One per corridor: with several over the same stretch it is the one that flies highest (a Brew is one
    // fart), the others are got by.
    std::vector<NavFeature> kept;
    for (NavFeature& f : in.mFeatures)
    {
        if (f.mKind != FeatureKind::eDanger)
        {
            kept.push_back(f);
            continue;
        }
        s32 x1 = 0;
        s32 y1 = 0;
        s32 x2 = 0;
        s32 y2 = 0;
        if (brews == 0 || GetGameType() != GameType::eAe || !Domain::FlierTrack(in, (f.mX1 + f.mX2) / 2, (f.mY1 + f.mY2) / 2, x1, y1, x2, y2))
        {
            continue;
        }
        f.mX1 = x1 - 50;
        f.mX2 = x2 + 50;
        f.mY1 = y1 - 60;
        f.mY2 = y2 + 140;
        kept.push_back(f);
    }
    // (mA 1: the one to get rid of. The others' stretches are still not gone into where there is another way.)
    for (NavFeature& a : kept)
    {
        if (a.mKind != FeatureKind::eDanger)
        {
            continue;
        }
        a.mA = 1;
        for (const NavFeature& b : kept)
        {
            if (&a != &b && b.mKind == FeatureKind::eDanger && a.mHalf == b.mHalf && a.mX1 < b.mX2 && b.mX1 < a.mX2 && a.mY1 < b.mY2 && b.mY1 < a.mY2 && (a.mY1 > b.mY1 || (a.mY1 == b.mY1 && a.mId > b.mId)))
            {
                a.mA = 0;
            }
        }
    }
    // (the one to get rid of stands for the whole corridor: its stretch is all of theirs, so that what waits for
    // it is the way into the corridor and not a step in the middle of it, where he would stop)
    for (NavFeature& a : kept)
    {
        for (const NavFeature& b : kept)
        {
            if (a.mKind == FeatureKind::eDanger && a.mA == 1 && b.mKind == FeatureKind::eDanger && b.mA == 0 && a.mHalf == b.mHalf && a.mX1 < b.mX2 && b.mX1 < a.mX2 && a.mY1 < b.mY2 && b.mY1 < a.mY2)
            {
                a.mX1 = std::min(a.mX1, b.mX1);
                a.mX2 = std::max(a.mX2, b.mX2);
                a.mY1 = std::min(a.mY1, b.mY1);
                a.mY2 = std::max(a.mY2, b.mY2);
            }
        }
    }
    in.mFeatures = std::move(kept);
    in.mBrew = brews > 0 && GetGameType() == GameType::eAe;
    return in;
}

NavInput GameView::BuildNavInput(BaseMap& map, bool saves)
{
    BinaryPath* pPath = map.GetPathResourceBlockPtr(static_cast<u32>(map.mCurrentPath));
    if (!pPath)
    {
        return {};
    }
    NavInput in = BuildNavInput(*pPath, static_cast<s32>(map.mCurrentLevel), map.mCurrentPath);
    // (with the things of the path as the map has them, apart from the world the bot keeps)
    World things;
    BuildEntities(*pPath, things);
    for (std::size_t i = 0; i < things.mEntities.size(); i++)
    {
        const relive::Path_TLV* pTlv = static_cast<const relive::Path_TLV*>(things.mTlvs[i]);
        things.mEntities[i].mGone = pTlv->mTlvFlags.Get(relive::eBit2_Destroyed) && !pTlv->mTlvFlags.Get(relive::eBit1_Created);
        things.mEntities[i].mGone = things.mEntities[i].mGone || (things.mEntities[i].mKind == EntityKind::eUxb && UxbOff(*pTlv));
    }
    MarkFlierTargets(in, things);
    MarkRingSligs(in, things);
    MarkGrenadeTargets(in, things);
    MarkZoneSlogs(in, things);
    MarkPlateWebs(in, things);
    MarkSleeperMines(in, things);
    MarkSlogMines(in, things);
    MarkAoTunnelSligs(in, things);
    MarkAoSligPairs(in, things);
    MarkAoKennels(in, things);
    MarkSentries(in, things);
    MarkDrilledSlogs(in, things);
    MarkLockers(in, things);
    MarkSpawnTraps(in, things);
    // (saving them only: with none to save, it shut the errand for the ring of the Rupture Farms return's path 18 (the way back in
    // from 4336 past the spawner of Slig#11007), and he left by that screen instead, the Slig let out behind him at 3737: 60 deaths
    // for none, ao_any_s1)
    if (saves)
    {
        MarkChaseSpawnEntries(in, things);
    }
    MarkSlogPens(&in, things, GetGameType() == GameType::eAe && map.mThrowable == PathThrowable::eBone);
    MarkParamiteCorners(&in, things);
    MarkBeeHoles(in, things, map.mCurrentLevel == EReliveLevelIds::eForestTemple && map.mCurrentPath == 2);
    MarkBallTriggers(in, things);
    if (saves && (map.mCurrentLevel == EReliveLevelIds::eFeeCoDepot || map.mCurrentLevel == EReliveLevelIds::eFeeCoDepot_Ender))
    {
        MarkFeecoDropSligs(in, things);
    }
    return in;
}

} // namespace BotAe
