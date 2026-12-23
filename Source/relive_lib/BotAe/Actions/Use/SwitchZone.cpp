#include "Table.hpp"

namespace BotAe {

// Walk into a zone of the map that sets a switch while he stands in it (an invisible switch), and stand there until the switch is on.
class SwitchZone final : public RepeatUntilItWorks
{
public:
    SwitchZone(s32 switchId, Cell cell)
        : mSwitch(switchId)
        , mCell(cell)
    {
    }

    std::string Name() const override
    {
        return "Walk into the zone of switch " + std::to_string(mSwitch);
    }
    u32 Subject() const override
    {
        return static_cast<u32>(mSwitch);
    }
    Facts Preconditions(const WorldView&) const override
    {
        return {AbeIsAt(mCell)};
    }
    Facts ExpectedResult(const WorldView&) const override
    {
        return {SwitchIsOn(mSwitch)};
    }
    AbeInput InputToRepeat(const WorldView&) const override
    {
        return AbeInput::Wait(3);
    }
    s32 InputsBeforeGivingUp() const override
    {
        return 40;
    }
    std::string WhatToSayWhenItDoesNotWork() const override
    {
        return "the zone did not set its switch";
    }

private:
    s32 mSwitch;
    Cell mCell;
};

// Run through a zone that sets Slogs on him, away from them and on, with no stop in it: a stop in it lets them catch him. The run goes
// on for a while after the switch is on, to be clear of them.
class RunThroughSwitchZone final : public Action
{
public:
    static constexpr s32 kFramesToRunOn = 30;
    static constexpr s32 kWaitsBeforeGivingUp = 300;

    RunThroughSwitchZone(s32 switchId, bool toTheLeft)
        : mSwitch(switchId)
        , mToTheLeft(toTheLeft)
    {
    }

    std::string Name() const override
    {
        return "Walk into the zone of switch " + std::to_string(mSwitch);
    }
    Step Next(ActionContext& context) override
    {
        if (!mBegun)
        {
            mBegun = true;
            context.Log("the zone of switch " + std::to_string(mSwitch) + " sets Slogs on him: through it at a run");
        }
        if (context.World().IsTrue(SwitchIsOn(mSwitch)) && ++mRanOn >= kFramesToRunOn)
        {
            return Step::Done();
        }
        if (++mWaited > kWaitsBeforeGivingUp)
        {
            return Step::Failed(FailWhy::eOther, "the zone did not set its switch");
        }
        return Step::Play(AbeInput::Wait(1, (mToTheLeft ? Btn::eLeft : Btn::eRight) | Btn::eRun));
    }

private:
    s32 mSwitch;
    bool mToTheLeft;
    bool mBegun = false;
    s32 mRanOn = 0;
    s32 mWaited = 0;
};

// Through it at a run where it sets Slogs on him and the way to its cell is one straight walk away from them, else walked into
static s32 RunDirection(const WorldView& world, s32 switchId, Cell cell)
{
    const s32 away = world.RunAwayFromSlogsOf(switchId);
    return away != 0 && world.WalksStraightTo(cell, away < 0) ? away : 0;
}

std::unique_ptr<Action> MakeSwitchZone(const WorldView& world, s32 switchId, Cell cell)
{
    const s32 away = RunDirection(world, switchId, cell);
    if (away != 0)
    {
        return std::make_unique<RunThroughSwitchZone>(switchId, away < 0);
    }
    return std::make_unique<SwitchZone>(switchId, cell);
}

// Every zone of the map that sets a switch on, from each of its cells
void FindSwitchZone(const WorldView& world, PossibleActions& actions)
{
    std::set<s32> done;
    for (const NavFeature& zone : world.Map().Input().mFeatures)
    {
        if (zone.mKind != FeatureKind::eSwitchZone || zone.mA != 0 || zone.mSwitch <= 1 || !done.insert(zone.mSwitch).second)
        {
            continue;
        }
        for (const Cell cell : world.CellsInSwitchZone(zone.mSwitch))
        {
            actions.Add<SwitchZone>(zone.mSwitch, cell);
        }
    }
}

} // namespace BotAe
