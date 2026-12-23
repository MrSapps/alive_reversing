// The door to the game (AskDoor, ActionContext::WhenSafe): where it is not used and where it cannot answer, the older rules decide as before.
#include "TestWorld.hpp"

// The same pressing action as in SimpleActionTest, one that wants the game asked
class AskingPresser final : public SimpleAction
{
public:
    AskingPresser(Cell at, WhenRule rule)
        : SimpleAction("Press", 0)
        , mAt(at)
        , mRule(rule)
    {
    }
    Facts Preconditions(const WorldView&) const override
    {
        return {AbeIsAt(mAt), AbeOnFeet(), AbeFaces(true)};
    }
    Facts ExpectedResult(const WorldView&) const override
    {
        return {SwitchIs(5, 1)};
    }
    AbeInput InputToPerform(const WorldView&) const override
    {
        return AbeInput::Press(Btn::eAction);
    }
    WhenRule CarriedRule() const override
    {
        return mRule;
    }
    bool AsksTheGame() const override
    {
        return true;
    }

private:
    Cell mAt;
    WhenRule mRule;
};

static Window Never(const WorldView&)
{
    return Window::eNever;
}

TEST(AskDoor, DISABLED_AGameThatCannotBeAskedLeavesItToTheOlderRule)
{
    TestWorld world;
    world.Floor(0, 400).Abe(12);
    AskingPresser action(NodeNear(world.Bot().Nav(), 12, 100), nullptr);

    world.Play(action);
    EXPECT_GT(world.Presses(static_cast<u32>(Btn::eAction)), 0);
    EXPECT_FALSE(world.Bot().AskBusy());
}

TEST(AskDoor, ACarriedRuleComesBeforeTheGame)
{
    TestWorld world;
    world.Floor(0, 400).Abe(12);
    AskingPresser action(NodeNear(world.Bot().Nav(), 12, 100), Never);

    EXPECT_FALSE(world.Play(action));
    EXPECT_EQ(world.Presses(static_cast<u32>(Btn::eAction)), 0);
    EXPECT_FALSE(world.Bot().AskBusy());
}

TEST(AskDoor, NothingIsQueuedByABotThatDoesNotPlay)
{
    ::Bot::Bot bot;
    ::Bot::AskDoor door;
    EXPECT_EQ(door.Poll(bot, AbeInput::Press(Btn::eAction)), ::Bot::AskDoor::Reply::eCannot);
    EXPECT_FALSE(bot.AskBusy());
}
