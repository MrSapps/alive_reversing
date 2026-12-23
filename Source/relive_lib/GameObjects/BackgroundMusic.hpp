#pragma once

#include "BaseGameObject.hpp"

class BackgroundMusic final : public BaseGameObject
{
public:
    BackgroundMusic(s32 musicId, ResourceManager& resMan, BaseMap& map);

    virtual void VUpdate() override;

    // The music of a level that was just entered starts in the object's first update, a frame after it is made: a world saved in between
    // has the music still to start (a world static), and what puts that world back makes the object again. A world saved later has no such object:
    // the one that loading the level made (the save was loaded from another level) starts the music at once and is gone. The statics are the save's here
    static void AfterRestore(ResourceManager& resMan, BaseMap& map);

    static void Stop();
    static void Play();
    // The SEQ the current path's background music plays, -1 for none
    static s16 CurrentSeqId();

    s16 mMusicId = 0;
};
