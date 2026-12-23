#include "Throw.hpp"
#include "../Domain.hpp"

namespace BotAe {

Prim Throw::TakeInHand()
{
    return Prim::Wait(8, Btn::eThrow);
}

Prim Throw::LetGo(s32 kind, bool facingLeft)
{
    return Prim::Wait(6, Btn::eThrow | AimBits(kind, facingLeft));
}

u32 Throw::AimBits(s32 kind, bool facingLeft)
{
    switch (static_cast<ThrowSpot::Kind>(kind))
    {
        case ThrowSpot::eUp: return Btn::eUp;
        case ThrowSpot::eLob: return facingLeft ? Btn::eRight : Btn::eLeft;
        case ThrowSpot::eForward: return facingLeft ? Btn::eLeft : Btn::eRight;
        case ThrowSpot::eDown: return Btn::eDown;
        case ThrowSpot::eCrouched: return facingLeft ? Btn::eLeft : Btn::eRight;
    }
    return 0;
}

} // namespace BotAe
