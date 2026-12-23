// What every StepsAction does, tested once here and not again for each action.
#include "TestWorld.hpp"
#include "../../Bot/Actions/StepsAction.hpp"

// An action whose steps are what the test makes of them
class Recipe final : public StepsAction
{
public:
    Recipe()
        : StepsAction("Recipe", 0)
    {
    }
    Facts Preconditions(const WorldView&) const override
    {
        return {};
    }
    Facts ExpectedResult(const WorldView&) const override
    {
        return {};
    }

    Cell mCell = -1;
    s32 mGivesUpAfter = 0;
    s32 mAsksBeforeItIsSo = 3;
    bool mGoes = false;
    bool mWaits = false;

protected:
    std::vector<ActionStep> StepsToTake(const WorldView&) override
    {
        std::vector<ActionStep> steps;
        if (mGoes)
        {
            steps.push_back(GoTo(mCell, "no way"));
        }
        steps.push_back(Do(AbeInput::Press(Btn::eUp)));
        if (mWaits)
        {
            ActionStep wait = WaitUntil(&Recipe::IsSoNow, AbeInput::Wait(1));
            steps.push_back(mGivesUpAfter > 0 ? wait.GivingUpAfter(mGivesUpAfter, "never came") : wait);
        }
        steps.push_back(Do(&Recipe::TheNextInput));
        return steps;
    }

private:
    bool IsSoNow(const WorldView&)
    {
        return ++mAsked > mAsksBeforeItIsSo;
    }
    AbeInput TheNextInput(const WorldView&)
    {
        return AbeInput::Press(Btn::eDown);
    }
    s32 mAsked = 0;
};

// Asks the action until it is not playing; the last answer
static Step AskUntilOver(TestWorld& world, Action& action)
{
    const std::string none;
    Step step;
    for (s32 i = 0; i < 100; i++)
    {
        ActionContext context(world.Bot(), none);
        step = action.Next(context);
        if (!step.IsPlay())
        {
            break;
        }
    }
    return step;
}

TEST(StepsAction, PlaysTheInputsInTheOrderOfTheSteps)
{
    TestWorld world;
    world.Floor(0, 400).Abe(12);
    Recipe action;

    EXPECT_TRUE(world.Play(action));
    ASSERT_EQ(world.Played(), 2);
    EXPECT_EQ(world.Moves()[0].mBits, static_cast<u32>(Btn::eUp));
    EXPECT_EQ(world.Moves()[1].mBits, static_cast<u32>(Btn::eDown));
}

TEST(StepsAction, DISABLED_WalksToTheCellAndOnlyThenGoesOn)
{
    TestWorld world;
    world.Floor(0, 400).Abe(12);
    Recipe action;
    action.mGoes = true;
    action.mCell = NodeNear(world.Bot().Nav(), 187, 100);

    EXPECT_TRUE(world.Play(action));
    EXPECT_EQ(world.Bot().AbeNode(), action.mCell);
    EXPECT_EQ(world.Presses(static_cast<u32>(Btn::eUp)), 1);
}

TEST(StepsAction, DISABLED_SkipsTheWalkWhereHeIsAlreadyThere)
{
    TestWorld world;
    world.Floor(0, 400).Abe(12);
    Recipe action;
    action.mGoes = true;
    action.mCell = NodeNear(world.Bot().Nav(), 12, 100);

    EXPECT_TRUE(world.Play(action));
    EXPECT_EQ(world.Played(), 2);
}

TEST(StepsAction, WaitsUntilTheConditionIsSoAndNoLonger)
{
    TestWorld world;
    world.Floor(0, 400).Abe(12);
    Recipe action;
    action.mWaits = true;

    EXPECT_TRUE(world.Play(action));
    EXPECT_EQ(world.Played(), 1 + 3 + 1); // (the press, three waits, the press)
}

TEST(StepsAction, GivesUpWithItsTextAtTheAskItWasToWaitFor)
{
    TestWorld world;
    world.Floor(0, 400).Abe(12);
    Recipe action;
    action.mWaits = true;
    action.mAsksBeforeItIsSo = 100;
    action.mGivesUpAfter = 5;

    const Step step = AskUntilOver(world, action);
    EXPECT_EQ(step.mKind, Step::Kind::eFailed);
    EXPECT_EQ(step.mText, "never came");
}

TEST(StepsAction, KeepsTheNameItWasGiven)
{
    Recipe action;

    EXPECT_EQ(action.Name(), "Recipe");
}
