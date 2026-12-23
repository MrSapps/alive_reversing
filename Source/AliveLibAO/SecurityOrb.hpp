#pragma once

#include "../relive_lib/GameObjects/BaseAliveGameObject.hpp"
#include "../relive_lib/SaveStateBase.hpp"

class SerializedObjectData;

namespace relive
{
    class Path_SecurityOrb;
}

namespace AO {

struct SecurityOrbSaveState final : public SaveStateBase
{
    SecurityOrbSaveState()
        : SaveStateBase(ReliveTypes::eSecurityOrb, sizeof(*this))
    { }
    Guid mTlvInfo;
    s16 mState = 0;
    s32 mTimer = 0;
    s32 mSoundChannelsMask = 0;
};

class SecurityOrb final : public ::BaseAliveGameObject
{
public:
    // The id of the TLV it was made from (the bot names a stopper by it)
    const Guid& VTlvId() const override
    {
        return mTlvInfo;
    }
    virtual std::vector<NotStateMemory> VNotStateMemory() override;
    SecurityOrb(relive::Path_SecurityOrb* pTlv, const Guid& tlvId, ResourceManager& resMan, BaseMap& map);
    ~SecurityOrb();

    virtual void VUpdate() override;
    virtual void VScreenChanged() override;
    virtual bool VTakeDamage(BaseGameObject* pFrom) override;
    virtual void VGetSaveState(SerializedObjectData& pSaveBuffer) override;
    static void CreateFromSaveState(SerializedObjectData& pBuffer, ResourceManager& resMan, BaseMap& map);

private:
    Guid mTlvInfo;
    enum class States : s16
    {
        eIdle_0,
        eDoZapEffects_1,
        eDoFlashAndSound_2
    };
    States mState = States::eIdle_0;
    s32 mTimer = 0;
    s32 mSoundChannelsMask = 0;
};

} // namespace AO
