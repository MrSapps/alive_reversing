#include "Table.hpp"
#include "../../NavGraph.hpp"
#include <optional>

namespace BotAe {

// A lift that was ridden off a stop, whose mover's wheel still has its switch on: turn the wheel until that switch goes off (the lift goes
// back), let go for a moment, then turn it until the switch is on again and let go as it is (turned on, it would go off again): the lift
// comes to the stop. Each part waits on the game, so it asks for itself and is not a list of steps.
class LiftCallByWheel final : public Action
{
public:
    LiftCallByWheel(u32 wheel, s32 stopFeature)
        : mWheel(wheel)
        , mStopFeature(stopFeature)
    {
    }

    std::string Name() const override
    {
        return "Bring the lift back with WorkWheel#" + std::to_string(mWheel);
    }
    u32 Subject() const
    {
        return mWheel;
    }
    Facts Preconditions(const WorldView& world) const
    {
        return {AbeIsAt(world.SpotOnSide(*world.Find(mWheel), -1).mCell)};
    }
    Facts ExpectedResult(const WorldView& world) const
    {
        const NavFeature& stop = world.Map().Input().mFeatures[mStopFeature];
        return {LiftIsAt(stop.mX1, stop.mX2, world.HeightOfLiftStop(mStopFeature))};
    }

    Step Next(ActionContext& context) override
    {
        const WorldView& world = context.World();
        if (!world.Find(mWheel) || mStopFeature < 0 || mStopFeature >= static_cast<s32>(world.Map().Input().mFeatures.size()))
        {
            return Step::Failed(FailWhy::eOther, "no such entity");
        }
        if (mPart == Part::eTurnItOff)
        {
            const Step turned = context.Use(mUse, mWheel, 0);
            if (!turned.IsDone())
            {
                return turned;
            }
            GoOnTo(Part::eLetGo);
        }
        if (mPart == Part::eLetGo)
        {
            if (const std::optional<Step> waiting = LetGoOfTheWheel(world))
            {
                return *waiting;
            }
        }
        if (mPart == Part::eTurnItOn)
        {
            if (const std::optional<Step> turning = TurnItOn(context))
            {
                return *turning;
            }
        }
        return WaitForTheLift(world);
    }

private:
    enum class Part : u8
    {
        eTurnItOff,
        eLetGo,
        eTurnItOn,
        eWaitForTheLift,
    };
    void GoOnTo(Part part)
    {
        mPart = part;
        mAsks = 0;
    }
    // Let go, and off the wheel, before it is turned again. No step: he is.
    std::optional<Step> LetGoOfTheWheel(const WorldView& world)
    {
        if (mAsks++ < kFramesToLetGo || !world.Abe().Settled())
        {
            return mAsks < kMostFramesToLetGo ? Step::Play(AbeInput::Wait(1)) : Step::Failed(FailWhy::eOther, "he didn't come off the wheel");
        }
        GoOnTo(Part::eTurnItOn);
        return std::nullopt;
    }
    // Turned till its switch is on, and let go then. No step: it is on.
    std::optional<Step> TurnItOn(ActionContext& context)
    {
        const WorldView& world = context.World();
        const s32 wheelSwitch = world.Find(mWheel)->mSwitch;
        if (world.Switch(wheelSwitch) == 0)
        {
            return ++mAsks < kMostFramesToTurnItOn ? Step::Play(AbeInput::Wait(1, Btn::eUp)) : Step::Failed(FailWhy::eOther, "switch " + std::to_string(wheelSwitch) + " didn't come on");
        }
        const s32 stopY = world.HeightOfLiftStop(mStopFeature);
        context.Log("switch " + std::to_string(wheelSwitch) + " off and on again: the lift comes back to " + std::to_string(stopY));
        GoOnTo(Part::eWaitForTheLift);
        return std::nullopt;
    }
    Step WaitForTheLift(const WorldView& world)
    {
        const NavFeature& stop = world.Map().Input().mFeatures[mStopFeature];
        if (world.LiftStandsAtItsStop(stop, world.HeightOfLiftStop(mStopFeature)))
        {
            return world.Abe().Settled() ? Step::Done() : Step::Play(AbeInput::Wait(2));
        }
        return ++mAsks < kMostFramesToWaitForTheLift ? Step::Play(AbeInput::Wait(2)) : Step::Failed(FailWhy::eOther, "the lift didn't come back");
    }

    static constexpr s32 kFramesToLetGo = 20;
    static constexpr s32 kMostFramesToLetGo = 200;
    static constexpr s32 kMostFramesToTurnItOn = 120;
    static constexpr s32 kMostFramesToWaitForTheLift = 900;

    u32 mWheel;
    s32 mStopFeature;
    Part mPart = Part::eTurnItOff;
    s32 mAsks = 0;
    UseInProgress mUse;
};

// Every wheel of a lift's mover whose switch is on, for each lift stop that no lift stands at
void FindLiftCallByWheel(const WorldView& world, PossibleActions& actions)
{
    const std::vector<NavFeature>& features = world.Map().Input().mFeatures;
    for (s32 f = 0; f < static_cast<s32>(features.size()); f++)
    {
        const NavFeature& stop = features[f];
        const s32 stopY = world.HeightOfLiftStop(f);
        const bool isStop = world.IsLiftStop(f);
        if (!isStop || stop.mSwitch <= 1 || stop.mA || world.LiftStandsAtItsStop(stop, stopY) || world.Switch(stop.mSwitch) == 0)
        {
            continue;
        }
        for (const Entity* wheel : world.Things(EntityKind::eWorkWheel))
        {
            if (wheel->mSwitch == stop.mSwitch && wheel->mInputs[1] > 0 && !wheel->mHoldOnly && world.SpotOnSide(*wheel, -1).mCell >= 0)
            {
                actions.Add<LiftCallByWheel>(wheel->mId, f);
            }
        }
    }
}

} // namespace BotAe
