#pragma once

#include "../relive_lib/GameObjects/BaseGameObject.hpp"
#include "../relive_lib/WorldStatic.hpp"
#include "../relive_lib/SaveStateBase.hpp"
#include "../relive_lib/StoryRules.hpp"

void CreateGameEnderController(ResourceManager& resMan, BaseMap& map);

enum class GameEnderControllerStates : s16
{
    eInit_0 = 0,
    eDetermineEnding_1 = 1,
    eFinish_2 = 2,
    eBadEnding_3 = 3,
    eGoodEnding_4 = 4,
    eAngelicEnding_5 = 5,
    eAngelicEndingCredits_6 = 6,
    // Waiting for a key between the screens of the ending that was chosen (game_config.json "endings"): which, and which step is next, are saved with it. The
    // states 3 to 6 are what a save from before the config has: they are turned into this one by the names of the original's endings.
    eStep_7 = 7,
};

struct GameEnderControllerSaveState final : public SaveStateBase
{
    GameEnderControllerSaveState()
        : SaveStateBase(ReliveTypes::eGameEnderController, sizeof(*this))
    { }
    Guid mObjId;
    s32 mTimer;
    GameEnderControllerStates mState;
    // The ending being played (an index into the config's endings) and the step of it that comes next; -1 for a save from before the config
    s16 mEndingIndex = -1;
    s16 mStepIndex = 0;
};

class GameEnderController final : public BaseGameObject
{
public:
    static void CreateFromSaveState(SerializedObjectData& pBuffer, ResourceManager& resMan, BaseMap& map);
    GameEnderController(ResourceManager& resMan, BaseMap& map);
    
    virtual void VScreenChanged() override;
    virtual void VUpdate() override;
    virtual void VGetSaveState(SerializedObjectData& pSaveBuffer) override;
    // The automation's: decide the ending now, without waiting for Abe's bird portal
    void ForceEnding();

private:
    void BeginEnding();
    void GoTo(const StoryEnding::Step& step, bool first);
    s32 mTimer = 0;
    s16 mEndingIndex = -1;
    s16 mStepIndex = 0;
    bool mForced = false;
    GameEnderControllerStates mState = GameEnderControllerStates::eInit_0;
};

