#include "stdafx.h"
#include "NewGame.hpp"
#include "BaseMap.hpp"
#include "GameType.hpp"
#include "ResourceManager.hpp"
#include "GameObjects/BaseAliveGameObject.hpp"
#include "GameObjects/PlatformBase.hpp"
#include "ObjectIds.hpp"
#include "BinaryPath.hpp"
#include "data_conversion/relive_tlvs.hpp"
#include "../AliveLibAE/Abe.hpp"
#include "../AliveLibAE/PauseMenu.hpp"
#include "../AliveLibAE/QuikSave.hpp"
#include "../AliveLibAO/Abe.hpp"
#include "../AliveLibAO/PauseMenu.hpp"
#include "../AliveLibAO/QuikSave.hpp"
#include "../AliveLibAO/SaveGame.hpp"

bool NewGame::PendAbe(ResourceManager& resMan)
{
    const bool isAe = GetGameType() == GameType::eAe;
    if (isAe ? !gAbe : !AO::gAbe)
    {
        if (isAe)
        {
            ::Abe::PendResources(resMan);
        }
        else
        {
            AO::Abe::PendResources(resMan);
        }
        resMan.RequestLoadingWait();
        return true;
    }
    return false;
}

BaseAliveGameObject* NewGame::MakeAbe(ResourceManager& resMan, BaseMap& map, const Where& where)
{
    BaseAliveGameObject* pAbe = nullptr;
    if (GetGameType() == GameType::eAe)
    {
        if (!gPauseMenu)
        {
            gPauseMenu = relive_new PauseMenu(resMan, map);
        }
        if (!gAbe)
        {
            gAbe = relive_new ::Abe(resMan, map);
        }
        pAbe = gAbe;
    }
    else
    {
        if (!AO::gPauseMenu)
        {
            AO::gPauseMenu = relive_new AO::PauseMenu(resMan, map);
        }
        if (!AO::gAbe)
        {
            AO::gAbe = relive_new AO::Abe(resMan, map);
        }
        pAbe = AO::gAbe;
    }

    // His place in the path he was in points into TLVs that are freed when another path loads; the Dead motion (he was killed before this start) reads it without looking again
    pAbe->BaseAliveGameObjectPathTLV = TlvIterator::Invalid();
    pAbe->SetUpdateDelay(1);
    pAbe->mCurrentLevel = where.mLevel;
    pAbe->mCurrentPath = where.mPath;
    if (where.mHasPosition)
    {
        pAbe->mXPos = FP_FromInteger(where.mX);
        pAbe->mYPos = FP_FromInteger(where.mY);
    }

    if (where.mHalf)
    {
        // As a door out into the background does it (AE Abe.cpp:7098-7102, AO Abe.cpp:9138-9143, in AO's eSetNewAbePosition_5)
        pAbe->SetSpriteScale(FP_FromDouble(0.5));
        pAbe->GetAnimation().SetRenderLayer(Layer::eLayer_AbeMenu_Half_13);
        pAbe->SetScale(Scale::Bg);
    }
    return pAbe;
}

void NewGame::Finish(BaseMap& map, const Where& where)
{
    const bool isAe = GetGameType() == GameType::eAe;
    LOG_INFO("[new game] begun at level %d path %d camera %d", static_cast<int>(where.mLevel), static_cast<int>(where.mPath), static_cast<int>(where.mCamera));
    if (!where.mHasPosition && sControlledCharacter)
    {
        // Where DDCheat's teleport puts him
        PSX_Point camPos = {};
        map.GetCurrentCamCoords(&camPos);
        sControlledCharacter->mXPos = FP_FromInteger(camPos.x + (isAe ? 184 : 448));
        sControlledCharacter->mYPos = FP_FromInteger(camPos.y + (isAe ? 60 : 180));

        if (where.mAt == Where::At::eContinuePoint)
        {
            // The first continue point of the camera: the middle of its rectangle, on its floor, at its scale
            TlvIterator iter = map.TLV_First_Of_Type_In_Camera(ReliveTypes::eContinuePoint, 0);
            if (relive::Path_ContinuePoint* pPoint = iter.GetTlv<relive::Path_ContinuePoint>())
            {
                sControlledCharacter->mXPos = FP_FromInteger((pPoint->mTopLeftX + pPoint->mBottomRightX) / 2);
                sControlledCharacter->mYPos = FP_FromInteger(pPoint->mBottomRightY);
                if (pPoint->mScale == relive::Path_ContinuePoint::Scale::eHalf)
                {
                    sControlledCharacter->SetSpriteScale(FP_FromDouble(0.5));
                    sControlledCharacter->GetAnimation().SetRenderLayer(Layer::eLayer_AbeMenu_Half_13);
                    sControlledCharacter->SetScale(Scale::Bg);
                }
            }
        }
        else if (where.mAt == Where::At::eStart)
        {
            // The first start controller of the camera (where a path begins): the middle of its rectangle, on its bottom
            TlvIterator iter = map.TLV_First_Of_Type_In_Camera(ReliveTypes::eStartController, 0);
            if (relive::Path_TLV* pStart = iter.GetTlv())
            {
                sControlledCharacter->mXPos = FP_FromInteger((pStart->mTopLeftX + pStart->mBottomRightX) / 2);
                sControlledCharacter->mYPos = FP_FromInteger(pStart->mBottomRightY);
            }
        }

        // He isn't on the floor he was on, nor on what he stood on: he falls to the one here
        if (PlatformBase* pPlatform = static_cast<PlatformBase*>(sObjectIds.Find_Impl(sControlledCharacter->BaseAliveGameObject_PlatformId)))
        {
            pPlatform->VRemove(sControlledCharacter);
        }
        sControlledCharacter->BaseAliveGameObject_PlatformId = Guid{};
        sControlledCharacter->BaseAliveGameObjectCollisionLine = nullptr;
        sControlledCharacter->BaseAliveGameObjectLastLineYPos = sControlledCharacter->mYPos;
    }

    // The menus' new game makes a checkpoint, so dying has somewhere to respawn. Without one the
    // respawn goes to level none and crashes
    if (isAe)
    {
        QuikSave::DoQuicksave(map);
        // Like touching a continue point, which also saves what restart path goes back to
        gAbe->RequestQuicksave();
        QuikSave::StashStart();
    }
    else
    {
        // AO's respawn puts Abe at the continue point he last touched (Abe.cpp, Motion_61_Respawn's state 1: the point's top left, 30 below at his
        // scale), and the checkpoint is restored over what the dying Abe had worked out, so a checkpoint taken without one respawns him at x 0.
        // The original game has a continue point in its first camera that Abe touches at once; here the start is the continue point
        AO::Abe* pAbe = AO::gAbe;
        pAbe->mContinuePointCamera = map.mCurrentCamera;
        pAbe->mContinuePointPath = map.mCurrentPath;
        pAbe->mContinuePointLevel = map.mCurrentLevel;
        pAbe->mContinuePointSpriteScale = pAbe->GetSpriteScale();
        pAbe->mContinuePointTopLeft.x = FP_GetExponent(pAbe->mXPos);
        pAbe->mContinuePointTopLeft.y = FP_GetExponent(pAbe->mYPos - pAbe->GetSpriteScale() * FP_FromInteger(30));
        pAbe->mContinuePointBottomRight = pAbe->mContinuePointTopLeft;
        pAbe->mAbeRespawnFlipX = pAbe->GetAnimation().GetFlipX();
        // (with the save the pause menu writes, which a continue point makes as well)
        AO::SaveGame::SaveCheckpoint(map);
        AO::QuikSave::StashStart();
    }
}
