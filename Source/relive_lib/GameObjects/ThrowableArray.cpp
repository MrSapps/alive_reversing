#include "stdafx.h"
#include "ThrowableArray.hpp"
#include "../Function.hpp"
#include "BaseThrowable.hpp"
#include "../../AliveLibAE/QuikSave.hpp"
#include "../GameType.hpp"
#include "BaseMap.hpp"

ThrowableArray* gThrowableArray = nullptr;

void LoadRockTypes(EReliveLevelIds /*level*/, u16 /*path*/)
{
    
}

ThrowableArray::ThrowableArray(ResourceManager& resMan, BaseMap& map)
    : BaseGameObject(true, 0, resMan, map)
{
    SetType(ReliveTypes::eThrowableArray);
    SetUpdatable(false);
    gThrowableArray = this;
}

ThrowableArray::~ThrowableArray()
{
    gThrowableArray = nullptr;
}

void ThrowableArray::Remove(s16 count)
{
    mCount -= count;
    if (mCount > 0)
    {
        if (mThrowableTypeChanged && mNewThrowableTypeLoaded)
        {
            mNewThrowableTypeLoaded = false;
        }
    }
}

void ThrowableArray::VUpdate()
{
    if (mThrowableTypeChanged)
    {
        LoadRockTypes(mMap.mCurrentLevel, mMap.mCurrentPath);
        Add(0);
        mThrowableTypeChanged = false;
        SetUpdatable(false);
    }
}

void ThrowableArray::VScreenChanged()
{
    if (mMap.mNextLevel != EReliveLevelIds::eMenu && mMap.mNextLevel != EReliveLevelIds::eCredits)
    {
        // The next path's throwable is known if it is in the level that is loaded; a path of another level has not been loaded yet, and that counts as another type
        bool known = false;
        const PathThrowable next = mMap.GetNextThrowable(&known);
        const bool typeChanged = !known || next != mMap.mThrowable;

        if (typeChanged)
        {
            if (!mThrowableTypeChanged)
            {
                SetUpdatable(true);
                mThrowableTypeChanged = true;
                Remove(0);
            }
        }
    }
    else
    {
        SetDead(true);
    }
}

void ThrowableArray::Add(s16 count)
{
    if (GetDead())
    {
        SetDead(false);
    }

    if (mCount == 0 || mThrowableTypeChanged)
    {
        if (!mNewThrowableTypeLoaded)
        {
            mNewThrowableTypeLoaded = true;
        }
    }

    mCount += count;
}

void ThrowableArray::VRender(OrderingTable& /*ot*/)
{
    // Nothing to do here
}

void ThrowableArray::VGetSaveState(SerializedObjectData& pSaveBuffer)
{
    ThrowableArraySaveState data = {};
    data.mType = ReliveTypes::eThrowableArray;
    data.mCount = mCount;
    pSaveBuffer.Write(data);
}

void ThrowableArray::CreateFromSaveState(SerializedObjectData& pBuffer, ResourceManager& resMan, BaseMap& map)
{
    const auto pState = pBuffer.ReadTmpPtr<ThrowableArraySaveState>();
    LoadRockTypes(map.mCurrentLevel, map.mCurrentPath);
    auto pArray = relive_new ThrowableArray(resMan, map);
    pArray->Add(pState->mCount);
}
