#pragma once

#include "../relive_lib/GameObjects/BaseGameObject.hpp"
#include "../relive_lib/SaveStateBase.hpp"
#include "../relive_lib/FixedPoint.hpp"
#include "../relive_lib/MapWrapper.hpp"

enum class EReliveLevelIds : s16;

class BaseAliveGameObject;
class PathLine;
struct PSX_RECT;

namespace AO {


enum class BulletType : s16
{
    ePossessedSlig_0 = 0,
    eNormalBullet_1 = 1,
    eZBullet_2 = 2
};

struct BulletSaveState final : public SaveStateBase
{
    BulletSaveState()
        : SaveStateBase(ReliveTypes::eBullet, sizeof(*this))
    { }
    s32 mBulletType;
    Guid mBulletParentId;
    FP mXPos;
    FP mYPos;
    FP mXDistance;
    s32 mBulletLevel;
    s16 mBulletPath;
    FP mSpriteScale;
    s16 mNumberOfBullets;
};

class Bullet final : public ::BaseGameObject
{
public:
    virtual void VGetSaveState(SerializedObjectData& pSaveBuffer) override;
    static void CreateFromSaveState(SerializedObjectData& pData, ResourceManager& resMan, BaseMap& map);

    Bullet(::BaseAliveGameObject* pParent, BulletType type, FP xpos, FP ypos, FP xDist, FP scale, s32 numberOfBullets, ResourceManager& resMan, BaseMap& map);

    virtual void VUpdate() override;

    ::BaseAliveGameObject* ShootObject(PSX_RECT* pRect);
    static bool InZBulletCover(FP xpos, FP ypos, const PSX_RECT& objRect, BaseMap& map);

private:
    void PlayBulletSounds(s16 volume);

public:
    BulletType mBulletType = BulletType::ePossessedSlig_0;
    PathLine* mLine = nullptr;
    FP mXPos = {};
    FP mYPos = {};
    FP mXDistance = {};
    EReliveLevelIds mBulletLevel = EReliveLevelIds::eNone;
    s16 mBulletPath = 0;
    FP mSpriteScale = {};
    // Who fired it, by id: he may be gone (his screen left) while it still flies. Shooter: him, or null then
    Guid mBulletParentId = {};
    ::BaseAliveGameObject* Shooter() const;
    s16 mNumberOfBullets = 0;
};

} // namespace AO
