#pragma once

#include "../StepsAction.hpp"

namespace Bot {

// AO: held at a run the one way until he is on the floor of the cell at (x, y) and that far, whatever comes between (a screen's edge,
// a drop).
class RunThrough final : public StepsAction
{
public:
    // easesIntoADoor: the run is let go of in time to be walking at x (a door gone into)
    RunThrough(bool left, s32 x, s32 y, bool easesIntoADoor);
    Facts Preconditions(const WorldView& world) const override;
    Facts ExpectedResult(const WorldView& world) const override;

protected:
    std::vector<ActionStep> StepsToTake(const WorldView& world) override;

private:
    // On the floor of that cell, or past it (12 px short of it is there)
    bool IsThere(const WorldView& world);
    // The run is let go of early enough to stop on the cell, the direction held: a run only slides to a stop on its two frames of a step
    Step RunOn(const WorldView& world);

    bool mLeft;
    s32 mX;
    s32 mY;
    bool mEasesIntoADoor;
};

} // namespace Bot
