#include "InvisAgain.hpp"
#include "../../NavGraph.hpp"

namespace Bot {

InvisAgain::InvisAgain(Cell trapCell)
    : mTrapCell(trapCell)
{
}

std::string InvisAgain::Name() const
{
    return "Off the ghost trap's screen and back for its power, to cell " + std::to_string(mTrapCell);
}

u32 InvisAgain::Subject() const
{
    return static_cast<u32>(mTrapCell);
}

Facts InvisAgain::Preconditions(const WorldView&) const
{
    return {AbeIsAt(mTrapCell)};
}

Facts InvisAgain::ExpectedResult(const WorldView&) const
{
    return {HasPower(Power::eInvisible)};
}

// The screen of a place is that of the point a little above it
static s32 ScreenOf(const NavGraph& map, s32 x, s32 y)
{
    return map.CameraOf(x, y - 5);
}

s32 InvisAgain::TrapScreen(const WorldView& world) const
{
    const NavNode& trap = world.Map().Nodes()[mTrapCell];
    return ScreenOf(world.Map(), trap.mX, trap.mY);
}

bool InvisAgain::IsGoal(const WorldView& world, Cell cell) const
{
    const NavNode& node = world.Map().Nodes()[cell];
    return mWalking == Walking::eBackToTheTrap ? cell == mTrapCell : ScreenOf(world.Map(), node.mX, node.mY) != TrapScreen(world);
}

// A power that is held and not yet used is fresh; one that is on is waited out, as the trap gives none while it is. Once the screen has
// been left, the power coming is enough. Else: a walk off the screen (up to three), a walk back (six walks in all), a wait for the power.
Step InvisAgain::Next(ActionContext& context)
{
    const WorldView& world = context.World();
    while (true)
    {
        const AbeState& abe = world.Abe();
        mHasLeftTheScreen = mHasLeftTheScreen || ScreenOf(world.Map(), abe.mX, abe.mY) != TrapScreen(world);
        if (world.InvisibilityHeld() || (mHasLeftTheScreen && world.InvisibilityComing()))
        {
            return Step::Done();
        }
        if (mWalk.UnderWay() || mBeginsAWalk)
        {
            mBeginsAWalk = false;
            const Step walked = context.WalkToAnyCell(mWalk, [this, &world](Cell cell)
                                                      { return IsGoal(world, cell); });
            if (walked.IsPlay() || walked.mKind == Step::Kind::eFailed)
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
            mWalking = Walking::eOffTheScreen;
            mBeginsAWalk = true;
        }
        else if (world.AbeCell() != mTrapCell)
        {
            if (++mWalks > kMostWalks)
            {
                return Step::Failed(FailWhy::eOther, "can't get back to the ghost trap");
            }
            mWalking = Walking::eBackToTheTrap;
            mBeginsAWalk = true;
        }
        else
        {
            // It gives the power a second or so after its screen is back, as he stands there without it
            return ++mAsksToWait > kMostAsksToWait ? Step::Failed(FailWhy::eOther, "the ghost trap gave nothing") : Step::Play(AbeInput::Wait(2));
        }
    }
}

} // namespace Bot
