#include "RunOff.hpp"

namespace Bot {

RunOff::RunOff(bool left)
    : StepsAction(std::string("run off the floor to the ") + (left ? "left" : "right"), left ? 1 : 0)
    , mLeft(left)
{
}

Facts RunOff::Preconditions(const WorldView&) const
{
    return {AbeOnFeet(), AbeFaces(mLeft)};
}

Facts RunOff::ExpectedResult(const WorldView& world) const
{
    return {AbeOffFloor(world.Abe().mY)};
}

std::vector<ActionStep> RunOff::StepsToTake(const WorldView& world)
{
    mFloorY = world.Abe().mY;
    const u32 directionAndRun = static_cast<u32>(mLeft ? Btn::eLeft : Btn::eRight) | Btn::eRun;
    return {
        // (46 asks of two frames: a second and a half)
        WaitUntil(&RunOff::HasLeftTheFloor, AbeInput::Wait(2, directionAndRun)).GivingUpAfter(46, "never got off the floor"),
        WaitUntil(&StepsAction::IsStill, AbeInput::Wait(1)),
    };
}

bool RunOff::HasLeftTheFloor(const WorldView& world)
{
    return world.IsTrue(AbeOffFloor(mFloorY));
}

} // namespace Bot
