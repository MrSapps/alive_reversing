#include "Engine.hpp"
#include "SwitchStates.hpp"
#include "StateHash.hpp"
#include "GameObjects/Dove.hpp"
#include "GameObjects/Leaf.hpp"
#include "relive_config.h"
#include "Automation.hpp"
#include "SoundDebug.hpp"
#include "Sound/Ps1SoundData.hpp"
#include "Renderer/FrameStatsOverlay.hpp"
#include "GameType.hpp"
#include "data_conversion/data_conversion_ui.hpp"
#include "PsxDisplay.hpp"
#include "BaseGameAutoPlayer.hpp"
#include "Sys.hpp"
#include "Window.hpp"
#include "GameObjects/Particle.hpp"
#include "WorldStatic.hpp"
#include "../AliveLibAE/PsxRender.hpp"

#include "CommandLineOptions.hpp"
#include "Renderer/IRenderer.hpp"
#include "DisplaySettings.hpp"
#include "IniFile.hpp"
#include "Function.hpp"

#include "../relive_lib/Sys.hpp"
#include "../AliveLibAE/Input.hpp"
#include "../relive_lib/Psx.hpp"
#include "../relive_lib/DynamicArray.hpp"
#include "../relive_lib/Sound/SDLSoundSystem.hpp"
#include "AmbientSound.hpp"
#include "../relive_lib/PsxDisplay.hpp"
#include "../AliveLibAE/Map.hpp"
#include "../relive_lib/GameObjects/ScreenManager.hpp"
#include "../AliveLibAE/PauseMenu.hpp"
#include "../AliveLibAE/GameSpeak.hpp"
#include "../AliveLibAE/DDCheat.hpp"
#include "../relive_lib/Sound/Midi.hpp"
#include <fstream>
#include "../relive_lib/Events.hpp"
#include "../AliveLibAE/Abe.hpp"
#include "../AliveLibAE/MusicController.hpp"
#include "../relive_lib/GameObjects/CheatController.hpp"
#include "../AliveLibAE/Slurg.hpp"
#include "../AliveLibAE/GameAutoPlayer.hpp"
#include "../relive_lib/Function.hpp"
#include "../relive_lib/GameObjects/ShadowZone.hpp"
#include "../relive_lib/ResourceManager.hpp"
#include "../AliveLibAE/GameEnderController.hpp"
#include "../AliveLibAE/ColourfulMeter.hpp"
#include "../relive_lib/GameObjects/GasCountDown.hpp"
#include "../relive_lib/SwitchStates.hpp"
#include "StoryRules.hpp"
#include "../relive_lib/Collisions.hpp"
#include "../relive_lib/GameObjects/PlatformBase.hpp"


#include "../relive_lib/Function.hpp"
#include "../AliveLibAE/Input.hpp"
#include "../relive_lib/GameObjects/BaseGameObject.hpp"
#include "../relive_lib/SwitchStates.hpp"
#include "../AliveLibAO/DDCheat.hpp"
#include "../relive_lib/Psx.hpp"
#include "../relive_lib/Sys.hpp"
#include "../relive_lib/DynamicArray.hpp"
#include "../relive_lib/GameObjects/BaseAliveGameObject.hpp"
#include "../relive_lib/PsxDisplay.hpp"
#include "../AliveLibAO/Map.hpp"
#include "../AliveLibAO/GameSpeak.hpp"
#include "../relive_lib/GameObjects/CheatController.hpp"
#include "../AliveLibAO/DDCheat.hpp"
#include "../AliveLibAO/MusicController.hpp"
#include "../AliveLibAO/Input.hpp"
#include "../AliveLibAO/Midi.hpp"
#include "../AliveLibAO/PauseMenu.hpp"
#include "../AliveLibAO/Abe.hpp"
#include "../relive_lib/GameObjects/ShadowZone.hpp"
#include "../AliveLibAO/CameraSwapper.hpp"
#include "AmbientSound.hpp"
#include "../relive_lib/GameObjects/ScreenManager.hpp"
#include "../relive_lib/Events.hpp"
#include "../relive_lib/Engine.hpp"
#include "../AliveLibAO/GameAutoPlayer.hpp"
#include "../relive_lib/GameObjects/GasCountDown.hpp"
#include "../relive_lib/GameObjects/PlatformBase.hpp"
#include "../AliveLibAO/GameEnderController.hpp"
#include "../relive_lib/Mods.hpp"
#include "data_conversion/file_system.hpp"
#include <FatalError.hpp>

u32 sGnFrame = 0;
extern u8 sRandomSeed; // Math.cpp
s16 gNumCamSwappers = 0;
bool gSkipGameObjectUpdates = false;
bool gDDCheatOn = false;
u16 gAttract = 0;


Engine::Engine(GameType gameType, FileSystem& fs, const CommandLineOptions& options)
    : mGameType(gameType)
    , mFs(fs)
    , mOptions(options)
{
    StateHash::HashRawMemoryToo(mOptions.mHashRaw);
    mPathReloadEventType = SDL_RegisterEvents(1);
    LOG_INFO("Event base %d", mPathReloadEventType);

    // A scripted run (-automation, the bot) must play the same whatever else is running: every relive
    // listens on the one editor socket, so an editor (or its tests) saving a level would reload it into
    // the run. It doesn't listen, as it ignores pad hotplug.
    if (mOptions.mAutomationScript)
    {
        return;
    }
    mIpcInterface = relive::MakeIpcInterface();
    mIpcInterface->Listen([this](relive::PacketTypes packetType, const std::vector<unsigned char>& buffer)
    {
        // Process IPC packets (usually comes from level editor) on this worker thread, send to main
        // thread via an SDL message which will end up in Sys::PumpEvents
        LOG_INFO("On ipc packet type %d len %zu", static_cast<u8>(packetType), buffer.size());
        if (packetType == relive::PacketTypes::LevelPathJsonChanged)
        {

            SDL_Event e;
            SDL_zero(e);
            e.type = mPathReloadEventType;
            u8* tmp = new u8[buffer.size()];
            memcpy(tmp, buffer.data(), buffer.size());
            e.user.data1 = tmp;
            e.user.data2 = reinterpret_cast<void*>(buffer.size());
            SDL_PushEvent(&e);
        }
    });
}

Engine::~Engine()
{
    TRACE_ENTRYEXIT;
    mAutomation.reset();
    mIpcInterface.reset();
    mSys.reset();
    mWindow.reset();
}


// Called each time a frame is presented
static s32 Game_End_Frame(u32 flags)
{
    if (flags & 1)
    {
        gTurnOffRendering = false;
        return 0;
    }

    return 0;
}


// So the window never shows whatever was in it before the first frame, and the loading icon
// has something to go on top of if loading comes first
static void PresentBlackFrame()
{
    Poly_G4 black;
    black.SetSemiTransparent(false);
    black.SetShadeTex(false);
    black.SetRGB0(0, 0, 0);
    black.SetRGB1(0, 0, 0);
    black.SetRGB2(0, 0, 0);
    black.SetRGB3(0, 0, 0);
    black.SetXY0(0, 0);
    black.SetXY1(640, 0);
    black.SetXY2(0, 240);
    black.SetXY3(640, 240);

    OrderingTable ot;
    ot.Add(Layer::eLayer_0, &black);
    PSX_DrawOTag(ot);
    PSX_PutDispEnv_4F5890();
}

void Engine::CmdLineRenderInit(const std::string& activeModName)
{
#if FORCE_DDCHEAT
    gDDCheatOn = true;
#else
    gDDCheatOn = mOptions.mDdCheat;
#endif

    // Read directly from disk rather than through GameAutoPlayer::RestoreFileBuffer: display
    // settings don't affect gameplay, and an extra buffer would desync recordings.
    DisplaySettings displaySettings = DisplaySettings::FromIni(mResMan->LoadSettingsIni());

    // Not when automated: a script's run shouldn't change the player's settings
    if (displaySettings.ApplyCommandLine(mOptions) && !mOptions.mAutomationScript)
    {
        // Command line settings are remembered, like the hotkeys'
        IniFile ini = mResMan->LoadSettingsIni();
        displaySettings.WriteTo(ini);
        mResMan->SaveSettingsIni(ini);
    }
    LOG_INFO("Renderer is %s", DisplaySettings::RendererToString(displaySettings.mRenderer));

    std::string windowTitle = mGameType == GameType::eAe ? Window::TitleAE(activeModName) : Window::TitleAO(activeModName);
    if (GetGameAutoPlayer().IsRecording())
    {
        windowTitle += " [Recording]";
    }
    else if (GetGameAutoPlayer().IsPlaying())
    {
        windowTitle += " [AutoPlay]";
    }

    mWindow = std::make_unique<Window>();
    if (!mWindow->CreateWithRenderer(displaySettings.mRenderer, windowTitle, mOptions.mRendererChecks))
    {
        ALIVE_FATAL("Failed to create a window and renderer, see the log for details");
    }
    // (nothing draws the sprites: only their sizes are read)
    mResMan->SetSpritePixels(displaySettings.mRenderer != IRenderer::Renderers::Null);
    if (mOptions.mShowFps)
    {
        IRenderer::GetRenderer()->ShowFrameStats(std::make_unique<FrameStatsOverlay>(*mResMan));
    }
    mSys = std::make_unique<Sys>(*mWindow, *mResMan, mPathReloadEventType);
    PresentBlackFrame();
    mSys->SetDisplaySettings(displaySettings);

    PSX_EMU_SetCallBack_4F9430(Game_End_Frame);
}


// QuickSave load/Restart path calls this
void DestroyObjects()
{
    for (s32 iterations = 0; iterations < 2; iterations++)
    {
        for (s32 idx = 0;idx < gBaseGameObjects->Size(); idx++)
        {
            BaseGameObject* pObj = gBaseGameObjects->ItemAt(idx);
            if (!pObj)
            {
                break;
            }

            if (!pObj->GetSurviveDeathReset())
            {
                idx = gBaseGameObjects->RemoveAt(idx);

                delete pObj;
            }
        }
    }
}

u32 SYS_GetTicks()
{
    // Using this instead of SDL_GetTicks resolves a weird x64 issue on windows where
    // the tick returned is a lot faster on some machines.
    return static_cast<u32>(SDL_GetPerformanceCounter() / (SDL_GetPerformanceFrequency() / 1000));
}

void Alive_Show_ErrorMsg(const char_type* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    char_type buf[2048] = {};
    vsnprintf(buf, sizeof(buf) - 1, fmt, args);
    va_end(args);

    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, ("R.E.L.I.V.E. " + Window::BuildString()).c_str(), buf, nullptr);
}

void Engine::Init_GameStates()
{
    if (GetGameType() == GameType::eAo)
    {
        // AO's tally is its own pair, not AE's (this used to write AE's, so a new Abe left AO's tally as it was)
        AO::gKilledMudokons = AO::GameEnderController::gRestartRuptureFarmsKilledMuds;
        AO::gRescuedMudokons = AO::GameEnderController::gRestartRuptureFarmsSavedMuds;
    }
    else
    {
        gKilledMudokons = 0;
        gRescuedMudokons = 0;
    }

    gDeathGasOn = false; // GasCountDown
    gDeathGasTimer = 0;

    gbDrawMeterCountDown = false; // ColourfulMeter
    gTotalMeterBars = 0;

    gAbeInvincible = false; // Abe

    SwitchStates_ClearRange(0, 255);
}

void Engine::Init_Sound_DynamicArrays_And_Others()
{
    gPauseMenu = nullptr; // PauseMenu
    gAbe = nullptr;
    AO::gPauseMenu = nullptr;
    AO::gAbe = nullptr;
    sControlledCharacter = nullptr;
    gNumCamSwappers = 0; // TODO: Move
    sGnFrame = 0;

    PlatformBase::MakeArray();
    ShadowZone::MakeArray();

    gBaseAliveGameObjects = relive_new DynamicArrayT<BaseAliveGameObject>(20);

    // SND_Init creates the sound system
    SoundDebug::SetAlwaysShown(mOptions.mSoundDebug);
    GameSoundConfig soundConfig;
    soundConfig.mGame = mGameType;
    soundConfig.mGaussianInterpolation = mOptions.mSpuFilterGaussian;
    soundConfig.mSilent = mOptions.mNullAudio;
    soundConfig.mDumpPath = mOptions.mDumpAudio.value_or("");
    soundConfig.mLiveDumpPath = mOptions.mDumpLiveAudio.value_or("");
    if (mGameType == GameType::eAe)
    {
        soundConfig.mEnableMusic = MusicController::static_EnableMusic;
        SND_Init(soundConfig);
        SND_Init_Ambiance();
        MusicController::Create(*mResMan, *mMap);
    }
    else
    {
        soundConfig.mEnableMusic = AO::MusicController::EnableMusic;
        SND_Init(soundConfig);
        SND_Init_Ambiance();
        AO::MusicController::Create(*mResMan, *mMap);
    }
    SwitchStates_DeclareGlobals(mResMan->GlobalSwitchNames());
    mMap->mStory = StoryConfig::Parse(mResMan->GameConfigText());
    Init_GameStates(); // Init other vars + switch states

}

static void Game_Init_LoadingIcon()
{
    /*
    u8** ppRes = ResourceManager::GetLoadedResource(ResourceManager::Resource_Animation, AEResourceID::kLoadingResID, 1u, 0);
    if (!ppRes)
    {
        ResourceManager::LoadResourceFile_49C170("LOADING.BAN", nullptr);
        ppRes = ResourceManager::GetLoadedResource(ResourceManager::Resource_Animation, AEResourceID::kLoadingResID, 1u, 0);
    }
    ResourceManager::Set_Header_Flags_49C650(ppRes, ResourceManager::ResourceHeaderFlags::eNeverFree);
    */
}

static void Game_Free_LoadingIcon()
{
    //gLoadingResource.Clear();
    /*
    u8** ppRes = ResourceManager::GetLoadedResource(ResourceManager::Resource_Animation, AEResourceID::kLoadingResID, 0, 0);
    if (ppRes)
    {
        ResourceManager::FreeResource_49C330(ppRes);
    }*/
}


// Quitting leaves objects behind: the main loop stops with the level still running, and
// DestroyObjects keeps the ones that survive death resets (the screen manager, music
// controller, DDCheat...). Deletes all of them.
static void DestroyAllObjects()
{
    while (!gBaseGameObjects->IsEmpty())
    {
        // Taken out first, since deleting an object can make or kill others
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(gBaseGameObjects->Size() - 1);
        gBaseGameObjects->RemoveAt(gBaseGameObjects->Size() - 1);
        delete pObj;
    }
}

void Game_Shutdown()
{
    Input_DisableInputForPauseMenuAndDebug_4EDDC0();
    SND_SsQuit();
    IRenderer::FreeRenderer();
}

// Draws the loading icon over whatever was shown last and presents it
static void ShowLoadingIcon(ResourceManager& resMan)
{
    // When loading is shown depends on how long it takes, so the icon is not an object: it would take an id from
    // the counter and a place in the list of objects, which are world state
    AnimResource res = resMan.LoadAnimation(AnimId::Loading_Icon2);
    Animation anim;
    anim.Init(res, nullptr);
    anim.SetSemiTrans(false);
    anim.SetBlending(true);
    anim.SetRenderLayer(Layer::eLayer_0);

    OrderingTable ot;
    anim.VRender(320, 220, ot, 0, 0);
    PSX_DrawOTag(ot);
    PSX_PutDispEnv_4F5890();

    anim.VCleanUp();
}

// One main loop iteration spent waiting for loading to finish
static Sys::PumpResult LoadingTick(Sys& sys, ResourceManager& resMan, bool showLoadingIcon)
{
    // How many of these there are depends on how long loading takes, so none of it is recorded
    GetGameAutoPlayer().DisableRecorder();

    const Sys::PumpResult result = sys.PumpEvents(nullptr);

    // One frame's turn per tick
    PSX_VSync(VSyncMode::LimitFps);

    if (showLoadingIcon)
    {
        ShowLoadingIcon(resMan);
    }

    GetGameAutoPlayer().EnableRecorder();
    return result;
}

void Engine::Game_Loop(BaseMap& map)
{
    mFrameStage = FrameStage::eBegin;
    mPauseMenuObjectFound = false;
    while (!gBaseGameObjects->IsEmpty())
    {
        // Anything the resource manager loads can load in the background, and this is the only
        // place that waits for it: whatever needs it asks for a wait (RequestLoadingWait) and
        // carries on once it's done, e.g. a screen change returns ScreenChangeResult::eWaiting.
        if (mResMan->LoadingWaitRequested())
        {
            if (!mLoadingWaitStarted)
            {
                mLoadingWaitStarted = true;
                mLoadingWaitStartTicks = SYS_GetTicks();
                mLoadingIconShown = false;
            }

            constexpr u32 kShowLoadingIconAfterMs = 1000;
            const bool showLoadingIcon = !mLoadingIconShown
                && (mResMan->ShowLoadingIconNow() || SYS_GetTicks() > mLoadingWaitStartTicks + kShowLoadingIconAfterMs);

            if (mResMan->IsLoading() || showLoadingIcon)
            {
                if (LoadingTick(*mSys, *mResMan, showLoadingIcon) == Sys::PumpResult::eQuit)
                {
                    map.EndAllModals();
                    break;
                }
                mLoadingIconShown = mLoadingIconShown || showLoadingIcon;
                continue;
            }

            mResMan->EndLoadingWait();
            mLoadingWaitStarted = false;
        }

        // The only other place events are pumped while the game runs. Modal objects (pause
        // menu, movies...) run from here too, rather than in nested loops of their own. The
        // nested loops never gave the pump the map, so restarting the music after the quit
        // question still waits until no modal is active.
        if (mSys->PumpEvents(map.GetActiveModal() ? nullptr : &map) == Sys::PumpResult::eQuit)
        {
            // Quit confirmed: abandon whatever was running and shut down normally
            map.EndAllModals();
            break;
        }

        if (mNewGameStage == 1 && !map.mBeforeCameraObjects)
        {
            // Abe's resources are loaded (the wait above is over): he and the pause menu are made before the camera's objects are, once the
            // map has the path (his constructor asks it for the camera)
            map.mBeforeCameraObjects = [this, &map]() { NewGame::MakeAbe(*mResMan, map, mNewGameWhere); };
            mNewGameStage = 2;
        }
        else if (mNewGameStage == 2 && (mGameType == GameType::eAe ? gAbe != nullptr : AO::gAbe != nullptr) && !map.GetActiveModal() && mFrameStage == FrameStage::eBegin && !map.DirectCameraChangePending()
            && map.mCurrentLevel == mNewGameWhere.mLevel && map.mCurrentPath == mNewGameWhere.mPath && map.mCurrentCamera == mNewGameWhere.mCamera
            && map.mCamState == BaseMap::CamChangeStates::eInactive_0 && gNumCamSwappers == 0)
        {
            NewGame::Finish(map, mNewGameWhere);
            mNewGameStage = 0;
        }

        if (mAutomation)
        {
            const bool betweenFrames = !map.GetActiveModal() && mFrameStage == FrameStage::eBegin && !map.DirectCameraChangePending();
            if (mAutomation->Update(map, betweenFrames) == Automation::Result::eQuit)
            {
                mAutomationFailed = mAutomation->Failed();
                map.EndAllModals();
                break;
            }
        }

        if (BaseGameObject* pModal = map.GetActiveModal())
        {
            const ModalState state = pModal->VModalUpdate();
            if (state == ModalState::eQuitGame)
            {
                GetGameAutoPlayer().SyncPoint(SyncPoints::MainLoopExit);
                map.EndAllModals();
                break;
            }

            if (state == ModalState::eFinished)
            {
                pModal->EndModal();
            }
            continue;
        }

        // Only between frames, so a reload can't pull objects out from under one
        if (mFrameStage == FrameStage::eBegin && !map.DirectCameraChangePending())
        {
            for (const std::string& pathJsonFileName : mSys->TakePathReloadRequests())
            {
                map.ReloadPathJsonRequest(pathJsonFileName);
            }
        }

        RunFrame(map);
    } // Main loop end

    PSX_VSync(VSyncMode::UncappedFps);

    // Destroy all game objects
    for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObjToKill = gBaseGameObjects->ItemAt(i);
        if (!pObjToKill)
        {
            break;
        }

        if (pObjToKill->GetDead())
        {
            i = gBaseGameObjects->RemoveAt(i);
            relive_delete pObjToKill;
        }
    }
}

void Engine::RunFrame(BaseMap& map)
{
    // Every stage that can start a modal object returns once one has, having already moved
    // mFrameStage/mFrameObjIdx on to where the frame carries on from.
    if (mFrameStage == FrameStage::eBegin && map.DirectCameraChangePending())
    {
        // The first camera, or a path reload's, see BaseMap::ContinueDirectCameraChange
        if (map.ContinueDirectCameraChange() == ScreenChangeResult::eWaiting)
        {
            return;
        }
    }

    // A quicksave restored between frames is only the screen change that makes its objects: no
    // updates, no drawing and no frame counter step, so the next frame is the one that follows the
    // saved state. What the objects roll when they are made is thrown away, the same way.
    if (mFrameStage == FrameStage::eBegin && (map.mPendingSaveRestore || mRestoringBetweenFrames))
    {
        if (!mRestoringBetweenFrames)
        {
            mRestoringBetweenFrames = true;
            mRestoreSeed = sRandomSeed;
            mRestoreLeafRandIdx = Leaf::GetRandIdx();
            mRestoreStatics = WorldStatics::Snapshot();
            // (not where it stands: what lives through the load, till the screen changes, may hold ids from beyond the save's, and was counted on from)
            mRestoreGuidCounter = map.mRestoreGuidCounter != 0 ? map.mRestoreGuidCounter : Guid::GetNextGuidCounter();
            map.mRestoreGuidCounter = 0;

            // The objects the restore destroyed go first: the ones it makes take the ids those had
            mFrameStage = FrameStage::eDestroyObjects;
            mFrameObjIdx = 0;
        }
        else
        {
            mFrameStage = FrameStage::eScreenChange;
        }
    }

    if (mFrameStage == FrameStage::eBegin)
    {
        GetGameAutoPlayer().SyncPoint(SyncPoints::MainLoopStart);

        EventsResetActive();
        Slurg::Clear_Slurg_Step_Watch_Points();
        gSkipGameObjectUpdates = false; // Used by quick save

        // Update objects
        GetGameAutoPlayer().SyncPoint(SyncPoints::ObjectsUpdateStart);
        mFrameObjIdx = 0;
        mFrameStage = FrameStage::eUpdateObjects;
    }

    if (mFrameStage == FrameStage::eUpdateObjects)
    {
        for (; mFrameObjIdx < gBaseGameObjects->Size(); mFrameObjIdx++)
        {
            BaseGameObject* pBaseGameObject = gBaseGameObjects->ItemAt(mFrameObjIdx);

            if (!pBaseGameObject || gSkipGameObjectUpdates)
            {
                break;
            }

            if (pBaseGameObject->GetUpdatable()
                && !pBaseGameObject->GetDead()
                && (gNumCamSwappers == 0 || pBaseGameObject->GetUpdateDuringCamSwap()))
            {
                const s32 updateDelay = pBaseGameObject->UpdateDelay();
                if (updateDelay <= 0)
                {
                    if (pBaseGameObject == gPauseMenu)
                    {
                        mPauseMenuObjectFound = true;
                    }
                    else
                    {
                        pBaseGameObject->VUpdate();
                        if (map.GetActiveModal())
                        {
                            mFrameObjIdx++;
                            return;
                        }
                    }
                }
                else
                {
                    pBaseGameObject->SetUpdateDelay(updateDelay - 1);
                }
            }
        }
        GetGameAutoPlayer().SyncPoint(SyncPoints::ObjectsUpdateEnd);
        mFrameStage = FrameStage::eRender;
    }

    if (mFrameStage == FrameStage::eRender)
    {
        // Animate everything
        if (gNumCamSwappers <= 0)
        {
            GetGameAutoPlayer().SyncPoint(SyncPoints::AnimateAll);
            AnimationBase::AnimateAll(AnimationBase::gAnimations);
        }

        // Render objects
        GetGameAutoPlayer().SyncPoint(SyncPoints::DrawAllStart);
        for (s32 i = 0; i < gObjListDrawables->Size(); i++)
        {
            BaseGameObject* pDrawable = gObjListDrawables->ItemAt(i);
            if (!pDrawable)
            {
                break;
            }

            if (pDrawable->GetDead())
            {
                pDrawable->SetCantKill(false);
            }
            else if (pDrawable->GetDrawable())
            {
                pDrawable->SetCantKill(true);
                if (!gPsxDisplay.mSkipRender)
                {
                    pDrawable->VRender(gPsxDisplay.mDrawEnv.mOrderingTable);
                }
            }
        }
        GetGameAutoPlayer().SyncPoint(SyncPoints::DrawAllEnd);

        gPsxDisplay.mDebugFont.DebugFont_Flush();
        if (!gPsxDisplay.mSkipRender)
        {
            gScreenManager->VRender(gPsxDisplay.mDrawEnv.mOrderingTable);
        }

        GetGameAutoPlayer().SyncPoint(SyncPoints::RenderOT);
        gPsxDisplay.RenderOrderingTable();

        GetGameAutoPlayer().SyncPoint(SyncPoints::RenderStart);
        mFrameObjIdx = 0;
        mFrameStage = FrameStage::eDestroyObjects;
    }

    if (mFrameStage == FrameStage::eDestroyObjects)
    {
        // Destroy objects with certain flags
        for (; mFrameObjIdx < gBaseGameObjects->Size(); mFrameObjIdx++)
        {
            BaseGameObject* pObj = gBaseGameObjects->ItemAt(mFrameObjIdx);
            if (!pObj)
            {
                break;
            }

            if (pObj->GetDead() && !pObj->GetCantKill() && pObj->mChaseCounter == 0)
            {
                mFrameObjIdx = gBaseGameObjects->RemoveAt(mFrameObjIdx);
                relive_delete pObj;

                // e.g. a camera swapper finishing with the purple light effect
                if (map.GetActiveModal())
                {
                    mFrameObjIdx++;
                    return;
                }
            }
        }

        GetGameAutoPlayer().SyncPoint(SyncPoints::RenderEnd);
        mFrameStage = FrameStage::ePauseMenu;
    }

    if (mFrameStage == FrameStage::ePauseMenu)
    {
        mFrameStage = FrameStage::eScreenChange;

        const bool bPauseMenuObjectFound = mPauseMenuObjectFound;
        mPauseMenuObjectFound = false;
        if (bPauseMenuObjectFound && gPauseMenu)
        {
            gPauseMenu->VUpdate();
            if (map.GetActiveModal())
            {
                return;
            }
        }
    }

    if (mFrameStage == FrameStage::eScreenChange)
    {
        if (map.ScreenChange() == ScreenChangeResult::eWaiting)
        {
            // Waiting on a modal or loading part way through, called again to carry on once
            // that's done
            return;
        }

        mFrameStage = FrameStage::eEnd;
        if (map.GetActiveModal())
        {
            return;
        }
    }

    mFrameStage = FrameStage::eBegin;

    if (mRestoringBetweenFrames)
    {
        // The camera change can take more than one go
        if (map.mPendingSaveRestore || map.mCamState != BaseMap::CamChangeStates::eInactive_0)
        {
            return;
        }

        // The camera change leaves a dead camera swapper, which counts until it is destroyed. (A swapper that is
        // part way through its fade in the saved world counts too, and stays.)
        if (gNumCamSwappers != 0)
        {
            bool anyDestroyable = false;
            for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
            {
                BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
                if (pObj && pObj->GetDead() && !pObj->GetCantKill() && pObj->mChaseCounter == 0)
                {
                    anyDestroyable = true;
                    break;
                }
            }
            if (anyDestroyable)
            {
                mFrameStage = FrameStage::eDestroyObjects;
                mFrameObjIdx = 0;
                return;
            }
        }
        mRestoringBetweenFrames = false;
        sRandomSeed = mRestoreSeed;
        Leaf::SetRandIdx(mRestoreLeafRandIdx);
        WorldStatics::RestoreSnapshot(mRestoreStatics);
        // What the restore made and killed is gone, as in the world that was saved, before the rest is put in order
        BaseGameObject::DestroyDeadObjects();
        BaseGameObject::ReorderObjects(map.mRestoreObjectOrder);
        Dove::ReorderList();
        PlatformBase::SyncLinesAfterRestore();
        BaseGameObject::ReorderLists(map.mRestoreDrawablesOrder, map.mRestoreAliveOrder, map.mRestoreAnimationsOrder, map.mRestorePlatformsOrder);

        // Objects made with the ids of the save leave the counter where it was. If it moved, either what used the
        // ids has gone again (the restore's camera swapper) and it goes back, or something was made that the save
        // doesn't have (a rope its lift made, say) and holds an id from the counter: going back would give the
        // next object the same id, so it stays, and the world differs from the saved one
        if (Guid::GetNextGuidCounter() != mRestoreGuidCounter)
        {
            std::string made;
            for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
            {
                BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
                if (pObj && pObj->mBaseGameObjectId.IsFromCounterAtOrAfter(mRestoreGuidCounter))
                {
                    made += " " + StateHash::ClassName(*pObj);
                }
            }
            if (made.empty())
            {
                Guid::SetNextGuidCounter(mRestoreGuidCounter);
            }
            else
            {
                LOG_WARNING("A quicksave restore made objects the save doesn't have, so ids from here on differ from the saved game's:%s", made.c_str());
            }
        }

        // What the pad held before the restore must not carry over: this is where a frame's end reads it again.
        // Unless the restore is to go on exactly as the save was, whose pads are already back
        if (map.mRestoreKeepsInput)
        {
            map.mRestoreKeepsInput = false;
        }
        else if (GetGameType() == GameType::eAe)
        {
            Input().Update(GetGameAutoPlayer());
        }
        else
        {
            AO::Input().Update(GetGameAutoPlayer());
        }
        return;
    }

    if (GetGameType() == GameType::eAe)
    {
        Input().Update(GetGameAutoPlayer());
    }
    else
    {
        AO::Input().Update(GetGameAutoPlayer());
    }

    SDLSoundSystem::GameFrame();

    if (gNumCamSwappers == 0)
    {
        GetGameAutoPlayer().SyncPoint(SyncPoints::IncrementFrame);
        sGnFrame++;
    }

    GetGameAutoPlayer().ValidateObjectStates();
}

void Engine::Game_Run(EReliveLevelIds startLevel, s32 startPath, s32 startCamera)
{
    // Begin start up
    if (mSys->PumpEvents(mMap.get()) == Sys::PumpResult::eQuit)
    {
        return;
    }

    // Needed while waiting for everything else to load, starting with the first camera
    mResMan->PendAnimation(AnimId::Loading_Icon2);

    // Loaded by objects made at any time (menus, LCD screens), and there are only two
    mResMan->PendFont(FontType::PauseMenu);
    mResMan->PendFont(FontType::LcdFont);

    if (mGameType == GameType::eAe)
    {
        // The pause menu's, originally loaded in PauseMenu::Init(). Pended here so they stay
        // loaded all game: the pause menu is made from several places, long after the main
        // menu's camera (which used to pend them) may have been freed.
        mResMan->PendAnimation(AnimId::NormalMudIcon);
        mResMan->PendAnimation(AnimId::AngryMudIcon);
        mResMan->PendAnimation(AnimId::HappyMudIcon);
    }

    gAttract = 0;
 
    AO::Input().InitPad(1);

    gBaseGameObjects = relive_new DynamicArrayT<BaseGameObject>(90);

    BaseAnimatedWithPhysicsGameObject::MakeArray(); // Makes drawables

    AnimationBase::CreateAnimationArray();

    if (mGameType == GameType::eAe)
    {
        Input_Init(*mResMan);
    }
    else
    {
        AO::Input_Init(*mResMan);
    }

    Init_Sound_DynamicArrays_And_Others();

    if (mGameType == GameType::eAe)
    {
        relive_new DDCheat(*mResMan, *mMap);
        gEventSystem = relive_new GameSpeak(*mResMan, *mMap);
    }
    else
    {
        relive_new AO::DDCheat(*mResMan, *mMap);
        AO::gEventSystem = relive_new AO::GameSpeak(*mResMan, *mMap);
    }
    gCheatController = relive_new CheatController(*mResMan, *mMap);

    Game_Init_LoadingIcon();

    if (mNewGameStage == 1)
    {
        // A new game in a level: nothing of an earlier one is left (the globals included), and Abe's resources load with the first camera
        SwitchStates_ClearRange(0, SwitchStates::kTotal - 1);
        NewGame::PendAbe(*mResMan);
    }

    mMap->Init(startLevel, static_cast<s16>(startPath), static_cast<s16>(startCamera), CameraSwapEffects::eInstantChange_0, {}, 0);

    // Main loop start
    Game_Loop(*mMap);

    // Shut down start
    Game_Free_LoadingIcon();

    // Before the objects go, it only marks the music controller as dead
    if (mGameType == GameType::eAe)
    {
        MusicController::Shutdown();
    }
    else
    {
        AO::MusicController::Shutdown();
    }

    // While the map the objects use still exists
    DestroyAllObjects();

    mMap->Shutdown();
    mMap.reset();

    if (mGameType == GameType::eAe)
    {
        DDCheat::ClearProperties();
    }
    else
    {
        AO::DDCheat::ClearProperties();
    }

    AnimationBase::FreeAnimationArray();
    BaseAnimatedWithPhysicsGameObject::FreeArray();
    relive_delete gBaseGameObjects;
    PlatformBase::FreeArray();
    ShadowZone::FreeArray();
    relive_delete gBaseAliveGameObjects;
    relive_delete gCollisions;

    SND_Reset_Ambiance();
    SND_Shutdown();
    Input().ShutDown_45F020();
}

void Engine::Game_Main(EReliveLevelIds startLevel, s32 startPath, s32 startCamera)
{
    // Only returns once the engine is shutting down
    Game_Run(startLevel, startPath, startCamera);

    Game_Shutdown();
}

void Engine::Init()
{
    std::string activeModPath;

    const std::string& modName = mOptions.mModName;
    if (!modName.empty())
    {
        activeModPath = relive::Mods::ActiveModPath(mFs, modName, mGameType, mActiveModDisplayName);
    }

    mResMan = std::make_unique<ResourceManager>(mFs, activeModPath);
    mResMan->SetDebugLoadDelay(mOptions.mSlowLoadMs);
    if (!mOptions.mPs1DataDir.empty())
    {
        auto ps1Data = std::make_unique<Ps1SoundData>(mFs);
        if (ps1Data->Open(mOptions.mPs1DataDir))
        {
            mResMan->SetPs1SoundData(std::move(ps1Data));
        }
    }

    gPsxDisplay.Init(*mResMan);

    if (mGameType == GameType::eAe)
    {
        mMap = std::make_unique<Map>(*mResMan, mFactory);
    }
    else
    {
        mMap = std::make_unique<AO::Map>(*mResMan, mFactory);
    }
}

// -start=<level>,<path>,<camera>[,<x>,<y>] as the automation's `start` command line
static std::string StartCommandLine(const std::string& start)
{
    std::string line = "start";
    std::string field;
    for (const char ch : start + ",")
    {
        if (ch == ',')
        {
            line += " " + field;
            field.clear();
        }
        else
        {
            field += ch;
        }
    }
    return line;
}

void Engine::Run()
{
    GetGameAutoPlayer().ProcessCommandLine(mFs, mOptions);

    if (mOptions.mAutomationScript)
    {
        const std::string& scriptPath = *mOptions.mAutomationScript;
        if (!mFs.FileExists(scriptPath.c_str()))
        {
            LOG_ERROR("[automation] can't find %s", scriptPath.c_str());
            mAutomationFailed = true;
            return;
        }

        std::vector<Automation::Command> commands;
        std::string error;
        // With -start too (a test of it): the script begins with that start
        const std::string start = mOptions.mStart.empty() ? std::string() : StartCommandLine(mOptions.mStart) + "\n";
        if (!Automation::Parse(start + mFs.LoadToString(scriptPath.c_str()), commands, error))
        {
            LOG_ERROR("[automation] %s: %s", scriptPath.c_str(), error.c_str());
            mAutomationFailed = true;
            return;
        }
        mAutomation = std::make_unique<Automation>(mFs, *mResMan, std::move(commands));
    }
    else if (!mOptions.mStart.empty())
    {
        // -start alone: the `start` command, then a normal session
        std::vector<Automation::Command> commands;
        std::string error;
        if (!Automation::Parse(StartCommandLine(mOptions.mStart), commands, error))
        {
            LOG_ERROR("[start] -start=%s: %s", mOptions.mStart.c_str(), error.c_str());
            mAutomationFailed = true;
            return;
        }
        mAutomation = std::make_unique<Automation>(mFs, *mResMan, std::move(commands));
        mAutomation->SetPlayMode();
    }

    // A script's screenshots must be of the frame it asked for, however loaded the machine is: with the frame skip on, a game frame that takes long is not drawn and a
    // screenshot gets the frame after it (seen on 1 run in 6 with the CPU busy). The game's state is the same either way.
    gCommandLine_NoFrameSkip = mOptions.mNoFrameSkip || mOptions.mAutomationScript.has_value();
    if (mOptions.mMaxFps)
    {
        PSX_SetMaxFps(*mOptions.mMaxFps);
    }

    CmdLineRenderInit(mActiveModDisplayName);
    if (mAutomation && mOptions.mAutomationScript)
    {
        mSys->SetScripted();
    }

    // Another hack till refactor branch replaces master
    GetGameAutoPlayer().Pause(true);
    GetGameAutoPlayer().DisableRecorder();

    // TODO: HACK mini loop till Game.cpp is merged
    DataConversionUI dcu(mGameType, *mResMan, *mMap, mOptions.mEncodeWebm, mOptions.mSpritePageSize);
    if (dcu.ConversionRequired())
    {
        do
        {
            dcu.VUpdate();

            dcu.VRender(gPsxDisplay.mDrawEnv.mOrderingTable);

            // dcu (and so any FMV conversion jobs it dispatched onto its own ThreadPool - see
            // fmv_converter.cpp) is only ever reachable from right here, so quitting while it's
            // still running is handled locally: ask it to cancel and give it a bounded window to
            // actually stop (FmvConv::Convert checks ThreadPool::IsCancelRequested() roughly once
            // per encoded frame and cleans up its own temp file) before exiting for real either
            // way, rather than leaving conversion jobs mid-write.
            if (mSys->PumpEvents(mMap.get()) == Sys::PumpResult::eQuit)
            {
                dcu.RequestCancel();

                constexpr u32 kMaxCancelWaitMs = 2000;
                const u32 waitStartTicks = SYS_GetTicks();
                while (dcu.AsyncTasksInProgress() && (SYS_GetTicks() - waitStartTicks) < kMaxCancelWaitMs)
                {
                    std::this_thread::sleep_for(std::chrono::milliseconds(10));
                }

                return;
            }
            gPsxDisplay.RenderOrderingTable();
        }
        while (!dcu.GetDead());

        // Black until the game has loaded, instead of the finished progress screen
        dcu.RenderBackground(gPsxDisplay.mDrawEnv.mOrderingTable);
        gPsxDisplay.RenderOrderingTable();
    }
    else
    {
        LOG_INFO("Data is up to date, skip conversion");
    }

    GetGameAutoPlayer().Pause(false);
    GetGameAutoPlayer().EnableRecorder();

    // The game opens where its game_config.json says (the menu, for the original games)
    StoryConfig::StartSpec start;
    start.mLevel = EReliveLevelIds::eMenu;
    start.mPath = 1;
    start.mCamera = mGameType == GameType::eAe ? 25 : 10;
    StoryConfig::ParseStartSpec(mResMan->GameConfigText(), start);
    EReliveLevelIds startLevel = start.mLevel;
    s32 startPath = start.mPath;
    s32 startCamera = start.mCamera;
    // An explicit -start or a script's `start` wins: it begins the game itself, so the config's start must not begin a second one
    const bool explicitStart = mAutomation && mAutomation->BeginsANewGame();
    if (explicitStart)
    {
        startLevel = EReliveLevelIds::eMenu;
        startPath = 1;
        startCamera = mGameType == GameType::eAe ? 25 : 10;
    }
    if (!explicitStart && !mMap->IsMenuLevel(startLevel) && !mMap->IsCreditsLevel(startLevel))
    {
        mNewGameWhere.mLevel = startLevel;
        mNewGameWhere.mPath = static_cast<s16>(startPath);
        mNewGameWhere.mCamera = static_cast<s16>(startCamera);
        mNewGameWhere.mHasPosition = start.mHasPosition;
        mNewGameWhere.mX = start.mX;
        mNewGameWhere.mY = start.mY;
        mNewGameWhere.mHalf = start.mHalf;
        mNewGameWhere.mAt = start.mAt == StoryConfig::StartSpec::At::eContinuePoint ? NewGame::Where::At::eContinuePoint : start.mAt == StoryConfig::StartSpec::At::eStart ? NewGame::Where::At::eStart : NewGame::Where::At::eCameraDefault;
        mNewGameStage = 1;
    }
    LOG_INFO("%s standalone starting...", mGameType == GameType::eAe ? "AE" : "AO");
    Game_Main(startLevel, startPath, startCamera);
}
