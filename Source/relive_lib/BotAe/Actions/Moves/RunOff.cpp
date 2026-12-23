#include "Table.hpp"
#include "../ActionTask.hpp"
#include "../StepsAction.hpp"

namespace BotAe {

// The run held from a stand until he is off the floor, and done once he has landed and is still
class RunOff final : public StepsAction
{
public:
    explicit RunOff(bool left)
        : StepsAction(std::string("run off the floor to the ") + (left ? "left" : "right"), left ? 1 : 0)
        , mLeft(left)
    {
    }

protected:
    std::vector<ActionStep> StepsToTake(const WorldView& world) override
    {
        mFloorY = world.Abe().mY;
        const u32 runningTheWay = static_cast<u32>(mLeft ? Btn::eLeft : Btn::eRight) | Btn::eRun;
        return {
            // (46 asks of two frames: a second and a half)
            WaitUntil(&RunOff::HasLeftTheFloor, AbeInput::Wait(2, runningTheWay)).GivingUpAfter(46, "never got off the floor"),
            WaitUntil(&StepsAction::IsStill, AbeInput::Wait(1)),
        };
    }

private:
    bool HasLeftTheFloor(const WorldView& world)
    {
        return world.IsTrue(AbeOffFloor(mFloorY));
    }

    bool mLeft;
    s32 mFloorY = 0;
};

std::unique_ptr<Task> MakeRunOffTask(bool left)
{
    return std::make_unique<ActionTask>(std::make_unique<RunOff>(left));
}

} // namespace BotAe
