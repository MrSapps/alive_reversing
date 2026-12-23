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
        // Where he already is there is nothing to walk to (crouched, he stands up where he is)
        return world.Abe().mMove == Move::eCrouch || world.AbeCell() == mCell ? Facts{} : Facts{AbeIsAt(mCell)}; // a fact, no walk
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

// Pick up a rock that lies under a low ceiling, where he can't stand to crouch over it (AO): from the cell beside it, crouched and
// facing it, with the action button (the game picks up what lies a cell ahead of a crouched Abe). It reacts to what he does while it
// happens (crouched on the rock, crouched beside it, up again), so it has its own Next.
class PickUpBesideRock final : public Action
{
public:
    static constexpr s32 kTriesToLeaveTheRock = 6;
    static constexpr s32 kTriesToPickUp = 8;

    PickUpBesideRock(Cell rock, Cell beside, s32 rocksBefore)
        : mRock(rock)
        , mBeside(beside)
        , mRocksBefore(rocksBefore)
    {
    }

    std::string Name() const override
    {
        return "Pick up the rock at cell " + std::to_string(mRock);
    }
    Step Next(ActionContext& context) override
    {
        const WorldView& world = context.World();
        const AbeState& abe = world.Abe();
        const bool crouched = abe.mMove == Move::eCrouch;
        const NavNode& rock = world.Map().Nodes()[mRock];
        if (world.Rocks() > mRocksBefore)
        {
            // He has it: up again, unless the ceiling is low there too
            return crouched && !world.Map().Nodes()[mBeside].mLow ? Step::Play(AbeInput::Press(Btn::eUp)) : Step::Done();
        }
        if (!mWalk.HasArrivedAt(world, mBeside))
        {
            if (crouched && world.AbeCell() == mRock) // crouched on the rock itself, no walk
            {
                // Crouched on the rock itself: off it to the cell beside
                return ++mTried > kTriesToLeaveTheRock ? Failed() : Step::Play(AbeInput::Press(world.Map().Nodes()[mBeside].mX < rock.mX ? Btn::eLeft : Btn::eRight));
            }
            const Step walked = context.WalkTo(mWalk, {AbeIsAt(mBeside)}, 0);
            if (!walked.IsDone())
            {
                return walked;
            }
            if (!mWalk.HasArrivedAt(world, mBeside))
            {
                return Step::Failed(FailWhy::eOther, "can't get to the rock");
            }
        }
        if (!crouched)
        {
            return abe.Settled() ? Step::Play(AbeInput::Press(Btn::eDown)) : Step::Play(AbeInput::Wait(1));
        }
        if (++mTried > kTriesToPickUp)
        {
            return Failed();
        }
        const bool rockIsToTheLeft = rock.mX < abe.mX;
        if (abe.mFacingLeft != rockIsToTheLeft)
        {
            return Step::Play(AbeInput::Press(rockIsToTheLeft ? Btn::eLeft : Btn::eRight)); // (a crouched turn)
        }
        return Step::Play(AbeInput::Press(Btn::eAction));
    }

private:
    static Step Failed()
    {
        return Step::Failed(FailWhy::eOther, "the rock wasn't picked up");
    }

    Cell mRock;
    Cell mBeside;
    s32 mRocksBefore;
    Walk mWalk;
    s32 mTried = 0;
};

std::unique_ptr<Action> MakePickUp(const WorldView& world, Cell rock)
{
    const Cell beside = world.StandCellBesideLowRock(rock);
    if (beside >= 0)
    {
        return std::make_unique<PickUpBesideRock>(rock, beside, world.Rocks());
    }
    return std::make_unique<PickUp>(rock, world.Rocks());
}

// Every rock lying on a floor he can stand on and crouch over (one under a low ceiling is made by MakePickUp)
void FindPickUp(const WorldView& world, PossibleActions& actions)
{
    for (const Cell cell : world.RockCells())
    {
        if (world.StandCellBesideLowRock(cell) < 0)
        {
            actions.Add<PickUp>(cell, world.Rocks());
        }
    }
}

} // namespace Bot
