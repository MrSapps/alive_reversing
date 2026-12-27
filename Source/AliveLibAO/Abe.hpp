#pragma once

#include "../relive_lib/GameObjects/BaseAliveGameObject.hpp"
#include "../relive_lib/GameObjects/BaseAbe.hpp"
#include "../relive_lib/GameObjects/ThrowableCarry.hpp"
#include "../relive_lib/FatalError.hpp"
#include "../relive_lib/SaveStateBase.hpp"
#include "../relive_lib/Grid.hpp"
#include <memory>

class SerializedObjectData;
enum eLineTypes : s16;

namespace relive
{
    struct Path_HandStone;
    struct Path_MovieStone;
    struct Path_BellsongStone;
}

class Fade;
class CircularFade;
class OrbWhirlWind;

namespace AO {

#define AO_ABE_MOTIONS_ENUM(ENTRY)                   \
    ENTRY(Motion_0_Idle)                      \
    ENTRY(Motion_1_WalkLoop)                  \
    ENTRY(Motion_2_StandingTurn)              \
    ENTRY(Motion_3_Fall)                      \
    ENTRY(Motion_4_WalkToIdle)                \
    ENTRY(Motion_5_MidWalkToIdle)             \
    ENTRY(Motion_6_WalkBegin)                 \
    ENTRY(Motion_7_Speak)                     \
    ENTRY(Motion_8_Speak)                     \
    ENTRY(Motion_9_Speak)                     \
    ENTRY(Motion_10_Speak)                    \
    ENTRY(Motion_11_Speak)                    \
    ENTRY(Motion_12_Speak)                    \
    ENTRY(Motion_13_Speak)                    \
    ENTRY(Motion_14_Speak)                    \
    ENTRY(Motion_15_Null)                     \
    ENTRY(Motion_16_HoistBegin)               \
    ENTRY(Motion_17_HoistIdle)                \
    ENTRY(Motion_18_HoistLand)                \
    ENTRY(Motion_19_CrouchIdle)               \
    ENTRY(Motion_20_CrouchToStand)            \
    ENTRY(Motion_21_StandToCrouch)            \
    ENTRY(Motion_22_CrouchSpeak)              \
    ENTRY(Motion_23_CrouchSpeak)              \
    ENTRY(Motion_24_RollBegin)                \
    ENTRY(Motion_25_RollLoop)                 \
    ENTRY(Motion_26_RollEnd)                  \
    ENTRY(Motion_27_RunSlideStop)             \
    ENTRY(Motion_28_RunTurn)                  \
    ENTRY(Motion_29_HopBegin)                 \
    ENTRY(Motion_30_HopMid)                   \
    ENTRY(Motion_31_HopLand)                  \
    ENTRY(Motion_32_RunJumpBegin)             \
    ENTRY(Motion_33_RunJumpMid)               \
    ENTRY(Motion_34_RunJumpLand)              \
    ENTRY(Motion_35_RunLoop)                  \
    ENTRY(Motion_36_DunnoBegin)               \
    ENTRY(Motion_37_DunnoMid)                 \
    ENTRY(Motion_38_DunnoEnd)                 \
    ENTRY(Motion_39_CrouchTurn)               \
    ENTRY(Motion_40_RunToRoll)                \
    ENTRY(Motion_41_StandingToRun)            \
    ENTRY(Motion_42_SneakLoop)                \
    ENTRY(Motion_43_WalkToSneak)              \
    ENTRY(Motion_44_SneakToWalk)              \
    ENTRY(Motion_45_MidWalkToSneak)           \
    ENTRY(Motion_46_MidSneakToWalk)           \
    ENTRY(Motion_47_SneakBegin)               \
    ENTRY(Motion_48_SneakToIdle)              \
    ENTRY(Motion_49_MidSneakToIdle)           \
    ENTRY(Motion_50_WalkToRun)                \
    ENTRY(Motion_51_MidWalkToRun)             \
    ENTRY(Motion_52_RunToWalk)                \
    ENTRY(Motion_53_MidRunToWalk)             \
    ENTRY(Motion_54_RunTurnToRun)             \
    ENTRY(Motion_55_RunTurnToWalk)            \
    ENTRY(Motion_56_RunJumpLandRun)           \
    ENTRY(Motion_57_RunJumpLand_Walk)         \
    ENTRY(Motion_58_ToSpeak)                  \
    ENTRY(Motion_59_DeathDropFall)            \
    ENTRY(Motion_60_Dead)                     \
    ENTRY(Motion_61_Respawn)                  \
    ENTRY(Motion_62_LoadedSaveSpawn)          \
    ENTRY(Motion_63_TurnToRun)                \
    ENTRY(Motion_64_LedgeAscend)              \
    ENTRY(Motion_65_LedgeDescend)             \
    ENTRY(Motion_66_LedgeHang)                \
    ENTRY(Motion_67_ToOffScreenHoist)         \
    ENTRY(Motion_68_LedgeHangWobble)          \
    ENTRY(Motion_69_RingRopePullHang)             \
    ENTRY(Motion_70_Knockback)                \
    ENTRY(Motion_71_KnockbackGetUp)           \
    ENTRY(Motion_72_PushWall)                 \
    ENTRY(Motion_73_RollingKnockback)         \
    ENTRY(Motion_74_JumpIntoWell)             \
    ENTRY(Motion_75_ToInsideOfAWellLocal)     \
    ENTRY(Motion_76_ToWellShotOut)            \
    ENTRY(Motion_77_WellBegin)                \
    ENTRY(Motion_78_InsideWellLocal)          \
    ENTRY(Motion_79_WellShotOut)              \
    ENTRY(Motion_80_430EF0)                          \
    ENTRY(Motion_81_InsideWellExpress)        \
    ENTRY(Motion_82_WellExpressShotOut)       \
    ENTRY(Motion_83_430F00)                          \
    ENTRY(Motion_84_ToInsideWellLocal)                          \
    ENTRY(Motion_85_ToWellShotOut)                          \
    ENTRY(Motion_86_FallLandDie)              \
    ENTRY(Motion_87_ToFall)                          \
    ENTRY(Motion_88_HandstoneBegin)           \
    ENTRY(Motion_89_HandstoneEnd)             \
    ENTRY(Motion_90_GrenadeMachineUse)        \
    ENTRY(Motion_91_FallingFromGrab)          \
    ENTRY(Motion_92_ForceDownFromHoist)       \
    ENTRY(Motion_93_WalkOffEdge)              \
    ENTRY(Motion_94_RunOffEdge)               \
    ENTRY(Motion_95_SneakOffEdge)             \
    ENTRY(Motion_96_HopToFall)                \
    ENTRY(Motion_97_RunJumpToFall)            \
    ENTRY(Motion_98_LandSoft)                 \
    ENTRY(Motion_99_HoistBeginLong)             \
    ENTRY(Motion_100_RollOffLedge)            \
    ENTRY(Motion_101_LeverUse)                \
    ENTRY(Motion_102_ElumWalkLoop)            \
    ENTRY(Motion_103_ElumIdle)                \
    ENTRY(Motion_104_ElumRunSlideStop)        \
    ENTRY(Motion_105_ElumRunTurn)             \
    ENTRY(Motion_106_Null)                         \
    ENTRY(Motion_107_ElumHopBegin)            \
    ENTRY(Motion_108_ElumHopMid)              \
    ENTRY(Motion_109_ElumHopLand)             \
    ENTRY(Motion_110_ElumRunJumpBegin)        \
    ENTRY(Motion_111_ElumRunJumpMid)          \
    ENTRY(Motion_112_ElumRunJumpLand)         \
    ENTRY(Motion_113_ElumTurn)                \
    ENTRY(Motion_114_ElumRunLoop)             \
    ENTRY(Motion_115_ElumSpeak)               \
    ENTRY(Motion_116_Null)                         \
    ENTRY(Motion_117_ElumWalkBegin)           \
    ENTRY(Motion_118_ElumRunBegin)            \
    ENTRY(Motion_119_Null)                         \
    ENTRY(Motion_120_ElumRunToWalk)           \
    ENTRY(Motion_121_ElumMidRunToWalk)        \
    ENTRY(Motion_122_ElumRunTurnToRun)        \
    ENTRY(Motion_123_ElumRunTurnToWalk)       \
    ENTRY(Motion_124_ElumWalkEnd)             \
    ENTRY(Motion_125_ElumMidWalkEnd)          \
    ENTRY(Motion_126_ElumBeesStruggling)      \
    ENTRY(Motion_127_SlapBomb)                \
    ENTRY(Motion_128_KnockForward)            \
    ENTRY(Motion_129_RollingKnockForward)     \
    ENTRY(Motion_130_KnockForwardGetUp)       \
    ENTRY(Motion_131_LiftUseUp)               \
    ENTRY(Motion_132_LiftUseDown)             \
    ENTRY(Motion_133_LiftGrabBegin)           \
    ENTRY(Motion_134_LiftGrabEnd)             \
    ENTRY(Motion_135_LiftGrabIdle)            \
    ENTRY(Motion_136_ElumMountEnd)            \
    ENTRY(Motion_137_ElumUnmountBegin)        \
    ENTRY(Motion_138_ElumUnmountEnd)          \
    ENTRY(Motion_139_ElumMountBegin)          \
    ENTRY(Motion_140_BeesStruggling)          \
    ENTRY(Motion_141_BeesStrugglingOnLift)    \
    ENTRY(Motion_142_RockThrowStandingHold)   \
    ENTRY(Motion_143_RockThrowStandingThrow)  \
    ENTRY(Motion_144_RockThrowStandingEnd)    \
    ENTRY(Motion_145_RockThrowCrouchingHold)  \
    ENTRY(Motion_146_RockThrowCrouchingThrow) \
    ENTRY(Motion_147_ShotRolling)             \
    ENTRY(Motion_148_Shot)                    \
    ENTRY(Motion_149_PickupItem)              \
    ENTRY(Motion_150_Chant)                   \
    ENTRY(Motion_151_ChantEnd)                \
    ENTRY(Motion_152_ElumFallOffEdge)         \
    ENTRY(Motion_153_ElumFall)                \
    ENTRY(Motion_154_ElumLand)                \
    ENTRY(Motion_155_ElumJumpToFall)          \
    ENTRY(Motion_156_DoorEnter)               \
    ENTRY(Motion_157_DoorExit)                \
    ENTRY(Motion_158_ElumKnockback)           \
    ENTRY(Motion_159_Idle_RubEyes)            \
    ENTRY(Motion_160_Idle_Stretch_Arms)       \
    ENTRY(Motion_161_Idle_Yawn)               \
    ENTRY(Motion_162_ToShrykull)              \
    ENTRY(Motion_163_ShrykullEnd)             \
    ENTRY(Motion_164_PoisonGasDeath)

#define MAKE_ENUM(VAR) VAR,
enum class eAbeMotions
{
    None_m1 = -1,
    AO_ABE_MOTIONS_ENUM(MAKE_ENUM)
};

class BirdPortal;
class PullRingRope;
class BaseThrowable;
class Rope;
class Bullet;

enum class StoneStates : s16
{
    eHandstoneStart_0 = 0,
    eGetHandstoneType_1 = 1,
    eHandstoneMovieDone_2 = 2,
    eFreeDemoPlaybackResources_3 = 3,
    eBellSongDone_4 = 4,
    eHandstoneEnd_5 = 5,
    eWaitForInput_6 = 6,
    eSetActiveCamToAbeOrWaitForInput_7 = 7,

    eSetActiveCamToAbe_12 = 12,
    eCircularFadeExit_13 = 13
};

enum class ChantStates : s16
{
    eIdleChanting_0 = 0,
    ePossessVictim_1 = 1,
    ePossessedVictim_2 = 2,
    eWaitForUnpossessing_3 = 3,
    eUnpossessing_4 = 4,
    ePadding_5 = 5,
    eChantingForBirdPortal_6 = 6,
    ePadding_7 = 7,

    ePadding_12 = 12,
    ePadding_13 = 13
};

enum class AbeDoorStates : s16
{
    eAbeComesIn_0 = 0,
    eUnused_1 = 1,
    eWaitABit_2 = 2,
    eClearTlvIds_3 = 3,
    eSetNewActiveCamera_4 = 4,
    eSetNewAbePosition_5 = 5,
    eAbeComesOut_6 = 6
};

enum class PortalSubStates : s16
{
    eJumpingInsidePortal_0 = 0,
    eSetNewActiveCamera_1 = 1,
    eHopOutOfPortal_2 = 2,
    ePadding_3 = 3,
    eSetNewAbePosition_4 = 4
};

union AllInternalStates
{
    ChantStates chant;
    StoneStates stone;
    AbeDoorStates door;
    s16 raw;
};

enum class MudSounds : u8
{
    eUnknown_0 = 0, // empty?
    eWhistleHigh_1 = 1,
    eWhistleLow_2 = 2,
    eHello_3 = 3,
    eFollowMe_4 = 4,
    eAngry_5 = 5,
    eWait_6 = 6,
    eFart_7 = 7,
    eLaugh1_8 = 8,
    ePassword_9 = 9,
    eKnockbackOuch_10 = 10,
    eLaugh2_11 = 11,
    eGoodbye_12 = 12,
    eOkay_13 = 13,
    eRefuse_14 = 14,
    eDunno_15 = 15,
    eOops_16 = 16,
    eDeathDropScream_17 = 17,
    eBeesStruggle_18 = 18,
    eUnknown_19 = 19 // empty?
};

enum class EnvironmentSfx : u8
{
    eSlideStop_0 = 0,
    eWalkingFootstep_1 = 1,
    eRunningFootstep_2 = 2,
    eSneakFootstep_3 = 3,
    eRunSlide_4 = 4,
    eLandingSoft_5 = 5,
    eHitGroundSoft_6 = 6,
    eDeathNoise_7 = 7,
    eRollingNoise_8 = 8,
    eGenericMovement_9 = 9,
    eExhaustingHoistNoise_10 = 10,
    eRunJumpOrLedgeHoist_11 = 11,
    eUnknown_12 = 12, // empty?
    eKnockback_13 = 13,
    eElumHitWall_14 = 14,
    eFallingDeathScreamHitGround_15 = 15,
    eExhaustingElumMount_16 = 16,
    eMountElumSmackNoise_17 = 17,
    eElumGetMountedNoise_18 = 18,
    eAbeMountedElumNoise_19 = 19,
    eElumHowl_20 = 20,
    eElumOkay_21 = 21
};

struct SaveData;

// AO's quicksave snapshot of Abe. Mirrors AE::AbeSaveState's shape/pattern
// (see Source/AliveLibAE/Abe.hpp) but with AO's own field names/mechanics -
// AO has no mood system, invisibility potion, work wheel, evil fart or
// healing power, so those are simply absent here rather than stubbed.
//
// Not saved: the live mHandStone/mMovieStone/mBellsongStone pointers. The type of the stone he is using is (mHandStoneType), and
// the stone itself is the TLV he met last (SaveStateBase::mPathTlvId): Abe::VPostRestoreFromTlv takes it from there.
struct AbeSaveState final : public SaveStateBase
{
    AbeSaveState()
        : SaveStateBase(ReliveTypes::eAbe, sizeof(*this))
    {
    }

    FP mXPos;
    FP mYPos;
    FP mVelX;
    FP mVelY;
    s16 mCurrentPath;
    EReliveLevelIds mCurrentLevel;
    FP mSpriteScale;
    Scale mScale;
    u16 mRed;
    u16 mGreen;
    u16 mBlue;

    bool bAnimFlipX;
    eAbeMotions mCurrentMotion;
    eAbeMotions mPreviousMotion;
    eAbeMotions mNextMotion;
    eAbeMotions mKnockdownMotion; // field_112_prev_motion
    s32 mCurrentFrame;
    u16 mFrameChangeCounter;
    s8 mRenderLayer;
    bool mAnimRender;
    bool mIsDrawable;

    FP mHealth;
    u16 mLastLineYPos;
    eLineTypes mCollisionLineType;
    Guid mPlatformId;
    bool mIsAbeControlled;

    s16 mInternalState; // field_110_state.raw
    s16 mPrevInput;     // field_10C_prev_held
    s16 mReleasedButtons; // field_10E_released_buttons
    s32 mGnFrame;         // field_114_gnFrame
    s32 mTimer;           // field_118_timer
    s32 mRegenHealthTimer; // field_11C_regen_health_timer
    FP mXVelSlowBy;        // field_120_x_vel_slow_by
    bool mSfxPlaying;      // whether the sound of the motion has been played already
    s32 mRollingMotionTimer; // field_12C_timer
    s16 mSay;                // field_130_say
    s32 mAutoSayTimer;       // field_134_auto_say_timer

    PSX_Point mContinuePointTopLeft;
    PSX_Point mContinuePointBottomRight;
    s16 mContinuePointCamera;
    s16 mContinuePointPath;
    EReliveLevelIds mContinuePointLevel;
    s16 mContinuePointZoneNumber;
    s16 mContinuePointClearFromId;
    s16 mContinuePointClearToId;
    FP mContinuePointSpriteScale;
    s32 mSavedRingTimer;      // field_150_saved_ring_timer
    s16 mSavedHaveShrykull;   // field_154_bSavedHaveShrykull

    Guid mFadeId;
    Guid mSlappableOrPickupId; // field_15C_pThrowable
    Guid mPullRingRopeId;      // mPullRingRope
    Guid mCircularFadeId;
    Guid mOrbWhirlWindId;
    Guid mPossessedObjectId; // field_18C_pObjToPossess
    Guid mThrowableId;       // mThrowable

    s32 mRingPulseTimer;
    s16 mHaveShrykull;

    s16 mHandStoneCamIdx; // field_16E_cameraIdx
    ReliveTypes mHandStoneType;

    EReliveLevelIds mDstWellLevel; // field_190_level
    s16 mDstWellPath;              // field_192_path
    s16 mDstWellCamera;            // field_194_camera
    s16 mDoorId;                   // field_196_door_id

    s8 mThrowableCount; // field_19C_throwable_count
    PathThrowable mThrowableType; // what the count is of
    s8 mThrowDirection;

    PortalSubStates mBirdPortalSubState; // field_19E_portal_sub_state

    bool mReturnToPreviousMotion;
    bool mWalkToRun;
    bool mSnapAbe;
    bool mShrivel;
    bool mBlockChanting;
    bool mLandSoft;
    bool mLaughAtChantEnd;
    bool mParamoniaDone;
    bool mScrabaniaDone;
    bool mGotShrykullFromBigFace;
    bool mGiveShrykullFromBigFace;
    bool mAbeRespawnFlipX;
    bool mRidingElum;
    bool mElumMountBegin;
    bool mElumMountEnd;
    bool mElumUnmountBegin;

    bool mIsElectrocuted;
    bool mIsInvisible;
    bool mTeleporting;

    bool mShadowEnabled;
    bool mShadowAtBottom;

    bool mMotionChanged;
    // The bird portal he is going into or coming out of, by its TLV id
    Guid mPortalId;
};

// The numbers of Abe's own moves in Oddysee, named here so that Abe.cpp and the bot (Bot/Facts/Oddysee/AbeMoves) read the same ones. Pixels, and pixels
// a frame, at full scale: the game multiplies each by the sprite scale (1, or 0.5 in the background); ScaleToGridSize is 25 at full scale and 13 at half.
// Exodus has the same numbers for some (its Abe.cpp types them in too) but not all (its running jump does not scale the speed along): not shared.
// A walk, a run (a roll starts at a run's speed) and a sneak go a part of a grid cell a frame: grid / divisor.
inline constexpr int kAbeWalkGridDivisor = 9;
inline constexpr int kAbeRunGridDivisor = 4;
inline constexpr int kAbeSneakGridDivisor = 10;
// The fall a frame faster each frame (FallVelY adds it, capped at kFallVelYMax a frame, both by the scale)
inline constexpr double kAbeGravity = 1.8;
// A standing hop: Motion_29_HopBegin steps 17 on at its frame 9, then goes off at 13.57 along and 2.7 up
inline constexpr int kAbeHopStepOnFrame9 = 17;
inline constexpr double kAbeHopVelX = 13.57;
inline constexpr double kAbeHopVelY = -2.7;
// A running jump: Motion_32_RunJumpBegin goes off at 7.6 along and 9.6 up
inline constexpr double kAbeRunJumpVelX = 7.6;
inline constexpr double kAbeRunJumpVelY = -9.6;
// A hoist: Motion_16_HoistBegin goes up 8 at its last frame; a long hoist (Motion_99_HoistBeginLong) up 8 times 1.3
inline constexpr int kAbeHoistBeginVelY = -8;
inline constexpr double kAbeHoistLongFactor = 1.3;
// The slowing of the speed a frame (MoveWithVelocity) of a run slide and a run turn
inline constexpr double kAbeRunSlideSlowBy = 0.375;

// The speed a frame of a walk, a run and a sneak at that sprite scale
inline FP AbeWalkSpeed(FP scale)
{
    return ScaleToGridSize(scale) / FP_FromInteger(kAbeWalkGridDivisor);
}

inline FP AbeRunSpeed(FP scale)
{
    return ScaleToGridSize(scale) / FP_FromInteger(kAbeRunGridDivisor);
}

inline FP AbeSneakSpeed(FP scale)
{
    return ScaleToGridSize(scale) / FP_FromInteger(kAbeSneakGridDivisor);
}

class Abe final : public BaseAbe
{
public:
    // Pends everything a new Abe needs, which the menus wait for before making him
    static void PendResources(ResourceManager& resMan);

    static constexpr AnimId sAbeMotionAnimIds[166] = {
        AnimId::Mudokon_Idle,
        AnimId::Mudokon_Walk,
        AnimId::Mudokon_StandingTurn,
        AnimId::Mudokon_Idle,
        AnimId::Mudokon_WalkToIdle,
        AnimId::Mudokon_WalkToIdle,
        AnimId::Mudokon_WalkBegin,
        AnimId::Mudokon_Speak1,
        AnimId::Mudokon_Speak3,
        AnimId::Mudokon_Speak2,
        AnimId::Mudokon_SpeakFart,
        AnimId::Mudokon_Speak1,
        AnimId::Mudokon_Speak2,
        AnimId::Mudokon_Speak3,
        AnimId::Mudokon_SpeakFart,
        AnimId::Mudokon_AO_M_15_Null,
        AnimId::Mudokon_HoistBegin,
        AnimId::Mudokon_HoistIdle,
        AnimId::Mudokon_LandSoft,
        AnimId::Mudokon_CrouchIdle,
        AnimId::Mudokon_CrouchToStand,
        AnimId::Mudokon_StandToCrouch,
        AnimId::Mudokon_CrouchSpeak1,
        AnimId::Mudokon_CrouchSpeak2,
        AnimId::Mudokon_RollBegin,
        AnimId::Mudokon_Rolling,
        AnimId::Mudokon_RollingEnd_Unused,
        AnimId::Mudokon_RunSlideStop,
        AnimId::Mudokon_RunSlideTurn,
        AnimId::Mudokon_HopBegin,
        AnimId::Mudokon_HopMid,
        AnimId::Mudokon_HopLand,
        AnimId::Mudokon_RunJumpBegin,
        AnimId::Mudokon_RunJumpMid,
        AnimId::Mudokon_RunJumpLand,
        AnimId::Mudokon_Run,
        AnimId::Mudokon_DunnoBegin,
        AnimId::Mudokon_DunnoMid,
        AnimId::Mudokon_DunnoEnd,
        AnimId::Mudokon_CrouchTurn,
        AnimId::Mudokon_RunToRoll,
        AnimId::Mudokon_StandToRun,
        AnimId::Mudokon_Sneak,
        AnimId::Mudokon_WalkToSneak,
        AnimId::Mudokon_SneakToWalk,
        AnimId::Mudokon_MidWalkToSneak,
        AnimId::Mudokon_MidSneakToWalk,
        AnimId::Mudokon_SneakBegin,
        AnimId::Mudokon_SneakToIdle,
        AnimId::Mudokon_MidSneakToIdle,
        AnimId::Mudokon_WalkToRun,
        AnimId::Mudokon_MidWalkToRun,
        AnimId::Mudokon_RunToWalk,
        AnimId::Mudokon_MidRunToWalk,
        AnimId::Mudokon_RunTurnToRun,
        AnimId::Mudokon_RunTurnToWalk,
        AnimId::Mudokon_RunJumpLandRun,
        AnimId::Mudokon_RunJumpLandWalk,
        AnimId::Mudokon_ToSpeak,
        AnimId::Mudokon_CrouchIdle, // double check these
        AnimId::Mudokon_CrouchIdle,
        AnimId::Mudokon_CrouchIdle,
        AnimId::Mudokon_CrouchIdle,
        AnimId::Mudokon_TurnToRun,
        AnimId::Mudokon_LedgeAscend,
        AnimId::Mudokon_LedgeDescend,
        AnimId::Mudokon_LedgeHang,
        AnimId::Mudokon_LedgeHang,
        AnimId::Mudokon_LedgeHangWobble,
        AnimId::Mudokon_RingRopePullHang,
        AnimId::Mudokon_Knockback,
        AnimId::Mudokon_KnockbackGetUp,
        AnimId::Mudokon_PushWall,
        AnimId::Mudokon_RollingKnockback,
        AnimId::Mudokon_JumpIntoWell,
        AnimId::Mudokon_Well_Idle,
        AnimId::Mudokon_Well_Idle,
        AnimId::Mudokon_WellBegin,
        AnimId::Mudokon_Well_Idle,
        AnimId::Mudokon_Well_Idle,
        AnimId::Mudokon_WellBegin,
        AnimId::Mudokon_Well_Idle,
        AnimId::Mudokon_Well_Idle,
        AnimId::Mudokon_WellBegin,
        AnimId::Mudokon_Well_Idle,
        AnimId::Mudokon_Well_Idle,
        AnimId::Mudokon_FallLandDie,
        AnimId::Mudokon_Fall,
        AnimId::Mudokon_HandstoneBegin,
        AnimId::Mudokon_HandstoneEnd,
        AnimId::Mudokon_GrenadeMachineUse,
        AnimId::Mudokon_FallingFromGrab,
        AnimId::Mudokon_FallingFromGrab,
        AnimId::Mudokon_WalkOffEdge,
        AnimId::Mudokon_RunOffEdge,
        AnimId::Mudokon_SneakOffEdge,
        AnimId::Mudokon_HopToFall,
        AnimId::Mudokon_RunJumpToFall,
        AnimId::Mudokon_AO_LandSoft_Long,
        AnimId::Mudokon_AO_HoistBegin_Long,
        AnimId::Mudokon_RollOffEdge,
        AnimId::Mudokon_LeverUse,
        AnimId::Mudokon_ElumWalkLoop,
        AnimId::Mudokon_ElumIdle,
        AnimId::Mudokon_ElumRunSlideStop,
        AnimId::Mudokon_ElumRunTurn,
        AnimId::Mudokon_AO_M_106_Null,
        AnimId::Mudokon_ElumHopBegin,
        AnimId::Mudokon_ElumHopMid,
        AnimId::Mudokon_ElumHopLand,
        AnimId::Mudokon_ElumRunJumpBegin,
        AnimId::Mudokon_ElumRunJumpMid,
        AnimId::Mudokon_ElumRunJumpLand,
        AnimId::Mudokon_ElumTurn,
        AnimId::Mudokon_ElumRunLoop,
        AnimId::Mudokon_ElumSpeak,
        AnimId::Mudokon_AO_M_116_Null,
        AnimId::Mudokon_ElumWalkBegin,
        AnimId::Mudokon_ElumRunBegin,
        AnimId::Mudokon_AO_M_119_Null,
        AnimId::Mudokon_ElumRunToWalk,
        AnimId::Mudokon_ElumMidRunToWalk,
        AnimId::Mudokon_ElumRunTurnToRun,
        AnimId::Mudokon_ElumRunTurnToWalk,
        AnimId::Mudokon_ElumWalkEnd,
        AnimId::Mudokon_ElumMidWalkEnd,
        AnimId::Mudokon_ElumBeesStruggling,
        AnimId::Mudokon_SlapBomb,
        AnimId::Mudokon_KnockForward,
        AnimId::Mudokon_RollingKnockForward,
        AnimId::Mudokon_Idle,
        AnimId::Mudokon_LiftUseUp,
        AnimId::Mudokon_LiftUseDown,
        AnimId::Mudokon_LiftGrabBegin,
        AnimId::Mudokon_LiftGrabEnd,
        AnimId::Mudokon_LiftGrabIdle,
        AnimId::Mudokon_ElumMountEnd,
        AnimId::Mudokon_ElumUnmountBegin,
        AnimId::Mudokon_ElumUnmountEnd,
        AnimId::Mudokon_ElumMountBegin,
        AnimId::Mudokon_Struggle,
        AnimId::Mudokon_Struggle,
        AnimId::Mudokon_RockThrowStandingHold,
        AnimId::Mudokon_RockThrowStandingThrow,
        AnimId::Mudokon_RockThrowStandingEnd,
        AnimId::Mudokon_RockThrowCrouchingHold,
        AnimId::Mudokon_RockThrowCrouchingThrow,
        AnimId::Mudokon_ZShotRolling,
        AnimId::Mudokon_ZShot,
        AnimId::Mudokon_PickupItem,
        AnimId::Mudokon_Chant,
        AnimId::Mudokon_ChantEnd,
        AnimId::Mudokon_ElumFallOffEdge,
        AnimId::Mudokon_ElumFall,
        AnimId::Mudokon_ElumLand,
        AnimId::Mudokon_ElumJumpToFall,
        AnimId::Mudokon_DoorEnter,
        AnimId::Mudokon_DoorExit,
        AnimId::Mudokon_ElumKnockback,
        AnimId::Mudokon_Idle_RubEyes,
        AnimId::Mudokon_Idle_StretchArms,
        AnimId::Mudokon_Idle_Yawn,
        AnimId::Mudokon_ToShrykull,
        AnimId::Mudokon_EndShrykull,
        AnimId::Mudokon_PoisonGasDeath,
        AnimId::None};

    bool Is_Celling_Above();

    void LoadAnimations();

    // eFromSave: made by a restore that has no Abe to put back. The restore has already set the game state
    // (Mudokon tally, switches), so this Abe doesn't reset it as a new game's Abe does.
    enum class Start
    {
        eNewGame,
        eFromSave
    };
    Abe(ResourceManager& resMan, BaseMap& map, Start start = Start::eNewGame);
    ~Abe();

    // Spawns him from a saved game that SaveGame::LoadFromMemory has just loaded (see Motion_62_LoadedSaveSpawn)
    void StartLoadedSaveSpawn(const SaveData& saveData, bool isCheckpoint);

    virtual void VUpdate() override;
    virtual void VPostRestore() override;
    virtual void VPostRestoreFromTlv() override;
    virtual void VRender(OrderingTable& ot) override;
    virtual void VScreenChanged() override;
    virtual void VOnTlvCollision(TlvIterator tlvIterator) override;
    IBirdPortal* VIntoBirdPortal(s16 gridBlocks) override;
    virtual void VOnTrapDoorOpen() override;
    virtual bool VTakeDamage(BaseGameObject* pFrom) override;

    virtual void VGetSaveState(SerializedObjectData& pSaveBuffer) override;
    void GetSaveState(AbeSaveState& pSaveState);
    static void CreateFromSaveState(SerializedObjectData& pData, ResourceManager& resMan, BaseMap& map);
    static void CreateFromSaveState(const AbeSaveState& pData, ResourceManager& resMan, BaseMap& map);
    virtual s16 VGetMotion(eMotionType motionType) override
    {
        switch (motionType)
        {
            case eMotionType::ePreviousMotion:
                return static_cast<s16>(mPreviousMotion);
            case eMotionType::eCurrentMotion:
                return static_cast<s16>(mCurrentMotion);
            case eMotionType::eNextMotion:
                return static_cast<s16>(mNextMotion);
            default:
                ALIVE_FATAL("Invalid motion type %d", static_cast<s32>(motionType));
        }
    }

    bool CheckForPortalAndRunJump();
    void FreeElumRes();
    void ToDeathDropFall();
    bool IsStanding();
    void FollowLift();
    void ExitShrykull(s16 bResetRingTimer);
    s16 RunTryEnterWell();
    void ChangeChantState(bool bKeepChanting);
    static ::BaseAliveGameObject* FindObjectToPossess();
    void ToDieFinal();
    void ToKnockback(s16 bUnknownSound, s16 bDelayedAnger);
    void ToIdle();
    void MoveForward();
    eAbeMotions MoveLiftUpOrDown(FP ySpeed);
    void ElumFree();
    eAbeMotions DoGameSpeak(u16 input);
    void SyncToElum(s16 elumMotion); // TODO: use elum motion enum instead
    void PickUpThrowabe_Or_PressBomb(FP fpX, s32 fpY, s16 bStandToCrouch);
    void CrouchingGameSpeak();
    void FallOnBombs(); // TODO: this has nothing to do with falling
    s16 ToLeftRightMovement();
    void MoveWithVelocity(FP speed);
    void ToNewElumSyncMotion(s32 elum_frame);
    void SetActiveControlledCharacter();
    PullRingRope* GetPullRope();
    void ElumKnockForward();
    eAbeMotions TryMountElum();
    void BulletDamage(Bullet* a2);
    s16 RunTryEnterDoor();
    bool NearDoorIsOpen();
    void IntoPortalStates();
    void TryHoist();
    eAbeMotions HandleDoAction();

    // Motions
    void Motion_0_Idle();
    void Motion_1_WalkLoop();
    void Motion_2_StandingTurn();
    void Motion_3_Fall();
    void Motion_4_WalkToIdle();
    void Motion_5_MidWalkToIdle();
    void Motion_6_WalkBegin();
    void Motion_7_Speak();
    void Motion_8_Speak();
    void Motion_9_Speak();
    void Motion_10_Speak();
    void Motion_11_Speak();
    void Motion_12_Speak();
    void Motion_13_Speak();
    void Motion_14_Speak();
    void Motion_15_Null();
    void Motion_16_HoistBegin();
    void Motion_17_HoistIdle();
    void Motion_18_HoistLand();
    void Motion_19_CrouchIdle();
    void Motion_20_CrouchToStand();
    void Motion_21_StandToCrouch();
    void Motion_22_CrouchSpeak();
    void Motion_23_CrouchSpeak();
    void Motion_24_RollBegin();
    void Motion_25_RollLoop();
    void Motion_26_RollEnd();
    void Motion_27_RunSlideStop();
    void Motion_28_RunTurn();
    void Motion_29_HopBegin();
    void Motion_30_HopMid();
    void Motion_31_HopLand();
    void Motion_32_RunJumpBegin();
    void Motion_33_RunJumpMid();
    void Motion_34_RunJumpLand();
    void Motion_35_RunLoop();
    void Motion_36_DunnoBegin();
    void Motion_37_DunnoMid();
    void Motion_38_DunnoEnd();
    void Motion_39_CrouchTurn();
    void Motion_40_RunToRoll();
    void Motion_41_StandingToRun();
    void Motion_42_SneakLoop();
    void Motion_43_WalkToSneak();
    void Motion_44_SneakToWalk();
    void Motion_45_MidWalkToSneak();
    void Motion_46_MidSneakToWalk();
    void Motion_47_SneakBegin();
    void Motion_48_SneakToIdle();
    void Motion_49_MidSneakToIdle();
    void Motion_50_WalkToRun();
    void Motion_51_MidWalkToRun();
    void Motion_52_RunToWalk();
    void Motion_53_MidRunToWalk();
    void Motion_54_RunTurnToRun();
    void Motion_55_RunTurnToWalk();
    void Motion_56_RunJumpLandRun();
    void Motion_57_RunJumpLand_Walk();
    void Motion_58_ToSpeak();
    void Motion_59_DeathDropFall();
    void Motion_60_Dead();
    void Motion_61_Respawn();
    void Motion_62_LoadedSaveSpawn();
    void Motion_63_TurnToRun();
    void Motion_64_LedgeAscend();
    void Motion_65_LedgeDescend();
    void Motion_66_LedgeHang();
    void Motion_67_ToOffScreenHoist();
    void Motion_68_LedgeHangWobble();
    void Motion_69_RingRopePullHang();
    void Motion_70_Knockback();
    void Motion_71_KnockbackGetUp();
    void Motion_72_PushWall();
    void Motion_73_RollingKnockback();
    void Motion_74_JumpIntoWell();
    void Motion_75_ToInsideOfAWellLocal();
    void Motion_76_ToWellShotOut();
    void Motion_77_WellBegin();
    void Motion_78_InsideWellLocal();
    void Motion_79_WellShotOut();
    void Motion_80_ToWellBegin();
    void Motion_81_InsideWellExpress();
    void Motion_82_WellExpressShotOut();
    void Motion_83_ToWellBegin();
    void Motion_84_ToInsideWellLocal();
    void Motion_85_ToWellShotOut();
    void Motion_86_FallLandDie();
    void Motion_87_ToFall();
    void Motion_88_HandstoneBegin();
    void Motion_89_HandstoneEnd();
    void Motion_90_GrenadeMachineUse();
    void Motion_91_FallingFromGrab();
    void Motion_92_ForceDownFromHoist();
    void Motion_93_WalkOffEdge();
    void Motion_94_RunOffEdge();
    void Motion_95_SneakOffEdge();
    void Motion_96_HopToFall();
    void Motion_97_RunJumpToFall();
    void Motion_98_LandSoft();
    void Motion_99_HoistBeginLong();
    void Motion_100_RollOffLedge();
    void Motion_101_LeverUse();

    // What Abe does with a lever whose TLV is the rectangle left..right when he stands at x (pixels), at the grid step, facing left or not: pulls it
    // from its left side (facing right) or its right side (facing left), shakes his head facing the wrong way, or is not in reach (Abe::ToLeverOrWell)
    enum class LeverUse : u8
    {
        eNotInReach,
        eWrongWay,
        eFromLeft,
        eFromRight,
    };
    // How many grid cells before an open bird portal a hop from a stand takes him into it (Motion_0_Idle; the bot asks the same)
    static constexpr s16 kCellsAHopIntoAPortal = 2;
    // The same for a running jump (CheckForPortalAndRunJump)
    static constexpr s16 kCellsARunJumpIntoAPortal = 3;
    static LeverUse LeverUseAt(s32 x, s32 tlvLeft, s32 tlvRight, const FP& gridStep, bool facingLeft);
    void Motion_102_ElumWalkLoop();
    void Motion_103_ElumIdle();
    void Motion_104_ElumRunSlideStop();
    void Motion_105_ElumRunTurn();
    void Motion_106_Null();
    void Motion_107_ElumHopBegin();
    void Motion_108_ElumHopMid();
    void Motion_109_ElumHopLand();
    void Motion_110_ElumRunJumpBegin();
    void Motion_111_ElumRunJumpMid();
    void Motion_112_ElumRunJumpLand();
    void Motion_113_ElumTurn();
    void Motion_114_ElumRunLoop();
    void Motion_115_ElumSpeak();
    void Motion_116_Null();
    void Motion_117_ElumWalkBegin();
    void Motion_118_ElumRunBegin();
    void Motion_119_Null();
    void Motion_120_ElumRunToWalk();
    void Motion_121_ElumMidRunToWalk();
    void Motion_122_ElumRunTurnToRun();
    void Motion_123_ElumRunTurnToWalk();
    void Motion_124_ElumWalkEnd();
    void Motion_125_ElumMidWalkEnd();
    void Motion_126_ElumBeesStruggling();
    void Motion_127_SlapBomb();
    void Motion_128_KnockForward();
    void Motion_129_RollingKnockForward();
    void Motion_130_KnockForwardGetUp();
    void Motion_131_LiftUseUp();
    void Motion_132_LiftUseDown();
    void Motion_133_LiftGrabBegin();
    void Motion_134_LiftGrabEnd();
    void Motion_135_LiftGrabIdle();
    void Motion_136_ElumMountEnd();
    void Motion_137_ElumUnmountBegin();
    void Motion_138_ElumUnmountEnd();
    void Motion_139_ElumMountBegin();
    void Motion_140_BeesStruggling();
    void Motion_141_BeesStrugglingOnLift();
    void Motion_142_RockThrowStandingHold();
    void Motion_143_RockThrowStandingThrow();
    void Motion_144_RockThrowStandingEnd();
    void Motion_145_RockThrowCrouchingHold();
    void Motion_146_RockThrowCrouchingThrow();
    void Motion_147_ShotRolling();
    void Motion_148_Shot();
    void Motion_149_PickupItem();
    void Motion_150_Chant();
    void Motion_151_ChantEnd();
    void Motion_152_ElumFallOffEdge();
    void Motion_153_ElumFall();
    void Motion_154_ElumLand();
    void Motion_155_ElumJumpToFall();
    void Motion_156_DoorEnter();
    void Motion_157_DoorExit();
    void Motion_158_ElumKnockback();
    void Motion_159_Idle_RubEyes();
    void Motion_160_Idle_Stretch_Arms();
    void Motion_161_Idle_Yawn();
    void Motion_162_ToShrykull();
    void Motion_163_ShrykullEnd();
    void Motion_164_PoisonGasDeath();

    bool IsEnteringOrExitingDoor() const override;
    s32 DoorId() const override;

    s16 field_10C_prev_held = 0;
    s16 field_10E_released_buttons = 0;
    AllInternalStates field_110_state = {};
    eAbeMotions field_112_prev_motion = eAbeMotions::None_m1;
    s32 field_114_gnFrame = 0;
    s32 field_118_timer = 0;
    s32 field_11C_regen_health_timer = 0;
    FP field_120_x_vel_slow_by = {};
    s32 field_12C_timer = 0;
    s16 field_130_say = -1;
    s32 field_134_auto_say_timer = 0;
    PSX_Point mContinuePointTopLeft = {};
    PSX_Point mContinuePointBottomRight = {};
    s16 mContinuePointCamera = -1;
    s16 mContinuePointPath = -1;
    EReliveLevelIds mContinuePointLevel = EReliveLevelIds::eNone;
    s16 mContinuePointZoneNumber = 0;
    s16 mContinuePointClearFromId = 0;
    s16 mContinuePointClearToId = 0;
    FP mContinuePointSpriteScale = {};
    s32 field_150_saved_ring_timer = 0; // todo: check
    s16 field_154_bSavedHaveShrykull = 0;
    Guid mFadeId = {};
    Guid field_15C_pThrowable = {};
    Guid mPullRingRope = {};
    Guid mCircularFadeId = {};
    s32 mRingPulseTimer = 0;
    s16 mHaveShrykull = 0;
    s16 field_16E_cameraIdx = 0;
    ReliveTypes mHandStoneType = {};
    relive::Path_HandStone* mHandStone = nullptr;
    relive::Path_MovieStone* mMovieStone = nullptr;
    relive::Path_BellsongStone* mBellsongStone = nullptr;
    Guid mOrbWhirlWindId = {};
    Guid field_18C_pObjToPossess = {};
    EReliveLevelIds field_190_level = EReliveLevelIds::eNone;
    s16 field_192_path = 0;
    s16 field_194_camera = 0;
    s16 field_196_door_id = 0;
    Guid mThrowable = {};
    s8 field_19C_throwable_count = 0;
    ThrowableCarry mThrowableCarry;
    s8 mThrowDirection = 0;
    PortalSubStates field_19E_portal_sub_state = PortalSubStates::eJumpingInsidePortal_0;
    IBirdPortal* field_1A0_portal = nullptr;
    // Between a restore and its VPostRestoreFromTlv: the TLV id of the portal field_1A0_portal is
    Guid mPortalLinkId = Guid{};
    bool mReturnToPreviousMotion = false;
    bool mWalkToRun = false;
    bool mSnapAbe = false;
    bool mShrivel = false;
    bool mBlockChanting = false;
    bool mLandSoft = true;
    bool mLaughAtChantEnd = false;
    bool mAbeRespawnFlipX = false;
    bool mSfxPlaying = false;
    bool mElumMountBegin = false;
    bool mElumMountEnd = false;
    bool mElumUnmountBegin = false;
    // The saved game Motion_62_LoadedSaveSpawn puts him (and Elum) back from, and whether it's the game's own (gSaveBuffer):
    // that one is where he respawns until the next checkpoint, a demo's isn't
    std::unique_ptr<SaveData> mLoadedSave;
    bool mLoadedSaveIsCheckpoint = false;
    bool mRidingElum = false;
    eAbeMotions mPreviousMotion = eAbeMotions::Motion_0_Idle;
    eAbeMotions mCurrentMotion = eAbeMotions::Motion_0_Idle;
    eAbeMotions mNextMotion = eAbeMotions::Motion_0_Idle;
    bool mbMotionChanged = false;
};

extern Abe* gAbe;
extern s16 gAbeInvulnerableCheat;
extern s16 gAbeInvisibleCheat;

bool IsAbe(BaseGameObject* pObj);

s32 Environment_SFX(EnvironmentSfx sfxId, s32 volume, s32 pitchMin, ::BaseAliveGameObject* pAliveObj, BaseMap& map);

s32 Mudokon_SFX(MudSounds idx, s32 volume, s32 pitch, ::BaseAliveGameObject* pHero, BaseMap& map);

} // namespace AO

extern BaseAliveGameObject* sControlledCharacter;
