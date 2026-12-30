#include "AeSide.hpp"
#include "../../../GameObjects/BaseAliveGameObject.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"

// Exoddus' Sligs without their trousers: where each is now.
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

} // namespace Bot
