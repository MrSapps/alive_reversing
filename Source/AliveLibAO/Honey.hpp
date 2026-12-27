#pragma once

#include "../relive_lib/GameObjects/BaseAnimatedWithPhysicsGameObject.hpp"
#include "../relive_lib/SaveStateBase.hpp"

namespace AO {

struct HoneySaveState final : public SaveStateBase
{
    HoneySaveState()
        : SaveStateBase(ReliveTypes::eHoney, sizeof(*this))
    { }
    Guid mTlvInfo;
};

class Honey final : public BaseAnimatedWithPhysicsGameObject
{
public:
    // The id of the TLV it was made from (the bot names a stopper by it)
    const Guid& VTlvId() const override
    {
        return mTlvInfo;
    }

    virtual void VGetSaveState(SerializedObjectData& pSaveBuffer) override;
    static void CreateFromSaveState(SerializedObjectData& pData, ResourceManager& resMan, BaseMap& map);

    Honey(FP xpos, FP ypos, ResourceManager& resMan, BaseMap& map);

    virtual void VUpdate() override;
    virtual void VScreenChanged() override;

    Guid mTlvInfo;
};

} // namespace AO
