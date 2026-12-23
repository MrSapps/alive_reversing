#include "Table.hpp"

namespace Bot {

// Pick up a rock lying on a floor: crouch on it (and stand up again).
class PickUp final : public SimpleAction
{
public:
    PickUp(Cell cell, s32 rocksBefore)
        : SimpleAction("Pick up rock", static_cast<u32>(cell))
        , mCell(cell)
        , mRocksBefore(rocksBefore)
    {
    }

    Facts Preconditions(const WorldView& world) const override
    {
        return world.Abe().mMove == Move::eCrouch ? Facts{} : Facts{AbeIsAt(mCell)}; // (crouched, he stands up where he is)
    }
    Facts ExpectedResult(const WorldView&) const override
    {
        return {Carries(Item::eThrowable, mRocksBefore + 1), AbeOnFeet()}; // (and up again)
    }
    AbeInput InputToPerform(const WorldView& world) const override
    {
        const AbeState& abe = world.Abe();
        if (abe.mMove == Move::eCrouch)
        {
            return AbeInput::Press(Btn::eUp);
        }
        return abe.Settled() ? AbeInput::Press(Btn::eDown) : AbeInput::Wait(1);
    }

private:
    Cell mCell;
    s32 mRocksBefore;
};

// Every rock lying on a floor he can stand on
void FindPickUp(const WorldView& world, PossibleActions& actions)
{
    for (const Cell cell : world.RockCells())
    {
        actions.Add<PickUp>(cell, world.Rocks());
    }
}

} // namespace Bot
