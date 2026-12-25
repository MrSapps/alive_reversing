#include "AoSide.hpp"

// What Abe's motions are to the bot, by Oddysee's own enum
namespace Bot {

Move AoSide::ClassifyMotion(s16 motion) const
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

Through AoSide::ThroughOf(s16 motion) const
{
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

bool AoSide::ChantMotion(s16 motion) const
{
    // (with the Shrykull's power the chant turns him into it: that is the chant's doing too)
    return motion == static_cast<s16>(AO::eAbeMotions::Motion_150_Chant) || motion == static_cast<s16>(AO::eAbeMotions::Motion_151_ChantEnd) ||
                      motion == static_cast<s16>(AO::eAbeMotions::Motion_162_ToShrykull) || motion == static_cast<s16>(AO::eAbeMotions::Motion_163_ShrykullEnd);
}

} // namespace Bot
