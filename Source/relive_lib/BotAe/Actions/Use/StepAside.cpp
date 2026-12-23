#include "Table.hpp"

namespace BotAe {

// Walk one cell along, out of the way, once the lever that let a Slig out is pulled: the Slig comes down onto where he stood and shoots.
class StepAside final : public SimpleAction
{
public:
    explicit StepAside(Cell cell)
        : SimpleAction("a cell along from under the Slig", static_cast<u32>(cell))
        , mCell(cell)
    {
    }

    Facts ExpectedResult(const WorldView&) const override
    {
        return {AbeIsAt(mCell)};
    }
    AbeInput InputToPerform(const WorldView& world) const override
    {
        // (the pull has to be played out first)
        return world.Abe().Settled() ? AbeInput::MoveTo(world.Map().Nodes()[mCell].mX, Gait::eWalk) : AbeInput::Wait(1);
    }

private:
    Cell mCell;
};

std::unique_ptr<Action> MakeStepAside(Cell cell)
{
    return std::make_unique<StepAside>(cell);
}

} // namespace BotAe
