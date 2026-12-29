#include "../GameViewHelpers.hpp"
#include "../GameSide.hpp"

namespace Bot {

// A hunter that is not there yet: the switch sets it going, and it is after him once a Slog of it is
bool GameView::AKennel(const relive::Path_SlogSpawner& tlv, Entity& thing)
{
    thing.mKind = EntityKind::eSlog;
    thing.mSpawner = true;
    thing.mHalf = tlv.mScale == relive::reliveScale::eHalf;
    thing.mInputs[1] = tlv.mMaxSlogs;
    thing.mInputs[5] = tlv.mSpawnerSwitchId;
    return true;
}

static bool IsAKennel(const Entity& e)
{
    return e.mKind == EntityKind::eSlog && e.mSpawner;
}

// The kennels of the path that the Slog with no TLV of its own most likely came from: the nearest by its floor (two may be in one place, the game's data has such)
static std::vector<Entity*> KennelsNear(World& world, s32 x, s32 y)
{
    std::vector<Entity*> best;
    s32 bestAt = 0;
    for (Entity& e : world.mEntities)
    {
        const s32 at = std::abs((e.mX1 + e.mX2) / 2 - x) + std::abs(e.mY2 - y) * 4;
        if (IsAKennel(e) && (best.empty() || at <= bestAt))
        {
            best.resize(!best.empty() && at == bestAt ? best.size() : 0);
            best.push_back(&e);
            bestAt = at;
        }
    }
    return best;
}

// How many Slogs each kennel has still to make (its object's own count while it is about, else its TLV's), and which of the Slogs about came out of it: one is a
// kennel's when it has no TLV of its own. The kennel is gone for good when its TLV says so and none of its Slogs lives.
void GameView::ReadTheKennels(Reading& reading)
{
    World& world = reading.mWorld;
    bool any = false;
    for (std::size_t k = 0; k < world.mEntities.size(); k++)
    {
        Entity& e = world.mEntities[k];
        if (IsAKennel(e))
        {
            any = true;
            e.mMore = std::max(0, e.mInputs[1] - static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mTlvSpecificMeaning);
        }
    }
    for (const KennelNow& about : any ? GameSide::Now().KennelsAbout() : std::vector<KennelNow>())
    {
        for (Entity& e : world.mEntities)
        {
            e.mMore = IsAKennel(e) && e.mGuid == about.mTlv ? about.mMore : e.mMore;
        }
    }
    for (s32 i = 0; any && i < gBaseAliveGameObjects->Size(); i++)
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
            kennel->mAfterHim = kennel->mAfterHim || GameSide::Now().Hunts(*pObj);
        }
    }
}

} // namespace Bot
