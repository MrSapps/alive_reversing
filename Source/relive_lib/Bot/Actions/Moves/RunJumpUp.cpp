#include "RunJumpUp.hpp"
#include "../../NavGraph.hpp"

namespace Bot {

RunJumpUp::RunJumpUp(s32 runningJump)
    : StepsAction("Run to the ledge and up", static_cast<u32>(runningJump))
    , mRunningJump(runningJump)
{
}

Facts RunJumpUp::Preconditions(const WorldView&) const
{
    return {};
}

Facts RunJumpUp::ExpectedResult(const WorldView& world) const
{
    return {AbeIsAt(world.Map().Edges()[static_cast<std::size_t>(mRunningJump)].mTo)};
}

// The Slog's flight reflex is held off for the run (300 frames: a screen or three), and let go of again once it is under way
Step RunJumpUp::Next(ActionContext& context)
{
    if (mRunningJump < 0 || mRunningJump >= static_cast<s32>(context.World().Map().Edges().size()))
    {
        return Step::Failed(FailWhy::eOther, "no such running jump");
    }
    context.HoldOffSlogFlight(mBegun ? 0 : 300);
    mBegun = true;
    return StepsAction::Next(context);
}

std::vector<ActionStep> RunJumpUp::StepsToTake(const WorldView& world)
{
    const NavEdge& jump = world.Map().Edges()[static_cast<std::size_t>(mRunningJump)];
    const NavNode& ledge = world.Map().Nodes()[jump.mTo];
    const std::string where = std::to_string(jump.mX) + " and up to " + std::to_string(ledge.mX) + "," + std::to_string(ledge.mY);
    return {
        Do(&RunJumpUp::RunAndJump).Saying("off at a run to " + where + ", the Slog behind him"),
        WaitUntil(&RunJumpUp::IsUpOnTheLedge, &RunJumpUp::WaitToBeUpOnTheLedge),
    };
}

AbeInput RunJumpUp::RunAndJump(const WorldView& world)
{
    const NavEdge& jump = world.Map().Edges()[static_cast<std::size_t>(mRunningJump)];
    return AbeInput::RunJump(jump.mX, jump.mLeft);
}

bool RunJumpUp::IsUpOnTheLedge(const WorldView& world)
{
    const Cell ledge = world.Map().Edges()[static_cast<std::size_t>(mRunningJump)].mTo;
    return world.AbeCell() == ledge && world.Abe().Settled() && world.Abe().mMove == Move::eIdle;
}

// Hanging from the ledge he pulls up; in the air he waits; stood on the floor and not there, the jump failed
Step RunJumpUp::WaitToBeUpOnTheLedge(const WorldView& world)
{
    const AbeState& abe = world.Abe();
    if (abe.mMove == Move::eHang)
    {
        return Step::Play(AbeInput::Wait(6, Btn::eUp));
    }
    if (!abe.mOnGround || !abe.Settled())
    {
        return Step::Play(AbeInput::Wait(1));
    }
    return Step::Failed(FailWhy::eOther, "the running jump did not take him up onto the ledge");
}

} // namespace Bot
