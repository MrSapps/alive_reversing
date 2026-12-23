// What every SimpleAction does, tested once here and not again for each action.
#include "TestWorld.hpp"

// An action that wants switch 5 on by pressing the action button on cell `at`, on his feet and facing left; nothing in the test world answers it
class Presser final : public SimpleAction
{
public:
    Presser(Cell at)
        : SimpleAction("Press", 0)
        , mAt(at)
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
    void Carry(WhenRule rule)
    {
        mRule = rule;
    }

private:
    Cell mAt;
    WhenRule mRule = nullptr;
};

static Window Asking(const WorldView&)
{
    return Window::eAsking;
}

static Window Never(const WorldView&)
{
    return Window::eNever;
}

static Cell CellAt(TestWorld& world, s32 x)
{
    return NodeNear(world.Bot().Nav(), x, 100);
}

TEST(SimpleAction, DISABLED_WalksToWhereItNeedsBeforeItDoesAnything)
{
    TestWorld world;
    world.Floor(0, 400).Abe(12);
    Presser action(CellAt(world, 187));

    world.Play(action);
    EXPECT_EQ(world.Bot().AbeNode(), CellAt(world, 187));
    EXPECT_GT(world.Played(), 1);
}

TEST(SimpleAction, DISABLED_GivesUpAfterTheTriesWhenNothingChanges)
{
    TestWorld world;
    world.Floor(0, 400).Abe(12);
    Presser action(CellAt(world, 12));

    EXPECT_FALSE(world.Play(action));
    EXPECT_EQ(world.Presses(static_cast<u32>(Btn::eAction)) + 1, SimpleAction::kMaxTries); // (the turn to face left was a try too)
}

TEST(SimpleAction, IsDoneAtOnceWhereItsChangeIsSeenAlready)
{
    TestWorld world;
    world.Floor(0, 400).Abe(12);
    Presser action(CellAt(world, 187));
    BotTestAccess::TheWorld(world.Bot()).mSwitches[5] = 1;

    EXPECT_TRUE(world.Play(action));
    EXPECT_EQ(world.Played(), 0);
}

TEST(SimpleAction, DISABLED_GoesAheadWithoutACarriedRuleEvenWhereSomethingCanGetAtHim)
{
    TestWorld world;
    world.Floor(0, 400).Abe(12);
    Presser action(CellAt(world, 12));
    SligAt slig;
    slig.mZShoot = true;
    BotTestAccess::TheWorld(world.Bot()).mSligs.push_back(slig);

    EXPECT_FALSE(world.Play(action)); // (nothing changes the switch: it gives up after its tries, having played them)
    EXPECT_GT(world.Presses(static_cast<u32>(Btn::eAction)), 0);
}

TEST(SimpleAction, DISABLED_StandsUpAndTurnsBeforeItDoes)
{
    TestWorld world;
    world.Floor(0, 400).Abe(12);
    Presser action(CellAt(world, 12));
    BotTestAccess::SetMove(world.Bot(), Move::eCrouch);

    world.Play(action);
    ASSERT_GE(world.Moves().size(), 3u);
    EXPECT_EQ(world.Moves()[0].mBits, static_cast<u32>(Btn::eUp));
    EXPECT_EQ(world.Moves()[1].mKind, AbeInput::Kind::eFace);
    EXPECT_EQ(world.Moves()[2].mBits, static_cast<u32>(Btn::eAction));
}

TEST(SimpleAction, AsksACarriedRuleBeforeItPlaysTheInput)
{
    TestWorld world;
    world.Floor(0, 400).Abe(12);
    Presser action(CellAt(world, 12));
    action.Carry(Asking);

    EXPECT_FALSE(world.Play(action)); // (the rule never lets it go: it only waits)
    EXPECT_EQ(world.Presses(static_cast<u32>(Btn::eAction)), 0);
}

TEST(SimpleAction, FailsWhereACarriedRuleSaysThereIsNoWay)
{
    TestWorld world;
    world.Floor(0, 400).Abe(12);
    Presser action(CellAt(world, 12));
    action.Carry(Never);

    EXPECT_FALSE(world.Play(action));
    EXPECT_EQ(world.Presses(static_cast<u32>(Btn::eAction)), 0);
}
