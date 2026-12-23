#include "stdafx_ao.h"
#include "../relive_lib/Function.hpp"
#include "ChimeLock.hpp"
#include "../relive_lib/SerializedObjectData.hpp"
#include "Bells.hpp"
#include "../AliveLibAE/stdlib.hpp"
#include "../relive_lib/SwitchStates.hpp"
#include "Engine.hpp"
#include "Abe.hpp"
#include "Sfx.hpp"
#include "../relive_lib/GameObjects/CheatController.hpp"
#include "Math.hpp"
#include "../relive_lib/Collisions.hpp"
#include "../relive_lib/Events.hpp"
#include "MusicTrigger.hpp"
#include "Input.hpp"
#include "../relive_lib/GameObjects/Particle.hpp"
#include "../relive_lib/FatalError.hpp"
#include "Path.hpp"
#include "../relive_lib/FixedPoint.hpp"
#include "../relive_lib/ObjectIds.hpp"
#include "Map.hpp"

namespace AO {

// TODO: Index is always >=1 so first entry is redundant ??
const s32 dword_4C5054[11] = {0, 1, 10, 100, 1000, 10000, 100000, 1000000, 10000000, 100000000, 1000000000};

ChimeLock::ChimeLock(relive::Path_ChimeLock* pTlv, const Guid& tlvId, ResourceManager& resMan, BaseMap& map)
    : ::BaseAliveGameObject(0, resMan, map)
{
    SetType(ReliveTypes::eChimeLock);

    mTlvId = tlvId;

    mLoadedAnims.push_back(resMan.LoadAnimation(AnimId::Chime_Ball));
    Animation_Init(GetAnimRes(AnimId::Chime_Ball));

    GetAnimation().SetRenderLayer(Layer::eLayer_FG1_37);

    FP scale = {};
    if (pTlv->mScale == relive::reliveScale::eHalf)
    {
        scale = FP_FromDouble(0.5);
    }
    else
    {
        scale = FP_FromInteger(1);
    }

    // A restore puts the bells back itself, with the ids this keeps
    if (!mMap.mRestoringObjects)
    {
        auto pLeftBell = relive_new Bells(
            BellSize::eBig,
            FP_FromInteger(pTlv->mTopLeftX),
            FP_FromInteger(pTlv->mTopLeftY),
            scale,
            mResMan, mMap);
        if (pLeftBell)
        {
            mLeftBell = pLeftBell->mBaseGameObjectId;
        }

        auto pCenterBell = relive_new Bells(
            BellSize::eMedium,
            FP_FromInteger(pTlv->mTopLeftX),
            FP_FromInteger(pTlv->mTopLeftY),
            scale,
            mResMan, mMap);
        if (pCenterBell)
        {
            mCenterBell = pCenterBell->mBaseGameObjectId;
        }

        auto pRightBell = relive_new Bells(
            BellSize::eSmall,
            FP_FromInteger(pTlv->mTopLeftX),
            FP_FromInteger(pTlv->mTopLeftY),
            scale,
            mResMan, mMap);
        if (pRightBell)
        {
            mRightBell = pRightBell->mBaseGameObjectId;
        }

    }

    field_124_code1 = pTlv->mCode1;

    s32 code2 = pTlv->mCode2;
    if (code2)
    {
        field_120_max_idx = 0;
        while (code2 / dword_4C5054[field_120_max_idx + 1])
        {
            field_120_max_idx++;
        }
        field_124_code1 = code2 + field_124_code1 * dword_4C5054[field_120_max_idx + 1];
    }

    field_120_max_idx = 0;
    for (s32 i = 0; i < 10; i++)
    {
        if (!(field_124_code1 / dword_4C5054[field_120_max_idx + 1]))
        {
            break;
        }
        field_120_max_idx++;
    }

    field_15E_ball_angle = 0;

    mTargetY = FP_FromInteger(pTlv->mTopLeftY + 40);
    mYPos = FP_FromInteger(pTlv->mTopLeftY + 40);

    mVelY = FP_FromInteger(0);

    mTargetX = FP_FromInteger(pTlv->mTopLeftX);
    mXPos = FP_FromInteger(pTlv->mTopLeftX);

    mHasBellSong = false;
    if (SwitchStates_Get(pTlv->mPasswordSwitchId))
    {
        if (!SwitchStates_Get(pTlv->mSolveSwitchId))
        {
            mHasBellSong = true;
        }
    }

    mHitAllBells = false;

    SetPossessed(false);
    SetCanBePossessed(true);

    mSolveSwitchId = pTlv->mSolveSwitchId;

    mBallState = BallStates::eIdle_0;
    field_128_idx = 0;
    field_164_ChimeLock_num[0] = BellPositions::eNone_0;
    field_164_ChimeLock_num[1] = BellPositions::eNone_0;
    mChimeLockState = ChimeLockStates::eIdle_0;
}

void ChimeLock::SetDeadAllBells()
{
    auto pLeftBell = sObjectIds.Find(mLeftBell, ReliveTypes::eBells);
    if (pLeftBell)
    {
        pLeftBell->SetDead(true);
        mLeftBell = Guid{};
    }

    auto pCenterBell = sObjectIds.Find(mCenterBell, ReliveTypes::eBells);
    if (pCenterBell)
    {
        pCenterBell->SetDead(true);
        mCenterBell = Guid{};
    }

    auto pRightBell = sObjectIds.Find(mRightBell, ReliveTypes::eBells);
    if (pRightBell)
    {
        pRightBell->SetDead(true);
        mRightBell = Guid{};
    }
}

ChimeLock::~ChimeLock()
{
    SetDeadAllBells();

    mMap.TLV_Reset(mTlvId);
}

void ChimeLock::VScreenChanged()
{
    SetDeadAllBells();

    SetDead(true);
}

void ChimeLock::VUnPosses()
{
    SetPossessed(false);
    mChimeLockState = ChimeLockStates::eIdle_0;
    gAbe->SetActiveControlledCharacter();
    SFX_Play_Pitch(relive::SoundEffects::PossessEffect, 70, 400);
}

std::vector<s32> ChimeLock::Code() const
{
    std::vector<s32> code;
    for (s32 i = 0; i < field_120_max_idx; i++)
    {
        code.push_back(field_124_code1 / dword_4C5054[field_120_max_idx - i] % 10);
    }
    return code;
}

s16 ChimeLock::DoNote(s16 note)
{
    if ((mHasBellSong || CheatController::gVoiceCheat) && field_124_code1 / dword_4C5054[field_120_max_idx - field_128_idx] % 10 == note)
    {
        field_128_idx++;
        if (field_128_idx >= field_120_max_idx)
        {
            return 1;
        }
        return 0;
    }

    if ((!mHasBellSong && !CheatController::gVoiceCheat) || (field_124_code1 / dword_4C5054[field_120_max_idx]) != note)
    {
        field_128_idx = 0;
        return 0;
    }

    field_128_idx = 1;

    if (field_120_max_idx > 1)
    {
        return 0;
    }

    return 1;
}

void ChimeLock::SetBallTarget(FP ballTargetX, FP ballTargetY, s16 timer, s16 xSize, s16 ySize, s16 bHitBell)
{
    if (timer > 0)
    {
        const FP timerFP = FP_FromInteger(timer);

        field_160_ball_timer = timer;
        field_15E_ball_angle = 0;

        mVelX = (ballTargetX - mXPos) / timerFP;
        mVelY = (ballTargetY - mYPos) / timerFP;

        mBallStartX = mXPos;
        mBallStartY = mYPos;

        mXPosOffset = FP_FromInteger(256) / timerFP;
        mYPosOffset = FP_FromInteger(256) / timerFP;

        mXSize = xSize;
        mYSize = ySize;

        if (bHitBell)
        {
            mBallState = BallStates::eMovingToBell_1;
        }
        else
        {
            mBallState = BallStates::eMovingBackToIdle_2;
        }
    }
    else
    {
        mBallState = BallStates::eIdle_0;
    }
}

s16 ChimeLock::UpdateBall()
{
    field_15E_ball_angle++;

    switch (mBallState)
    {
        case BallStates::eIdle_0:
            mXPos = (FP_FromInteger(5) * Math_Cosine((4 * field_15E_ball_angle) & 0xFF)) + mTargetX;
            mYPos = (FP_FromInteger(3) * Math_Cosine((3 * field_15E_ball_angle) & 0xFF)) + mTargetY;
            return 0;

        case BallStates::eMovingToBell_1:
        case BallStates::eMovingBackToIdle_2:
            mBallStartX += mVelX;
            mBallStartY += mVelY;
            mXPos = (FP_FromInteger(mXSize) * Math_Cosine(FP_GetExponent(FP_FromInteger(field_15E_ball_angle) * mXPosOffset) & 0xFF)) + mBallStartX;
            mYPos = (FP_FromInteger(mYSize) * Math_Cosine(FP_GetExponent(FP_FromInteger(field_15E_ball_angle) * mYPosOffset) & 0xFF)) + mBallStartY;
            if (field_15E_ball_angle >= field_160_ball_timer)
            {
                field_15E_ball_angle = 0;

                if (mBallState == BallStates::eMovingToBell_1)
                {
                    mBallState = BallStates::eMovingBackToIdle_2;
                    return 1;
                }
                mBallState = BallStates::eIdle_0;
            }
            return 0;

        case BallStates::eNeverRead_3:
        {
            if (true)
                ALIVE_FATAL("never expected BallStates::eNeverRead_3 to be called");

            mVelY += FP_FromInteger(1);
            mYPos += mVelY;

            FP hitX = {};
            FP hitY = {};
            if (gCollisions->Raycast(
                    mXPos,
                    mVelY - mVelY,
                    mXPos,
                    mYPos,
                    &BaseAliveGameObjectCollisionLine,
                    &hitX,
                    &hitY,
                    GetSpriteScale() != FP_FromDouble(0.5) ? kFgWallsOrFloor : kBgWallsOrFloor)
                == 1)
            {
                if (BaseAliveGameObjectCollisionLine->mLineType == eLineTypes::eFloor_0 ||
                    BaseAliveGameObjectCollisionLine->mLineType == eLineTypes::eBackgroundFloor_4)
                {
                    mYPos = hitY - FP_FromInteger(1);
                    mVelY = -(mVelY * FP_FromDouble(0.4));
                }
            }
            return 0;
        }

        default:
            return 0;
    }
}

void ChimeLock::VUpdate()
{
    if (EventGet(Event::kEventDeathReset))
    {
        SetDead(true);
    }

    switch (mChimeLockState)
    {
        case ChimeLockStates::eIdle_0:
            UpdateBall();
            return;

        case ChimeLockStates::eUnused_1:
            if (UpdateBall())
            {
                mChimeLockState = ChimeLockStates::ePossessed_2;
                mBallState = BallStates::eIdle_0;
            }
            ALIVE_FATAL("never expected ChimeLockStates::eUnused_1 to be called");
            return;

        case ChimeLockStates::ePossessed_2:
            if (UpdateBall())
            {
                BellPositions Bell = field_164_ChimeLock_num[0];
                field_164_ChimeLock_num[0] = BellPositions::eNone_0;

                switch (Bell)
                {
                    case BellPositions::eLeftBell_1:
                    {
                        auto pLeftBell = sObjectIds.Find<Bells>(mLeftBell, ReliveTypes::eBells);
                        if (pLeftBell)
                        {
                            pLeftBell->Ring();
                        }

                        if (mHitAllBells)
                        {
                            SetTargetBellIfSpace(2);
                        }
                        break;
                    }

                    case BellPositions::eCenterBell_2:
                    {
                        auto pCenterBell = sObjectIds.Find<Bells>(mCenterBell, ReliveTypes::eBells);
                        if (pCenterBell)
                        {
                            pCenterBell->Ring();
                        }

                        if (mHitAllBells)
                        {
                            SetTargetBellIfSpace(3);
                        }
                        break;
                    }

                    case BellPositions::eRightBell_3:
                    {
                        auto pRightBell = sObjectIds.Find<Bells>(mRightBell, ReliveTypes::eBells);
                        if (pRightBell)
                        {
                            pRightBell->Ring();
                        }

                        if (mHitAllBells)
                        {
                            mHitAllBells = false;
                        }
                        break;
                    }
                }

                const s16 ySize = Math_RandomRange(6, 9);
                const s16 xSize = Math_RandomRange(6, 9);
                SetBallTarget(
                    mTargetX,
                    mTargetY,
                    36,
                    xSize,
                    ySize,
                    0);

                if (DoNote(static_cast<s16>(Bell)))
                {
                    mChimeLockState = ChimeLockStates::eNeverRead_6;
                    SwitchStates_Do_Operation(mSolveSwitchId, relive::reliveSwitchOp::eSetTrue);
                    VUnPosses();
                    relive_new MusicTrigger(relive::Path_MusicTrigger::MusicTriggerMusicType::eSecretAreaShort, relive::Path_MusicTrigger::TriggeredBy::eTouching, 0, 15, mResMan, mMap);
                    return;
                }
            }

            if (mBallState != BallStates::eMovingToBell_1)
            {
                switch (field_164_ChimeLock_num[0])
                {
                    case BellPositions::eLeftBell_1:
                    {
                        auto pLeftBell = sObjectIds.Find<Bells>(mLeftBell, ReliveTypes::eBells);
                        if (pLeftBell && pLeftBell->CanSmash())
                        {
                            SetBallTarget(
                                mTargetX - FP_FromInteger(35),
                                mTargetY - FP_FromInteger(4),
                                2,
                                0,
                                0,
                                1);
                        }
                        break;
                    }

                    case BellPositions::eCenterBell_2:
                    {
                        auto pCenterBell = sObjectIds.Find<Bells>(mCenterBell, ReliveTypes::eBells);
                        if (pCenterBell && pCenterBell->CanSmash())
                        {
                            SetBallTarget(
                                mTargetX - FP_FromInteger(4),
                                mTargetY - FP_FromInteger(16),
                                2,
                                0,
                                0,
                                1);
                        }
                        break;
                    }

                    case BellPositions::eRightBell_3:
                    {
                        auto pRightBell = sObjectIds.Find<Bells>(mRightBell, ReliveTypes::eBells);
                        if (pRightBell && pRightBell->CanSmash())
                        {
                            SetBallTarget(
                                mTargetX + FP_FromInteger(37),
                                mTargetY - FP_FromInteger(8),
                                2,
                                0,
                                0,
                                1);
                        }
                        break;
                    }

                    case BellPositions::eUnused_4:
                    {
                        const s16 ySize = Math_RandomRange(6, 9);
                        const s16 xSize = Math_RandomRange(6, 9);
                        SetBallTarget(
                            mTargetX,
                            mTargetY,
                            30,
                            xSize,
                            ySize,
                            1);
                        ALIVE_FATAL("never expected target bell num 4 in ChimeLockStates::ePossessed_2 to be called");
                        break;
                    }

                    default:
                        break;
                }
            }

            if (!mHasBellSong && !CheatController::gVoiceCheat)
            {
                if (!Input_IsChanting())
                {
                    mCanUnpossess = true;
                }

                if (mCanUnpossess && Input_IsChanting())
                {
                    mUnpossessionCountdown = 30;
                    mChimeLockState = ChimeLockStates::eUnPossessing_3;
                    field_134_pressed = Input().GetHeld();

                    field_164_ChimeLock_num[0] = BellPositions::eNone_0;
                    field_164_ChimeLock_num[1] = BellPositions::eNone_0;

                    SFX_Play_Pitch(relive::SoundEffects::PossessEffect, 0, -600);
                    return;
                }

                const auto pressed = Input().GetHeld();
                if (Input().IsAnyHeld(eThrowItem) && !(field_134_pressed & eThrowItem))
                {
                    SetTargetBellIfSpace(3);
                    field_134_pressed = pressed;
                    return;
                }

                if (Input().IsAnyHeld(eHop) && !(field_134_pressed & eHop))
                {
                    SetTargetBellIfSpace(2);
                    field_134_pressed = pressed;
                    return;
                }

                if (Input().IsAnyHeld(eDoAction) && !(field_134_pressed & eDoAction))
                {
                    SetTargetBellIfSpace(1);
                    field_134_pressed = pressed;
                    return;
                }

                if (Input().IsAnyHeld(eCrouchOrRoll) && !(field_134_pressed & eCrouchOrRoll))
                {
                    // hit all 3 bells from left to right
                    SetTargetBellIfSpace(1);
                    mHitAllBells = true;
                    field_134_pressed = pressed;
                    return;
                }

                if (Input().IsAnyHeld(eRight) && !(field_134_pressed & eRight))
                {
                    SetTargetBellIfSpace(3);
                    field_134_pressed = pressed;
                    return;
                }

                if (Input().IsAnyHeld(eUp) && !(field_134_pressed & eUp))
                {
                    SetTargetBellIfSpace(2);
                    field_134_pressed = pressed;
                    return;
                }

                if (Input().IsAnyHeld(eLeft) && !(field_134_pressed & eLeft))
                {
                    SetTargetBellIfSpace(1);
                    field_134_pressed = pressed;
                    return;
                }

                if (Input().IsAnyHeld(eDown) && !(field_134_pressed & eDown))
                {
                    // hit all 3 bells from left to right
                    SetTargetBellIfSpace(1);
                    mHitAllBells = true;
                }
                field_134_pressed = pressed;
                return;
            }

            if (static_cast<s32>(sGnFrame) >= field_12C_timer)
            {
                SetTargetBellIfSpace(field_124_code1 / dword_4C5054[field_120_max_idx - field_128_idx] % 10);
                field_12C_timer = MakeTimer(15);
            }
            return;

        case ChimeLockStates::eUnPossessing_3:
        {
            if (UpdateBall())
            {
                const s16 ySize = Math_RandomRange(6, 9);
                const s16 xSize = Math_RandomRange(6, 9);
                SetBallTarget(mTargetX, mTargetY, 36, xSize, ySize, 0);
            }

            if (!Input_IsChanting())
            {
                mChimeLockState = ChimeLockStates::ePossessed_2;
            }
            else
            {
                mUnpossessionCountdown--;

                if (mUnpossessionCountdown == 0)
                {
                    mChimeLockState = ChimeLockStates::eUnPossess_4;
                }
            }

            if (!(sGnFrame % 4))
            {
                return;
            }

            const FP y = mTargetY - (GetSpriteScale() * FP_FromInteger(Math_RandomRange(-20, 20)));
            const FP x = mTargetX + (GetSpriteScale() * FP_FromInteger(Math_RandomRange(-30, 30)));
            New_TintChant_Particle(
                x, y,
                GetSpriteScale(),
                Layer::eLayer_0, mResMan, mMap);
            return;
        }

        case ChimeLockStates::eUnPossess_4:
            VUnPosses();
            return;

        case ChimeLockStates::eUnused_5:
            if (UpdateBall())
            {
                mChimeLockState = ChimeLockStates::eIdle_0;
            }
            ALIVE_FATAL("never expected ChimeLockStates::eUnused_5 to be called");
            return;

        default:
            return;
    }
}


void ChimeLock::SetTargetBellIfSpace(s16 targetNum)
{
    s32 magic = 0;
    auto pChimeLock_num = &field_164_ChimeLock_num[0];

    // looks like it's just doing: field_164_ChimeLock_num[0] = static_cast<BellPositions>(targetNum);
    // everytime. the while loop looks pointless to me
    while (*pChimeLock_num != BellPositions::eNone_0)
    {
        ++magic;
        ++pChimeLock_num;
        if (magic >= ALIVE_COUNTOF(field_164_ChimeLock_num))
        {
            return;
        }
    }
    field_164_ChimeLock_num[magic] = static_cast<BellPositions>(targetNum);
}

void ChimeLock::VPossessed()
{
    mCanUnpossess = false;
    mHitAllBells = false;
    SetPossessed(true);
    mChimeLockState = ChimeLockStates::ePossessed_2;
    field_128_idx = 0;
    field_12C_timer = MakeTimer(45);
    mBallState = BallStates::eIdle_0;
    field_164_ChimeLock_num[0] = BellPositions::eNone_0;
    field_164_ChimeLock_num[1] = BellPositions::eNone_0;
}

void ChimeLock::VGetSaveState(SerializedObjectData& pSaveBuffer)
{
    // An electrocuted one is saved too: the original left it out, as the electrocution holds a pointer to it
    ChimeLockSaveState data = {};

    data.mXPos = mXPos;
    data.mYPos = mYPos;
    data.mVelX = mVelX;
    data.mVelY = mVelY;
    data.bActiveChar = (this == sControlledCharacter);

    data.mTlvId = mTlvId;
    data.mChimeLockState = static_cast<s16>(mChimeLockState);
    data.mMaxIdx = field_120_max_idx;
    data.mCode1 = field_124_code1;
    data.mCodeIdx = field_128_idx;
    data.mTimer12C = field_12C_timer;
    data.mHasBellSong = mHasBellSong;
    data.mSolveSwitchId = mSolveSwitchId;
    data.mPressed = field_134_pressed;
    data.mUnpossessionCountdown = mUnpossessionCountdown;
    data.mTargetX = mTargetX;
    data.mTargetY = mTargetY;
    data.mBallStartX = mBallStartX;
    data.mBallStartY = mBallStartY;
    data.mXPosOffset = mXPosOffset;
    data.mYPosOffset = mYPosOffset;
    data.mXSize = mXSize;
    data.mYSize = mYSize;
    data.mBallState = static_cast<s16>(mBallState);
    data.mBallAngle = field_15E_ball_angle;
    data.mBallTimer = field_160_ball_timer;
    data.mChimeLockNum0 = static_cast<s16>(field_164_ChimeLock_num[0]);
    data.mChimeLockNum1 = static_cast<s16>(field_164_ChimeLock_num[1]);
    data.mCanUnpossess = mCanUnpossess;
    data.mHitAllBells = mHitAllBells;
    data.mLeftBell = mLeftBell;
    data.mCenterBell = mCenterBell;
    data.mRightBell = mRightBell;

    pSaveBuffer.Write(data);
}

void ChimeLock::CreateFromSaveState(SerializedObjectData& pBuffer, ResourceManager& resMan, BaseMap& map)
{
    const auto pState = pBuffer.ReadTmpPtr<ChimeLockSaveState>();
    auto tlvIterator = map.TLV_From_Offset_Lvl_Cam(pState->mTlvId);
    auto pTlv = tlvIterator.GetTlvChecked<relive::Path_ChimeLock>(ReliveTypes::eChimeLock);

    auto pLock = relive_new ChimeLock(pTlv, pState->mTlvId, resMan, map);
    if (pLock)
    {

        if (pState->bActiveChar)
        {
            sControlledCharacter = pLock;
            pLock->SetPossessed(true);
        }

        pLock->mXPos = pState->mXPos;
        pLock->mYPos = pState->mYPos;
        pLock->mVelX = pState->mVelX;
        pLock->mVelY = pState->mVelY;

        pLock->mChimeLockState = static_cast<ChimeLockStates>(pState->mChimeLockState);
        pLock->field_120_max_idx = pState->mMaxIdx;
        pLock->field_124_code1 = pState->mCode1;
        pLock->field_128_idx = pState->mCodeIdx;
        pLock->field_12C_timer = pState->mTimer12C;
        pLock->mHasBellSong = pState->mHasBellSong;
        pLock->mSolveSwitchId = pState->mSolveSwitchId;
        pLock->field_134_pressed = pState->mPressed;
        pLock->mUnpossessionCountdown = pState->mUnpossessionCountdown;
        pLock->mTargetX = pState->mTargetX;
        pLock->mTargetY = pState->mTargetY;
        pLock->mBallStartX = pState->mBallStartX;
        pLock->mBallStartY = pState->mBallStartY;
        pLock->mXPosOffset = pState->mXPosOffset;
        pLock->mYPosOffset = pState->mYPosOffset;
        pLock->mXSize = pState->mXSize;
        pLock->mYSize = pState->mYSize;
        pLock->mBallState = static_cast<BallStates>(pState->mBallState);
        pLock->field_15E_ball_angle = pState->mBallAngle;
        pLock->field_160_ball_timer = pState->mBallTimer;
        pLock->field_164_ChimeLock_num[0] = static_cast<BellPositions>(pState->mChimeLockNum0);
        pLock->field_164_ChimeLock_num[1] = static_cast<BellPositions>(pState->mChimeLockNum1);
        pLock->mCanUnpossess = pState->mCanUnpossess;
        pLock->mHitAllBells = pState->mHitAllBells;
        pLock->mLeftBell = pState->mLeftBell;
        pLock->mCenterBell = pState->mCenterBell;
        pLock->mRightBell = pState->mRightBell;
    }
}

} // namespace AO
