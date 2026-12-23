#include "Table.hpp"
#include "../ActionTask.hpp"
#include "../StepsAction.hpp"
#include <cstdlib>

namespace BotAe {

// Held at a run the one way until he is on the floor of the cell (x, y) or past it, whatever comes between (a screen's edge, a drop)
class RunThrough final : public StepsAction
{
public:
    RunThrough(bool left, s32 x, s32 y, bool easesIntoADoor)
        : StepsAction(std::string("at a run to the ") + (left ? "left" : "right") + " to " + std::to_string(x) + "," + std::to_string(y), left ? 1 : 0)
        , mLeft(left)
        , mX(x)
        , mY(y)
        , mEasesIntoADoor(easesIntoADoor)
    {
    }

protected:
    std::vector<ActionStep> StepsToTake(const WorldView&) override
    {
        return {
            WaitUntil(&RunThrough::IsThere, &RunThrough::RunOn).GivingUpAfter(201, "never got there at a run"),
            WaitUntil(&StepsAction::IsStill, AbeInput::Wait(1)),
        };
    }

private:
    // On the floor of the cell, or past it (12 pixels short of it is there)
    bool IsThere(const WorldView& world)
    {
        const AbeState& abe = world.Abe();
        return abe.mOnGround && std::abs(abe.mY - mY) <= 20 && (mLeft ? abe.mX <= mX + 12 : abe.mX >= mX - 12);
    }
    Step RunOn(const WorldView& world)
    {
        const s32 distance = mLeft ? world.Abe().mX - mX : mX - world.Abe().mX;
        const bool isLettingGoOfTheRun = mEasesIntoADoor && WorldView::RunEasesBeforeADoor(distance);
        const u32 direction = static_cast<u32>(mLeft ? Btn::eLeft : Btn::eRight);
        return Step::Play(AbeInput::Wait(2, direction | (isLettingGoOfTheRun ? 0u : static_cast<u32>(Btn::eRun))));
    }

    bool mLeft;
    s32 mX;
    s32 mY;
    bool mEasesIntoADoor;
};

std::unique_ptr<Task> MakeRunThroughTask(bool left, s32 x, s32 y, bool easesIntoADoor)
{
    return std::make_unique<ActionTask>(std::make_unique<RunThrough>(left, x, y, easesIntoADoor));
}

} // namespace BotAe
