#include "TalkFacts.hpp"
#include "../Bot/World/GameSide.hpp"

namespace BotCore {

Talking TalkFacts::Now(const Guid& tlvGuid)
{
    switch (Bot::GameSide::Now().TalkOf(tlvGuid))
    {
        case Bot::Talk::eNot: return Talking::eNot;
        case Bot::Talk::eWantsHello: return Talking::eWantsHello;
        case Bot::Talk::eWantsCode: return Talking::eWantsCode;
        default: return Talking::eGone;
    }
}

} // namespace BotCore
