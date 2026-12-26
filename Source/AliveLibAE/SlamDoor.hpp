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
    // (a save from before these has them false: the door is then as its switch makes it)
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
    // The two walls of a shut door. One that shuts in play has them the other way round than one that was shut when it was made (as in the original game)
    void MakeWalls(bool inPlay);
    void TakeWallsAway();
    void ClearInsideSlamDoor(BaseAliveGameObject* pObj, s16 xPosition, s16 width);

private:
    bool mClosed = false;
    bool mOpen = false;
    bool mLastFrame = false;
    bool mShutInPlay = false;
    bool mSlamDoorFlipY = false;
    bool mDelete = false;
    PathLine* mCollisionLine1 = nullptr;
    PathLine* mCollisionLine2 = nullptr;
    s16 mCollisionX = 0;
    s16 mCollisionY = 0;
    s16 mSwitchId = 0;
    Guid mTlvInfo;
};
