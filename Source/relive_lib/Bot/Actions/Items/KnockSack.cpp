#include "Table.hpp"
#include "../Steps/ThrowSteps.hpp"
#include "../../Moves/Throw.hpp"
#include "../../NavGraph.hpp"
#include <cstdlib>

namespace Bot {

// AO: a rock thrown at a honey sack that hangs over the honey a beast eats, then off that screen at a run from the bees that come out of
// it: they set upon the beast on their way, and it gives the honey up. Each part waits on the game, so it asks for itself.
class KnockSack final : public Action
{
public:
    // throwKind: a ThrowSpot::Kind times two, plus one where he faces left
    KnockSack(u32 sack, Cell throwFrom, s32 throwKind)
        : mSack(sack)
        , mThrowFrom(throwFrom)
        , mKind(throwKind / 2)
        , mFacesLeft((throwKind & 1) != 0)
    {
    }

    std::string Name() const override
    {
        return "Knock down HoneySack#" + std::to_string(mSack);
    }

    Step Next(ActionContext& context) override
    {
        const WorldView& world = context.World();
        const Entity* sack = world.Find(mSack);
        if (!sack)
        {
            return Step::Failed(FailWhy::eOther, "no such entity");
        }
        switch (mPart)
        {
            case Part::eGetInPlace:
                return GetInPlace(context, *sack);
            case Part::eRockInHand:
                mPart = Part::eRunOff;
                return Step::Play(Throw::LetGo(mKind, world.Abe().mFacingLeft));
            case Part::eRunOff:
            {
                const Step ran = RunOffTheScreen(context, *sack);
                if (!ran.IsDone())
                {
                    return ran;
                }
                mPart = Part::eWaitTheBeesOut;
                mWaits = 0;
            }
            // (falls through: the wait begins as he has got away)
            case Part::eWaitTheBeesOut:
                break;
        }
        // Until no bees are after him and the sack is down (seen fallen, or the beast off the honey: off its screen he no longer sees it)
        const bool isOver = ++mWaits > 900 || (mWaits > 120 && !world.BeesAreAfterHim());
        if (!isOver)
        {
            return Step::Play(AbeInput::Wait(2));
        }
        return world.HoneySackIsDown(*sack) ? Step::Done() : Step::Failed(FailWhy::eOther, "the rock missed the honey sack");
    }

private:
    enum class Part : u8
    {
        eGetInPlace,
        eRockInHand,
        eRunOff,
        eWaitTheBeesOut,
    };

    // To the cell the rock is thrown from, facing the sack and still, then the rock into his hand
    Step GetInPlace(ActionContext& context, const Entity& sack)
    {
        const WorldView& world = context.World();
        if (sack.mGone)
        {
            return Step::Done();
        }
        if (world.Rocks() <= 0)
        {
            return Step::Failed(FailWhy::eOther, "out of rocks");
        }
        if (!mWalkToIt.HasArrivedAt(world, mThrowFrom))
        {
            const Cell goal = mThrowFrom;
            const Step walked = context.WalkToAnyCell(mWalkToIt, [goal](Cell cell)
                                                      { return cell == goal; });
            if (walked.IsPlay())
            {
                return walked;
            }
            if (!walked.IsDone() || !mWalkToIt.HasArrivedAt(world, mThrowFrom))
            {
                return Step::Failed(FailWhy::eOther, "not at the cell the sack is hit from");
            }
        }
        if (!ThrowSteps::IsReady(world, mFacesLeft, false))
        {
            return ThrowSteps::GetReady(world, mFacesLeft, false);
        }
        mPart = Part::eRockInHand;
        context.Log("throwing a rock at the honey sack at " + std::to_string(sack.mX1) + "," + std::to_string(sack.mY1) + ", throw " + std::to_string(mKind));
        return Step::Play(Throw::TakeInHand());
    }

    // To a cell of another screen at his height by the way there, not one at a screen's edge (a stop there slides him over and back)
    Step RunOffTheScreen(ActionContext& context, const Entity& sack)
    {
        const NavGraph* map = &context.World().Map();
        if (!mHasBegunRunningOff)
        {
            mHasBegunRunningOff = true;
            mScreen = map->CameraOf(sack.mX1, sack.mY1);
            mHeight = context.World().Abe().mY;
            context.Log("off the honey sack's screen at a run from the bees");
        }
        const s32 screen = mScreen;
        const s32 height = mHeight;
        const Step walked = context.HurryToAnyCell(
            mWalkOff, [map, screen, height](Cell cell)
            {
                const NavNode& node = map->Nodes()[cell];
                return !node.mRide && !node.mHazard && std::abs(node.mY - height) <= 30 && map->CameraOf(node.mX, node.mY - 5) != screen && !map->AtScreenEdge(cell);
            });
        return walked.IsPlay() || walked.IsDone() ? walked : Step::Failed(FailWhy::eOther, "nowhere off the sack's screen to run to");
    }

    u32 mSack;
    Cell mThrowFrom;
    s32 mKind;
    bool mFacesLeft;
    Part mPart = Part::eGetInPlace;
    s32 mWaits = 0;
    s32 mScreen = 0;
    s32 mHeight = 0;
    bool mHasBegunRunningOff = false;
    Walk mWalkToIt;
    Walk mWalkOff;
};

std::unique_ptr<Action> MakeKnockSack(u32 sack, Cell throwFrom, s32 throwKind)
{
    return std::make_unique<KnockSack>(sack, throwFrom, throwKind);
}

} // namespace Bot
