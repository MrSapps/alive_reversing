#include "AeSide.hpp"
#include "../../../../AliveLibAE/SlapLock.hpp"
#include "../../../../AliveLibAE/SlapLockWhirlWind.hpp"
#include "../../../GameObjects/BaseAliveGameObject.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"

// Exoddus' locks with a spirit in them: which are broken (the game's own mark in the path's data, SlapLock's constructor), and the switches of the spirits
// that are on their way to a door now.
namespace Bot {

void AeSide::ReadTheSpiritLocks(Reading& reading)
{
    World& world = reading.mWorld;
    for (std::size_t k = 0; k < world.mEntities.size(); k++)
    {
        if (world.mEntities[k].mKind == EntityKind::eSpiritLock)
        {
            world.mEntities[k].mGone = static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mTlvSpecificMeaning != 0;
        }
    }
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        const BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        world.mInvisCharge = world.mInvisCharge || (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eSlapLock && static_cast<const ::SlapLock*>(pObj)->GivesPower());
    }
    world.mSpiritsUnderWay.clear();
    for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
    {
        const BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eSlapLock_OrbWhirlWind)
        {
            world.mSpiritsUnderWay.push_back(static_cast<const ::SlapLockWhirlWind*>(pObj)->SwitchId());
        }
    }
}

} // namespace Bot
