#include "TestWorld.hpp"

namespace Bot {

// An action that goes to a cell. HasArrivedAt asks whether the walk is over, the other asks whether he is on the cell.
class StandsOnACell final : public Action
{
public:
    StandsOnACell(Cell cell, bool asksTheWalk)
        : mCell(cell)
        , mAsksTheWalk(asksTheWalk)
    {
    }
    std::string Name() const override
    {
        return "Stand on a cell";
    }
    Step Next(ActionContext& context) override
    {
        const bool there = mAsksTheWalk ? mWalk.HasArrivedAt(context.World(), mCell) : context.World().AbeCell() == mCell;
        if (!there)
        {
            const Step walked = context.WalkTo(mWalk, {AbeIsAt(mCell)}, 0);
            if (!walked.IsDone())
            {
                return walked;
            }
        }
        return Step::Done();
    }

private:
    Cell mCell;
    bool mAsksTheWalk;
    Walk mWalk;
};

static std::string PlayedByAnActionThatAsks(bool asksTheWalk)
{
    TestWorld world;
    world.Floor(0, 800).Abe(12).CrouchedAfterAMove();
    StandsOnACell action(world.CellNear(300), asksTheWalk);
    EXPECT_TRUE(world.Play(action));
    return world.Signature();
}

// He is on the cell after the move to it, crouched: the walk goes on until he stands up
TEST(Walk, DISABLED_IsNotOverUntilHeStandsOnTheCell)
{
    EXPECT_EQ(PlayedByAnActionThatAsks(true), "1:312:0:0:1 3:0:1:12:0 "); // the move, then up from the crouch
}

TEST(Walk, DISABLED_AnActionThatAsksTheCellIsDoneWhileHeIsStillCrouched)
{
    EXPECT_EQ(PlayedByAnActionThatAsks(false), "1:312:0:0:1 "); // the move only: he is left crouched
}

} // namespace Bot
