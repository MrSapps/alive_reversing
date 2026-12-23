#include "stdafx.h"
#include "BackgroundMusic.hpp"
#include "../AliveLibAE/stdlib.hpp"
#include "../MapWrapper.hpp"
#include "../Sound/Midi.hpp"
#include "BaseMap.hpp"
#include "../WorldStatic.hpp"

static s16 sBackgroundMusicSeqId = -1;
static WorldStatic<s16> sPendingMusicId("BackgroundMusic.sPendingMusicId", -1);
static WorldStatic<Guid> sPendingMusicObject("BackgroundMusic.sPendingMusicObject", Guid{});

void BackgroundMusic::MakeIfPending(ResourceManager& resMan, BaseMap& map)
{
    if (sPendingMusicId.Get() < 0)
    {
        return;
    }
    for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
    {
        if (dynamic_cast<BackgroundMusic*>(gBaseGameObjects->ItemAt(i)))
        {
            return;
        }
    }
    // With the id it had, so that the list of objects of the save finds it
    Guid::CreationScope idScope(sPendingMusicObject.Get());
    relive_new BackgroundMusic(sPendingMusicId.Get(), resMan, map);
}

BackgroundMusic::BackgroundMusic(s32 musicId, ResourceManager& resMan, BaseMap& map)
    : BaseGameObject(true, 0, resMan, map)
{
    mMusicId = static_cast<s16>(musicId);
    sBackgroundMusicSeqId = -1;
    sPendingMusicId = mMusicId;
    sPendingMusicObject = mBaseGameObjectId;
}

void BackgroundMusic::VUpdate()
{
    if (mMusicId >= 0)
    {
        if (mMap.mCurrentLevel != EReliveLevelIds::eNone
            || mMap.mCurrentPath != 1
            || mMap.mCurrentCamera != 10)
        {
            SND_SEQ_PlaySeq(mMusicId, 0, 0);
        }
        sBackgroundMusicSeqId = mMusicId;
    }
    sPendingMusicId = -1;
    SetDead(true);
}

s16 BackgroundMusic::CurrentSeqId()
{
    return sBackgroundMusicSeqId;
}

// In order of functions in the orignal game these are not part of this object
void BackgroundMusic::Stop()
{
    if (sBackgroundMusicSeqId >= 0)
    {
        SND_SEQ_Stop(sBackgroundMusicSeqId);
    }
}

void BackgroundMusic::Play()
{
    if (sBackgroundMusicSeqId >= 0)
    {
        SND_SEQ_PlaySeq(sBackgroundMusicSeqId, 0, 0);
    }
}
