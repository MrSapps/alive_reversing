#include "RunThrough.hpp"
#include <cstdlib>

namespace Bot {

RunThrough::RunThrough(bool left, s32 x, s32 y, bool easesIntoADoor)
    : StepsAction(std::string("at a run to the ") + (left ? "left" : "right") + " to " + std::to_string(x) + "," + std::to_string(y), left ? 1 : 0)
    , mLeft(left)
    , mX(x)
    , mY(y)
    , mEasesIntoADoor(easesIntoADoor)
{
}

Facts RunThrough::Preconditions(const WorldView&) const
{
    return {AbeOnFeet()};
}

Facts RunThrough::ExpectedResult(const WorldView&) const
{
    return {};
}

std::vector<ActionStep> RunThrough::StepsToTake(const WorldView&)
{
    return {
        WaitUntil(&RunThrough::IsThere, &RunThrough::RunOn).GivingUpAfter(201, "never got there at a run"),
        WaitUntil(&StepsAction::IsStill, AbeInput::Wait(1)),
    };
}

bool RunThrough::IsThere(const WorldView& world)
{
    const AbeState& abe = world.Abe();
    return abe.mOnGround && std::abs(abe.mY - mY) <= 20 && (mLeft ? abe.mX <= mX + 12 : abe.mX >= mX - 12);
}

Step RunThrough::RunOn(const WorldView& world)
{
    const s32 distance = mLeft ? world.Abe().mX - mX : mX - world.Abe().mX;
    const bool isLettingGoOfTheRun = mEasesIntoADoor && WorldView::RunEasesBeforeADoor(distance);
    const u32 direction = static_cast<u32>(mLeft ? Btn::eLeft : Btn::eRight);
    return Step::Play(AbeInput::Wait(2, direction | (isLettingGoOfTheRun ? 0u : static_cast<u32>(Btn::eRun))));
}

} // namespace Bot
