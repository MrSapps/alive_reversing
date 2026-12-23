#include "Table.hpp"
#include "../../NavGraph.hpp"

namespace BotAe {

static constexpr s32 kStillToBeSure = 10;
static constexpr s32 kWaitForItToSettle = 120;
static constexpr s32 kMostPulls = 4;
static constexpr s32 kTimeToSetOff = 30;
static constexpr s32 kStillAfterAPull = 20;
static constexpr s32 kMostWaitAfterAPull = 900;

// A lift that was sent off by its mover's lever: pull the lever and watch the lift until it stands still. At the stop that is it; anywhere
// else, pull again (which way the mover sends the lift depends on where it was last sent), up to four pulls. It reacts to the lift's
// movement frame by frame, so it asks for itself and is not a list of steps.
class LiftCallByLever final : public Action
{
public:
    LiftCallByLever(u32 lever, s32 stopFeature)
        : mLever(lever)
        , mStopFeature(stopFeature)
    {
    }

    std::string Name() const override
    {
        return "Call the lift back with Lever#" + std::to_string(mLever);
    }
    u32 Subject() const
    {
        return mLever;
    }
    Facts Preconditions(const WorldView& world) const
    {
        return {AbeIsAt(world.SpotOnSide(*world.Find(mLever), -1).mCell)};
    }
    Facts ExpectedResult(const WorldView& world) const
    {
        const NavFeature& stop = world.Map().Input().mFeatures[mStopFeature];
        return {LiftIsAt(stop.mX1, stop.mX2, world.HeightOfLiftStop(mStopFeature))};
    }

    Step Next(ActionContext& context) override;

private:

    u32 mLever;
    s32 mStopFeature;
    bool mPulling = true; // (false: the pull is made and the lift is waited for)
    s32 mAsks = 0;
    s32 mPulls = 0;
    s32 mLastHeight = -100000;
    s32 mStill = 0;
    UseInProgress mUse;
};

Step LiftCallByLever::Next(ActionContext& context)
{
    const WorldView& world = context.World();
    const Entity* lever = world.Find(mLever);
    if (!lever || mStopFeature < 0 || mStopFeature >= static_cast<s32>(world.Map().Input().mFeatures.size()))
    {
        return Step::Failed(FailWhy::eOther, "no such entity");
    }
    const NavFeature& stop = world.Map().Input().mFeatures[mStopFeature];
    const s32 stopY = world.HeightOfLiftStop(mStopFeature);
    const s32 height = world.LiftHeightAtItsStop(stop);
    mStill = height == mLastHeight ? mStill + 1 : 0;
    mLastHeight = height;
    if (mPulling)
    {
        const bool there = world.LiftStandsAtItsStop(stop, stopY);
        if (there && mStill >= kStillToBeSure)
        {
            return world.Abe().Settled() ? Step::Done() : Step::Play(AbeInput::Wait(1));
        }
        // (still on its way somewhere: where it ends up first)
        if (there || (mStill < kStillToBeSure && mAsks++ < kWaitForItToSettle))
        {
            return Step::Play(AbeInput::Wait(1));
        }
        if (mPulls >= kMostPulls)
        {
            return Step::Failed(FailWhy::eOther, "the lift didn't come back");
        }
        const Step pulled = context.Use(mUse, mLever, world.Switch(lever->mSwitch) != 0 ? 0 : 1);
        if (!pulled.IsDone())
        {
            return pulled;
        }
        mPulls++;
        context.Log("switch " + std::to_string(lever->mSwitch) + " now " + std::to_string(world.Switch(lever->mSwitch)) + ": is the lift coming back to " + std::to_string(stopY) + "?");
        mPulling = false;
        mAsks = 0;
        mStill = 0;
    }
    // Given the time to set off, then until it stands still
    if (mAsks++ < kTimeToSetOff || (mStill < kStillAfterAPull && mAsks < kMostWaitAfterAPull))
    {
        return Step::Play(AbeInput::Wait(1));
    }
    mPulling = true;
    mAsks = 0;
    return Step::Play(AbeInput::Wait(1));
}

// Every lever of a lift's mover, for each lift stop that no lift stands at (where the map has levers that call lifts)
void FindLiftCallByLever(const WorldView& world, PossibleActions& actions)
{
    const std::vector<NavFeature>& features = world.Map().Input().mFeatures;
    for (s32 f = 0; f < static_cast<s32>(features.size()) && world.LeversCallLifts(); f++)
    {
        const NavFeature& stop = features[f];
        if (!world.IsLiftStop(f) || stop.mSwitch <= 1 || stop.mA || world.LiftStandsAtItsStop(stop, world.HeightOfLiftStop(f)))
        {
            continue;
        }
        for (const Entity* lever : world.Things(EntityKind::eLever))
        {
            if (lever->mSwitch == stop.mSwitch && world.SpotOnSide(*lever, -1).mCell >= 0)
            {
                actions.Add<LiftCallByLever>(lever->mId, f);
            }
        }
    }
}

} // namespace BotAe
