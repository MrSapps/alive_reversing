#pragma once

#include "../Pilot.hpp"

// What Abe says to a Mudokon, a sentry or a set of bells: each is one input to play.
namespace BotAe {

class Say final
{
public:
    static Prim Hello();
    static Prim FollowMe();
    static Prim Work();
    // A hello that does not hold him long: for one that is said again and again to a Mudokon that listens for it
    static Prim QuickHello();
    // One word of a code a sentry or a Mudokon gave, said back (the game keeps the word's button)
    static Prim CodeWord(u32 word);
    // One note of the code of a set of bells; it is held for the time the ball takes to get to the bell and back
    static Prim BellNote(u32 note);
    // The chant that takes over a set of bells, or opens a bird portal
    static Prim Chant();
};

} // namespace BotAe
