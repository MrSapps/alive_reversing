#pragma once

#include "../Planner/Facts.hpp"

// What the game says of the things Abe throws (rocks, grenades, meat, bones), read now from its own objects and counts: the facts Thrown(...) of Facts.hpp.
// Nothing of a flight is reckoned: whether a throw hits is what the ask finds out.
// May know: the game's throwables, its count of them (ThrowableArray), Abe's throwing motions (ThrowFacts.cpp only).
namespace BotCore {

class ThrowFacts final
{
public:
    static bool Now(Throwing what);
    static std::vector<Throwing> Asked(); // what the WorldView has as facts
    // The game has an object made from that TLV now
    static bool HasObject(const Guid& tlv);
    // One that is out: the game's object, where it is, and whether it has come to rest where he can pick it up
    struct Piece final
    {
        Guid mObject;
        s32 mX = 0;
        s32 mY = 0;
        bool mHalf = false;
        bool mLies = false;
    };
    static std::vector<Piece> Out();
    // The one to pick up: the first that lies, else the first that is still in the air (null: there is none). None that is eaten: the piece one eats is its own, not every piece while
    // one eats somewhere, for far from him the game lets it stand there in the middle of its meal
    static const Piece* ToPickUp(const std::vector<Piece>& out, const std::vector<Guid>& meals);
    // That he has some, and how many: what is so no more once they are taken from him
    static Facts OfWhatHeHas();
    // How many he has on him
    static s32 Carried();
};

} // namespace BotCore
