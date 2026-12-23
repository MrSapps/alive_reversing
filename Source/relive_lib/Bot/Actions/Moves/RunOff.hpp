#pragma once

#include "../StepsAction.hpp"

namespace Bot {

// AO: run off the end of the floor he faces: the run held from a stand until he is off it, and done once he has landed. The quickest way
// off a floor that a Slig is about to shoot along (a run aimed at a cell so near slows to a walk).
class RunOff final : public StepsAction
{
public:
    explicit RunOff(bool left);
    Facts Preconditions(const WorldView& world) const override;
    Facts ExpectedResult(const WorldView& world) const override;

protected:
    std::vector<ActionStep> StepsToTake(const WorldView& world) override;

private:
    bool HasLeftTheFloor(const WorldView& world);

    bool mLeft;
    s32 mFloorY = 0;
};

} // namespace Bot
