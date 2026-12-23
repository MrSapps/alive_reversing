#pragma once

#include "BaseAnimatedWithPhysicsGameObject.hpp"
#include "../SaveStateBase.hpp"

struct GroundExplosionSaveState final : public SaveStateBase
{
    GroundExplosionSaveState()
        : SaveStateBase(ReliveTypes::eGroundExplosion, sizeof(*this))
    { }
    FP mBombSpriteScale;
};

class GroundExplosion final : public ::BaseAnimatedWithPhysicsGameObject
{
public:
    // For a save: made with none of what an explosion does, that is in the save
    struct RestoreTag final
    { };
    GroundExplosion(RestoreTag, ResourceManager& resMan, BaseMap& map);

    virtual void VGetSaveState(SerializedObjectData& pSaveBuffer) override;
    static void CreateFromSaveState(SerializedObjectData& pData, ResourceManager& resMan, BaseMap& map);

    virtual void VUpdate() override;

    // pBomb: the mine or bomb that blows up here
    GroundExplosion(FP x, FP y, FP scale, ResourceManager& resMan, BaseMap& map, const BaseGameObject* pBomb = nullptr);

    // What blew up, by its ids: whom this explosion hurts was hurt by that bomb (BaseAliveGameObject::HurtBy). Read by nothing in the game and not saved
    struct Bomb final
    {
        ReliveTypes mType = ReliveTypes::eNone;
        Guid mId;
        Guid mTlvId;
    };
    const Bomb& WhatBlewUp() const
    {
        return mBomb;
    }
    std::vector<NotStateMemory> VNotStateMemory() override
    {
        return {{&mBomb, sizeof(mBomb)}};
    }

private:
    void DealDamageRect(const PSX_RECT* pRect);

    Bomb mBomb;

    FP mBombSpriteScale = {};
};
