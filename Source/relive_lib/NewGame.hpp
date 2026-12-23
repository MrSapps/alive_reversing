#pragma once

#include "Types.hpp"
#include "MapWrapper.hpp"

class BaseMap;
class ResourceManager;
class BaseAliveGameObject;

// The beginning of a new game at a camera, the same pieces for the automation's `start` and for a mod's game_config `start`:
// the menus' new game does the same things in its own order (MainMenu.cpp, which stays as the original has it).
// The caller spreads the steps over frames: nothing here waits, the engine's loading wait (ResourceManager::RequestLoadingWait) does.
//   1. PendAbe: his resources are asked for (no wait yet when there is nothing to wait for).
//   2. MakeAbe: once they are loaded, the pause menu and Abe are made and he is put in his path (the camera is not changed here).
//   3. Finish: once the camera is up, where he stands (the camera's own default, or the continue point) and the first checkpoint, so that
//      dying has somewhere to go back to.
class NewGame final
{
public:
    struct Where final
    {
        EReliveLevelIds mLevel = EReliveLevelIds::eNone;
        s16 mPath = 0;
        s16 mCamera = 0;
        bool mHasPosition = false;
        s32 mX = 0;
        s32 mY = 0;
        bool mHalf = false;           // Abe in the background (sprite scale 0.5), as a door out into the background makes him
        // Stand at the first continue point of the camera (its scale too), or at its first start controller (where a path begins), instead of the camera's default
        enum class At
        {
            eCameraDefault,
            eContinuePoint,
            eStart,
        };
        At mAt = At::eCameraDefault;
    };

    // True when a loading wait was requested (Abe's resources were not loaded yet)
    static bool PendAbe(ResourceManager& resMan);

    // Makes the pause menu and Abe if there are none, and puts him in his path; returns him
    static BaseAliveGameObject* MakeAbe(ResourceManager& resMan, BaseMap& map, const Where& where);

    // The camera is the loaded one: his place and the first checkpoint
    static void Finish(BaseMap& map, const Where& where);
};
