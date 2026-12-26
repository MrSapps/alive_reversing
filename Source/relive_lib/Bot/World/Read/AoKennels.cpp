#include "../GameViewHelpers.hpp"
#include "../../../../AliveLibAO/SlogSpawner.hpp"

namespace Bot {

// The kennels of the path that the Slog with no TLV of its own most likely came from: the nearest by its floor (two may be in one place, the game's data has such)
static std::vector<Entity*> KennelsNear(World& world, s32 x, s32 y)
{
    std::vector<Entity*> best;
    s32 bestAt = 0;
    for (Entity& e : world.mEntities)
    {
        const s32 at = std::abs((e.mX1 + e.mX2) / 2 - x) + std::abs(e.mY2 - y) * 4;
        if (e.mSpawner && (best.empty() || at <= bestAt))
        {
            best.resize(!best.empty() && at == bestAt ? best.size() : 0);
            best.push_back(&e);
            bestAt = at;
        }
    }
    return best;
}

// AO: how many Slogs each kennel has still to make (its object's own count while it is about, else its TLV's), and which of the Slogs about came out of it: one is a
// kennel's when it has no TLV of its own. The kennel is gone for good when its TLV says so and none of its Slogs lives.
void GameView::ReadAoKennels(Reading& reading)
{
    World& world = reading.mWorld;
    for (std::size_t k = 0; k < world.mEntities.size(); k++)
    {
        Entity& e = world.mEntities[k];
        if (e.mSpawner)
        {
            e.mMore = std::max(0, e.mInputs[1] - static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mTlvSpecificMeaning);
        }
    }
    for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
    {
        const BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        const AO::SlogSpawner* pSpawner = pObj && !pObj->GetDead() ? dynamic_cast<const AO::SlogSpawner*>(pObj) : nullptr;
        if (!pSpawner)
        {
            continue;
        }
        for (Entity& e : world.mEntities)
        {
            e.mMore = e.mSpawner && e.mGuid == pSpawner->mTlvInfo ? std::max(0, static_cast<s32>(pSpawner->mMaxSlogs) - pSpawner->mSpawnedSlogsCount) : e.mMore;
        }
    }
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (!pObj || pObj->GetDead() || pObj->Type() != ReliveTypes::eSlog || !(pObj->mHealth > FP_FromInteger(0)) || pObj->VTlvId() != pObj->mBaseGameObjectId)
        {
            continue;
        }
        for (Entity* kennel : KennelsNear(world, FP_GetExponent(pObj->mXPos), FP_GetExponent(pObj->mYPos)))
        {
            kennel->mLive = true;
            kennel->mGone = false;
            kennel->mLiveX = FP_GetExponent(pObj->mXPos);
            kennel->mLiveY = FP_GetExponent(pObj->mYPos);
            kennel->mAfterHim = kennel->mAfterHim || static_cast<AO::Slog*>(pObj)->ChasingAbe();
        }
    }
}

} // namespace Bot
