#include "AeSide.hpp"
#include "../../../GameObjects/BaseAliveGameObject.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"
#include <algorithm>
#include <map>

// Exoddus' Sligs without their trousers: where each is now, and those that have put a pair on at a locker.
namespace Bot {

void AeSide::ReadTheNaked(Reading& reading)
{
    World& world = reading.mWorld;
    for (std::size_t k = 0; k < world.mEntities.size(); k++)
    {
        Entity& e = world.mEntities[k];
        for (s32 i = 0; e.mKind == EntityKind::eNakedSlig && i < gBaseAliveGameObjects->Size(); i++)
        {
            BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
            if (pObj && pObj->Type() == ReliveTypes::eCrawlingSlig && pObj->VTlvId() == e.mGuid && !pObj->GetDead() && pObj->mHealth > FP_FromInteger(0))
            {
                e.mLive = true;
                e.mGone = false;
                e.mLiveX = FP_GetExponent(pObj->mXPos);
                e.mLiveY = FP_GetExponent(pObj->mYPos);
            }
        }
    }
}

bool AeSide::IsALocker(const World& world, std::size_t entity)
{
    return static_cast<const relive::Path_TLV*>(world.mTlvs[entity])->mTlvType == ReliveTypes::eSligGetPants;
}

// A locker is one TLV, and each naked Slig of the path may dress there: so many Sligs stand for it, with ids no other thing of its screen has. Once for a path: the world keeps its things
void AeSide::AddThoseWhoMayDress(World& world)
{
    const std::size_t things = world.mEntities.size();
    const auto naked = std::count_if(world.mEntities.begin(), world.mEntities.end(), [](const Entity& e) { return e.mKind == EntityKind::eNakedSlig; });
    for (std::size_t k = 0; k < things; k++)
    {
        while (IsALocker(world, k) && std::count(world.mTlvs.begin(), world.mTlvs.end(), world.mTlvs[k]) < naked)
        {
            Entity e = world.mEntities[k];
            std::for_each(world.mEntities.begin(), world.mEntities.end(), [&e](const Entity& other) { e.mId = other.mCamera == e.mCamera ? std::max(e.mId, other.mId + 1) : e.mId; });
            world.mEntities.push_back(e);
            world.mTlvs.push_back(world.mTlvs[k]);
        }
    }
}

void AeSide::ReadWhoDressed(World& world, const std::vector<Guid>& cameFrom)
{
    std::map<const void*, std::vector<Entity*>> lockers;
    for (std::size_t k = 0; k < world.mEntities.size(); k++)
    {
        IsALocker(world, k) ? lockers[world.mTlvs[k]].push_back(&world.mEntities[k]) : void();
    }
    for (const auto& [tlv, those] : lockers)
    {
        std::vector<SligAt*> live;
        for (std::size_t i = 0; i < cameFrom.size(); i++)
        {
            cameFrom[i] == static_cast<const relive::Path_TLV*>(tlv)->mId ? live.push_back(&world.mSligs[i]) : void();
        }
        for (std::size_t n = 0; n < those.size(); n++)
        {
            Entity& e = *those[n];
            const s32 at = OutOfTheLocker(static_cast<s32>(n), static_cast<s32>(those.size()), static_cast<s32>(live.size()));
            e.mGone = at < 0;
            e.mLive = at >= 0;
            if (e.mLive)
            {
                SligAt& slig = *live[static_cast<std::size_t>(at)];
                e.mLiveX = slig.mX;
                e.mLiveY = slig.mY;
                slig.mId = e.mId;
            }
        }
    }
}

} // namespace Bot
