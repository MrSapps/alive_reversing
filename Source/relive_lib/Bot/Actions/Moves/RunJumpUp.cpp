#include "Table.hpp"
#include "../ActionTask.hpp"
#include "../StepsAction.hpp"
#include "../../NavGraph.hpp"

namespace Bot {

// At a run from where he stands to the take-off of a running jump, off it and up onto its ledge, pulled up, with no stop: the Slog that the
// run wakes comes after him all the way, and is no reason to turn off it.
class RunJumpUp final : public StepsAction
{
public:
    explicit RunJumpUp(s32 runningJump)
        : StepsAction("Run to the ledge and up", static_cast<u32>(runningJump))
        , mRunningJump(runningJump)
    {
    }

    // The Slog's flight reflex is held off for the run (300 frames: a screen or three), and let go of again once it is under way
    Step Next(ActionContext& context) override
    {
        if (mRunningJump < 0 || mRunningJump >= static_cast<s32>(context.World().Map().Edges().size()))
        {
            return Step::Failed(FailWhy::eOther, "no such running jump");
        }
        context.HoldOffSlogFlight(mBegun ? 0 : 300);
        mBegun = true;
        return StepsAction::Next(context);
    }

protected:
    std::vector<ActionStep> StepsToTake(const WorldView& world) override
    {
        const NavEdge& jump = Jump(world);
        const NavNode& ledge = world.Map().Nodes()[jump.mTo];
        return {
            Do(&RunJumpUp::RunAndJump).Saying("off at a run to " + std::to_string(jump.mX) + " and up to " + std::to_string(ledge.mX) + "," + std::to_string(ledge.mY) + ", the Slog behind him"),
            WaitUntil(&RunJumpUp::IsUpOnTheLedge, &RunJumpUp::WaitToBeUpOnTheLedge),
        };
    }

private:
    const NavEdge& Jump(const WorldView& world) const
    {
        return world.Map().Edges()[static_cast<std::size_t>(mRunningJump)];
    }
    AbeInput RunAndJump(const WorldView& world)
    {
        return AbeInput::RunJump(Jump(world).mX, Jump(world).mLeft);
    }
    bool IsUpOnTheLedge(const WorldView& world)
    {
        return world.AbeCell() == Jump(world).mTo && // the jump's result, no walk
               world.Abe().Settled() && world.Abe().mMove == Move::eIdle;
    }
    // Hanging from the ledge he pulls up; in the air he waits; stood on the floor and not there, the jump failed
    Step WaitToBeUpOnTheLedge(const WorldView& world)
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

    s32 mRunningJump;
    bool mBegun = false;
};

std::unique_ptr<Task> MakeRunJumpUpTask(s32 runningJump)
{
    return std::make_unique<ActionTask>(std::make_unique<RunJumpUp>(runningJump));
}

} // namespace Bot
