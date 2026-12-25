#include "TalkFacts.hpp"
#include "../GameObjects/BaseAliveGameObject.hpp"
#include "../../AliveLibAO/SecurityDoor.hpp"
#include "../../AliveLibAO/SlingMudokon.hpp"
#include "../../AliveLibAO/Mudokon.hpp"

namespace BotCore {

static Talking HowFar(const AO::SecurityDoor& lock)
{
    switch (lock.mState)
    {
        case AO::SecurityDoorStates::eListeningForHi_3:
            return Talking::eWantsHello;
        case AO::SecurityDoorStates::eListeningForPassword_8:
        case AO::SecurityDoorStates::eCheckingIfPasswordMatches_9:
            return Talking::eWantsCode;
        default:
            return Talking::eNot;
    }
}

Talking TalkFacts::Now(const Guid& tlvGuid)
{
    const s32 objects = gBaseGameObjects ? gBaseGameObjects->Size() : 0; // (a table world has no game)
    for (s32 i = 0; i < objects; i++)
    {
        const BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (!pObj || pObj->GetDead())
        {
            continue;
        }
        if (pObj->Type() == ReliveTypes::SlingMud)
        {
            const AO::SlingMudokon& sentry = static_cast<const AO::SlingMudokon&>(*pObj);
            if (sentry.mTlvId == tlvGuid)
            {
                return sentry.ListensForCode() ? Talking::eWantsCode : Talking::eNot;
            }
        }
        if (pObj->Type() == ReliveTypes::eRingOrLiftMud && static_cast<const AO::Mudokon&>(*pObj).mTlvId == tlvGuid)
        {
            const AO::Mudokon& singer = static_cast<const AO::Mudokon&>(*pObj);
            return singer.WantsHello() ? Talking::eWantsHello : singer.ListensForCode() ? Talking::eWantsCode : Talking::eNot;
        }
        // (the lock's type is left eNone by its constructor: found by its class)
        const AO::SecurityDoor* pLock = pObj->Type() == ReliveTypes::eNone ? dynamic_cast<const AO::SecurityDoor*>(pObj) : nullptr;
        if (pLock && pLock->mTlvId == tlvGuid)
        {
            return HowFar(*pLock);
        }
    }
    return Talking::eGone;
}

} // namespace BotCore
