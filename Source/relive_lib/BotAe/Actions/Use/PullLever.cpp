#include "Table.hpp"

namespace BotAe {

// Pull a lever so that its switch gets the wanted value.
class PullLever final : public SimpleAction
{
public:
    static constexpr s32 kFramesHeld = 33; // he stands there that long for a pull (measured)

    PullLever(const Entity& lever, const DirectionalStandSpot& spot, s32 want)
        : SimpleAction("Pull lever", lever.mId, kFramesHeld)
        , mSwitch(lever.mSwitch)
        , mWant(want)
        , mSpot(spot)
    {
    }

    Facts Preconditions(const WorldView&) const override
    {
        return {AbeStandsAt(mSpot)}; // there, on his feet, facing it
    }
    Facts ExpectedResult(const WorldView&) const override
    {
        return {SwitchIs(mSwitch, mWant)};
    }
    AbeInput InputToPerform(const WorldView&) const override
    {
        return AbeInput::Press(Btn::eAction);
    }

private:
    s32 mSwitch;
    s32 mWant;
    DirectionalStandSpot mSpot;
};

// Every lever of the path, from each side he can stand on
void FindPullLever(const WorldView& world, PossibleActions& actions)
{
    for (const Entity* lever : world.Things(EntityKind::eLever))
    {
        for (const DirectionalStandSpot& spot : world.SpotsToUse(*lever))
        {
            actions.Add<PullLever>(*lever, spot, world.ValueAfterUse(*lever));
        }
    }
}

} // namespace BotAe
