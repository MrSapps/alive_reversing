#include "AeSide.hpp"
#include "../../../GameObjects/BaseAliveGameObject.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"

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

void AeSide::ReadWhoDressed(World& world, const std::vector<Guid>& cameFrom)
{
    for (std::size_t k = 0; k < world.mEntities.size(); k++)
    {
        const s32 most = world.mEntities[k].mSoMany;
        const Guid locker = most > 1 ? static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId : Guid();
        std::vector<std::size_t> live;
        for (std::size_t i = 0; most > 1 && i < cameFrom.size(); i++)
        {
            cameFrom[i] == locker ? live.push_back(i) : void();
        }
        for (s32 n = 0; most > 1 && n < most; n++)
        {
            Entity& e = world.mEntities[k + static_cast<std::size_t>(n)];
            const s32 at = OutOfTheLocker(n, most, static_cast<s32>(live.size()));
            e.mGone = at < 0;
            e.mLive = at >= 0;
            if (e.mLive)
            {
                SligAt& slig = world.mSligs[live[static_cast<std::size_t>(at)]];
                e.mLiveX = slig.mX;
                e.mLiveY = slig.mY;
                slig.mId = e.mId;
            }
        }
        k += static_cast<std::size_t>(most - 1);
    }
}

} // namespace Bot
