#pragma once
#include "../relive_lib/ObjectInit/SligInit.hpp"

#include "../relive_lib/GameObjects/BaseAliveGameObject.hpp"
#include "../relive_lib/FatalError.hpp"
#include "../relive_lib/SaveStateBase.hpp"
#include "GameSpeak.hpp"

namespace relive
{
    struct Path_Slig;
}

class SerializedObjectData;
enum eLineTypes : s16;

namespace AO {

#define SLIG_MOTIONS_ENUM_AO(ENTRY)              \
    ENTRY(Motion_0_StandIdle)          \
    ENTRY(Motion_1_StandToWalk)        \
    ENTRY(Motion_2_Walking)            \
    ENTRY(Motion_3_StandToRun)         \
    ENTRY(Motion_4_Running)            \
    ENTRY(Motion_5_TurnAroundStanding) \
    ENTRY(Motion_6_Shoot)              \
    ENTRY(Motion_7_Falling)            \
    ENTRY(Motion_8_Unknown)            \
    ENTRY(Motion_9_SlidingToStand)     \
    ENTRY(Motion_10_SlidingTurn)       \
    ENTRY(Motion_11_SlidingTurnToWalk) \
    ENTRY(Motion_12_SlidingTurnToRun)  \
    ENTRY(Motion_13_ReloadGun)            \
    ENTRY(Motion_14_ShootToStand)      \
    ENTRY(Motion_15_SteppingToStand)   \
    ENTRY(Motion_16_StandingToStep)    \
    ENTRY(Motion_17_DepossessingAbort) \
    ENTRY(Motion_18_GameSpeak)         \
    ENTRY(Motion_19_WalkToStand)       \
    ENTRY(Motion_20_Recoil)            \
    ENTRY(Motion_21_SpeakHereBoy)      \
    ENTRY(Motion_22_SpeakHi)           \
    ENTRY(Motion_23_SpeakFreeze)       \
    ENTRY(Motion_24_SpeakGetHim)       \
    ENTRY(Motion_25_SpeakLaugh)        \
    ENTRY(Motion_26_SpeakBullshit1)    \
    ENTRY(Motion_27_SpeakLookOut)      \
    ENTRY(Motion_28_SpeakBullshit2)    \
    ENTRY(Motion_29_SpeakPanic)        \
    ENTRY(Motion_30_SpeakWhat)         \
    ENTRY(Motion_31_SpeakAIFreeze)     \
    ENTRY(Motion_32_Blurgh)            \
    ENTRY(Motion_33_Sleeping)          \
    ENTRY(Motion_34_SleepingToStand)   \
    ENTRY(Motion_35_Knockback)         \
    ENTRY(Motion_36_KnockbackToStand)  \
    ENTRY(Motion_37_Depossessing)      \
    ENTRY(Motion_38_Possess)           \
    ENTRY(Motion_39_OutToFall)         \
    ENTRY(Motion_40_FallingInitiate)   \
    ENTRY(Motion_41_LandingSoft)       \
    ENTRY(Motion_42_LandingFatal)      \
    ENTRY(Motion_43_ShootZ)            \
    ENTRY(Motion_44_ShootZtoStand)     \
    ENTRY(Motion_45_Smash)             \
    ENTRY(State_46_PullLever_46A590)         \
    ENTRY(Motion_47_LiftUp)            \
    ENTRY(Motion_48_LiftDown)          \
    ENTRY(Motion_49_LiftGrip)          \
    ENTRY(Motion_50_LiftUngrip)        \
    ENTRY(Motion_51_LiftGripping)      \
    ENTRY(Motion_52_Beat)

#define MAKE_ENUM(VAR) VAR,
enum eSligMotions
{
    None_m1 = -1,
    SLIG_MOTIONS_ENUM_AO(MAKE_ENUM)
};

struct SligResources final
{
    u8** res[17];
};

enum class SligSpeak : u8
{
    eHi_0 = 0,
    eHereBoy_1 = 1,
    eGetHim_2 = 2,
    eStay_3 = 3,
    eBullshit_4 = 4,
    eLookOut_5 = 5,
    eBullshit2_6 = 6,
    eLaugh_7 = 7,
    eFreeze_8 = 8,
    eWhat_9 = 9,
    eHelp_10 = 10,
    eBlurgh_11 = 11
};

enum class SligSfx : s8
{
    eToStand_0 = 0,
    eStandingTurn_1 = 1,
    eWalkingStep_2 = 2,
    eRunningStep_3 = 3,
    eSnooze1_4 = 4,
    eSnooze2_5 = 5,

    // These are all unused
    eHi_6 = 6,
    eHereBoy_7 = 7,
    eGetHim_8 = 8,
    eStay_9 = 9,
    eBullshit_10 = 10,
    eLookOut_11 = 11,
    eBullshit2_12 = 12,
    eLaugh_13 = 13,
    eFreeze_14 = 14,
    eWhat_15 = 15,
    eHelp_16 = 16,
    eBlurgh_17 = 17,
};

struct SligSaveState final : public SaveStateBase
{
    SligSaveState()
        : SaveStateBase(ReliveTypes::eSlig, sizeof(*this))
    { }
    FP mXPos = {};
    FP mYPos = {};
    FP mVelX = {};
    FP mVelY = {};
    FP mFallingVelxScaleFactor = {};
    s16 mCurrentPath = 0;
    EReliveLevelIds mCurrentLevel = EReliveLevelIds::eNone;
    FP mSpriteScale = {};
    Scale mScale = Scale::Fg;
    s16 mRed = 0;
    s16 mGreen = 0;
    s16 mBlue = 0;
    bool bFlipX = false;
    eSligMotions mCurrentMotion = eSligMotions::Motion_0_StandIdle;
    s32 mCurrentFrame = 0;
    u16 mFrameChangeCounter = 0;
    bool mRender = true;
    bool mDrawable = true;
    FP mHealth = {};
    eSligMotions mPreviousMotion = eSligMotions::Motion_0_StandIdle;
    eSligMotions mNextMotion = eSligMotions::Motion_0_StandIdle;
    u16 mLastLineYPos = 0;
    eLineTypes mCollisionLineType = eLineTypes::eNone_m1;
    bool bActiveChar = false;
    s16 mBrainSubState = 0;
    s16 mGameSpeakPitchMin = 0;
    s32 mTimer114 = 0;
    bool mReturnToPreviousMotion = false;
    bool mCheckedIfOffScreen = false;
    s32 mInput = 0;
    eSligMotions mNextGameSpeakMotion = eSligMotions::Motion_0_StandIdle; // field_258_next_gamespeak_motion
    s32 mTimer128 = 0;
    Guid mTlvInfo;
    s16 mResIdx = 0;
    eSligMotions mShotMotion = eSligMotions::None_m1;
    PSX_RECT mZoneRect = {};
    EReliveLevelIds mAbeLevel = EReliveLevelIds::eNone;
    s16 mAbePath = 0;
    s16 mAbeCamera = 0;
    s32 mDeathByBeingShotTimer = 0;
    s32 mExplodeTimer = 0;
    s32 mBrainStateIdx = 0;
    s16 mShootCount = 0;
    s16 mForceAliveState = 0;
    s16 mSpottedPossessedSlig = 0;
    // What the Slig was made with, which is the TLV of the bound that made it as often as its own
    Guid mMadeWithTlvInfo;
    bool mbMotionChanged = false;
    s16 mPreventDepossession = 0;
    // The positions it patrols between (the first is where it was made, which a restore can't tell)
    PSX_Point mPoints[10] = {};
    s16 mPointsCount = 0;
};

class Slig final : public ::BaseAliveGameObject
{
public:
    static constexpr AnimId sSligMotionAnimIds[54] = {
        AnimId::Slig_Idle,
        AnimId::Slig_StandToWalk,
        AnimId::Slig_Walking,
        AnimId::Slig_StandToRun,
        AnimId::Slig_Running,
        AnimId::Slig_TurnAroundStanding,
        AnimId::Slig_Shoot,
        AnimId::Slig_Idle,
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
        AnimId::Slig_LiftUp,
        AnimId::Slig_LiftDown,
        AnimId::Slig_LiftGrip,
        AnimId::Slig_LiftUngrip,
        AnimId::Slig_LiftGripping,
        AnimId::Slig_Beat,
        AnimId::None};

    Slig(relive::Path_Slig* pTlv, const Guid& tlvId, ResourceManager& resMan, BaseMap& map);
    ~Slig();

    void LoadAnimations();
    void Init(const SligInit::Result& init);

    virtual void VScreenChanged() override;
    virtual void VUpdate() override;
    virtual GameSpeakListenerBase* VListener() override
    {
        return &mListener;
    }
    virtual void VPostRestore() override;
    virtual void VRender(OrderingTable& ot) override;
    virtual void VOnTrapDoorOpen() override;
    virtual void VUnPosses() override;
    virtual void VPossessed() override;
    virtual bool VTakeDamage(BaseGameObject* pFrom) override;
    virtual void VOnTlvCollision(TlvIterator tlvIterator) override;
    virtual bool VIsFacingMe(BaseAnimatedWithPhysicsGameObject* pOther) override;
    virtual bool VOnSameYLevel(BaseAnimatedWithPhysicsGameObject* pOther) override;
    virtual void VGetSaveState(SerializedObjectData& pSaveBuffer) override;
    static void CreateFromSaveState(SerializedObjectData& pBuffer, ResourceManager& resMan, BaseMap& map);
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

    void VUpdateAnimData();
    void VShot();
    void MoveOnLine();
    void ToKnockBack();
    void PlayerControlRunningSlideStopOrTurnFrame4();
    void PlayerControlRunningSlideStopOrTurnFrame12();
    void SlowDown(FP speed);
    s16 HandlePlayerControlled();
    void OperateLift();
    s16 MainMovement();
    void Slig_SoundEffect(SligSfx sfxIdx);
    u8** ResBlockForMotion(s16 motion);
    bool VIs8_465630(eSligMotions motion);
    void ToShoot();
    void ToZShoot();
    void ShouldStillBeAlive();
    void ToAbeDead();
    void WaitOrWalk();
    s32 IsFacingEffectiveLeft(Slig* pSlig);
    void PauseALittle();
    void ToTurn();
    void ToPanicRunning();
    void ToPanic();
    void ToChase();
    void ToKilledAbe();
    s16 FindBeatTarget(s32 gridBlocks);
    s16 HandleEnemyStopper(s32 gridBlocks);
    void RespondToEnemyOrPatrol();
    void TurnOrWalk();
    void ToPanicTurn();
    void PlayerControlRunningSlideStopOrTurn(s16 last_anim_frame);
    eSligMotions GetNextMotionIncGameSpeak(u16 input);
    static bool InAnyWellRenderLayer(BaseAliveGameObject* pThis);
    static s16 IsAbeEnteringDoor(BaseAliveGameObject* pThis);
    static s16 IsWallBetween(Slig* pLeft, BaseAliveGameObject* pRight);
    static void Slig_GameSpeak_SFX(SligSpeak effectId, s32 defaultVol, s32 pitch_min, BaseAliveGameObject* pObj);
    void ToStand();
    static s16 IsInZCover(BaseAnimatedWithPhysicsGameObject* pObj);
    void CheckPlatformVanished();
    eSligMotions MoveLift(FP ySpeed);
    void GameSpeakResponse();


    // Motions
    void Motion_0_StandIdle();
    void Motion_1_StandToWalk();
    void Motion_2_Walking();
    void Motion_3_StandToRun();
    void Motion_4_Running();
    void Motion_5_TurnAroundStanding();
    void Motion_6_Shoot();
    void Motion_7_Falling();
    void Motion_8_Unknown();
    void Motion_9_SlidingToStand();
    void Motion_10_SlidingTurn();
    void Motion_11_SlidingTurnToWalk();
    void Motion_12_SlidingTurnToRun();
    void Motion_13_ReloadGun();
    void Motion_14_ShootToStand();
    void Motion_15_SteppingToStand();
    void Motion_16_StandingToStep();
    void Motion_17_DepossessingAbort();
    void Motion_18_GameSpeak();
    void Motion_19_WalkToStand();
    void Motion_20_Recoil();
    void Motion_21_SpeakHereBoy();
    void Motion_22_SpeakHi();
    void Motion_23_SpeakFreeze();
    void Motion_24_SpeakGetHim();
    void Motion_25_SpeakLaugh();
    void Motion_26_SpeakBullshit1();
    void Motion_27_SpeakLookOut();
    void Motion_28_SpeakBullshit2();
    void Motion_29_SpeakPanic();
    void Motion_30_SpeakWhat();
    void Motion_31_SpeakAIFreeze();
    void Motion_32_Blurgh();
    void Motion_33_Sleeping();
    void Motion_34_SleepingToStand();
    void Motion_35_Knockback();
    void Motion_36_KnockbackToStand();
    void Motion_37_Depossessing();
    void Motion_38_Possess();
    void Motion_39_OutToFall();
    void Motion_40_FallingInitiate();
    void Motion_41_LandingSoft();
    void Motion_42_LandingFatal();
    void Motion_43_ShootZ();
    void Motion_44_ShootZtoStand();
    void Motion_45_Smash();
    void Motion_46_ToIdle();
    void Motion_47_LiftUp();
    void Motion_48_LiftDown();
    void Motion_49_LiftGrip();
    void Motion_50_LiftUngrip();
    void Motion_51_LiftGripping();
    void Motion_52_Beat();

    // Brains
    s16 Brain_SpottedEnemy();
    s16 Brain_Paused();
    s16 Brain_EnemyDead();
    s16 Brain_KilledEnemy();
    s16 Brain_Unknown();
    s16 Brain_Sleeping();
    void WakeUp();
    s16 Brain_WakingUp();
    s16 Brain_Inactive();
    s16 Brain_Possessed();
    s16 Brain_Death();
    s16 Brain_DeathDropDeath();
    s16 Brain_ReturnControlToAbeAndDie(); // just unpossess?
    s16 Brain_PanicTurning();
    s16 Brain_PanicRunning();
    s16 Brain_PanicYelling();
    s16 Brain_Chasing();
    s16 Brain_StopChasing();
    s16 Brain_StartChasing();
    s16 Brain_Idle();
    s16 Brain_Turning();
    s16 Brain_Walking();
    s16 Brain_GetAlertedTurn();
    s16 Brain_GetAlerted();
    s16 Brain_StoppingNextToMudokon();
    s16 Brain_BeatingUp();
    s16 Brain_Discussion();
    s16 Brain_ChaseAndDisappear();
    s16 Brain_Shooting();
    s16 Brain_ZSpottedEnemy();
    s16 Brain_ZShooting();

    void BlowToGibs();

    using TBrainFn = decltype(&Slig::Brain_ZShooting);

    void SetBrain(TBrainFn fn);

    bool BrainIs(TBrainFn fn);

    s16 mBrainSubState = 0;
    s16 mGameSpeakPitchMin = 0;
    s32 field_114_timer = 0; // this timer has multiple meanings
    bool mReturnToPreviousMotion = false;
    bool mCheckedIfOffScreen = false;
    s16 mInput = 0;
    s32 field_128_timer = 0; // this timer has multiple meanings
    FP mFallingVelxScaleFactor = {};
    s16 mGameEnderPauseTime = 0;
    Guid field_134_tlvInfo;
    s16 field_138_res_idx = 0;
    eSligMotions field_13A_shot_motion = eSligMotions::Motion_0_StandIdle;
    PSX_RECT field_13C_zone_rect = {};
    // For the bot: the ends of its beat (its bounds; both 0 with none) and the frames at least that it stands at
    // an end before it turns
    // For the bot: whether it stops by a Mudokon it walks up to, to beat it (Brain_Walking: a roll of mPercentBeatMud in 256
    // each frame one is two grid cells ahead, FindBeatTarget(2))
    bool BeatsMudokons() const
    {
        return field_174_tlv && field_174_tlv->mPercentBeatMud > 0;
    }
    // For the bot's trace only: which brain it runs (1 SpottedEnemy, 2 Paused, 3 EnemyDead, 4 KilledEnemy, 5 Sleeping, 6 WakingUp, 7 Inactive,
    // 8 Possessed, 9 Death, 10 PanicTurning, 11 PanicRunning, 12 PanicYelling, 13 Chasing, 14 StopChasing, 15 StartChasing, 16 Idle, 17 Turning,
    // 18 Walking, 19 GetAlertedTurn, 20 GetAlerted, 21 StoppingNextToMudokon, 22 BeatingUp, 23 Discussion, 24 ChaseAndDisappear, 25 Shooting,
    // 26 ZSpottedEnemy, 27 ZShooting; 0 other) and its sub-state
    s32 BrainCode()
    {
        const TBrainFn fns[] = {&Slig::Brain_SpottedEnemy, &Slig::Brain_Paused, &Slig::Brain_EnemyDead, &Slig::Brain_KilledEnemy, &Slig::Brain_Sleeping, &Slig::Brain_WakingUp,
                                &Slig::Brain_Inactive, &Slig::Brain_Possessed, &Slig::Brain_Death, &Slig::Brain_PanicTurning, &Slig::Brain_PanicRunning, &Slig::Brain_PanicYelling,
                                &Slig::Brain_Chasing, &Slig::Brain_StopChasing, &Slig::Brain_StartChasing, &Slig::Brain_Idle, &Slig::Brain_Turning, &Slig::Brain_Walking,
                                &Slig::Brain_GetAlertedTurn, &Slig::Brain_GetAlerted, &Slig::Brain_StoppingNextToMudokon, &Slig::Brain_BeatingUp, &Slig::Brain_Discussion,
                                &Slig::Brain_ChaseAndDisappear, &Slig::Brain_Shooting, &Slig::Brain_ZSpottedEnemy, &Slig::Brain_ZShooting};
        for (s32 i = 0; i < static_cast<s32>(sizeof(fns) / sizeof(fns[0])); i++)
        {
            if (BrainIs(fns[i]))
            {
                return i + 1;
            }
        }
        return 0;
    }
    // For the trace: whether it shoots a Slig the player has taken over even when it has a sight delay (Path_Slig::mShootPossessedSligs)
    bool ShootsPossessedSligs() const
    {
        return field_174_tlv && field_174_tlv->mShootPossessedSligs;
    }
    s32 BrainSub() const
    {
        return mBrainSubState;
    }
    // The id of the TLV it was made from (what the map knows it by; the bot names a stopper by it)
    const Guid& VTlvId() const override
    {
        return field_174_tlv ? field_174_tlv->mId : field_134_tlvInfo;
    }
    // For the bot: it knows of Abe: its brain is one that has noticed him, heard him, hunts, chases, shoots or has killed him or panics. The brains
    // that do not are the ones of its beat and rest (Idle, Turning, Walking, Paused, Sleeping, WakingUp, Inactive, Unknown, Discussion,
    // StoppingNextToMudokon) and the ones of its end (Death, DeathDropDeath, ReturnControlToAbeAndDie, Possessed). This is the one place that lists them.
    bool KnowsOfAbe()
    {
        static const TBrainFn kKnows[] = {&Slig::Brain_SpottedEnemy, &Slig::Brain_ZSpottedEnemy, &Slig::Brain_Shooting, &Slig::Brain_ZShooting, &Slig::Brain_Chasing,
                                         &Slig::Brain_StartChasing, &Slig::Brain_StopChasing, &Slig::Brain_ChaseAndDisappear, &Slig::Brain_PanicTurning, &Slig::Brain_PanicRunning,
                                         &Slig::Brain_PanicYelling, &Slig::Brain_BeatingUp, &Slig::Brain_EnemyDead, &Slig::Brain_KilledEnemy, &Slig::Brain_GetAlertedTurn,
                                         &Slig::Brain_GetAlerted};
        for (const TBrainFn brain : kKnows)
        {
            if (BrainIs(brain))
            {
                return true;
            }
        }
        return false;
    }
    // For the bot: it has heard a noise and is turning to it or listening (Brain_GetAlertedTurn, Brain_GetAlerted): the next noise of
    // Abe's on its level, on its screen, with it facing him, is the shot (Brain_GetAlerted), whether he is in an invisible zone or not
    bool Listening()
    {
        return BrainIs(&Slig::Brain_GetAlertedTurn) || BrainIs(&Slig::Brain_GetAlerted);
    }
    // For the bot: the frames left of its stand where it is before it turns round (Brain_Idle's turn, or Brain_Walking's pause at the end of
    // its beat: PauseALittle sets the timer, Brain_Idle and Brain_Walking turn it when it runs out), 0 when it is not in that
    s32 StandFramesLeft()
    {
        return (BrainIs(&Slig::Brain_Idle) || BrainIs(&Slig::Brain_Walking)) && mCurrentMotion == eSligMotions::Motion_0_StandIdle && field_114_timer > static_cast<s32>(sGnFrame) ? field_114_timer - static_cast<s32>(sGnFrame) : 0;
    }
    // For the bot (and record_frames): the frames left on its two timers, negative once they have run out (what each is for depends on the brain)
    s32 TimerLeftA() const
    {
        return field_114_timer - static_cast<s32>(sGnFrame);
    }
    s32 TimerLeftB() const
    {
        return field_128_timer - static_cast<s32>(sGnFrame);
    }
    // For record_frames: the ends of its zone and the pauses its path gives it (left least, left most, right least, right most)
    s32 ZoneLeft() const { return field_13C_zone_rect.x; }
    s32 ZoneRight() const { return field_13C_zone_rect.w; }
    s32 PauseLeftLeast() const { return field_174_tlv->mPauseLeftMin; }
    s32 PauseLeftMost() const { return field_174_tlv->mPauseLeftMax; }
    s32 PauseRightLeast() const { return field_174_tlv->mPauseRightMin; }
    s32 PauseRightMost() const { return field_174_tlv->mPauseRightMax; }
    // For the bot: how many grid cells off a noise wakes it asleep (Brain_Sleeping)
    s32 WakeCells() const
    {
        return field_174_tlv ? field_174_tlv->mNoiseWakeUpDistance : 0;
    }
    // For the bot: the least it stands at the left end of its beat and at the right (PauseALittle)
    void BeatPauses(s32& left, s32& right) const
    {
        left = field_174_tlv ? field_174_tlv->mPauseLeftMin : 0;
        right = field_174_tlv ? field_174_tlv->mPauseRightMin : 0;
    }
    // For the bot: the most it stands at the left end of its beat and at the right (PauseALittle)
    void BeatPausesMax(s32& left, s32& right) const
    {
        left = field_174_tlv ? field_174_tlv->mPauseLeftMax : 0;
        right = field_174_tlv ? field_174_tlv->mPauseRightMax : 0;
    }
    // For the bot: it shoots from the background at what is in front of it nearer the player (ToZShoot)
    bool CanZShoot() const
    {
        return field_174_tlv && field_174_tlv->mCanZShoot;
    }
    // For the bot: whether what it does now looks for a target to shoot from the background (Brain_Idle, Brain_Walking,
    // Brain_Paused), or is about to shoot or shoots at one it has seen (Brain_ZSpottedEnemy, Brain_ZShooting), and it is
    // not behind cover itself (IsInZCover(this))
    bool LooksToZShoot()
    {
        return (BrainIs(&Slig::Brain_Idle) || BrainIs(&Slig::Brain_Walking) || BrainIs(&Slig::Brain_Paused) || BrainIs(&Slig::Brain_ZSpottedEnemy) || BrainIs(&Slig::Brain_ZShooting)) && !IsInZCover(this);
    }
    // For the bot: it is itself behind a z cover (IsInZCover(this)): then it never shoots from the background
    bool BehindCover()
    {
        return IsInZCover(this) != 0;
    }
    // For the bot: it stands out its pause, runs off and is gone (Brain_ChaseAndDisappear: the game's ender, one in AO): it looks at nothing and shoots nothing
    bool DisappearsAtOnce()
    {
        return BrainIs(&Slig::Brain_ChaseAndDisappear);
    }
    // For the bot: the frames it waits before it shoots from the background at what it has seen, and how many times
    void ZShootTiming(s32& delay, s32& times) const
    {
        delay = field_174_tlv ? field_174_tlv->mZShootDelay : 0;
        times = field_174_tlv ? field_174_tlv->mNumTimesToShoot : 0;
    }
    void Beat(s32& minX, s32& maxX, s32& pause, s32& sightDelay) const
    {
        sightDelay = field_174_tlv ? field_174_tlv->mShootOnSightDelay : 0;
        minX = field_13C_zone_rect.x;
        maxX = field_13C_zone_rect.w;
        pause = field_174_tlv ? std::min<s32>(field_174_tlv->mPauseLeftMin, field_174_tlv->mPauseRightMin) : 0;
    }
    EReliveLevelIds mAbeLevel = EReliveLevelIds::eNone;
    s16 mAbePath = 0;
    s16 mAbeCamera = 0;
    s32 field_154_death_by_being_shot_timer = 0;
    s32 mExplodeTimer = 0;
    GameSpeakListener mListener;
    relive::Path_Slig* field_174_tlv = {};
    PSX_Point field_1CC_points[10] = {};
    s16 field_1F4_points_count = 0;
    TBrainFn mBrainState = nullptr;
    s16 mShootCount = 0;
    s16 field_20C_force_alive_state = 0;
    s16 mSpottedPossessedSlig = 0;
    SligResources field_210_resources = {};
    s16 mPreventDepossession = 0;
    eSligMotions field_258_next_gamespeak_motion = eSligMotions::Motion_0_StandIdle;
    eSligMotions mPreviousMotion = eSligMotions::Motion_0_StandIdle;
    eSligMotions mCurrentMotion = eSligMotions::Motion_0_StandIdle;
    eSligMotions mNextMotion = eSligMotions::Motion_0_StandIdle;
    bool mbMotionChanged = false;
};

} // namespace AO
