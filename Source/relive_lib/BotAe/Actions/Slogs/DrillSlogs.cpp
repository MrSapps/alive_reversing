#include "Table.hpp"
#include <optional>

namespace BotAe {

// Drills that a lever sets going, over Slogs the map has put to sleep: pull the lever so that the drills kill them, wait until they are
// dead, and pull it again so that the drills are off (and their cells can be crossed). What to do next is read from the drills each time
// (the lever may be on already, or the Slogs dead), so it asks for itself and is not a list of steps.
class DrillSlogs final : public Action
{
public:
    explicit DrillSlogs(u32 lever)
        : mLever(lever)
    {
    }

    std::string Name() const override
    {
        return "Drill the Slogs with #" + std::to_string(mLever);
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
        Facts dead;
        for (const Entity* drill : world.Things(EntityKind::eDrill))
        {
            if (drill->mInputs[0] == 1 && drill->mSwitch == world.Find(mLever)->mSwitch)
            {
                dead.push_back(SwitchIs(World::HazardSwitch(drill->mId), 1));
            }
        }
        return dead;
    }

    Step Next(ActionContext& context) override
    {
        const WorldView& world = context.World();
        const Entity* lever = world.Find(mLever);
        if (!lever)
        {
            return Step::Failed(FailWhy::eOther, "no such entity");
        }
        const WorldView::DrillsOfASwitch drills = world.DrillsWorkedBy(lever->mSwitch);
        const bool drillsGo = (world.Switch(lever->mSwitch) != 0) == (drills.mGoingValue != 0);
        if (mPart == Part::eTurnThemOn && (drillsGo || drills.mSlogsAsleep == 0))
        {
            mPart = Part::eWaitForTheSlogs;
            mUse.Forget();
        }
        if (mPart == Part::eWaitForTheSlogs)
        {
            if (const std::optional<Step> waiting = WaitForTheSlogs(context, drills, drillsGo))
            {
                return *waiting;
            }
        }
        if (mPart == Part::eTurnThemOff && !drillsGo)
        {
            return drills.mSlogsAsleep == 0 ? Step::Done() : Step::Failed(FailWhy::eOther, "the drills are off and Slogs are left");
        }
        const Step pulled = context.Use(mUse, mLever, mPart == Part::eTurnThemOn ? drills.mGoingValue : (drills.mGoingValue != 0 ? 0 : 1));
        return pulled.IsDone() ? Step::Play(AbeInput::Wait(1)) : pulled;
    }

private:
    enum class Part : u8
    {
        eTurnThemOn,
        eWaitForTheSlogs,
        eTurnThemOff,
    };
    // No step: the Slogs are dead, or the drills are off
    std::optional<Step> WaitForTheSlogs(ActionContext& context, const WorldView::DrillsOfASwitch& drills, bool drillsGo)
    {
        if (drills.mSlogsAsleep > 0 && drillsGo)
        {
            mFramesWaited += 2;
            return mFramesWaited > kMostFramesToWait ? Step::Failed(FailWhy::eOther, "the drills did not get the Slogs") : Step::Play(AbeInput::Wait(2));
        }
        if (drills.mSlogsAsleep == 0 && mFramesWaited > 0)
        {
            context.Log("the Slogs under the drills of switch " + std::to_string(context.World().Find(mLever)->mSwitch) + " are dead after " + std::to_string(mFramesWaited) + " frames: the lever again");
        }
        mPart = Part::eTurnThemOff;
        return std::nullopt;
    }

    static constexpr s32 kMostFramesToWait = 400;

    u32 mLever;
    Part mPart = Part::eTurnThemOn;
    s32 mFramesWaited = 0;
    UseInProgress mUse;
};

// Every lever that sets going drills over Slogs asleep
void FindDrillSlogs(const WorldView& world, PossibleActions& actions)
{
    for (const Entity* lever : world.Things(EntityKind::eLever))
    {
        bool slogsAsleep = false;
        for (const Entity* drill : world.Things(EntityKind::eDrill))
        {
            slogsAsleep = slogsAsleep || (drill->mInputs[0] == 1 && drill->mSwitch > 1 && drill->mSwitch == lever->mSwitch && world.DrillsWorkedBy(lever->mSwitch).mSlogsAsleep > 0);
        }
        if (lever->mOp == 2 && slogsAsleep && world.SpotOnSide(*lever, -1).mCell >= 0)
        {
            actions.Add<DrillSlogs>(lever->mId);
        }
    }
}

} // namespace BotAe
