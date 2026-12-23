#include "stdafx.h"
#include "../relive_lib/WorldStatic.hpp"
#include "GameEnderController.hpp"
#include "stdlib.hpp"
#include "DDCheat.hpp"
#include "../relive_lib/SwitchStates.hpp"
#include "../relive_lib/Events.hpp"
#include "BirdPortal.hpp"
#include "Map.hpp"
#include "PauseMenu.hpp"
#include "../relive_lib/ObjectIds.hpp"
#include "Abe.hpp"
#include "../relive_lib/GameObjects/Alarm.hpp"
#include "../relive_lib/Function.hpp"
#include "Input.hpp"
#include "QuikSave.hpp"


void CreateGameEnderController(ResourceManager& resMan, BaseMap& map)
{
    // Exit if it already exists
    for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (!pObj)
        {
            break;
        }

        if (pObj->Type() == ReliveTypes::eGameEnderController)
        {
            return;
        }
    }

    // Otherwise create one
    relive_new GameEnderController(resMan, map);
}


void GameEnderController::CreateFromSaveState(SerializedObjectData& pBuffer, ResourceManager& resMan, BaseMap& map)
{
    auto pState = pBuffer.ReadTmpPtr<GameEnderControllerSaveState>();

    auto pGameEnderController = relive_new GameEnderController(resMan, map);
    if (pGameEnderController)
    {
        pGameEnderController->mBaseGameObjectTlvInfo = pState->mObjId;
        pGameEnderController->mTimer = sGnFrame + pState->mTimer;
        pGameEnderController->mState = pState->mState;
        pGameEnderController->mEndingIndex = pState->mEndingIndex;
        pGameEnderController->mStepIndex = pState->mStepIndex;
    }
}

GameEnderController::GameEnderController(ResourceManager& resMan, BaseMap& map)
    : BaseGameObject(true, 0, resMan, map)
{
    SetType(ReliveTypes::eGameEnderController);
    mState = GameEnderControllerStates::eInit_0;
}

void GameEnderController::VScreenChanged()
{
    if (mState != GameEnderControllerStates::eInit_0)
    {
        if (gRescuedMudokons < mMap.GetLevelInfo().mMudsGoodEnding)
        {
            SwitchStates_Set(100u, 0);
        }
    }

    if (mMap.LevelChanged())
    {
        SetDead(true);
    }
}

void GameEnderController::VGetSaveState(SerializedObjectData& pSaveBuffer)
{
    GameEnderControllerSaveState data = {};

    data.mType = ReliveTypes::eGameEnderController;
    data.mObjId = mBaseGameObjectTlvInfo;
    data.mTimer = mTimer - sGnFrame;
    data.mState = mState;
    data.mEndingIndex = mEndingIndex;
    data.mStepIndex = mStepIndex;
    pSaveBuffer.Write(data);
}

void GameEnderController::VUpdate()
{
    if (EventGet(Event::kEventDeathReset))
    {
        SetDead(true);
    }

    switch (mState)
    {
        case GameEnderControllerStates::eInit_0:
            if (SwitchStates_Get(100u))
            {
                mState = GameEnderControllerStates::eDetermineEnding_1;
            }
            break;

        case GameEnderControllerStates::eDetermineEnding_1:
        {
            auto pBirdPortal = static_cast<BirdPortal*>(sObjectIds.Find_Impl(gAbe->mBirdPortalId));
            if (mForced || (pBirdPortal && pBirdPortal->mState == PortalStates::CollapseTerminators_10))
            {
                auto pAlarm = sObjectIds.Find_Impl(gAlarmObjId);
                if (pAlarm)
                {
                    pAlarm->SetDead(true);
                }

                if (pBirdPortal)
                {
                    pBirdPortal->SetDead(true);
                }
                gAbe->SetDead(true);

                BeginEnding();
            }
        }
        break;

        // What a save from before the config has: the state names the original's ending (and which screen it waits to leave)
        case GameEnderControllerStates::eBadEnding_3:
        case GameEnderControllerStates::eGoodEnding_4:
        case GameEnderControllerStates::eAngelicEnding_5:
        case GameEnderControllerStates::eAngelicEndingCredits_6:
        {
            const char* name = mState == GameEnderControllerStates::eBadEnding_3 ? "bad" : mState == GameEnderControllerStates::eGoodEnding_4 ? "good" : "perfect";
            const StoryEnding* pEnding = mMap.mStory ? mMap.mStory->FindEnding(name) : nullptr;
            if (!pEnding)
            {
                mState = GameEnderControllerStates::eFinish_2;
                break;
            }
            const auto& endings = mMap.mStory->Endings();
            mEndingIndex = static_cast<s16>(pEnding - endings.data());
            mStepIndex = mState == GameEnderControllerStates::eAngelicEndingCredits_6 ? 1 : 0;
            mState = GameEnderControllerStates::eStep_7;
        }
        break;

        case GameEnderControllerStates::eStep_7:
            if (Input().IsAnyPressed(InputCommands::eUnPause_OrConfirm) || Input().IsAnyPressed(InputCommands::eBack))
            {
                const StoryEnding* pEnding = nullptr;
                if (mMap.mStory && mEndingIndex >= 0 && mEndingIndex < static_cast<s16>(mMap.mStory->Endings().size()))
                {
                    pEnding = &mMap.mStory->Endings()[mEndingIndex];
                }
                if (pEnding && mStepIndex < static_cast<s16>(pEnding->mThen.size()))
                {
                    GoTo(pEnding->mThen[mStepIndex], false);
                    mStepIndex++;
                }
                if (!pEnding || mStepIndex >= static_cast<s16>(pEnding->mThen.size()))
                {
                    mState = GameEnderControllerStates::eFinish_2;
                }
            }
            break;

        default:
            return;
    }
}

void GameEnderController::GoTo(const StoryEnding::Step& step, bool first)
{
    std::string movies[3];
    for (size_t i = 0; i < 3 && i < step.mMovies.size(); i++)
    {
        movies[i] = step.mMovies[i];
    }
    mMap.SetActiveCam(step.mLevel, static_cast<s16>(step.mPath), static_cast<s16>(step.mCamera), first ? CameraSwapEffects::eUnknown_11 : CameraSwapEffects::eInstantChange_0, FmvIds{movies[0], movies[1], movies[2]}, 0);
    if (step.mFreeAnimations)
    {
        mMap.mFreeAllAnimAndPalts = true;
    }
}

// The ending the Mudokons rescued and killed make (the first of game_config.json's endings whose condition holds, thresholds from the level), and its first screen
void GameEnderController::BeginEnding()
{
    const LevelInfo& info = mMap.GetLevelInfo();
    const StoryEnding* pEnding = mMap.mStory ? mMap.mStory->ChooseEnding(gRescuedMudokons, gKilledMudokons, info.mMudsTotal, info.mMudsGoodEnding, info.mMudsBadEnding) : nullptr;
    if (!pEnding)
    {
        mState = GameEnderControllerStates::eFinish_2;
        return;
    }

    mEndingIndex = static_cast<s16>(pEnding - mMap.mStory->Endings().data());
    mStepIndex = 0;

    if (pEnding->mAbeInvincible >= 0)
    {
        gAbeInvincible = pEnding->mAbeInvincible != 0;
    }
    if (pEnding->mRemovePauseMenu && gPauseMenu)
    {
        gPauseMenu->SetDead(true);
        gPauseMenu = nullptr;
    }
    GoTo(pEnding->mGo, true);
    mState = GameEnderControllerStates::eStep_7;
    if (pEnding->mRestoreTally)
    {
        // The tally goes back to nothing: AE remembers no tally for a restart
        gRescuedMudokons = 0;
        gKilledMudokons = 0;
    }
    for (u16 id : pEnding->mClears)
    {
        SwitchStates_Set(id, 0);
    }
    if (pEnding->mThen.empty())
    {
        mState = GameEnderControllerStates::eFinish_2;
    }
}

void GameEnderController::ForceEnding()
{
    mForced = true;
    mState = GameEnderControllerStates::eDetermineEnding_1;
}
