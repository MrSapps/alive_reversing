#include "AeSide.hpp"
#include "../../../../AliveLibAE/Abe.hpp"

// What Abe's motions are to the bot, by Exoddus' own enum
namespace Bot {

Move AeSide::ClassifyMotion(s16 motion) const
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

Through AeSide::ThroughOf(s16 motion) const
{
    switch (static_cast<::eAbeMotions>(motion))
    {
        case ::eAbeMotions::Motion_114_DoorEnter:
        case ::eAbeMotions::Motion_115_DoorExit:
            return Through::eDoor;
        case ::eAbeMotions::Motion_75_JumpIntoWell_45C7B0:
        case ::eAbeMotions::Motion_76_ToInsideOfAWellLocal_45CA40:
        case ::eAbeMotions::Motion_77_ToWellShotOut_45D130:
        case ::eAbeMotions::Motion_78_WellBegin_45C810:
        case ::eAbeMotions::Motion_79_InsideWellLocal_45CA60:
        case ::eAbeMotions::Motion_80_WellShotOut_45D150:
        case ::eAbeMotions::jMotion_81_WellBegin_45C7F0:
        case ::eAbeMotions::Motion_82_InsideWellExpress_45CC80:
        case ::eAbeMotions::Motion_83_WellExpressShotOut_45CF70:
            return Through::eWell;
        case ::eAbeMotions::Motion_13_HoistBegin_452B20:
        case ::eAbeMotions::Motion_14_HoistIdle_452440:
        case ::eAbeMotions::Motion_15_HoistLand_452BA0:
        case ::eAbeMotions::Motion_65_LedgeAscend_4548E0:
        case ::eAbeMotions::Motion_66_LedgeDescend_454970:
        case ::eAbeMotions::Motion_67_LedgeHang_454E20:
        case ::eAbeMotions::Motion_68_ToOffScreenHoist_454B80:
        case ::eAbeMotions::Motion_69_LedgeHangWobble_454EF0:
        case ::eAbeMotions::Motion_70_RingRopePullHang_455AF0:
        case ::eAbeMotions::Motion_92_ForceDownFromHoist:
            return Through::eHoist;
        case ::eAbeMotions::Motion_121_LiftGrabBegin:
        case ::eAbeMotions::Motion_122_LiftGrabEnd:
        case ::eAbeMotions::Motion_123_LiftGrabIdle:
        case ::eAbeMotions::Motion_124_LiftUseUp:
        case ::eAbeMotions::Motion_125_LiftUseDown:
            return Through::eLift;
        case ::eAbeMotions::Motion_99_LeverUse:
            return Through::eLever;
        case ::eAbeMotions::Motion_126_TurnWheelBegin:
        case ::eAbeMotions::Motion_127_TurnWheelLoop:
        case ::eAbeMotions::Motion_128_TurnWheelEnd:
            return Through::eWheel;
        case ::eAbeMotions::Motion_111_PickupItem:
            return Through::ePickUp;
        case ::eAbeMotions::Motion_104_RockThrowStandingHold:
        case ::eAbeMotions::Motion_105_RockThrowStandingThrow:
        case ::eAbeMotions::Motion_106_RockThrowStandingEnd:
        case ::eAbeMotions::Motion_107_RockThrowCrouchingHold:
        case ::eAbeMotions::Motion_108_RockThrowCrouchingThrow:
            return Through::eThrow;
        case ::eAbeMotions::Motion_116_MineCarEnter:
        case ::eAbeMotions::Motion_117_InMineCar:
        case ::eAbeMotions::Motion_118_MineCarExit:
            return Through::eMineCar;
        case ::eAbeMotions::Motion_88_GrenadeMachineUse:
        case ::eAbeMotions::Motion_89_BrewMachineBegin:
        case ::eAbeMotions::Motion_90_BrewMachineEnd:
            return Through::eMachine;
        case ::eAbeMotions::Motion_86_HandstoneBegin:
        case ::eAbeMotions::Motion_87_HandstoneEnd:
            return Through::eHandStone;
        case ::eAbeMotions::Motion_100_SlapBomb:
            return Through::eSlap;
        default:
            return Through::eNone;
    }
}

// (with the Shrykull's power the chant turns him into it: that is the chant's doing too)
bool AeSide::ChantMotion(s16 motion) const
{
    using M = ::eAbeMotions;
    const M m = static_cast<M>(motion);
    return m == M::Motion_112_Chant || m == M::Motion_113_ChantEnd || m == M::Motion_119_ToShrykull || m == M::Motion_120_EndShrykull;
}

bool AeSide::PullsUpMotion(s16 motion) const
{
    return static_cast<::eAbeMotions>(motion) == ::eAbeMotions::Motion_65_LedgeAscend_4548E0;
}

bool AeSide::LetsDownMotion(s16 motion) const
{
    return static_cast<::eAbeMotions>(motion) == ::eAbeMotions::Motion_66_LedgeDescend_454970;
}

} // namespace Bot
