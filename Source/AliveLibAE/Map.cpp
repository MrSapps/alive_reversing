#include "stdafx.h"
#include "Map.hpp"
#include "../relive_lib/GameObjects/PlatformBase.hpp"
#include "PathData.hpp"
#include "../relive_lib/Function.hpp"
#include "../relive_lib/GameObjects/ScreenManager.hpp"
#include "../relive_lib/Sound/Midi.hpp"
#include "../relive_lib/SwitchStates.hpp"
#include "Engine.hpp"
#include "Abe.hpp"
#include "MusicController.hpp"
#include "../relive_lib/GameObjects/BackgroundMusic.hpp"
#include "stdlib.hpp"
#include "QuikSave.hpp"
#include "LCDStatusBoard.hpp"
#include "MainMenu.hpp"
#include "Sfx.hpp"
#include "CameraSwapper.hpp"
#include "../relive_lib/Events.hpp"
#include "../relive_lib/GameObjects/Particle.hpp"
#include "../relive_lib/Sys.hpp"
#include "../relive_lib/Camera.hpp"
#include "Path.hpp"
#include "../relive_lib/FixedPoint.hpp"
#include "../relive_lib/PsxDisplay.hpp"
#include "Factory.hpp"

#include "../relive_lib/data_conversion/relive_tlvs.hpp"
#include "../relive_lib/FatalError.hpp"
#include "../relive_lib/BinaryPath.hpp"



Map::Map(ResourceManager& resMan, relive::Factory& factory)
    : BaseMap(resMan, factory)
    , mPath(*this, factory)
{
    Reset();
}

Map::~Map()
{
    Shutdown();
}

CameraPos Map::Rect_Location_Relative_To_Active_Camera(const PSX_RECT* pRect, s16 /*width*/)
{
    if (EventGet(Event::kEventDeathReset))
    {
        return CameraPos::eCamNone_5;
    }

    const s32 camX = FP_GetExponent(mCameraOffset.x);
    const s32 camY = FP_GetExponent(mCameraOffset.y);

    if (pRect->x > (camX + 368))
    {
        return CameraPos::eCamRight_4;
    }

    if (pRect->y > (camY + 240))
    {
        return CameraPos::eCamBottom_2;
    }

    if (pRect->w >= camX)
    {
        if (pRect->h < camY)
        {
            return CameraPos::eCamTop_1;
        }
        else
        {
            return CameraPos::eCamCurrent_0;
        }
    }

    return CameraPos::eCamLeft_3;
}

s16 Map::Get_Camera_World_Rect(CameraPos camIdx, PSX_RECT* pRect)
{
    if (camIdx < CameraPos::eCamCurrent_0 || camIdx > CameraPos::eCamRight_4)
    {
        return 0;
    }

    Camera* pCamera = mCurrentCameras[static_cast<s32>(camIdx)];
    if (!pCamera)
    {
        return 0;
    }

    if (!pRect)
    {
        return 1;
    }

    const s16 xpos = pCamera->mCamXOff * mPath.mPathData->mGridWidth;
    const s16 ypos = pCamera->mCamYOff * mPath.mPathData->mGridHeight;

    pRect->x = xpos;
    pRect->y = ypos;
    pRect->w = xpos + 368;
    pRect->h = ypos + 240;
    return 1;
}

s16 Map::Is_Point_In_Current_Camera(EReliveLevelIds level, s32 path, FP xpos, FP ypos, s16 width)
{
    const FP calculated_width = (width != 0) ? FP_FromInteger(6) : FP_FromInteger(0);
    if (level != mCurrentLevel || path != mCurrentPath) // TODO: Remove when 100%
    {
        return false;
    }

    PSX_RECT rect = {};
    rect.x = FP_GetExponent(xpos - calculated_width);
    rect.w = FP_GetExponent(calculated_width + xpos);
    rect.y = FP_GetExponent(ypos);
    rect.h = FP_GetExponent(ypos);
    return Rect_Location_Relative_To_Active_Camera(&rect) == CameraPos::eCamCurrent_0;
}

ScreenChangeResult Map::GoTo_Camera()
{
    if (mScreenChangeResume == ScreenChangeResume::eAfterCameraLoad)
    {
        mScreenChangeResume = ScreenChangeResume::eNone;
        FinishLoadCamera();
        return ScreenChangeResult::eDone;
    }

    if (mScreenChangeResume == ScreenChangeResume::eAfterPathsLoad)
    {
        LoadPathsAndPendSounds();
        mScreenChangeResume = ScreenChangeResume::eAfterSoundsLoad;
        return ScreenChangeResult::eWaiting;
    }

    if (mScreenChangeResume == ScreenChangeResume::eAfterSoundsLoad)
    {
        ContinueLoadCamera();
        mScreenChangeResume = ScreenChangeResume::eAfterCameraLoad;
        return ScreenChangeResult::eWaiting;
    }

    if (mCameraSwapEffect == CameraSwapEffects::eUnknown_11)
    {
        if (mScreenChangeResume != ScreenChangeResume::eAfterFmvPass)
        {
            CamResource nullRes;
            BaseGameObject* pFmvRet = FMV_Camera_Change(nullRes, this, mCurrentLevel);
            RunFmvCameraChangePass(pFmvRet, true);
            mScreenChangeResume = ScreenChangeResume::eAfterFmvPass;
            return ScreenChangeResult::eWaiting;
        }
        mScreenChangeResume = ScreenChangeResume::eNone;

        if (mSoundChannelsMask)
        {
            SND_Stop_Channels_Mask(mSoundChannelsMask);
        }
        mSoundChannelsMask = SND_MIDI(0, 0, 36, 70, 0, 0);
    }

    if (StartLoadCamera() == ScreenChangeResult::eWaiting)
    {
        mScreenChangeResume = ScreenChangeResume::eAfterPathsLoad;
        return ScreenChangeResult::eWaiting;
    }

    ContinueLoadCamera();
    mScreenChangeResume = ScreenChangeResume::eAfterCameraLoad;
    return ScreenChangeResult::eWaiting;
}

ScreenChangeResult Map::StartLoadCamera()
{
    if (!IsMenuLevel(mCurrentLevel) && mCurrentLevel != EReliveLevelIds::eNone)
    {
        if (LevelChanged()
            || mForceLoad
            || (PathChanged() && mCameraSwapEffect == CameraSwapEffects::ePlay1FMV_5))
        {
            mResourceManager.RequestLoadingWait(LoadingIcon::eNow);
        }
    }

    // From the next path's data, as the compiled table was read here
    if (LevelChanged() || PathChanged() || mForceLoad)
    {
        mThrowable = NextThrowable();
    }


    if (LevelChanged() || mForceLoad)
    {
        // Free all cameras
        for (s32 i = 0; i < ALIVE_COUNTOF(mCurrentCameras); i++)
        {
            if (mCurrentCameras[i])
            {
                Free_Resources_For_Camera(mCurrentCameras[i]);
                relive_delete mCurrentCameras[i];
                mCurrentCameras[i] = nullptr;
            }
        }

        if (mCurrentLevel != EReliveLevelIds::eNone)
        {
            if (LevelChanged())
            {
                SND_Reset();
                FreePathResourceBlocks();
                mPath.Free();
            }

        }

        if (mNextLevel == mCurrentLevel)
        {
            MusicController::static_PlayMusic(MusicController::MusicTypes::eNone_0, gAbe, 0, 0);
        }
        else
        {
            // Don't let the force flag make us reload paths for no reason
            mResourceManager.PendPaths(mNextLevel);
            mResourceManager.RequestLoadingWait();
            return ScreenChangeResult::eWaiting;
        }
    }
    return ScreenChangeResult::eDone;
}

void Map::LoadPathsAndPendSounds()
{
    // Pended by StartLoadCamera
    mLoadedPaths = mResourceManager.LoadPaths(mNextLevel);
    mResourceManager.FlushMissingResourceReports();

    SND_Pend_Sound_Files(*GetPathResourceBlockPtr(mNextPath)->GetSoundInfo(), mResourceManager);
    mResourceManager.RequestLoadingWait();
}

void Map::ContinueLoadCamera()
{
    if (LevelChanged() || mForceLoad)
    {
        if (mNextLevel != mCurrentLevel)
        {
            // Sound files pended by LoadPathsAndPendSounds. The reverb and the music are the level's (level_info.json), as the next path carries them
            BinaryPath* pNextPath = GetPathResourceBlockPtr(mNextPath);
            LOG_INFO("Level changed: reverb %d, background music %d, Mudokons %d (in the level %d)", pNextPath->GetLevelInfo().mReverb, pNextPath->GetLevelInfo().mBackgroundMusic, pNextPath->GetLevelInfo().mMudsTotal, pNextPath->GetLevelInfo().mMudsInLevel);
            SND_Load_VABS(pNextPath->GetSoundInfo(), pNextPath->GetLevelInfo().mReverb, mResourceManager);
            SND_Load_Seqs(gSeqData.mSeqs, pNextPath->GetSoundInfo(), mResourceManager);

            relive_new BackgroundMusic(pNextPath->GetLevelInfo().mBackgroundMusic, mResourceManager, *this);
        }

        if (!mForceLoad)
        {
            SwitchStates_ClearRange(2, 255);
        }

        if (mFreeAllAnimAndPalts)
        {
            mFreeAllAnimAndPalts = false;
        }
    }

    if (!mNextPath)
    {
        mNextPath = 1;
    }

    const s16 prevPathId = mCurrentPath;
    const EReliveLevelIds prevLevelId = mCurrentLevel;

    mCurrentPath = mNextPath;
    mCurrentLevel = mNextLevel;
    mCurrentCamera = mNextCamera;
    // What the level of the current path says of itself, taken where the level and path become the current ones
    mCurrentLevelInfo = GetPathResourceBlockPtr(mNextPath)->GetLevelInfo();

    mPath.Init(
        GetPathResourceBlockPtr(mNextPath)->Geometry(),
        mNextLevel,
        mNextPath,
        mNextCamera,
        GetPathResourceBlockPtr(mNextPath));

    BinaryPath* pNextPath = GetPathResourceBlockPtr(mNextPath);
    for (auto& cam : pNextPath->GetCameras())
    {
        if (pNextPath->CameraNameAsInteger(cam->mName.c_str()) == static_cast<u32>(mNextCamera))
        {
            mCamIdxOnX = static_cast<s16>(cam->mX);
            mCamIdxOnY = static_cast<s16>(cam->mY);
            break;
        }
    }

    mCameraOffset.x = FP_FromInteger(mCamIdxOnX * mPath.mPathData->mGridWidth);
    mCameraOffset.y = FP_FromInteger(mCamIdxOnY * mPath.mPathData->mGridHeight);

    // If map has changed then load new collision info
    if (prevPathId != mCurrentPath || prevLevelId != mCurrentLevel)
    {
        relive_delete gCollisions;
        gCollisions = relive_new Collisions(GetPathResourceBlockPtr(mCurrentPath)->GetCollisions());
    }

    if (mPendingSaveRestore)
    {
        // The platforms get the counts they were saved with: the characters made from the save don't add themselves
        PlatformBase::SetRestoring(true);
        mRestoringObjects = true;
        QuikSave::RestoreBlyData(*mPendingSaveRestore, mResourceManager, *this);
        mRestoringObjects = false;
        PlatformBase::SetRestoring(false);
        mPendingSaveRestore = nullptr;
        mLoadingFromSave = true;
    }

    // Copy camera array and blank out the source
    for (s32 i = 0; i < ALIVE_COUNTOF(mPreviousCameras); i++)
    {
        mPreviousCameras[i] = mCurrentCameras[i];
        mCurrentCameras[i] = nullptr;
    }

    mCurrentCameras[0] = Create_Camera(mCamIdxOnX, mCamIdxOnY, 1);
    mCurrentCameras[3] = Create_Camera(mCamIdxOnX - 1, mCamIdxOnY, 0);
    mCurrentCameras[4] = Create_Camera(mCamIdxOnX + 1, mCamIdxOnY, 0);
    mCurrentCameras[1] = Create_Camera(mCamIdxOnX, mCamIdxOnY - 1, 0);
    mCurrentCameras[2] = Create_Camera(mCamIdxOnX, mCamIdxOnY + 1, 0);

    // Free resources for each camera
    for (s32 i = 0; i < ALIVE_COUNTOF(mPreviousCameras); i++)
    {
        if (mPreviousCameras[i])
        {
            Free_Resources_For_Camera(mPreviousCameras[i]);
        }
    }

    // Free each camera itself
    for (s32 i = 0; i < ALIVE_COUNTOF(mPreviousCameras); i++)
    {
        if (mPreviousCameras[i])
        {
            relive_delete mPreviousCameras[i];
            mPreviousCameras[i] = nullptr;
        }
    }

    Load_Path_Items(mCurrentCameras[0], relive::Factory::LoadMode::ConstructObject_0);

    // The camera's objects are made by FinishLoadCamera, once the main loop has waited for
    // what they need
    mLoadCameraPrevPath = prevPathId;
    mLoadCameraPrevLevel = prevLevelId;
    mResourceManager.RequestLoadingWait();
}

void Map::FinishLoadCamera()
{
    const s16 prevPathId = mLoadCameraPrevPath;
    const EReliveLevelIds prevLevelId = mLoadCameraPrevLevel;

    Finish_Load_Cam(mCurrentCameras[0]);

    Load_Path_Items(mCurrentCameras[3], relive::Factory::LoadMode::ConstructObject_0);
    Load_Path_Items(mCurrentCameras[4], relive::Factory::LoadMode::ConstructObject_0);
    Load_Path_Items(mCurrentCameras[1], relive::Factory::LoadMode::ConstructObject_0);
    Load_Path_Items(mCurrentCameras[2], relive::Factory::LoadMode::ConstructObject_0);

    // Create the screen manager if it hasn't already been done (probably should have always been done by this point though?)
    if (!gScreenManager)
    {
        gScreenManager = relive_new ScreenManager(mCurrentCameras[0]->mCamRes, &mCameraOffset, GetResourceManager(), *this);
    }

    // The area the camera is in: what its (hidden) status board used to set when it was made
    if (const BinaryPath::CamEntry* pCam = GetPathResourceBlockPtr(mCurrentPath)->CameraAt(mCamIdxOnX, mCamIdxOnY))
    {
        if (pCam->mHasArea)
        {
            gMudokonsInArea = static_cast<s16>(pCam->mMudsInArea);
            gZulagNumber = static_cast<s8>(pCam->mZulagNumber);
            if (gZulagNumber > ALIVE_COUNTOF(gSavedKilledMudsPerZulag.mData))
            {
                ALIVE_FATAL("A camera has Zulag number %d, the most is %d", gZulagNumber, static_cast<s32>(ALIVE_COUNTOF(gSavedKilledMudsPerZulag.mData)));
            }
        }
    }

    if (mBeforeCameraObjects)
    {
        std::function<void()> before = std::move(mBeforeCameraObjects);
        mBeforeCameraObjects = nullptr;
        before();
    }

    mPath.Loader(mCamIdxOnX, mCamIdxOnY, relive::Factory::LoadMode::ConstructObject_0, ReliveTypes::eNone); // none = load all

    for (const auto& afterObjects : mAfterCameraObjects)
    {
        afterObjects();
    }
    mAfterCameraObjects.clear();

    // What was reset while the last screen was shown is made again by this screen change, but what a saved game found
    // reset stays so. What this screen change itself resets is not a reset of the game's
    for (std::unique_ptr<BinaryPath>& pBinPath : GetLoadedPaths())
    {
        if (pBinPath)
        {
            pBinPath->ClearResetThisVisitFlags(mLoadingFromSave ? mRestoredResetTlvs : std::vector<const relive::Path_TLV*>{});
        }
    }
    mRestoredResetTlvs.clear();
    mCameraSwapIsRestore = mLoadingFromSave;
    mLoadingFromSave = false;

    if (prevPathId != mCurrentPath || prevLevelId != mCurrentLevel)
    {
        if (gAbe)
        {
            if (mCurrentPath == gAbe->mCurrentPath)
            {
                // A restored platform has the count it was saved with, which has Abe in it
                PlatformBase::SetRestoring(mCameraSwapIsRestore);
                const FP savedY = gAbe->mYPos;
                gAbe->VCheckCollisionLineStillValid(10);
                if (mCameraSwapIsRestore)
                {
                    // Where he was saved is kept: a mine car he has just left put him at its own height, a part of a
                    // pixel off his floor, until his next update
                    gAbe->mYPos = savedY;
                }
                PlatformBase::SetRestoring(false);
            }
        }
    }

    Create_FG1s();

    if (mCameraSwapEffect == CameraSwapEffects::ePlay1FMV_5)
    {
        Map::FMV_Camera_Change(mCurrentCameras[0]->mCamRes, this, mNextLevel);
    }

    if (mCameraSwapEffect == CameraSwapEffects::eUnknown_11)
    {
        gScreenManager->DecompressCameraToVRam(mCurrentCameras[0]->mCamRes);
        gScreenManager->EnableRendering();
    }

    if (mCameraSwapEffect != CameraSwapEffects::ePlay1FMV_5 && mCameraSwapEffect != CameraSwapEffects::eUnknown_11)
    {
        if (mPendingTransition == PendingTransition::eDoor_1)
        {
            // TODO: Add template helpers

            // Door transition
            TlvIterator doorIterator = mPath.TLV_First_Of_Type_In_Camera(ReliveTypes::eDoor, 0);
            while (doorIterator.GetTlv())
            {
                auto pDoorTlv = static_cast<relive::Path_Door*>(doorIterator.GetTlv());
                if (pDoorTlv->mDoorId == gAbe->field_1A0_door_id)
                {
                    CreateScreenTransistionForTLV(doorIterator.GetTlv());
                    break;
                }
                doorIterator = Path::TLV_Next_Of_Type(doorIterator, ReliveTypes::eDoor);
            }
        }
        else if (mPendingTransition == PendingTransition::eTeleporter_2)
        {
            // TODO: Add template helpers

            // Teleporter transition
            TlvIterator teleporterIterator = mPath.TLV_First_Of_Type_In_Camera(ReliveTypes::eTeleporter, 0);
            while (teleporterIterator.GetTlv())
            {
                auto pTeleporterTlv = static_cast<relive::Path_Teleporter*>(teleporterIterator.GetTlv());
                if (pTeleporterTlv->mTeleporterId == gAbe->field_1A0_door_id)
                {
                    CreateScreenTransistionForTLV(pTeleporterTlv);
                    break;
                }
                teleporterIterator = Path::TLV_Next_Of_Type(teleporterIterator, ReliveTypes::eTeleporter);
            }
        }
        else
        {
            relive_new CameraSwapper(mCurrentCameras[0]->mCamRes, mResourceManager, *this, mCameraSwapEffect, 368 / 2, 240 / 2);
        }
    }


    mForceLoad = 0;

    if (mSoundChannelsMask)
    {
        SND_Stop_Channels_Mask(mSoundChannelsMask);
        mSoundChannelsMask = 0;
    }
}

ScreenChangeResult Map::ScreenChange()
{
    if (mCamState == CamChangeStates::eInactive_0)
    {
        return ScreenChangeResult::eDone;
    }

    if (mScreenChangeResume == ScreenChangeResume::eNone && gMap_bDoPurpleLightEffect && mCurrentLevelInfo.mPurpleLight)
    {
        if (RemoveObjectsWithPurpleLight(1) == PurpleLightResult::eShowing)
        {
            mScreenChangeResume = ScreenChangeResume::eAfterPurpleLight;
            return ScreenChangeResult::eWaiting;
        }
    }

    if (mScreenChangeResume == ScreenChangeResume::eNone || mScreenChangeResume == ScreenChangeResume::eAfterPurpleLight)
    {
        mScreenChangeResume = ScreenChangeResume::eNone;
        NotifyObjectsOfScreenChange();
    }

    return ScreenChange_Common();
}

void Map::NotifyObjectsOfScreenChange()
{
    for (s32 i = 0; i < 2; i++) // Not sure why this is done twice?
    {
        for (s32 j = 0; j < gBaseGameObjects->Size(); j++)
        {
            BaseGameObject* pItem = gBaseGameObjects->ItemAt(j);
            if (!pItem)
            {
                break;
            }

            pItem->VScreenChanged();

            // Did the screen change kill the object?
            if (pItem->GetDead())
            {
                j = gBaseGameObjects->RemoveAt(j);
                relive_delete pItem;
            }
        }
    }

    // TODO: Refactor this logic
    if (!gMap_bDoPurpleLightEffect && mNextLevel == mCurrentLevel)
    {
        return;
    }

    if (LevelChanged())
    {
        SND_AllKeyOff();
    }

    if (mNextLevel != EReliveLevelIds::eNone)
    {
        if (IsCreditsLevel(mNextLevel))
        {
            mSoundChannelsMask = 0;
            return;
        }
    }
    else if (IsMenuLevel(mCurrentLevel))
    {
        mSoundChannelsMask = 0;
        return;
    }
    mSoundChannelsMask = SND_MIDI(0, 0, 36, 70, 0, 0);
}

void Map::VCameraSwapFinished()
{
    gMap_bDoPurpleLightEffect = 0;

    BackgroundMusic::Play();
    MusicController::static_EnableMusic(1);
    Start_Sounds_For_Objects_In_Near_Cameras();
    mCameraSwapIsRestore = false;
}

ScreenChangeResult Map::Handle_PathTransition()
{
    // Otherwise carrying on after the endings' FMVs or the camera's loading, see GoTo_Camera
    if (mScreenChangeResume == ScreenChangeResume::eNone)
    {
        mPathTransitionFromTlv = false;

        relive::Path_PathTransition* pTlv = nullptr;
        if (mAliveObj)
        {
            pTlv = static_cast<relive::Path_PathTransition*>(mPath.VTLV_Get_At_Of_Type(
                FP_GetExponent(mAliveObj->mXPos),
                FP_GetExponent(mAliveObj->mYPos),
                FP_GetExponent(mAliveObj->mXPos),
                FP_GetExponent(mAliveObj->mYPos),
                ReliveTypes::ePathTransition).GetTlv());
        }

        if (mAliveObj && pTlv)
        {
            mNextLevel = pTlv->mNextLevel;
            mNextPath = pTlv->mNextPath;
            mNextCamera = pTlv->mNextCamera;
            mFmvIds = FmvIds{pTlv->mMovie1, pTlv->mMovie2, pTlv->mMovie3};

            mCameraSwapEffect = kPathChangeEffectToInternalScreenChangeEffect[pTlv->mWipeEffect];

            mAliveObj->mCurrentLevel = pTlv->mNextLevel;
            mAliveObj->mCurrentPath = pTlv->mNextPath;

            // Save value before pPathChangeTLV is deleted
            mPathTransitionFromTlv = true;
            mPathTransitionScale = pTlv->mNextPathScale;
        }
        else
        {
            switch (mMapDirection)
            {
                case MapDirections::eMapLeft_0:
                    mCamIdxOnX--;
                    mCameraSwapEffect = CameraSwapEffects::eRightToLeft_2;
                    break;
                case MapDirections::eMapRight_1:
                    mCamIdxOnX++;
                    mCameraSwapEffect = CameraSwapEffects::eLeftToRight_1;
                    break;
                case MapDirections::eMapTop_2:
                    mCamIdxOnY--;
                    mCameraSwapEffect = CameraSwapEffects::eBottomToTop_4;
                    break;
                case MapDirections::eMapBottom_3:
                    mCamIdxOnY++;
                    mCameraSwapEffect = CameraSwapEffects::eTopToBottom_3;
                    break;
                default:
                    break;
            }

            const BinaryPath* pPathRes = GetPathResourceBlockPtr(mCurrentPath);
            const char* pCameraName = pPathRes->CameraName(mCamIdxOnX, mCamIdxOnY);

            mNextCamera = static_cast<s16>(pPathRes->CameraNameAsInteger(pCameraName));
        }
    }

    if (GoTo_Camera() == ScreenChangeResult::eWaiting)
    {
        return ScreenChangeResult::eWaiting;
    }

    if (mPathTransitionFromTlv)
    {
        FinishPathTransition();
    }
    return ScreenChangeResult::eDone;
}

void Map::FinishPathTransition()
{
    switch (mPathTransitionScale)
    {
        case relive::reliveScale::eFull:
            gAbe->SetSpriteScale(FP_FromInteger(1));
            gAbe->GetAnimation().SetRenderLayer(Layer::eLayer_AbeMenu_32);
            break;

        case relive::reliveScale::eHalf:
            gAbe->SetSpriteScale(FP_FromDouble(0.5));
            gAbe->GetAnimation().SetRenderLayer(Layer::eLayer_AbeMenu_Half_13);
            break;

        default:
            LOG_ERROR("Invalid scale %d", static_cast<s16>(mPathTransitionScale));
            break;
    }

    CameraPos remapped = CameraPos::eCamInvalid_m1;
    switch (mMapDirection)
    {
        case MapDirections::eMapLeft_0:
            remapped = CameraPos::eCamLeft_3;
            break;
        case MapDirections::eMapRight_1:
            remapped = CameraPos::eCamRight_4;
            break;
        case MapDirections::eMapTop_2:
            remapped = CameraPos::eCamTop_1;
            break;
        case MapDirections::eMapBottom_3:
            remapped = CameraPos::eCamBottom_2;
            break;
    }

    // (null when it was deleted while the new path was loading: there is nobody to place there)
    if (mAliveObj)
    {
        mAliveObj->VOnPathTransition(
            mPath.mPathData->mGridWidth * mCamIdxOnX,
            mPath.mPathData->mGridHeight * mCamIdxOnY,
            remapped);
    }
}

void Map::VCollectPurpleLightObjects(DynamicArrayT<BaseAnimatedWithPhysicsGameObject>& objects, DynamicArrayT<Particle>& lights)
{
    for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (!pObj)
        {
            break;
        }

        if (pObj->GetIsBaseAnimatedWithPhysicsObj())
        {
            if (pObj->GetDrawable())
            {
                auto pBaseObj = static_cast<BaseAnimatedWithPhysicsGameObject*>(pObj);

                const PSX_RECT objRect = pBaseObj->VGetBoundingRect();

                if (pBaseObj->GetDoPurpleLightEffect())
                {
                    if (pBaseObj->GetAnimation().GetRender())
                    {
                        if (!pBaseObj->GetDead() && pBaseObj != sControlledCharacter && Rect_Location_Relative_To_Active_Camera(&objRect) == CameraPos::eCamCurrent_0)
                        {
                            AddPurpleLight(pBaseObj, objects, lights);
                        }
                    }
                }
            }
        }
    }
}

s32 Map::VPurpleLightFrameCount(s16 /*bMakeInvisible*/)
{
    return 12;
}

BaseGameObject* Map::FMV_Camera_Change(CamResource& ppBits, Map* pMap, EReliveLevelIds /*lvlId*/)
{
    // Each movie is what fmvs.json says it is (a name it does not list is a plain movie)
    const ResourceManager::FmvEntry fmv1 = pMap->mResourceManager.LookUpFmv(pMap->mFmvIds.mFmv1);
    const ResourceManager::FmvEntry fmv2 = pMap->mResourceManager.LookUpFmv(pMap->mFmvIds.mFmv2);
    const ResourceManager::FmvEntry fmv3 = pMap->mResourceManager.LookUpFmv(pMap->mFmvIds.mFmv3);

    return relive_new CameraSwapper(ppBits, pMap->mResourceManager, *pMap,
                                     fmv1.mPutDispEnv, pMap->mFmvIds.mFmv1.empty() ? std::string() : fmv1.mFile,
                                     fmv2.mPutDispEnv, pMap->mFmvIds.mFmv2.empty() ? std::string() : fmv2.mFile,
                                     fmv3.mPutDispEnv, pMap->mFmvIds.mFmv3.empty() ? std::string() : fmv3.mFile);
}


void Map::CreateScreenTransistionForTLV(relive::Path_TLV* pTlv)
{
    // TODO: Refactor
    const s16 doorYDiff = static_cast<s16>(pTlv->mTopLeftY - FP_GetExponent(gScreenManager->CamYPos()));
    const s16 midX = (pTlv->mTopLeftX + pTlv->mBottomRightX) / 2;
    const s16 rightPos = static_cast<s16>(midX - FP_GetExponent(gScreenManager->CamXPos()));
    relive_new CameraSwapper(mCurrentCameras[0]->mCamRes, mResourceManager, *this, mCameraSwapEffect, rightPos, doorYDiff);
}




