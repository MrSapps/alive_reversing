#pragma once

#include "../relive_lib/GameObjects/BaseGameObject.hpp"
#include "../relive_lib/SaveStateBase.hpp"
#include "../relive_lib/StoryRules.hpp"
#include "../relive_lib/WorldStatic.hpp"

namespace AO {

enum class GameEnderControllerStates : s16
{
    eInit_0 = 0,
    eDetermineEnding_1 = 1,
    eFinish_2 = 2,
    eBadEnding_3 = 3,
    ePerfectEnding_4 = 4,
    // Waiting for a key between the screens of the ending that was chosen (game_config.json "endings")
    eStep_5 = 5
};

struct GameEnderControllerSaveState final : public SaveStateBase
{
    GameEnderControllerSaveState()
        : SaveStateBase(ReliveTypes::eGameEnderController, sizeof(*this))
    { }
    s32 mTimer;
    s16 mEndingIndex;
    s16 mStepIndex;
    GameEnderControllerStates mState;
};

class GameEnderController final : public ::BaseGameObject
{
public:
    static void CreateGameEnderController(ResourceManager& resMan, BaseMap& map);

    GameEnderController(ResourceManager& resMan, BaseMap& map);

    virtual void VScreenChanged() override;
    virtual void VUpdate() override;
    virtual void VGetSaveState(SerializedObjectData& pSaveBuffer) override;
    static void CreateFromSaveState(SerializedObjectData& pBuffer, ResourceManager& resMan, BaseMap& map);

    // The switch that ends the game: whatever sets it, the controller plays the ending 50 frames on (VUpdate)
    static constexpr s32 kEndSwitchId = 70;

    s32 mTimer = 0;
    s16 mEndingIndex = -1;
    s16 mStepIndex = 0;
    GameEnderControllerStates mState = GameEnderControllerStates::eInit_0;

    void BeginEnding();
    void GoTo(const StoryEnding::Step& step, bool first);

    static WorldStatic<s16> gRestartRuptureFarmsKilledMuds;
    static WorldStatic<s16> gRestartRuptureFarmsSavedMuds;
};

} // namespace AO
