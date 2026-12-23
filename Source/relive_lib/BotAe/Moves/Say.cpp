#include "Say.hpp"

namespace BotAe {

// The buttons are the same in both games: the first speak button is hello, the second follow me, the fourth work
Prim Say::Hello()
{
    return Prim::Press(Btn::eSpeak1, 6);
}

Prim Say::FollowMe()
{
    return Prim::Press(Btn::eSpeak2, 6);
}

Prim Say::Work()
{
    return Prim::Press(Btn::eSpeak4, 6);
}

Prim Say::QuickHello()
{
    return Prim::Wait(3, Btn::eSpeak1);
}

Prim Say::CodeWord(u32 word)
{
    return Prim::Wait(3, word);
}

// A press counts once however long it is held, and only two notes wait their turn (ChimeLock::UpdateBall)
Prim Say::BellNote(u32 note)
{
    return Prim::Wait(25, note);
}

Prim Say::Chant()
{
    return Prim::Wait(20, Btn::eChant);
}

} // namespace BotAe
