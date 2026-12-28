#pragma once

#include "../relive_lib/GameObjects/BaseAnimatedWithPhysicsGameObject.hpp"
#include "../SaveStateBase.hpp"
#include "MadeBy.hpp"

struct AirExplosionSaveState final : public SaveStateBase
{
    AirExplosionSaveState()
        : SaveStateBase(ReliveTypes::eAirExplosion, sizeof(*this))
    { }
    bool mSmallExplosion;
    AnimatedObjectSaveState mObject;
    FP mExplosionScale;
    FP mParticleBurstScale;
};

class AirExplosion final : public BaseAnimatedWithPhysicsGameObject
{
public:
    // pBomb: what blew up (a flying mine): who is hurt by the blast is hurt by that (BaseAliveGameObject::HurtGuard)
    AirExplosion(FP xpos, FP ypos, FP explosionScale, bool bSmall, ResourceManager& resMan, BaseMap& map, const BaseGameObject* pBomb = nullptr);
    const MadeBy* VMadeBy() const override
    {
        return &mBomb;
    }
    std::vector<NotStateMemory> VNotStateMemory() override
    {
        return {{&mBomb, sizeof(mBomb)}};
    }

    virtual void VUpdate() override;
    virtual void VScreenChanged() override;
    virtual void VGetSaveState(SerializedObjectData& pSaveBuffer) override;
    static void CreateFromSaveState(SerializedObjectData& pData, ResourceManager& resMan, BaseMap& map);

private:
    // For a save: made without the screen shake, blast, sound and other things it does as it starts
    struct RestoreTag final
    { };
    AirExplosion(RestoreTag, bool bSmall, ResourceManager& resMan, BaseMap& map);

    void DealBlastDamage(PSX_RECT* pRect);

private:
    FP mExplosionScale = {};
    bool mSmallExplosion = false;
    FP mParticleBurstScale = {};
    MadeBy mBomb;
};
