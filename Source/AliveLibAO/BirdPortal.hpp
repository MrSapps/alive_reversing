#pragma once

#include "../relive_lib/GameObjects/BaseAnimatedWithPhysicsGameObject.hpp"
#include "../relive_lib/DynamicArray.hpp"
#include "../relive_lib/data_conversion/relive_tlvs.hpp"
#include "../relive_lib/GameObjects/IBirdPortal.hpp"
#include "../relive_lib/SaveStateBase.hpp"

enum class EReliveLevelIds : s16;
enum class Event : s16;
class SerializedObjectData;

namespace AO {

struct BirdPortalSaveState final : public SaveStateBase
{
    BirdPortalSaveState()
        : SaveStateBase(ReliveTypes::eBirdPortal, sizeof(*this))
    { }
    PortalStates mState = PortalStates::CreatePortal_0;
    u8 mMudCountForShrykull = 0;
    Guid mTlvInfo;
    BirdPortalBaseState mBase = {};
};

class BirdPortal final : public IBirdPortal
{
public:
    BirdPortal(relive::Path_BirdPortal* pTlv, const Guid& tlvId, ResourceManager& resMan, BaseMap& map);
    // A portal Abe left through to another path or level, made from its save there (where its TLV isn't)
    BirdPortal(const BirdPortalBaseState& place, const Guid& tlvId, ResourceManager& resMan, BaseMap& map);
    ~BirdPortal();

    virtual void VUpdate() override;
    virtual void VRender(OrderingTable& ot) override;
    virtual void VGetSaveState(SerializedObjectData& pSaveBuffer) override;

    virtual void VGiveShrykull(s16 bPlaySound) override;
    virtual void VExitPortal() override;
    virtual void VGetMapChange(EReliveLevelIds* level, u16* path, u16* camera, CameraSwapEffects* screenChangeEffect, FmvIds* fmvIds) override;

    static void CreateFromSaveState(SerializedObjectData& pBuffer, ResourceManager& resMan, BaseMap& map);
    // The portal the camera makes (from its TLV) is put back once the camera has made it
    static void RestoreFromSaveState(const BirdPortalSaveState& state);

private:
    s16 IsScaredAway();
    void KillTerminators();
    Event GetEvent();
};

} // namespace AO
