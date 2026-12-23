#include <array>
#include "../GameView.hpp"
#include "../BombCycle.hpp"
#include "../TrapCycle.hpp"
#include "../../GameObjects/TrapDoor.hpp"
#include "../Domain.hpp"
#include "../NavGraph.hpp"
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

namespace Bot {

bool World::OrbOnScreen(const NavGraph& nav, s32 camera) const
{
    for (const Entity& e : mEntities)
    {
        if (e.mKind == EntityKind::eSecurityOrb && !e.mGone && nav.CameraOf(e.mX1, e.mY1) == camera)
        {
            return true;
        }
    }
    return false;
}

// The switches of trap doors that take turns for good: every one on it shuts itself, some start open and some shut
// (TrapCycle::Cycles). The Rupture Farms' path 20, switch 15 of the doors at 1353, 1453 and 1503 in the tunnel.
std::set<s32> CyclingTrapSwitches(BinaryPath& path)
{
    std::map<s32, std::pair<std::vector<bool>, std::vector<bool>>> doors;
    for (auto& cam : path.GetCameras())
    {
        if (!cam)
        {
            continue;
        }
        for (auto& upTlv : cam->mTlvs.mTlvs)
        {
            if (upTlv->mTlvType == ReliveTypes::eTrapDoor)
            {
                const auto& t = static_cast<const relive::Path_TrapDoor&>(*upTlv);
                auto& d = doors[t.mSwitchId];
                d.first.push_back(t.mStartState == relive::Path_TrapDoor::StartState::eOpen);
                d.second.push_back(t.mSelfClosing);
            }
        }
    }
    std::set<s32> out;
    for (const auto& d : doors)
    {
        if (d.first > 1 && TrapCycle::Cycles(d.second.first, d.second.second))
        {
            out.insert(d.first);
        }
    }
    return out;
}

// The switches a Glukkon's call for help sets go on through timers (TimerTrigger) to what they set: the spawners of
// those come at the call as well. FeeCo's Executive Offices: Aslik's help switch 18 goes to 27 and 28, the two
// spawners over the floor of the lever of 17, "Call "Help" to get a Slig, then put him next to the lever".
static void MarkGlukkonHelp(World& world)
{
    for (std::size_t done = 0; done < world.mGlukkonHelp.size(); done++)
    {
        const s32 help = world.mGlukkonHelp[done];
        for (const Entity& e : world.mEntities)
        {
            if (e.mKind == EntityKind::eSwitchLogic && e.mHoldOnly && e.mInputs[0] == help && e.mSwitch > 1)
            {
                Goap::AddOnce(world.mGlukkonHelp, e.mSwitch);
            }
        }
    }
}

// AO: what lets each rolling ball go (EntityKind::eRollingBall): a stopper in its way that lowers when its own switch is
// set (RollingBallStopper), and the plate or the invisible switch that sets that switch. The Paramonian Temple's path 2:
// the plate of 119 at 5474, the stopper's ball switch 120, the ball at 5677.
static void LinkRollingBalls(BinaryPath& path, World& world)
{
    for (Entity& ball : world.mEntities)
    {
        if (ball.mKind != EntityKind::eRollingBall)
        {
            continue;
        }
        ball.mInputs[1] = ball.mSwitch;
        for (s32 pass = 0; pass <= 1; pass++)
        {
            for (auto& cam : path.GetCameras())
            {
                if (!cam)
                {
                    continue;
                }
                for (auto& upTlv : cam->mTlvs.mTlvs)
                {
                    const relive::Path_TLV& tlv = *upTlv;
                    if (pass == 0 && tlv.mTlvType == ReliveTypes::eRollingBallStopper && ball.mSwitch > 1 &&
                        static_cast<const relive::Path_RollingBallStopper&>(tlv).mBallSwitchId == ball.mSwitch)
                    {
                        ball.mInputs[1] = static_cast<const relive::Path_RollingBallStopper&>(tlv).mStopperSwitchId;
                    }
                    const bool plate = tlv.mTlvType == ReliveTypes::eFootSwitch && static_cast<const relive::Path_FootSwitch&>(tlv).mSwitchId == ball.mInputs[1];
                    const bool zone = tlv.mTlvType == ReliveTypes::eInvisibleSwitch && static_cast<const relive::Path_InvisibleSwitch&>(tlv).mSwitchId == ball.mInputs[1];
                    if (pass == 1 && ball.mInputs[1] > 1 && (plate || zone))
                    {
                        ball.mInputs[2] = tlv.mTopLeftX;
                        ball.mInputs[3] = tlv.mBottomRightX;
                        ball.mInputs[4] = tlv.mBottomRightY;
                        ball.mInputs[6] = plate ? 1 : 2;
                    }
                }
            }
        }
    }
}

void BuildEntities(BinaryPath& path, World& world)
{
    const bool isAe = GetGameType() == GameType::eAe;
    const std::set<s32> cycling = CyclingTrapSwitches(path);
    world.mEntities.clear();
    world.mLockCodes.clear();
    world.mTlvs.clear();
    world.mPath = &path;
    world.mInvisEver = false;
    world.mFleechKilled.clear();
    world.mNoBomb.clear();
    world.mSlogsAsleepAt.clear();
    world.mSlogAsleepTlvs.clear();
    world.mAoSlogsAsleep.clear();
    world.mAoSlogAsleepTlvs.clear();
    world.mAoPlates.clear();
    world.mBatTracks.clear();
    world.mSlogsAsleepGone.clear();
    world.mFallersAt.clear();
    world.mNoFlier.clear();
    world.mGatesGone.clear();
    world.mScrabsKilled.clear();
    world.mLocksSlapped.clear();
    world.mSligsFled.clear();
    world.mSligsInTheWay.clear();
    world.mBeatWayAsked.clear();
    // (and where the lifts of the path before were last seen: one of them at the same x was taken for a lift of
    // this path, standing at a height it has no stop at, and there was no stepping onto this one. FeeCo's path 3
    // in the run from the Mines: no way from its door, by the lift at 2012.)
    world.mLiftsSeen.clear();
    world.mLiftTlvs.clear();
    world.mNoGrenadeFor.clear();
    world.mBoomReached = false;
    world.mScrabParked.clear();
    world.mScrabBoundsLeft.clear();
    world.mEnemyStoppers.clear();
    world.mScrabBoundsRight.clear();
    world.mSlogSpawners.clear();
    world.mSlogSpawnerTlvs.clear();
    world.mSlogSpawnersSpent.clear();
    world.mWingLockers.clear();
    world.mGlukkonHelp.clear();
    world.mGlukkonSpawn.clear();
    world.mBeamAreas.clear();
    world.mSligBounds.clear();
    for (auto& cam : path.GetCameras())
    {
        if (!cam)
        {
            continue;
        }
        for (auto& upTlv : cam->mTlvs.mTlvs)
        {
            if (upTlv->mTlvType == ReliveTypes::eSligBoundLeft || upTlv->mTlvType == ReliveTypes::eSligBoundRight)
            {
                world.mSligBounds.push_back({upTlv->mTopLeftX, upTlv->mTopLeftY, upTlv->mBottomRightX, upTlv->mBottomRightY});
            }
        }
    }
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
            if (tlv.mTlvType == ReliveTypes::eMotionDetector && static_cast<const relive::Path_MotionDetector&>(tlv).mSpeedx256 != 0)
            {
                const auto& detector = static_cast<const relive::Path_MotionDetector&>(tlv);
                BeamArea area;
                area.mX1 = tlv.mTopLeftX;
                area.mY1 = tlv.mTopLeftY;
                area.mX2 = tlv.mBottomRightX;
                area.mY2 = tlv.mBottomRightY;
                area.mDisable = detector.mDisableSwitchId;
                area.mAlarm = detector.mAlarmSwitchId;
                area.mHalf = detector.mScale == relive::reliveScale::eHalf;
                world.mBeamAreas.push_back(area);
            }
            if (tlv.mTlvType == ReliveTypes::eGlukkon && static_cast<const relive::Path_Glukkon&>(tlv).mHelpSwitchId > 1)
            {
                world.mGlukkonHelp.push_back(static_cast<const relive::Path_Glukkon&>(tlv).mHelpSwitchId);
            }
            if (tlv.mTlvType == ReliveTypes::eGlukkon && static_cast<const relive::Path_Glukkon&>(tlv).mSpawnSwitchId > 1)
            {
                GlukkonSpawn spawn;
                spawn.mSwitch = static_cast<const relive::Path_Glukkon&>(tlv).mSpawnSwitchId;
                spawn.mX = (tlv.mTopLeftX + tlv.mBottomRightX) / 2;
                spawn.mY = tlv.mBottomRightY;
                spawn.mHalf = static_cast<const relive::Path_Glukkon&>(tlv).mScale == relive::reliveScale::eHalf;
                world.mGlukkonSpawn.push_back(spawn);
            }
            if (tlv.mTlvType == ReliveTypes::eLiftPoint && GetGameType() == GameType::eAo)
            {
                world.mLiftTlvs.push_back(&tlv);
            }
            if (tlv.mTlvType == ReliveTypes::eSligGetWings)
            {
                RockAt locker;
                locker.mX = (tlv.mTopLeftX + tlv.mBottomRightX) / 2;
                locker.mY = tlv.mBottomRightY;
                world.mWingLockers.push_back(locker);
            }
            Entity e;
            e.mId = static_cast<u32>(camera) * 1000 + idx++;
            e.mCamera = camera;
            e.mX1 = tlv.mTopLeftX;
            e.mY1 = tlv.mTopLeftY;
            e.mX2 = tlv.mBottomRightX;
            e.mY2 = tlv.mBottomRightY;
            bool keep = true;
            switch (tlv.mTlvType)
            {
                case ReliveTypes::eLever:
                {
                    const auto& t = static_cast<const relive::Path_Lever&>(tlv);
                    e.mKind = EntityKind::eLever;
                    e.mHalf = t.mScale == relive::reliveScale::eHalf;
                    e.mSwitch = t.mSwitchId;
                    e.mOp = OpOf(t.mAction);
                    break;
                }
                case ReliveTypes::eMovingBomb:
                    e.mKind = EntityKind::eMovingBomb;
                    e.mHalf = static_cast<const relive::Path_MovingBomb&>(tlv).mScale == relive::reliveScale::eHalf;
                    // (the switch that sets one going that waits for it)
                    // (and a flying one that waits for it too, as it has a hazard of its own then)
                    {
                        const auto& bombTlv = static_cast<const relive::Path_MovingBomb&>(tlv);
                        const bool waits = bombTlv.mStartMovingSwitchId > 1 && SwitchStates_Get(bombTlv.mStartMovingSwitchId) == 0;
                        e.mInputs[0] = bombTlv.mStartSpeed == 0 || waits ? static_cast<s32>(bombTlv.mStartMovingSwitchId) : 0;
                    }
                    e.mSwitch = World::HazardSwitch(e.mId);
                    keep = GetGameType() == GameType::eAo;
                    break;
                case ReliveTypes::eHoney:
                    e.mKind = EntityKind::eHoney;
                    e.mSwitch = World::HazardSwitch(e.mId);
                    keep = GetGameType() == GameType::eAo;
                    break;
                case ReliveTypes::eHoneySack:
                    e.mKind = EntityKind::eHoneySack;
                    e.mHalf = static_cast<const relive::Path_HoneySack&>(tlv).mScale == relive::reliveScale::eHalf;
                    keep = GetGameType() == GameType::eAo;
                    break;
                case ReliveTypes::eRollingBall:
                {
                    const auto& t = static_cast<const relive::Path_RollingBall&>(tlv);
                    e.mKind = EntityKind::eRollingBall;
                    e.mHalf = t.mScale == relive::reliveScale::eHalf;
                    e.mSwitch = t.mReleaseSwitchId;
                    e.mInputs[0] = t.mRollDirection == relive::reliveXDirection::eLeft ? -1 : 1;
                    keep = GetGameType() == GameType::eAo;
                    break;
                }
                case ReliveTypes::eBeeSwarmHole:
                    e.mKind = EntityKind::eBeeHole;
                    e.mInputs[0] = static_cast<s32>(static_cast<const relive::Path_BeeSwarmHole&>(tlv).mMovementType);
                    keep = GetGameType() == GameType::eAo;
                    break;
                case ReliveTypes::eBeeNest:
                    e.mKind = EntityKind::eBeeNest;
                    e.mSwitch = static_cast<const relive::Path_BeeNest&>(tlv).mSwitchId;
                    keep = GetGameType() == GameType::eAo;
                    break;
                case ReliveTypes::eRingMudokon:
                {
                    const auto& t = static_cast<const relive::Path_RingMudokon&>(tlv);
                    e.mKind = EntityKind::eRingMud;
                    e.mHalf = t.mScale == relive::reliveScale::eHalf;
                    e.mOp = t.mFacing == relive::reliveXDirection::eLeft ? 1 : 0;
                    e.mInputs[0] = t.mAction == relive::reliveSwitchOp::eSetTrue ? 0 : 1;
                    break;
                }
                case ReliveTypes::eLiftMudokon:
                {
                    // (AO's Mudokon by a lift: given its code back, it brings the lift down, Mudokon::Brain_5. Paramonia's
                    // path 2: "listen and repeat his whistles to get him to lower the elevator")
                    const auto& t = static_cast<const relive::Path_LiftMudokon&>(tlv);
                    e.mKind = EntityKind::eRingMud;
                    keep = GetGameType() == GameType::eAo;
                    e.mHalf = t.mScale == relive::reliveScale::eHalf;
                    e.mOp = t.mFacing == relive::Path_LiftMudokon::Direction::eLeft ? 1 : 0;
                    e.mInputs[0] = 2;
                    e.mInputs[1] = t.mLiftSwitchId;
                    break;
                }
                case ReliveTypes::eUXB:
                {
                    const auto& t = static_cast<const relive::Path_UXB&>(tlv);
                    e.mKind = EntityKind::eUxb;
                    e.mHalf = t.mScale == relive::reliveScale::eHalf;
                    e.mSwitch = World::HazardSwitch(e.mId);
                    break;
                }
                case ReliveTypes::eTimedMine:
                    e.mKind = EntityKind::eTimedMine;
                    keep = GetGameType() == GameType::eAo;
                    e.mHalf = static_cast<const relive::Path_TimedMine&>(tlv).mScale == relive::reliveScale::eHalf;
                    // (mInputs[0]: the frames it ticks for once slapped)
                    e.mInputs[0] = static_cast<const relive::Path_TimedMine&>(tlv).mTicksUntilExplosion;
                    break;
                case ReliveTypes::eMine:
                    e.mKind = EntityKind::eMine;
                    e.mHalf = static_cast<const relive::Path_Mine&>(tlv).mScale == relive::reliveScale::eHalf;
                    e.mSwitch = World::HazardSwitch(e.mId);
                    break;
                case ReliveTypes::eDrill:
                {
                    const auto& t = static_cast<const relive::Path_Drill&>(tlv);
                    e.mKind = EntityKind::eDrill;
                    e.mHalf = t.mScale == relive::reliveScale::eHalf;
                    e.mSwitch = t.mSwitchId;
                    e.mInputs[0] = t.mDrillBehavior == relive::Path_Drill::DrillBehavior::eToggle ? 1 : (t.mDrillBehavior == relive::Path_Drill::DrillBehavior::eUse ? 2 : 0);
                    e.mInputs[1] = t.mStartStateOn ? 1 : 0;
                    // (250 stands for a fifth of a pixel a frame, which the game takes as stopped)
                    e.mInputs[2] = t.mOffSpeed > 0 && t.mOffSpeed != 250 ? 1 : 0;
                    // (its speed on, in pixels a frame; 250 is a fifth of one, taken as 0)
                    e.mInputs[3] = t.mOnSpeed == 250 ? 0 : t.mOnSpeed;
                    break;
                }
                case ReliveTypes::eMeatSaw:
                {
                    // (AO, one that goes by itself: a drill that always runs, Drill's timing, its sweep down to the
                    // bottom of its stroke)
                    const auto& t = static_cast<const relive::Path_MeatSaw&>(tlv);
                    keep = GetGameType() != GameType::eAe && t.mType != relive::Path_MeatSaw::Type::eSwitchId;
                    e.mKind = EntityKind::eDrill;
                    e.mHalf = t.mScale == relive::reliveScale::eHalf;
                    e.mY1 = std::min<s32>(e.mY1, tlv.mTopLeftY - t.mYTravelDistance);
                    // (an automatic one with no speed one way of its switch stops that way: a drill its switch turns,
                    // mInputs[1] the value it stops at. MeatSaw's constructor: it runs at the switch's value as it is
                    // made if it starts on, at the other if not, the TLV's flag turning that round once the switch
                    // was changed while it was away. The Rupture Farms' path 18, saw 1001 of sw37 between Mudokon#1007
                    // and its portal: "flip the lever", Lever#1003.)
                    if (t.mType == relive::Path_MeatSaw::Type::eAutomatic && t.mSwitchId > 1 && t.mAutomaticSpeed == 0 && t.mSwitchSpeed > 0)
                    {
                        const bool now = SwitchStates_Get(t.mSwitchId) != 0;
                        const bool runsAt = (t.mStartState == relive::Path_MeatSaw::StartState::eOff ? !now : now) != (tlv.mTlvSpecificMeaning != 0);
                        e.mSwitch = t.mSwitchId;
                        e.mInputs[0] = 1;
                        e.mInputs[1] = runsAt ? 0 : 1;
                    }
                    break;
                }
                case ReliveTypes::eMineCar:
                    e.mKind = EntityKind::eMineCar;
                    keep = GetGameType() == GameType::eAe;
                    e.mHalf = static_cast<const relive::Path_MineCar&>(tlv).mScale == relive::reliveScale::eHalf;
                    break;
                case ReliveTypes::eFlyingSlig:
                    e.mKind = EntityKind::eFlier;
                    e.mSwitch = World::HazardSwitch(e.mId);
                    keep = GetGameType() == GameType::eAe;
                    e.mHalf = static_cast<const relive::Path_FlyingSlig&>(tlv).mScale == relive::reliveScale::eHalf;
                    break;
                case ReliveTypes::eFlyingSligSpawner:
                    e.mKind = EntityKind::eFlierSpawner;
                    e.mSwitch = static_cast<const relive::Path_FlyingSligSpawner&>(tlv).mSpawnerSwitchId;
                    keep = GetGameType() == GameType::eAe;
                    e.mHalf = static_cast<const relive::Path_FlyingSligSpawner&>(tlv).mScale == relive::reliveScale::eHalf;
                    break;
                case ReliveTypes::eBrewMachine:
                    e.mKind = EntityKind::eBrew;
                    keep = GetGameType() == GameType::eAe;
                    e.mInputs[0] = static_cast<const relive::Path_BrewMachine&>(tlv).mBrewCount;
                    // (what it has left: its count until it is seen, then what it says)
                    e.mState = e.mInputs[0];
                    break;
                case ReliveTypes::eMovieHandStone:
                    // (a stone that shows a film: looked into it sets its switch like the other kind)
                    e.mKind = EntityKind::eHandStone;
                    keep = GetGameType() == GameType::eAe && static_cast<const relive::Path_MovieStone&>(tlv).mTriggerSwitchId > 1;
                    e.mHalf = static_cast<const relive::Path_MovieStone&>(tlv).mScale == relive::reliveScale::eHalf;
                    e.mSwitch = static_cast<const relive::Path_MovieStone&>(tlv).mTriggerSwitchId;
                    break;
                case ReliveTypes::eBoomMachine:
                    // AO's gives grenades as a sack gives rocks: up at it, and what drops out of its pipe is
                    // picked up. To the bot a grenade is a rock that goes off: it sets off the mine it touches
                    // (Mine::VOnThrowableHit), which is all a rock is thrown for.
                    // AE's: what it gives is thrown at Sligs (Domain::GrenadeTargets), mInputs[1] 2.
                    e.mKind = EntityKind::eRockSack;
                    e.mHalf = static_cast<const relive::Path_BoomMachine&>(tlv).mScale == relive::reliveScale::eHalf;
                    e.mInputs[0] = static_cast<const relive::Path_BoomMachine&>(tlv).mGrenadeAmount;
                    e.mInputs[1] = GetGameType() == GameType::eAe ? 2 : 0;
                    break;
                case ReliveTypes::eRockSack:
                    // (AO's lets its rocks out at any touch of Abe, while no rock or grenade is about
                    // (RockSack.cpp): the jump up into it is one, and they are picked up as AE's are)
                    e.mKind = EntityKind::eRockSack;
                    e.mHalf = static_cast<const relive::Path_RockSack&>(tlv).mScale == relive::reliveScale::eHalf;
                    // How many rocks it gives
                    e.mInputs[0] = static_cast<const relive::Path_RockSack&>(tlv).mRockAmount;
                    break;
                case ReliveTypes::eFallingItem:
                    if (GetGameType() == GameType::eAe)
                    {
                        // (FallingItem.cpp: it starts at its TLV's left and top, and is made only while its
                        // screen is shown)
                        const relive::Path_FallingItem& item = static_cast<const relive::Path_FallingItem&>(tlv);
                        RockAt at;
                        at.mX = tlv.mTopLeftX;
                        at.mY = tlv.mTopLeftY;
                        at.mHalf = item.mScale == relive::reliveScale::eHalf;
                        at.mEvery = item.mFallInterval;
                        at.mFallIn = item.mSwitchId != 0 && SwitchStates_Get(item.mSwitchId) ? item.mFallInterval : -1;
                        at.mBoxX1 = at.mX - (at.mHalf ? 5 : 10);
                        at.mBoxX2 = at.mX + (at.mHalf ? 4 : 9);
                        world.mFallersAt.push_back(at);
                    }
                    {
                        // (and one its switch sets off: a lever drops it on what is under it)
                        const auto& t = static_cast<const relive::Path_FallingItem&>(tlv);
                        e.mKind = EntityKind::eDropper;
                        e.mHalf = t.mScale == relive::reliveScale::eHalf;
                        e.mSwitch = t.mSwitchId;
                        e.mInputs[0] = t.mFallInterval;
                        keep = keep && t.mSwitchId > 1;
                    }
                    break;
                case ReliveTypes::eBoneBag:
                    // (a sack like the other: what it gives is bones, which are thrown as rocks are, set off
                    // what a rock sets off, and are what a Slog goes for before it goes for him)
                    e.mKind = EntityKind::eRockSack;
                    keep = GetGameType() == GameType::eAe;
                    e.mHalf = static_cast<const relive::Path_BoneBag&>(tlv).mScale == relive::reliveScale::eHalf;
                    e.mInputs[0] = static_cast<const relive::Path_BoneBag&>(tlv).mBoneAmount;
                    e.mInputs[1] = 3;
                    break;
                case ReliveTypes::eBellSongStone:
                    // (AO's: read as a hand stone is, up in front of it, and it sets its switch as it is: the song
                    // the bells of a chime lock want learned)
                    e.mKind = EntityKind::eHandStone;
                    e.mHalf = static_cast<const relive::Path_BellsongStone&>(tlv).mScale == relive::reliveScale::eHalf;
                    e.mSwitch = static_cast<const relive::Path_BellsongStone&>(tlv).mSwitchId;
                    break;
                case ReliveTypes::eBellHammer:
                    // (AO's: rung by its switch, it brings Elum if there is none: World::MountAt)
                    e.mKind = EntityKind::eMountBell;
                    e.mSwitch = static_cast<const relive::Path_BellHammer&>(tlv).mSwitchId;
                    break;
                case ReliveTypes::eChimeLock:
                    e.mKind = EntityKind::eChimeLock;
                    e.mHalf = static_cast<const relive::Path_ChimeLock&>(tlv).mScale == relive::reliveScale::eHalf;
                    e.mSwitch = static_cast<const relive::Path_ChimeLock&>(tlv).mSolveSwitchId;
                    e.mInputs[0] = static_cast<const relive::Path_ChimeLock&>(tlv).mPasswordSwitchId;
                    break;
                case ReliveTypes::SlingMud:
                    e.mKind = EntityKind::eSentry;
                    e.mHalf = static_cast<const relive::Path_SlingMudokon&>(tlv).mScale == relive::reliveScale::eHalf;
                    e.mSwitch = World::HazardSwitch(e.mId);
                    break;
                case ReliveTypes::eSlog:
                    e.mKind = EntityKind::eSlog;
                    keep = !static_cast<const relive::Path_Slog&>(tlv).mAsleep;
                    if (GetGameType() == GameType::eAe && static_cast<const relive::Path_Slog&>(tlv).mAsleep)
                    {
                        RockAt at;
                        at.mX = (tlv.mTopLeftX + tlv.mBottomRightX) / 2;
                        at.mY = tlv.mBottomRightY;
                        at.mHalf = static_cast<const relive::Path_Slog&>(tlv).mScale == relive::reliveScale::eHalf;
                        // (how much noise it sleeps through: one a frame of it, Slog.cpp)
                        at.mMotion = static_cast<const relive::Path_Slog&>(tlv).mWakeUpAnger;
                        world.mSlogsAsleepAt.push_back(at);
                        world.mSlogAsleepTlvs.push_back(&tlv);
                        world.mSlogsAsleepGone.push_back(false);
                    }
                    e.mSwitch = World::HazardSwitch(e.mId);
                    // (a half-scale one is on the background and sees nothing of the foreground: Slog::FindBone
                    // wants the same scale)
                    e.mHalf = static_cast<const relive::Path_Slog&>(tlv).mScale == relive::reliveScale::eHalf;
                    e.mInputs[0] = static_cast<const relive::Path_Slog&>(tlv).mBoneEatingTime;
                    // (and the switch that sets it on him, SwitchZoneTask)
                    e.mInputs[5] = static_cast<const relive::Path_Slog&>(tlv).mAngerSwitchId;
                    break;
                case ReliveTypes::eMeatSack:
                    // (a sack like the other: what it gives is meat)
                    e.mKind = EntityKind::eRockSack;
                    e.mHalf = static_cast<const relive::Path_MeatSack&>(tlv).mScale == relive::reliveScale::eHalf;
                    e.mInputs[0] = static_cast<const relive::Path_MeatSack&>(tlv).mMeatAmount;
                    e.mInputs[1] = 1;
                    break;
                case ReliveTypes::ePullRingRope:
                {
                    const auto& t = static_cast<const relive::Path_PullRingRope&>(tlv);
                    e.mKind = EntityKind::ePullRing;
                    e.mHalf = t.mScale == relive::reliveScale::eHalf;
                    e.mSwitch = t.mSwitchId;
                    // (how far under its TLV's top the ring hangs: AE adds the rope's length)
                    e.mInputs[0] = 24 + t.mRopeLength;
                    e.mOp = OpOf(t.mAction);
                    break;
                }
                case ReliveTypes::eWorkWheel:
                {
                    const auto& t = static_cast<const relive::Path_WorkWheel&>(tlv);
                    e.mKind = EntityKind::eWorkWheel;
                    e.mHalf = t.mScale == relive::reliveScale::eHalf;
                    e.mSwitch = t.mSwitchId;
                    e.mHoldOnly = t.mTurnOffWhenStopped;
                    e.mInputs[0] = t.mActivationTime;
                    // (turned longer than this, it sets its switch off again: WorkWheel::VUpdate)
                    e.mInputs[1] = t.mTurnOffTime;
                    break;
                }
                case ReliveTypes::eMudokon:
                {
                    const auto& t = static_cast<const relive::Path_Mudokon&>(tlv);
                    e.mKind = EntityKind::eMudokon;
                    e.mHalf = t.mScale == relive::reliveScale::eHalf;
                    e.mSwitch = t.mRescueSwitchId;
                    e.mState = static_cast<s32>(t.mEmotion);
                    e.mBlind = t.mBlind;
                    e.mSick = t.mEmotion == relive::Path_Mudokon::Mud_TLV_Emotion::eSick;
                    e.mRingGiver = t.mJob == relive::Path_Mudokon::MudJobs::eHealthRingGiver;
                    e.mSad = t.mEmotion == relive::Path_Mudokon::Mud_TLV_Emotion::eSad;
                    // (one that pulls the lever by it over and over until told sorry: Mudokon.cpp, Brain_8_AngryWorker)
                    e.mInputs[3] = t.mJob == relive::Path_Mudokon::MudJobs::eAngryWorker ? 1 : 0;
                    // (the switch that makes it angry once it is on, 20 frames on, once only: Mudokon.cpp's angry timer. The
                    // Brewery's path 5: #1001 of switch 30, the well's lever #1008 that showers the five)
                    e.mInputs[5] = t.mAngrySwitchId;
                    break;
                }
                case ReliveTypes::eBirdPortal:
                {
                    const auto& t = static_cast<const relive::Path_BirdPortal&>(tlv);
                    e.mKind = EntityKind::eBirdPortal;
                    e.mHalf = t.mScale == relive::reliveScale::eHalf;
                    e.mRescuePortal = t.mPortalType == relive::Path_BirdPortal::PortalType::eWorker || t.mPortalType == relive::Path_BirdPortal::PortalType::eShrykull;
                    e.mShrykullCount = t.mPortalType == relive::Path_BirdPortal::PortalType::eShrykull ? t.mMudCountForShrykull : 0;
                    // It is only there once the first is on, and gone for good once the second is
                    e.mInputs[0] = t.mCreatePortalSwitchId;
                    e.mInputs[1] = t.mDeletePortalSwitchId;
                    // the side the Mudokons enter by: 1 right, 0 left (Domain::MinesOnPortalsWay)
                    e.mInputs[2] = t.mEnterSide == relive::Path_BirdPortal::PortalSide::eRight ? 1 : 0;
                    break;
                }
                case ReliveTypes::eDoor:
                {
                    // A tasks door: "all my hubs are on" as a switch of its own
                    const auto& t = static_cast<const relive::Path_Door&>(tlv);
                    // (AO's hub door too: the Scrabanian Temple's final door, its hubs the torches 201..208 of its doors)
                    keep = (GetGameType() == GameType::eAe && (t.mDoorType == relive::Path_Door::eTasksDoor || t.mDoorType == relive::Path_Door::eTasksDoorWithSecretMusic)) ||
                           (GetGameType() != GameType::eAe && t.mDoorType == relive::Path_Door::eHubDoor);
                    e.mKind = EntityKind::eSwitchLogic;
                    e.mSwitch = World::DoorSwitch(e.mId);
                    // (and with them all on it sets its own switch, Door.cpp: what a door of the hub wants of
                    // this block)
                    e.mState = t.mSwitchId;
                    const s16 hubs[8] = {static_cast<s16>(t.mHub1), static_cast<s16>(t.mHub2), static_cast<s16>(t.mHub3), static_cast<s16>(t.mHub4), static_cast<s16>(t.mHub5), static_cast<s16>(t.mHub6), static_cast<s16>(t.mHub7), static_cast<s16>(t.mHub8)};
                    s32 count = 0;
                    for (s32 i = 0; i < 8 && count < 8; i++)
                    {
                        if (hubs[i] > 1)
                        {
                            e.mInputs[count++] = hubs[i];
                        }
                    }
                    break;
                }
                case ReliveTypes::eMultiSwitchController:
                {
                    const auto& t = static_cast<const relive::Path_MultiSwitchController&>(tlv);
                    e.mKind = EntityKind::eSwitchLogic;
                    e.mSwitch = t.mOutputSwitchId;
                    e.mOp = OpOf(t.mAction);
                    // (the frames its inputs have to come on within: it sets them back when they have not,
                    // MultiSwitchController::WaitingForAllOn)
                    e.mState = t.mOnOffDelay;
                    const u16 inputs[6] = {t.mInputSwitchId1, t.mInputSwitchId2, t.mInputSwitchId3, t.mInputSwitchId4, t.mInputSwitchId5, t.mInputSwitchId6};
                    for (s32 i = 0; i < 6; i++)
                    {
                        e.mInputs[i] = inputs[i];
                    }
                    break;
                }
                case ReliveTypes::eWheelSyncer:
                {
                    const auto& t = static_cast<const relive::Path_WheelSyncer&>(tlv);
                    keep = t.mOutputRequirement == relive::Path_WheelSyncer::OutputRequirement::eAllOn;
                    e.mKind = EntityKind::eSwitchLogic;
                    e.mSwitch = t.mOutputSwitchId;
                    const s16 inputs[6] = {static_cast<s16>(t.mInputSwitchId1), static_cast<s16>(t.mInputSwitchId2), static_cast<s16>(t.mInputSwitchId3), static_cast<s16>(t.mInputSwitchId4), static_cast<s16>(t.mInputSwitchId5), static_cast<s16>(t.mInputSwitchId6)};
                    for (s32 i = 0; i < 6; i++)
                    {
                        e.mInputs[i] = inputs[i];
                    }
                    break;
                }
                case ReliveTypes::eTimerTrigger:
                {
                    // Its outputs are toggled when its input changes (after a delay) and back when it changes
                    // back: each is a switch that comes on with the input (the Mudanchee vault's path 4, where
                    // one lever opens two gates through it)
                    const auto& t = static_cast<const relive::Path_TimerTrigger&>(tlv);
                    e.mKind = EntityKind::eSwitchLogic;
                    e.mInputs[0] = t.mInputSwitchId;
                    const s16 outs[4] = {static_cast<s16>(t.mOutputSwitchId1), static_cast<s16>(t.mOutputSwitchId2), static_cast<s16>(t.mOutputSwitchId3), static_cast<s16>(t.mOutputSwitchId4)};
                    keep = false;
                    for (s32 i = 0; i < 4; i++)
                    {
                        if (outs[i] > 1 && t.mInputSwitchId > 1)
                        {
                            Entity out = e;
                            out.mId = e.mId ^ (static_cast<u32>(i) << 28);
                            out.mSwitch = outs[i];
                            // (it goes off again with its input: see Domain::Build)
                            out.mHoldOnly = true;
                            // (how long after its input it follows: it is waited for where it was set going,
                            // UseTask::ClockOwed)
                            out.mInputs[5] = t.mActivationDelay;
                            world.mEntities.push_back(out);
                            world.mTlvs.push_back(&tlv);
                        }
                    }
                    break;
                }
                case ReliveTypes::eLaughingGas:
                    e.mKind = EntityKind::eLaughingGas;
                    e.mSwitch = static_cast<const relive::Path_LaughingGas&>(tlv).mLaughingGasSwitchId;
                    break;
                case ReliveTypes::eFootSwitch:
                {
                    const auto& t = static_cast<const relive::Path_FootSwitch&>(tlv);
                    e.mKind = EntityKind::eFootSwitch;
                    keep = GetGameType() == GameType::eAe;
                    // (one that anything stepping on it sets, not Abe alone)
                    e.mInputs[0] = t.mTriggeredBy == relive::Path_FootSwitch::FootSwitchTriggerBy::eAnyone ? 1 : 0;
                    e.mHalf = t.mScale == relive::reliveScale::eHalf;
                    e.mSwitch = t.mSwitchId;
                    e.mOp = OpOf(t.mAction);
                    break;
                }
                case ReliveTypes::eSlogSpawner:
                    world.mSlogSpawners.push_back({(tlv.mTopLeftX + tlv.mBottomRightX) / 2, tlv.mBottomRightY, static_cast<const relive::Path_SlogSpawner&>(tlv).mSpawnerSwitchId, static_cast<const relive::Path_SlogSpawner&>(tlv).mMaxSlogs});
                    world.mSlogSpawnerTlvs.push_back(&tlv);
                    world.mSlogSpawnAt.push_back(GameView::KennelSpawn(static_cast<const relive::Path_SlogSpawner&>(tlv)));
                    world.mSlogSpawnersSpent.push_back(false);
                    break;
                case ReliveTypes::eScrabBoundLeft:
                    world.mScrabBoundsLeft.push_back({(tlv.mTopLeftX + tlv.mBottomRightX) / 2, tlv.mBottomRightY});
                    break;
                case ReliveTypes::eScrabBoundRight:
                    world.mScrabBoundsRight.push_back({(tlv.mTopLeftX + tlv.mBottomRightX) / 2, tlv.mBottomRightY});
                    break;
                case ReliveTypes::eEnemyStopper:
                {
                    const auto& t = static_cast<const relive::Path_EnemyStopper&>(tlv);
                    world.mEnemyStoppers.push_back({tlv.mTopLeftX, tlv.mBottomRightX, tlv.mBottomRightY, static_cast<s32>(t.mStopDirection), t.mSwitchId});
                    break;
                }
                case ReliveTypes::eScrab:
                    e.mKind = EntityKind::eScrab;
                    e.mHalf = static_cast<const relive::Path_Scrab&>(tlv).mScale == relive::reliveScale::eHalf;
                    // (how long it waits before it goes for what it has caught up with)
                    e.mInputs[0] = static_cast<const relive::Path_Scrab&>(tlv).mAttackDelay;
                    // (and how long at least it stands at an end of its beat, by the way it then faces: left, right)
                    e.mInputs[1] = static_cast<const relive::Path_Scrab&>(tlv).mPauseLeftMin;
                    e.mInputs[2] = static_cast<const relive::Path_Scrab&>(tlv).mPauseRightMin;
                    break;
                case ReliveTypes::eParamite:
                {
                    const auto& t = static_cast<const relive::Path_Paramite&>(tlv);
                    e.mKind = EntityKind::eParamite;
                    e.mHalf = t.mScale == relive::reliveScale::eHalf;
                    e.mInputs[0] = static_cast<s32>(t.mEntranceType);
                    e.mInputs[1] = t.mSurpriseWebSwitchId;
                    e.mInputs[2] = t.mHissBeforeAttack ? 1 : 0;
                    break;
                }
                case ReliveTypes::eFleech:
                {
                    const auto& t = static_cast<const relive::Path_Fleech&>(tlv);
                    e.mKind = EntityKind::eFleech;
                    e.mHalf = t.mScale == relive::reliveScale::eHalf;
                    e.mSwitch = t.mWakeUpSwitchId;
                    e.mInputs[0] = t.mAsleep ? 1 : 0;
                    e.mInputs[1] = t.mHanging ? 1 : 0;
                    break;
                }
                case ReliveTypes::eSlapLock:
                {
                    const auto& t = static_cast<const relive::Path_SlapLock&>(tlv);
                    e.mKind = EntityKind::eSlapLock;
                    e.mHalf = t.mScale == relive::reliveScale::eHalf;
                    e.mSwitch = t.mHasGhost ? t.mTargetTombSwitchId2.Resolve() : 0;
                    // (one whose ghost goes nowhere: the switch the slap sets is all it does. The Mudanchee
                    // trial's last, which turns off the electric walls.)
                    if (e.mSwitch <= 1 && t.mSlapOutputSwitchId > 1 && !t.mGiveInvisibilityPowerup)
                    {
                        e.mSwitch = t.mSlapOutputSwitchId;
                    }
                    e.mInputs[0] = t.mGiveInvisibilityPowerup ? t.mInvisibilityDuration : 0;
                    // (the switch the slap itself sets: a trap door under him, in the Mudanchee vault's path 5)
                    e.mInputs[1] = t.mSlapOutputSwitchId;
                    break;
                }
                case ReliveTypes::eHandStone:
                    e.mKind = EntityKind::eHandStone;
                    e.mHalf = static_cast<const relive::Path_HandStone&>(tlv).mScale == relive::reliveScale::eHalf;
                    e.mSwitch = static_cast<const relive::Path_HandStone&>(tlv).mTriggerSwitchId;
                    break;
                case ReliveTypes::eCrawlingSlig:
                {
                    const auto& t = static_cast<const relive::Path_CrawlingSlig&>(tlv);
                    e.mKind = EntityKind::eCrawler;
                    keep = GetGameType() == GameType::eAe;
                    e.mHalf = t.mScale == relive::reliveScale::eHalf;
                    e.mInputs[0] = t.mPanicSwitchId;
                    break;
                }
                case ReliveTypes::eGlukkonSwitch:
                {
                    const auto& t = static_cast<const relive::Path_GlukkonSwitch&>(tlv);
                    e.mKind = EntityKind::eVoiceLock;
                    keep = GetGameType() == GameType::eAe;
                    e.mHalf = t.mScale == relive::reliveScale::eHalf;
                    e.mSwitch = t.mOkSwitchId;
                    break;
                }
                case ReliveTypes::eCrawlingSligButton:
                {
                    const auto& t = static_cast<const relive::Path_CrawlingSligButton&>(tlv);
                    e.mKind = EntityKind::eSligButton;
                    keep = GetGameType() == GameType::eAe;
                    e.mHalf = t.mScale == relive::reliveScale::eHalf;
                    e.mSwitch = t.mSwitchId;
                    e.mOp = OpOf(t.mAction);
                    break;
                }
                case ReliveTypes::eSligGetPants:
                {
                    const auto& t = static_cast<const relive::Path_SligGetPants&>(tlv);
                    e.mKind = EntityKind::ePantsLocker;
                    keep = GetGameType() == GameType::eAe;
                    e.mHalf = t.mScale == relive::reliveScale::eHalf;
                    e.mSwitch = World::HazardSwitch(e.mId);
                    break;
                }
                case ReliveTypes::eSlig:
                {
                    const auto& t = static_cast<const relive::Path_Slig&>(tlv);
                    e.mKind = EntityKind::eSlig;
                    e.mHalf = t.mScale == relive::reliveScale::eHalf;
                    // mState 1: starts asleep. mOp 1: starts facing left.
                    e.mState = t.mStartState == relive::Path_Slig::StartState::Sleeping ? 1 : 0;
                    switch (t.mStartState)
                    {
                        case relive::Path_Slig::StartState::Patrol:
                            e.mSligStart = SligStart::ePatrol;
                            break;
                        case relive::Path_Slig::StartState::Sleeping:
                            e.mSligStart = SligStart::eSleeping;
                            break;
                        case relive::Path_Slig::StartState::Listening:
                            e.mSligStart = SligStart::eListening;
                            break;
                        case relive::Path_Slig::StartState::ChaseAndDisappear:
                            e.mSligStart = SligStart::eChaseAndDisappear;
                            break;
                        default:
                            e.mSligStart = SligStart::eOther;
                            break;
                    }
                    e.mOp = t.mFacing == relive::reliveXDirection::eLeft ? 1 : 0;
                    // (mInputs[2]: how many cells off a noise wakes it asleep, mInputs[3]: its wait to shoot at
                    // what it sees)
                    e.mInputs[2] = t.mNoiseWakeUpDistance;
                    e.mInputs[3] = t.mShootOnSightDelay;
                    // (mInputs[1]: AO, 1 for one that comes after him onto the next screen when he goes off its own once seen,
                    // Slig::Brain_SpottedEnemy's ToChase: Domain's lure from its own floor)
                    // (AE too, for a run that saves them: Domain's lure gates that on NavInput::mSaves)
                    e.mInputs[1] = t.mChaseAbeWhenSpotted ? 1 : 0;
                    // (mInputs[5]: one that shoots from the background and stands listening where it is, its wait to
                    // shoot, + 1: Domain::ZSights)
                    e.mInputs[5] = e.mHalf && t.mCanZShoot && t.mStartState == relive::Path_Slig::StartState::Listening ? t.mZShootDelay + 1 : 0;
                    // (mInputs[6]: 1 for one the map has stand and listen where it is, AO's Slig::Brain_Idle: it walks no beat, and
                    // turns only to a noise or a word)
                    e.mInputs[6] = t.mStartState == relive::Path_Slig::StartState::Listening ? 1 : 0;
                    // (mInputs[7]: 1 for one in the background that shoots into the foreground, whatever it starts as)
                    e.mInputs[7] = e.mHalf && t.mCanZShoot ? 1 : 0;
                    // (mInputs[4]: its wait to shoot into the foreground * 100 + how many shots in a burst, up to 99: ZCrossing's, for one not made yet)
                    e.mInputs[4] = t.mZShootDelay * 100 + std::min<s32>(99, t.mNumTimesToShoot);
                    // (mInputs[8]: its panic timeout, [9]: 1 when it shoots a Slig taken over: AO's, Domain::kSligPanicTimeout)
                    e.mInputs[8] = t.mPanicTimeout;
                    e.mInputs[9] = t.mShootPossessedSligs ? 1 : 0;
                    // ([10]: the frames it waits before it begins its beat, [11] and [12]: the least it stands at the left end and at the right: ZCrossing's, for one not made yet)
                    e.mInputs[10] = t.mPauseTime;
                    e.mInputs[11] = t.mPauseLeftMin;
                    e.mInputs[12] = t.mPauseRightMin;
                    SligBeat(path, t.mSligBoundId, (t.mTopLeftX + t.mBottomRightX) / 2, t.mBottomRightY, e.mBeatMin, e.mBeatMax, &e.mBeatTurnMax);
                    break;
                }
                case ReliveTypes::eTeleporter:
                {
                    const auto& t = static_cast<const relive::Path_Teleporter&>(tlv);
                    e.mKind = EntityKind::eTeleporter;
                    e.mHalf = t.mScale == relive::reliveScale::eHalf;
                    e.mSwitch = t.mSwitchId;
                    e.mInputs[0] = t.mDestCamera;
                    e.mInputs[1] = t.mTeleporterId;
                    e.mInputs[2] = t.mOtherTeleporterId;
                    break;
                }
                case ReliveTypes::eSligSpawner:
                {
                    // Makes its Slig when Abe comes to its screen with the switch on (or as it is set while he is
                    // there). AO never sets the switch back: a Slig of it that dies (health 0) is gone for good (its TLV
                    // destroyed, mGone), one deleted alive (off the screen, down a shaft) resets the TLV, and it is back
                    // on every load of its screen while the switch is on (SligSpawner.cpp, ~Slig)
                    const auto& t = static_cast<const relive::Path_Slig&>(tlv);
                    e.mKind = EntityKind::eSlig;
                    e.mHalf = t.mScale == relive::reliveScale::eHalf;
                    e.mState = t.mStartState == relive::Path_Slig::StartState::Sleeping ? 1 : 0;
                    e.mOp = t.mFacing == relive::reliveXDirection::eLeft ? 1 : 0;
                    e.mSwitch = t.mSligSpawnerSwitchId;
                    // (one that starts out after him shoots as it comes, whether it sees him or not:
                    // Slig::Brain_18_StartChasing)
                    e.mInputs[0] = t.mStartState == relive::Path_Slig::StartState::Chase ? 1 : 0;
                    // (AO: one that comes out to walk, not to chase, keeps between the bounds of its number on the floor it drops
                    // onto, under where it is made: its beat, as a Slig of the map has. The Rupture Farms return's path 15: the four
                    // of switch 60 made at 1056 over the floor of 1175, two between 5561 and 5610, two between 5660 and 5710.)
                    if (!isAe && e.mInputs[0] == 0)
                    {
                        SpawnerBeat(path, t.mSligBoundId, (t.mTopLeftX + t.mBottomRightX) / 2, t.mTopLeftY, e.mBeatMin, e.mBeatMax);
                    }
                    break;
                }
                case ReliveTypes::eSecurityDoor:
                {
                    const auto& t = static_cast<const relive::Path_SecurityDoor&>(tlv);
                    e.mKind = EntityKind::eSligLock;
                    keep = true;
                    e.mHalf = t.mScale == relive::reliveScale::eHalf;
                    e.mSwitch = t.mSwitchId;
                    // Its code, as the game reads it (GameSpeak.cpp), in the buttons a Slig says each part with
                    // (Slig::GetNextMotionIncGameSpeak)
                    const u32 code = static_cast<u32>(Code_Convert(static_cast<u16>(t.mCode1), static_cast<u16>(t.mCode2)));
                    const s16 length = Code_Length(code);
                    std::vector<s32> buttons;
                    // (AO: each digit is AO's own GameSpeakEvents (AliveLibAO/GameSpeak.hpp), which its SecurityDoor says
                    // only 5..8 of: 5 BS, 6 "look out", 7 BS2, 8 laugh; said with the buttons AE's Slig uses for them
                    // (AO's Slig::GetNextMotionIncGameSpeak). Zulag 2's voice print machine of 406..506, code 7557.)
                    for (s16 k = 0; !isAe && k < length; k++)
                    {
                        u32 digit = code;
                        for (s16 j = 0; j < length - 1 - k; j++)
                        {
                            digit /= 10;
                        }
                        switch (digit % 10)
                        {
                            case 5: buttons.push_back(6); break;
                            case 6: buttons.push_back(7); break;
                            case 7: buttons.push_back(5); break;
                            case 8: buttons.push_back(8); break;
                            default: keep = false; break;
                        }
                    }
                    for (s16 k = 0; isAe && keep && k < length; k++)
                    {
                        switch (Code_LookUp(code, static_cast<u16>(k), static_cast<u16>(length)))
                        {
                            case GameSpeakEvents::eSlig_Hi: buttons.push_back(1); break;
                            case GameSpeakEvents::eSlig_HereBoy: buttons.push_back(2); break;
                            case GameSpeakEvents::eSlig_Freeze: buttons.push_back(3); break;
                            case GameSpeakEvents::eSlig_GetEm: buttons.push_back(4); break;
                            case GameSpeakEvents::eSlig_BS2: buttons.push_back(5); break;
                            case GameSpeakEvents::eSlig_BS: buttons.push_back(6); break;
                            case GameSpeakEvents::eSlig_LookOut: buttons.push_back(7); break;
                            case GameSpeakEvents::eSlig_Laugh: buttons.push_back(8); break;
                            // (something a Slig can't say: not one to open)
                            default: keep = false; break;
                        }
                    }
                    if (keep)
                    {
                        world.mLockCodes[e.mId] = buttons;
                    }
                    break;
                }
                case ReliveTypes::eGreeter:
                    e.mKind = EntityKind::eGreeter;
                    e.mHalf = static_cast<const relive::Path_Greeter&>(tlv).mScale == relive::reliveScale::eHalf;
                    break;
                case ReliveTypes::eTrapDoor:
                {
                    // (one of trap doors that take turns for good: a drill that comes up through the floor, as it were, timed
                    // as one by GoToTask (TrapCycle, and the live doors in ReadLive). Its box is taller than wide, as one
                    // that comes down: only the cells on the door are in its reach.)
                    const auto& t = static_cast<const relive::Path_TrapDoor&>(tlv);
                    keep = cycling.count(t.mSwitchId) != 0;
                    e.mKind = EntityKind::eDrill;
                    e.mHalf = t.mScale == relive::reliveScale::eHalf;
                    e.mY1 = tlv.mTopLeftY - (e.mHalf ? 15 : 30);
                    e.mY2 = tlv.mTopLeftY + 5;
                    e.mSwitch = 0;
                    e.mInputs[1] = 1;
                    break;
                }
                case ReliveTypes::eSecurityOrb:
                // (AO's claw does what AE's orb does: whoever chants on its screen is zapped)
                case ReliveTypes::eSecurityClaw:
                    e.mKind = EntityKind::eSecurityOrb;
                    // (AO's claw: the switch its alarm sets, as a shot on its screen sets it off, and that it is known: mInputs[1])
                    if (tlv.mTlvType == ReliveTypes::eSecurityClaw)
                    {
                        e.mInputs[0] = static_cast<const relive::Path_SecurityClaw&>(tlv).mAlarmSwitchId;
                        e.mInputs[1] = 1;
                    }
                    break;
                default:
                    keep = false;
                    break;
            }
            if (keep)
            {
                world.mEntities.push_back(e);
                world.mTlvs.push_back(&tlv);
            }
            else if (e.mKind == EntityKind::eSlog && GetGameType() == GameType::eAo)
            {
                world.mAoSlogsAsleep.push_back(e);
                world.mAoSlogAsleepTlvs.push_back(&tlv);
            }
            else if (e.mKind == EntityKind::eFootSwitch && GetGameType() == GameType::eAo)
            {
                world.mAoPlates.push_back(e);
            }
        }
    }
    MarkGlukkonHelp(world);
    LinkRollingBalls(path, world);
}

// The floor by a locker for guns that naked Sligs crawl to: nothing is crossed onto it while one that is awake
// can get there, or an armed one is about by it (World::Switch of the locker's switch). Which locker each naked
// Slig goes to, and what is shut between them, is put on the Slig. (The Barracks' Slig bunks: the four he wakes
// on his way to the first wheel come back along the floor at 980 with guns, and what clears it is the Slig he
// calls for the first lock.)
// For each locker the gate nearest it on its floor to either side (mInputs 0 to 2 for the left one: where it is,
// its switch, whether it starts shut; 3 to 5 for the right one): see World::Switch, the Sligs that count for a
// locker
void MarkLockerGates(const NavInput& in, World& world)
{
    for (Entity& self : world.mEntities)
    {
        if (self.mKind != EntityKind::ePantsLocker)
        {
            continue;
        }
        for (const NavFeature& gate : in.mFeatures)
        {
            if (gate.mKind != FeatureKind::eBarrier || gate.mSwitch <= 1 || gate.mHalf != self.mHalf || gate.mY1 > self.mY2 + 4 || gate.mY2 < self.mY2 - 40)
            {
                continue;
            }
            const s32 gx = (gate.mX1 + gate.mX2) / 2;
            const s32 side = gx < self.CentreX() ? 0 : 3;
            if (self.mInputs[side] == 0 || std::abs(gx - self.CentreX()) < std::abs(self.mInputs[side] - self.CentreX()))
            {
                self.mInputs[side] = gx;
                self.mInputs[side + 1] = gate.mSwitch;
                self.mInputs[side + 2] = gate.mStartClosed ? 1 : 0;
            }
        }
    }
}

void MarkLockers(NavInput& in, World& world)
{
    MarkLockerGates(in, world);
    for (const Entity& locker : world.mEntities)
    {
        if (locker.mKind != EntityKind::ePantsLocker)
        {
            continue;
        }
        bool any = false;
        for (Entity& crawler : world.mEntities)
        {
            if (crawler.mKind != EntityKind::eCrawler || crawler.mHalf != locker.mHalf || std::abs(crawler.mY2 - locker.mY2) > 30)
            {
                continue;
            }
            any = true;
            crawler.mInputs[1] = static_cast<s32>(locker.mId);
            const s32 lo = std::min(crawler.CentreX(), locker.CentreX());
            const s32 hi = std::max(crawler.CentreX(), locker.CentreX());
            for (const NavFeature& f : in.mFeatures)
            {
                if (f.mKind == FeatureKind::eBarrier && f.mSwitch > 1 && f.mHalf == locker.mHalf && f.mX1 < hi && f.mX2 > lo && f.mY1 <= locker.mY2 + 4 && f.mY2 >= locker.mY2 - 40)
                {
                    crawler.mInputs[2] = f.mSwitch;
                    crawler.mInputs[3] = f.mStartClosed ? 1 : 0;
                    break;
                }
            }
        }
        if (!any)
        {
            continue;
        }
        NavFeature f;
        f.mKind = FeatureKind::eDanger;
        f.mX1 = locker.CentreX() - World::kLockerReach;
        f.mX2 = locker.CentreX() + World::kLockerReach;
        f.mY1 = locker.mY2 - 60;
        f.mY2 = locker.mY2 + 6;
        f.mHalf = locker.mHalf;
        f.mA = 1;
        f.mId = locker.mId;
        f.mSwitch = locker.mSwitch;
        in.mFeatures.push_back(f);
    }
}

// AO: the way the swarms of a bee hole go up along its track (BeeSwarmHole's follow_path kind: one every so often
// along the track lines from the hole, BeeSwarm setting upon whatever it passes): nothing above the hole's own floor
// by the track is gone into while it is open (FeatureKind::eDanger). A rolling ball stops one up for good: the engine
// puts the Paramonian Temple's path 2's in its hole once it has fallen (RollingBall.cpp), its switch then on. That path:
// the hole at 2511,1270 and the ledge of the bell stone at 2413..2513,1174 over it, stung to death six times over.
void MarkBeeHoles(NavInput& in, World& world, bool ballFillsHole)
{
    for (Entity& hole : world.mEntities)
    {
        if (hole.mKind != EntityKind::eBeeHole || hole.mInputs[0] != static_cast<s32>(relive::Path_BeeSwarmHole::MovementType::eFollowPath))
        {
            continue;
        }
        hole.mSwitch = 0;
        for (const Entity& ball : world.mEntities)
        {
            hole.mSwitch = ballFillsHole && ball.mKind == EntityKind::eRollingBall && ball.mSwitch > 1 ? ball.mSwitch : hole.mSwitch;
        }
        if (hole.mSwitch <= 1)
        {
            continue;
        }
        // (the track: from the line that starts in the hole, on by each one's next)
        s32 at = -1;
        for (std::size_t i = 0; i < in.mLines.size() && at < 0; i++)
        {
            const NavLine& l = in.mLines[i];
            if (l.mType == 8 && ((l.mX1 >= hole.mX1 - 10 && l.mX1 <= hole.mX2 + 10 && l.mY1 >= hole.mY1 - 10 && l.mY1 <= hole.mY2 + 40) ||
                                 (l.mX2 >= hole.mX1 - 10 && l.mX2 <= hole.mX2 + 10 && l.mY2 >= hole.mY1 - 10 && l.mY2 <= hole.mY2 + 40)))
            {
                at = static_cast<s32>(i);
            }
        }
        // (back to its first line: the one found may be any of those by the hole)
        for (s32 guard = 0; at >= 0 && guard < 100; guard++)
        {
            s32 before = -1;
            for (std::size_t i = 0; i < in.mLines.size(); i++)
            {
                before = in.mLines[i].mType == 8 && in.mLines[i].mNext == at ? static_cast<s32>(i) : before;
            }
            if (before < 0)
            {
                break;
            }
            at = before;
        }
        if (at < 0)
        {
            continue;
        }
        s32 x1 = 100000;
        s32 x2 = -100000;
        s32 y1 = 100000;
        for (s32 guard = 0; at >= 0 && at < static_cast<s32>(in.mLines.size()) && guard < 200; guard++)
        {
            const NavLine& l = in.mLines[at];
            x1 = std::min(x1, std::min(l.mX1, l.mX2));
            x2 = std::max(x2, std::max(l.mX1, l.mX2));
            y1 = std::min(y1, std::min(l.mY1, l.mY2));
            at = l.mNext;
        }
        NavFeature f;
        f.mKind = FeatureKind::eDanger;
        f.mX1 = x1 - 25;
        f.mX2 = x2 + 25;
        f.mY1 = y1;
        f.mY2 = hole.mY1 - 40;
        f.mHalf = false;
        f.mA = 1;
        f.mId = hole.mId;
        f.mSwitch = hole.mSwitch;
        in.mFeatures.push_back(f);
    }
}

// AO: the invisible switch that lets a rolling ball go (EntityKind::eRollingBall, mInputs[6] 2) is never stood in, and is
// hopped over (FeatureKind::eHazard, mB 3: NavGraph hops over it only from far enough off it). The Paramonian Temple's
// path 4, lever 43 at 405..479,717 with the switch of 163 at 455..479 under its right half and the ball at 284: "As you
// approach you will trip a plate which will cause a boulder to start chasing you". Measured: hopped over from 515 to
// 440, and back from 415 to 490, the ball stayed; from 490, in the air over 459, it was let go.
// (and its plate, mInputs[6] 1: not walked onto while the ball is there to be let go (FeatureKind::eDanger, the ball's
// switch): only the Domain's "Set off RollingBall" steps onto it, at a run to a hoist up out of its way after. The Paramonian
// Temple's path 2, the plate of 5474 on the way to the bird portal of 6685: walked over on the way to Secret A, crushed at 5446
// six times, then the way out of the path, which wants the ball let go, never had.)
void MarkBallTriggers(NavInput& in, const World& world)
{
    for (const Entity& ball : world.mEntities)
    {
        if (!in.mIsAe && ball.mKind == EntityKind::eRollingBall && ball.mInputs[6] == 1 && ball.mInputs[1] > 1 && ball.mInputs[3] > ball.mInputs[2])
        {
            NavFeature f;
            f.mKind = FeatureKind::eDanger;
            f.mX1 = ball.mInputs[2];
            f.mX2 = ball.mInputs[3];
            f.mY1 = ball.mInputs[4] - 60;
            f.mY2 = ball.mInputs[4] + 6;
            f.mHalf = ball.mHalf;
            f.mId = ball.mId;
            // (the ball's own switch, which stays on once it has gone: the plate's goes back off as he steps off it)
            f.mSwitch = ball.mSwitch;
            in.mFeatures.push_back(f);
            continue;
        }
        if (ball.mKind != EntityKind::eRollingBall || ball.mInputs[6] != 2 || ball.mInputs[3] <= ball.mInputs[2])
        {
            continue;
        }
        NavFeature f;
        f.mKind = FeatureKind::eHazard;
        f.mX1 = ball.mInputs[2];
        f.mX2 = ball.mInputs[3];
        f.mY1 = ball.mInputs[4] - 24;
        f.mY2 = ball.mInputs[4];
        f.mHalf = ball.mHalf;
        f.mB = 3;
        f.mId = ball.mId;
        in.mFeatures.push_back(f);
    }
}

// Where a sentry shoots him (Domain::kSentryReach of it on its floor): nothing is crossed into that until it is gone
void MarkSentries(NavInput& in, const World& world)
{
    for (const Entity& sentry : world.mEntities)
    {
        if (sentry.mKind != EntityKind::eSentry || sentry.mGone)
        {
            continue;
        }
        const s32 reach = Domain::kSentryReach / (sentry.mHalf ? 2 : 1);
        NavFeature f;
        f.mKind = FeatureKind::eDanger;
        f.mX1 = sentry.CentreX() - reach;
        f.mX2 = sentry.CentreX() + reach;
        f.mY1 = sentry.mY2 - Domain::kGrenadeFloorY;
        f.mY2 = sentry.mY2 + Domain::kGrenadeFloorY;
        f.mHalf = sentry.mHalf;
        f.mA = 1;
        f.mId = sentry.mId;
        f.mSwitch = sentry.mSwitch;
        in.mFeatures.push_back(f);
    }
}

// AO: the Paramites up webs over a floor that a foot switch's rocks can be dropped on (Domain's PlateAmbushes): that floor,
// and the ledges over it, aren't gone onto till they are dead (World::HazardSwitch of each). paramonia_temple path 5: run in
// past them and up to the lever of 153 at once, he pulled it with all three under him, and every way down was into them.
void MarkPlateWebs(NavInput& in, const World& world)
{
    for (const Entity& plate : in.mIsAe ? NoneOf<Entity>() : world.mAoPlates)
    {
        if (plate.mGone || plate.mInputs[0] != 1 || plate.mSwitch <= 1)
        {
            continue;
        }
        const s32 px = plate.CentreX();
        s32 dir = 0;
        s32 far = 0;
        for (const Entity& drop : world.mEntities)
        {
            if (drop.mKind != EntityKind::eDropper || drop.mGone || drop.mSwitch != plate.mSwitch || drop.mHalf != plate.mHalf || drop.mY2 >= plate.mY2)
            {
                continue;
            }
            const s32 off = drop.CentreX() - px;
            if (std::abs(off) < 50 || std::abs(off) > 220 || (dir != 0 && (off > 0 ? 1 : -1) != dir))
            {
                dir = 99;
                break;
            }
            dir = off > 0 ? 1 : -1;
            far = dir > 0 ? std::max(far, drop.CentreX()) : (far == 0 ? drop.CentreX() : std::min(far, drop.CentreX()));
        }
        if (dir != 1 && dir != -1)
        {
            continue;
        }
        for (const Entity& web : world.mEntities)
        {
            const s32 wx = web.CentreX();
            if (web.mKind != EntityKind::eParamite || web.mGone || web.mInputs[0] == 0 || web.mHalf != plate.mHalf || (wx - far) * dir <= 300 || (wx - far) * dir >= 1500)
            {
                continue;
            }
            // (from a little short of it on, the way from the switch, to well past it: the ledges over its floor, not the floor,
            // whose ways in carry the corners of the Paramite that patrols it (MarkParamiteCorners) and take one condition
            // each. The lever of 153 is on the ledge at 1177 over the floor of 1278, under webs at 1085: run in under them
            // and up there, he was got on the way down.)
            NavFeature f;
            f.mKind = FeatureKind::eDanger;
            f.mX1 = dir > 0 ? wx - 75 : wx - 400;
            f.mX2 = dir > 0 ? wx + 400 : wx + 75;
            f.mY1 = web.mY2 - 50;
            f.mY2 = web.mY2 + 140;
            f.mHalf = web.mHalf;
            f.mA = 1;
            f.mId = web.mId;
            f.mSwitch = World::HazardSwitch(web.mId);
            in.mFeatures.push_back(f);
        }
    }
}

bool GameView::AoSligTlvSpent(bool created, bool destroyed, bool objectAbout)
{
    return created && destroyed && !objectAbout;
}

s32 GameView::TrapDoorOpenFrames(bool isAe, s32 tlvStayOpen)
{
    return isAe ? std::max(1, tlvStayOpen) : 20;
}

} // namespace Bot
