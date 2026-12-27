#include "stdafx_ao.h"
#include "../relive_lib/Function.hpp"
#include "GameEnderController.hpp"
#include "../AliveLibAE/stdlib.hpp"
#include "Map.hpp"
#include "../relive_lib/Events.hpp"
#include "Abe.hpp"
#include "Input.hpp"
#include "../relive_lib/GameObjects/ThrowableArray.hpp"
#include "../relive_lib/SwitchStates.hpp"
#include "Input.hpp"
#include "DDCheat.hpp"
#include "PauseMenu.hpp"
#include "Engine.hpp"
#include "../relive_lib/GameObjects/Grenade.hpp"
#include "../relive_lib/GameObjects/GasCountDown.hpp"
#include "../relive_lib/SerializedObjectData.hpp"

namespace AO {

WorldStatic<s16> GameEnderController::gRestartRuptureFarmsKilledMuds("AO.GameEnderController.gRestartRuptureFarmsKilledMuds", 0);
WorldStatic<s16> GameEnderController::gRestartRuptureFarmsSavedMuds("AO.GameEnderController.gRestartRuptureFarmsSavedMuds", 0);

void GameEnderController::CreateGameEnderController(ResourceManager& resMan, BaseMap& map)
{
    relive_new GameEnderController(resMan, map);
}

GameEnderController::GameEnderController(ResourceManager& resMan, BaseMap& map)
    : BaseGameObject(true, 0, resMan, map)
{
    SetType(ReliveTypes::eGameEnderController);
    mState = GameEnderControllerStates::eInit_0;
}

void GameEnderController::VScreenChanged()
{
    if (mMap.LevelChanged())
    {
        SetDead(true);
    }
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
            if (gSwitchStates.mData[kEndSwitchId])
            {
                mState = GameEnderControllerStates::eDetermineEnding_1;
                mTimer = MakeTimer(50);
            }
            break;

        case GameEnderControllerStates::eDetermineEnding_1:
            if (mTimer <= static_cast<s32>(sGnFrame))
            {
                // Wait for murdering everyone to finish
                if (gAbe->mCurrentMotion != eAbeMotions::Motion_162_ToShrykull && gAbe->mCurrentMotion != eAbeMotions::Motion_163_ShrykullEnd)
                {
                    // Kill certain types of objects to prevent them appearing on the ending screen or crashing the game
                    // by trying to use the sControlledCharacter pointer.
                    for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
                    {
                        BaseGameObject* pObjIter = gBaseGameObjects->ItemAt(i);
                        if (!pObjIter)
                        {
                            break;
                        }

                        if (pObjIter->Type() == ReliveTypes::eParticleBurst || pObjIter->Type() == ReliveTypes::eAlarm || pObjIter->Type() == ReliveTypes::eUXB || pObjIter->Type() == ReliveTypes::eMeatSaw || pObjIter->Type() == ReliveTypes::eSlig || // EvenWurst Wieners fix - uses these extra objects that need to be deleted
                            pObjIter->Type() == ReliveTypes::eSligSpawner || pObjIter->Type() == ReliveTypes::eSlog)
                        {
                            pObjIter->SetDead(true);
                        }
                    }

                    BeginEnding();
                }
            }
            break;

        case GameEnderControllerStates::eStep_5:
            if (Input().IsAnyPressed(InputCommands::eCrouchOrRoll))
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

void GameEnderController::VGetSaveState(SerializedObjectData& pSaveBuffer)
{
    GameEnderControllerSaveState data = {};
    data.mTimer = mTimer;
    data.mEndingIndex = mEndingIndex;
    data.mStepIndex = mStepIndex;
    data.mState = mState;
    pSaveBuffer.Write(data);
}

void GameEnderController::CreateFromSaveState(SerializedObjectData& pBuffer, ResourceManager& resMan, BaseMap& map)
{
    const GameEnderControllerSaveState& state = *pBuffer.ReadTmpPtr<GameEnderControllerSaveState>();
    GameEnderController* pEnder = relive_new GameEnderController(resMan, map);
    pEnder->mTimer = state.mTimer;
    pEnder->mEndingIndex = state.mEndingIndex;
    pEnder->mStepIndex = state.mStepIndex;
    pEnder->mState = state.mState;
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

    if (pEnding->mStopGas)
    {
        // Stop the death timer
        gDeathGasTimer = 0;
    }
    if (pEnding->mInfiniteThrowables >= 0)
    {
        gInfiniteThrowables = pEnding->mInfiniteThrowables != 0;
    }
    if (pEnding->mClearRestartTally)
    {
        gRestartRuptureFarmsKilledMuds = 0;
        gRestartRuptureFarmsSavedMuds = 0;
    }
    if (pEnding->mRemovePauseMenu && gPauseMenu)
    {
        gPauseMenu->SetDead(true);
        gPauseMenu = nullptr;
    }
    if (pEnding->mGiveThrowable && !gThrowableArray)
    {
        gThrowableArray = relive_new ThrowableArray(mResMan, mMap);
        if (gThrowableArray)
        {
            gThrowableArray->Add(1);
        }
    }
    if (pEnding->mRestoreTally)
    {
        gKilledMudokons = gRestartRuptureFarmsKilledMuds;
        gRescuedMudokons = gRestartRuptureFarmsSavedMuds;
    }
    if (pEnding->mKillAbe)
    {
        gAbe->SetDead(true);
    }
    for (u16 id : pEnding->mClears)
    {
        SwitchStates_Set(id, 0);
    }

    GoTo(pEnding->mGo, true);
    mState = pEnding->mThen.empty() ? GameEnderControllerStates::eFinish_2 : GameEnderControllerStates::eStep_5;
}

} // namespace AO
