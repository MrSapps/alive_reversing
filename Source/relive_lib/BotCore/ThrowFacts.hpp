#pragma once

#include <string>
#include "Facts.hpp"

// What the game says of the things Abe throws (rocks, grenades, meat), read now from its own objects and counts: the facts Thrown(...) of Facts.hpp.
// Nothing of a flight is reckoned: whether a throw hits is what the ask finds out.
// May know: the game's throwables, its count of them (ThrowableArray), Abe's throwing motions (ThrowFacts.cpp only).
namespace BotCore {

class ThrowFacts final
{
public:
    static bool Now(Throwing what);
    // The game has an object made from that TLV now
    // The Paramites and the meat there are now, for the trace
    static std::string Food();
    static bool HasObject(const Guid& tlv);
    // Where one lies that he can pick up (false: none does)
    static bool LiesAt(s32& x, s32& y, bool& half);
    // How many he has on him
    static s32 Carried();
};

} // namespace BotCore
