#pragma once

#include "../StepsAction.hpp"

namespace Bot {

// AO: at a run from where he stands to the take-off of a running jump, off it and up onto its ledge, pulled up, with no stop: the Slog
// that the run wakes comes after him all the way, and is no reason to turn off it.
class RunJumpUp final : public StepsAction
{
public:
    // runningJump: the edge of the map's graph that is the jump
    explicit RunJumpUp(s32 runningJump);
    Facts Preconditions(const WorldView& world) const override;
    Facts ExpectedResult(const WorldView& world) const override;
    Step Next(ActionContext& context) override;

protected:
    std::vector<ActionStep> StepsToTake(const WorldView& world) override;

private:
    AbeInput RunAndJump(const WorldView& world);
    bool IsUpOnTheLedge(const WorldView& world);
    Step WaitToBeUpOnTheLedge(const WorldView& world);

    s32 mRunningJump;
    bool mBegun = false;
};

} // namespace Bot
