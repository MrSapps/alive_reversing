#pragma once
#include "../relive_lib/ObjectInit/SligInit.hpp"

#include "../relive_lib/GameObjects/BaseAliveGameObject.hpp"
#include "../relive_lib/MapWrapper.hpp"
#include "../relive_lib/data_conversion/relive_tlvs.hpp"
#include "../relive_lib/SaveStateBase.hpp"
#include "../relive_lib/FatalError.hpp"
#include "GameSpeak.hpp"

#define SLIG_MOTIONS_ENUM_AE(ENTRY)         \
    ENTRY(Motion_0_StandIdle)          \
    ENTRY(Motion_1_StandToWalk)        \
    ENTRY(Motion_2_Walking)            \
    ENTRY(Motion_3_StandToRun)         \
    ENTRY(Motion_4_Running)            \
    ENTRY(Motion_5_TurnAroundStanding) \
    ENTRY(Motion_6_Shoot)              \
    ENTRY(Motion_7_Falling)            \
    ENTRY(Motion_8_SlidingToStand)     \
    ENTRY(Motion_9_SlidingTurn)        \
    ENTRY(Motion_10_SlidingTurnToWalk) \
    ENTRY(Motion_11_SlidingTurnToRun)  \
    ENTRY(Motion_12_ReloadGun)         \
    ENTRY(Motion_13_ShootToStand)      \
    ENTRY(Motion_14_SteppingToStand)   \
    ENTRY(Motion_15_StandingToStep)    \
    ENTRY(Motion_16_DepossessingAbort) \
    ENTRY(Motion_17_GameSpeak)         \
    ENTRY(Motion_18_WalkToStand)       \
    ENTRY(Motion_19_Recoil)            \
    ENTRY(Motion_20_SpeakHereBoy)      \
    ENTRY(Motion_21_SpeakHi)           \
    ENTRY(Motion_22_SpeakFreeze)       \
    ENTRY(Motion_23_SpeakGetHim)        \
    ENTRY(Motion_24_SpeakLaugh)        \
    ENTRY(Motion_25_SpeakBullshit1)    \
    ENTRY(Motion_26_SpeakLookOut)      \
    ENTRY(Motion_27_SpeakBullshit2)    \
    ENTRY(Motion_28_SpeakPanic)        \
    ENTRY(Motion_29_SpeakWhat)         \
    ENTRY(Motion_30_SpeakAIFreeze)     \
    ENTRY(Motion_31_Blurgh)            \
    ENTRY(Motion_32_Sleeping)          \
    ENTRY(Motion_33_SleepingToStand)   \
    ENTRY(Motion_34_Knockback)         \
    ENTRY(Motion_35_KnockbackToStand)  \
    ENTRY(Motion_36_Depossessing)      \
    ENTRY(Motion_37_Possess)           \
    ENTRY(Motion_38_OutToFall)         \
    ENTRY(Motion_39_FallingInitiate)   \
    ENTRY(Motion_40_LandingSoft)       \
    ENTRY(Motion_41_LandingFatal)      \
    ENTRY(Motion_42_ShootZ)            \
    ENTRY(Motion_43_ShootZtoStand)     \
    ENTRY(Motion_44_Smash)             \
    ENTRY(Motion_45_PullLever)         \
    ENTRY(Motion_46_LiftGrip)          \
    ENTRY(Motion_47_LiftUngrip)        \
    ENTRY(Motion_48_LiftGripping)      \
    ENTRY(Motion_49_LiftUp)            \
    ENTRY(Motion_50_LiftDown)          \
    ENTRY(Motion_51_Beat)

#define MAKE_ENUM(VAR) VAR,
enum class eSligMotions : s32
{
    eNone_m1 = -1,
    SLIG_MOTIONS_ENUM_AE(MAKE_ENUM)
};

enum class SligSfx : s16
{
    // Normal Slig
    eToStand_0 = 0,
    eStandingTurn_1 = 1,
    eWalkingStep_2 = 2,
    eRunningStep_3 = 3,
    eSnooze2_4 = 4,
    eSnooze1_5 = 5,
    eReload1_6 = 6,
    eReload2_7 = 7,

    // Flying Slig
    eThrowGrenade_8 = 8,
    ePropeller1_9 = 9,
    ePropeller2_10 = 10,
    ePropeller3_11 = 11, // Apparently unused
    eCollideWithWall1_12 = 12,
    eCollideWithWall2_13 = 13,
};

enum class LevelIds : s16;
enum eLineTypes : s16;

class Slig;
using TSligBrainFn = s16 (Slig::*)();
using TSligMotionFn = void (Slig::*)();

struct SligSaveState final : public SaveStateBase
{
    SligSaveState()
        : SaveStateBase(ReliveTypes::eSlig, sizeof(*this))
    { }
    FP field_4_xpos;
    FP field_8_ypos;
    FP field_C_velx;
    FP field_10_vely;
    s16 field_14_path_number;
    EReliveLevelIds field_16_lvl_number;
    FP field_18_sprite_scale;
    Scale field_1C_scale;
    s16 field_1E_r;
    s16 field_20_g;
    s16 field_22_b;
    // field_200_red/green/blue, which are not the colour above: that is set from the shadow zone every update
    bool mTintSaved;
    s16 mTint[3];
    s32 mListenerLastEventIdx;
    s16 field_24_bFlipX;
    eSligMotions field_26_current_motion;
    s16 field_28_current_frame;
    s16 field_2A_frame_change_counter;
    s8 field_2C_bRender;
    s8 field_2D_bDrawable;
    FP field_30_health;
    eSligMotions field_34_current_motion;
    eSligMotions field_36_next_motion;
    s16 field_38_last_line_ypos;
    eLineTypes field_3A_collision_line_type;
    s8 field_40_bActiveChar;
    s16 field_42_brain_sub_state;
    s16 field_44_pitch_min;
    s32 field_48_timer;
    bool mReturnToPreviousMotion;
    bool mCheckedIfOffScreen;
    s16 field_50_input;
    s32 field_54_timer;
    FP mFallingVelxScaleFactor;
    Guid field_5C_tlvInfo;
    s16 field_60_res_idx;
    eSligMotions field_62_shot_motion;
    PSX_RECT field_64_zone_rect;
    EReliveLevelIds field_72_return_level;
    s16 field_74_return_path;
    s16 field_76_return_camera;
    s32 field_78_death_by_being_shot_timer;
    s32 field_7C_explode_timer;
    s32 field_80_brain_state_idx;
    s32 field_8C_num_times_to_shoot;
    s16 field_90_force_alive_state;
    s16 field_92_spotted_possessed_slig;
    Guid field_94_glukkon_id;
    s16 field_98_state_after_speak;
    s16 field_9A_attention_timeout;
    s16 field_9E_next_command_arg1;
    s16 field_A0_cmd_idx;
    bool mFollowGlukkon;
    bool mStoppedForLeverOrLift;
    bool mGlukkonCalledAllOYa;
    bool mHeardGlukkon;
    // False for a save from the original game's, which has neither
    bool mPreviousMotionSaved;
    s32 mPreviousMotion;
    bool mbMotionChanged;
    s16 mPreventDepossession;
    s32 mNextGameSpeakMotion;
    // field_50_input is the PSX button form, which loses the keyboard bits the brain also reads
    s32 mInput;
    s16 mPointsCount;
    s16 mPointsX[10];
    s16 mPointsY[10];
};

enum class GameSpeakEvents : s16;

class LiftPoint;

class Slig final : public BaseAliveGameObject
{
public:
    static constexpr AnimId sSligAnimIdTable[52] = {
        AnimId::Slig_Idle,
        AnimId::Slig_StandToWalk,
        AnimId::Slig_Walking,
        AnimId::Slig_StandToRun,
        AnimId::Slig_Running,
        AnimId::Slig_TurnAroundStanding,
        AnimId::Slig_Shoot,
        AnimId::Slig_Idle,
        AnimId::Slig_SlidingToStand,
        AnimId::Slig_SlidingTurn,
        AnimId::Slig_SlidingTurnToWalk,
        AnimId::Slig_SlidingTurnToRun,
        AnimId::Slig_ReloadGun,
        AnimId::Slig_ShootToStand,
        AnimId::Slig_SteppingToStand,
        AnimId::Slig_StandingToStep,
        AnimId::Slig_Idle,
        AnimId::Slig_Gamespeak,
        AnimId::Slig_WalkToStand,
        AnimId::Slig_Recoil,
        AnimId::Slig_Speak1,
        AnimId::Slig_Speak2,
        AnimId::Slig_Speak3,
        AnimId::Slig_Speak4,
        AnimId::Slig_Speak1,
        AnimId::Slig_Speak2,
        AnimId::Slig_Speak3,
        AnimId::Slig_Speak4,
        AnimId::Slig_Speak1,
        AnimId::Slig_Speak2,
        AnimId::Slig_Speak3,
        AnimId::Slig_Speak4,
        AnimId::Slig_Sleeping,
        AnimId::Slig_SleepingToStand,
        AnimId::Slig_Knockback,
        AnimId::Slig_KnockbackToStand,
        AnimId::Slig_PossessShake,
        AnimId::Slig_PossessShake,
        AnimId::Slig_OutToFall,
        AnimId::Slig_FallingInitiate,
        AnimId::Slig_LandingSoft,
        AnimId::Slig_LandingFatal,
        AnimId::Slig_ShootZ,
        AnimId::Slig_ShootZtoStand,
        AnimId::Slig_Smash,
        AnimId::Slig_PullLever,
        AnimId::Slig_LiftGrip,
        AnimId::Slig_LiftUngrip,
        AnimId::Slig_LiftGripping,
        AnimId::Slig_LiftUp,
        AnimId::Slig_LiftDown,
        AnimId::Slig_Beat};

    Slig(relive::Path_Slig* pTlv, const Guid& tlvId, ResourceManager& resMan, BaseMap& map);
    ~Slig();

    void LoadAnimations();
    virtual void VUpdate() override;
    virtual void VPostRestore() override;

    virtual void VRender(OrderingTable& ot) override;

    virtual void VScreenChanged() override;
    virtual void VPossessed() override;
    virtual void VUnPosses() override;
    virtual void VOnTlvCollision(TlvIterator tlvIterator) override;
    virtual void VOnTrapDoorOpen() override;
    virtual bool VTakeDamage(BaseGameObject* pFrom) override;

    virtual bool VIsFacingMe(BaseAnimatedWithPhysicsGameObject* pOther) override;
    virtual bool VOnSameYLevel(BaseAnimatedWithPhysicsGameObject* pOther) override;
    virtual void VGetSaveState(SerializedObjectData& pSaveBuffer) override;
    virtual GameSpeakListener* VListener() override
    {
        return &mListener;
    }
    virtual std::vector<NotStateMemory> VNotStateMemory() override;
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
    static void CreateFromSaveState(SerializedObjectData& pBuffer, ResourceManager& resMan, BaseMap& map);
    static s16 IsAbeEnteringDoor(BaseAliveGameObject* pThis);

    bool vUnderGlukkonCommand_4B1760();
    void SetBrain(TSligBrainFn fn);
    bool BrainIs(TSligBrainFn fn);

    void Motion_0_StandIdle();
    void Motion_1_StandToWalk();
    void Motion_2_Walking();
    void Motion_3_StandToRun();
    void Motion_4_Running();
    void Motion_5_TurnAroundStanding();
    void Motion_6_Shoot();
    void Motion_7_Falling();
    void Motion_8_SlidingToStand();
    void Motion_9_SlidingTurn();
    void Motion_10_SlidingTurnToWalk();
    void Motion_11_SlidingTurnToRun();
    void Motion_12_ReloadGun();
    void Motion_13_ShootToStand();
    void Motion_14_SteppingToStand();
    void Motion_15_StandingToStep();
    void Motion_16_DepossessingAbort();
    void Motion_17_GameSpeak();
    void Motion_18_WalkToStand();
    void Motion_19_Recoil();
    void Motion_20_SpeakHereBoy();
    void Motion_21_SpeakHi();
    void Motion_22_SpeakFreeze();
    void Motion_23_SpeakGetHim();
    void Motion_24_SpeakLaugh();
    void Motion_25_SpeakBullshit1();
    void Motion_26_SpeakLookOut();
    void Motion_27_SpeakBullshit2();
    void Motion_28_SpeakPanic();
    void Motion_29_SpeakWhat();
    void Motion_30_SpeakAIFreeze();
    void Motion_31_Blurgh();
    void Motion_32_Sleeping();
    void Motion_33_SleepingToStand();
    void Motion_34_Knockback();
    void Motion_35_KnockbackToStand();
    void Motion_36_Depossessing();
    void Motion_37_Possess();
    void Motion_38_OutToFall();
    void Motion_39_FallingInitiate();
    void Motion_40_LandingSoft();
    void Motion_41_LandingFatal();
    void Motion_42_ShootZ();
    void Motion_43_ShootZtoStand();
    void Motion_44_Smash();
    void Motion_45_PullLever();
    void Motion_46_LiftGrip();
    void Motion_47_LiftUngrip();
    void Motion_48_LiftGripping();
    void Motion_49_LiftUp();
    void Motion_50_LiftDown();
    void Motion_51_Beat();

    s16 Brain_Empty();
    s16 Brain_0_Death();
    s16 Brain_1_ReturnControlToAbeAndDie();
    s16 Brain_2_Possessed();
    s16 Brain_3_DeathDropDeath();

    s16 Brain_4_ListeningToGlukkon();
    s16 Brain_ListeningToGlukkon_LostAttention();
    s16 Brain_ListeningToGlukkon_Shooting();
    s16 Brain_ListeningToGlukkon_StoppingOnLift(class PlatformBase* pPlatformObj);
    s16 Brain_ListeningToGlukkon_PullingLever();
    s16 Brain_ListenToGlukkon_StoppingNextToLever();
    s16 Brain_ListenToGlukkon_Speaking();
    s16 Brain_ListenToGlukkon_NextLever(BaseAliveGameObject* pGlukkonObj);
    s16 Brain_ListenToGlukkon_Moving(BaseAliveGameObject* pGlukkonObj);
    s16 Brain_ListenToGlukkon_IdleListen(BaseAliveGameObject* pGlukkonObj, class PlatformBase* pPlatformObj);
    s16 Brain_ListenToGlukkon_GettingAttention(BaseAliveGameObject* pGlukkonObj);

    s16 Brain_7_SpottedEnemy();
    s16 Brain_10_EnemyDead();
    s16 Brain_11_KilledEnemy();
    s16 Brain_12_PanicTurning();
    s16 Brain_13_PanicRunning();
    s16 Brain_14_PanicYelling();
    s16 Brain_15_Idle();
    s16 Brain_16_StopChasing();
    s16 Brain_17_Chasing();
    s16 Brain_18_StartChasing();
    s16 Brain_19_Turning();
    s16 Brain_20_StoppingNextToMudokon();
    s16 Brain_21_Walking();
    s16 Brain_22_GetAlertedTurn();
    s16 Brain_23_GetAlerted();
    s16 Brain_24_BeatingUp();
    s16 Brain_25_DiscussionWhat();
    s16 Brain_28_ZShooting();
    s16 Brain_29_Shooting();
    s16 Brain_30_ZSpottedEnemy();
    s16 Brain_31_WakingUp();
    s16 Brain_32_Inactive();
    s16 Brain_33_Paused();
    s16 Brain_34_Sleeping();
    s16 Brain_35_ChaseAndDisappear();

private:
    void Init(const SligInit::Result& init);
    void VShot();
    void VUpdateAnimData();
    void HandleDDCheat();
    void WakeUp();
    void ShouldStillBeAlive();
    void ToTurn();
    void RespondWithWhat();
    void ToShoot();
    void ToZShoot();
    void PauseALittle();
    void ToStand();
    void BlowToGibs();
    s16 MainMovement();

    enum class MovementDirection
    {
        eLeft = 0,
        eRight = 1
    };

    void PullLever();
    void ShootOrShootZ();
    s16 ToShootZ();
    s16 LeftRigtMovement(MovementDirection direction);
    s16 GrabNearbyLift();
    s16 HandlePlayerControlled();
    eSligMotions GetNextMotionIncGameSpeak(s32 input);
    void WaitOrWalk();
    void ToAbeDead();
    void ToUnderGlukkonCommand();
    void ToKilledAbe();
    bool IsWallBetween(BaseAliveGameObject* pLeft, BaseAliveGameObject* pRight);
    GameSpeakEvents LastGlukkonSpeak();
    s16 ListenToGlukkonCommands();
    void PlatformCollide();
    void ToKnockBack();
    void TurnOrSayWhat();
    void GameSpeakResponse();
    void GoAlertedOrSayWhat();
    static s32 IsFacingEffectiveLeft(Slig* pSlig);
    void MoveOnLine();
    void PlayerControlStopWalkingIfRequired();
    void CheckPlatformVanished();
    eSligMotions MoveLift(FP ySpeed);
    void SlowDown(FP speed);
    void ToChase();
    s16 HandleEnemyStopper(s32 gridBlocks);
    void ToPanic();
    void ToPanicTurn();
    static s16 SligStableDelay();

    // TODO: AO has a helper function
    void PlayerControlRunningSlideStopOrTurnFrame12();
    void PlayerControlRunningSlideStopOrTurnFrame4();

    BaseAliveGameObject* FindBeatTarget(s32 gridBlocks);
    void TurnOrWalk();
    void ToPanicRunning();
    void RespondToEnemyOrPatrol();
    s16 FindLever();
    s16 NearOrFacingActiveChar(BaseAliveGameObject* pObj);
    static s16 IsInZCover(BaseAliveGameObject* pObj);
    static bool InAnyWellRenderLayer(BaseAliveGameObject* pThis);
    void NextGlukkonCommand(s16 speakTableIndex, s16 responseState);
    s16 HeardGlukkonToListenTo(GameSpeakEvents glukkonSpeak);
    s16 FindLiftPoint();
    bool StandsToSendALift(const class PlatformBase* pPlatformObj) const;
    AnimId MotionToAnimId(eSligMotions motion);

public:
    // For the bot: the ends of its beat (its bounds; both 0 with none) and from how many grid cells off a noise
    // wakes it, and the frames it waits before it shoots at what it has seen
    void Beat(s32& minX, s32& maxX, s32& wakeCells, s32& sightDelay) const
    {
        sightDelay = mSligTlv.mShootOnSightDelay;
        minX = field_138_zone_rect.x;
        maxX = field_138_zone_rect.w;
        wakeCells = mSligTlv.mNoiseWakeUpDistance;
    }
    // For the bot: it shoots from the background at what is in front of it nearer the player
    bool CanZShoot() const
    {
        return mSligTlv.mCanZShoot;
    }
    // For the bot: whether what it does now looks for a target to shoot from the background (Brain_15_Idle,
    // Brain_21_Walking and Brain_33_Paused do; Brain_32_Inactive and its turn do not), or is about to shoot or shoots
    // at one it has seen (Brain_30_ZSpottedEnemy, Brain_28_ZShooting), and it is not behind a crate itself
    // (IsInZCover(this): then it does not shoot)
    bool LooksToZShoot()
    {
        return (BrainIs(&Slig::Brain_15_Idle) || BrainIs(&Slig::Brain_21_Walking) || BrainIs(&Slig::Brain_33_Paused) || BrainIs(&Slig::Brain_30_ZSpottedEnemy) || BrainIs(&Slig::Brain_28_ZShooting)) && !IsInZCover(this);
    }
    // For the bot: the frames left of its pause at the end of its beat (0 when not in it)
    s32 PauseFramesLeft()
    {
        return BrainIs(&Slig::Brain_32_Inactive) && field_120_timer > static_cast<s32>(sGnFrame) ? field_120_timer - static_cast<s32>(sGnFrame) : 0;
    }
    // For the bot: the frames left of its stand where it is before it turns round (Brain_15_Idle, PauseALittle: a Slig
    // whose beat has no room to walk turns on the spot), 0 when it is not in that
    s32 IdleFramesLeft()
    {
        return BrainIs(&Slig::Brain_15_Idle) && mCurrentMotion == eSligMotions::Motion_0_StandIdle && field_120_timer > static_cast<s32>(sGnFrame) ? field_120_timer - static_cast<s32>(sGnFrame) : 0;
    }
    // For the bot: it stands in its pause for a noise, with no timer running (Brain_33_Paused)
    bool WaitsForANoise()
    {
        return BrainIs(&Slig::Brain_33_Paused);
    }
    // For the bot: the frames it waits before it shoots from the background at what it has seen, and how many times
    void ZShootTiming(s32& delay, s32& times) const
    {
        delay = mSligTlv.mZShootDelay;
        times = mSligTlv.mNumTimesToShoot;
    }
    // For the bot: the frames at least that it stands at an end of its beat before it turns
    s32 BeatPause() const
    {
        return mSligTlv.mPauseLeftMin < mSligTlv.mPauseRightMin ? mSligTlv.mPauseLeftMin : mSligTlv.mPauseRightMin;
    }
    // For the bot: the frames at least that it stands at the left end of its beat, and at the right one
    void BeatPauses(s32& left, s32& right) const
    {
        left = mSligTlv.mPauseLeftMin;
        right = mSligTlv.mPauseRightMin;
    }
    // ... and the longest they can be (PauseALittle: the least and a random part of the rest)
    void BeatPausesMax(s32& left, s32& right) const
    {
        left = mSligTlv.mPauseLeftMax > mSligTlv.mPauseLeftMin ? mSligTlv.mPauseLeftMax : mSligTlv.mPauseLeftMin;
        right = mSligTlv.mPauseRightMax > mSligTlv.mPauseRightMin ? mSligTlv.mPauseRightMax : mSligTlv.mPauseRightMin;
    }
    // For the bot: it knows of Abe: its brain is one that has spotted him, heard him, chases, shoots, beats, has killed or panics. The brains that do
    // not are the ones of its beat and rest (Idle, Turning, Walking, Paused, Sleeping, WakingUp, Inactive, DiscussionWhat, StoppingNextToMudokon,
    // ListeningToGlukkon) and the ones of its end (Death, DeathDropDeath, ReturnControlToAbeAndDie, Possessed). The one place that lists them.
    bool KnowsOfAbe()
    {
        static const TSligBrainFn kKnows[] = {&Slig::Brain_7_SpottedEnemy, &Slig::Brain_30_ZSpottedEnemy, &Slig::Brain_29_Shooting, &Slig::Brain_28_ZShooting, &Slig::Brain_17_Chasing,
                                              &Slig::Brain_18_StartChasing, &Slig::Brain_16_StopChasing, &Slig::Brain_35_ChaseAndDisappear, &Slig::Brain_12_PanicTurning,
                                              &Slig::Brain_13_PanicRunning, &Slig::Brain_14_PanicYelling, &Slig::Brain_24_BeatingUp, &Slig::Brain_10_EnemyDead, &Slig::Brain_11_KilledEnemy,
                                              &Slig::Brain_22_GetAlertedTurn, &Slig::Brain_23_GetAlerted};
        for (const TSligBrainFn brain : kKnows)
        {
            if (BrainIs(brain))
            {
                return true;
            }
        }
        return false;
    }
    // For the bot: while it shoots, the frames until the trigger still held kicks it back (Motion_6_Shoot)
    s32 KicksBackIn() const
    {
        return field_12C_timer - static_cast<s32>(sGnFrame);
    }
    // For the bot: it has heard a noise and turns to it or listens (Brain_22_GetAlertedTurn, Brain_23_GetAlerted)
    bool Listening()
    {
        return BrainIs(&Slig::Brain_22_GetAlertedTurn) || BrainIs(&Slig::Brain_23_GetAlerted);
    }
    // For the bot: it listens to a Glukkon, stands and waits for its next word; and what a "do it" would have it do then: the lever it would pull (its TLV's
    // id; none in reach: an empty one), or whether it would send the lift it stands on
    bool AwaitsAGlukkonsWord();
    // It fires because a Glukkon told it to: it hears nothing until it has done (each word said meanwhile is lost)
    bool FiresOnAGlukkonsWord();
    Guid LeverOnDoIt();
    bool SendsItsLiftOnDoIt();
    // For the bot: asleep, shooting forwards or from the background, by its own motion
    bool Asleep() const
    {
        return mCurrentMotion == eSligMotions::Motion_32_Sleeping;
    }
    bool Shoots() const
    {
        return mCurrentMotion == eSligMotions::Motion_6_Shoot || mCurrentMotion == eSligMotions::Motion_42_ShootZ;
    }
    // For the bot: at a chant it runs for it (it has a time set to panic for)
    bool PanicsAtAChant() const
    {
        return mSligTlv.mPanicTimeout != 0;
    }
    EReliveLevelIds mAbeLevel = EReliveLevelIds::eNone;
    s16 mAbePath = 0;
    s16 mAbeCamera = 0;
    s16 mBrainSubState = 0;
    eSligMotions mPreviousMotion = eSligMotions::Motion_0_StandIdle;
    eSligMotions mCurrentMotion = eSligMotions::Motion_0_StandIdle;
    eSligMotions mNextMotion = eSligMotions::Motion_0_StandIdle;
    bool mbMotionChanged = false;

private:
    Guid field_118_tlvInfo;
    s16 field_11E_pitch_min = 0;
    s32 field_120_timer = 0; // this timer has multiple meanings
    bool mReturnToPreviousMotion = false;
    bool mCheckedIfOffScreen = false;
    s32 mInput = 0;
    s32 field_12C_timer = 0; // this timer has multiple meanings
    FP mFallingVelxScaleFactor = {};
    eSligMotions field_136_shot_motion = eSligMotions::Motion_0_StandIdle;
    PSX_RECT field_138_zone_rect = {};
    s32 field_14C_death_by_being_shot_timer = 0;
    s32 field_150_explode_timer = 0;
    TSligBrainFn mBrainState = nullptr;
    s16 field_158_num_times_to_shoot = 0;
    s16 field_15C_force_alive_state = 0;
    s16 field_15E_spotted_possessed_slig = 0;
    GameSpeakListener mListener;
    s16 field_200_red = 0;
    s16 field_202_green = 0;
    s16 field_204_blue = 0;
    Guid field_208_glukkon_obj_id;
    s16 field_20C_state_after_speak = 0;
    s16 field_20E_attention_timeout = 0;
    s16 field_212_next_command_arg1 = 0;
    s16 field_214_cmd_idx = 0;
    bool mFollowGlukkon = false;
    bool mStoppedForLeverOrLift = false;
    bool mGlukkonCalledAllOYa = false;
    bool mHeardGlukkon = false;
    relive::Path_Slig mSligTlv = {};
    PSX_Point field_268_points[10] = {};
    s16 field_290_points_count = 0;
    s16 mPreventDepossession = 0;
    eSligMotions field_294_next_gamespeak_motion = eSligMotions::Motion_0_StandIdle;
};

void Animation_OnFrame_Slig(BaseGameObject* pObj, u32&, const IndexedPoint& point, ResourceManager& resMan, BaseMap& map);
void Slig_SoundEffect(SligSfx effect, BaseAliveGameObject* pObj);

void renderWithGlowingEyes(OrderingTable& ot, BaseAliveGameObject* actor);
