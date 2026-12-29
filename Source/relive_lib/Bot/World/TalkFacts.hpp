#pragma once

#include "../Planner/Facts.hpp"

// How far a talk is with who wants to hear a code: a sentry with a sling, a door's lock that listens to a Slig. Read from the game's own object, now.
// May know: SlingMudokon, SecurityDoor (TalkFacts.cpp only).
namespace BotCore {

class TalkFacts final
{
public:
    static Talking Now(const Guid& tlvGuid);
};

} // namespace BotCore
