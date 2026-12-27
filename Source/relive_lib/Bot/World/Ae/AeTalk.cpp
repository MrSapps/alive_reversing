#include "AeSide.hpp"
#include "../../../GameObjects/BaseGameObject.hpp"
#include "../../../../AliveLibAE/SecurityDoor.hpp"

// How far a talk is with a lock that wants to hear a Slig say its code. It wakes as who is driven stands in its box, says "Hi" and waits for one, says its
// code and waits for that (SecurityDoor::VUpdate); a wrong word sends it to sleep, and it begins again.
namespace Bot {

Talk AeSide::HowFar(::SecurityDoorStates state)
{
    switch (state)
    {
        case ::SecurityDoorStates::eListeningForHi_3:
            return Talk::eWantsHello;
        case ::SecurityDoorStates::eListeningForPassword_9:
        case ::SecurityDoorStates::eCheckingIfPasswordMatches_10:
            return Talk::eWantsCode;
        default:
            return Talk::eNot;
    }
}

// (a lock that listens to a Glukkon says so first: there is no other of its TLV)
Talk AeSide::TalkOf(const Guid& tlvGuid) const
{
    if (const Talk voice = VoiceLockTalk(tlvGuid); voice != Talk::eGone)
    {
        return voice;
    }
    const s32 objects = gBaseGameObjects ? gBaseGameObjects->Size() : 0; // (a table world has no game)
    for (s32 i = 0; i < objects; i++)
    {
        const BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        // (its type is left eNone by its constructor: found by its class)
        const ::SecurityDoor* pLock = pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eNone ? dynamic_cast<const ::SecurityDoor*>(pObj) : nullptr;
        if (pLock && pLock->TlvId() == tlvGuid)
        {
            return HowFar(pLock->State());
        }
    }
    return Talk::eGone;
}

} // namespace Bot
