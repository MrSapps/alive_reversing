#include "Table.hpp"

namespace Bot {

// AO: with bees after him, go to the cell past the beast that eats honey and wait there: the bees set upon the beast, and it gives the
// honey up. It reacts to the bees while it waits, so it has its own Next.
class LeadBees final : public Action
{
public:
    static constexpr s32 kWaitsBeforeBeesAreGivenUp = 60;
    static constexpr s32 kWaitsBeforeGivingUp = 300;

    LeadBees(u32 honey, Cell cell, s32 honeySwitch, bool honeyIsThere)
        : mHoney(honey)
        , mCell(cell)
        , mHoneySwitch(honeySwitch)
        , mHoneyIsThere(honeyIsThere)
    {
    }

    std::string Name() const override
    {
        return "Lead the bees past the beast at Honey#" + std::to_string(mHoney);
    }
    Step Next(ActionContext& context) override
    {
        const WorldView& world = context.World();
        // (a honey that is not there any more is as good as given up)
        if (!mHoneyIsThere || world.IsTrue(SwitchIs(mHoneySwitch, 1)))
        {
            return Step::Done();
        }
        if (!mWalk.HasArrivedAt(world, mCell))
        {
            const Step walked = context.WalkTo(mWalk, {AbeIsAt(mCell)}, 0);
            if (!walked.IsDone())
            {
                return walked;
            }
            if (!mWalk.HasArrivedAt(world, mCell))
            {
                return Step::Failed(FailWhy::eOther, "can't get past the beast");
            }
        }
        // There: wait for the bees to come by it. A wait with no bees after him counts twice.
        if (!world.BeesAreAfterHim() && ++mWaited > kWaitsBeforeBeesAreGivenUp)
        {
            return Step::Failed(FailWhy::eOther, "the bees aren't after him to lead");
        }
        if (++mWaited > kWaitsBeforeGivingUp)
        {
            return Step::Failed(FailWhy::eOther, "the bees didn't take to the beast");
        }
        return Step::Play(AbeInput::Wait(2));
    }

private:
    u32 mHoney;
    Cell mCell;
    s32 mHoneySwitch;
    bool mHoneyIsThere;
    Walk mWalk;
    s32 mWaited = 0;
};

std::unique_ptr<Action> MakeLeadBees(const WorldView& world, u32 honey, Cell cell)
{
    const Entity* thing = world.Find(honey);
    return std::make_unique<LeadBees>(honey, cell, thing ? thing->mSwitch : 0, thing != nullptr);
}

} // namespace Bot
