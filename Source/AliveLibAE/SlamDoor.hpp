#pragma once

#include "../relive_lib/GameObjects/BaseAliveGameObject.hpp"
#include "../relive_lib/SaveStateBase.hpp"

namespace relive
{
    struct Path_SlamDoor;
}

struct SlamDoorSaveState final : public SaveStateBase
{
    SlamDoorSaveState()
        : SaveStateBase(ReliveTypes::eSlamDoor, sizeof(*this))
    { }
    Guid mTlvInfo;
    AnimationSaveState mAnim;
    // False in a save of the original game (the demos), which has none of these: the door is then as the switch is
    bool mStateSaved = false;
    bool mClosed = false;
    bool mLastFrame = false;
    bool mShutInPlay = false;
};

class SlamDoor final : public BaseAliveGameObject
{
public:
    SlamDoor(relive::Path_SlamDoor* tlv_params, const Guid& tlvId, ResourceManager& resMan, BaseMap& map);
    ~SlamDoor();

    void LoadAnimations(const relive::Path_SlamDoor* pTlv, const Guid& tlvId);

    virtual void VGetSaveState(SerializedObjectData& pSaveBuffer) override;
    virtual void VUpdate() override;
    virtual void VOnThrowableHit(BaseGameObject*) override
    {
        // Empty
    }

    static void CreateFromSaveState(SerializedObjectData&, ResourceManager& resMan, BaseMap& map);

private:
    void MakeWalls();
    void RemoveWalls();
    void ClearInsideSlamDoor(BaseAliveGameObject* pObj, s16 xPosition, s16 width);

private:
    bool mClosed = false;
    bool mOpen = false;
    bool mLastFrame = false;
    bool mSlamDoorFlipY = false;
    bool mDelete = false;
    bool mShutInPlay = false; // its walls were made when it shut, not with it (see MakeWalls)
    PathLine* mCollisionLine1 = nullptr;
    PathLine* mCollisionLine2 = nullptr;
    s16 mCollisionX = 0;
    s16 mCollisionY = 0;
    s16 mSwitchId = 0;
    Guid mTlvInfo;
};
