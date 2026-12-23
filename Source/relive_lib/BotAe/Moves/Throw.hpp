#pragma once

#include "../Pilot.hpp"

// How Abe throws a rock, a piece of meat or a grenade. Two presses of the throw button: the first takes it into his hand, the
// second, held with the aim, lets it go.
namespace BotAe {

class Throw final
{
public:
    // The first press: what he holds comes to his hand over a few frames (and goes if a direction is held as well)
    static Prim TakeInHand();
    // The second press, with the aim held: let go
    // kind: a ThrowSpot::Kind (how high and how far)
    static Prim LetGo(s32 kind, bool facingLeft);
    // What to hold with the throw button for a kind of throw, facing left or right
    static u32 AimBits(s32 kind, bool facingLeft);
};

} // namespace BotAe
