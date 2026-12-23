#include "Table.hpp"
#include "../StepsAction.hpp"
#include "../Steps/ThrowSteps.hpp"
#include "../../Moves/Throw.hpp"
#include "../../NavGraph.hpp"

namespace BotAe {

// AO: meat thrown over the edge of the screen onto the floor of the Paramites by a hoist up, and then at a run past them as they eat, and up
// that hoist.
class MeatDash final : public StepsAction
{
public:
    // throwKind: a ThrowSpot::Kind times two, plus one where he faces left
    MeatDash(Cell throwFrom, s32 hoistUp, u32 throwKind)
        : StepsAction("Meat over to the Paramites and up the hoist", static_cast<u32>(hoistUp))
        , mThrowFrom(throwFrom)
        , mHoistUp(hoistUp)
        , mKind(static_cast<s32>(throwKind / 2))
        , mFacesLeft((throwKind & 1) != 0)
    {
    }

    // Until the meat is in his hand there must be some to throw
    Step Next(ActionContext& context) override
    {
        const WorldView& world = context.World();
        if (mHoistUp < 0 || mHoistUp >= static_cast<s32>(world.Map().Edges().size()) || mThrowFrom < 0 || mThrowFrom >= static_cast<s32>(world.Map().Nodes().size()))
        {
            return Step::Failed(FailWhy::eOther, "no such cells");
        }
        if (!mIsMeatInHand && world.Rocks() <= 0)
        {
            return Step::Failed(FailWhy::eOther, "no meat");
        }
        return StepsAction::Next(context);
    }

protected:
    std::vector<ActionStep> StepsToTake(const WorldView&) override
    {
        return {
            GoTo(mThrowFrom, "not at the cell the meat is thrown from"),
            WaitUntil(&MeatDash::IsReadyToThrow, &MeatDash::GetReadyToThrow),
            Do(&MeatDash::TakeTheMeatInHand, &MeatDash::WhatIsThrown),
            Do(&MeatDash::LetTheMeatGo),
            WaitUntil(&MeatDash::HasTheThrowPlayedOut, AbeInput::Wait(1)),
            Do(&MeatDash::RunToTheFootOfTheHoist, &MeatDash::WhereHeRunsTo),
            WaitUntil(&MeatDash::IsUpTheHoist, &MeatDash::ClimbTheHoist),
        };
    }

private:
    const NavNode& Foot(const WorldView& world) const
    {
        return world.Map().Nodes()[world.Map().Edges()[static_cast<std::size_t>(mHoistUp)].mFrom];
    }
    const NavNode& Top(const WorldView& world) const
    {
        return world.Map().Nodes()[world.Map().Edges()[static_cast<std::size_t>(mHoistUp)].mTo];
    }

    bool IsReadyToThrow(const WorldView& world)
    {
        return ThrowSteps::IsReady(world, mFacesLeft, true);
    }
    Step GetReadyToThrow(const WorldView& world)
    {
        return ThrowSteps::GetReady(world, mFacesLeft, true);
    }
    AbeInput TakeTheMeatInHand(const WorldView&)
    {
        mIsMeatInHand = true;
        return Throw::TakeInHand();
    }
    std::string WhatIsThrown(const WorldView& world)
    {
        return "meat over to the Paramites by " + std::to_string(Foot(world).mX) + " from " + std::to_string(world.Abe().mX) + ", throw " + std::to_string(mKind);
    }
    AbeInput LetTheMeatGo(const WorldView& world)
    {
        mWaits = 0;
        return Throw::LetGo(mKind, world.Abe().mFacingLeft);
    }
    // The throw played out (waited for that long at most)
    bool HasTheThrowPlayedOut(const WorldView& world)
    {
        return world.Abe().mMove == Move::eIdle || ++mWaits >= 60;
    }
    // At a run to the foot of the hoist, let go there to slide to a stop, and up held as he stands
    AbeInput RunToTheFootOfTheHoist(const WorldView& world)
    {
        mWaits = 0;
        AbeInput run = AbeInput::MoveTo(Foot(world).mX, Gait::eRun);
        run.mSlide = true;
        run.mAfter = Btn::eUp;
        return run;
    }
    std::string WhereHeRunsTo(const WorldView& world)
    {
        return "at a run to " + std::to_string(Foot(world).mX) + " and up the hoist as they eat";
    }
    bool IsUpTheHoist(const WorldView& world)
    {
        return world.Abe().mY <= Top(world).mY + 5 && world.Abe().Settled() && world.Abe().mMove != Move::eHang;
    }
    // Hung from the ledge: up again to climb onto it. Stood at the foot without going up: up again every few asks.
    Step ClimbTheHoist(const WorldView& world)
    {
        const AbeState& abe = world.Abe();
        if (abe.mMove == Move::eHang)
        {
            return Step::Play(AbeInput::Press(Btn::eUp, 12));
        }
        if (abe.mY > Foot(world).mY - 5 && abe.Settled() && ++mWaits > 4)
        {
            mWaits = 0;
            return Step::Play(AbeInput::Press(Btn::eUp, 12));
        }
        return ++mWaits > 200 ? Step::Failed(FailWhy::eOther, "not up the hoist") : Step::Play(AbeInput::Wait(1));
    }

    Cell mThrowFrom;
    s32 mHoistUp;
    s32 mKind;
    bool mFacesLeft;
    bool mIsMeatInHand = false;
    s32 mWaits = 0;
};

std::unique_ptr<Action> MakeMeatDash(Cell throwFrom, s32 hoistUp, u32 throwKind)
{
    return std::make_unique<MeatDash>(throwFrom, hoistUp, throwKind);
}

} // namespace BotAe
