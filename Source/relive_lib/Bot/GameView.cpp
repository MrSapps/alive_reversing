#include <array>
#include "GameView.hpp"
#include "BombCycle.hpp"
#include "TrapCycle.hpp"
#include "../GameObjects/TrapDoor.hpp"
#include "Domain.hpp"
#include "../GameObjects/IBirdPortal.hpp"
#include "../BaseMap.hpp"
#include "../BinaryPath.hpp"
#include "../Collisions.hpp"
#include "../data_conversion/relive_tlvs.hpp"
#include "../Engine.hpp"
#include "../GameType.hpp"
#include "../GameObjects/BaseAliveGameObject.hpp"
#include "../data_conversion/EnumSerialization.hpp"
#include "../../AliveLibAE/Abe.hpp"
#include "../../AliveLibAE/BrewMachine.hpp"
#include "../../AliveLibAE/Input.hpp"
#include "../../AliveLibAO/Abe.hpp"
#include "../../AliveLibAO/Bat.hpp"
#include "../../AliveLibAO/ZBall.hpp"
#include "../../AliveLibAO/FallingItem.hpp"
#include "../../AliveLibAO/MovingBomb.hpp"
#include "../../AliveLibAO/Rock.hpp"
#include "../../AliveLibAE/FallingItem.hpp"
#include "../../AliveLibAO/Slig.hpp"
#include "../../AliveLibAO/Slog.hpp"
#include "../../AliveLibAE/Mudokon.hpp"
#include "../../AliveLibAE/Greeter.hpp"
#include "../../AliveLibAE/UXB.hpp"
#include "../../AliveLibAO/UXB.hpp"
#include "../../AliveLibAE/Drill.hpp"
#include "../GameObjects/GasCountDown.hpp"
#include "../../AliveLibAE/MovingBomb.hpp"
#include "../../AliveLibAE/MotionDetector.hpp"
#include "../../AliveLibAE/Slig.hpp"
#include "../../AliveLibAE/Glukkon.hpp"
#include "../../AliveLibAE/EvilFart.hpp"
#include "../../AliveLibAE/FlyingSlig.hpp"
#include "../../AliveLibAE/Slog.hpp"
#include "../GameObjects/BaseThrowable.hpp"
#include "../GameObjects/ThrowableArray.hpp"
#include "../../AliveLibAE/Fleech.hpp"
#include "../../AliveLibAE/Paramite.hpp"
#include "../../AliveLibAE/SlapLock.hpp"
#include "../../AliveLibAE/SecurityDoor.hpp"
#include "../../AliveLibAE/GameSpeak.hpp"
#include "../../AliveLibAO/GameSpeak.hpp"
#include "../../AliveLibAE/DDCheat.hpp"
#include "../../AliveLibAO/Mudokon.hpp"
#include "../../AliveLibAO/DDCheat.hpp"
#include "../../AliveLibAO/MotionDetector.hpp"
#include "../../AliveLibAO/Scrab.hpp"
#include "../../AliveLibAO/Paramite.hpp"
#include "../../AliveLibAO/SlingMudokon.hpp"
#include "../../AliveLibAO/ChimeLock.hpp"
#include "../../AliveLibAO/Elum.hpp"
#include "../../AliveLibAO/BeeSwarm.hpp"
#include "../../AliveLibAO/MeatSaw.hpp"
#include "../../AliveLibAO/SecurityDoor.hpp"
#include "../../AliveLibAO/SecurityClaw.hpp"
#include "../SwitchStates.hpp"
#include "../GameObjects/PlatformBase.hpp"

extern s16 gNumCamSwappers; // Engine.cpp

namespace Bot {

static_assert(Btn::eUp == static_cast<u32>(InputCommands::eUp), "Btn must match InputCommands");
static_assert(Btn::eRun == static_cast<u32>(InputCommands::eRun), "Btn must match InputCommands");
static_assert(Btn::eAction == static_cast<u32>(InputCommands::eDoAction), "Btn must match InputCommands");
static_assert(Btn::eHop == static_cast<u32>(InputCommands::eHop), "Btn must match InputCommands");
static_assert(Btn::eFartOrRoll == static_cast<u32>(InputCommands::eFartOrRoll), "Btn must match InputCommands");
static_assert(Btn::eSpeak1 == static_cast<u32>(InputCommands::eGameSpeak1), "Btn must match InputCommands");
static_assert(Btn::eSpeak8 == static_cast<u32>(InputCommands::eGameSpeak8), "Btn must match InputCommands");
static_assert(Btn::eChant == static_cast<u32>(InputCommands::eChant), "Btn must match InputCommands");

const char* MoveName(Move move)
{
    switch (move)
    {
        case Move::eIdle: return "idle";
        case Move::eCrouch: return "crouch";
        case Move::eHang: return "hang";
        case Move::eLiftIdle: return "lift";
        case Move::eTurn: return "turn";
        case Move::eWalk: return "walk";
        case Move::eRun: return "run";
        case Move::eSneak: return "sneak";
        case Move::eRoll: return "roll";
        case Move::eAir: return "air";
        case Move::eDead: return "dead";
        case Move::eBusy: return "busy";
    }
    return "?";
}

static Move ClassifyAE(s16 motion)
{
    using M = ::eAbeMotions;
    switch (static_cast<M>(motion))
    {
        case M::Motion_0_Idle_44EEB0:
            return Move::eIdle;
        case M::Motion_2_StandingTurn_451830:
            return Move::eTurn;
        case M::Motion_1_WalkLoop_44FBA0:
        case M::Motion_4_WalkToIdle_44FFC0:
        case M::Motion_5_MidWalkToIdle_450080:
        case M::Motion_6_WalkBegin_44FEE0:
            return Move::eWalk;
        case M::Motion_40_SneakLoop_450550:
        case M::Motion_41_WalkToSneak_450250:
        case M::Motion_42_SneakToWalk_4503D0:
        case M::Motion_43_MidWalkToSneak_450380:
        case M::Motion_44_MidSneakToWalk_450500:
        case M::Motion_45_SneakBegin_4507A0:
        case M::Motion_46_SneakToIdle_450870:
        case M::jMotion_47_MidSneakToIdle_4508C0:
            return Move::eSneak;
        case M::Motion_33_RunLoop_4508E0:
        case M::Motion_39_StandingToRun_450D40:
        case M::Motion_48_WalkToRun_4500A0:
        case M::Motion_49_MidWalkToRun_450200:
        case M::Motion_50_RunToWalk_450E20:
        case M::Motion_51_MidRunToWalk_450F50:
        case M::Motion_25_RunSlideStop_451330:
        case M::Motion_26_RunTurn_451500:
        case M::Motion_52_RunTurnToRun_451710:
        case M::Motion_53_RunTurnToWalk_451800:
        case M::Motion_54_RunJumpLandRun_4538F0:
        case M::Motion_55_RunJumpLandWalk_453970:
        case M::Motion_61_TurnToRun_456530:
            return Move::eRun;
        case M::Motion_3_Fall_459B60:
        case M::Motion_27_HopBegin_4521C0:
        case M::Motion_28_HopMid_451C50:
        case M::Motion_30_RunJumpBegin_4532E0:
        case M::Motion_31_RunJumpMid_452C10:
        case M::jMotion_85_Fall_455070:
        case M::Motion_91_FallingFromGrab:
        case M::Motion_93_WalkOffEdge:
        case M::Motion_94_RunOffEdge:
        case M::Motion_95_SneakOffEdge:
        case M::Motion_96_HopToFall:
        case M::Motion_97_RunJumpToFall:
        case M::Motion_98_RollOffEdge:
            return Move::eAir;
        case M::Motion_17_CrouchIdle_456BC0:
            return Move::eCrouch;
        case M::Motion_22_RollBegin_4539A0:
        case M::Motion_23_RollLoop_453A90:
        case M::Motion_24_453D00:
        case M::jMotion_38_RunToRoll_453A70:
            return Move::eRoll;
        case M::Motion_67_LedgeHang_454E20:
        case M::Motion_69_LedgeHangWobble_454EF0:
            return Move::eHang;
        case M::Motion_123_LiftGrabIdle:
            return Move::eLiftIdle;
        case M::Motion_56_DeathDropFall_4591F0:
        case M::Motion_57_Dead_4589A0:
        case M::Motion_58_DeadPre_4593E0:
        case M::Motion_84_FallLandDie_45A420:
        case M::Motion_109_ZShotRolling:
        case M::Motion_110_ZShot:
        case M::Motion_129_PoisonGasDeath:
            return Move::eDead;
        default:
            return Move::eBusy;
    }
}

static Move ClassifyAO(s16 motion)
{
    using M = AO::eAbeMotions;
    switch (static_cast<M>(motion))
    {
        case M::Motion_0_Idle:
        case M::Motion_159_Idle_RubEyes:
        case M::Motion_160_Idle_Stretch_Arms:
        case M::Motion_161_Idle_Yawn:
        // (stung by bees, flailing: it is the idle motion all the same, walked and run out of. Monsaic Lines' path 2:
        // taken for busy, nothing was pressed until he died.)
        case M::Motion_140_BeesStruggling:
        // (on Elum: his motions follow its own, Abe::SyncToElum)
        case M::Motion_103_ElumIdle:
            return Move::eIdle;
        case M::Motion_113_ElumTurn:
            return Move::eTurn;
        case M::Motion_102_ElumWalkLoop:
        case M::Motion_117_ElumWalkBegin:
        case M::Motion_124_ElumWalkEnd:
        case M::Motion_125_ElumMidWalkEnd:
        case M::Motion_120_ElumRunToWalk:
        case M::Motion_121_ElumMidRunToWalk:
        case M::Motion_123_ElumRunTurnToWalk:
            return Move::eWalk;
        case M::Motion_114_ElumRunLoop:
        case M::Motion_118_ElumRunBegin:
        case M::Motion_104_ElumRunSlideStop:
        case M::Motion_105_ElumRunTurn:
        case M::Motion_122_ElumRunTurnToRun:
        case M::Motion_112_ElumRunJumpLand:
            return Move::eRun;
        case M::Motion_107_ElumHopBegin:
        case M::Motion_108_ElumHopMid:
        case M::Motion_110_ElumRunJumpBegin:
        case M::Motion_111_ElumRunJumpMid:
        case M::Motion_152_ElumFallOffEdge:
        case M::Motion_153_ElumFall:
        case M::Motion_155_ElumJumpToFall:
            return Move::eAir;
        case M::Motion_2_StandingTurn:
            return Move::eTurn;
        case M::Motion_1_WalkLoop:
        case M::Motion_4_WalkToIdle:
        case M::Motion_5_MidWalkToIdle:
        case M::Motion_6_WalkBegin:
            return Move::eWalk;
        case M::Motion_42_SneakLoop:
        case M::Motion_43_WalkToSneak:
        case M::Motion_44_SneakToWalk:
        case M::Motion_45_MidWalkToSneak:
        case M::Motion_46_MidSneakToWalk:
        case M::Motion_47_SneakBegin:
        case M::Motion_48_SneakToIdle:
        case M::Motion_49_MidSneakToIdle:
            return Move::eSneak;
        case M::Motion_35_RunLoop:
        case M::Motion_41_StandingToRun:
        case M::Motion_50_WalkToRun:
        case M::Motion_51_MidWalkToRun:
        case M::Motion_52_RunToWalk:
        case M::Motion_53_MidRunToWalk:
        case M::Motion_27_RunSlideStop:
        case M::Motion_28_RunTurn:
        case M::Motion_54_RunTurnToRun:
        case M::Motion_55_RunTurnToWalk:
        case M::Motion_56_RunJumpLandRun:
        case M::Motion_57_RunJumpLand_Walk:
        case M::Motion_63_TurnToRun:
            return Move::eRun;
        case M::Motion_3_Fall:
        case M::Motion_29_HopBegin:
        case M::Motion_30_HopMid:
        case M::Motion_32_RunJumpBegin:
        case M::Motion_33_RunJumpMid:
        case M::Motion_87_ToFall:
        case M::Motion_91_FallingFromGrab:
        case M::Motion_93_WalkOffEdge:
        case M::Motion_94_RunOffEdge:
        case M::Motion_95_SneakOffEdge:
        case M::Motion_96_HopToFall:
        case M::Motion_97_RunJumpToFall:
        case M::Motion_100_RollOffLedge:
            return Move::eAir;
        case M::Motion_19_CrouchIdle:
            return Move::eCrouch;
        case M::Motion_24_RollBegin:
        case M::Motion_25_RollLoop:
        case M::Motion_26_RollEnd:
        case M::Motion_40_RunToRoll:
            return Move::eRoll;
        case M::Motion_66_LedgeHang:
        case M::Motion_68_LedgeHangWobble:
            return Move::eHang;
        case M::Motion_135_LiftGrabIdle:
            return Move::eLiftIdle;
        case M::Motion_59_DeathDropFall:
        case M::Motion_60_Dead:
        case M::Motion_86_FallLandDie:
        case M::Motion_147_ShotRolling:
        case M::Motion_148_Shot:
        case M::Motion_164_PoisonGasDeath:
            return Move::eDead;
        default:
            return Move::eBusy;
    }
}

Move GameView::ClassifyMotion(bool isAe, s16 motion)
{
    return isAe ? ClassifyAE(motion) : ClassifyAO(motion);
}

std::string GameView::LevelName(s32 level)
{
    return nlohmann::json(static_cast<EReliveLevelIds>(level)).get<std::string>();
}

bool GameView::ChantMotion(bool isAe, s16 motion)
{
    // (with the Shrykull's power the chant turns him into it: that is the chant's doing too)
    return isAe ? motion == static_cast<s16>(eAbeMotions::Motion_112_Chant) || motion == static_cast<s16>(eAbeMotions::Motion_113_ChantEnd) ||
                      motion == static_cast<s16>(eAbeMotions::Motion_119_ToShrykull) || motion == static_cast<s16>(eAbeMotions::Motion_120_EndShrykull) :
                  motion == static_cast<s16>(AO::eAbeMotions::Motion_150_Chant) || motion == static_cast<s16>(AO::eAbeMotions::Motion_151_ChantEnd) ||
                      motion == static_cast<s16>(AO::eAbeMotions::Motion_162_ToShrykull) || motion == static_cast<s16>(AO::eAbeMotions::Motion_163_ShrykullEnd);
}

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

Word GameView::WordOf(bool isAe, s32 event)
{
    if (event < 0)
    {
        return Word::eNone;
    }
    if (!isAe)
    {
        switch (static_cast<AO::GameSpeakEvents>(event))
        {
            case AO::GameSpeakEvents::eAbe_WhistleHigh: return Word::eWhistleHigh;
            case AO::GameSpeakEvents::eAbe_WhistleLow: return Word::eWhistleLow;
            case AO::GameSpeakEvents::eAbe_Fart: return Word::eFart;
            case AO::GameSpeakEvents::eAbe_Laugh: return Word::eLaugh;
            case AO::GameSpeakEvents::eSlig_BS: return Word::eSligBS;
            case AO::GameSpeakEvents::eSlig_LookOut: return Word::eSligLookOut;
            case AO::GameSpeakEvents::eSlig_BS2: return Word::eSligBS2;
            case AO::GameSpeakEvents::eSlig_Laugh: return Word::eSligLaugh;
            case AO::GameSpeakEvents::eAbe_Hello: return Word::eHello;
            case AO::GameSpeakEvents::eAbe_FollowMe: return Word::eFollowMe;
            case AO::GameSpeakEvents::eAbe_Anger: return Word::eAnger;
            case AO::GameSpeakEvents::eAbe_Wait: return Word::eWait;
            case AO::GameSpeakEvents::eSlig_Hi: return Word::eSligHi;
            case AO::GameSpeakEvents::eSlig_HereBoy: return Word::eSligHereBoy;
            case AO::GameSpeakEvents::eSlig_GetEm: return Word::eSligGetEm;
            case AO::GameSpeakEvents::eSlig_Freeze: return Word::eSligFreeze;
            default: return Word::eOther;
        }
    }
    switch (static_cast<GameSpeakEvents>(event))
    {
        case GameSpeakEvents::eAbe_Fart: return Word::eFart;
        case GameSpeakEvents::eSlig_BS: return Word::eSligBS;
        case GameSpeakEvents::eSlig_LookOut: return Word::eSligLookOut;
        case GameSpeakEvents::eSlig_BS2: return Word::eSligBS2;
        case GameSpeakEvents::eSlig_Laugh: return Word::eSligLaugh;
        case GameSpeakEvents::eAbe_Hello: return Word::eHello;
        case GameSpeakEvents::eAbe_FollowMe: return Word::eFollowMe;
        case GameSpeakEvents::eAbe_Anger: return Word::eAnger;
        case GameSpeakEvents::eAbe_Wait: return Word::eWait;
        case GameSpeakEvents::eAbe_Work: return Word::eWork;
        case GameSpeakEvents::eAbe_StopIt: return Word::eStopIt;
        case GameSpeakEvents::eAbe_AllYa: return Word::eAllYa;
        case GameSpeakEvents::eAbe_Sorry: return Word::eSorry;
        case GameSpeakEvents::eSlig_Hi: return Word::eSligHi;
        case GameSpeakEvents::eSlig_HereBoy: return Word::eSligHereBoy;
        case GameSpeakEvents::eSlig_GetEm: return Word::eSligGetEm;
        case GameSpeakEvents::eSlig_Freeze: return Word::eSligFreeze;
        case GameSpeakEvents::eGlukkon_Hey: return Word::eGlukkonHey;
        case GameSpeakEvents::eGlukkon_DoIt: return Word::eGlukkonDoIt;
        case GameSpeakEvents::eGlukkon_StayHere: return Word::eGlukkonStayHere;
        case GameSpeakEvents::eGlukkon_Commere: return Word::eGlukkonCommere;
        case GameSpeakEvents::eGlukkon_AllOYa: return Word::eGlukkonAllOYa;
        case GameSpeakEvents::eGlukkon_Heh: return Word::eGlukkonHeh;
        case GameSpeakEvents::eGlukkon_Help: return Word::eGlukkonHelp;
        case GameSpeakEvents::eGlukkon_Laugh: return Word::eGlukkonLaugh;
        case GameSpeakEvents::eGlukkon_KillEm: return Word::eGlukkonKillEm;
        case GameSpeakEvents::eGlukkon_What: return Word::eGlukkonWhat;
        case GameSpeakEvents::eParamite_Howdy:
        case GameSpeakEvents::eParamite_Stay:
        case GameSpeakEvents::eParamite_CMon_or_Attack:
        case GameSpeakEvents::eParamite_DoIt:
        case GameSpeakEvents::eParamite_AllYa:
            return Word::eParamite;
        case GameSpeakEvents::eScrab_Howl:
        case GameSpeakEvents::eScrab_Shriek:
            return Word::eScrab;
        default: return Word::eOther;
    }
}

MudDoing GameView::MudAct(bool isAe, s32 motion)
{
    if (isAe)
    {
        switch (static_cast<eMudMotions>(motion))
        {
            case eMudMotions::M_Speak_3_472FA0:
            case eMudMotions::M_Speak_4_472FA0:
            case eMudMotions::M_Speak_5_472FA0:
            case eMudMotions::M_Speak_6_472FA0:
                return MudDoing::eSpeaking;
            case eMudMotions::Motion_52_ToDuck:
            case eMudMotions::Motion_53_Duck:
            case eMudMotions::Motion_54_DuckToCrouch:
            case eMudMotions::Motion_55_DuckKnockback:
                return MudDoing::eDucking;
            case eMudMotions::Motion_14_CrouchScrub:
            case eMudMotions::Motion_15_CrouchIdle:
            case eMudMotions::Motion_16_CrouchTurn:
            case eMudMotions::Motion_17_StandToCrouch:
                return MudDoing::eCrouched;
            case eMudMotions::Motion_45_KnockForward:
            case eMudMotions::Motion_46_Knockback:
            case eMudMotions::Motion_47_KnockbackGetUp:
                return MudDoing::eBeaten;
            default:
                return MudDoing::eOther;
        }
    }
    switch (static_cast<AO::eMudMotions>(motion))
    {
        case AO::eMudMotions::Motion_3_Speak:
        case AO::eMudMotions::Motion_4_Speak:
        case AO::eMudMotions::Motion_5_Speak:
        case AO::eMudMotions::Motion_6_Speak:
            return MudDoing::eSpeaking;
        case AO::eMudMotions::Motion_54_ToDuck:
        case AO::eMudMotions::Motion_55_Duck:
        case AO::eMudMotions::Motion_56_DuckToCrouch:
        case AO::eMudMotions::Motion_61_DuckKnockback:
            return MudDoing::eDucking;
        case AO::eMudMotions::Motion_22_CrouchScrub:
        case AO::eMudMotions::Motion_23_CrouchIdle:
        case AO::eMudMotions::Motion_24_CrouchTurn:
        case AO::eMudMotions::Motion_25_StandToCrouch:
            return MudDoing::eCrouched;
        case AO::eMudMotions::Motion_47_Knockback:
        case AO::eMudMotions::Motion_48_KnockbackGetUp:
            return MudDoing::eBeaten;
        case AO::eMudMotions::Motion_46_FallLandDie:
        case AO::eMudMotions::Motion_62_PoisonGasDeath:
            return MudDoing::eDead;
        default:
            return MudDoing::eOther;
    }
}

AbeState GameView::ReadAbe(BaseMap& map)
{
    AbeState s;
    const bool isAe = GetGameType() == GameType::eAe;
    BaseAliveGameObject* pAbe = isAe ? static_cast<BaseAliveGameObject*>(gAbe) : static_cast<BaseAliveGameObject*>(AO::gAbe);
    s.mFrame = sGnFrame;
    s.mLevel = static_cast<s32>(map.mCurrentLevel);
    s.mPath = map.mCurrentPath;
    s.mCamera = map.mCurrentCamera;
    if (!pAbe)
    {
        return s;
    }

    s.mValid = true;
    s.mXFp = pAbe->mXPos.fpValue;
    s.mYFp = pAbe->mYPos.fpValue;
    s.mX = FP_GetExponent(pAbe->mXPos);
    s.mY = FP_GetExponent(pAbe->mYPos);
    s.mVelXFp = pAbe->mVelX.fpValue;
    s.mVelYFp = pAbe->mVelY.fpValue;
    s.mFacingLeft = pAbe->GetAnimation().GetFlipX();
    s.mHalfScale = pAbe->GetSpriteScale() != FP_FromInteger(1);
    s.mTop = pAbe->VGetBoundingRect().y;
    s.mBoxX1 = pAbe->VGetBoundingRect().x;
    s.mBoxX2 = pAbe->VGetBoundingRect().w;
    s.mBoxBottom = pAbe->VGetBoundingRect().h;
    s.mMotion = pAbe->VGetMotion(eMotionType::eCurrentMotion);
    s.mAnimFrame = static_cast<s16>(pAbe->GetAnimation().GetCurrentFrame());
    s.mMove = ClassifyMotion(isAe, s.mMotion);
    s.mChanting = ChantMotion(isAe, s.mMotion);
    s.mThrough = ThroughOf(isAe, s.mMotion);
    s.mHealthFp = pAbe->mHealth.fpValue;
    if (!(pAbe->mHealth > FP_FromInteger(0)))
    {
        s.mMove = Move::eDead;
    }
    s.mOnGround = pAbe->BaseAliveGameObjectCollisionLine != nullptr;
    // (on Elum, it is what moves: his place is put to its own as it goes, Elum::VUpdate)
    if (!isAe && AO::gElum && sControlledCharacter == AO::gElum)
    {
        s.mRiding = true;
        s.mVelXFp = AO::gElum->mVelX.fpValue;
        s.mVelYFp = AO::gElum->mVelY.fpValue;
        s.mOnGround = AO::gElum->BaseAliveGameObjectCollisionLine != nullptr;
        // (and what is in the way of things is the two of them: Elum's box with his)
        const PSX_RECT elum = AO::gElum->VGetBoundingRect();
        s.mTop = std::min<s32>(s.mTop, elum.y);
        s.mBoxX1 = std::min<s32>(s.mBoxX1, elum.x);
        s.mBoxX2 = std::max<s32>(s.mBoxX2, elum.w);
        s.mBoxBottom = std::max<s32>(s.mBoxBottom, elum.h);
    }
    s.mTransition = gNumCamSwappers != 0 || map.mCamState != BaseMap::CamChangeStates::eInactive_0 || map.GetActiveModal() != nullptr
                 || pAbe->mCurrentLevel != map.mCurrentLevel || pAbe->mCurrentPath != map.mCurrentPath;
    return s;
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

// Whether the track a flying mine is put on goes on to another screen than the one it starts on (BombCycle::Tracks)
static bool TrackLeavesScreen(const NavInput& in, const NavFeature& mine)
{
    NavInput one;
    one.mLines = in.mLines;
    one.mFeatures.push_back(mine);
    one.mFeatures.back().mKind = FeatureKind::eFlyingMine;
    const std::vector<BombCycle::Track> tracks = BombCycle::Tracks(one);
    if (tracks.empty() || in.mCamW <= 0 || in.mCamH <= 0)
    {
        return false;
    }
    const BombCycle::Track& track = tracks[0];
    for (std::size_t i = 1; i < track.mXs.size(); i++)
    {
        if (track.mXs[i] / in.mCamW != track.mXs[0] / in.mCamW || track.mYs[i] / in.mCamH != track.mYs[0] / in.mCamH)
        {
            return true;
        }
    }
    return false;
}

static s32 OpOf(relive::reliveSwitchOp op)
{
    switch (op)
    {
        case relive::reliveSwitchOp::eSetTrue: return 0;
        case relive::reliveSwitchOp::eSetFalse: return 1;
        default: return 2;
    }
}

static s32 DirOf(s32 grabDirection)
{
    // eFacingLeft, eFacingRight, eFacingAnyDirection in both Path_Hoist and Path_Edge
    return grabDirection;
}

// A UXB whose object is not about: off, by what its TLV keeps of it (UXB.cpp: its state is kept there as "not as it
// starts")
static bool UxbOff(const relive::Path_TLV& tlv)
{
    const auto& t = static_cast<const relive::Path_UXB&>(tlv);
    return (t.mStartState == relive::Path_UXB::StartState::eOn) == (tlv.mTlvSpecificMeaning != 0);
}

// The switches of trap doors that take turns for good: every one on it shuts itself, some start open and some shut
// (TrapCycle::Cycles). The Rupture Farms' path 20, switch 15 of the doors at 1353, 1453 and 1503 in the tunnel.
static std::set<s32> CyclingTrapSwitches(BinaryPath& path)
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


void SligBeat::Choose(const std::vector<Bound>& bounds, s32 boundId, s32 sligX, s32 sligY, bool nearest, s32& beatMin, s32& beatMax, s32* turnMax)
{
    const Bound* pLeft = nullptr;
    const Bound* pRight = nullptr;
    const auto onFloor = [sligY, nearest](const Bound& t)
    {
        return !nearest || std::abs(t.mY2 - sligY) <= 40;
    };
    for (const Bound& b : bounds)
    {
        if (b.mId != boundId || !onFloor(b))
        {
            continue;
        }
        if (!b.mRight && (!nearest || (b.mX1 <= sligX && (!pLeft || b.mX1 > pLeft->mX1))))
        {
            pLeft = &b;
        }
        if (b.mRight && (!nearest || (b.mX2 >= sligX && (!pRight || b.mX2 < pRight->mX2))))
        {
            pRight = &b;
        }
    }
    if (pLeft && pRight && pLeft->mX1 < pRight->mX2)
    {
        beatMin = pLeft->mX1;
        beatMax = pRight->mX2;
        if (turnMax)
        {
            *turnMax = pRight->mX1;
        }
    }
    else if (!nearest)
    {
        // (AE: the last pair found was none, or not around the Slig: the pair of its floor around it, as AO has it. The Barracks'
        // path 1, Slig#13005 walking 87..187 on the floor of 1240, was given no beat.)
        Choose(bounds, boundId, sligX, sligY, true, beatMin, beatMax, turnMax);
    }
}

// The ends of the beat the path's bounds with this id give a Slig (both 0 when there are none)
// (the pair around the Slig on its floor: a bound id can be used again on another screen, AO's Rupture Farms path 16 has
// 9 at 3426..3695 and at 6377..6621, and the last one found was taken for the Slig at 3600 over the trap door at 3539)
static void SligBeat(BinaryPath& path, s32 boundId, s32 sligX, s32 sligY, s32& beatMin, s32& beatMax, s32* turnMax = nullptr, bool forceNearest = false)
{
    std::vector<Bot::SligBeat::Bound> bounds;
    for (auto& cam : path.GetCameras())
    {
        if (!cam)
        {
            continue;
        }
        for (auto& upTlv : cam->mTlvs.mTlvs)
        {
            const relive::Path_TLV* pOther = upTlv.get();
            if (pOther->mTlvType == ReliveTypes::eSligBoundLeft || pOther->mTlvType == ReliveTypes::eSligBoundRight)
            {
                bounds.push_back({pOther->mTlvType == ReliveTypes::eSligBoundRight, static_cast<const relive::Path_SligBound*>(pOther)->mSligBoundId, pOther->mTopLeftX, pOther->mTopLeftY, pOther->mBottomRightX, pOther->mBottomRightY});
            }
        }
    }
    // (AO only: AE's runs are measured with the last one found, and the Brewery's path 10 got stuck with this)
    SligBeat::Choose(bounds, boundId, sligX, sligY, GetGameType() != GameType::eAe || forceNearest, beatMin, beatMax, turnMax);
}

// AO: the ends of the beat of a spawner's Slig that walks: it is made at the top of the spawner's TLV (tlvY) and drops onto the
// floor under it, so the bounds of its number are the nearest pair around it below that, within a screen's height (both left as
// they are when there are none)
static void SpawnerBeat(BinaryPath& path, s32 boundId, s32 sligX, s32 tlvY, s32& beatMin, s32& beatMax)
{
    const relive::Path_TLV* pLeft = nullptr;
    const relive::Path_TLV* pRight = nullptr;
    const auto under = [tlvY](const relive::Path_TLV* t)
    {
        return t->mBottomRightY > tlvY && t->mBottomRightY - tlvY <= 240;
    };
    for (auto& cam : path.GetCameras())
    {
        if (!cam)
        {
            continue;
        }
        for (auto& upTlv : cam->mTlvs.mTlvs)
        {
            const relive::Path_TLV* pOther = upTlv.get();
            if (pOther->mTlvType == ReliveTypes::eSligBoundLeft && static_cast<const relive::Path_SligBound*>(pOther)->mSligBoundId == boundId && under(pOther) && pOther->mTopLeftX <= sligX &&
                (!pLeft || pOther->mTopLeftX > pLeft->mTopLeftX))
            {
                pLeft = pOther;
            }
            if (pOther->mTlvType == ReliveTypes::eSligBoundRight && static_cast<const relive::Path_SligBound*>(pOther)->mSligBoundId == boundId && under(pOther) && pOther->mBottomRightX >= sligX &&
                (!pRight || pOther->mBottomRightX < pRight->mBottomRightX))
            {
                pRight = pOther;
            }
        }
    }
    if (pLeft && pRight && pLeft->mTopLeftX < pRight->mBottomRightX)
    {
        beatMin = pLeft->mTopLeftX;
        beatMax = pRight->mBottomRightX;
    }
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
            if (e.mKind == EntityKind::eSwitchLogic && e.mHoldOnly && e.mInputs[0] == help && e.mSwitch > 1 &&
                std::find(world.mGlukkonHelp.begin(), world.mGlukkonHelp.end(), e.mSwitch) == world.mGlukkonHelp.end())
            {
                world.mGlukkonHelp.push_back(e.mSwitch);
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

static void BuildEntities(BinaryPath& path, World& world)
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

// Which flying Sligs are to be got rid of before their stretch is gone into (FeatureKind::eDanger with mA 1)
static void MarkFliers(const NavInput& in, World& world)
{
    for (Entity& e : world.mEntities)
    {
        if (e.mKind != EntityKind::eFlier)
        {
            continue;
        }
        e.mInputs[0] = 0;
        for (const NavFeature& f : in.mFeatures)
        {
            if (f.mKind == FeatureKind::eDanger && f.mId == e.mId && f.mA == 1)
            {
                e.mInputs[0] = 1;
            }
        }
    }
}

// The floors of the Sligs a flying Slig is to get rid of (Domain::FlierTargets): nothing is crossed onto one near
// its Slig until that is dead
static void MarkFlierTargets(NavInput& in, const World& world)
{
    for (const Entity& spawner : world.mEntities)
    {
        if (spawner.mKind != EntityKind::eFlierSpawner)
        {
            continue;
        }
        bool orb = false;
        for (const Entity& e : world.mEntities)
        {
            orb = orb || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && e.mX1 / in.mCamW == spawner.CentreX() / in.mCamW && e.mY1 / in.mCamH == spawner.mY1 / in.mCamH);
        }
        if (orb)
        {
            continue;
        }
        for (const Domain::FlierTarget& target : Domain::FlierTargets(in, world, spawner))
        {            // (a mine is no floor to be kept off: it is in the graph as a mine)
            if (target.mMine)
            {
                continue;
            }

            NavFeature f;
            f.mKind = FeatureKind::eDanger;
            f.mX1 = target.mX - Domain::kFlierTargetX;
            f.mX2 = target.mX + Domain::kFlierTargetX;
            f.mY1 = target.mFloorY - Domain::kFlierTargetY;
            f.mY2 = target.mFloorY + Domain::kFlierTargetY;
            f.mHalf = spawner.mHalf;
            f.mA = 1;
            f.mId = target.mSlig;
            f.mSwitch = World::HazardSwitch(target.mSlig);
            in.mFeatures.push_back(f);
        }
    }
}

// The Sligs that walk over the trap doors of a pull ring on their own floor (Domain::TrapDoorSligs drops them): the
// stretches of their screen's floor out in the open, with no shadow to wait in on one side or the other, are not
// gone onto until they are all down (FeatureKind::eDanger, mA 1, the switch World::HazardSwitch of the ring, which
// World::Switch has on once they all are). A stretch between two shadows is sneaked over as they walk away. The
// Sligs are marked with the ring's id + 1 (mInputs[4]). (Zulag 5: "Sneak on the next screen behind
// the Sligs to the middle. Pull the ring when they're over the trapdoors". Coming back from the left, out in the
// open from the slam door at 1537 on, he was shot.)
static void MarkRingSligs(NavInput& in, World& world)
{
    const s32 camW = std::max(1, in.mCamW);
    for (const Entity& ring : world.mEntities)
    {
        if (ring.mKind != EntityKind::ePullRing || ring.mGone || ring.mSwitch <= 1)
        {
            continue;
        }
        // (its floor: the one its trap doors are in, under it)
        s32 floorY = 0;
        for (const NavFeature& door : in.mFeatures)
        {
            if (door.mKind == FeatureKind::eTrapDoor && door.mSwitch == ring.mSwitch && door.mHalf == ring.mHalf && door.mY1 > ring.mY2 && door.mY1 - ring.mY2 <= 160 && std::abs((door.mX1 + door.mX2) / 2 - ring.CentreX()) <= 250)
            {
                floorY = door.mY1;
            }
        }
        if (floorY == 0)
        {
            continue;
        }
        std::vector<Entity*> sligs;
        s32 x0 = 0;
        s32 x1 = 0;
        for (Entity& slig : world.mEntities)
        {
            if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mState == 1 || slig.mHalf != ring.mHalf || std::abs(slig.mY2 - floorY) > 40 || slig.mBeatMax <= slig.mBeatMin ||
                ring.CentreX() < slig.mBeatMin || ring.CentreX() > slig.mBeatMax)
            {
                continue;
            }
            bool over = false;
            for (const NavFeature& door : in.mFeatures)
            {
                over = over || (door.mKind == FeatureKind::eTrapDoor && door.mSwitch == ring.mSwitch && std::abs(door.mY1 - floorY) <= 10 && door.mX2 >= slig.mBeatMin && door.mX1 <= slig.mBeatMax);
            }
            if (!over)
            {
                continue;
            }
            x0 = sligs.empty() ? slig.mBeatMin / camW * camW : std::min(x0, slig.mBeatMin / camW * camW);
            x1 = sligs.empty() ? (slig.mBeatMax / camW + 1) * camW - 1 : std::max(x1, (slig.mBeatMax / camW + 1) * camW - 1);
            sligs.push_back(&slig);
        }
        if (sligs.empty())
        {
            continue;
        }
        // (the cells of that floor a shadow hides him in, stood still: NavGraph's mHiddenStill)
        const s32 step = ring.mHalf ? 13 : 25;
        const s32 width = ring.mHalf ? 7 : 13;
        const auto covered = [&in, &ring, floorY, width](s32 x)
        {
            for (const NavFeature& f : in.mFeatures)
            {
                if (f.mKind == FeatureKind::eInvisibleZone && f.mHalf == ring.mHalf && x - width >= f.mX1 && x + width <= f.mX2 && floorY >= f.mY1 + NavGraph::ZoneTall(in, false) && floorY <= f.mY2 + 4)
                {
                    return true;
                }
            }
            return false;
        };
        // (only where he waits at the ring unseen, in a shadow: that is what the drop is done from as they walk by.
        // FeeCo's path 5, the ring at 1637 out in the open by the Slig of 1700: the drop was never got, and the way
        // on that was got past it before was shut)
        const s32 cell = ring.mHalf ? 12 : 25;
        const s32 ringX = (ring.CentreX() - cell / 2) / cell * cell + cell / 2;
        if (!covered(ringX) && !covered(ringX + cell) && !covered(ringX - cell))
        {
            continue;
        }
        // (and beside its trap doors, not over one: pulled from its own floor between them, as Domain's
        // TrapDoorSligs has it. FeeCo's path 2: the ring at 1587 over the door at 1577..1628)
        bool overDoor = false;
        for (const NavFeature& door : in.mFeatures)
        {
            overDoor = overDoor || (door.mKind == FeatureKind::eTrapDoor && door.mSwitch == ring.mSwitch && std::abs(door.mY1 - floorY) <= 10 && ringX >= door.mX1 - 12 && ringX <= door.mX2 + 12);
        }
        if (overDoor)
        {
            continue;
        }
        for (s32 x = x0 + step / 2; x <= x1;)
        {
            if (covered(x))
            {
                x += step;
                continue;
            }
            const s32 from = x;
            while (x <= x1 && !covered(x))
            {
                x += step;
            }
            // (between two shadows: sneaked over)
            if (from - step >= x0 && x <= x1)
            {
                continue;
            }
            NavFeature f;
            f.mKind = FeatureKind::eDanger;
            f.mX1 = from - step / 2;
            f.mX2 = x - step / 2;
            f.mY1 = floorY - 60;
            f.mY2 = floorY + 10;
            f.mHalf = ring.mHalf;
            f.mA = 1;
            f.mId = sligs[0]->mId;
            f.mSwitch = World::HazardSwitch(ring.mId);
            in.mFeatures.push_back(f);
        }
        // (and down onto any of that floor from over it, shadow or not: they see him land. Zulag 5: off the end of the
        // floor over it at a run into the shadow at 1637, he was shot)
        {
            NavFeature f;
            f.mKind = FeatureKind::eDanger;
            f.mX1 = x0;
            f.mX2 = x1;
            f.mY1 = floorY - 60;
            f.mY2 = floorY + 10;
            f.mHalf = ring.mHalf;
            f.mA = 3;
            f.mId = sligs[0]->mId;
            f.mSwitch = World::HazardSwitch(ring.mId);
            in.mFeatures.push_back(f);
        }
        for (Entity* slig : sligs)
        {
            slig->mInputs[4] = static_cast<s32>(ring.mId) + 1;
        }
    }
}

// The floor by a locker for guns that naked Sligs crawl to: nothing is crossed onto it while one that is awake
// can get there, or an armed one is about by it (World::Switch of the locker's switch). Which locker each naked
// Slig goes to, and what is shut between them, is put on the Slig. (The Barracks' Slig bunks: the four he wakes
// on his way to the first wheel come back along the floor at 980 with guns, and what clears it is the Slig he
// calls for the first lock.)
// For each locker the gate nearest it on its floor to either side (mInputs 0 to 2 for the left one: where it is,
// its switch, whether it starts shut; 3 to 5 for the right one): see World::Switch, the Sligs that count for a
// locker
static void MarkLockerGates(const NavInput& in, World& world)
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

static void MarkLockers(NavInput& in, World& world)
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

// The beat of a Slig that a spawner lets loose when he walks into the zone of its switch, where that Slig starts
// out after him: it shoots as it comes, seen or not (Slig::Brain_18_StartChasing), so its floor is not gone onto.
// (One a lever lets loose is the lever's business: Abe pulls that when he means to.) The Barracks' war room: the
// floor at 1800 to 1950, 981, under the spawner at 1912 that the zone of switch 233 sets off.
// In a level whose sacks give bones: the stretch of floor each Slog that is awake has, from wall to wall, is one
// nothing is crossed onto until a bone lies on it (FeatureKind::eDanger). What the game does (Slog.cpp): a Slog
// looks for a bone that has landed on the screen shown, at its own height, before it looks at him
// (Brain_ChasingAbe_State_2_Thinking), walks to it and eats for its eating time; all of a stretch go for the
// same bone, and it is gone when the first is done. FeeCo's path 9, the walkthrough's "path to Bonewerkz":
// "Stand at the hand panel and throw down a bone to the Sloggies."
static void MarkSlogPens(NavInput* in, World& world, bool bones)
{
    if (!bones)
    {
        return;
    }
    const NavInput& lines = *in;
    world.mSlogFloors.clear();
    std::vector<const NavLine*> floors;
    for (Entity& e : world.mEntities)
    {
        if (e.mKind != EntityKind::eSlog)
        {
            continue;
        }
        // The floor under it (a Slog is the size the level says and walks the floor Abe does). Line types: 0 a
        // floor, 1 and 2 walls; 4, 5 and 6 those of the background.
        const s32 x = e.CentreX();
        const NavLine* floor = nullptr;
        for (const NavLine& line : lines.mLines)
        {
            if ((line.mType == 0 || line.mType == 4) && std::min(line.mX1, line.mX2) <= x && std::max(line.mX1, line.mX2) >= x && std::abs((line.mY1 + line.mY2) / 2 - e.mY2) <= 20 &&
                (!floor || line.mType == (e.mHalf ? 4 : 0)))
            {
                floor = &line;
            }
        }
        if (!floor)
        {
            continue;
        }
        const bool half = floor->mType == 4;
        const s32 y = (floor->mY1 + floor->mY2) / 2;
        s32 x1 = std::min(floor->mX1, floor->mX2);
        s32 x2 = std::max(floor->mX1, floor->mX2);
        for (const NavLine& line : lines.mLines)
        {
            const bool wall = half ? (line.mType == 5 || line.mType == 6) : (line.mType == 1 || line.mType == 2);
            if (!wall || std::min(line.mY1, line.mY2) > y - 10 || std::max(line.mY1, line.mY2) < y - 10)
            {
                continue;
            }
            const s32 wx = (line.mX1 + line.mX2) / 2;
            if (wx < x)
            {
                x1 = std::max(x1, wx + 1);
            }
            else
            {
                x2 = std::min(x2, wx - 1);
            }
        }
        // (Brewery, save_all: by one that is open too, the Slog's side of it being its stretch. Zulag 7's third
        // screen: the door at 1288 splits the floor, the Slog starts right of it and the lift down is left of it; with
        // the floor taken as one stretch the bone was thrown left of the door, the ring that shuts it was never
        // pulled, and the Slog came after him at the lift. As two, Domain's PenGates has the door shut before he
        // goes on from the far side.)
        // (and by a slam door that is shut: what is behind one is shut in until it opens. Bonewerkz' Executive Office:
        // three Slogs behind the slam door at 451,200, let out by the sensor a screen on; the floor past the door
        // was taken for theirs, and there was no way down onto it.)
        for (const NavFeature& door : lines.mFeatures)
        {
            if (door.mKind != FeatureKind::eBarrier || !door.mSolid || door.mHalf != half || door.mSwitch <= 1 || std::abs(door.mY2 - y) > 30 ||
                ((world.Switch(door.mSwitch) != 0) == door.mStartClosed && !world.mOpenGatesPen))
            {
                continue;
            }
            const s32 dx = (door.mX1 + door.mX2) / 2;
            if (dx < x)
            {
                x1 = std::max(x1, door.mX2 + 1);
            }
            else
            {
                x2 = std::min(x2, door.mX1 - 1);
            }
        }
        // A Slog goes for a bone on the screen shown, and Abe is seen from where it stands: the Slogs of one screen
        // are one pen, which is the stretch of floor on that screen, and a bone thrown from that screen is the
        // one for it. (FeeCo's path 4: the floor is four screens long, the Slogs of the next screen see him as
        // he comes onto it, and have had no bone.)
        if (lines.mCamW > 0)
        {
            const s32 left = (x / lines.mCamW) * lines.mCamW;
            x1 = std::max(x1, left);
            x2 = std::min(x2, left + lines.mCamW - 1);
        }
        e.mHalf = half;
        e.mInputs[2] = x1;
        e.mInputs[3] = x2;
        e.mInputs[4] = y;
        if (!e.mGone && std::find(floors.begin(), floors.end(), floor) == floors.end())
        {
            floors.push_back(floor);
        }
        if (in && !e.mGone)
        {
            NavFeature f;
            f.mKind = FeatureKind::eDanger;
            f.mX1 = x1;
            f.mX2 = x2;
            f.mY1 = y - 60;
            f.mY2 = y + 6;
            f.mHalf = half;
            f.mA = 1;
            f.mId = e.mId;
            f.mSwitch = e.mSwitch;
            in->mFeatures.push_back(f);
        }
    }
    // The rest of each such floor, a screen at a time: no Slog starts there, and it is free to walk until one of
    // them is after him. Then they come along it to wherever he is (Slog.cpp's chasing brain follows him off its
    // screen), and it is crossed like their own stretch: with them at a bone. (Terminal 4: the floor between the
    // cage and the next Slogs, on his way back out through the tunnel.)
    for (const NavLine* floor : floors)
    {
        if (lines.mCamW <= 0)
        {
            break;
        }
        const bool half = floor->mType == 4;
        const s32 y = (floor->mY1 + floor->mY2) / 2;
        const s32 fx1 = std::min(floor->mX1, floor->mX2);
        const s32 fx2 = std::max(floor->mX1, floor->mX2);
        for (s32 column = fx1 / lines.mCamW; column <= fx2 / lines.mCamW; column++)
        {
            const s32 left = column * lines.mCamW;
            bool pen = false;
            for (const Entity& e : world.mEntities)
            {
                pen = pen || (e.mKind == EntityKind::eSlog && !e.mGone && e.mHalf == half && e.mInputs[4] == y && e.mInputs[3] > e.mInputs[2] && e.mInputs[2] / lines.mCamW == column);
            }
            if (pen)
            {
                continue;
            }
            World::SlogFloor stretch;
            stretch.mSwitch = World::SlogFloorSwitch(y, column);
            stretch.mX1 = std::max(fx1, left);
            stretch.mX2 = std::min(fx2, left + lines.mCamW - 1);
            stretch.mFloorY = y;
            stretch.mHalf = half;
            for (const NavFeature& door : lines.mFeatures)
            {
                if (world.mOpenGatesPen && door.mKind == FeatureKind::eBarrier && door.mSolid && !door.mBeam && door.mHalf == half && door.mSwitch > 1 && std::abs(door.mY2 - y) <= 30)
                {
                    stretch.mGates.push_back({(door.mX1 + door.mX2) / 2, door.mSwitch, door.mStartClosed ? 1 : 0});
                }
            }
            world.mSlogFloors.push_back(stretch);
            if (in)
            {
                NavFeature f;
                f.mKind = FeatureKind::eDanger;
                f.mX1 = stretch.mX1;
                f.mX2 = stretch.mX2;
                f.mY1 = y - 60;
                f.mY2 = y + 6;
                f.mHalf = half;
                // (2: shut to what comes onto it along the floor only. Down onto it from a ledge is as it was: they
                // are under that ledge or they are not, and that is seen from up there.)
                f.mA = 2;
                f.mId = 0;
                f.mSwitch = stretch.mSwitch;
                in->mFeatures.push_back(f);
            }
        }
    }
}

// AO: the ends of each Paramite's floor (from wall to wall, or the line's end) where it can be cornered: Paramite.cpp,
// Brain_0_Patrol, one on its own backs off from him while he is within six cells of it, turns at the end of its floor
// (two cells from it) and strikes once he is within three. Where it stands, or two cells in from an end, and three cells
// and a half on from there, is a stretch nothing is gone into while it is to be feared there (FeatureKind::eDanger,
// World::ParamiteCornerSwitch): meat thrown away from that end draws it off. Paramonian Temple's path 2, the hoist down
// at 1514,1280 with the Paramite at 1537: "Toss the meat back to your right to distract the Paramite and continue left and
// lower yourself down". In mInputs[3] and [4] the inner ends of the two stretches (0: none), [5] the floor's height,
// [6] and [7] its ends. Only those that patrol from the start: one up a web comes down where Abe is.
static void MarkParamiteCorners(NavInput* in, World& world)
{
    const NavInput& lines = *in;
    if (lines.mIsAe)
    {
        return;
    }
    for (Entity& e : world.mEntities)
    {
        if (e.mKind != EntityKind::eParamite || e.mInputs[0] != 0)
        {
            continue;
        }
        const s32 x = e.mX1;
        const NavLine* floor = nullptr;
        for (const NavLine& line : lines.mLines)
        {
            if ((line.mType == 0 || line.mType == 4) && std::min(line.mX1, line.mX2) <= x && std::max(line.mX1, line.mX2) >= x && std::abs((line.mY1 + line.mY2) / 2 - e.mY2) <= 25 &&
                (!floor || line.mType == (e.mHalf ? 4 : 0)))
            {
                floor = &line;
            }
        }
        if (!floor)
        {
            continue;
        }
        const bool half = floor->mType == 4;
        const s32 y = (floor->mY1 + floor->mY2) / 2;
        s32 x1 = std::min(floor->mX1, floor->mX2);
        s32 x2 = std::max(floor->mX1, floor->mX2);
        // (a line that ends in a screen's void, past what is shown, goes on as the floor at its height on the next screen:
        // it backs off along it over the gap, as he walks. The Paramonian Temple's path 4, camera 9: the one of 4327 ran on
        // ahead of him onto camera 8's floor, to 3387.)
        const auto shown = [](s32 at)
        {
            const s32 local = at - (at >= 0 ? at / 1024 : (at - 1023) / 1024) * 1024;
            return local >= 240 && local <= 615;
        };
        for (s32 guard = 0; guard < 4; guard++)
        {
            bool on = false;
            for (const NavLine& line : lines.mLines)
            {
                const s32 lx1 = std::min(line.mX1, line.mX2);
                const s32 lx2 = std::max(line.mX1, line.mX2);
                if (line.mType != floor->mType || std::abs((line.mY1 + line.mY2) / 2 - y) > 10)
                {
                    continue;
                }
                // (and a gap it hops, three cells or less: the Paramonian Temple's path 4, the one of 2577 on 2451..2884 was
                // over the gap at 2405..2451 on 2155..2405 later, and struck him there as he came onto that screen)
                const s32 hop = 3 * NavGraph::GridStep(floor->mType == 4);
                if (lx2 < x1 && lx2 >= x1 - (shown(x1) ? hop : 700))
                {
                    x1 = lx1;
                    on = true;
                }
                if (lx1 > x2 && lx1 <= x2 + (shown(x2) ? hop : 700))
                {
                    x2 = lx2;
                    on = true;
                }
            }
            if (!on)
            {
                break;
            }
        }
        for (const NavLine& line : lines.mLines)
        {
            const bool wall = half ? (line.mType == 5 || line.mType == 6) : (line.mType == 1 || line.mType == 2);
            if (!wall || std::min(line.mY1, line.mY2) > y - 10 || std::max(line.mY1, line.mY2) < y - 10)
            {
                continue;
            }
            const s32 wx = (line.mX1 + line.mX2) / 2;
            if (wx < x && wx >= x1)
            {
                x1 = wx;
            }
            else if (wx > x && wx <= x2)
            {
                x2 = wx;
            }
        }
        // (one with another on its screen and floor is no lone one: Paramite.cpp's AnotherParamiteNear sets them both after
        // him, and they follow him off the screen. The Paramonian Temple's escape, camera 3: the two of 3462 and 3537 ran on
        // after him into camera 4, and a corner at the line's end at 3804 cut the only way on.)
        bool pack = false;
        for (const Entity& o : world.mEntities)
        {
            pack = pack || (&o != &e && o.mKind == EntityKind::eParamite && !o.mGone && o.mHalf == e.mHalf && std::abs(o.mY2 - e.mY2) <= 30 && std::abs(o.mX1 - e.mX1) <= 400);
        }
        // (it is put at its TLV's left edge: the Paramonian Temple's path 2, at 1525 for the TLV of 1525..1549. Stopped at
        // 1614 he was not struck.)
        const s32 cell = NavGraph::GridStep(half);
        const s32 reach = 3 * cell + cell / 2;
        e.mInputs[3] = !pack ? std::min(x2, std::min(e.mX1, x1 + 2 * cell) + reach) : 0;
        e.mInputs[4] = !pack ? std::max(x1, std::max(e.mX1, x2 - 2 * cell) - reach) : 0;
        e.mInputs[5] = y;
        e.mInputs[6] = x1;
        e.mInputs[7] = x2;
        if (e.mGone)
        {
            continue;
        }
        for (s32 side = 0; side <= 1; side++)
        {
            if (e.mInputs[3 + side] == 0)
            {
                continue;
            }
            NavFeature f;
            f.mKind = FeatureKind::eDanger;
            f.mX1 = side == 0 ? x1 : e.mInputs[4];
            f.mX2 = side == 0 ? e.mInputs[3] : x2;
            f.mY1 = y - 60;
            f.mY2 = y + 6;
            f.mHalf = half;
            f.mA = 2;
            f.mId = e.mId;
            f.mSwitch = World::ParamiteCornerSwitch(e.mId, side);
            in->mFeatures.push_back(f);
            // (come down onto the floor's own end, the corner is behind him and it backs off from him along the floor, the
            // other way: only along the floor is that end gone into with it there. The Paramonian Temple's path 6, the lever
            // floor of 528..770: hung and dropped onto 540 with the Paramite of camera 1 at 590, it ran off right into camera
            // 1 (d23/hd1.txt). Not an end cell that is all of the stretch.)
            if (side == 0)
            {
                f.mX1 = x1 + cell + 1;
            }
            else
            {
                f.mX2 = x2 - cell - 1;
            }
            if (f.mX1 <= f.mX2)
            {
                f.mA = 3;
                in->mFeatures.push_back(f);
            }
        }
    }
}

// AO: the way the swarms of a bee hole go up along its track (BeeSwarmHole's follow_path kind: one every so often
// along the track lines from the hole, BeeSwarm setting upon whatever it passes): nothing above the hole's own floor
// by the track is gone into while it is open (FeatureKind::eDanger). A rolling ball stops one up for good: the engine
// puts the Paramonian Temple's path 2's in its hole once it has fallen (RollingBall.cpp), its switch then on. That path:
// the hole at 2511,1270 and the ledge of the bell stone at 2413..2513,1174 over it, stung to death six times over.
static void MarkBeeHoles(NavInput& in, World& world, bool ballFillsHole)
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
static void MarkBallTriggers(NavInput& in, const World& world)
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

// (the Rupture Farms return's path 16: the spawner of 3276,213 that the zone of 172 at 3551..3645,313 sets off. Back from
// the west along 213 to the lever of 3387 with the switch on, its Slig was made behind him at 3287 and shot him at 3475,
// 76 times; come up onto 214 from 313, as on the way in, it ran off its ledge past him.)
void GameView::MarkChaseSpawnEntries(NavInput& in, const World& world)
{
    if (in.mIsAe || in.mCamW <= 0)
    {
        return;
    }
    for (const Entity& spawner : world.mEntities)
    {
        if (spawner.mKind != EntityKind::eSlig || spawner.mSwitch <= 1 || spawner.mInputs[0] != 1 || spawner.mGone)
        {
            continue;
        }
        const s32 camX = spawner.CentreX() / in.mCamW * in.mCamW;
        NavFeature f;
        f.mKind = FeatureKind::eDanger;
        f.mX1 = camX;
        f.mX2 = camX + in.mCamW - 1;
        f.mY1 = spawner.mY2 - 30;
        f.mY2 = spawner.mY2 + 30;
        f.mHalf = spawner.mHalf;
        // (from the side of the screen it is on: it is made behind him. Come in from the other side, it is in front of him, and
        // was zapped there as the Shrykull: the Rupture Farms return's path 16, the three of 5310..5360,313 from 6384,315.)
        f.mA = 4;
        f.mDir = spawner.CentreX() - camX < in.mCamW / 2 ? 0 : 1;
        f.mId = spawner.mId;
        f.mSwitch = World::ChaseSpawnSwitch(spawner.mId);
        in.mFeatures.push_back(f);
        // (and a zone of its screen that sets its switch, on a floor under it: past the zone on the spawner's side, it comes down
        // onto him there. That floor is not gone onto from the zone until it is dead (World::ChaseZoneSwitch; Domain's
        // ChaserBurst takes it over as it comes, from where it can't get back to). The Rupture Farms return's path 16: the zone of
        // 172 at 3551..3645,313; walked past to the west, its Slig was let out onto him, he went on west with it alive, and the
        // way back east along 213 was shut for good.)
        const std::size_t zones = in.mFeatures.size();
        for (std::size_t k = 0; k < zones; k++)
        {
            const NavFeature z = in.mFeatures[k];
            if (z.mKind != FeatureKind::eSwitchZone || z.mSwitch != spawner.mSwitch || z.mA != 0 || !(z.mAnyScale || z.mHalf == spawner.mHalf) || z.mX1 < camX ||
                z.mX2 >= camX + in.mCamW || z.mY2 - 40 <= spawner.mY2 + 40)
            {
                continue;
            }
            NavFeature g;
            g.mKind = FeatureKind::eDanger;
            const bool left = spawner.CentreX() < z.mX1;
            g.mX1 = left ? camX : z.mX2 + 1;
            g.mX2 = left ? z.mX1 - 1 : camX + in.mCamW - 1;
            g.mY1 = z.mY2 - 40;
            g.mY2 = z.mY2 + 35;
            g.mHalf = spawner.mHalf;
            g.mA = 4;
            // (gone onto from the zone's side)
            g.mDir = left ? 1 : 0;
            g.mId = spawner.mId;
            g.mSwitch = World::ChaseZoneSwitch(spawner.mId);
            in.mFeatures.push_back(g);
        }
    }
}

static void MarkSpawnTraps(NavInput& in, const World& world)
{
    for (std::size_t i = 0; i < world.mEntities.size(); i++)
    {
        const Entity& spawner = world.mEntities[i];
        const relive::Path_TLV* pTlv = static_cast<const relive::Path_TLV*>(world.mTlvs[i]);
        if (spawner.mKind != EntityKind::eSlig || spawner.mSwitch <= 1 || spawner.mInputs[0] != 1 || !pTlv || pTlv->mTlvType != ReliveTypes::eSligSpawner)
        {
            continue;
        }
        bool zone = false;
        for (const NavFeature& z : in.mFeatures)
        {
            // (a zone he sets off at the size the Slig is: one for the foreground that lets Sligs loose on the
            // background is no trap of their floor. He is not on it when they come, and until then it is a floor
            // like another. The brewery's fourth Zulag: the Greeters' platform at 1183..1391,349 is the beat of
            // the Sligs that the zone at the door of 1350,460 sets on him as he runs by in front, and nothing got
            // rid of them: the platform was shut for good.)
            zone = zone || (z.mKind == FeatureKind::eSwitchZone && z.mSwitch == spawner.mSwitch && z.mA == 0 && (z.mAnyScale || z.mHalf == spawner.mHalf));
        }
        // (AO: the bounds around it on its floor, SligBeat's nearest pair. The Rupture Farms return's path 18, the spawner
        // of 3749 given the bounds of the same id from two screens off, 2305.., and the floor there shut for good.)
        const s32 boundId = static_cast<const relive::Path_Slig*>(pTlv)->mSligBoundId;
        const relive::Path_TLV* pLeft = nullptr;
        const relive::Path_TLV* pRight = nullptr;
        const bool aoNearest = GetGameType() != GameType::eAe;
        const s32 sx = (pTlv->mTopLeftX + pTlv->mBottomRightX) / 2;
        for (auto& cam : static_cast<BinaryPath*>(const_cast<void*>(world.mPath))->GetCameras())
        {
            if (!cam)
            {
                continue;
            }
            for (auto& upTlv : cam->mTlvs.mTlvs)
            {
                const relive::Path_TLV* pOther = upTlv.get();
                const bool near = !aoNearest || std::abs(pOther->mBottomRightY - pTlv->mBottomRightY) <= 40;
                if (pOther->mTlvType == ReliveTypes::eSligBoundLeft && static_cast<const relive::Path_SligBound*>(pOther)->mSligBoundId == boundId && near &&
                    (!aoNearest || (pOther->mTopLeftX <= sx && (!pLeft || pOther->mTopLeftX > pLeft->mTopLeftX))))
                {
                    pLeft = pOther;
                }
                if (pOther->mTlvType == ReliveTypes::eSligBoundRight && static_cast<const relive::Path_SligBound*>(pOther)->mSligBoundId == boundId && near &&
                    (!aoNearest || (pOther->mBottomRightX >= sx && (!pRight || pOther->mBottomRightX < pRight->mBottomRightX))))
                {
                    pRight = pOther;
                }
            }
        }
        if (!zone || !pLeft || !pRight)
        {
            continue;
        }
        NavFeature f;
        f.mKind = FeatureKind::eDanger;
        f.mX1 = pLeft->mTopLeftX;
        f.mX2 = pRight->mBottomRightX;
        f.mY1 = pLeft->mBottomRightY - 60;
        f.mY2 = pLeft->mBottomRightY + 6;
        f.mHalf = spawner.mHalf;
        f.mA = 1;
        f.mId = spawner.mId;
        f.mSwitch = World::HazardSwitch(spawner.mId);
        in.mFeatures.push_back(f);
    }
}

// The floors of the Sligs a grenade is to be thrown at (Domain::GrenadeTargets): nothing is crossed onto one
// until its Slig is dead
// When a falling item falls next: 0 now, -1 not until its switch is on, and how often after that
template <typename Item>
static void FallerTiming(const Item& item, bool switchZeroCounts, RockAt& faller)
{
    const s32 state = static_cast<s32>(item.mState);
    const bool on = (switchZeroCounts || item.mSwitchId != 0) && SwitchStates_Get(item.mSwitchId);
    faller.mChasing = state == 3;
    faller.mEvery = item.mFallInterval;
    faller.mFallIn = state == 3 ? 0 : state == 2 ? std::max(0, item.mFallIntervalTimer - static_cast<s32>(sGnFrame)) : state == 4 || on ? item.mFallInterval : -1;
}

// The floors by Sligs asleep that a mine beside them keeps from being got past quietly (Domain::SleeperMines): nothing
// is crossed onto one until its Slig is dead
static void MarkSleeperMines(NavInput& in, const World& world)
{
    for (const Domain::SleeperMine& sleeper : Domain::SleeperMines(world))
    {
        NavFeature f;
        f.mKind = FeatureKind::eDanger;
        f.mX1 = sleeper.mX1;
        f.mX2 = sleeper.mX2;
        f.mY1 = sleeper.mFloorY - Domain::kGrenadeFloorY;
        f.mY2 = sleeper.mFloorY + Domain::kGrenadeFloorY;
        f.mHalf = sleeper.mHalf;
        f.mA = 1;
        f.mId = sleeper.mSlig;
        f.mSwitch = World::HazardSwitch(sleeper.mSlig);
        in.mFeatures.push_back(f);
    }
}

// The floors of Slogs to be lured onto a mine (Domain::SlogMines): nothing is crossed onto that stretch until the Slog
// is dead
static void MarkSlogMines(NavInput& in, const World& world)
{
    for (const Domain::SlogMine& lure : Domain::SlogMines(world, in.mIsAe))
    {
        NavFeature f;
        f.mKind = FeatureKind::eDanger;
        f.mX1 = lure.mX1;
        f.mX2 = lure.mX2;
        f.mY1 = lure.mFloorY - Domain::kGrenadeFloorY;
        f.mY2 = lure.mFloorY + Domain::kGrenadeFloorY;
        f.mHalf = lure.mHalf;
        f.mA = 1;
        f.mId = lure.mSlog;
        f.mSwitch = World::HazardSwitch(lure.mSlog);
        in.mFeatures.push_back(f);
    }
}

// AO: the way out of a tunnel (a wall over the floor with a gap under it to roll through) into the beat of a Slig awake
// on that floor: he comes out crouched in front of it with no timing it from in there, so not until it is dead (its
// hazard switch, World::Switch). Zulag 2's path 10, the tunnel of 2426..2501 and the Slig of 2577 beyond it: rolled
// through, he was shot at 2513 twenty times. The guide has the Slog get it first.
static void MarkAoTunnelSligs(NavInput& in, const World& world)
{
    if (in.mIsAe)
    {
        return;
    }
    for (const Entity& slig : world.mEntities)
    {
        if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mSwitch > 1 || slig.mState == 1 || slig.mBeatMax <= slig.mBeatMin)
        {
            continue;
        }
        const s32 floorY = slig.mY2;
        const s32 scale = slig.mHalf ? 2 : 1;
        for (const NavLine& l : in.mLines)
        {
            if ((l.mType != 1 && l.mType != 2) || l.mX1 != l.mX2)
            {
                continue;
            }
            const s32 x = l.mX1;
            const s32 top = std::min(l.mY1, l.mY2);
            const s32 bottom = std::max(l.mY1, l.mY2);
            if (bottom < floorY - 45 / scale || bottom > floorY - 12 / scale || top > floorY - 50 / scale || x < slig.mBeatMin - 60 || x > slig.mBeatMax + 60 ||
                x / 1024 != slig.CentreX() / 1024)
            {
                continue;
            }
            const bool right = (slig.mBeatMin + slig.mBeatMax) / 2 > x;
            NavFeature f;
            f.mKind = FeatureKind::eDanger;
            f.mX1 = right ? x : x - 50 / scale;
            f.mX2 = right ? x + 50 / scale : x;
            f.mY1 = floorY - 60 / scale;
            f.mY2 = floorY + 6;
            f.mHalf = slig.mHalf;
            f.mA = 1;
            f.mId = slig.mId;
            f.mSwitch = World::HazardSwitch(slig.mId);
            in.mFeatures.push_back(f);
        }
    }
}

// AO: two Sligs awake on one floor of one screen, walking their beats: that stretch of floor is not gone onto until both are dead
// (FeatureKind::eDanger, mA 1, each one's World::HazardSwitch), as walked through they shoot him whichever way they face. They
// are taken over one after the other from above (Domain's pair, SligBursts): "Go to the screen on the left and possess a
// Slig. When he gets shot, possess the other and kill him", Zulag 3's Door #3, path 7, the Sligs of 1339..1589 at 1274.
static void MarkAoSligPairs(NavInput& in, const World& world)
{
    if (in.mIsAe)
    {
        return;
    }
    const auto live = [](const Entity& s)
    { return s.mKind == EntityKind::eSlig && !s.mGone && s.mSwitch <= 1 && s.mState != 1 && s.mBeatMax > s.mBeatMin; };
    for (const Entity& slig : world.mEntities)
    {
        if (!live(slig))
        {
            continue;
        }
        const Entity* pair = nullptr;
        s32 others = 0;
        for (const Entity& other : world.mEntities)
        {
            if (&other != &slig && other.mKind == EntityKind::eSlig && !other.mGone && other.mSwitch <= 1 && other.mHalf == slig.mHalf &&
                other.CentreX() / in.mCamW == slig.CentreX() / in.mCamW && other.mY2 / in.mCamH == slig.mY2 / in.mCamH)
            {
                others++;
                pair = &other;
            }
        }
        if (others != 1 || !live(*pair) || std::abs(pair->mY2 - slig.mY2) > 10)
        {
            continue;
        }
        const s32 scale = slig.mHalf ? 2 : 1;
        NavFeature f;
        f.mKind = FeatureKind::eDanger;
        f.mX1 = std::min(slig.mBeatMin, pair->mBeatMin) - 40 / scale;
        f.mX2 = std::max(slig.mBeatMax, pair->mBeatMax) + 40 / scale;
        f.mY1 = slig.mY2 - 60 / scale;
        f.mY2 = slig.mY2 + 6;
        f.mHalf = slig.mHalf;
        f.mA = 1;
        f.mId = slig.mId;
        f.mSwitch = World::HazardSwitch(slig.mId);
        in.mFeatures.push_back(f);
    }
}

// AE, saving them, in FeeCo: a Slig with another of its screen on a floor under its own, over a trap door a pull ring opens:
// its beat is not gone onto until it is down (its World::HazardSwitch, on once it is seen below its floor or dead; Domain's
// TrapDoorSligs gives that for the drop), but for the ring's cell. The lobby's Secret 26, the Slig of 1587..1712,360 over
// the doors of PullRing#22021 and the Slig of 1562..1712,460: reached along that floor from the hop to 1737, he was shot
// there over and over; the guide drops down, goes by the shadows under it and hoists up to the ring.
static void MarkFeecoDropSligs(NavInput& in, const World& world)
{
    const s32 camW = std::max(1, in.mCamW);
    const s32 camH = std::max(1, in.mCamH);
    for (const Entity& slig : world.mEntities)
    {
        if (!in.mIsAe || slig.mKind != EntityKind::eSlig || slig.mGone || slig.mSwitch > 1 || slig.mState == 1 || slig.mBeatMax <= slig.mBeatMin)
        {
            continue;
        }
        bool mate = false;
        for (const Entity& other : world.mEntities)
        {
            mate = mate || (&other != &slig && other.mKind == EntityKind::eSlig && !other.mGone && other.mSwitch <= 1 && other.mHalf == slig.mHalf && other.mY2 - slig.mY2 > 40 &&
                            other.mY2 - slig.mY2 < 160 && other.CentreX() / camW == slig.CentreX() / camW && (other.mY2 - 5) / camH == (slig.mY2 - 5) / camH);
        }
        bool ringDoor = false;
        for (const NavFeature& door : in.mFeatures)
        {
            for (const Entity& ring : world.mEntities)
            {
                ringDoor = ringDoor || (ring.mKind == EntityKind::ePullRing && !ring.mGone && door.mKind == FeatureKind::eTrapDoor && door.mSwitch == ring.mSwitch && door.mHalf == slig.mHalf &&
                                        std::abs(door.mY1 - slig.mY2) <= 10 && door.mX2 >= slig.mBeatMin && door.mX1 <= slig.mBeatMax);
            }
        }
        if (!mate || !ringDoor)
        {
            continue;
        }
        const s32 cell = slig.mHalf ? 12 : 25;
        NavFeature f;
        f.mKind = FeatureKind::eDanger;
        f.mX1 = slig.mBeatMin + cell / 2 + 1;
        // (to the last cell it walks to only: the beat's bounds are the right edge of its bound TLV, 1749 in the lobby, and
        // it turns at 1712. The next cell on, 1737,360, is the top of the hoist from the shadow of 1737,460 and has the fast
        // drill of 1762 by it, whose zone the way in there is gated by (NavGraph: of several, the one whose middle is
        // nearest), so the climb at 1737 was open and the walk on along this floor to 1562 inside it: shot each time, v111
        // to v113 from sa_f2sh, twelve deaths; logged "1737,360c64 1712,360c-1 ...")
        f.mX2 = slig.mBeatMax - cell;
        f.mY1 = slig.mY2 - 60;
        f.mY2 = slig.mY2 + 10;
        f.mHalf = slig.mHalf;
        f.mA = 1;
        f.mId = slig.mId;
        f.mSwitch = World::HazardSwitch(slig.mId);
        in.mFeatures.push_back(f);
    }
}

// AO: the invisible switch that sets a Slog kennel going, on his floor: not crossed until the kennel has let out all it has
// (World::KennelSwitch), as they come out after him there three at a time. A Slig taken over gets them (ClearSligTask
// holds facing the kennel). Zulag 2's path 10, the kennel of 4673 by the lever of 4625 and its switch of 4499..4599: "Go
// to the right and slaughter all the Slogs as they charge out of their kennel. Pull the lever".
static void MarkAoKennels(NavInput& in, const World& world)
{
    if (in.mIsAe)
    {
        return;
    }
    const std::size_t count = in.mFeatures.size();
    for (std::size_t i = 0; i < world.mSlogSpawners.size(); i++)
    {
        // (Only a kennel that lets out more than one: a spawner of a single Slog is a Slog like any other, run from and
        // jumped clear of. The Stock Yards' way back, path 4's Slog of 1241 on switch 88: "A Slog will chase you so run
        // into the next room and jump to the ledge".)
        const s32 sw = world.mSlogSpawners[i][3] > 1 ? world.mSlogSpawners[i][2] : 0;
        for (std::size_t k = 0; k < count && sw > 1; k++)
        {
            const NavFeature z = in.mFeatures[k];
            if (z.mKind != FeatureKind::eSwitchZone || z.mSwitch != sw || z.mA != 0 || std::abs(z.mY2 - world.mSlogSpawners[i][1]) > 40)
            {
                continue;
            }
            NavFeature f;
            f.mKind = FeatureKind::eDanger;
            f.mX1 = z.mX1;
            f.mX2 = z.mX2;
            f.mY1 = z.mY1 - 40;
            f.mY2 = z.mY2 + 10;
            f.mHalf = z.mHalf;
            f.mAnyScale = z.mAnyScale;
            f.mA = 1;
            f.mSwitch = World::KennelSwitch(i);
            in.mFeatures.push_back(f);
        }
    }
}

// Where a sentry shoots him (Domain::kSentryReach of it on its floor): nothing is crossed into that until it is gone
static void MarkSentries(NavInput& in, const World& world)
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

// AO: the floor of the invisible switch that wakes a Slog the map has asleep (its anger switch), Domain::ZoneSlogs: nothing is
// crossed onto it until that Slog is dead (its World::HazardSwitch). The Rupture Farms return's path 8: the zone of 406..507 by
// the door of 390 sets the Slog of 291 on him; walked or rolled through, he was had at 483.
static void MarkZoneSlogs(NavInput& in, const World& world)
{
    for (std::size_t i = 0; !in.mIsAe && i < world.mAoSlogsAsleep.size(); i++)
    {
        const Entity& slog = world.mAoSlogsAsleep[i];
        const relive::Path_TLV* pTlv = i < world.mAoSlogAsleepTlvs.size() ? static_cast<const relive::Path_TLV*>(world.mAoSlogAsleepTlvs[i]) : nullptr;
        const bool gone = pTlv && pTlv->mTlvFlags.Get(relive::eBit2_Destroyed) && !pTlv->mTlvFlags.Get(relive::eBit1_Created);
        if (gone || slog.mInputs[5] <= 1 || world.Switch(slog.mInputs[5], true) != 0)
        {
            continue;
        }
        std::vector<NavFeature> zones;
        for (const NavFeature& z : in.mFeatures)
        {
            if (z.mKind == FeatureKind::eSwitchZone && z.mSwitch == slog.mInputs[5] && z.mA == 0 && (z.mAnyScale || z.mHalf == slog.mHalf) && z.mY1 <= slog.mY2 + 20 &&
                z.mY2 >= slog.mY2 - 20)
            {
                zones.push_back(z);
            }
        }
        for (const NavFeature& z : zones)
        {
            NavFeature f;
            f.mKind = FeatureKind::eDanger;
            f.mX1 = z.mX1;
            f.mX2 = z.mX2;
            f.mY1 = std::min(z.mY1, slog.mY2 - 40);
            f.mY2 = std::max(z.mY2, slog.mY2 + 10);
            f.mHalf = slog.mHalf;
            f.mA = 1;
            f.mId = slog.mId;
            f.mSwitch = World::HazardSwitch(slog.mId);
            in.mFeatures.push_back(f);
        }
    }
}

// AO: the Paramites up webs over a floor that a foot switch's rocks can be dropped on (Domain's PlateAmbushes): that floor,
// and the ledges over it, aren't gone onto till they are dead (World::HazardSwitch of each). paramonia_temple path 5: run in
// past them and up to the lever of 153 at once, he pulled it with all three under him, and every way down was into them.
static void MarkPlateWebs(NavInput& in, const World& world)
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

static void MarkGrenadeTargets(NavInput& in, const World& world)
{
    for (const Domain::GrenadeTarget& target : Domain::GrenadeTargets(in, world))
    {
        const Entity* slig = world.Find(target.mSlig);
        // (AO: one asleep is gone by quietly, as ever: its floor isn't shut till it is dead)
        if (!in.mIsAe && slig && slig->mState == 1)
        {
            continue;
        }
        // (nor, AO, one awake over a floor with a shadow: gone by in the shadow as before, Domain::GrenadeTarget::mShadowed. Shut,
        // the Rupture Farms return's path 14 had no way past the Slig of 3008, which no throw of his reaches.)
        // (AE: one thrown at from the shadow of its own floor, Domain::GrenadeTarget::mFromShadow: its beat is entered as ever, for the
        // grenade, and not left alive: the throw is made from inside it. mA 5: shut on the way out of it only, NavGraph.)
        if (target.mFromShadow)
        {
            NavFeature f;
            f.mKind = FeatureKind::eDanger;
            f.mX1 = target.mBeatMin - 40;
            f.mX2 = target.mBeatMax + 25;
            f.mY1 = target.mFloorY - Domain::kGrenadeFloorY;
            f.mY2 = target.mFloorY + Domain::kGrenadeFloorY;
            f.mHalf = slig && slig->mHalf;
            f.mA = 5;
            f.mId = target.mSlig;
            f.mSwitch = World::HazardSwitch(target.mSlig);
            in.mFeatures.push_back(f);
            continue;
        }
        if (target.mShadowed)
        {
            continue;
        }
        // (AO: nor one thrown at from off its screen, Domain::GrenadeShot::mOffScreen: he goes onto its floor for the boom
        // machine there, and the way out it stands on waits on it dead. The Rupture Farms return's path 4, the Slig on the
        // door of 4636 with the machine of 4400 by the way in.)
        // (nor one thrown at only from off its screen or from a shadow on a ledge over its floor, mFromLedge: its floor is gone by as
        // it was with no throw at all. Shut, the Rupture Farms return's path 16 had no way back up from the boom machine of
        // 3638,1174 onto the floor of Slig#9010 and the ledge over it, and so no grenade for it.)
        bool offScreen = !target.mShots.empty();
        for (const Domain::GrenadeShot& shot : target.mShots)
        {
            offScreen = offScreen && (shot.mOffScreen || shot.mFromLedge);
        }
        if (offScreen)
        {
            continue;
        }
        NavFeature f;
        f.mKind = FeatureKind::eDanger;
        f.mX1 = target.mX1;
        f.mX2 = target.mX2;
        f.mY1 = target.mFloorY - Domain::kGrenadeFloorY;
        f.mY2 = target.mFloorY + Domain::kGrenadeFloorY;
        f.mHalf = slig && slig->mHalf;
        f.mA = 1;
        f.mId = target.mSlig;
        f.mSwitch = World::HazardSwitch(target.mSlig);
        in.mFeatures.push_back(f);
    }
}

// The cells under a drill that a switch sets going, where the map has put Slogs to sleep: nothing is crossed onto
// them until those Slogs are dead, which is what the drill is there for. (Bonewerkz' Executive Office: "Stand
// beside the lever and pull it twice, once to drill the Slogs and once to turn the drills back off.")
static void MarkDrilledSlogs(NavInput& in, const World& world)
{
    for (const Entity& drill : world.mEntities)
    {
        if (drill.mKind != EntityKind::eDrill || drill.mInputs[0] != 1 || drill.mSwitch <= 1 || world.SlogsAsleepUnder(drill) == 0)
        {
            continue;
        }
        NavFeature f;
        f.mKind = FeatureKind::eDanger;
        f.mX1 = drill.mX1 - 14;
        f.mX2 = drill.mX2 + 14;
        f.mY1 = drill.mY2 - 40;
        f.mY2 = drill.mY2 + 10;
        f.mHalf = drill.mHalf;
        f.mA = 1;
        f.mId = drill.mId;
        f.mSwitch = World::HazardSwitch(drill.mId);
        in.mFeatures.push_back(f);
    }
}

bool GameView::ReadPath(BaseMap& map, s32 pathId, NavInput& input, World& world)
{
    BinaryPath* pPath = map.GetPathResourceBlockPtr(static_cast<u32>(pathId));
    if (!pPath)
    {
        return false;
    }
    input = BuildNavInput(*pPath, static_cast<s32>(map.mCurrentLevel), pathId);
    BuildEntities(*pPath, world);
    MarkFliers(input, world);
    for (std::size_t i = 0; i < world.mEntities.size(); i++)
    {
        const relive::Path_TLV* pTlv = static_cast<const relive::Path_TLV*>(world.mTlvs[i]);
        world.mEntities[i].mGone = pTlv->mTlvFlags.Get(relive::eBit2_Destroyed) && !pTlv->mTlvFlags.Get(relive::eBit1_Created);
        world.mEntities[i].mGone = world.mEntities[i].mGone || (world.mEntities[i].mKind == EntityKind::eUxb && UxbOff(*pTlv));
    }
    MarkFlierTargets(input, world);
    MarkRingSligs(input, world);
    MarkGrenadeTargets(input, world);
    MarkZoneSlogs(input, world);
    MarkPlateWebs(input, world);
    MarkSleeperMines(input, world);
    MarkSlogMines(input, world);
    MarkAoTunnelSligs(input, world);
    MarkAoSligPairs(input, world);
    MarkAoKennels(input, world);
    MarkSentries(input, world);
    MarkDrilledSlogs(input, world);
    MarkLockers(input, world);
    MarkSpawnTraps(input, world);
    MarkChaseSpawnEntries(input, world);
    MarkSlogPens(&input, world, GetGameType() == GameType::eAe && map.mThrowable == PathThrowable::eBone);
    MarkParamiteCorners(&input, world);
    MarkBeeHoles(input, world, map.mCurrentLevel == EReliveLevelIds::eForestTemple && pathId == 2);
    MarkBallTriggers(input, world);
    return true;
}

bool GameView::AoSligTlvSpent(bool created, bool destroyed, bool objectAbout)
{
    return created && destroyed && !objectAbout;
}

// (SlogSpawner's constructor: the Slog is made at the TLV's top left, faced left or right as the TLV says, at its scale)
std::array<s32, 3> GameView::KennelSpawn(const relive::Path_SlogSpawner& tlv)
{
    return {tlv.mTopLeftX, tlv.mStartDirection == relive::Path_SlogSpawner::StartDirection::eLeft ? 1 : 0, tlv.mScale != relive::reliveScale::eFull ? 1 : 0};
}

s32 GameView::TrapDoorOpenFrames(bool isAe, s32 tlvStayOpen)
{
    return isAe ? std::max(1, tlvStayOpen) : 20;
}

void GameView::ReadWorld(BaseMap& map, World& world)
{
    BinaryPath* pPath = map.GetPathResourceBlockPtr(static_cast<u32>(map.mCurrentPath));
    if (!pPath)
    {
        return;
    }
    if (world.mPath != pPath)
    {
        BuildEntities(*pPath, world);
        bool fliers = false;
        for (const Entity& e : world.mEntities)
        {
            fliers = fliers || e.mKind == EntityKind::eFlier;
        }
        bool lockers = false;
        bool slogs = false;
        for (const Entity& e : world.mEntities)
        {
            lockers = lockers || e.mKind == EntityKind::ePantsLocker;
            slogs = slogs || e.mKind == EntityKind::eSlog;
        }
        // (the Sligs over a pull ring's trap doors, marked as the nav graph's input has them)
        bool sligs = false;
        bool rings = false;
        for (const Entity& e : world.mEntities)
        {
            sligs = sligs || e.mKind == EntityKind::eSlig;
            rings = rings || e.mKind == EntityKind::ePullRing;
        }
        if (sligs && rings)
        {
            NavInput scratch = BuildNavInput(map);
            MarkRingSligs(scratch, world);
        }
        // (AO: the corners of the Paramites' floors, kept in their mInputs)
        if (GetGameType() != GameType::eAe)
        {
            NavInput scratch = BuildNavInput(map);
            MarkParamiteCorners(&scratch, world);
            MarkBeeHoles(scratch, world, map.mCurrentLevel == EReliveLevelIds::eForestTemple && map.mCurrentPath == 2);
        }
        if (slogs && !fliers && !lockers)
        {
            NavInput in = BuildNavInput(map);
            NavInput scratch = in;
            MarkSlogPens(&scratch, world, GetGameType() == GameType::eAe && map.mThrowable == PathThrowable::eBone);
        }
        if (fliers || lockers)
        {
            const NavInput in = BuildNavInput(map);
            if (slogs)
            {
                NavInput scratch = in;
                MarkSlogPens(&scratch, world, GetGameType() == GameType::eAe && map.mThrowable == PathThrowable::eBone);
            }
            if (fliers)
            {
                MarkFliers(in, world);
            }
            MarkLockerGates(in, world);
        }
    }

    const bool isAe = GetGameType() == GameType::eAe;
    for (s32 i = 0; i < 256; i++)
    {
        world.mSwitches[i] = gSwitchStates.mData[i];
    }
    // Who the pad drives, and the words of GameSpeak said since the last read (the game's event buffer: GameSpeak::PushEvent)
    {
        const ReliveTypes driven = sControlledCharacter ? sControlledCharacter->Type() : ReliveTypes::eNone;
        world.mControlled = driven == ReliveTypes::eAbe                                     ? Speaker::eAbe :
                            driven == ReliveTypes::eSlig || driven == ReliveTypes::eFlyingSlig ? Speaker::eSlig :
                            driven == ReliveTypes::eGlukkon                                 ? Speaker::eGlukkon :
                            driven == ReliveTypes::eParamite                                ? Speaker::eParamite :
                            driven == ReliveTypes::eScrab                                   ? Speaker::eScrab :
                            driven == ReliveTypes::eChimeLock                               ? Speaker::eChimeLock :
                            driven == ReliveTypes::eElum                                    ? Speaker::eElum :
                                                                                              Speaker::eNone;
        Word events[32] = {};
        s32 index = -1;
        if (isAe && gEventSystem)
        {
            index = gEventSystem->mLastEventIndex;
            for (s32 i = 0; i < 32; i++)
            {
                events[i] = WordOf(true, static_cast<s32>(gEventSystem->EventAt(i)));
            }
        }
        else if (!isAe && AO::gEventSystem)
        {
            index = AO::gEventSystem->mLastEventIndex;
            for (s32 i = 0; i < 32; i++)
            {
                events[i] = WordOf(false, static_cast<s32>(AO::gEventSystem->mEventBuffer[i]));
            }
        }
        if (index >= 0 && index < 32)
        {
            world.NoteSpeech(sGnFrame, index, events);
        }
    }
    // FeeCo Depot's electric walls by the ways to the executive offices and the brewery: their switches are set by
    // two doors as their screens are shown, from the game's record of which bosses are dealt with (Door.cpp).
    // Taken as they will be then: seen from anywhere else those walls looked shut for good.
    world.mGameEnds = isAe && map.mCurrentLevel == EReliveLevelIds::eBrewery_Ender;
    world.mScrabTurnsAgain = isAe ? 0 : 2;
    world.mShutDoors.clear();
    if (world.mPath)
    {
        for (auto& cam : static_cast<BinaryPath*>(const_cast<void*>(world.mPath))->GetCameras())
        {
            if (!cam)
            {
                continue;
            }
            for (auto& upTlv : cam->mTlvs.mTlvs)
            {
                const relive::Path_TLV& tlv = *upTlv;
                if (tlv.mTlvType == ReliveTypes::eDoor && static_cast<const relive::Path_Door&>(tlv).mCloseOnExit && tlv.mTlvSpecificMeaning)
                {
                    world.mShutDoors.push_back({tlv.mTopLeftX, tlv.mBottomRightY});
                }
            }
        }
    }
    if (isAe && map.mCurrentLevel == EReliveLevelIds::eFeeCoDepot)
    {
        if (!(SwitchStates_Get(StorySwitch::VisitedFeecoEnder()) != 0))
        {
            world.mSwitches[255] = (SwitchStates_Get(StorySwitch::VisitedBonewerkz()) != 0) ? 1 : world.mSwitches[255];
            world.mSwitches[254] = (SwitchStates_Get(StorySwitch::VisitedBarracks()) != 0) ? 1 : world.mSwitches[254];
        }
        world.mSwitches[250] = (SwitchStates_Get(StorySwitch::VisitedBonewerkz()) != 0) ? 1 : world.mSwitches[250];
        world.mSwitches[251] = (SwitchStates_Get(StorySwitch::VisitedBarracks()) != 0) ? 1 : world.mSwitches[251];
        world.mSwitches[253] = (SwitchStates_Get(StorySwitch::VisitedFeecoEnder()) != 0) ? 1 : world.mSwitches[253];
    }
    world.mRescued = isAe ? gRescuedMudokons : AO::gRescuedMudokons;
    world.mGasClock = isAe && gDeathGasTimer != 0;
    world.mKilled = isAe ? gKilledMudokons : AO::gKilledMudokons;
    for (std::size_t i = 0; i < world.mSlogAsleepTlvs.size(); i++)
    {
        const relive::Path_TLV* pTlv = static_cast<const relive::Path_TLV*>(world.mSlogAsleepTlvs[i]);
        world.mSlogsAsleepGone[i] = pTlv->mTlvFlags.Get(relive::eBit2_Destroyed) && !pTlv->mTlvFlags.Get(relive::eBit1_Created);
    }
    for (std::size_t i = 0; i < world.mAoSlogAsleepTlvs.size() && i < world.mAoSlogsAsleep.size(); i++)
    {
        const relive::Path_TLV* pTlv = static_cast<const relive::Path_TLV*>(world.mAoSlogAsleepTlvs[i]);
        world.mAoSlogsAsleep[i].mGone = pTlv->mTlvFlags.Get(relive::eBit2_Destroyed) && !pTlv->mTlvFlags.Get(relive::eBit1_Created);
    }
    for (std::size_t i = 0; i < world.mSlogSpawnerTlvs.size(); i++)
    {
        const relive::Path_TLV* pTlv = static_cast<const relive::Path_TLV*>(world.mSlogSpawnerTlvs[i]);
        world.mSlogSpawnersSpent[i] = pTlv->mTlvFlags.Get(relive::eBit2_Destroyed) && !pTlv->mTlvFlags.Get(relive::eBit1_Created);
    }

    for (std::size_t i = 0; i < world.mEntities.size(); i++)
    {
        Entity& e = world.mEntities[i];
        const relive::Path_TLV* pTlv = static_cast<const relive::Path_TLV*>(world.mTlvs[i]);
        // Both are set while its object is about: gone for good is destroyed and not there
        e.mGone = pTlv->mTlvFlags.Get(relive::eBit2_Destroyed) && !pTlv->mTlvFlags.Get(relive::eBit1_Created);
        e.mGone = e.mGone || (e.mKind == EntityKind::eUxb && UxbOff(*pTlv));
        e.mLive = false;
        e.mFollowing = false;
        e.mAlerted = false;
        e.mMood = MudMood::eNormal;
    }

    world.mLifts.clear();
    for (s32 i = 0; i < PlatformBase::Platforms().Size(); i++)
    {
        BaseGameObject* pObj = PlatformBase::Platforms().ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eLiftPoint)
        {
            const PathLine* pLine = static_cast<PlatformBase*>(pObj)->GetPlatformLine();
            if (pLine)
            {
                world.mLifts.push_back({pLine->mRect.x, pLine->mRect.w, pLine->mRect.y});
                bool had = false;
                for (LiftAt& seen : world.mLiftsSeen)
                {
                    if (seen.mX1 == pLine->mRect.x)
                    {
                        seen = world.mLifts.back();
                        had = true;
                    }
                }
                if (!had)
                {
                    world.mLiftsSeen.push_back(world.mLifts.back());
                }
            }
        }
    }
    // (AO: and a lift not about now where the map's TLVs say it stands: it is put there again when its screen is loaded. Its
    // memory, mLiftsSeen, is begun again with each path. The Rupture Farms return's path 4: back from path 8, the lift of 43
    // ridden down to 675 on the way in was taken to be at its start, 317, and the way up by it to want it brought down
    // first, which nothing does (only riding moves it): no way out.)
    for (const void* p : world.mLiftTlvs)
    {
        const auto* pLift = static_cast<const relive::Path_LiftPoint*>(p);
        if (!(pLift->mTlvSpecificMeaning & 2) || pLift->mLiftPointStopType == relive::Path_LiftPoint::LiftPointStopType::eStartPointOnly)
        {
            continue;
        }
        const LiftAt at{pLift->mTopLeftX, pLift->mBottomRightX, pLift->mTopLeftY};
        bool about = false;
        for (const LiftAt& lift : world.mLifts)
        {
            about = about || std::abs(lift.mX1 + lift.mX2 - at.mX1 - at.mX2) <= 24;
        }
        if (about)
        {
            continue;
        }
        bool had = false;
        for (LiftAt& seen : world.mLiftsSeen)
        {
            if (std::abs(seen.mX1 + seen.mX2 - at.mX1 - at.mX2) <= 24)
            {
                seen = at;
                had = true;
            }
        }
        if (!had)
        {
            world.mLiftsSeen.push_back(at);
        }
    }

    world.mSligs.clear();
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        // (one there dead, its body not gone yet: the one of the map it is is gone for good, not one yet to be seen where
        // the map starts it. The Scrabanian Temple's path 3: crushed by the rock of 3014, it was taken for one at 1489
        // facing where the way down lands, and he waited at the lever for it until the Slig in the background shot him.)
        if (pObj && pObj->Type() == ReliveTypes::eSlig && (pObj->GetDead() || pObj->mHealth <= FP_FromInteger(0)))
        {
            // (AO: its own TLV's, as for a live one below: field_134_tlvInfo is the bound marker's for one a SligBoundLeft/Right
            // made. RuptureFarms' path 16: Slig#9009, of bound 14, blown up by the grenade, was not taken for gone, and the grenade
            // "did not get" it: the throw failed, and the plan was thought out again without it)
            const AO::Slig* pDeadAo = isAe ? nullptr : static_cast<const AO::Slig*>(pObj);
            const Guid& deadId = isAe ? pObj->mBaseGameObjectTlvInfo : pDeadAo->field_174_tlv ? pDeadAo->field_174_tlv->mId : pDeadAo->field_134_tlvInfo;
            for (std::size_t k = 0; k < world.mEntities.size(); k++)
            {
                if (world.mEntities[k].mKind == EntityKind::eSlig && deadId == static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId)
                {
                    world.mEntities[k].mGone = true;
                }
            }
        }
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eSlig && pObj->mHealth > FP_FromInteger(0))
        {
            SligAt slig;
            slig.mX = FP_GetExponent(pObj->mXPos);
            slig.mY = FP_GetExponent(pObj->mYPos);
            slig.mFacingLeft = pObj->GetAnimation().GetFlipX();
            slig.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
            slig.mPossessed = pObj->GetPossessed();
            const s16 motion = pObj->VGetMotion(eMotionType::eCurrentMotion);
            // Motion_32_Sleeping in AE, Motion_33_Sleeping in AO
            slig.mAsleep = motion == (isAe ? 32 : 33);
            slig.mMotion = motion;
            slig.mShooting = motion == 6 || motion == (isAe ? 42 : 43);
            bool disappears = false;
            if (isAe)
            {
                s32 wakeCells = 0;
                static_cast<::Slig*>(pObj)->Beat(slig.mBeatMin, slig.mBeatMax, wakeCells, slig.mSightDelay);
                slig.mBeatPause = static_cast<::Slig*>(pObj)->BeatPause();
                static_cast<::Slig*>(pObj)->BeatPauses(slig.mPauseLeft, slig.mPauseRight);
                static_cast<::Slig*>(pObj)->BeatPausesMax(slig.mPauseLeftMax, slig.mPauseRightMax);
                slig.mPanics = static_cast<::Slig*>(pObj)->PanicsAtAChant();
                // (Motion_6_Shoot; or Motion_7_Falling and Motion_40_LandingSoft under a spawner whose Slig starts
                // out after him: one a lever calls to be taken over drops in the same way and does not shoot)
                slig.mShootsNow = motion == 6;
                for (const Entity& spawner : world.mEntities)
                {
                    slig.mShootsNow = slig.mShootsNow || ((motion == 7 || motion == 40) && spawner.mKind == EntityKind::eSlig && spawner.mSwitch > 1 && spawner.mInputs[0] == 1 && std::abs(spawner.CentreX() - slig.mX) <= 40);
                }
                slig.mWake = wakeCells * (slig.mHalf ? 13 : 25);
                slig.mZShoot = slig.mHalf && static_cast<::Slig*>(pObj)->CanZShoot();
                slig.mZLooks = slig.mZShoot && static_cast<::Slig*>(pObj)->LooksToZShoot();
                slig.mPauseLeftNow = static_cast<::Slig*>(pObj)->PauseFramesLeft();
                slig.mIdleLeftNow = static_cast<::Slig*>(pObj)->IdleFramesLeft();
                slig.mWaitsForNoise = static_cast<::Slig*>(pObj)->WaitsForANoise();
                static_cast<::Slig*>(pObj)->ZShootTiming(slig.mZShootDelay, slig.mZShots);
            }
            else
            {
                static_cast<AO::Slig*>(pObj)->Beat(slig.mBeatMin, slig.mBeatMax, slig.mBeatPause, slig.mSightDelay);
                static_cast<AO::Slig*>(pObj)->BeatPauses(slig.mPauseLeft, slig.mPauseRight);
                static_cast<AO::Slig*>(pObj)->BeatPausesMax(slig.mPauseLeftMax, slig.mPauseRightMax);
                slig.mWake = static_cast<AO::Slig*>(pObj)->WakeCells() * (slig.mHalf ? 13 : 25);
                slig.mListening = static_cast<AO::Slig*>(pObj)->Listening();
                slig.mStandLeftNow = static_cast<AO::Slig*>(pObj)->StandFramesLeft();
                slig.mBrainCode = static_cast<AO::Slig*>(pObj)->BrainCode();
                slig.mBrainSub = static_cast<AO::Slig*>(pObj)->BrainSub();
                slig.mShootsPossessed = static_cast<AO::Slig*>(pObj)->ShootsPossessedSligs();
                slig.mBeatsMud = static_cast<AO::Slig*>(pObj)->BeatsMudokons();
                // (one in the background that shoots into the foreground: Scrabania's path 6, the one whose beat ends by
                // the lever of 16, in front of the cover of 1304..1413)
                disappears = static_cast<AO::Slig*>(pObj)->DisappearsAtOnce();
                slig.mZShoot = slig.mHalf && !disappears && static_cast<AO::Slig*>(pObj)->CanZShoot();
                slig.mZLooks = slig.mZShoot && static_cast<AO::Slig*>(pObj)->LooksToZShoot();
                slig.mSelfCover = slig.mZShoot && static_cast<AO::Slig*>(pObj)->BehindCover();
                static_cast<AO::Slig*>(pObj)->ZShootTiming(slig.mZShootDelay, slig.mZShots);
            }
            world.mSligs.push_back(slig);
            // (the one of the map it is, and where it is now: one a trap door has let down is off its floor)
            for (std::size_t k = 0; k < world.mEntities.size(); k++)
            {
                Entity& e = world.mEntities[k];
                // (AO's Slig keeps the TLV it came from in a field of its own; field_134_tlvInfo is the bound marker's for
                // one a SligBoundLeft/Right made again (Slig.cpp's save notes it): field_174_tlv is its own. The Rupture
                // Farms return's path 18, the Slig of 3562 made again by its bound at 2305: unknown at 2612, walked into.)
                const AO::Slig* pAoSlig = isAe ? nullptr : static_cast<const AO::Slig*>(pObj);
                const Guid& tlvId = isAe ? pObj->mBaseGameObjectTlvInfo : pAoSlig->field_174_tlv ? pAoSlig->field_174_tlv->mId : pAoSlig->field_134_tlvInfo;
                if (e.mKind == EntityKind::eSlig && !e.mLive && tlvId == static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId)
                {
                    // (about, so not gone, whatever its TLV says: AO's SligSpawner deletes its TLV as it lets its Slig out.
                    // Rupture Farms' path 15: spawner #2002's Slig, out on its beat under the ledge of 2563,214, was taken for
                    // dead as he came onto its screen, "the grenade got Slig#2002" with none thrown, and it shot him.)
                    e.mGone = false;
                    e.mLive = true;
                    e.mLiveX = slig.mX;
                    e.mLiveY = slig.mY;
                    world.mSligs.back().mId = e.mId;
                    break;
                }
            }
            // (the game's ender: it looks at nothing and shoots nothing, and is gone in a few frames: no Sligs of the world to be waited for or stopped by)
            if (disappears)
            {
                world.mSligs.pop_back();
            }
        }
    }
    // (AO: and one whose TLV is left marked made with no Slig of it about: dead, its destructor having marked the TLV of the
    // Slig next to it. The Rupture Farms return's path 16: the Sligs of 2402..2426 and 2426..2450 share the corner 2426,292;
    // #2001's death marked #2000's TLV, its own stayed "made", and it was taken to stand where the map starts it, facing the
    // way down off 2538,213: "Sligs that never turn: #2001", and its take-over planned again and again, "never his".)
    if (!isAe)
    {
        std::vector<Guid> about;
        for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
        {
            BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
            const AO::Slig* pAoSlig = pObj && pObj->Type() == ReliveTypes::eSlig ? static_cast<const AO::Slig*>(pObj) : nullptr;
            if (pAoSlig)
            {
                about.push_back(pAoSlig->field_174_tlv ? pAoSlig->field_174_tlv->mId : pAoSlig->field_134_tlvInfo);
            }
        }
        for (std::size_t k = 0; k < world.mEntities.size(); k++)
        {
            const relive::Path_TLV* pTlv = static_cast<const relive::Path_TLV*>(world.mTlvs[k]);
            Entity& e = world.mEntities[k];
            if (e.mKind == EntityKind::eSlig && !e.mLive && pTlv->mTlvType == ReliveTypes::eSlig &&
                AoSligTlvSpent(pTlv->mTlvFlags.Get(relive::eBit1_Created), pTlv->mTlvFlags.Get(relive::eBit2_Destroyed),
                               std::find(about.begin(), about.end(), pTlv->mId) != about.end()))
            {
                e.mGone = true;
            }
        }
    }

    world.mBrew = isAe && gAbe && gAbe->HasEvilFart();
    world.mFart = {};
    for (s32 i = 0; isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eEvilFart)
        {
            const EvilFart* pFart = static_cast<const EvilFart*>(pObj);
            world.mFart.mLive = true;
            world.mFart.mX100 = static_cast<s32>(static_cast<s64>(pObj->mXPos.fpValue) * 100 / 65536);
            world.mFart.mY100 = static_cast<s32>(static_cast<s64>(pObj->mYPos.fpValue) * 100 / 65536);
            world.mFart.mVelX100 = static_cast<s32>(static_cast<s64>(pObj->mVelX.fpValue) * 100 / 65536);
            world.mFart.mVelY100 = static_cast<s32>(static_cast<s64>(pObj->mVelY.fpValue) * 100 / 65536);
            world.mFart.mFlown = sControlledCharacter == pObj;
            world.mFart.mExploded = pFart->Exploded();
            world.mFart.mFramesLeft = pFart->FramesLeft();
            world.mFart.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
        }
    }
    world.mInvisCharge = isAe && gAbe && gAbe->mHaveInvisibility != 0;
    // (AO's too: given in Monsaic Lines once both temples are done, Abe.cpp's mGiveShrykullFromBigFace. "Chant to unleash
    // your awesome new powers ... blue death obliterates everything on the screen.")
    world.mShrykull = isAe ? (gAbe && gAbe->mRingPulseTimer != 0 && gAbe->mHaveShrykull != 0) : (AO::gAbe && AO::gAbe->mRingPulseTimer != 0 && AO::gAbe->mHaveShrykull != 0);
    world.mHealing = isAe && gAbe && gAbe->mHaveHealing;
    world.mInvisible = isAe && gAbe && gAbe->GetInvisible();
    {
        const s32 timer = world.mInvisible ? gAbe->InvisibilityTimer() - static_cast<s32>(sGnFrame) : 0;
        if (!world.mInvisible || timer > 0)
        {
            world.mInvisFadeAt = 0;
            world.mInvisLeft = world.mInvisible ? timer + 140 : 0;
        }
        else
        {
            if (world.mInvisFadeAt == 0)
            {
                world.mInvisFadeAt = sGnFrame;
            }
            world.mInvisLeft = std::max(0, 140 - static_cast<s32>(sGnFrame - world.mInvisFadeAt));
        }
    }
    world.mInvisEver = world.mInvisEver || world.mInvisCharge || world.mInvisible;
    world.mScrabs.clear();
    world.mBats.clear();
    for (s32 i = 0; !isAe && i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eBat)
        {
            const AO::Bat* bat = static_cast<const AO::Bat*>(pObj);
            world.mBats.push_back({FP_GetExponent(bat->mXPos), FP_GetExponent(bat->mYPos), static_cast<s32>(bat->mBatState)});
        }
    }
    // (and the round each flies, World::BatLap: from what it did a round ago, where it will be)
    if (world.mBatLaps.size() != world.mBats.size())
    {
        world.mBatLaps.assign(world.mBats.size(), World::BatLap());
    }
    for (std::size_t i = 0; i < world.mBats.size(); i++)
    {
        World::BatLap& lap = world.mBatLaps[i];
        const std::array<s32, 3>& bat = world.mBats[i];
        const s32 now = static_cast<s32>(sGnFrame);
        // (a rewind: what came after it never happened)
        while (!lap.mSeen.empty() && lap.mSeen.back()[2] >= now)
        {
            lap.mSeen.pop_back();
        }
        // (off its track, or a jump: another bat, another path, or a gap in what was seen. Started over.)
        if (bat[2] != 3 || (!lap.mSeen.empty() && (std::abs(lap.mSeen.back()[0] - bat[0]) > 30 || std::abs(lap.mSeen.back()[1] - bat[1]) > 30 || now - lap.mSeen.back()[2] > 2)))
        {
            lap.mSeen.clear();
            lap.mPeriod = 0;
        }
        if (bat[2] != 3)
        {
            continue;
        }
        lap.mSeen.push_back({bat[0], bat[1], now});
        if (lap.mSeen.size() > 900)
        {
            lap.mSeen.erase(lap.mSeen.begin(), lap.mSeen.begin() + 300);
        }
        // (the round: the one that the last 30 frames repeat at best, to within 5. A round is not a whole number of frames:
        // a round on, a bat is up to a frame's flight (3 or 4) off where it was.)
        const s32 n = static_cast<s32>(lap.mSeen.size());
        if (lap.mPeriod == 0 && n >= 120)
        {
            s32 best = 0;
            s32 bestOff = 6;
            for (s32 period = 60; period + 30 <= n - 1; period++)
            {
                s32 off = 0;
                for (s32 k = 0; k < 30 && off < bestOff; k++)
                {
                    const std::array<s32, 3>& a = lap.mSeen[static_cast<std::size_t>(n - 1 - k)];
                    const std::array<s32, 3>& b = lap.mSeen[static_cast<std::size_t>(n - 1 - k - period)];
                    off = a[2] - b[2] != period ? 99 : std::max(off, std::max(std::abs(a[0] - b[0]), std::abs(a[1] - b[1])));
                }
                if (off < bestOff)
                {
                    best = period;
                    bestOff = off;
                }
            }
            lap.mPeriod = best;
            // (and kept for the path, unless one kept already has where it is now)
            bool known = false;
            for (const std::vector<std::array<s32, 2>>& track : world.mBatTracks)
            {
                for (const std::array<s32, 2>& p : track)
                {
                    known = known || (std::abs(p[0] - bat[0]) <= 2 && std::abs(p[1] - bat[1]) <= 2);
                }
            }
            if (best > 0 && !known)
            {
                std::vector<std::array<s32, 2>> track;
                for (s32 k = n - best; k < n; k++)
                {
                    track.push_back({lap.mSeen[static_cast<std::size_t>(k)][0], lap.mSeen[static_cast<std::size_t>(k)][1]});
                }
                world.mBatTracks.push_back(track);
            }
        }
        // (its round not known yet: on one known from before, by where it has been the last three frames)
        lap.mTrack = -1;
        if (lap.mPeriod == 0 && n >= 3)
        {
            for (std::size_t t = 0; t < world.mBatTracks.size() && lap.mTrack < 0; t++)
            {
                const std::vector<std::array<s32, 2>>& track = world.mBatTracks[t];
                const s32 size = static_cast<s32>(track.size());
                for (s32 j = 0; j < size && lap.mTrack < 0; j++)
                {
                    bool same = true;
                    for (s32 k = 0; k < 3 && same; k++)
                    {
                        const std::array<s32, 2>& p = track[static_cast<std::size_t>((j - k + size) % size)];
                        const std::array<s32, 3>& s = lap.mSeen[static_cast<std::size_t>(n - 1 - k)];
                        same = std::abs(p[0] - s[0]) <= 4 && std::abs(p[1] - s[1]) <= 4;
                    }
                    if (same)
                    {
                        lap.mTrack = static_cast<s32>(t);
                        lap.mTrackAt = j;
                    }
                }
            }
        }
    }
    world.mZBalls.clear();
    for (s32 i = 0; !isAe && i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eZBall)
        {
            AO::ZBall* ball = static_cast<AO::ZBall*>(pObj);
            World::ZBallAt at;
            at.mX = FP_GetExponent(ball->mXPos);
            at.mY = FP_GetExponent(ball->mYPos);
            at.mFrame = ball->GetAnimation().GetCurrentFrame();
            at.mCounter = static_cast<s32>(ball->GetAnimation().GetFrameChangeCounter());
            at.mDelay = static_cast<s32>(ball->GetAnimation().GetFrameDelay());
            at.mFrames = static_cast<s32>(ball->GetAnimation().mAnimRes.mJsonPtr->mFrames.size());
            at.mHalf = ball->GetSpriteScale() != FP_FromInteger(1);
            world.mZBalls.push_back(at);
        }
    }
    world.mParamites.clear();
    const std::vector<SlurgAt> slurgsBefore = world.mSlurgs;
    world.mSlurgs.clear();
    world.mFleechesAwake.clear();
    world.mFleechesAsleep.clear();
    world.mLocksIntact.clear();
    world.mGlukkons.clear();
    for (s32 i = 0; isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eGlukkon && pObj->mHealth > FP_FromInteger(0))
        {
            GlukkonAt glukkon;
            glukkon.mX = FP_GetExponent(pObj->mXPos);
            glukkon.mY = FP_GetExponent(pObj->mYPos);
            glukkon.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
            glukkon.mFacingLeft = pObj->GetAnimation().GetFlipX();
            glukkon.mPossessed = pObj == sControlledCharacter;
            glukkon.mMotion = pObj->VGetMotion(eMotionType::eCurrentMotion);
            glukkon.mSpawnSwitch = static_cast<const ::Glukkon*>(pObj)->SpawnSwitchId();
            glukkon.mOut = pObj->GetCanBePossessed();
            world.mGlukkons.push_back(glukkon);
        }
    }
    // A Brew machine with none left is as good as gone (Terminal 5's has two)
    for (s32 i = 0; isAe && i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eBrewMachine)
        {
            const s32 left = static_cast<BrewMachine*>(pObj)->GetRemainingBrewCount();
            const s32 x = FP_GetExponent(static_cast<BrewMachine*>(pObj)->mXPos);
            const s32 y = FP_GetExponent(static_cast<BrewMachine*>(pObj)->mYPos);
            for (Entity& e : world.mEntities)
            {
                if (e.mKind == EntityKind::eBrew && std::abs(e.CentreX() - x) <= 60 && std::abs(e.mY2 - y) <= 80)
                {
                    e.mState = left;
                    e.mGone = e.mGone || left <= 0;
                }
            }
        }
    }
    world.mCrawlers.clear();
    world.mCrawlerMine = false;
    // (AO: the claw's box, as it swings, about where the map has it: what is thrown comes back off it as off AE's orb)
    for (s32 i = 0; !isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eSecurityClaw)
        {
            const AO::SecurityClaw* pClaw = static_cast<const AO::SecurityClaw*>(pObj);
            const PSX_RECT rect = pObj->VGetBoundingRect();
            const s32 scale = pObj->GetSpriteScale() != FP_FromInteger(1) ? 2 : 1;
            const s32 about[4] = {(rect.x - FP_GetExponent(pClaw->mClawX)) * scale, (rect.y - FP_GetExponent(pClaw->mClawY)) * scale, (rect.w - FP_GetExponent(pClaw->mClawX)) * scale, (rect.h - FP_GetExponent(pClaw->mClawY)) * scale};
            if (about[0] < world.mClawBox[0] || about[1] < world.mClawBox[1] || about[2] > world.mClawBox[2] || about[3] > world.mClawBox[3])
            {
                world.mClawBox[0] = std::min(world.mClawBox[0], about[0]);
                world.mClawBox[1] = std::min(world.mClawBox[1], about[1]);
                world.mClawBox[2] = std::max(world.mClawBox[2], about[2]);
                world.mClawBox[3] = std::max(world.mClawBox[3], about[3]);
                LOG_INFO("bot: a security claw's box is %d,%d to %d,%d about it", world.mClawBox[0], world.mClawBox[1], world.mClawBox[2], world.mClawBox[3]);
            }
        }
    }
    for (s32 i = 0; isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eSecurityOrb && !world.mOrbBoxKnown)
        {
            const PSX_RECT rect = pObj->VGetBoundingRect();
            const s32 scale = pObj->GetSpriteScale() != FP_FromInteger(1) ? 2 : 1;
            world.mOrbBox[0] = (rect.x - FP_GetExponent(pObj->mXPos)) * scale;
            world.mOrbBox[1] = (rect.y - FP_GetExponent(pObj->mYPos)) * scale;
            world.mOrbBox[2] = (rect.w - FP_GetExponent(pObj->mXPos)) * scale;
            world.mOrbBox[3] = (rect.h - FP_GetExponent(pObj->mYPos)) * scale;
            world.mOrbBoxKnown = true;
            LOG_INFO("bot: a security orb's box is %d,%d to %d,%d about it", world.mOrbBox[0], world.mOrbBox[1], world.mOrbBox[2], world.mOrbBox[3]);
        }
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eCrawlingSlig && pObj->mHealth > FP_FromInteger(0))
        {
            if (pObj == sControlledCharacter)
            {
                world.mCrawlerMine = true;
                world.mCrawlerX = FP_GetExponent(pObj->mXPos);
                world.mCrawlerY = FP_GetExponent(pObj->mYPos);
                world.mCrawlerLeft = pObj->GetAnimation().GetFlipX();
                continue;
            }
            RockAt crawler;
            crawler.mX = FP_GetExponent(pObj->mXPos);
            crawler.mY = FP_GetExponent(pObj->mYPos);
            crawler.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
            crawler.mMotion = pObj->VGetMotion(eMotionType::eCurrentMotion);
            world.mCrawlers.push_back(crawler);
        }
    }
    for (s32 i = 0; isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eSlapLock && static_cast<const SlapLock*>(pObj)->Intact())
        {
            // (which of the path's it is: by where it stands, in the middle of its TLV on its lower edge)
            for (const Entity& e : world.mEntities)
            {
                if (e.mKind == EntityKind::eSlapLock && std::abs(e.CentreX() - FP_GetExponent(pObj->mXPos)) <= 2 && std::abs(e.mY2 - FP_GetExponent(pObj->mYPos)) <= 2)
                {
                    world.mLocksIntact.insert(e.mId);
                }
            }
            continue;
        }
        // Which of the path's Scrabs it is: by its TLV, since one that is chased off its floor is no longer where
        // the map put it
        u32 scrabId = 0;
        if (pObj && pObj->Type() == ReliveTypes::eScrab)
        {
            for (std::size_t k = 0; k < world.mEntities.size(); k++)
            {
                if (world.mEntities[k].mKind == EntityKind::eScrab && static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId == pObj->mBaseGameObjectTlvInfo)
                {
                    scrabId = world.mEntities[k].mId;
                }
            }
            // (one that lost a fight lies there a while before its TLV says it is gone)
            if (scrabId != 0 && pObj->mHealth <= FP_FromInteger(0))
            {
                world.mScrabsKilled.insert(scrabId);
            }
        }
        if (!pObj || pObj->GetDead() || pObj->mHealth <= FP_FromInteger(0))
        {
            continue;
        }
        RockAt at;
        at.mX = FP_GetExponent(pObj->mXPos);
        at.mY = FP_GetExponent(pObj->mYPos);
        at.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
        if (pObj->Type() == ReliveTypes::eScrab)
        {
            ScrabAt scrab;
            scrab.mId = scrabId;
            scrab.mX = at.mX;
            scrab.mY = at.mY;
            scrab.mHalf = at.mHalf;
            scrab.mPossessed = pObj->GetPossessed();
            scrab.mMotion = pObj->VGetMotion(eMotionType::eCurrentMotion);
            scrab.mFacesLeft = pObj->GetAnimation().GetFlipX();
            world.mScrabs.push_back(scrab);
        }
        else if (pObj->Type() == ReliveTypes::eParamite)
        {
            const ::Paramite* game = static_cast<const ::Paramite*>(pObj);
            ParamiteAt paramite;
            for (std::size_t k = 0; k < world.mEntities.size(); k++)
            {
                if (world.mEntities[k].mKind == EntityKind::eParamite && static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId == pObj->mBaseGameObjectTlvInfo)
                {
                    paramite.mId = world.mEntities[k].mId;
                }
            }
            paramite.mX = at.mX;
            paramite.mY = at.mY;
            paramite.mHalf = at.mHalf;
            paramite.mPossessed = pObj->GetPossessed();
            paramite.mMotion = pObj->VGetMotion(eMotionType::eCurrentMotion);
            paramite.mFacesLeft = pObj->GetAnimation().GetFlipX();
            paramite.mBrain = game->BrainIndex();
            paramite.mSub = game->BrainSubState();
            world.mParamites.push_back(paramite);
        }
        else if (pObj->Type() == ReliveTypes::eSlurg)
        {
            SlurgAt slurg;
            slurg.mX = at.mX;
            slurg.mY = at.mY;
            slurg.mHalf = at.mHalf;
            const PSX_RECT box = pObj->VGetBoundingRect();
            slurg.mX1 = box.x;
            slurg.mX2 = box.w;
            // Which way it goes: from where it was the frame before (it moves a pixel every other frame)
            for (const SlurgAt& was : slurgsBefore)
            {
                if (was.mHalf == slurg.mHalf && was.mY == slurg.mY && std::abs(was.mX - slurg.mX) <= 2)
                {
                    slurg.mDir = slurg.mX > was.mX ? 1 : (slurg.mX < was.mX ? -1 : was.mDir);
                    break;
                }
            }
            world.mSlurgs.push_back(slurg);
        }
        else if (pObj->Type() == ReliveTypes::eFleech)
        {
            // (Fleech.hpp: motion 0 is asleep on the floor, 17 asleep hanging by its tongue)
            const s16 motion = pObj->VGetMotion(eMotionType::eCurrentMotion);
            if (motion != 0 && motion != 17)
            {
                // (11 raises its head to the hoist, 12 climbs)
                at.mClimbing = motion == 11 || motion == 12;
                at.mChasing = isAe && static_cast<::Fleech*>(pObj)->IsChasingAbe();
                world.mFleechesAwake.push_back(at);
            }
            else
            {
                world.mFleechesAsleep.push_back(at);
            }
        }
    }
    // AO's Scrabs: where they are and which of the path's, as AE's above. mMotion is in AE's numbers for what is
    // asked of it (0 stands, 26 howls; AO's are 1 and 20), anything else 100 on from AO's own.
    for (s32 i = 0; !isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (!pObj || pObj->Type() != ReliveTypes::eScrab)
        {
            continue;
        }
        ScrabAt scrab;
        // (AO's Scrab keeps the TLV it came from in a field of its own)
        const Guid& tlvId = static_cast<const AO::Scrab*>(pObj)->field_134_tlvInfo;
        for (std::size_t k = 0; k < world.mEntities.size(); k++)
        {
            if (world.mEntities[k].mKind == EntityKind::eScrab && static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId == tlvId)
            {
                scrab.mId = world.mEntities[k].mId;
            }
        }
        if (scrab.mId != 0 && pObj->mHealth <= FP_FromInteger(0))
        {
            world.mScrabsKilled.insert(scrab.mId);
        }
        if (pObj->GetDead() || pObj->mHealth <= FP_FromInteger(0))
        {
            continue;
        }
        scrab.mX = FP_GetExponent(pObj->mXPos);
        scrab.mY = FP_GetExponent(pObj->mYPos);
        scrab.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
        scrab.mPossessed = pObj->GetPossessed();
        const s32 motion = pObj->VGetMotion(eMotionType::eCurrentMotion);
        scrab.mMotion = motion == static_cast<s32>(AO::eScrabMotions::Motion_1_Stand) ? 0 : motion == static_cast<s32>(AO::eScrabMotions::Motion_20_HowlBegin) ? 26 : 100 + motion;
        scrab.mFacesLeft = pObj->GetAnimation().GetFlipX();
        scrab.mFighting = static_cast<const AO::Scrab*>(pObj)->Fighting();
        scrab.mChasing = static_cast<const AO::Scrab*>(pObj)->Chasing();
        world.mScrabs.push_back(scrab);
    }

    // AO's Paramites, as AE's above. AO's brains are put in AE's numbers (AO's 0 patrol, 1 up its web, 2 stung by
    // bees, 3 dead, 4 after him, 5 after meat): 0, 3, 1, 1, 2, 5. Its sub states and motions are AO's own.
    for (s32 i = 0; !isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        // (one dead is gone, while it still lies there dying: its TLV is only marked when the object goes, a while after,
        // and till then it was taken for where the map puts it, at its floor's corner (World::ParamiteCornerSwitch).
        // paramonia_temple path 5: the Paramite of 465 crushed at 2477 by the rock of foot switch 8, and the plan was for
        // leading it off again.)
        if (pObj && pObj->Type() == ReliveTypes::eParamite && !pObj->GetDead() && pObj->mHealth <= FP_FromInteger(0))
        {
            for (std::size_t k = 0; k < world.mEntities.size(); k++)
            {
                if (world.mEntities[k].mKind == EntityKind::eParamite && static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId == static_cast<const AO::Paramite*>(pObj)->field_12C_tlvInfo)
                {
                    world.mEntities[k].mGone = true;
                }
            }
        }
        if (!pObj || pObj->Type() != ReliveTypes::eParamite || pObj->GetDead() || pObj->mHealth <= FP_FromInteger(0))
        {
            continue;
        }
        const AO::Paramite* game = static_cast<const AO::Paramite*>(pObj);
        ParamiteAt paramite;
        // (AO's Paramite keeps the TLV it came from in a field of its own)
        for (std::size_t k = 0; k < world.mEntities.size(); k++)
        {
            if (world.mEntities[k].mKind == EntityKind::eParamite && static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId == game->field_12C_tlvInfo)
            {
                paramite.mId = world.mEntities[k].mId;
            }
        }
        paramite.mX = FP_GetExponent(pObj->mXPos);
        paramite.mY = FP_GetExponent(pObj->mYPos);
        paramite.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
        paramite.mMotion = pObj->VGetMotion(eMotionType::eCurrentMotion);
        paramite.mFacesLeft = pObj->GetAnimation().GetFlipX();
        paramite.mBrain = game->mBrainState == &AO::Paramite::Brain_1_SurpriseWeb ? 3 : game->mBrainState == &AO::Paramite::Brain_2_Struggling || game->mBrainState == &AO::Paramite::Brain_3_Death ? 1 : game->mBrainState == &AO::Paramite::Brain_4_ChasingAbe ? 2 : game->mBrainState == &AO::Paramite::Brain_5_SpottedMeat ? 5 : 0;
        paramite.mSub = game->mBrainSubState;
        world.mParamites.push_back(paramite);
    }

    // Bird portals that are open: one can be gone into (both games' are an IBirdPortal)
    world.mPortalsOpen.clear();
    world.mPortalsIdle.clear();
    world.mAoPortalsIdle.clear();
    for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eBirdPortal)
        {
            IBirdPortal* pPortal = static_cast<IBirdPortal*>(pObj);
            // (and a Shrykull portal's, BirdPortal::IsScaredAway is the same for both: Bonewerkz' path 3, #12015 led to 1972,379
            // by the portal of 1980,380 for the chant, its doves flew off, and three hundred frames of chant opened nothing)
            if (isAe && pPortal->mState == PortalStates::IdlePortal_1 && (pPortal->mPortalType == relive::Path_BirdPortal::PortalType::eWorker || pPortal->mPortalType == relive::Path_BirdPortal::PortalType::eShrykull))
            {
                RockAt idle;
                idle.mX = FP_GetExponent(pPortal->mXPos);
                idle.mY = FP_GetExponent(pPortal->mHitY);
                // (its scale is the TLV's: IBirdPortal keeps its own out of reach)
                for (const Entity& e : world.mEntities)
                {
                    if (e.mKind == EntityKind::eBirdPortal && std::abs(e.CentreX() - idle.mX) <= 40 && std::abs(e.mY2 - idle.mY) <= 60)
                    {
                        idle.mHalf = e.mHalf;
                    }
                }
                world.mPortalsIdle.push_back(idle);
            }
            // (AO: every one there is that is not open, waiting or opening: one whose doves are scared away is dead and gone from
            // the list, BirdPortal::IdlePortal_1)
            if (!isAe && !pPortal->IsActivePortalState())
            {
                RockAt idle;
                idle.mX = FP_GetExponent(pPortal->mXPos);
                idle.mY = FP_GetExponent(pPortal->mHitY);
                world.mAoPortalsIdle.push_back(idle);
            }
            if (pPortal->IsActivePortalState())
            {
                RockAt at;
                at.mX = FP_GetExponent(pPortal->mXPos);
                at.mY = FP_GetExponent(pPortal->mYPos);
                world.mPortalsOpen.push_back(at);
            }
        }
    }

    world.mFlown = FlownAt();
    for (s32 i = 0; isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eFlyingSlig && pObj->mHealth > FP_FromInteger(0) && pObj->GetPossessed() && sControlledCharacter == pObj)
        {
            const auto* pFlier = static_cast<const FlyingSlig*>(pObj);
            world.mFlown.mLive = true;
            world.mFlown.mX100 = static_cast<s32>(static_cast<s64>(pFlier->field_294_nextXPos.fpValue) * 100 / 65536);
            world.mFlown.mY100 = static_cast<s32>(static_cast<s64>(pFlier->field_298_nextYPos.fpValue) * 100 / 65536);
            world.mFlown.mVelX100 = static_cast<s32>(static_cast<s64>(pObj->mVelX.fpValue) * 100 / 65536);
            world.mFlown.mVelY100 = static_cast<s32>(static_cast<s64>(pObj->mVelY.fpValue) * 100 / 65536);
            world.mFlown.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
            world.mFlown.mFacingLeft = pObj->GetAnimation().GetFlipX();
            world.mFlown.mCanThrow = pFlier->GrenadeReady();
            world.mFlown.mMotion = pObj->VGetMotion(eMotionType::eCurrentMotion);
            const PSX_RECT box = pObj->VGetBoundingRect();
            // (from the point the bot has for it, where it is going: it is drawn some 20 under that)
            const s32 px = world.mFlown.mX100 / 100;
            const s32 py = world.mFlown.mY100 / 100;
            world.mFlown.mBoxLeft = px - box.x;
            world.mFlown.mBoxRight = box.w - px;
            world.mFlown.mBoxOver = py - box.y;
            world.mFlown.mBoxUnder = box.h - py;
        }
    }

    world.mFliers.clear();
    for (s32 i = 0; isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eFlyingSlig && pObj->mHealth > FP_FromInteger(0) && !pObj->GetPossessed())
        {
            FlierAt flier;
            flier.mX = FP_GetExponent(pObj->mXPos);
            flier.mY = FP_GetExponent(pObj->mYPos);
            flier.mVelX = pObj->mVelX.fpValue / 256;
            flier.mVelY = pObj->mVelY.fpValue / 256;
            flier.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
            flier.mFacingLeft = pObj->GetAnimation().GetFlipX();
            {
                auto* pFly = const_cast<FlyingSlig*>(static_cast<const FlyingSlig*>(pObj));
                flier.mBrain = static_cast<FlierBrain>(pFly->BrainKind());
                flier.mForward = pFly->GoesForward();
                flier.mTopSpeed = std::max<s32>(1, FP_GetExponent(pFly->field_2A8_max_x_speed));
                flier.mTimerLeft = std::max(0, pFly->TimerFrame() - static_cast<s32>(sGnFrame));
            }
            for (std::size_t k = 0; k < world.mEntities.size() && k < world.mTlvs.size(); k++)
            {
                if (world.mEntities[k].mKind == EntityKind::eFlier && world.mTlvs[k] && static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId == pObj->mBaseGameObjectTlvInfo)
                {
                    flier.mEntity = world.mEntities[k].mId;
                }
            }
            world.mFliers.push_back(flier);
        }
    }

    for (s32 i = 0; isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (!pObj || pObj->GetDead() || pObj->Type() != ReliveTypes::eMineCar)
        {
            continue;
        }
        for (Entity& e : world.mEntities)
        {
            if (e.mKind == EntityKind::eMineCar)
            {
                e.mLive = true;
                e.mLiveX = FP_GetExponent(pObj->mXPos);
                e.mLiveY = FP_GetExponent(pObj->mYPos);
                e.mState = sControlledCharacter == pObj ? 1 : 0;
            }
        }
    }

    // (AE: where each Greeter is, which way it goes and whether it is after him: GoToTask::GreeterLanding)
    for (s32 i = 0; isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (!pObj || pObj->GetDead() || pObj->Type() != ReliveTypes::eGreeter)
        {
            continue;
        }
        for (std::size_t k = 0; k < world.mEntities.size() && k < world.mTlvs.size(); k++)
        {
            Entity& e = world.mEntities[k];
            const Greeter* greeter = static_cast<const Greeter*>(pObj);
            if (e.mKind == EntityKind::eGreeter && world.mTlvs[k] && static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId == greeter->TlvId())
            {
                e.mLive = true;
                e.mLiveX = FP_GetExponent(pObj->mXPos);
                e.mLiveY = FP_GetExponent(pObj->mYPos);
                // (it goes right with its picture flipped: Greeter::VUpdate's mVelX)
                e.mLiveFacingLeft = !pObj->GetAnimation().GetFlipX();
                e.mState = static_cast<s32>(greeter->mBrainState);
                e.mSpeakIn = std::max(0, greeter->SpeakTimer() - static_cast<s32>(sGnFrame));
            }
        }
    }

    world.mRocks = isAe ? (gAbe ? gAbe->mBaseThrowableCount : 0) : (AO::gAbe ? AO::gAbe->field_19C_throwable_count : 0);
    world.mAbeX = isAe ? (gAbe ? FP_GetExponent(gAbe->mXPos) : 0) : (AO::gAbe ? FP_GetExponent(AO::gAbe->mXPos) : 0);
    world.mAbeY = isAe ? (gAbe ? FP_GetExponent(gAbe->mYPos) : 0) : (AO::gAbe ? FP_GetExponent(AO::gAbe->mYPos) : 0);
    world.mRealRocks = map.mThrowable == PathThrowable::eRock;
    world.mThrowablesOut = !isAe && gThrowableArray ? std::max(0, gThrowableArray->mCount - world.mRocks) : 0;
    world.mAeThrowablesOut = isAe && gThrowableArray ? std::max(0, gThrowableArray->mCount - world.mRocks) : 0;
    // (from a frame none was out; a rewind back past it starts it again)
    if (world.mAeThrowablesOut == 0 || world.mAeOutSince < 0 || world.mAeOutSince > static_cast<s32>(sGnFrame))
    {
        world.mAeOutSince = static_cast<s32>(sGnFrame);
    }
    world.mAeOutFor = static_cast<s32>(sGnFrame) - world.mAeOutSince;
    world.mLooseRocks.clear();
    for (s32 i = 0; !isAe && i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eRock && static_cast<const AO::Rock*>(pObj)->mState == AO::Rock::RockStates::eOnGround_3)
        {
            const AO::Rock* pRock = static_cast<const AO::Rock*>(pObj);
            RockAt rock;
            rock.mX = FP_GetExponent(pRock->mXPos);
            rock.mY = FP_GetExponent(pRock->mYPos);
            rock.mHalf = pRock->GetSpriteScale() != FP_FromInteger(1);
            world.mLooseRocks.push_back(rock);
        }
    }
    world.mRocksDown.clear();
    world.mRocksFlying.clear();
    world.mBones.clear();
    world.mFallers.clear();
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eRockSpawner)
        {
            RockAt faller;
            faller.mX = FP_GetExponent(pObj->mXPos);
            faller.mY = FP_GetExponent(pObj->mYPos);
            faller.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
            faller.mBoxX1 = pObj->VGetBoundingRect().x;
            faller.mBoxX2 = pObj->VGetBoundingRect().w;
            // (both games' FallingItem.cpp: it waits for its switch, then its interval, then falls, and starts over; AE's
            // switch 0 is none, AO's is read as any other)
            if (isAe)
            {
                FallerTiming(*static_cast<const ::FallingItem*>(pObj), false, faller);
            }
            else
            {
                FallerTiming(*static_cast<const AO::FallingItem*>(pObj), true, faller);
            }
            world.mFallers.push_back(faller);
        }
        if (pObj && !pObj->GetDead() && isAe && pObj->Type() == ReliveTypes::eBone && pObj->GetAnimation().GetRender())
        {
            RockAt bone;
            bone.mX = FP_GetExponent(pObj->mXPos);
            bone.mY = FP_GetExponent(pObj->mYPos);
            bone.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
            bone.mShown = map.Is_Point_In_Current_Camera(pObj->mCurrentLevel, pObj->mCurrentPath, pObj->mXPos, pObj->mYPos, 0) != 0;
            world.mBones.push_back(bone);
        }
        if (pObj && !pObj->GetDead() && (pObj->Type() == ReliveTypes::eGrenade || pObj->Type() == ReliveTypes::eRock || pObj->Type() == ReliveTypes::eMeat || (isAe && pObj->Type() == ReliveTypes::eBone)))
        {
            RockAt rock;
            rock.mX = FP_GetExponent(pObj->mXPos);
            rock.mY = FP_GetExponent(pObj->mYPos);
            rock.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
            // (one that has come to rest can be picked up)
            if (pObj->Type() == ReliveTypes::eGrenade && !world.mGrenadeBoxSeen && !pObj->GetInteractive() && pObj->GetAnimation().GetRender())
            {
                const PSX_RECT rect = pObj->VGetBoundingRect();
                world.mGrenadeBoxSeen = true;
                LOG_INFO("bot: a grenade's box is %d,%d to %d,%d about it", rect.x - rock.mX, rect.y - rock.mY, rect.w - rock.mX, rect.h - rock.mY);
            }
            if (pObj->GetInteractive())
            {
                world.mRocksDown.push_back(rock);
            }
            else if (pObj->GetAnimation().GetRender() && (pObj->mVelX != FP_FromInteger(0) || pObj->mVelY != FP_FromInteger(0)))
            {
                world.mRocksFlying.push_back(rock);
            }
        }
    }

    world.mUxbs.clear();
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eUXB)
        {
            UxbAt uxb;
            uxb.mX = FP_GetExponent(pObj->mXPos);
            uxb.mY = FP_GetExponent(pObj->mYPos);
            uxb.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
            uxb.mGreen = isAe ? static_cast<const ::UXB*>(pObj)->IsGreen() : static_cast<const AO::UXB*>(pObj)->IsGreen();
            uxb.mOff = isAe ? static_cast<const ::UXB*>(pObj)->IsOff() : static_cast<const AO::UXB*>(pObj)->IsOff();
            world.mUxbs.push_back(uxb);
            // (and the one of the map it is: as it is now, not as its TLV last had it)
            for (Entity& e : world.mEntities)
            {
                if (e.mKind == EntityKind::eUxb && e.mHalf == uxb.mHalf && uxb.mX >= e.mX1 - 6 && uxb.mX <= e.mX2 + 6 && uxb.mY >= e.mY1 - 10 && uxb.mY <= e.mY2 + 10)
                {
                    e.mGone = uxb.mOff;
                }
            }
        }
    }

    // Slig locks: what each that is about is doing
    for (Entity& e : world.mEntities)
    {
        if (e.mKind == EntityKind::eSligLock)
        {
            e.mState = 0;
        }
    }
    for (s32 i = 0; isAe && i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        const ::SecurityDoor* pLock = pObj && !pObj->GetDead() ? dynamic_cast<const ::SecurityDoor*>(pObj) : nullptr;
        if (!pLock)
        {
            continue;
        }
        const s32 x = FP_GetExponent(pLock->mXPos);
        const s32 y = FP_GetExponent(pLock->mYPos);
        for (Entity& e : world.mEntities)
        {
            if (e.mKind != EntityKind::eSligLock || x < e.mX1 || x > e.mX2 || y < e.mY1 || y > e.mY2)
            {
                continue;
            }
            e.mLive = true;
            switch (pLock->State())
            {
                case SecurityDoorStates::eInactive_0: e.mState = 0; break;
                case SecurityDoorStates::eSayingHi_2:
                case SecurityDoorStates::eListeningForHi_3: e.mState = 1; break;
                case SecurityDoorStates::eWaitingToSayPassword_4:
                case SecurityDoorStates::ePreparingToSayPassword_5:
                case SecurityDoorStates::eSayingPassword_6:
                case SecurityDoorStates::ePausing_7: e.mState = 2; break;
                case SecurityDoorStates::eListeningForPassword_9:
                case SecurityDoorStates::eCheckingIfPasswordMatches_10: e.mState = 3; break;
                case SecurityDoorStates::eSuccess_11:
                case SecurityDoorStates::eSuccessChime_1: e.mState = 4; break;
                case SecurityDoorStates::eFailure_12:
                case SecurityDoorStates::eLaughAtFailure_13: e.mState = 5; break;
            }
        }
    }
    // (AO's, with fewer states: the success chime is its last, and no failure but the laugh. Zulag 2's start.)
    for (s32 i = 0; !isAe && i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        // (its type is left eNone, AO's constructor: found by its class)
        const AO::SecurityDoor* pLock = pObj && !pObj->GetDead() ? dynamic_cast<const AO::SecurityDoor*>(pObj) : nullptr;
        if (!pLock)
        {
            continue;
        }
        // (by its TLV: it is drawn at the map's xpos/ypos, over its box, Zulag 2's at 448,764 for the box of 406..506,789)
        for (std::size_t k = 0; k < world.mEntities.size(); k++)
        {
            Entity& e = world.mEntities[k];
            if (e.mKind != EntityKind::eSligLock || pLock->mTlvId != static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId)
            {
                continue;
            }
            e.mLive = true;
            switch (pLock->mState)
            {
                case AO::SecurityDoorStates::eInactive_0: e.mState = 0; break;
                case AO::SecurityDoorStates::eSayingHi_2:
                case AO::SecurityDoorStates::eListeningForHi_3: e.mState = 1; break;
                case AO::SecurityDoorStates::eWaitingToSayPassword_4:
                case AO::SecurityDoorStates::ePreparingToSayPassword_5:
                case AO::SecurityDoorStates::eSayingPassword_6:
                case AO::SecurityDoorStates::ePausing_7: e.mState = 2; break;
                case AO::SecurityDoorStates::eListeningForPassword_8:
                case AO::SecurityDoorStates::eCheckingIfPasswordMatches_9: e.mState = 3; break;
                case AO::SecurityDoorStates::eSuccessChime_1: e.mState = 4; break;
                case AO::SecurityDoorStates::eLaughAtFailure_10: e.mState = 5; break;
            }
        }
    }

    world.mBeams.clear();
    for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        ::MotionDetector* pDetector = isAe && pObj && !pObj->GetDead() ? dynamic_cast<::MotionDetector*>(pObj) : nullptr;
        AO::MotionDetector* pAoDetector = !isAe && pObj && !pObj->GetDead() ? dynamic_cast<AO::MotionDetector*>(pObj) : nullptr;
        PSX_RECT laser = {};
        BeamAt beam;
        // (AO's has no greeter to go along with)
        const bool on = pDetector ? pDetector->BeamNow(laser, beam.mMinX, beam.mMaxX, beam.mVel256, beam.mPause, beam.mDrift256) : pAoDetector && pAoDetector->BeamNow(laser, beam.mMinX, beam.mMaxX, beam.mVel256, beam.mPause);
        if (on)
        {
            const BaseAnimatedWithPhysicsGameObject* pBody = pDetector ? static_cast<const BaseAnimatedWithPhysicsGameObject*>(pDetector) : pAoDetector;
            beam.mX1 = laser.x;
            beam.mY1 = laser.y;
            beam.mX2 = laser.w;
            beam.mY2 = laser.h;
            beam.mHalf = pBody->GetSpriteScale() != FP_FromInteger(1);
            beam.mEndPause = (pDetector ? ::MotionDetector::kEndPause : AO::MotionDetector::kEndPause) + 1;
            world.mBeams.push_back(beam);
        }
    }

    world.mBombs.clear();
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        // (AO's is of the type eTimedMine, and only one that goes is a flying mine: the others wait for a switch)
        if (!pObj || pObj->GetDead() || pObj->mHealth <= FP_FromInteger(0) || pObj->Type() != (isAe ? ReliveTypes::eTimedMine_or_MovingBomb : ReliveTypes::eTimedMine))
        {
            continue;
        }
        // (a timed mine has the same type)
        const ::MovingBomb* pBomb = isAe ? dynamic_cast<::MovingBomb*>(pObj) : nullptr;
        const AO::MovingBomb* pAoBomb = isAe ? nullptr : dynamic_cast<AO::MovingBomb*>(pObj);
        // (AO: one that is there is not gone, whatever its TLV says: put back by a save from before a grenade got it, its
        // TLV stays deleted. Zulag 3's Door #2, path 5: back to f=18521 from after the mine of 533,699 was blown up, it was
        // taken for gone, and the run-jump past it planned and died at 18 times.)
        for (std::size_t k = 0; pAoBomb && pAoBomb->mState != AO::MovingBomb::States::eBlowingUp_6 && pAoBomb->mState != AO::MovingBomb::States::eKillMovingBomb_7 && k < world.mEntities.size(); k++)
        {
            if (world.mEntities[k].mKind == EntityKind::eMovingBomb && k < world.mTlvs.size() && static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId == pAoBomb->mTlvId)
            {
                world.mEntities[k].mGone = false;
            }
        }
        // (nor one that waits with no speed to start at: a hazard where it is, Domain. One with a speed to start at is a
        // flying mine that is still for now, there in the way of what goes past it: Scrabania's path 7, the one of 52 in
        // the gap at 5607,1740, which a running jump over the gap went into.)
        if (!pBomb && (!pAoBomb || (!SwitchStates_Get(pAoBomb->mStartMovingSwitchId) && pAoBomb->mVelX <= FP_FromInteger(0))))
        {
            continue;
        }
        BombCycle::Seen bomb;
        bomb.mId = pBomb ? pBomb->TlvId().GetTlvInfo().tlvOffset : pAoBomb->mTlvId.GetTlvInfo().tlvOffset;
        bomb.mX = pObj->mXPos.fpValue / 256;
        bomb.mY = pObj->mYPos.fpValue / 256;
        const PSX_RECT box = pObj->VGetBoundingRect();
        bomb.mLeft = box.x - FP_GetExponent(pObj->mXPos);
        bomb.mTop = box.y - FP_GetExponent(pObj->mYPos);
        bomb.mRight = box.w - FP_GetExponent(pObj->mXPos);
        bomb.mBottom = box.h - FP_GetExponent(pObj->mYPos);
        bomb.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
        // (how long it waits yet at the stopper it is stopped at: Scrabania's path 9, the mine of the room of the ring
        // Mudokon, which goes from stopper to stopper and waits at each between 30 and 60 frames)
        if (pAoBomb && pAoBomb->mState == AO::MovingBomb::States::eWaitABit_4)
        {
            bomb.mWaitLeft = std::max(0, pAoBomb->mTimer - static_cast<s32>(sGnFrame));
        }
        world.mBombs.push_back(bomb);
    }

    world.mSweeps.clear();
    for (s32 i = 0; isAe && i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (!pObj || pObj->GetDead() || pObj->Type() != ReliveTypes::eDrill)
        {
            continue;
        }
        ::Drill* pDrill = static_cast<::Drill*>(pObj);
        SweepAt sweep;
        for (std::size_t k = 0; k < world.mEntities.size(); k++)
        {
            if (world.mEntities[k].mKind == EntityKind::eDrill && pDrill->TlvId() == static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId)
            {
                sweep.mId = world.mEntities[k].mId;
                world.mEntities[k].mLive = true;
            }
        }
        const PSX_RECT rect = pDrill->KillRect();
        sweep.mX1 = rect.x;
        sweep.mY1 = rect.y;
        sweep.mX2 = rect.w;
        sweep.mY2 = rect.h;
        sweep.mHalf = pDrill->GetSpriteScale() != FP_FromInteger(1);
        sweep.mVertical = pDrill->Direction() == relive::Path_Drill::DrillDirection::eDown;
        sweep.mSign = pDrill->Direction() == relive::Path_Drill::DrillDirection::eRight ? 1 : -1;
        sweep.mOffset = pDrill->Offset().fpValue / 256;
        sweep.mTravel = pDrill->Travel() * 256;
        sweep.mSpeed = pDrill->StrokeSpeed().fpValue / 256;
        sweep.mPhase = pDrill->GetStroke() == ::Drill::Stroke::eParked ? 0 : (pDrill->GetStroke() == ::Drill::Stroke::eOut ? 1 : 2);
        sweep.mPause = pDrill->PauseLeft();
        sweep.mRest = pDrill->RestAfter();
        sweep.mWillStart = pDrill->WillStart();
        world.mSweeps.push_back(sweep);
    }
    // AO's meat saws, as sweeps that go down and back up: those that go by themselves too, which the map's features
    // don't have. The Rupture Farms return's path 18, the two saws of 6479 and 6681 on the way to the lever of 8755:
    // walked into, six times.
    for (s32 i = 0; !isAe && i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (!pObj || pObj->GetDead() || pObj->Type() != ReliveTypes::eMeatSaw)
        {
            continue;
        }
        AO::MeatSaw* pSaw = static_cast<AO::MeatSaw*>(pObj);
        const AO::MeatSaw::BotView v = pSaw->ForBot();
        SweepAt sweep;
        for (std::size_t k = 0; k < world.mEntities.size(); k++)
        {
            if (world.mEntities[k].mKind == EntityKind::eDrill && v.mTlvId == static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId)
            {
                sweep.mId = world.mEntities[k].mId;
                world.mEntities[k].mLive = true;
                // (the switch value it stops at, as the saw has it: BuildEntities' guess from its TLV)
                if (v.mStopValue >= 0 && world.mEntities[k].mInputs[0] == 1)
                {
                    world.mEntities[k].mInputs[1] = v.mStopValue;
                }
            }
        }
        sweep.mX1 = v.mRect.x;
        sweep.mY1 = v.mRect.y;
        sweep.mX2 = v.mRect.w;
        sweep.mY2 = v.mRect.h;
        sweep.mHalf = pSaw->GetSpriteScale() != FP_FromInteger(1);
        sweep.mVertical = true;
        // (the offset is how far it is from all the way down: it shrinks as it goes down, and the box goes down)
        sweep.mSign = -1;
        sweep.mTravel = v.mTravel * 256;
        sweep.mOffset = std::max(0, v.mTravel - v.mDown) * 256;
        sweep.mSpeed = v.mSpeed * 256;
        sweep.mPhase = v.mPhase;
        sweep.mPause = v.mPauseLeft;
        sweep.mRest = v.mRest;
        sweep.mWillStart = v.mWillStart;
        sweep.mNextSpeed = v.mNextSpeed * 256;
        sweep.mNextRest = v.mNextRest;
        sweep.mNextWillStart = v.mNextWillStart ? 1 : 0;
        sweep.mByMiddle = true;
        sweep.mFlipSwitch = v.mFlipSwitch;
        sweep.mFlipValue = v.mFlipValue;
        sweep.mFlipRest = v.mFlipRest;
        world.mSweeps.push_back(sweep);
    }
    // Trap doors that take turns for good (TrapCycle), as sweeps of the floor they are while open: the game's doors run on
    // ahead together, a switch at a time, with the zones that set that switch (as he is in them now or not)
    if (!isAe)
    {
        std::map<s32, std::vector<std::pair<std::size_t, ::TrapDoor::BotView>>> bySwitch;
        for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
        {
            BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
            if (!pObj || pObj->GetDead() || pObj->Type() != ReliveTypes::eTrapDoor)
            {
                continue;
            }
            const ::TrapDoor::BotView v = static_cast<::TrapDoor*>(pObj)->ForBot();
            for (std::size_t k = 0; k < world.mEntities.size(); k++)
            {
                if (world.mEntities[k].mKind == EntityKind::eDrill && static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mTlvType == ReliveTypes::eTrapDoor &&
                    v.mTlvId == static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId)
                {
                    bySwitch[v.mSwitchId].push_back({k, v});
                }
            }
        }
        const FP abeX = sControlledCharacter ? sControlledCharacter->mXPos : FP_FromInteger(-100000);
        const FP abeY = sControlledCharacter ? sControlledCharacter->mYPos : FP_FromInteger(-100000);
        for (const auto& sw : bySwitch)
        {
            TrapCycle cycle;
            cycle.mSwitchValue = SwitchStates_Get(static_cast<s16>(sw.first)) != 0 ? 1 : 0;
            for (const auto& d : sw.second)
            {
                TrapCycle::Door door;
                door.mStartOpen = d.second.mOpensAt == 0;
                door.mSelfClosing = d.second.mSelfClosing;
                door.mState = d.second.mState == TrapDoorState::eClosed ? TrapCycle::State::eShut : d.second.mState == TrapDoorState::eOpening ? TrapCycle::State::eOpening : d.second.mState == TrapDoorState::eOpen ? TrapCycle::State::eOpen : TrapCycle::State::eShutting;
                door.mLeft = door.mState == TrapCycle::State::eOpen ? d.second.mOpenLeft : d.second.mAnimLeft;
                cycle.mDoors.push_back(door);
            }
            // (the zones that set it: he is in them or not, as he is now)
            bool in = false;
            for (auto& cam : pPath->GetCameras())
            {
                if (!cam)
                {
                    continue;
                }
                for (auto& upTlv : cam->mTlvs.mTlvs)
                {
                    const relive::Path_TLV& tlv = *upTlv;
                    if (tlv.mTlvType != ReliveTypes::eInvisibleSwitch || static_cast<const relive::Path_InvisibleSwitch&>(tlv).mSwitchId != sw.first ||
                        static_cast<const relive::Path_InvisibleSwitch&>(tlv).mAction != relive::reliveSwitchOp::eSetTrue)
                    {
                        continue;
                    }
                    TrapCycle::Zone zone;
                    zone.mDelay = static_cast<const relive::Path_InvisibleSwitch&>(tlv).mActivationDelay;
                    cycle.mZones.push_back(zone);
                    // (or a cell from it: on his way in. The Rupture Farms' path 20, the tunnel's zone from 1270, he waits at 1264.)
                    in = in || (abeX >= FP_FromInteger(tlv.mTopLeftX - 25) && abeX <= FP_FromInteger(tlv.mBottomRightX + 25) && abeY >= FP_FromInteger(tlv.mTopLeftY) && abeY <= FP_FromInteger(tlv.mBottomRightY));
                }
            }
            const std::vector<std::vector<u8>> shut = cycle.ShutAhead(TrapCycle::kAhead, in);
            for (std::size_t i = 0; i < sw.second.size(); i++)
            {
                Entity& e = world.mEntities[sw.second[i].first];
                e.mLive = true;
                SweepAt sweep;
                sweep.mId = e.mId;
                sweep.mX1 = e.mX1;
                sweep.mY1 = e.mY1;
                sweep.mX2 = e.mX2;
                sweep.mY2 = e.mY2;
                sweep.mHalf = e.mHalf;
                sweep.mVertical = true;
                sweep.mPhase = 1;
                sweep.mByMiddle = true;
                sweep.mShutAt = shut[i];
                world.mSweeps.push_back(sweep);
            }
        }
    }

    world.mSlogs.clear();
    // The switch that where Abe stands is about to set (an invisible switch sets its own a few frames after he
    // is in it): a Slog that this sets on him is as good as awake
    s32 soonOn = -1;
    if (isAe && gAbe)
    {
        const s16 ax = static_cast<s16>(FP_GetExponent(gAbe->mXPos));
        const s16 ay = static_cast<s16>(FP_GetExponent(gAbe->mYPos));
        if (relive::Path_TLV* pTlv = map.VTLV_Get_At_Of_Type(ax, ay, ax, ay, ReliveTypes::eInvisibleSwitch).GetTlv())
        {
            soonOn = static_cast<relive::Path_InvisibleSwitch*>(pTlv)->mSwitchId;
        }
    }
    world.mSoonOn = soonOn;
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eSlog && pObj->mHealth > FP_FromInteger(0))
        {
            SlogAt slog;
            slog.mX = FP_GetExponent(pObj->mXPos);
            slog.mY = FP_GetExponent(pObj->mYPos);
            // Motion_15_Sleeping in AE, Motion_16_Sleeping in AO
            slog.mAsleep = pObj->VGetMotion(eMotionType::eCurrentMotion) == (isAe ? 15 : 16);
            slog.mFacesLeft = pObj->GetAnimation().GetFlipX();
            slog.mMotion = pObj->VGetMotion(eMotionType::eCurrentMotion);
            slog.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
            const s32 anger = isAe ? static_cast<::Slog*>(pObj)->AngerSwitchId() : 0;
            slog.mWaking = slog.mAsleep && anger > 1 && (SwitchStates_Get(anger) != 0 || anger == soonOn);
            slog.mChasing = isAe ? static_cast<::Slog*>(pObj)->ChasingAbe() : static_cast<AO::Slog*>(pObj)->ChasingAbe();
            world.mSlogs.push_back(slog);
            // (and its entity, the one of its TLV: there, and after him or not)
            for (std::size_t k = 0; k < world.mEntities.size(); k++)
            {
                Entity& e = world.mEntities[k];
                if (e.mKind == EntityKind::eSlog && static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId == pObj->mBaseGameObjectTlvInfo)
                {
                    e.mLive = true;
                    e.mState = slog.mChasing ? 1 : 0;
                }
            }
        }
    }

    // AO's sentries, and what to say to them (Abe.cpp: speak 6 a high whistle, 5 a low one, 7 a fart, 8 a laugh)
    world.mSentries.clear();
    for (s32 i = 0; !isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (!pObj || pObj->GetDead() || pObj->Type() != ReliveTypes::SlingMud)
        {
            continue;
        }
        const AO::SlingMudokon* pSentry = static_cast<const AO::SlingMudokon*>(pObj);
        World::SentryAt sentry;
        sentry.mX = FP_GetExponent(pObj->mXPos);
        sentry.mY = FP_GetExponent(pObj->mYPos);
        sentry.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
        sentry.mListens = pSentry->ListensForCode();
        for (AO::GameSpeakEvents word : pSentry->Code())
        {
            sentry.mSay.push_back(word == AO::GameSpeakEvents::eAbe_WhistleHigh ? Btn::eSpeak6 : word == AO::GameSpeakEvents::eAbe_WhistleLow ? Btn::eSpeak5 : word == AO::GameSpeakEvents::eAbe_Fart ? Btn::eSpeak7 : Btn::eSpeak8);
        }
        world.mSentries.push_back(sentry);
    }

    // AO's honey sacks: one that lies well under where it hung has been knocked down (HoneySack's eFallOnGround_2 on)
    for (s32 i = 0; !isAe && i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (!pObj || pObj->GetDead() || pObj->Type() != ReliveTypes::eHoneySack)
        {
            continue;
        }
        const BaseAnimatedWithPhysicsGameObject* pSack = static_cast<const BaseAnimatedWithPhysicsGameObject*>(pObj);
        for (Entity& e : world.mEntities)
        {
            if (e.mKind == EntityKind::eHoneySack && std::abs(FP_GetExponent(pSack->mXPos) - e.mX1) <= 30 && FP_GetExponent(pSack->mYPos) > e.mY1 + 30)
            {
                e.mGone = true;
            }
        }
    }

    world.mBeesAfter.clear();
    for (s32 i = 0; !isAe && AO::gAbe && i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (!pObj || pObj->GetDead() || pObj->Type() != ReliveTypes::eBeeSwarm)
        {
            continue;
        }
        const AO::BeeSwarm* pSwarm = static_cast<const AO::BeeSwarm*>(pObj);
        if (pSwarm->mSwarmState == AO::BeeSwarm::BeeSwarmStates::eAttackChase_1 && pSwarm->mChaseTarget == AO::gAbe->mBaseGameObjectId)
        {
            RockAt bees;
            bees.mX = FP_GetExponent(pSwarm->mXPos);
            bees.mY = FP_GetExponent(pSwarm->mYPos);
            world.mBeesAfter.push_back(bees);
        }
    }

    // AO's Elum, or the bell that brings it
    world.mMount = World::MountAt();
    if (!isAe && AO::gElum && !AO::gElum->GetDead())
    {
        AO::Elum* pElum = AO::gElum;
        world.mMount.mLive = pElum->mHealth > FP_FromInteger(0);
        world.mMount.mX = FP_GetExponent(pElum->mXPos);
        world.mMount.mY = FP_GetExponent(pElum->mYPos);
        world.mMount.mLevel = static_cast<s32>(pElum->mCurrentLevel);
        world.mMount.mPath = pElum->mCurrentPath;
        world.mMount.mFacingLeft = pElum->GetAnimation().GetFlipX();
        world.mMount.mRidden = sControlledCharacter == pElum;
        // (Abe::TryMountElum: stood still, not after honey (brain 1), not fighting off bees)
        world.mMount.mReady = pElum->mCurrentMotion == AO::eElumMotions::Motion_1_Idle && pElum->mBrainIdx != 1 && !pElum->mStrugglingWithBees;
        world.mMount.mStaying = pElum->mDontFollowAbe == 1;
        world.mMount.mMotion = static_cast<s32>(pElum->mCurrentMotion);
        world.mMount.mEating = pElum->mBrainIdx == 1 && !pElum->mStrugglingWithBees;
    }
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind == EntityKind::eMountBell && e.mSwitch > 1 && e.mSwitch < 256)
        {
            // (with the beast here its bell has done what it is for: its switch, which the hammer puts back as it rings,
            // is taken for on. Scrabania's path 1: the pull ring of 10 was pulled again and again.)
            if (world.mMount.mLive)
            {
                world.mSwitches[e.mSwitch] = 1;
            }
            else
            {
                world.mMount.mSwitch = e.mSwitch;
            }
        }
    }

    // AO's moving bombs, where they are now
    world.mMovingBombs.clear();
    for (s32 i = 0; !isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        // (AO's moving bomb is of the type eTimedMine: MovingBomb.cpp)
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eTimedMine)
        {
            RockAt bomb;
            bomb.mX = FP_GetExponent(pObj->mXPos);
            bomb.mY = FP_GetExponent(pObj->mYPos);
            bomb.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
            world.mMovingBombs.push_back(bomb);
        }
    }

    // AE's, the same way (MovingBomb.cpp: eTimedMine_or_MovingBomb)
    world.mAeMovingBombs.clear();
    for (s32 i = 0; isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eTimedMine_or_MovingBomb && pObj->mHealth > FP_FromInteger(0))
        {
            RockAt bomb;
            bomb.mX = FP_GetExponent(pObj->mXPos);
            bomb.mY = FP_GetExponent(pObj->mYPos);
            bomb.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
            world.mAeMovingBombs.push_back(bomb);
        }
    }

    // AO's ring Mudokons, and the ring's power
    world.mListeners.clear();
    world.mRing = !isAe && AO::gAbe && AO::gAbe->mRingPulseTimer > static_cast<s32>(sGnFrame) && AO::gAbe->mHaveShrykull == 0;
    for (s32 i = 0; !isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (!pObj || pObj->GetDead() || pObj->Type() != ReliveTypes::eRingOrLiftMud)
        {
            continue;
        }
        const AO::Mudokon* pMud = static_cast<const AO::Mudokon*>(pObj);
        World::ListenerAt at;
        at.mX = FP_GetExponent(pObj->mXPos);
        at.mY = FP_GetExponent(pObj->mYPos);
        at.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
        at.mFacingLeft = pObj->GetAnimation().GetFlipX();
        at.mWantsHello = pMud->WantsHello();
        at.mListens = pMud->ListensForCode();
        for (const AO::GameSpeakEvents word : pMud->Code())
        {
            at.mSay.push_back(word == AO::GameSpeakEvents::eAbe_WhistleHigh ? Btn::eSpeak6 : word == AO::GameSpeakEvents::eAbe_WhistleLow ? Btn::eSpeak5 : word == AO::GameSpeakEvents::eAbe_Fart ? Btn::eSpeak7 : Btn::eSpeak8);
        }
        world.mListeners.push_back(at);
    }

    // AO's bells, and the buttons that ring each note (ChimeLock.cpp, taken over: left the big bell, up the middle,
    // right the small one)
    world.mChimes.clear();
    for (s32 i = 0; !isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (!pObj || pObj->GetDead() || pObj->Type() != ReliveTypes::eChimeLock)
        {
            continue;
        }
        const AO::ChimeLock* pLock = static_cast<const AO::ChimeLock*>(pObj);
        World::ChimeAt chime;
        chime.mX = FP_GetExponent(pObj->mXPos);
        chime.mY = FP_GetExponent(pObj->mYPos);
        chime.mKnowsSong = pLock->KnowsSong();
        chime.mPossessed = sControlledCharacter == pObj;
        for (s32 note : pLock->Code())
        {
            chime.mRing.push_back(note == 1 ? Btn::eLeft : note == 2 ? Btn::eUp : Btn::eRight);
        }
        world.mChimes.push_back(chime);
    }

    // The Mudokons that are about, each given to its TLV's entity: by id, or failing that the nearest
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (!pObj || pObj->GetDead() || pObj->Type() != ReliveTypes::eMudokon)
        {
            continue;
        }
        const s32 x = FP_GetExponent(pObj->mXPos);
        const s32 y = FP_GetExponent(pObj->mYPos);
        Entity* match = nullptr;
        s32 bestDist = 0;
        for (std::size_t k = 0; k < world.mEntities.size(); k++)
        {
            Entity& e = world.mEntities[k];
            if (e.mKind != EntityKind::eMudokon || e.mLive)
            {
                continue;
            }
            const relive::Path_TLV* pTlv = static_cast<const relive::Path_TLV*>(world.mTlvs[k]);
            // (AO's Mudokon keeps its TLV's id as its own mTlvId: matched by that, wherever it has gone since. Off past 600
            // the one following him onto the next screen of the Rupture Farms return was taken for none.)
            const Guid& tlvId = GetGameType() == GameType::eAe ? pObj->mBaseGameObjectTlvInfo : static_cast<AO::Mudokon*>(pObj)->mTlvId;
            if (tlvId == pTlv->mId)
            {
                match = &e;
                break;
            }
            const s32 dist = std::abs(e.CentreX() - x) + std::abs(e.mY2 - y);
            if (dist < 600 && (!match || dist < bestDist))
            {
                match = &e;
                bestDist = dist;
            }
        }
        if (!match)
        {
            continue;
        }
        match->mLive = true;
        match->mLiveX = x;
        match->mLiveY = y;
        match->mLiveTop = pObj->VGetBoundingRect().y;
        match->mLiveFacingLeft = pObj->GetAnimation().GetFlipX();
        match->mAct = pObj->mHealth > FP_FromInteger(0) ? MudAct(isAe, pObj->VGetMotion(eMotionType::eCurrentMotion)) : MudDoing::eDead;
        if (isAe)
        {
            match->mLiveMoving = pObj->mVelX != FP_FromInteger(0);
            match->mFollowing = World::FollowsAbe(static_cast<::Mudokon*>(pObj)->IsFollowingAbe(), static_cast<::Mudokon*>(pObj)->BrainState());
            match->mState = static_cast<::Mudokon*>(pObj)->BrainState() * 100 + static_cast<::Mudokon*>(pObj)->BrainSubState();
            switch (static_cast<::Mudokon*>(pObj)->Emotion())
            {
                case Mud_Emotion::eNormal_0:
                    match->mMood = MudMood::eNormal;
                    break;
                case Mud_Emotion::eHappy_5:
                case Mud_Emotion::eWired_6:
                    match->mMood = MudMood::eWired;
                    break;
                case Mud_Emotion::eSick_7:
                    match->mMood = MudMood::eSick;
                    break;
                default:
                    match->mMood = MudMood::eUpset;
                    break;
            }
        }
        else
        {
            // Brain_10_ListeningToAbe: its first states answer the hello (0, 1, 6); from then on it follows him (3: stood by
            // him, and after him once he is more than two cells off, for as long as it hasn't stood 150 frames; 2, 4, 5
            // walking or running after him). Answering it is told so, as AE's brain 4 is (RecruitTask: mState / 100 == 4).
            // Talked to and waited for in sub-state 3, the Rupture Farms return's first Mudokon went back to its work.
            const auto* pAoMud = static_cast<AO::Mudokon*>(pObj);
            const s16 sub = pAoMud->field_1BA_brain_sub_state;
            const bool listens = pAoMud->field_1B8_brain_state == 10 && (sub == 0 || sub == 1 || sub == 6);
            match->mFollowing = pAoMud->field_1B8_brain_state == 10 && !listens;
            match->mState = listens ? 400 + sub : 0;
            match->mAlerted = pAoMud->mAlerted;
        }
    }
}

void GameView::SummaryExits(const NavFeature& f, bool saves, PathSummary& summary)
{
    const bool well = f.mKind == FeatureKind::eWellExpress;
    if (f.mDestPath >= 0 && (f.mKind == FeatureKind::eDoor || well || f.mKind == FeatureKind::ePathExit || f.mKind == FeatureKind::eLevelLoader || f.mKind == FeatureKind::ePortal) && (!saves || !well || NavGraph::WellLeadsOut(f, false)))
    {
        summary.mExits.push_back({f.mDestLevel, f.mDestPath});
    }
    // (a well that a switch sends to another path: that way out too. Bonewerkz' path 2, whose only way on
    // to path 3 is the well at 1651,720 once switch 145 is set: without it no way to the level's end was
    // known from paths 1, 2 and 7, and from the first annex he had no reason to go back out.)
    if (well && f.mOnDestPath >= 0 && (!saves || NavGraph::WellLeadsOut(f, true)))
    {
        summary.mExits.push_back({f.mOnDestLevel, f.mOnDestPath});
        if (f.mSwitch > 1)
        {
            PathSummary::Want want;
            want.mLevel = f.mOnDestLevel;
            want.mPath = f.mOnDestPath;
            want.mSwitch = f.mSwitch;
            summary.mWants.push_back(want);
        }
    }
}

std::vector<PathSummary> GameView::ReadLevel(BaseMap& map, bool saves)
{
    std::vector<PathSummary> out;
    for (auto& path : map.GetLoadedPaths())
    {
        PathSummary summary;
        summary.mPath = static_cast<s32>(path->GetPathId());
        const NavInput in = BuildNavInput(*path, static_cast<s32>(map.mCurrentLevel), summary.mPath);
        for (const NavFeature& f : in.mFeatures)
        {
            SummaryExits(f, saves, summary);
            if (f.mDestPath >= 0 && in.mCamW > 0 && in.mCamH > 0)
            {
                summary.mExitScreens[f.mDestPath].insert((f.mX1 + f.mX2) / 2 / in.mCamW + 1000 * ((f.mY2 - 5) / in.mCamH));
                if (f.mDestCamera >= 0 && (f.mDestLevel < 0 || f.mDestLevel == static_cast<s32>(map.mCurrentLevel)))
                {
                    summary.mEntryCameras[f.mDestPath].insert(f.mDestCamera);
                }
            }
        }
        World things;
        BuildEntities(*path, things);
        const auto sets = [&summary](s32 sw)
        {
            if (sw > 1 && sw < 256 && std::find(summary.mSets.begin(), summary.mSets.end(), sw) == summary.mSets.end())
            {
                summary.mSets.push_back(sw);
            }
        };
        for (const Entity& e : things.mEntities)
        {
            const bool setter = e.mKind == EntityKind::eLever || e.mKind == EntityKind::ePullRing || e.mKind == EntityKind::eWorkWheel || e.mKind == EntityKind::eSwitchLogic || e.mKind == EntityKind::eHandStone || e.mKind == EntityKind::eFootSwitch || e.mKind == EntityKind::eSlapLock;
            if (setter)
            {
                sets(e.mSwitch);
            }
            summary.mMines += e.mKind == EntityKind::eMine ? 1 : 0;
            summary.mRingGivers += e.mKind == EntityKind::eRingMud && e.mInputs[0] == 1 ? 1 : 0;
            if (e.mKind == EntityKind::eRingMud && e.mInputs[0] == 1 && in.mCamW > 0 && in.mCamH > 0)
            {
                summary.mRingGiverScreens.insert(e.CentreX() / in.mCamW + 1000 * ((e.mY2 - 5) / in.mCamH));
            }
        }
        for (auto& cam : path->GetCameras())
        {
            if (!cam)
            {
                continue;
            }
            for (auto& tlv : cam->mTlvs.mTlvs)
            {
                summary.mMudokons += tlv->mTlvType == ReliveTypes::eMudokon ? 1 : 0;
                summary.mSick += tlv->mTlvType == ReliveTypes::eMudokon && static_cast<const relive::Path_Mudokon&>(*tlv).mEmotion == relive::Path_Mudokon::Mud_TLV_Emotion::eSick ? 1 : 0;
                // (AO's boom machines are rock sacks to the bot: by the TLV)
                summary.mRockSacks += tlv->mTlvType == ReliveTypes::eRockSack ? 1 : 0;
                summary.mBoomMachines += tlv->mTlvType == ReliveTypes::eBoomMachine && GetGameType() != GameType::eAe ? 1 : 0;
                // (a tasks door sets its own switch once all its hubs are on)
                if (tlv->mTlvType == ReliveTypes::eDoor && GetGameType() == GameType::eAe)
                {
                    const auto& t = static_cast<const relive::Path_Door&>(*tlv);
                    if (t.mDoorType == relive::Path_Door::eTasksDoor || t.mDoorType == relive::Path_Door::eTasksDoorWithSecretMusic)
                    {
                        sets(t.mSwitchId);
                    }
                }
            }
        }
        // What its shut doors want: their switch, or what the logic that sets it takes
        for (const NavFeature& f : in.mFeatures)
        {
            // (AO: and a hub door to elsewhere on this path, wanted for this path: Zulag 2's transport door of 306,317 on
            // path 1, to its own camera 5 and on to path 13, wants the levers 11, 12 and 13 of paths 2, 10 and 3. Without
            // it no errand was known, and each was gone into and straight out of again.)
            const bool aoHub = GetGameType() != GameType::eAe && f.mDestPath < 0 && f.mSwitch >= World::DoorSwitch(0);
            if (f.mKind != FeatureKind::eDoor || (f.mDestPath < 0 && !aoHub) || !f.mStartClosed || f.mSwitch <= 1)
            {
                continue;
            }
            std::vector<s32> todo{f.mSwitch};
            for (s32 depth = 0; depth < 12 && !todo.empty(); depth++)
            {
                const s32 sw = todo.back();
                todo.pop_back();
                bool logic = false;
                for (const Entity& e : things.mEntities)
                {
                    if (e.mKind == EntityKind::eSwitchLogic && e.mSwitch == sw && !e.mHoldOnly)
                    {
                        logic = true;
                        for (const s32 input : e.mInputs)
                        {
                            if (input > 1)
                            {
                                todo.push_back(input);
                            }
                        }
                    }
                }
                if (!logic && sw < 256)
                {
                    PathSummary::Want want;
                    want.mLevel = f.mDestLevel < 0 ? static_cast<s32>(map.mCurrentLevel) : f.mDestLevel;
                    want.mPath = f.mDestPath;
                    // (the hub door's own: the path of a way out on the camera it leads to, Zulag 2's path 13)
                    for (const NavFeature& on : aoHub ? in.mFeatures : NoneOf<NavFeature>())
                    {
                        if (on.mCamera == f.mDestCamera && on.mDestPath >= 0 && &on != &f)
                        {
                            want.mPath = on.mDestPath;
                            want.mLevel = on.mDestLevel < 0 ? static_cast<s32>(map.mCurrentLevel) : on.mDestLevel;
                        }
                    }
                    if (want.mPath < 0)
                    {
                        continue;
                    }
                    want.mSwitch = sw;
                    summary.mWants.push_back(want);
                }
            }
        }
        out.push_back(summary);
    }
    return out;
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

} // namespace Bot
