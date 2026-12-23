#include "Table.hpp"

namespace BotAe {

// Read a hand stone: up at it, then taps to turn its pictures until he is back.
class ReadStone final : public SimpleAction
{
public:
    static constexpr s32 kFramesHeld = 33;
    static constexpr s32 kMaxTaps = 200;

    ReadStone(const Entity& stone, const DirectionalStandSpot& spot)
        : SimpleAction("Read stone", stone.mId, kFramesHeld)
        , mSwitch(stone.mSwitch)
        , mSpot(spot)
    {
    }

    Facts Preconditions(const WorldView&) const override
    {
        return {AbeIsAt(mSpot.mCell), AbeOnFeet()}; // (it is read from any way round)
    }
    Facts ExpectedResult(const WorldView&) const override
    {
        return {SwitchIs(mSwitch, 1)};
    }
    AbeInput InputToPerform(const WorldView&) const override
    {
        return AbeInput::Wait(3, Btn::eUp);
    }

    // It reacts while it happens (the taps that turn the pictures), so it has its own Next
    Step Next(ActionContext& context) override
    {
        const AbeState& abe = context.World().Abe();
        if (mReading && abe.Settled() && !abe.mTransition)
        {
            mReading = false; // back from it
        }
        else if (mReading)
        {
            return ++mTaps > kMaxTaps ? Step::Failed(FailWhy::eOther, "stuck in the hand stone") : Step::Play(Tap());
        }
        const s32 triesBefore = Tries();
        const bool ready = context.World().AreTrue(Preconditions(context.World()));
        const Step step = SimpleAction::Next(context);
        mReading = ready && Tries() > triesBefore; // it pressed up at the stone
        return step;
    }

private:
    AbeInput Tap() const
    {
        return AbeInput::Wait(mTaps % 2 ? 2 : 6, mTaps % 2 ? static_cast<u32>(Btn::eConfirm) : 0u);
    }

    s32 mSwitch;
    DirectionalStandSpot mSpot;
    bool mReading = false;
    s32 mTaps = 0;
};

// Every hand stone of the path
void FindReadStone(const WorldView& world, PossibleActions& actions)
{
    for (const Entity* stone : world.Things(EntityKind::eHandStone))
    {
        for (const DirectionalStandSpot& spot : world.SpotsToUse(*stone))
        {
            actions.Add<ReadStone>(*stone, spot);
        }
    }
}

} // namespace BotAe
