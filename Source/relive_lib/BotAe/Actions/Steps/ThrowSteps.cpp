#include "ThrowSteps.hpp"

namespace BotAe {

bool ThrowSteps::IsReady(const WorldView& world, bool facesLeft, bool standsUpFirst)
{
    const AbeState& abe = world.Abe();
    return abe.mFacingLeft == facesLeft && !(standsUpFirst && abe.mMove == Move::eCrouch) && abe.Settled();
}

Step ThrowSteps::GetReady(const WorldView& world, bool facesLeft, bool standsUpFirst)
{
    const AbeState& abe = world.Abe();
    if (abe.mFacingLeft != facesLeft)
    {
        return Step::Play(AbeInput::Face(facesLeft));
    }
    if (standsUpFirst && abe.mMove == Move::eCrouch)
    {
        return Step::Play(AbeInput::Press(Btn::eUp, 12));
    }
    return Step::Play(AbeInput::Wait(2));
}

} // namespace BotAe
