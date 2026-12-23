#include "Table.hpp"
#include <cstdlib>
#include "../../Moves/Say.hpp"

namespace Bot {

// AE, the Brewery: a hello to the Mudokon that gives the healing ring (Mudokon.cpp, Brain_0_GiveRings: on its screen, with no
// ring, a hello: "Say "Hi" to get a chant ring"), and wait for the ring.
class HealRing final : public Action
{
public:
    static constexpr s32 kMostHellos = 5;
    static constexpr s32 kFramesToWait = 150;  // for the hello and the ring

    // framesStanding: how long the floor's Sligs are to leave him unseen where he stands (0: none; the planner knows whether Mudokons are saved)
    HealRing(u32 giver, Cell standAt, s32 framesStanding)
        : mGiver(giver)
        , mStandAt(standAt)
        , mFramesStanding(framesStanding)
    {
    }

    std::string Name() const override
    {
        return "Get the healing ring from Mudokon#" + std::to_string(mGiver);
    }
    u32 Subject() const
    {
        return mGiver;
    }
    Facts Preconditions(const WorldView&) const
    {
        return {AbeIsAt(mStandAt)};
    }
    Facts ExpectedResult(const WorldView&) const
    {
        return {HasPower(Power::eHealing)};
    }

    Step Next(ActionContext& context) override
    {
        const WorldView& world = context.World();
        if (world.HasPower(Power::eHealing))
        {
            context.SetGoalStandFrames(0);
            context.Log("he has the healing ring");
            return Step::Done();
        }
        const Entity* giver = world.Find(mGiver);
        if (!giver || giver->mGone)
        {
            context.SetGoalStandFrames(0);
            return Step::Failed(FailWhy::eOther, "the ring giver isn't there");
        }
        context.SetGoalStandFrames(mFramesStanding);
        if (!mWalk.HasArrivedAt(world, mStandAt))
        {
            const Step walked = context.WalkTo(mWalk, {AbeIsAt(mStandAt)}, 0);
            if (!walked.IsDone())
            {
                return walked;
            }
            if (!mWalk.HasArrivedAt(world, mStandAt))
            {
                context.SetGoalStandFrames(0);
                return Step::Failed(FailWhy::eOther, "not at the cell on the ring giver's screen");
            }
        }
        return SayHello(context, *giver);
    }

private:
    // It greets him first as he comes onto its screen (60 frames on); then a hello of his: okay, and the ring
    Step SayHello(ActionContext& context, const Entity& giver)
    {
        const AbeState& abe = context.World().Abe();
        if (!abe.Settled())
        {
            return Step::Play(AbeInput::Wait(1));
        }
        if (mFramesToWait > 0)
        {
            mFramesToWait--;
            return Step::Play(AbeInput::Wait(1));
        }
        if (++mHellos > kMostHellos)
        {
            context.SetGoalStandFrames(0);
            return Step::Failed(FailWhy::eOther, "no ring for a hello");
        }
        const bool left = giver.CentreX() < abe.mX;
        if (abe.mFacingLeft != left && std::abs(giver.CentreX() - abe.mX) > 10)
        {
            mHellos--; // turning round is no try
            return Step::Play(AbeInput::Face(left));
        }
        mFramesToWait = kFramesToWait;
        context.Log("hello to the ring giver Mudokon#" + std::to_string(mGiver));
        return Step::Play(Say::Hello());
    }

    u32 mGiver;
    Cell mStandAt;
    s32 mFramesStanding;
    Walk mWalk;
    s32 mHellos = 0;
    s32 mFramesToWait = 0;
};

// Every ring giver there is, from each cell on its screen
void FindHealRing(const WorldView& world, PossibleActions& actions)
{
    for (const Entity* giver : world.Things(EntityKind::eMudokon))
    {
        if (!giver->mRingGiver)
        {
            continue;
        }
        for (const Cell cell : world.CellsToGreetFrom(*giver))
        {
            actions.Add<HealRing>(giver->mId, cell, 0);
        }
    }
}

std::unique_ptr<Action> MakeHealRing(u32 giver, Cell standAt, s32 framesStanding)
{
    return std::make_unique<HealRing>(giver, standAt, framesStanding);
}

} // namespace Bot
