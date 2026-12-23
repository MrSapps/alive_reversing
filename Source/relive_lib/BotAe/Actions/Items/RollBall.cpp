#include "../StepsAction.hpp"
#include "../../NavGraph.hpp"
#include "Table.hpp"

namespace BotAe {

// AO: a stone ball is let go by stepping on its plate and rolls along that floor, crushing what is on it. Step on the plate, run ahead of
// the ball to the foot of the nearest hoist up off that floor, and up it.
class RollBall final : public StepsAction
{
public:
    RollBall(u32 ball, s32 hoistUp, Cell cellBeforeThePlate)
        : StepsAction("Set off RollingBall#" + std::to_string(ball), ball)
        , mBall(ball)
        , mHoistUp(hoistUp)
        , mCellBeforeThePlate(cellBeforeThePlate)
    {
    }

    Facts Preconditions(const WorldView&) const override
    {
        return {AbeIsAt(mCellBeforeThePlate)};
    }
    Facts ExpectedResult(const WorldView& world) const override
    {
        const Entity* ball = world.Find(mBall);
        const WorldView::RollingBallFacts plate = WorldView::RollingBallOf(*ball);
        return {SwitchIs(ball->mSwitch, 1), SwitchIs(plate.mPlateSwitch, 1), AbeIsAt(world.Map().Edges()[mHoistUp].mTo)};
    }

    // Until he is on the plate the ball must not have been let go already
    Step Next(ActionContext& context) override
    {
        const WorldView& world = context.World();
        const Entity* ball = world.Find(mBall);
        if (!ball || mHoistUp < 0 || mHoistUp >= static_cast<s32>(world.Map().Edges().size()))
        {
            return Step::Failed(FailWhy::eOther, "no such entity");
        }
        if (!mIsOnThePlate && world.RealSwitch(ball->mSwitch) != 0)
        {
            return Step::Failed(FailWhy::eOther, "the ball is gone already");
        }
        return StepsAction::Next(context);
    }

protected:
    std::vector<ActionStep> StepsToTake(const WorldView& world) override
    {
        return {
            GoTo(mCellBeforeThePlate, "not at the cell before the plate"),
            WaitUntil(&StepsAction::IsStill, AbeInput::Wait(1)),
            Do(&RollBall::StepOntoThePlate).Saying(WhatIsDoneOntoThePlate(world)),
            Do(&RollBall::RunToTheFootOfTheHoist).Saying("at a run from the ball to " + std::to_string(FootOfTheHoist(world).mX) + " and up the hoist"),
            WaitUntil(&RollBall::IsUpOnTheLedge, &RollBall::WaitForTheClimb),
        };
    }

private:
    const NavNode& FootOfTheHoist(const WorldView& world) const
    {
        return world.Map().Nodes()[world.Map().Edges()[mHoistUp].mFrom];
    }
    const NavNode& TopOfTheHoist(const WorldView& world) const
    {
        return world.Map().Nodes()[world.Map().Edges()[mHoistUp].mTo];
    }
    s32 PlateX(const WorldView& world) const
    {
        const NavNode& before = world.Map().Nodes()[mCellBeforeThePlate];
        return before.mX - WorldView::RollingBallOf(*world.Find(mBall)).mRollsToward * NavGraph::GridStep(before.mHalf);
    }
    std::string WhatIsDoneOntoThePlate(const WorldView& world) const
    {
        return "onto the plate at " + std::to_string(PlateX(world)) + " for the rolling ball at " + std::to_string(world.Find(mBall)->CentreX());
    }

    AbeInput StepOntoThePlate(const WorldView& world)
    {
        mIsOnThePlate = true;
        return AbeInput::MoveTo(PlateX(world), Gait::eWalk);
    }
    // At a run to the foot, let go there to slide to a stop, and up held as he stands
    AbeInput RunToTheFootOfTheHoist(const WorldView& world)
    {
        AbeInput run = AbeInput::MoveTo(FootOfTheHoist(world).mX, Gait::eRun);
        run.mSlide = true;
        run.mAfter = Btn::eUp;
        return run;
    }
    bool IsUpOnTheLedge(const WorldView& world)
    {
        return world.Abe().mY <= TopOfTheHoist(world).mY + 5 && world.Abe().Settled();
    }
    // Stood at the foot without going up: up again every few asks
    Step WaitForTheClimb(const WorldView& world)
    {
        const AbeState& abe = world.Abe();
        if (abe.mY > FootOfTheHoist(world).mY - 5 && abe.Settled() && ++mWaits > 4)
        {
            mWaits = 0;
            return Step::Play(AbeInput::Press(Btn::eUp, 12));
        }
        if (++mWaits > 200)
        {
            return Step::Failed(FailWhy::eOther, "not up out of the ball's way");
        }
        return Step::Play(AbeInput::Wait(1));
    }

    u32 mBall;
    s32 mHoistUp;
    Cell mCellBeforeThePlate;
    bool mIsOnThePlate = false;
    s32 mWaits = 0;
};

// The cell of the map that the ball's plate lies on, or -1
static Cell PlateOf(const WorldView& world, const Entity& ball)
{
    const WorldView::RollingBallFacts facts = WorldView::RollingBallOf(ball);
    return world.Map().NodeAt((facts.mPlateLeft + facts.mPlateRight) / 2, facts.mPlateY, ball.mHalf, 30);
}

// The cell next to the plate on the side the ball rolls to: he comes to the plate from there. -1 where the ball is on that side already.
static Cell CellBeforeThePlate(const WorldView& world, const Entity& ball, Cell plate)
{
    const NavNode& on = world.Map().Nodes()[plate];
    const s32 direction = WorldView::RollingBallOf(ball).mRollsToward;
    const bool ballComesFromTheFarSide = (ball.CentreX() - on.mX) * direction <= 0;
    return ballComesFromTheFarSide ? world.Map().NodeAt(on.mX + direction * NavGraph::GridStep(on.mHalf), on.mY, on.mHalf, 6) : -1;
}

// The nearest hoist up off the floor of the plate, on the side the ball rolls to: the edge's number, or -1
static s32 NearestHoistUpFrom(const NavGraph& map, const NavNode& plate, s32 direction)
{
    s32 best = -1;
    for (s32 i = 0; i < static_cast<s32>(map.Edges().size()); i++)
    {
        const NavEdge& edge = map.Edges()[i];
        const NavNode& from = map.Nodes()[edge.mFrom];
        const bool isOnTheFloorAhead = edge.mKind == EdgeKind::eHoistUp && from.mHalf == plate.mHalf && std::abs(from.mY - plate.mY) <= 10 && (from.mX - plate.mX) * direction > 0;
        const bool isHighEnough = map.Nodes()[edge.mTo].mY <= plate.mY - 50;
        const bool isNearer = best < 0 || std::abs(from.mX - plate.mX) < std::abs(map.Nodes()[map.Edges()[best].mFrom].mX - plate.mX);
        best = isOnTheFloorAhead && isHighEnough && isNearer ? i : best;
    }
    return best;
}

// Every ball that a plate lets go, from the cell before its plate, with the nearest hoist up off its floor
void FindRollBall(const WorldView& world, PossibleActions& actions)
{
    for (const Entity* ball : world.Things(EntityKind::eRollingBall))
    {
        const WorldView::RollingBallFacts facts = WorldView::RollingBallOf(*ball);
        const Cell plate = ball->mSwitch > 1 && facts.mIsLetGoByAPlate && facts.mPlateSwitch > 1 ? PlateOf(world, *ball) : -1;
        const Cell before = plate >= 0 ? CellBeforeThePlate(world, *ball, plate) : -1;
        const s32 hoist = before >= 0 ? NearestHoistUpFrom(world.Map(), world.Map().Nodes()[plate], facts.mRollsToward) : -1;
        if (hoist >= 0)
        {
            actions.Add<RollBall>(ball->mId, hoist, before);
        }
    }
}

} // namespace BotAe
