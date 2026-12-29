#include "Checkpoint.hpp"
#include "../../BaseMap.hpp"
#include "../../../AliveLibAE/Abe.hpp"
#include "../../../AliveLibAE/QuikSave.hpp"
#include "../../../AliveLibAO/Abe.hpp"
#include "../../../AliveLibAO/QuikSave.hpp"

extern s16 gNumCamSwappers; // Engine.cpp

namespace Bot {

struct Checkpoint::Data final
{
    // The world, and the game's own quicksave at the time
    ::Quicksave mAe;
    ::Quicksave mAeActive;
    AO::Quicksave mAo;
    AO::Quicksave mAoActive;
};

Checkpoint::Checkpoint() = default;
Checkpoint::~Checkpoint() = default;
Checkpoint::Checkpoint(Checkpoint&&) noexcept = default;
Checkpoint& Checkpoint::operator=(Checkpoint&&) noexcept = default;

bool Checkpoint::CanSave(BaseMap& map)
{
    return CantSaveReason(map) == 0;
}

s32 Checkpoint::CantSaveReason(BaseMap& map)
{
    // An electrocution is saved with the world and kills a few frames in: a save taken during one is no use
    for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
    {
        const BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (pObj && pObj->Type() == ReliveTypes::eElectrocute && !pObj->GetDead())
        {
            return 1;
        }
        // (AO: nor with a grenade of his on its way or going off: the tries from a save taken then had the mine it was
        // for back, and him dead in its blast. Zulag 3's Door #2, path 5, the grenade from 315,692 at the mine of 533,699:
        // gone in the try it was thrown in, there again in every try from the saves of f=18621 and 18688, the bot sure
        // it was gone.)
        if (pObj && GetGameType() == GameType::eAo && (pObj->Type() == ReliveTypes::eGrenade || pObj->Type() == ReliveTypes::eAirExplosion) && !pObj->GetDead())
        {
            return 3;
        }
        // (AO: nor with who ends the game: a save has nothing of it, and the world put back would not end)
        if (pObj && GetGameType() == GameType::eAo && pObj->Type() == ReliveTypes::eGameEnderController && !pObj->GetDead())
        {
            return 9;
        }
    }
    if (!sControlledCharacter || !(sControlledCharacter->mHealth > FP_FromInteger(0)))
    {
        return 4;
    }
    // (nor with him dead while a creature of his lives on: the game does not save then, and what was saved last would be taken for it)
    const BaseAliveGameObject* pAbe = GetGameType() == GameType::eAe ? static_cast<const BaseAliveGameObject*>(::gAbe) : AO::gAbe;
    if (!pAbe || !(pAbe->mHealth > FP_FromInteger(0)))
    {
        return 4;
    }
    if (gNumCamSwappers != 0)
    {
        return 5;
    }
    if (map.mCamState != BaseMap::CamChangeStates::eInactive_0)
    {
        return 6;
    }
    if (map.mPendingSaveRestore)
    {
        return 7;
    }
    if (map.GetActiveModal())
    {
        return 8;
    }
    return 0;
}

bool Checkpoint::TheDeadAreGone()
{
    for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
    {
        const BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (pObj && pObj->GetDead() && pObj->mChaseCounter == 0)
        {
            return false;
        }
    }
    return true;
}

void Checkpoint::Save(BaseMap& map)
{
    if (!mData)
    {
        mData = std::make_unique<Data>();
    }
    // The save is of the world with what died already gone, as a restored world is
    BaseGameObject::DestroyDeadObjects();
    mFrame = sGnFrame;
    if (GetGameType() == GameType::eAe)
    {
        mData->mAeActive = QuikSave::gActiveQuicksaveData;
        QuikSave::DoQuicksave(map);
        mData->mAe = QuikSave::gActiveQuicksaveData;
        QuikSave::gActiveQuicksaveData = mData->mAeActive;
    }
    else
    {
        mData->mAoActive = AO::QuikSave::gActiveQuicksaveData;
        AO::QuikSave::DoQuicksave(map);
        mData->mAo = AO::QuikSave::gActiveQuicksaveData;
        AO::QuikSave::gActiveQuicksaveData = mData->mAoActive;
    }
}

void Checkpoint::Load(BaseMap& map)
{
    if (!mData)
    {
        return;
    }
    // An electrocution that began after the save isn't ended by the restore, and knows Abe by his id
    for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (pObj && pObj->Type() == ReliveTypes::eElectrocute)
        {
            pObj->SetDead(true);
        }
    }
    map.mRestoreKeepsInput = true;
    if (GetGameType() == GameType::eAe)
    {
        QuikSave::gActiveQuicksaveData = mData->mAe;
        QuikSave::LoadActive(map);
    }
    else
    {
        AO::QuikSave::gActiveQuicksaveData = mData->mAo;
        AO::QuikSave::LoadActive(map);
    }
    mLoading = true;
}

bool Checkpoint::Loading(BaseMap& map, bool betweenFrames)
{
    if (!mLoading)
    {
        return false;
    }
    if (!betweenFrames || map.mPendingSaveRestore || map.mCamState != BaseMap::CamChangeStates::eInactive_0 || gNumCamSwappers != 0)
    {
        return true;
    }
    mLoading = false;
    if (GetGameType() == GameType::eAe)
    {
        QuikSave::gActiveQuicksaveData = mData->mAeActive;
    }
    else
    {
        AO::QuikSave::gActiveQuicksaveData = mData->mAoActive;
    }
    return false;
}

} // namespace Bot
