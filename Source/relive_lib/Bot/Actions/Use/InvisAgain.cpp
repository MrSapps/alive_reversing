#include "Table.hpp"
#include "../../NavGraph.hpp"

namespace Bot {

static constexpr s32 kMostWalksOffTheScreen = 3;
static constexpr s32 kMostWalks = 6;
static constexpr s32 kMostAsksToWait = 400;

// A ghost trap that has given its power gives it again once its screen is left and come back to: off the screen of the cell, back to that
// cell, and there until he has the power. It reacts to where he is and what has been given, so it asks for itself.
class InvisAgain final : public Action
{
public:
    explicit InvisAgain(Cell trapCell)
        : mTrapCell(trapCell)
    {
    }

    std::string Name() const override
    {
        return "Off the ghost trap's screen and back for its power, to cell " + std::to_string(mTrapCell);
    }

    // A power that is held and not yet used is fresh; one that is on is waited out, as the trap gives none while it is. Once the screen has
    // been left, the power coming is enough. Else: a walk off the screen (up to three), a walk back (six walks in all), a wait for the power.
    Step Next(ActionContext& context) override
    {
        const WorldView& world = context.World();
        while (true)
        {
            mHasLeftTheScreen = mHasLeftTheScreen || ScreenOf(world.Map(), world.Abe().mX, world.Abe().mY) != TrapScreen(world.Map());
            if (world.InvisibilityHeld() || (mHasLeftTheScreen && world.InvisibilityComing()))
            {
                return Step::Done();
            }
            if (mWalk.UnderWay() || mBeginsAWalk)
            {
                mBeginsAWalk = false;
                const Step walked = context.WalkToAnyCell(mWalk, [this, map = &world.Map()](Cell cell)
                                                          { return IsGoal(*map, cell); });
                if (!walked.IsDone())
                {
                    return walked;
                }
            }
            if (!mHasLeftTheScreen)
            {
                if (++mWalks > kMostWalksOffTheScreen)
                {
                    return Step::Failed(FailWhy::eOther, "no way off the ghost trap's screen");
                }
                context.Log("off the ghost trap's screen and back, for its power again");
                mIsWalkingBack = false;
                mBeginsAWalk = true;
            }
            else if (!mWalk.HasArrivedAt(world, mTrapCell))
            {
                if (++mWalks > kMostWalks)
                {
                    return Step::Failed(FailWhy::eOther, "can't get back to the ghost trap");
                }
                mIsWalkingBack = true;
                mBeginsAWalk = true;
            }
            else
            {
                // It gives the power a second or so after its screen is back, as he stands there without it
                return ++mAsksToWait > kMostAsksToWait ? Step::Failed(FailWhy::eOther, "the ghost trap gave nothing") : Step::Play(AbeInput::Wait(2));
            }
        }
    }

private:
    // The screen of a place is that of the point a little above it
    static s32 ScreenOf(const NavGraph& map, s32 x, s32 y)
    {
        return map.CameraOf(x, y - 5);
    }
    s32 TrapScreen(const NavGraph& map) const
    {
        return ScreenOf(map, map.Nodes()[mTrapCell].mX, map.Nodes()[mTrapCell].mY);
    }
    bool IsGoal(const NavGraph& map, Cell cell) const
    {
        const NavNode& node = map.Nodes()[cell];
        return mIsWalkingBack ? cell == mTrapCell : ScreenOf(map, node.mX, node.mY) != TrapScreen(map);
    }

    Cell mTrapCell;
    bool mIsWalkingBack = false;
    bool mBeginsAWalk = false;
    bool mHasLeftTheScreen = false;
    s32 mWalks = 0;
    s32 mAsksToWait = 0;
    Walk mWalk;
};

std::unique_ptr<Action> MakeInvisAgain(Cell trapCell)
{
    return std::make_unique<InvisAgain>(trapCell);
}

} // namespace Bot
