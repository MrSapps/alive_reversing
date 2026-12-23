#include "stdafx.h"
#include "BaseThrowable.hpp"
#include "../ShadowZoneColour.hpp"
#include "../ObjectIds.hpp"
#include "../SerializedObjectData.hpp"
#include "BoomMachinePipe.hpp"
#include "Grenade.hpp"
#include "ThrowableArray.hpp"
#include "Sfx.hpp"

BoomMachinePipe::BoomMachinePipe(FP xpos, FP ypos, FP scale, s16 numGrenades, ResourceManager& resMan, BaseMap& map)
    : BaseAnimatedWithPhysicsGameObject(0, resMan, map)
{
    LoadAnimations();
    Animation_Init(GetAnimRes(AnimId::BoomMachine_Pipe_Idle));

    GetAnimation().SetSemiTrans(false);
    SetApplyShadowZoneColour(ShadowZoneColour::ObjectApplies(ReliveTypes::eBoomMachinePipe, GetGameType() == GameType::eAe));

    SetSpriteScale(scale);

    mXPos = xpos;
    mYPos = ypos;

    mGrenadeCount = numGrenades;

    mState = BoomMachinePipeStates::eInactive;
}

void BoomMachinePipe::LoadAnimations()
{
    mLoadedAnims.push_back(mResMan.LoadAnimation(AnimId::BoomMachine_Pipe_DropGrenade));
    mLoadedAnims.push_back(mResMan.LoadAnimation(AnimId::BoomMachine_Pipe_Idle));
}

void BoomMachinePipe::DropGrenadeAnimation()
{
    if (mState == BoomMachinePipeStates::eInactive)
    {
        mState = BoomMachinePipeStates::eDropGrenadeAnimation;
        mTimer = MakeTimer(10);
    }
}

void BoomMachinePipe::AlreadyUsed()
{
    if (mState == BoomMachinePipeStates::eInactive)
    {
        mState = BoomMachinePipeStates::eAlreadyUsed;
        mTimer = MakeTimer(10);
    }
}

void BoomMachinePipe::VUpdate()
{
    switch (mState)
    {
        case BoomMachinePipeStates::eInactive:
            // do nothing
            break;
        case BoomMachinePipeStates::eAlreadyUsed:
            if (static_cast<s32>(sGnFrame) > mTimer)
            {
                SFX_Play_Pitch(relive::SoundEffects::ZPop, 60, -1800);
                mState = BoomMachinePipeStates::eInactive;
            }
            break;

        case BoomMachinePipeStates::eDropGrenadeAnimation:
            if (static_cast<s32>(sGnFrame) > mTimer)
            {
                mState = BoomMachinePipeStates::eDropGrenade;
                GetAnimation().Set_Animation_Data(GetAnimRes(AnimId::BoomMachine_Pipe_DropGrenade));
            }
            break;

        case BoomMachinePipeStates::eDropGrenade:
            if (GetAnimation().GetForwardLoopCompleted())
            {
                SFX_Play_Pitch(relive::SoundEffects::PickupItem, 127, -900);

                if (!gThrowableArray)
                {
                    gThrowableArray = relive_new ThrowableArray(mResMan, mMap);
                }

                gThrowableArray->Add(mGrenadeCount);

                FP directedScale = {};
                if (GetAnimation().GetFlipX())
                {
                    directedScale = -GetSpriteScale();
                }
                else
                {
                    directedScale = GetSpriteScale();
                }
                // The path's throwable comes out of the pipe (a grenade where the path has none)
                auto pGrenade = Make_Throwable(
                    SackThrowable(mMap, PathThrowable::eGrenade),
                    mXPos + (FP_FromInteger(6) * directedScale),
                    mYPos + (-FP_FromInteger(6) * GetSpriteScale()),
                    mGrenadeCount,
                    mResMan, mMap);
                if (pGrenade)
                {
                    pGrenade->VThrow(GetAnimation().GetFlipX() ? -FP_FromDouble(0.75) : FP_FromDouble(0.75), FP_FromInteger(3));
                }

                GetAnimation().Set_Animation_Data(GetAnimRes(AnimId::BoomMachine_Pipe_Idle));
                mState = BoomMachinePipeStates::eInactive;
            }
            break;
        default:
            return;
    }
}

void BoomMachinePipe::VGetSaveState(SerializedObjectData& pSaveBuffer)
{
    BoomMachinePipeSaveState data = {};
    data.mState = static_cast<s32>(mState);
    data.mTimer = mTimer;
    data.mGrenadeCount = mGrenadeCount;
    pSaveBuffer.Write(data);
}

void BoomMachinePipe::CreateFromSaveState(SerializedObjectData& pData, ResourceManager& resMan, BaseMap& map)
{
    const BoomMachinePipeSaveState& state = *pData.ReadTmpPtr<BoomMachinePipeSaveState>();
    BoomMachinePipe* p = relive_new BoomMachinePipe(FP_FromInteger(0), FP_FromInteger(0), FP_FromInteger(1), 0, resMan, map);
    if (!p)
    {
        return;
    }
    p->mState = static_cast<BoomMachinePipeStates>(state.mState);
    p->mTimer = state.mTimer;
    p->mGrenadeCount = state.mGrenadeCount;
}
