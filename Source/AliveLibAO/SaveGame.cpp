#include "stdafx_ao.h"
#include "Abe.hpp"
#include "../relive_lib/SwitchStates.hpp"
#include "../relive_lib/Collisions.hpp"
#include "Elum.hpp"
#include "Engine.hpp"
#include "../relive_lib/GameObjects/Grenade.hpp"
#include "Input.hpp"
#include "SaveGame.hpp"
#include "MusicController.hpp"
#include "ResourceManager.hpp"
#include "../relive_lib/GameObjects/GasCountDown.hpp"
#include "nlohmann/json.hpp"
#include "../relive_lib/data_conversion/AOSaveSerialization.hpp"
#include "../relive_lib/data_conversion/data_conversion.hpp"
#include "Map.hpp"
#include "GameEnderController.hpp"
#include "QuikSave.hpp"

namespace AO {

extern s16 gRescuedMudokons;
extern s16 gKilledMudokons;

SaveData gSaveBuffer = {};

void Kill_Objects()
{
    for (s32 i = 0; i < 2; i++)
    {
        for (s32 j = 0; j < gBaseGameObjects->Size(); j++)
        {
            BaseGameObject* pObj = gBaseGameObjects->ItemAt(j);
            if (!pObj)
            {
                break;
            }

            // OG BaseGameObject name = Task ?
            //Debug_Print_Stub_48DD70("pTask = 0x%lx\n", pObjIter);

            // Kill during a reset and there are no references
            if (!pObj->GetSurviveDeathReset() && pObj->mChaseCounter == 0)
            {
                // So die
                j = gBaseGameObjects->RemoveAt(j);
                relive_delete pObj;
            }
        }
    }
}

void SaveGame::LoadFromMemory(SaveData* pData, s32 bKillObjects, BaseMap& map)
{
    TRACE_ENTRYEXIT;

    if (bKillObjects)
    {
        Kill_Objects();
    }

    // The original game's save has less than AbeSaveState (no Guid object references, no handstone/portal/well state): what
    // it doesn't have is left at AbeSaveState's defaults, as a freshly spawned Abe has them. He's placed (and Elum put
    // back) once the save's camera is loaded, by Motion_62_LoadedSaveSpawn, as the original game does.
    AbeSaveState abeState = {};
    abeState.mIsAbeControlled = true;
    abeState.mXPos = FP_FromInteger(pData->mAbe_XPos);
    abeState.mYPos = FP_FromInteger(pData->mAbe_YPos);
    abeState.mCurrentPath = pData->mCurrentPath;
    abeState.mCurrentLevel = pData->mCurrentLevel;
    abeState.mSpriteScale = pData->mAbe_SpriteScale;
    abeState.mScale = pData->mAbe_SpriteScale >= FP_FromInteger(1) ? Scale::Fg : Scale::Bg;
    abeState.mRed = 128;
    abeState.mGreen = 128;
    abeState.mBlue = 128;
    abeState.bAnimFlipX = (pData->mAbe_FlipX & 1) != 0;
    abeState.mCurrentMotion = eAbeMotions::Motion_0_Idle;
    abeState.mPreviousMotion = eAbeMotions::Motion_0_Idle;
    abeState.mNextMotion = eAbeMotions::Motion_0_Idle;
    abeState.mKnockdownMotion = eAbeMotions::None_m1;
    abeState.mCurrentFrame = pData->mAbe_CurrentFrame;
    abeState.mFrameChangeCounter = 1;
    abeState.mAnimRender = false;
    abeState.mIsDrawable = true;
    abeState.mRenderLayer = static_cast<s8>(pData->mAbe_SpriteScale == FP_FromDouble(0.5) ? Layer::eLayer_AbeMenu_Half_13 : Layer::eLayer_AbeMenu_32);
    abeState.mShadowEnabled = true;
    abeState.mHealth = FP_FromInteger(1);
    abeState.mInternalState = static_cast<s16>(pData->mAbe_StoneState);
    abeState.mGnFrame = 0;
    abeState.mTimer = pData->mAbe_Timer;
    abeState.mRegenHealthTimer = static_cast<s32>(sGnFrame);

    abeState.mContinuePointTopLeft = pData->mAbe_ContinuePointTopLeft;
    abeState.mContinuePointBottomRight = pData->mAbe_ContinuePointBottomRight;
    abeState.mContinuePointCamera = pData->mAbe_ContinuePoint_Camera;
    abeState.mContinuePointPath = pData->mAbe_ContinuePointPath;
    abeState.mContinuePointLevel = pData->mAbe_ContinuePointLevel;
    abeState.mContinuePointZoneNumber = pData->mAbe_ContinuePointZoneNumber;
    abeState.mContinuePointClearFromId = pData->mAbe_ContinuePointClearFromId;
    abeState.mContinuePointClearToId = pData->mAbe_ContinuePointClearToId;
    abeState.mContinuePointSpriteScale = pData->mAbe_ContinuePointSpriteScale;
    abeState.mSavedRingTimer = pData->mAbe_SavedRingTimer;
    abeState.mSavedHaveShrykull = pData->mAbe_SavedHaveShrykull;

    abeState.mRingPulseTimer = pData->mAbe_RingPulseTimer;
    abeState.mHaveShrykull = pData->mAbe_HaveShrykull;

    abeState.mThrowableCount = static_cast<s8>(pData->mAbe_ThrowableCount);
    abeState.mThrowableType = pData->mAbe_ThrowableType;
    abeState.mParamoniaDone = (pData->mAbe_ParamoniaDone & 1) != 0;
    abeState.mScrabaniaDone = (pData->mAbe_ScrabaniaDone & 1) != 0;
    abeState.mLandSoft = true;

    Abe::CreateFromSaveState(abeState, map.GetResourceManager(), map);

    gRescuedMudokons = pData->mRescuedMudokons;
    gKilledMudokons = pData->mKilledMudokons;

    GameEnderController::gRestartRuptureFarmsSavedMuds = pData->field_2A4_restartRuptureFarmsSavedMudokons;
    GameEnderController::gRestartRuptureFarmsKilledMuds = pData->mRestartRuptureFarmsKilledMuds;

    gAbe->mbGotShot = 0;
    gAbe->mShrivel = false;
    gAbe->StartLoadedSaveSpawn(*pData, pData == &gSaveBuffer);

    // The switches and what the level's TLVs made, put back when the save's camera loads
    static_cast<Map&>(map).PendBlyData(pData->field_2B0_pSaveBuffer, sizeof(pData->field_2B0_pSaveBuffer), pData->mLiftNumbers);

    if (pData->mDeathGasTimer)
    {
        gDeathGasTimer = static_cast<s32>(sGnFrame) - pData->mDeathGasTimer;
    }
    else
    {
        gDeathGasTimer = 0;
    }

    MusicController::static_PlayMusic(MusicController::MusicTypes::eType0, gAbe, 0, 0);

    map.SetActiveCam(
        pData->mCurrentLevel,
        pData->mCurrentPath,
        pData->mCurrentCamera,
        CameraSwapEffects::eInstantChange_0,
        {},
        1);
}

const s8 word_4BC670[6][8] = {
    {0x0F, 0x10, 0x11, 0x12, 0x13, 0x14, 0x00, 0x00},
    {0x01, 0x02, 0x03, 0x0A, 0x00, 0x00, 0x00, 0x00},
    {0x05, 0x07, 0x09, 0x0C, 0x0D, 0x00, 0x00, 0x00},
    {0x04, 0x08, 0x0B, 0x0E, 0x00, 0x00, 0x00, 0x00},
    {0x4F, 0x50, 0x51, 0x52, 0x53, 0x54, 0x55, 0x56}};

const char_type* rawLevelNames[] = {
    nullptr,
    "RuptureFarms     ",
    "Stockyard Escape ",
    "Paramonia        ",
    "Paramonian Temple",
    "Stockyard Escape ",
    "Stockyard Return ",
    nullptr,
    "Scrabania        ",
    "Scrabanian Temple",
    nullptr,
    nullptr,
    "The Boardroom    ",
    "Rupture Farms II ",
    "Paramonian Chase ",
    "Scrabania Chase  ",
};

s16 SaveGame::GetPathId(s16 pathToFind, s16* outFoundPathRow)
{
    s16 path_id = -1;
    for (s16 i = 0; i < 4; i++)
    {
        for (s32 j = 0; j < 8; j++)
        {
            const auto path = word_4BC670[i][j];
            if (!path)
            {
                break;
            }
            if (pathToFind == path)
            {
                if (outFoundPathRow)
                {
                    *outFoundPathRow = i;
                }
                return path_id;
            }
        }
    }
    return path_id;
}

void SaveGame::SaveCheckpoint(BaseMap& map)
{
    SaveToMemory(&gSaveBuffer, map);
    QuikSave::SaveCheckpoint(map);
}

void SaveGame::SaveToMemory(SaveData* pSaveData, BaseMap& map)
{
    pSaveData->mCurrentLevel = map.mCurrentLevel;
    pSaveData->mAbe_ContinuePointClearFromId = gAbe->mContinuePointClearFromId;
    pSaveData->mAbe_ContinuePointTopLeft = gAbe->mContinuePointTopLeft;
    pSaveData->mAbe_ContinuePointBottomRight = gAbe->mContinuePointBottomRight;
    pSaveData->mAbe_ContinuePointZoneNumber = gAbe->mContinuePointZoneNumber;
    pSaveData->mAbe_ContinuePointLevel = gAbe->mContinuePointLevel;
    pSaveData->mAbe_ContinuePointClearToId = gAbe->mContinuePointClearToId;
    pSaveData->mAbe_ContinuePoint_Camera = gAbe->mContinuePointCamera;
    pSaveData->mAbe_SavedRingTimer = gAbe->field_150_saved_ring_timer;
    pSaveData->mAbe_ContinuePointPath = gAbe->mContinuePointPath;
    pSaveData->mAbe_RingPulseTimer = gAbe->mRingPulseTimer;
    pSaveData->mAbe_ContinuePointSpriteScale = gAbe->mContinuePointSpriteScale;
    pSaveData->mRescuedMudokons = gRescuedMudokons;
    pSaveData->mAbe_SavedHaveShrykull = gAbe->field_154_bSavedHaveShrykull;
    pSaveData->field_2A4_restartRuptureFarmsSavedMudokons = GameEnderController::gRestartRuptureFarmsSavedMuds;
    pSaveData->mAbe_HaveShrykull = gAbe->mHaveShrykull;
    pSaveData->mCurrentPath = map.mCurrentPath;
    pSaveData->mKilledMudokons = gKilledMudokons;
    pSaveData->mCurrentCamera = map.mCurrentCamera;
    pSaveData->mRestartRuptureFarmsKilledMuds = GameEnderController::gRestartRuptureFarmsKilledMuds;
    pSaveData->mAbe_CurrentFrame = static_cast<u16>(gAbe->GetAnimation().GetCurrentFrame());
    pSaveData->mAbe_CurrentMotion = gAbe->mCurrentMotion;
    pSaveData->mAbe_XPos = FP_GetExponent(gAbe->mXPos);
    pSaveData->mAbe_YPos = FP_GetExponent(gAbe->mYPos);

    if (gAbe->BaseAliveGameObjectCollisionLine)
    {
        pSaveData->mAbe_LineType = gAbe->BaseAliveGameObjectCollisionLine->mLineType;
    }
    else
    {
        pSaveData->mAbe_LineType = eLineTypes::eFloor_0;
    }

    pSaveData->mAbe_Health = gAbe->mHealth;
    pSaveData->mAbe_FlipX = gAbe->GetAnimation().GetFlipX();
    pSaveData->mAbe_SpriteScale = gAbe->GetSpriteScale();
    pSaveData->mAbe_StoneState = static_cast<s32>(gAbe->field_110_state.raw);
    pSaveData->mAbe_GnFrame = gAbe->field_114_gnFrame;
    pSaveData->mAbe_Timer = gAbe->field_118_timer;
    pSaveData->mAbe_ThrowableCount = gAbe->field_19C_throwable_count;
    pSaveData->mAbe_ThrowableType = gAbe->mThrowableCarry.mType;
    pSaveData->mAbe_ScrabaniaDone = (SwitchStates_Get(StorySwitch::Scrabania()) != 0);
    pSaveData->mInfiniteGrenades = gInfiniteThrowables ? -1 : 0;
    pSaveData->mAbe_ParamoniaDone = (SwitchStates_Get(StorySwitch::Paramonia()) != 0);
    pSaveData->mElumExists = gElum != nullptr;

    if (gElum)
    {
        pSaveData->mControllingElum = sControlledCharacter == gElum;
        pSaveData->mElum_RespawnOnDead = gElum->mRespawnOnDead;
        pSaveData->mElum_ContinuePointRect = gElum->mContinuePointRect;
        pSaveData->mElum_PreviousContinueZonePointNumber = gElum->mPreviousContinuePointZoneNumber;
        pSaveData->mElum_AbeZoneNumber = gElum->mAbeZoneNumber;
        pSaveData->mElum_ContinuePointPath = gElum->mContinuePointPath;
        pSaveData->mElum_ContinuePointLevel = gElum->mContinuePointLevel;
        pSaveData->mElum_ContinuePointSpriteScale = gElum->mContinuePointSpriteScale;
        pSaveData->mElum_CurrentLevel = gElum->mCurrentLevel;
        pSaveData->mElum_CurrentPath = gElum->mCurrentPath;
        pSaveData->mElum_XPos = FP_GetExponent(gElum->mXPos);
        pSaveData->mElum_YPos = FP_GetExponent(gElum->mYPos);

        if (gElum->BaseAliveGameObjectCollisionLine)
        {
            pSaveData->mElum_LineType = gElum->BaseAliveGameObjectCollisionLine->mLineType;
        }
        else
        {
            pSaveData->mElum_LineType = eLineTypes::eNone_m1;
        }

        pSaveData->mElum_CurrentMotion = gElum->mCurrentMotion;
        pSaveData->mElum_FlipX = gElum->GetAnimation().GetFlipX();
        pSaveData->mElum_BrainIdx = gElum->mBrainIdx;
        pSaveData->mElum_DontFollowAbe = gElum->mDontFollowAbe;
        pSaveData->mElum_HoneyXPos = gElum->mHoneyXPos;
        pSaveData->mElum_BrainSubState = gElum->mBrainSubState;
        pSaveData->mElum_HoneyCamera = gElum->mHoneyCamera;
        pSaveData->mElum_StrugglingWithBees = gElum->mStrugglingWithBees;
        pSaveData->mElum_StungByBees = gElum->mStungByBees;
        pSaveData->mElum_Falling = gElum->mFalling;
        pSaveData->mElum_FoundHoney = gElum->mFoundHoney;
    }

    if (gDeathGasTimer)
    {
        pSaveData->mDeathGasTimer = (sGnFrame - gDeathGasTimer <= 1) ? 1 : sGnFrame - gDeathGasTimer;
    }
    else
    {
        pSaveData->mDeathGasTimer = 0;
    }
    pSaveData->mCurrentControllerIdx = Input().CurrentController() == InputObject::PadIndex::First ? 0 : 1;
    static_cast<Map&>(map).SaveBlyData(pSaveData->field_2B0_pSaveBuffer, sizeof(pSaveData->field_2B0_pSaveBuffer));
    pSaveData->mLiftNumbers = map.LiftNumbers();
}


SaveFile::Problem SaveGame::ReadText(const std::string& text, SaveFile::Unversioned unversioned, SaveData& data)
{
    auto read = std::make_unique<SaveData>();
    const SaveFile::Problem problem = SaveFile::Read(text, SaveFile::kAoSave, unversioned, [&read](const nlohmann::json& j) { from_json(j, *read); });
    if (problem == SaveFile::Problem::eNone)
    {
        data = *read;
    }
    return problem;
}

SaveFile::Problem SaveGame::CheckFile(const std::string& name, ResourceManager& resMan)
{
    LOG_INFO("Save file: %s.json", name.c_str());
    auto data = std::make_unique<SaveData>();
    const SaveFile::Problem problem = ReadText(resMan.mFs.LoadToString((name + ".json").c_str()), SaveFile::Unversioned::eRefuse, *data);
    return SaveFile::CheckPlace(problem, resMan, data->mCurrentLevel, data->mCurrentPath, data->mCurrentCamera);
}

s16 SaveGame::LoadFromFile(const std::string& name, BaseMap& map)
{
    return LoadFromJson(map.GetResourceManager().mFs.LoadToString((name + ".json").c_str()), SaveFile::Unversioned::eRefuse, map);
}

s16 SaveGame::LoadFromJson(const std::string& jsonStr, SaveFile::Unversioned unversioned, BaseMap& map)
{
    if (ReadText(jsonStr, unversioned, gSaveBuffer) != SaveFile::Problem::eNone)
    {
        return 0;
    }

    LoadFromMemory(&gSaveBuffer, 1, map);
    gSaveBuffer.mCurrentCamera = gSaveBuffer.mAbe_ContinuePoint_Camera;
    Input().SetCurrentController(InputObject::PadIndex::First);
    gSaveBuffer.mCurrentLevel = gSaveBuffer.mAbe_ContinuePointLevel;
    gSaveBuffer.mCurrentPath = gSaveBuffer.mAbe_ContinuePointPath;
    return 1;
}

std::string SaveGame::SaveToJson(BaseMap& map)
{
    SaveToMemory(&gSaveBuffer, map);
    nlohmann::json j;
    to_json(j, gSaveBuffer);
    return j.dump();
}

bool SaveGame::SaveToFile(const char_type* name)
{
    char_type buffer[40] = {};

    strcpy(buffer, name);
    strcat(buffer, ".json");

    nlohmann::json j;
    to_json(j, gSaveBuffer);

    FileSystem fs;
    return SaveJson(j, fs, buffer);
}

} // namespace AO
