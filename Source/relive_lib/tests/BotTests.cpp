#include "BotTestsShared.hpp"

// ---- BotRng ----

TEST(BotRng, SameSeedSameNumbers)
{
    BotRng a(7);
    BotRng b(7);
    for (s32 i = 0; i < 100; i++)
    {
        EXPECT_EQ(a.Next(), b.Next());
    }
}

TEST(BotRng, SeedsDiffer)
{
    BotRng a(1);
    BotRng b(2);
    s32 same = 0;
    for (s32 i = 0; i < 100; i++)
    {
        same += a.Next() == b.Next() ? 1 : 0;
    }
    EXPECT_EQ(same, 0);
}

TEST(BotRng, RangeStaysInBounds)
{
    BotRng rng(3);
    bool sawLo = false;
    bool sawHi = false;
    for (s32 i = 0; i < 2000; i++)
    {
        const s32 v = rng.Range(-2, 3);
        ASSERT_GE(v, -2);
        ASSERT_LE(v, 3);
        sawLo = sawLo || v == -2;
        sawHi = sawHi || v == 3;
    }
    EXPECT_TRUE(sawLo);
    EXPECT_TRUE(sawHi);
    EXPECT_EQ(rng.Below(0), 0u);
    EXPECT_EQ(rng.Range(5, 5), 5);
}

TEST(BotRng, StateCanBePutBack)
{
    BotRng rng(9);
    rng.Next();
    const u64 state = rng.State();
    const u64 next = rng.Next();
    rng.SetState(state);
    EXPECT_EQ(rng.Next(), next);
}

// ---- Profile ----

TEST(BotProfile, ParsesEndingsAndOptions)
{
    Profile p;
    std::string error;
    ASSERT_TRUE(Profile::Parse("save_all", p, error)) << error;
    EXPECT_EQ(p.mEnding, Ending::eSaveAll);
    EXPECT_EQ(p.mSeed, 1u);
    EXPECT_FALSE(p.mHuman);

    ASSERT_TRUE(Profile::Parse("kill_all,seed=42,human", p, error)) << error;
    EXPECT_EQ(p.mEnding, Ending::eKillAll);
    EXPECT_EQ(p.mSeed, 42u);
    EXPECT_TRUE(p.mHuman);
    EXPECT_EQ(p.Text(), "kill_all,seed=42,human");
    EXPECT_FALSE(p.mLook);

    Profile looking;
    ASSERT_TRUE(Profile::Parse("any,look", looking, error)) << error;
    EXPECT_TRUE(looking.mLook);
    EXPECT_EQ(looking.Text(), "any,seed=1,look");

    ASSERT_TRUE(Profile::Parse("average", p, error));
    EXPECT_EQ(p.mEnding, Ending::eAverage);
    ASSERT_TRUE(Profile::Parse("any", p, error));
    EXPECT_EQ(p.mEnding, Ending::eAny);
}

TEST(BotProfile, RejectsWhatItDoesNotKnow)
{
    Profile p;
    std::string error;
    EXPECT_FALSE(Profile::Parse("win", p, error));
    EXPECT_NE(error.find("win"), std::string::npos);
    EXPECT_FALSE(Profile::Parse("save_all,seed=x", p, error));
    EXPECT_FALSE(Profile::Parse("save_all,fast", p, error));
    EXPECT_FALSE(Profile::Parse("", p, error));
}

TEST(BotProfile, WhichMudokonsAnEndingRescues)
{
    Profile p;
    p.mEnding = Ending::eSaveAll;
    EXPECT_TRUE(p.Rescues(0));
    EXPECT_TRUE(p.Rescues(1));
    p.mEnding = Ending::eAverage;
    EXPECT_TRUE(p.Rescues(0));
    EXPECT_FALSE(p.Rescues(1));
    p.mEnding = Ending::eKillAll;
    EXPECT_FALSE(p.Rescues(0));
    p.mEnding = Ending::eAny;
    EXPECT_FALSE(p.Rescues(0));
}

TEST(BotGoap, StateKeepsFactsInOrderAndDropsZeroes)
{
    Goap::State a;
    a.Set(5, 1);
    a.Set(2, 3);
    Goap::State b;
    b.Set(2, 3);
    b.Set(5, 1);
    EXPECT_TRUE(a == b);
    EXPECT_EQ(a.Get(2), 3);
    EXPECT_EQ(a.Get(9), 0);
    a.Set(5, 0);
    EXPECT_EQ(a.Facts().size(), 1u);
    EXPECT_FALSE(a == b);
}

TEST(BotGoap, NothingToDoWhenTheGoalHolds)
{
    Goap::State start;
    start.Set(1, 1);
    const Goap::Plan plan = Goap::Planner::Find(start, {{1, 1}}, {});
    EXPECT_TRUE(plan.mFound);
    EXPECT_TRUE(plan.mSteps.empty());
}

TEST(BotGoap, ChainsActionsThroughTheirNeeds)
{
    // Door needs the switch, the switch needs Abe at the lever
    const u32 kAt = 1, kSwitch = 2, kThrough = 3;
    const std::vector<Goap::Action> actions = {
        Act("go through door", {{kAt, 2}, {kSwitch, 1}}, {{kThrough, 1}}),
        Act("pull lever", {{kAt, 1}}, {{kSwitch, 1}}),
        Act("walk to lever", {{kAt, 0}}, {{kAt, 1}}),
        Act("walk to door", {{kAt, 1}}, {{kAt, 2}}),
    };
    const Goap::Plan plan = Goap::Planner::Find({}, {{kThrough, 1}}, actions);
    ASSERT_TRUE(plan.mFound) << plan.mMiss;
    ASSERT_EQ(plan.mSteps.size(), 4u);
    EXPECT_EQ(actions[plan.mSteps[0]].mName, "walk to lever");
    EXPECT_EQ(actions[plan.mSteps[1]].mName, "pull lever");
    EXPECT_EQ(actions[plan.mSteps[2]].mName, "walk to door");
    EXPECT_EQ(actions[plan.mSteps[3]].mName, "go through door");
    EXPECT_EQ(plan.mCost, 4);
}

TEST(BotGoap, TakesTheCheapestPlan)
{
    const std::vector<Goap::Action> actions = {
        Act("long way", {}, {{1, 1}}, 10),
        Act("first half", {}, {{2, 1}}, 2),
        Act("second half", {{2, 1}}, {{1, 1}}, 3),
    };
    const Goap::Plan plan = Goap::Planner::Find({}, {{1, 1}}, actions);
    ASSERT_TRUE(plan.mFound);
    EXPECT_EQ(plan.mCost, 5);
    EXPECT_EQ(plan.mSteps.size(), 2u);
}

TEST(BotGoap, EqualPlansComeOutTheSameEveryTime)
{
    const std::vector<Goap::Action> actions = {
        Act("a", {}, {{1, 1}}, 4),
        Act("b", {}, {{1, 1}}, 4),
    };
    const Goap::Plan first = Goap::Planner::Find({}, {{1, 1}}, actions);
    for (s32 i = 0; i < 10; i++)
    {
        const Goap::Plan again = Goap::Planner::Find({}, {{1, 1}}, actions);
        EXPECT_EQ(again.mSteps, first.mSteps);
    }
    EXPECT_EQ(first.mSteps, std::vector<s32>{0});
}

TEST(BotGoap, SaysWhatNothingGives)
{
    const std::vector<Goap::Action> actions = {Act("pull lever", {}, {{2, 1}})};
    const Goap::Plan plan = Goap::Planner::Find({}, {{7, 1}}, actions);
    EXPECT_FALSE(plan.mFound);
    EXPECT_NE(plan.mMiss.find("7=1"), std::string::npos) << plan.mMiss;
}

TEST(BotGoap, ActionsThatCannotHelpAreLeftOut)
{
    // Ten switches that have nothing to do with the goal would be 1024 states to wade through
    std::vector<Goap::Action> actions;
    for (u32 i = 0; i < 10; i++)
    {
        actions.push_back(Act("noise on", {{100 + i, 0}}, {{100 + i, 1}}));
        actions.push_back(Act("noise off", {{100 + i, 1}}, {{100 + i, 0}}));
    }
    actions.push_back(Act("goal", {}, {{1, 1}}, 50));
    const std::vector<bool> relevant = Goap::Planner::Relevant({{1, 1}}, actions);
    EXPECT_FALSE(relevant[0]);
    EXPECT_TRUE(relevant.back());
    const Goap::Plan plan = Goap::Planner::Find({}, {{1, 1}}, actions);
    ASSERT_TRUE(plan.mFound);
    EXPECT_LT(plan.mExpanded, 5);
}

TEST(BotGoap, ALongPlanIsFoundWithoutTryingEveryOrder)
{
    // Thirty things to do in any order, all needed: the cheapest order is one of 2^30 sets to look through
    std::vector<Goap::Action> actions;
    std::vector<Goap::Fact> goal;
    for (u32 i = 0; i < 30; i++)
    {
        actions.push_back(Act(("mine " + std::to_string(i)).c_str(), {{100 + i, 0}}, {{100 + i, 1}}, 5 + static_cast<s32>(i % 3)));
        goal.push_back({100 + i, 1});
    }
    const Goap::Plan plan = Goap::Planner::Find({}, goal, actions);
    ASSERT_TRUE(plan.mFound) << plan.mMiss;
    EXPECT_EQ(plan.mSteps.size(), 30u);
    EXPECT_LT(plan.mExpanded, 200);
    EXPECT_TRUE(PlanWorks({}, plan, actions, goal));
}

TEST(BotGoap, WhatIsUsedUpIsFetchedAgain)
{
    // A sack gives two rocks, and only to empty hands. Five mines take three trips to it.
    const u32 kRocks = 3;
    std::vector<Goap::Action> actions = {Act("get rocks", {{kRocks, 0}}, {{kRocks, 2}})};
    std::vector<Goap::Fact> goal;
    for (u32 i = 0; i < 5; i++)
    {
        actions.push_back(Act(("blow up " + std::to_string(i)).c_str(), {}, {{100 + i, 1}}));
        actions.back().mSpend = {kRocks, 1};
        goal.push_back({100 + i, 1});
    }
    const Goap::Plan plan = Goap::Planner::Find({}, goal, actions);
    ASSERT_TRUE(plan.mFound) << plan.mMiss;
    EXPECT_EQ(plan.mSteps.size(), 8u);
    EXPECT_TRUE(PlanWorks({}, plan, actions, goal));
}

TEST(BotGoap, MoreIsFetchedBeforeTheWayOfNoReturn)
{
    // One rock in hand and the sack here; three mines, two of them only within reach from over there, and no way
    // back. The rock has to go on the first mine from here, so the sack gives more before crossing. (The thirty
    // other things make it a plan too long to find the cheapest of.)
    const u32 kAt = 1, kRocks = 3;
    Goap::State start;
    start.Set(kAt, 1);
    start.Set(kRocks, 1);
    std::vector<Goap::Action> actions = {
        Act("get rocks", {{kAt, 1}, {kRocks, 0}}, {{kRocks, 3}}),
        Act("cross", {{kAt, 1}}, {{kAt, 2}}),
        Act("blow up 0 from here", {{kAt, 1}}, {{100, 1}}),
        Act("blow up 0 from there", {{kAt, 2}}, {{100, 1}}),
        Act("blow up 1", {{kAt, 2}}, {{101, 1}}),
        Act("blow up 2", {{kAt, 2}}, {{102, 1}}),
    };
    for (std::size_t i = 2; i < actions.size(); i++)
    {
        actions[i].mSpend = {kRocks, 1};
    }
    std::vector<Goap::Fact> goal = {{100, 1}, {101, 1}, {102, 1}};
    for (u32 i = 0; i < 30; i++)
    {
        actions.push_back(Act(("other " + std::to_string(i)).c_str(), {{kAt, 2}, {200 + i, 0}}, {{200 + i, 1}}, 5));
        goal.push_back({200 + i, 1});
    }
    const Goap::Plan plan = Goap::Planner::Find(start, goal, actions);
    ASSERT_TRUE(plan.mFound) << plan.mMiss;
    EXPECT_TRUE(PlanWorks(start, plan, actions, goal));
    EXPECT_LT(plan.mExpanded, 2000);
}

TEST(BotGoap, WhatOpensTheWayBackToMoreIsDoneBeforeTheWayOfNoReturn)
{
    // Bonewerkz' path 3: the bag gives one bone to empty hands, two mines are blown up from a floor he only drops
    // onto, and the way back up from there is a lift that a lever elsewhere brings down. The lever first.
    const u32 kAt = 1, kRocks = 3, kLift = 50;
    Goap::State start;
    start.Set(kAt, 1);
    std::vector<Goap::Action> actions = {
        Act("get a bone", {{kAt, 1}, {kRocks, 0}}, {{kRocks, 1}}),
        Act("drop down", {{kAt, 1}}, {{kAt, 2}}),
        Act("blow up 0", {{kAt, 2}}, {{100, 1}}),
        Act("blow up 1", {{kAt, 2}}, {{101, 1}}),
        Act("up by the lift", {{kAt, 2}, {kLift, 1}}, {{kAt, 1}}),
        Act("to the lever", {{kAt, 1}}, {{kAt, 3}}),
        Act("back from the lever", {{kAt, 3}}, {{kAt, 1}}),
        Act("pull the lever", {{kAt, 3}, {kLift, 0}}, {{kLift, 1}}),
    };
    actions[2].mSpend = {kRocks, 1};
    actions[3].mSpend = {kRocks, 1};
    std::vector<Goap::Fact> goal = {{100, 1}, {101, 1}};
    for (u32 i = 0; i < 30; i++)
    {
        actions.push_back(Act(("other " + std::to_string(i)).c_str(), {{kAt, 2}, {200 + i, 0}}, {{200 + i, 1}}, 5));
        goal.push_back({200 + i, 1});
    }
    const Goap::Plan plan = Goap::Planner::Find(start, goal, actions);
    ASSERT_TRUE(plan.mFound) << plan.mMiss;
    EXPECT_TRUE(PlanWorks(start, plan, actions, goal));
    // (with no lever there is no plan, and that is said)
    actions.erase(actions.begin() + 7);
    const Goap::Plan none = Goap::Planner::Find(start, goal, actions);
    EXPECT_FALSE(none.mFound);
}

TEST(BotGoap, ADearStepGivesWayToACheaperWayToTheSame)
{
    // A mine can be blown up past a running drill, at a price, or cheaply once the lever next to it has stopped
    // the drill. Thirty more things to do make it a plan too long to find the cheapest of.
    std::vector<Goap::Action> actions = {
        Act("blow up past the drill", {}, {{100, 1}}, 2800),
        Act("blow up", {{50, 1}}, {{100, 1}}, 300),
        Act("stop the drill", {{50, 0}}, {{50, 1}}, 150),
    };
    std::vector<Goap::Fact> goal = {{100, 1}};
    for (u32 i = 0; i < 30; i++)
    {
        actions.push_back(Act(("other " + std::to_string(i)).c_str(), {{100, 1}, {200 + i, 0}}, {{200 + i, 1}}, 5));
        goal.push_back({200 + i, 1});
    }
    const Goap::Plan plan = Goap::Planner::Find({}, goal, actions);
    ASSERT_TRUE(plan.mFound) << plan.mMiss;
    EXPECT_TRUE(PlanWorks({}, plan, actions, goal));
    for (s32 step : plan.mSteps)
    {
        EXPECT_NE(actions[step].mName, "blow up past the drill");
    }
    EXPECT_EQ(plan.mCost, 150 + 300 + 30 * 5);
}

TEST(BotGoap, RunningOutWithNoMoreToBeHadIsNoPlan)
{
    const u32 kRocks = 3;
    Goap::State start;
    start.Set(kRocks, 1);
    std::vector<Goap::Action> actions = {
        Act("blow up 0", {}, {{100, 1}}),
        Act("blow up 1", {}, {{101, 1}}),
    };
    actions[0].mSpend = {kRocks, 1};
    actions[1].mSpend = {kRocks, 1};
    const Goap::Plan plan = Goap::Planner::Find(start, {{100, 1}, {101, 1}}, actions);
    EXPECT_FALSE(plan.mFound);
    EXPECT_FALSE(plan.mMiss.empty());
}

TEST(BotDomain, ATryThatLeavesNoWayBackAndNoWayOutStrands)
{
    const std::vector<Goap::Action> actions = PocketActions(false);
    Goap::State start;
    start.Set(Key::kRegion, 1);
    const Goap::Plan plan = Goap::Planner::Find(start, {{1210, 1}}, actions);
    ASSERT_TRUE(plan.mFound);
    for (s32 step : plan.mSteps)
    {
        EXPECT_NE(actions[step].mName, "blow");
    }
    EXPECT_TRUE(Domain::Strands(start, plan, actions, {{38012, 1}}));
}

TEST(BotDomain, ATryWithAWayBackDoesNotStrand)
{
    const std::vector<Goap::Action> actions = PocketActions(false);
    Goap::State start;
    start.Set(Key::kRegion, 1);
    start.Set(38012, 1);
    const Goap::Plan plan = Goap::Planner::Find(start, {{1210, 1}}, actions);
    ASSERT_TRUE(plan.mFound);
    EXPECT_FALSE(Domain::Strands(start, plan, actions, {}));
}

// No way out known before the try (the exit has no plan): going where it leads loses nothing, so it is not refused
TEST(BotDomain, ATryWithNoWayOutKnownBeforeItDoesNotStrand)
{
    const std::vector<Goap::Action> actions = OneWayHoistActions(false);
    Goap::State start;
    start.Set(Key::kRegion, 1);
    ASSERT_LT(Goap::Planner::Short(start, {{Key::kExited, 1}}, actions), 0);
    const Goap::Plan plan = Goap::Planner::Find(start, {{1111, 1}}, actions);
    ASSERT_TRUE(plan.mFound);
    EXPECT_FALSE(Domain::Strands(start, plan, actions, {}));
}

// The same try with the way out in reach before it: it is lost, and the try is refused
TEST(BotDomain, ATryThatLosesTheWayOutHeHadStrands)
{
    const std::vector<Goap::Action> actions = OneWayHoistActions(true);
    Goap::State start;
    start.Set(Key::kRegion, 1);
    ASSERT_GE(Goap::Planner::Short(start, {{Key::kExited, 1}}, actions), 0);
    const Goap::Plan plan = Goap::Planner::Find(start, {{1111, 1}}, actions);
    ASSERT_TRUE(plan.mFound);
    EXPECT_TRUE(Domain::Strands(start, plan, actions, {}));
}

TEST(BotDomain, ATryWithMoreToTryFromThereDoesNotStrand)
{
    const u32 kAt = Key::kRegion;
    const u32 kA = 1240;
    const u32 kB = 1189;
    const u32 kL = 38013;
    const std::vector<Goap::Action> actions = {
        Act("into", {{kAt, 1}}, {{kAt, 2}}),
        Act("lever240", {{kAt, 2}}, {{kA, 1}}),
        Act("lever189", {{kAt, 2}}, {{kB, 1}}),
        Act("back", {{kAt, 2}, {kL, 1}}, {{kAt, 1}}),
        Act("exit", {{kAt, 1}}, {{Key::kExited, 1}}),
    };
    Goap::State start;
    start.Set(kAt, 1);
    const Goap::Plan plan = Goap::Planner::Find(start, {{kA, 1}}, actions);
    ASSERT_TRUE(plan.mFound);
    EXPECT_FALSE(Domain::Strands(start, plan, actions, {{kB, 1}}));
    EXPECT_TRUE(Domain::Strands(start, plan, actions, {}));
    EXPECT_TRUE(Domain::Strands(start, plan, actions, {{kA, 1}}));
}

TEST(BotDomain, ATryThatStillLeadsOutOfThePathDoesNotStrand)
{
    const std::vector<Goap::Action> actions = PocketActions(true);
    Goap::State start;
    start.Set(Key::kRegion, 1);
    const Goap::Plan plan = Goap::Planner::Find(start, {{1210, 1}}, actions);
    ASSERT_TRUE(plan.mFound);
    EXPECT_FALSE(Domain::Strands(start, plan, actions, {}));
}

TEST(BotDomain, NoPlanAndAPlanThatStaysPutDoNotStrand)
{
    const std::vector<Goap::Action> actions = PocketActions(false);
    Goap::State start;
    start.Set(Key::kRegion, 2);
    EXPECT_FALSE(Domain::Strands(start, Goap::Plan(), actions, {}));
    const Goap::Plan plan = Goap::Planner::Find(start, {{1210, 1}}, actions);
    ASSERT_TRUE(plan.mFound);
    EXPECT_FALSE(Domain::Strands(start, plan, actions, {}));
}

// AO save_all: a save whose own rescue shuts the door back to another save comes after it, though it is the cheaper (the Rupture
// Farms return's path 15: #1003's rescue in the far west sets door 9001's switch, the only way back east)
TEST(BotPlan, ASaveThatShutsTheWayBackToOthersComesAfterThem)
{
    const u32 kAt = Key::kRegion;
    const u32 kDoor = Key::Switch(155);
    const u32 kA = Key::Mud(1003);
    const u32 kB = Key::Mud(4004);
    const std::vector<Goap::Action> actions = {
        Act("door west", {{kAt, 1}, {kDoor, 0}}, {{kAt, 2}}),
        Act("door east", {{kAt, 2}, {kDoor, 0}}, {{kAt, 1}}),
        Act("rescue A", {{kAt, 2}}, {{kA, 1}, {kDoor, 1}}),
        Act("rescue B", {{kAt, 1}}, {{kB, 1}}, 50),
        Act("exit", {{kAt, 2}}, {{Key::kExited, 1}}),
    };
    Goap::State start;
    start.Set(kAt, 1);
    start.Set(kDoor, 0);
    const Goap::Plan a = Goap::Planner::Find(start, {{kA, 1}}, actions);
    const Goap::Plan b = Goap::Planner::Find(start, {{kB, 1}}, actions);
    ASSERT_TRUE(a.mFound);
    ASSERT_TRUE(b.mFound);
    ASSERT_LT(a.mCost, b.mCost);
    // A's plan leaves B with no way to it; B's leaves A's as it was
    const bool aStrands = Domain::StrandsSaves(start, a, actions, {{{kB, 1}}});
    const bool bStrands = Domain::StrandsSaves(start, b, actions, {{{kA, 1}}});
    EXPECT_TRUE(aStrands);
    EXPECT_FALSE(bStrands);
    // (nor does a plan strand a goal it reaches itself, nor one with no way to it before)
    EXPECT_FALSE(Domain::StrandsSaves(start, a, actions, {{{kA, 1}}}));
    EXPECT_FALSE(Domain::StrandsSaves(start, a, actions, {{{Key::Mud(9999), 1}}}));
    // (nor one the estimate reaches from start but no plan does: two switches only ever one at a time)
    std::vector<Goap::Action> more = actions;
    more.push_back(Act("switch X", {{kAt, 1}}, {{1301, 1}, {1302, 0}}));
    more.push_back(Act("switch Y", {{kAt, 1}}, {{1302, 1}, {1301, 0}}));
    const std::vector<Goap::Fact> both = {{1301, 1}, {1302, 1}};
    ASSERT_GE(Goap::Planner::Short(start, both, more), 0);
    ASSERT_FALSE(Goap::Planner::Find(start, both, more).mFound);
    const Goap::Plan a2 = Goap::Planner::Find(start, {{kA, 1}}, more);
    EXPECT_TRUE(Domain::StrandsSaves(start, a2, more, {{{kB, 1}}}));
    EXPECT_FALSE(Domain::StrandsSaves(start, a2, more, {both}));
    // (nor a plan whose way there is one way only, with no switch to it: that is the planner's to weigh)
    std::vector<Goap::Action> drop = actions;
    drop.push_back(Act("drop", {{kAt, 1}}, {{kAt, 3}}));
    drop.push_back(Act("rescue C", {{kAt, 3}}, {{Key::Mud(5000), 1}}));
    drop.push_back(Act("exit 3", {{kAt, 3}}, {{Key::kExited, 1}}));
    const Goap::Plan c = Goap::Planner::Find(start, {{Key::Mud(5000), 1}}, drop);
    ASSERT_TRUE(c.mFound);
    ASSERT_LT(Goap::Planner::Short(Goap::Planner::Apply(start, c, drop), {{kB, 1}}, drop), 0);
    EXPECT_FALSE(Domain::StrandsSaves(start, c, drop, {{{kB, 1}}}));
    // B, the dearer, is the goal taken; by cost alone (HEAD's tiers) A was
    using Tiers = ::Bot::Bot::SaveGoalTiers;
    Tiers ta;
    ta.mStrandsSaves = aStrands;
    ta.mCost = a.mCost;
    Tiers tb;
    tb.mStrandsSaves = bStrands;
    tb.mCost = b.mCost;
    EXPECT_TRUE(::Bot::Bot::SaveGoalBefore(tb, ta));
    EXPECT_FALSE(::Bot::Bot::SaveGoalBefore(ta, tb));
    ta.mStrandsSaves = false;
    EXPECT_TRUE(::Bot::Bot::SaveGoalBefore(ta, tb));
    // (the old tiers keep their order below it: a plan that wastes the ring after one that doesn't, the cheaper first)
    Tiers ring = tb;
    ring.mWastesRing = true;
    ring.mCost = 1;
    EXPECT_TRUE(::Bot::Bot::SaveGoalBefore(tb, ring));
    Tiers strandsNoRing = tb;
    strandsNoRing.mStrandsSaves = true;
    EXPECT_TRUE(::Bot::Bot::SaveGoalBefore(ring, strandsNoRing));
}

TEST(BotGoap, AToggleCanBeUndone)
{
    // The door is open only with the switch off, and it starts on
    Goap::State start;
    start.Set(2, 1);
    const std::vector<Goap::Action> actions = {
        Act("lever on", {{2, 0}}, {{2, 1}}),
        Act("lever off", {{2, 1}}, {{2, 0}}),
        Act("door", {{2, 0}}, {{1, 1}}),
    };
    const Goap::Plan plan = Goap::Planner::Find(start, {{1, 1}}, actions);
    ASSERT_TRUE(plan.mFound);
    ASSERT_EQ(plan.mSteps.size(), 2u);
    EXPECT_EQ(actions[plan.mSteps[0]].mName, "lever off");
}

TEST(BotNav, CellsSitOnTheGamesGrid)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 100, 100, 0));
    NavGraph ae;
    ae.Build(in);
    ASSERT_EQ(ae.Nodes().size(), 4u);
    EXPECT_EQ(ae.Nodes()[0].mX, 12);
    EXPECT_EQ(ae.Nodes()[3].mX, 87);

    in.mIsAe = false;
    in.mLines[0] = Line(240, 300, 340, 300, 0);
    NavGraph ao;
    ao.Build(in);
    ASSERT_FALSE(ao.Nodes().empty());
    EXPECT_EQ(ao.Nodes()[0].mX, 240);
    EXPECT_EQ(ao.Nodes()[1].mX, 265);
}

TEST(BotNav, WalksAlongAFloorAndFindsTheWay)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 300, 100, 0));
    NavGraph g;
    g.Build(in);
    const s32 a = g.NodeAt(12, 100, false);
    const s32 b = g.NodeAt(287, 100, false);
    ASSERT_GE(a, 0);
    ASSERT_GE(b, 0);
    std::vector<s32> path;
    s32 cost = 0;
    ASSERT_TRUE(g.FindPath(a, b, nullptr, path, &cost));
    EXPECT_EQ(path.size(), 11u);
    for (s32 e : path)
    {
        EXPECT_EQ(g.Edges()[e].mKind, EdgeKind::eWalk);
        EXPECT_FALSE(g.Edges()[e].mLeft);
    }
    EXPECT_GT(cost, 0);
    EXPECT_EQ(g.NodeAt(12, 300, false), -1);
}

TEST(BotNav, AWallStopsAWalk)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 300, 100, 0));
    in.mLines.push_back(Line(150, 0, 150, 100, 1));
    NavGraph g;
    g.Build(in);
    std::vector<s32> path;
    EXPECT_FALSE(g.FindPath(g.NodeAt(12, 100, false), g.NodeAt(287, 100, false), nullptr, path));
    // A wall that ends above Abe's head doesn't
    in.mLines[1] = Line(150, 0, 150, 40, 1);
    g.Build(in);
    EXPECT_TRUE(g.FindPath(g.NodeAt(12, 100, false), g.NodeAt(287, 100, false), nullptr, path));
}

TEST(BotNav, HopsOverAMineAndNeverStandsOnIt)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 300, 100, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eHazard, 151, 80, 174, 104));
    NavGraph g;
    g.Build(in);
    const s32 mine = g.NodeAt(162, 100, false);
    ASSERT_GE(mine, 0);
    EXPECT_TRUE(g.Nodes()[mine].mHazard);

    std::vector<s32> path;
    ASSERT_TRUE(g.FindPath(g.NodeAt(12, 100, false), g.NodeAt(287, 100, false), nullptr, path));
    s32 hops = 0;
    for (s32 e : path)
    {
        EXPECT_NE(g.Edges()[e].mTo, mine);
        hops += g.Edges()[e].mKind == EdgeKind::eHop ? 1 : 0;
    }
    EXPECT_EQ(hops, 1);
}

TEST(BotNav, FallsOnlyWhereItIsSurvivable)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 100, 100, 0));   // ledge
    in.mLines.push_back(Line(100, 200, 300, 200, 0)); // 100 below: fine
    NavGraph g;
    g.Build(in);
    EXPECT_TRUE(HasEdge(g, g.NodeAt(87, 100, false), g.NodeAt(112, 200, false), EdgeKind::eFall));

    in.mLines[1] = Line(100, 400, 300, 400, 0); // 300 below: deadly
    g.Build(in);
    for (const NavEdge& e : g.Edges())
    {
        EXPECT_NE(e.mKind, EdgeKind::eFall);
    }

    // Unless it is a soft landing
    in.mFeatures.push_back(Feature(FeatureKind::eSoftLanding, 100, 380, 140, 404));
    in.mFeatures.back().mAnyScale = true;
    g.Build(in);
    EXPECT_TRUE(HasEdge(g, g.NodeAt(87, 100, false), g.NodeAt(112, 400, false), EdgeKind::eFall));

    // And never into a death drop
    in.mFeatures.clear();
    in.mLines[1] = Line(100, 200, 300, 200, 0);
    in.mFeatures.push_back(Feature(FeatureKind::eDeathDrop, 100, 150, 140, 180));
    g.Build(in);
    for (const NavEdge& e : g.Edges())
    {
        EXPECT_NE(e.mKind, EdgeKind::eFall);
    }
}

TEST(BotNav, HoistsGoUpAndDown)
{
    NavInput in;
    in.mLines.push_back(Line(0, 200, 200, 200, 0));
    in.mLines.push_back(Line(0, 100, 200, 100, 0));
    // From the ledge at 100 to just above the floor at 200
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 100, 100, 124, 195));
    NavGraph g;
    g.Build(in);
    const s32 low = g.NodeAt(112, 200, false);
    const s32 high = g.NodeAt(112, 100, false);
    EXPECT_TRUE(HasEdge(g, low, high, EdgeKind::eHoistUp));
    EXPECT_TRUE(HasEdge(g, high, low, EdgeKind::eHoistDown));
    EXPECT_FALSE(HasEdge(g, g.NodeAt(62, 200, false), g.NodeAt(62, 100, false), EdgeKind::eHoistUp));

    std::vector<s32> path;
    ASSERT_TRUE(g.FindPath(g.NodeAt(12, 200, false), g.NodeAt(12, 100, false), nullptr, path));
}

TEST(BotNav, DoorsLeadToTheirPartnerOrOutOfThePath)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 200, 100, 0));
    in.mLines.push_back(Line(1000, 100, 1200, 100, 0));
    NavFeature a = Feature(FeatureKind::eDoor, 50, 80, 74, 104);
    a.mA = 1;
    a.mB = 2;
    a.mCamera = 1;
    a.mDestCamera = 2;
    NavFeature b = Feature(FeatureKind::eDoor, 1100, 80, 1124, 104);
    b.mA = 2;
    b.mB = 1;
    b.mCamera = 2;
    b.mDestCamera = 1;
    NavFeature out = Feature(FeatureKind::eDoor, 150, 80, 174, 104);
    out.mA = 3;
    out.mCamera = 1;
    out.mDestPath = 7;
    out.mDestCamera = 4;
    in.mFeatures = {a, b, out};
    NavGraph g;
    g.Build(in);
    EXPECT_TRUE(HasEdge(g, g.NodeAt(62, 100, false), g.NodeAt(1112, 100, false), EdgeKind::eDoor));
    EXPECT_TRUE(HasEdge(g, g.NodeAt(1112, 100, false), g.NodeAt(62, 100, false), EdgeKind::eDoor));
    ASSERT_EQ(g.Exits().size(), 1u);
    EXPECT_EQ(g.Exits()[0].mNode, g.NodeAt(162, 100, false));
    EXPECT_EQ(g.Input().mFeatures[g.Exits()[0].mFeature].mDestPath, 7);
}

TEST(BotNav, AoWalksAcrossTheGapBetweenCameras)
{
    NavInput in;
    in.mIsAe = false;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(108, 317, 774, 317, 0));
    in.mLines.push_back(Line(1114, 317, 1794, 317, 0));
    NavGraph g;
    g.Build(in);
    const s32 lastOfFirst = g.NodeAt(615, 317, false);
    const s32 firstOfSecond = g.NodeAt(1024 + 240, 317, false);
    ASSERT_GE(lastOfFirst, 0);
    ASSERT_GE(firstOfSecond, 0);
    EXPECT_EQ(g.NodeAt(640, 317, false), -1);
    EXPECT_TRUE(HasEdge(g, lastOfFirst, firstOfSecond, EdgeKind::eWalk));
    EXPECT_TRUE(HasEdge(g, firstOfSecond, lastOfFirst, EdgeKind::eWalk));
    EXPECT_EQ(g.StepX(615, 1, false), 1264);
    EXPECT_EQ(g.StepX(1264, -1, false), 615);
}

TEST(BotNav, AoFallsSkipTheGapUnderACamera)
{
    NavInput in;
    in.mIsAe = false;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 300, 400, 300, 0));
    // In the camera below, 50 under its top edge
    in.mLines.push_back(Line(240, 480 + 170, 600, 480 + 170, 0));
    NavGraph g;
    g.Build(in);
    s32 floorY = 0;
    s32 distance = 0;
    ASSERT_GE(g.FloorBelow(440, 301, false, &floorY, &distance), 0);
    EXPECT_EQ(floorY, 650);
    // 59 to the bottom of this camera's view, 50 into the next
    EXPECT_EQ(distance, 109);
}

TEST(BotNav, BannedEdgesAreRoutedAround)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 300, 100, 0));
    NavGraph g;
    g.Build(in);
    const s32 a = g.NodeAt(12, 100, false);
    const s32 b = g.NodeAt(287, 100, false);
    std::vector<s32> path;
    ASSERT_TRUE(g.FindPath(a, b, nullptr, path));
    const s32 banned = path[3];
    EXPECT_FALSE(g.FindPath(a, b, [&](const NavEdge& e)
                            { return &e == &g.Edges()[banned] ? -1 : e.mCost; }, path));
}

TEST(BotNav, LearnsWhereAnEdgeReallyLeads)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 100, 100, 0));
    in.mLines.push_back(Line(100, 200, 300, 200, 0));
    NavGraph g;
    g.Build(in);
    const s32 from = g.NodeAt(87, 100, false);
    const s32 guessed = g.NodeAt(112, 200, false);
    const s32 actual = g.NodeAt(137, 200, false);
    for (std::size_t i = 0; i < g.Edges().size(); i++)
    {
        if (g.Edges()[i].mFrom == from && g.Edges()[i].mKind == EdgeKind::eFall)
        {
            EXPECT_EQ(g.Edges()[i].mTo, guessed);
            g.LearnEdge(static_cast<s32>(i), actual);
            EXPECT_EQ(g.Edges()[i].mTo, actual);
        }
    }
}

// AE, saving them, the Brewery's Zulag 9 shaft: a drop onto a trap door (wanted shut) that went on down through it, open,
// is learnt as a drop through it (wanted open), once LearnThroughTraps is on; taken back with the rest of what was learnt
TEST(BotNav, ADropOntoATrapDoorLearntToGoOnDownThroughItWantsItOpen)
{
    NavInput in;
    in.mLines.push_back(Line(100, 100, 200, 100, 0));
    in.mLines.push_back(Line(0, 200, 200, 200, 0));
    in.mLines.push_back(Line(250, 200, 400, 200, 0));
    in.mLines.push_back(Line(500, 600, 600, 600, 0));
    NavFeature trap = Feature(FeatureKind::eTrapDoor, 200, 200, 250, 220);
    trap.mSwitch = 7;
    trap.mStartClosed = true;
    in.mFeatures.push_back(trap);
    NavGraph g;
    g.Build(in);
    const s32 from = g.NodeAt(187, 100, false);
    const s32 on = g.NodeAt(212, 200, false);
    const s32 below = g.NodeAt(512, 600, false);
    ASSERT_GE(from, 0);
    ASSERT_GE(on, 0);
    ASSERT_GE(below, 0);
    s32 drop = -1;
    for (std::size_t i = 0; i < g.Edges().size(); i++)
    {
        if (g.Edges()[i].mFrom == from && g.Edges()[i].mTo == on && g.Edges()[i].mKind == EdgeKind::eFall)
        {
            drop = static_cast<s32>(i);
        }
    }
    ASSERT_GE(drop, 0);
    s32 sw = 0;
    s32 value = -1;
    ASSERT_TRUE(g.Condition(g.Edges()[drop], &sw, &value));
    EXPECT_EQ(sw, 7);
    EXPECT_EQ(value, 0);
    // Learnt as before: where it leads, with what it wanted
    NavGraph plain = g;
    plain.LearnEdge(drop, below);
    EXPECT_EQ(plain.Edges()[drop].mTo, below);
    ASSERT_TRUE(plain.Condition(plain.Edges()[drop], &sw, &value));
    EXPECT_EQ(value, 0);
    // Through it: wanted open
    g.LearnThroughTraps();
    g.LearnEdge(drop, below);
    EXPECT_EQ(g.Edges()[drop].mTo, below);
    ASSERT_TRUE(g.Condition(g.Edges()[drop], &sw, &value));
    EXPECT_EQ(sw, 7);
    EXPECT_EQ(value, 1);
    // Taken back: as built; and learnt again
    g.PutLearnt({});
    EXPECT_EQ(g.Edges()[drop].mTo, on);
    ASSERT_TRUE(g.Condition(g.Edges()[drop], &sw, &value));
    EXPECT_EQ(value, 0);
    g.PutLearnt({{drop, below}});
    ASSERT_TRUE(g.Condition(g.Edges()[drop], &sw, &value));
    EXPECT_EQ(value, 1);
    // Not one learnt to land higher than built (a hoist up instead)
    NavGraph up = plain;
    up.PutLearnt({});
    up.LearnThroughTraps();
    up.LearnEdge(drop, from);
    ASSERT_TRUE(up.Condition(up.Edges()[drop], &sw, &value));
    EXPECT_EQ(value, 0);
}

TEST(BotNav, AMineCellOpensWhenTheMineIsGone)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 300, 100, 0));
    NavFeature mineFeature = Feature(FeatureKind::eHazard, 151, 80, 174, 104);
    mineFeature.mSwitch = World::HazardSwitch(7);
    in.mFeatures.push_back(mineFeature);
    NavGraph g;
    g.Build(in);
    const s32 mine = g.NodeAt(162, 100, false);
    ASSERT_GE(mine, 0);
    EXPECT_TRUE(g.Nodes()[mine].mHazard);

    // Into its cell and out of it there are edges now, each waiting for the mine's switch
    const NavEdge* in1 = FindEdge(g, g.NodeAt(137, 100, false), mine, EdgeKind::eWalk);
    const NavEdge* out1 = FindEdge(g, mine, g.NodeAt(187, 100, false), EdgeKind::eWalk);
    ASSERT_NE(in1, nullptr);
    ASSERT_NE(out1, nullptr);
    s32 sw = 0;
    s32 value = 0;
    ASSERT_TRUE(g.Condition(*in1, &sw, &value));
    EXPECT_EQ(sw, World::HazardSwitch(7));
    EXPECT_EQ(value, 1);
    EXPECT_TRUE(g.Condition(*out1, nullptr, nullptr));
    // The cell is a region of its own
    const std::vector<s32> regions = g.Regions();
    EXPECT_NE(regions[mine], regions[g.NodeAt(137, 100, false)]);
    EXPECT_NE(regions[mine], regions[g.NodeAt(187, 100, false)]);

    // While it is there the way is still the hop over it; gone, it is walked through
    const auto cost = [&g](bool gone)
    {
        return [&g, gone](const NavEdge& e) -> s32
        {
            return g.Condition(e, nullptr, nullptr) && !gone ? -1 : e.mCost;
        };
    };
    std::vector<s32> path;
    ASSERT_TRUE(g.FindPath(g.NodeAt(112, 100, false), g.NodeAt(212, 100, false), cost(false), path));
    s32 hops = 0;
    for (s32 e : path)
    {
        EXPECT_NE(g.Edges()[e].mTo, mine);
        hops += g.Edges()[e].mKind == EdgeKind::eHop ? 1 : 0;
    }
    EXPECT_EQ(hops, 1);
    ASSERT_TRUE(g.FindPath(g.NodeAt(137, 100, false), g.NodeAt(187, 100, false), cost(true), path));
    ASSERT_EQ(path.size(), 2u);
    EXPECT_EQ(g.Edges()[path[0]].mTo, mine);
}

TEST(BotNav, AHazardThatStaysIsStillNoCell)
{
    // A UXB has no switch of its own: nothing leads into its cell
    NavInput in;
    in.mLines.push_back(Line(0, 100, 300, 100, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eHazard, 151, 80, 174, 104));
    NavGraph g;
    g.Build(in);
    const s32 uxb = g.NodeAt(162, 100, false);
    for (const NavEdge& e : g.Edges())
    {
        EXPECT_NE(e.mTo, uxb);
        EXPECT_NE(e.mFrom, uxb);
        EXPECT_FALSE(g.Condition(e, nullptr, nullptr));
    }
}

// AO, the walk along plain floor to a hoist up grabbed facing that way is one run into a running jump that catches its
// ledge, no stop under it (GoToTask::RunIntoJump). The Rupture Farms return's path 10: run to the foot of the hoist of
// 1464, he stood under the ledge as the Slig of 1539 turned to him, and was shot.
TEST(BotNav, AWalkToAHoistUpIsOneRunIntoARunningJumpThatCatchesItsLedge)
{
    // A hoist up at the end of the walks, grabbed facing the way he runs: the jump from the run catches its ledge (the
    // Rupture Farms return's path 10's ledge of 1464,216); one grabbed facing the other way is walked to as before
    for (s32 dir = 0; dir <= 1; dir++)
    {
        NavInput up;
        up.mLines.push_back(Line(0, 200, 300, 200, 0));
        up.mLines.push_back(Line(150, 100, 300, 100, 0));
        NavFeature hoist = Feature(FeatureKind::eHoist, 250, 100, 274, 195);
        hoist.mDir = dir;
        up.mFeatures.push_back(hoist);
        NavGraph h;
        h.Build(up);
        std::vector<s32> way;
        ASSERT_TRUE(h.FindPath(h.NodeAt(12, 200, false), h.NodeAt(262, 200, false), [](const NavEdge& e) -> s32
                               { return e.mKind == EdgeKind::eWalk ? e.mCost : -1; }, way));
        const s32 foot = h.NodeAt(262, 200, false);
        const s32 top = h.NodeAt(262, 100, false);
        s32 climb = -1;
        for (std::size_t i = 0; i < h.Edges().size(); i++)
        {
            climb = h.Edges()[i].mFrom == foot && h.Edges()[i].mTo == top && h.Edges()[i].mKind == EdgeKind::eHoistUp ? static_cast<s32>(i) : climb;
        }
        ASSERT_GE(climb, 0) << dir;
        way.push_back(climb);
        EXPECT_EQ(GoToTask::RunIntoJump(h, way, 12, false), dir == 1 ? static_cast<s32>(way.size()) - 1 : -1) << dir;
        // (and not from under three cells off its foot)
        EXPECT_EQ(GoToTask::RunIntoJump(h, std::vector<s32>(way.end() - 3, way.end()), 187, false), -1) << dir;
    }
}

// AO: no running jump that takes off facing an open bird portal within its reach (Abe::Motion_34_RunJumpLand, the run's
// hop: VIntoBirdPortal(3)): he goes into it. Rupture Farms' path 15, the pit of the portal of 8761, chanted open for the
// way back: the run into the jump at 8682 up the hoist of 8732 took him through it to 8582,316.
// AO: a hop off the end of a floor over a meat saw that rests under his feet: it comes down from there, never up past it. Rupture
// Farms' path 15, Secret A: "stand on the left of the platform you land on and jump left", off 1489,693 over the saw of 1453..1477
// (its stroke from 734 down past the floor of 798), down at 1389,798, measured.
TEST(BotNav, AnAoHopOffALedgeGoesOverAMeatSawUnderIt)
{
    NavInput in;
    in.mIsAe = false;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(1489, 693, 1639, 693, 0));
    in.mLines.push_back(Line(1264, 798, 1389, 798, 0));
    in.mLines.push_back(Line(1439, 798, 1639, 798, 0));
    // (the saws' TLVs: 799..823 at the bottom of a stroke of 65; and the saw of 1353..1377 by where he comes down, off his way)
    in.mFeatures.push_back(Feature(FeatureKind::eSweep, 1353, 734, 1377, 823));
    in.mFeatures.push_back(Feature(FeatureKind::eSweep, 1453, 734, 1477, 823));
    NavGraph g;
    g.Build(in);
    const s32 from = g.NodeAt(1489, 693, false, 4);
    const s32 to = g.NodeAt(1389, 798, false, 4);
    ASSERT_GE(from, 0);
    ASSERT_GE(to, 0);
    EXPECT_TRUE(HasEdge(g, from, to, EdgeKind::eHop));
    // its feet over the saw's top all the way: a saw that comes up to his height is in the way
    EXPECT_TRUE(NavGraph::HopClearsSweep(1489, 693, -1, in.mFeatures.back(), 1));
    NavFeature high = in.mFeatures.back();
    high.mY1 = 680;
    EXPECT_FALSE(NavGraph::HopClearsSweep(1489, 693, -1, high, 1));
    // further out, where he is falling, a lower top is needed
    EXPECT_FALSE(NavGraph::HopClearsSweep(1489, 693, -1, Feature(FeatureKind::eSweep, 1380, 734, 1405, 823), 1));
    // AE: as before, no hop through it
    NavInput ae = in;
    ae.mIsAe = true;
    NavGraph gae;
    gae.Build(ae);
    EXPECT_FALSE(HasEdge(gae, gae.NodeAt(1489, 693, false, 4), gae.NodeAt(1389, 798, false, 4), EdgeKind::eHop));
}

TEST(BotNav, ARunningJumpDoesNotTakeOffIntoAnOpenBirdPortal)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(0, 794, 900, 794, 0));
    in.mLines.push_back(Line(700, 694, 900, 694, 0));
    NavFeature hoist = Feature(FeatureKind::eHoist, 725, 694, 749, 789);
    hoist.mDir = 1;
    in.mFeatures.push_back(hoist);
    in.mFeatures.push_back(Feature(FeatureKind::ePortal, 752, 734, 776, 794));
    NavGraph g;
    g.Build(in);
    World world;
    // not open: the jump as before
    EXPECT_FALSE(GoToTask::JumpIntoOpenPortal(world, g, 687, 794, false, false));
    RockAt open;
    open.mX = 764;
    open.mY = 764;
    world.mPortalsOpen.push_back(open);
    // open, 77 ahead of the takeoff: into it
    EXPECT_TRUE(GoToTask::JumpIntoOpenPortal(world, g, 687, 794, false, false));
    // the other way, away from it: as before
    EXPECT_FALSE(GoToTask::JumpIntoOpenPortal(world, g, 687, 794, true, false));
    // far off: as before
    EXPECT_FALSE(GoToTask::JumpIntoOpenPortal(world, g, 587, 794, false, false));
    // a jump on the floor over it: as before
    EXPECT_FALSE(GoToTask::JumpIntoOpenPortal(world, g, 687, 694, false, false));
}

// AO: a bird portal can be chanted open from anywhere on its screen out of its doves' reach (BirdPortal::IsScaredAway: 75
// off it on its floor), the ledge over it too. Rupture Farms' path 15: the rock sack's ledge of 8757,694 over the portal of
// 8761,794 (GetRocksTask::PortalBeforeSack).
TEST(BotNav, ABirdPortalIsChantedOpenFromTheLedgeOverIt)
{
    const NavFeature portal = Feature(FeatureKind::ePortal, 752, 734, 776, 794);
    // on the ledge over it, four off: no scare
    EXPECT_FALSE(GoToTask::ChantScaresPortal(portal, 762, 694));
    // beside it on its floor: its doves fly
    EXPECT_TRUE(GoToTask::ChantScaresPortal(portal, 737, 794));
    // far off on its floor: no scare
    EXPECT_FALSE(GoToTask::ChantScaresPortal(portal, 587, 794));
}

TEST(BotNav, ALowCeilingIsRolledUnder)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 300, 100, 0));
    // A ceiling 40 over the floor, with walls down to it on both sides: eLineTypes 3, 1 and 2
    in.mLines.push_back(Line(100, 60, 200, 60, 3));
    in.mLines.push_back(Line(100, 0, 100, 60, 2));
    in.mLines.push_back(Line(200, 0, 200, 60, 1));
    NavGraph g;
    g.Build(in);
    const s32 before = g.NodeAt(87, 100, false);
    const s32 under = g.NodeAt(137, 100, false);
    const s32 after = g.NodeAt(212, 100, false);
    ASSERT_GE(before, 0);
    ASSERT_GE(under, 0);
    EXPECT_FALSE(g.Nodes()[before].mLow);
    EXPECT_TRUE(g.Nodes()[under].mLow);
    EXPECT_TRUE(HasEdge(g, before, g.NodeAt(112, 100, false), EdgeKind::eRoll));
    EXPECT_TRUE(HasEdge(g, under, g.NodeAt(162, 100, false), EdgeKind::eRoll));
    EXPECT_FALSE(HasEdge(g, under, g.NodeAt(162, 100, false), EdgeKind::eWalk));
    EXPECT_TRUE(HasEdge(g, after, g.NodeAt(237, 100, false), EdgeKind::eWalk));
    std::vector<s32> path;
    EXPECT_TRUE(g.FindPath(g.NodeAt(12, 100, false), g.NodeAt(287, 100, false), nullptr, path));
}

TEST(BotNav, ARunningJumpClearsFourCells)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 100, 100, 0));
    in.mLines.push_back(Line(175, 100, 300, 100, 0));
    NavGraph g;
    g.Build(in);
    // Three cells of run-up from 12, off the floor at 87, down on 187
    const NavEdge* jump = FindEdge(g, g.NodeAt(12, 100, false), g.NodeAt(187, 100, false), EdgeKind::eRunJump);
    ASSERT_NE(jump, nullptr) << g.Text();
    EXPECT_EQ(jump->mX, 87);
    EXPECT_FALSE(jump->mLeft);
    // No room to run from 62
    EXPECT_EQ(FindEdge(g, g.NodeAt(62, 100, false), g.NodeAt(187, 100, false), EdgeKind::eRunJump), nullptr);
}

TEST(BotNav, ARunningJumpCatchesALedgeFiveCellsOff)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 100, 100, 0));
    in.mLines.push_back(Line(200, 100, 300, 100, 0));
    NavFeature ledge = Feature(FeatureKind::eEdge, 200, 100, 224, 124);
    ledge.mA = 1;
    ledge.mDir = 1;
    in.mFeatures.push_back(ledge);
    NavGraph g;
    g.Build(in);
    EXPECT_NE(FindEdge(g, g.NodeAt(12, 100, false), g.NodeAt(212, 100, false), EdgeKind::eRunJump), nullptr) << g.Text();

    // A ledge that is only grabbed facing the other way is no use
    in.mFeatures[0].mDir = 0;
    NavGraph wrongWay;
    wrongWay.Build(in);
    EXPECT_EQ(FindEdge(wrongWay, wrongWay.NodeAt(12, 100, false), wrongWay.NodeAt(212, 100, false), EdgeKind::eRunJump), nullptr);
}

TEST(BotNav, AStandingHopCatchesALedgeFourCellsOff)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 25, 100, 0));
    in.mLines.push_back(Line(100, 100, 200, 100, 0));
    NavFeature ledge = Feature(FeatureKind::eEdge, 100, 100, 124, 124);
    ledge.mA = 1;
    ledge.mDir = 1;
    in.mFeatures.push_back(ledge);
    NavGraph g;
    g.Build(in);
    EXPECT_TRUE(HasEdge(g, g.NodeAt(12, 100, false), g.NodeAt(112, 100, false), EdgeKind::eHop)) << g.Text();
}

// A standing jump off the end of a lift's platform: only onto a soft landing, which the game lets him live through
// whatever the height (AO: Rupture Farms' path 20, off the lift's top onto the floor 500 below, the way into Secret Area F)
TEST(BotNav, AHopOffALiftsPlatformOntoASoftLanding)
{
    NavInput in;
    in.mIsAe = false;
    in.mFallForgive = 240;
    in.mLines.push_back(Line(303, 212, 455, 212, 0));
    in.mLines.push_back(Line(154, 1272, 455, 1272, 0));
    in.mLines.push_back(Line(553, 715, 746, 715, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 455, 212, 530, 236));
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 455, 1272, 530, 1296));
    NavGraph g;
    g.Build(in);
    const s32 top = g.NodeAt(515, 212, false);
    ASSERT_GE(top, 0);
    ASSERT_GE(g.Nodes()[top].mLiftStop, 0);
    const auto hopsDown = [&]()
    {
        for (const NavEdge& e : g.Edges())
        {
            if (e.mFrom == top && e.mKind == EdgeKind::eHop && g.Nodes()[e.mTo].mY == 715)
            {
                return true;
            }
        }
        return false;
    };
    // (500 down: a fall that kills)
    EXPECT_FALSE(hopsDown()) << g.Text();
    in.mFeatures.push_back(Feature(FeatureKind::eSoftLanding, 553, 702, 645, 726));
    in.mFeatures.back().mAnyScale = true;
    g.Build(in);
    EXPECT_TRUE(hopsDown()) << g.Text();
}

// AO: let go from a hoist down a screen onto a soft landing he lives through, however far (Rupture Farms' path 20, the way back
// from Secret Area F: from 565,715 down to the floor at 1272, measured)
TEST(BotNav, AnAoHoistDownOntoASoftLandingIsLivedThrough)
{
    NavInput in;
    in.mIsAe = false;
    in.mFallForgive = 240;
    in.mLines.push_back(Line(553, 715, 746, 715, 0));
    in.mLines.push_back(Line(527, 1272, 771, 1272, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 553, 719, 577, 812));
    in.mFeatures.back().mDir = 1;
    NavGraph g;
    g.Build(in);
    const s32 top = g.NodeAt(565, 715, false);
    const s32 bottom = g.NodeAt(565, 1272, false);
    ASSERT_GE(top, 0);
    ASSERT_GE(bottom, 0);
    EXPECT_FALSE(HasEdge(g, top, bottom, EdgeKind::eHoistDown)) << g.Text();
    in.mFeatures.push_back(Feature(FeatureKind::eSoftLanding, 554, 1254, 579, 1278));
    in.mFeatures.back().mAnyScale = true;
    g.Build(in);
    EXPECT_TRUE(HasEdge(g, top, bottom, EdgeKind::eHoistDown)) << g.Text();
}

// AO: a let go from a hang falls from 83 under the ledge (Abe::Motion_66_LedgeHang), with 240 of a fall of more than that
// forgiven once on landing: Rupture Farms' path 15, Secret Area B, from the ledge of 694 down past the gap in the floor of
// 794 to 1172, lived through (measured); the Scrabanian Temple's path 7, from 216 to 795, dead; a drop of 180..240, dead
TEST(BotNav, AnAoLetGoFromAHangFallsFromUnderTheLedge)
{
    EXPECT_FALSE(NavGraph::AoHangDropDeadly(1172 - 694, 240));
    EXPECT_TRUE(NavGraph::AoHangDropDeadly(795 - 216, 240));
    EXPECT_FALSE(NavGraph::AoHangDropDeadly(1176 - 747, 240));
    EXPECT_TRUE(NavGraph::AoHangDropDeadly(83 + 200, 240));
    EXPECT_FALSE(NavGraph::AoHangDropDeadly(83 + 170, 240));

    NavInput in;
    in.mIsAe = false;
    in.mFallForgive = 240;
    in.mLines.push_back(Line(5598, 694, 5872, 694, 0));
    in.mLines.push_back(Line(5333, 794, 5574, 794, 0));
    in.mLines.push_back(Line(5624, 794, 5922, 794, 0));
    in.mLines.push_back(Line(5223, 1172, 5647, 1172, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 5598, 698, 5624, 805));
    in.mFeatures.back().mDir = 1;
    NavGraph g;
    g.Build(in);
    const s32 top = g.NodeAt(5610, 694, false);
    const s32 bottom = g.NodeAt(5610, 1172, false);
    ASSERT_GE(top, 0);
    ASSERT_GE(bottom, 0);
    EXPECT_TRUE(HasEdge(g, top, bottom, EdgeKind::eHoistDown)) << g.Text();
}

// AO: a meat saw over a follower's walk that never rests between its strokes as its switch is, and rests 45 frames the other
// way: the one to turn with its lever first (RuptureFarms' path 15, Secret Area B: saw 11002 over the floor of 794, sw39)
TEST(BotRescue, AMeatSawThatNeverRestsOverAFollowersWayIsOneToTurnTheOtherWay)
{
    SweepAt saw;
    saw.mX1 = 5493;
    saw.mX2 = 5517;
    saw.mY1 = 703;
    saw.mY2 = 726;
    saw.mVertical = true;
    saw.mSign = -1;
    saw.mTravel = 65 * 256;
    saw.mOffset = 65 * 256;
    saw.mSpeed = 6 * 256;
    saw.mRest = 0;
    saw.mNextRest = 0;
    saw.mByMiddle = true;
    saw.mFlipSwitch = 39;
    saw.mFlipValue = 1;
    saw.mFlipRest = 45;
    std::vector<SweepAt> sweeps{saw};
    EXPECT_EQ(RescueTask::GaplessSaw(sweeps, 5460, 5560, 794, false), &sweeps[0]);
    // (not off its way, nor one that rests as it is, nor one with no rest the other way either, nor one no switch turns)
    EXPECT_EQ(RescueTask::GaplessSaw(sweeps, 5300, 5460, 794, false), nullptr);
    sweeps[0].mNextRest = 45;
    EXPECT_EQ(RescueTask::GaplessSaw(sweeps, 5460, 5560, 794, false), nullptr);
    sweeps[0].mNextRest = 0;
    sweeps[0].mFlipRest = 0;
    EXPECT_EQ(RescueTask::GaplessSaw(sweeps, 5460, 5560, 794, false), nullptr);
    sweeps[0].mFlipRest = 45;
    sweeps[0].mFlipSwitch = -1;
    EXPECT_EQ(RescueTask::GaplessSaw(sweeps, 5460, 5560, 794, false), nullptr);
}

// AO: and once that lever is pulled, the saw on the floor below that rested is the one that never rests: on the lead to the
// portal it is turned back (RuptureFarms' path 15, Secret Area B: the saw of 5574..5598 over the floor of 1275, the Mudokon
// landed right of it at 5660 and the portal at 5435, "flip the lever again")
TEST(BotRescue, AMeatSawThatNeverRestsOverTheLeadToThePortalIsTurnedBack)
{
    SweepAt saw;
    saw.mX1 = 5569;
    saw.mX2 = 5593;
    saw.mY1 = 1204;
    saw.mY2 = 1227;
    saw.mVertical = true;
    saw.mSign = -1;
    saw.mTravel = 47 * 256;
    saw.mOffset = 47 * 256;
    saw.mSpeed = 6 * 256;
    saw.mRest = 0;
    saw.mNextRest = 0;
    saw.mByMiddle = true;
    saw.mFlipSwitch = 39;
    saw.mFlipValue = 0;
    saw.mFlipRest = 45;
    std::vector<SweepAt> sweeps{saw};
    // the lead runs right to left: from where it lands to the portal
    EXPECT_EQ(RescueTask::GaplessSaw(sweeps, 5660, 5435, 1275, false), &sweeps[0]);
    // past it already, or on the floor above it, none
    EXPECT_EQ(RescueTask::GaplessSaw(sweeps, 5540, 5435, 1275, false), nullptr);
    EXPECT_EQ(RescueTask::GaplessSaw(sweeps, 5660, 5435, 1172, false), nullptr);
}

TEST(BotNav, ALiftJoinsItsStops)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 100, 100, 0));
    in.mLines.push_back(Line(0, 300, 100, 300, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 100, 100, 176, 124));
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 100, 300, 176, 324));
    NavGraph g;
    g.Build(in);
    const s32 top = g.NodeAt(137, 100, false);
    const s32 bottom = g.NodeAt(137, 300, false);
    ASSERT_GE(top, 0);
    ASSERT_GE(bottom, 0);
    EXPECT_GE(g.Nodes()[top].mLiftStop, 0);
    EXPECT_LT(g.Nodes()[g.NodeAt(87, 100, false)].mLiftStop, 0);
    // Ridden from the middle of the platform, walked onto from the floor beside it
    EXPECT_TRUE(HasEdge(g, top, bottom, EdgeKind::eLift));
    EXPECT_TRUE(HasEdge(g, bottom, top, EdgeKind::eLift));
    EXPECT_FALSE(HasEdge(g, g.NodeAt(112, 100, false), g.NodeAt(112, 300, false), EdgeKind::eLift));
    EXPECT_TRUE(HasEdge(g, g.NodeAt(87, 100, false), g.NodeAt(112, 100, false), EdgeKind::eWalk));
    std::vector<s32> path;
    EXPECT_TRUE(g.FindPath(g.NodeAt(12, 100, false), g.NodeAt(12, 300, false), nullptr, path));
}

TEST(BotNav, ADoorThatStartsShutWaitsForItsSwitch)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 100, 100, 0));
    in.mLines.push_back(Line(0, 300, 100, 300, 0));
    NavFeature a = Feature(FeatureKind::eDoor, 50, 80, 74, 104);
    a.mA = 0;
    a.mB = 1;
    a.mDestCamera = 0;
    a.mSwitch = 7;
    a.mStartClosed = true;
    NavFeature b = Feature(FeatureKind::eDoor, 50, 280, 74, 304);
    b.mA = 1;
    b.mB = 0;
    b.mDestCamera = 0;
    in.mFeatures = {a, b};
    NavGraph g;
    g.Build(in);
    const s32 up = g.NodeAt(62, 100, false);
    const s32 down = g.NodeAt(62, 300, false);
    const NavEdge* through = FindEdge(g, up, down, EdgeKind::eDoor);
    ASSERT_NE(through, nullptr) << g.Text();
    s32 switchId = 0;
    s32 openValue = 0;
    EXPECT_TRUE(g.Condition(*through, &switchId, &openValue));
    EXPECT_EQ(switchId, 7);
    EXPECT_EQ(openValue, 1);
    // The other door of the pair is open, but leads to the shut one's floor: the floors aren't one region
    const std::vector<s32> regions = g.Regions();
    EXPECT_NE(regions[up], regions[down]);
    const NavEdge* back = FindEdge(g, down, up, EdgeKind::eDoor);
    ASSERT_NE(back, nullptr);
    EXPECT_FALSE(g.Condition(*back, nullptr, nullptr));
}

TEST(BotNav, InvisibleZonesHideWhoIsWhollyInside)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 300, 100, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eInvisibleZone, 105, 0, 200, 100));
    NavGraph g;
    g.Build(in);
    EXPECT_FALSE(g.Nodes()[g.NodeAt(87, 100, false)].mHidden);
    // At 112 Abe's left side sticks out
    EXPECT_FALSE(g.Nodes()[g.NodeAt(112, 100, false)].mHidden);
    EXPECT_TRUE(g.Nodes()[g.NodeAt(137, 100, false)].mHidden);
    EXPECT_TRUE(g.Nodes()[g.NodeAt(162, 100, false)].mHidden);
    EXPECT_FALSE(g.Nodes()[g.NodeAt(212, 100, false)].mHidden);
}

// AE, saving them, the Brewery's Zulag 10: the Sligs to go after with the Slig taken over are those of the floors that
// Mudokons still to be saved are on, whose beats go over more than one screen (not one a spawner makes, nor one that
// stays on its screen, nor one of a floor with none or with a saved one only)
TEST(BotDomain, TheSpotToTakeOverAFlyingSligOfTheMapsIsWhereAPortalLetsHimOntoItsScreen)
{
    // The Barracks' path 14, Secret 20: a floor across two screens (0..375 and 375..750) at 460, a flying Slig over
    // the second screen, and a bird portal on a floor of the screen under that lets him out at 450,460
    NavInput in;
    in.mLines.push_back(Line(25, 460, 700, 460, 0));
    in.mLines.push_back(Line(25, 700, 700, 700, 0));
    NavFeature portal = Feature(FeatureKind::ePortal, 500, 680, 524, 704);
    portal.mDir = 0;
    portal.mCamera = 21;
    portal.mDestCamera = 11;
    in.mFeatures.push_back(portal);
    NavFeature out = Feature(FeatureKind::ePortalExit, 438, 440, 462, 464);
    out.mCamera = 11;
    in.mFeatures.push_back(out);
    NavGraph g;
    g.Build(in);
    Entity flier;
    flier.mId = 7;
    flier.mKind = EntityKind::eFlier;
    flier.mX1 = 574;
    flier.mX2 = 598;
    flier.mY1 = 332;
    flier.mY2 = 356;
    const s32 spot = Domain::SecretFlierSpot(g, flier);
    ASSERT_GE(spot, 0);
    // Not where he walks onto its screen from the first, at 387: the portal's way in
    EXPECT_EQ(g.Nodes()[spot].mY, 460);
    EXPECT_NE(g.Nodes()[spot].mX, 387);
    EXPECT_EQ(g.CameraOf(g.Nodes()[spot].mX, 455), g.CameraOf(586, 340));
    // None with no portal or well onto its screen
    flier.mX1 += 750;
    flier.mX2 += 750;
    EXPECT_LT(Domain::SecretFlierSpot(g, flier), 0);
}

TEST(BotDomain, TheSligsByMudokonsAreTheOnesThatWalkOffTheirScreens)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 1000, 100, 0));
    in.mLines.push_back(Line(0, 300, 1000, 300, 0));
    in.mLines.push_back(Line(0, 500, 1000, 500, 0));
    NavGraph g;
    g.Build(in);
    World world;
    const auto slig = [](u32 id, s32 x, s32 y, s32 beatMin, s32 beatMax)
    {
        Entity e = MakeEntity(EntityKind::eSlig, id, x, y - 40, x + 25, y);
        e.mBeatMin = beatMin;
        e.mBeatMax = beatMax;
        return e;
    };
    world.mEntities.push_back(slig(1, 50, 100, 50, 800));
    world.mEntities.push_back(slig(2, 50, 300, 50, 800));
    Entity spawner = slig(3, 300, 100, 50, 800);
    spawner.mSwitch = 9;
    world.mEntities.push_back(spawner);
    world.mEntities.push_back(slig(4, 50, 500, 50, 800));
    world.mEntities.push_back(slig(5, 300, 100, 290, 340));
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 10, 200, 60, 225, 100));
    Entity saved = MakeEntity(EntityKind::eMudokon, 11, 200, 460, 225, 500);
    saved.mGone = true;
    world.mEntities.push_back(saved);
    const std::vector<u32> sligs = Domain::SligsByMudokons(g, world, false);
    ASSERT_EQ(sligs.size(), 1u);
    EXPECT_EQ(sligs[0], 1u);
    EXPECT_TRUE(Domain::SligsByMudokons(g, world, true).empty());
    const s32 top = g.Nodes()[g.NodeAt(212, 100, false)].mLine;
    const s32 middle = g.Nodes()[g.NodeAt(212, 300, false)].mLine;
    EXPECT_EQ(Domain::SligsByMudokons(g, world, false, top).size(), 1u);
    EXPECT_TRUE(Domain::SligsByMudokons(g, world, false, middle).empty());
}

TEST(BotDomain, ASlapLandsOnAnotherMudokonStoodInTheSameCell)
{
    // (the Brewery's path 20, Zulag 13: the five wired ones following him stand at 2537,1260 together, and every slap meant
    // for one of them landed on the same one, z13/d1)
    World world;
    auto mud = [](u32 id, s32 x, s32 y)
    {
        Entity e = MakeEntity(EntityKind::eMudokon, id, x - 12, y - 40, x + 12, y);
        e.mLive = true;
        e.mLiveX = x;
        e.mLiveY = y;
        return e;
    };
    world.mEntities.push_back(mud(1012, 2537, 1260));
    world.mEntities.push_back(mud(1017, 2537, 1260));
    world.mEntities.push_back(mud(1013, 2612, 1260));
    world.mEntities.push_back(mud(1014, 2537, 1140));
    EXPECT_TRUE(Domain::SlapLandsOnAnother(world, world.mEntities[0]));
    EXPECT_TRUE(Domain::SlapLandsOnAnother(world, world.mEntities[1]));
    // alone in its cell, and one on another floor over it
    EXPECT_FALSE(Domain::SlapLandsOnAnother(world, world.mEntities[2]));
    EXPECT_FALSE(Domain::SlapLandsOnAnother(world, world.mEntities[3]));
    // one gone, or at the other scale, is not there to be hit
    world.mEntities[1].mGone = true;
    EXPECT_FALSE(Domain::SlapLandsOnAnother(world, world.mEntities[0]));
    world.mEntities[1].mGone = false;
    world.mEntities[1].mHalf = true;
    EXPECT_FALSE(Domain::SlapLandsOnAnother(world, world.mEntities[0]));
}

TEST(BotDomain, ABlindMudokonIsCalledOnlyToAWheelOnItsScreenInAeSaveAll)
{
    // (it stops where it walks off the screen he is on with him behind it: the Mines' path 4, Secret 7, the wheel at 3137
    // and the Mudokon at 3587, a screen apart)
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(0, 100, 700, 100, 0));
    NavGraph g;
    Entity mud = MakeEntity(EntityKind::eMudokon, 7, 590, 60, 610, 100);
    mud.mBlind = true;
    const Entity near = MakeEntity(EntityKind::eWorkWheel, 1, 450, 80, 474, 100);
    const Entity far = MakeEntity(EntityKind::eWorkWheel, 2, 200, 80, 224, 100);
    for (const bool saves : {false, true})
    {
        in.mSaves = saves;
        g.Build(in);
        const s32 spot = g.NodeAt(412, 100, false);
        ASSERT_GE(spot, 0);
        EXPECT_TRUE(Domain::CallSpot(g, mud, near, spot));
        EXPECT_EQ(Domain::CallSpot(g, mud, far, spot), !saves);
    }
}

TEST(BotDomain, FindsTheSlogPenOfFeeCosSecret21)
{
    NavInput in;
    World world;
    SlogPenSecret(in, world);
    NavGraph g;
    g.Build(in);
    Entity mud = MakeEntity(EntityKind::eMudokon, 1, 3075, 461, 3099, 485);
    mud.mBlind = true;
    const Entity portal = MakeEntity(EntityKind::eBirdPortal, 2, 3651, 458, 3675, 482);
    Domain::SlogPen pen;
    ASSERT_TRUE(Domain::FindSlogPen(g, world, mud, portal, pen));
    EXPECT_EQ(pen.mDoorX[0], 3137);
    EXPECT_EQ(pen.mDoorSwitch[3], 6);
    EXPECT_EQ(pen.mLever[1], 101u);
    // (called from the floor over the stretch between the second and third doors, on the Mudokon's screen: up to 3375)
    ASSERT_GE(pen.mCallCell, 0);
    EXPECT_EQ(g.Nodes()[pen.mCallCell].mY, 380);
    EXPECT_GT(g.Nodes()[pen.mCallCell].mX, 3312);
    EXPECT_LT(g.Nodes()[pen.mCallCell].mX, 3375);
    ASSERT_GE(pen.mFarCell, 0);
    EXPECT_GT(g.Nodes()[pen.mFarCell].mX, 3587);
    // The doors start open: the switch on shuts them
    world.mSwitches[6] = 1;
    EXPECT_TRUE(pen.Shut(world, 3));
    EXPECT_FALSE(pen.Shut(world, 0));
    // Not without the Slog, nor with the foot switches in another order, nor in AO
    World noSlog = world;
    noSlog.mEntities.pop_back();
    EXPECT_FALSE(Domain::FindSlogPen(g, noSlog, mud, portal, pen));
    // (as the game has it: put there asleep, so only where it sleeps is kept)
    World asleep = noSlog;
    RockAt sleeps;
    sleeps.mX = 3187;
    sleeps.mY = 479;
    asleep.mSlogsAsleepAt.push_back(sleeps);
    EXPECT_TRUE(Domain::FindSlogPen(g, asleep, mud, portal, pen));
    World swapped = world;
    for (Entity& e : swapped.mEntities)
    {
        e.mSwitch = e.mKind == EntityKind::eFootSwitch && e.mSwitch == 6 ? 4 : e.mKind == EntityKind::eFootSwitch && e.mSwitch == 4 ? 6 : e.mSwitch;
    }
    EXPECT_FALSE(Domain::FindSlogPen(g, swapped, mud, portal, pen));
    in.mIsAe = false;
    NavGraph ao;
    ao.Build(in);
    EXPECT_FALSE(Domain::FindSlogPen(ao, world, mud, portal, pen));
}

// AO, saving them: the cell to talk to a Mudokon from is not one within reach of a bird portal's doves, by the map's portal, whether
// its doves are back yet or not (Rupture Farms' path 15, Secret D: #14000 at 8632 told from 8682, 65 off the left edge of the portal
// of 8747,1279, each time he came back onto its screen for the doves). AE's go by the portals waiting for the chant, as before.
TEST(BotRecruit, AnAoTalkCellWithinReachOfABirdPortalsDovesScaresThem)
{
    NavInput ao;
    ao.mIsAe = false;
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eBirdPortal, 14006, 8747, 1255, 8771, 1279));
    NavNode node;
    node.mX = 8682;
    node.mY = 1274;
    EXPECT_TRUE(RecruitTask::TalkScaresDoves(ao, world, node));
    node.mX = 8582;
    EXPECT_FALSE(RecruitTask::TalkScaresDoves(ao, world, node));
    node.mX = 8682;
    node.mY = 1174;
    EXPECT_FALSE(RecruitTask::TalkScaresDoves(ao, world, node));
    NavInput ae;
    ae.mIsAe = true;
    node.mY = 1274;
    EXPECT_FALSE(RecruitTask::TalkScaresDoves(ae, world, node));
}

// The cell to talk to a Mudokon from is not next to a mine, unless that mine is blown up: the graph keeps its cell a hazard
// (Rupture Farms' path 15, Secret D: Mine#14002 of 8607 blown up, the cells by #14000 at 8632 were all refused but the one in
// reach of the portal's doves)
TEST(BotRecruit, ATalkCellBesideABlownUpMineIsNoLongerRefused)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 300, 100, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eHazard, 151, 80, 174, 104));
    NavGraph g;
    g.Build(in);
    const s32 mine = g.NodeAt(162, 100, false);
    ASSERT_GE(mine, 0);
    const s32 by = g.NodeAt(g.StepX(g.Nodes()[mine].mX, 1, false), 100, false);
    ASSERT_GE(by, 0);
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eMine, 14002, 151, 80, 174, 100));
    EXPECT_TRUE(RecruitTask::BesideLiveHazard(g, world, g.Nodes()[by]));
    world.mEntities[0].mGone = true;
    EXPECT_FALSE(RecruitTask::BesideLiveHazard(g, world, g.Nodes()[by]));
    // (a hazard that is no mine, as before)
    World none;
    EXPECT_TRUE(RecruitTask::BesideLiveHazard(g, none, g.Nodes()[by]));
}

TEST(BotDomain, AnAoBirdPortalsDovesFlyOffWithin75OfItsLeftEdge)
{
    // RuptureFarms' path 16: the portal of 2527..2551,314. 2463 is 64 off its left edge (it scares them), 2438 and 2613 are not.
    EXPECT_TRUE(Domain::AoDovesScared(2463, 314, 2527, 314, false));
    EXPECT_FALSE(Domain::AoDovesScared(2438, 314, 2527, 314, false));
    EXPECT_FALSE(Domain::AoDovesScared(2613, 314, 2527, 314, false));
    EXPECT_FALSE(Domain::AoDovesScared(2602, 314, 2527, 314, false));
    // not from another floor
    EXPECT_FALSE(Domain::AoDovesScared(2527, 214, 2527, 314, false));
    // half scale: 37
    EXPECT_TRUE(Domain::AoDovesScared(2500, 314, 2527, 314, true));
    EXPECT_FALSE(Domain::AoDovesScared(2490, 314, 2527, 314, true));
}

// AO: a hoist up that lands within reach of a bird portal's doves is not taken when another one up to that height doesn't.
// RuptureFarms' return path 15: up from 7508,1175 to 7508,793 by the portal of 7471 scared its doves off, and that portal
// was the only way out; the hoist at 7558 lands 87 off it.
TEST(BotNav, AnAoHoistUpIntoABirdPortalsDovesIsNotTakenWhereAnotherIsNot)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(7400, 1175, 7570, 1175, 0));
    in.mLines.push_back(Line(7400, 793, 7520, 793, 0));
    in.mLines.push_back(Line(7545, 793, 7790, 793, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 7496, 793, 7520, 1170));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 7546, 793, 7570, 1170));
    in.mFeatures.push_back(Feature(FeatureKind::ePortal, 7471, 733, 7495, 793));
    NavGraph g;
    g.Build(in);
    const NavEdge* nearUp = FindEdge(g, g.NodeAt(7508, 1175, false), g.NodeAt(7508, 793, false), EdgeKind::eHoistUp);
    const NavEdge* farUp = FindEdge(g, g.NodeAt(7558, 1175, false), g.NodeAt(7558, 793, false), EdgeKind::eHoistUp);
    ASSERT_NE(nearUp, nullptr);
    ASSERT_NE(farUp, nullptr);
    World world;
    EXPECT_TRUE(::Bot::Bot::FallScaresPortal(g, world, *nearUp, nullptr));
    EXPECT_FALSE(::Bot::Bot::FallScaresPortal(g, world, *farUp, nullptr));
    // the portal open: the same (its way in is from out of the doves' reach)
    RockAt open;
    open.mX = 7483;
    open.mY = 763;
    world.mPortalsOpen.push_back(open);
    EXPECT_TRUE(::Bot::Bot::FallScaresPortal(g, world, *nearUp, nullptr));
    world.mPortalsOpen.clear();
    // the only hoist up: taken all the same
    NavInput one = in;
    one.mFeatures.erase(one.mFeatures.begin() + 1);
    NavGraph g1;
    g1.Build(one);
    const NavEdge* onlyUp = FindEdge(g1, g1.NodeAt(7508, 1175, false), g1.NodeAt(7508, 793, false), EdgeKind::eHoistUp);
    ASSERT_NE(onlyUp, nullptr);
    EXPECT_FALSE(::Bot::Bot::FallScaresPortal(g1, world, *onlyUp, nullptr));
    // AE: as before
    NavInput ae = in;
    ae.mIsAe = true;
    NavGraph ga;
    ga.Build(ae);
    EXPECT_FALSE(::Bot::Bot::FallScaresPortal(ga, world, *FindEdge(ga, ga.NodeAt(7508, 1175, false), ga.NodeAt(7508, 793, false), EdgeKind::eHoistUp), nullptr));
}

// AO: before the hop into an open bird portal he is sent two cells off it; where a hole is there, none (hopped into from three off). The
// Rupture Farms return's path 15: the portal of 7471..7495 at the end of the floor of 7408..7508, the hole of 7533, the floor of
// 7558 he chants from: sent to 7533 he turned back over the hole for good.
TEST(BotGoTo, AnAoPortalIsHoppedIntoFromThreeCellsOffWhereAHoleIsTwoOff)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(7400, 793, 7520, 793, 0));
    in.mLines.push_back(Line(7545, 793, 7790, 793, 0));
    NavGraph g;
    g.Build(in);
    EXPECT_EQ(GoToTask::PortalHopX(g, 7483, 1, 793, false), -1);
    // (a whole floor: two cells off, as before)
    NavInput whole = in;
    whole.mLines.clear();
    whole.mLines.push_back(Line(7400, 793, 7790, 793, 0));
    NavGraph gw;
    gw.Build(whole);
    EXPECT_EQ(GoToTask::PortalHopX(gw, 7483, 1, 793, false), 7533);
    // The way into it: from the cells of the floor past the hole too (he lands there from the hop over it), not on a whole floor
    const auto portalFrom = [](NavInput input, s32 x)
    {
        NavFeature portal = Feature(FeatureKind::ePortal, 7471, 776, 7495, 800);
        portal.mDir = 1;
        portal.mCamera = 13;
        portal.mDestCamera = 6;
        input.mFeatures.push_back(portal);
        NavFeature out = Feature(FeatureKind::ePortalExit, 7497, 300, 7521, 324);
        out.mCamera = 6;
        input.mFeatures.push_back(out);
        input.mLines.push_back(Line(7300, 316, 7700, 316, 0));
        NavGraph graph;
        graph.Build(input);
        bool found = false;
        for (const NavEdge& e : graph.Edges())
        {
            found = found || (e.mKind == EdgeKind::ePortal && graph.Nodes()[e.mFrom].mX == x && graph.Nodes()[e.mFrom].mY == 793);
        }
        return found;
    };
    EXPECT_TRUE(portalFrom(in, 7558));
    EXPECT_TRUE(portalFrom(in, 7508));
    EXPECT_TRUE(portalFrom(in, 7483));
    EXPECT_TRUE(portalFrom(whole, 7533));
    EXPECT_FALSE(portalFrom(whole, 7508));
    EXPECT_FALSE(portalFrom(whole, 7483));
    // (AE: as ever)
    NavInput ae = in;
    ae.mIsAe = true;
    EXPECT_FALSE(portalFrom(ae, 7508));
}

TEST(BotDomain, AnAoPairOfSligsShootsThroughAMudokonWithinTheirBeats)
{
    // two Sligs of one floor, beats 6401..6597 and 6584..6748, a Mudokon scrubbing at 6685 on that floor
    World world;
    Entity a = MakeEntity(EntityKind::eSlig, 1, 6499, 294, 6523, 318);
    a.mBeatMin = 6401;
    a.mBeatMax = 6597;
    Entity b = MakeEntity(EntityKind::eSlig, 2, 6699, 293, 6722, 317);
    b.mBeatMin = 6584;
    b.mBeatMax = 6748;
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 3, 6673, 297, 6697, 321));
    EXPECT_TRUE(Domain::AoPairShotCrossesMud(world, a, b));
    // past both beats, on another floor, or gone: no
    world.mEntities[0] = MakeEntity(EntityKind::eMudokon, 3, 6800, 297, 6824, 321);
    EXPECT_FALSE(Domain::AoPairShotCrossesMud(world, a, b));
    world.mEntities[0] = MakeEntity(EntityKind::eMudokon, 3, 6673, 397, 6697, 421);
    EXPECT_FALSE(Domain::AoPairShotCrossesMud(world, a, b));
    world.mEntities[0] = MakeEntity(EntityKind::eMudokon, 3, 6673, 297, 6697, 321);
    world.mEntities[0].mGone = true;
    EXPECT_FALSE(Domain::AoPairShotCrossesMud(world, a, b));
}

TEST(BotDomain, ABarrierSplitsTheFloorIntoRegions)
{
    NavGraph g;
    g.Build(CorridorWithDoor());
    s32 count = 0;
    const std::vector<s32> regions = g.Regions(&count);
    const s32 nearSide = g.NodeAt(12, 100, false);
    const s32 farSide = g.NodeAt(387, 100, false);
    EXPECT_NE(regions[nearSide], regions[farSide]);
    EXPECT_EQ(regions[nearSide], regions[g.NodeAt(162, 100, false)]);
    EXPECT_GE(count, 2);
}

TEST(BotDomain, PlansLeverThenDoorThenExit)
{
    NavGraph g;
    g.Build(CorridorWithDoor());
    World world;
    Entity lever = MakeEntity(EntityKind::eLever, 1001, 50, 80, 124, 104);
    lever.mSwitch = 5;
    lever.mOp = 2;
    world.mEntities.push_back(lever);

    const Domain domain = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr);
    const Goap::Plan plan = Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}}, domain.mActions);
    ASSERT_TRUE(plan.mFound) << plan.mMiss << "\n" << domain.Text();
    ASSERT_GE(plan.mSteps.size(), 3u);
    EXPECT_EQ(domain.mSteps[domain.mActions[plan.mSteps.front()].mTag].mKind, StepKind::eUse);
    EXPECT_EQ(domain.mSteps[domain.mActions[plan.mSteps.back()].mTag].mKind, StepKind::eExit);
    for (std::size_t i = 1; i + 1 < plan.mSteps.size(); i++)
    {
        EXPECT_EQ(domain.mSteps[domain.mActions[plan.mSteps[i]].mTag].mKind, StepKind::eCross);
    }
}

TEST(BotDomain, TheWayDownKeptIsTheOneThatLandsClearOfADrillInAeSaveAll)
{
    // The Mines' path 4, back from the ring of 10001: of the fall from 2162,1400 into the pocket a drill goes along and the
    // hop to the ledge of 2062,1400, the hop. Here: down off the ledge of 650..850,880 onto the floor of 960, by a fall off
    // either end, under the drill along that floor at 625..900, or by the hop off the left end, which comes down short of it.
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(650, 880, 850, 880, 0));
    in.mLines.push_back(Line(0, 960, 1000, 960, 0));
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eDrill, 9, 625, 930, 900, 954));
    const auto under = [&](bool saves)
    {
        in.mSaves = saves;
        NavGraph g;
        g.Build(in);
        const Domain d = Domain::Build(g, world, g.NodeAt(662, 880, false), nullptr, false, saves);
        s32 kept = 0;
        s32 drilled = 0;
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.rfind("Cross ", 0) != 0 || a.mName.find(",880->") == std::string::npos)
            {
                continue;
            }
            const std::string to = a.mName.substr(a.mName.find("->") + 2);
            const s32 x = std::stoi(to.substr(0, to.find(',')));
            const s32 y = std::stoi(to.substr(to.find(',') + 1));
            kept++;
            drilled += world.SweepOver(x, y, false) ? 1 : 0;
        }
        EXPECT_GE(kept, 1) << g.Text();
        return drilled;
    };
    EXPECT_EQ(under(true), 0);
    // (the other runs as before: a fall)
    EXPECT_GE(under(false), 1);
}

TEST(BotDomain, ALiftRiddenBackToItsMoversStopOrWalkedOffThereIsThereInAeSaveAll)
{
    // The Mines' path 4: the lift of 161, its mover's switch 160 on, taken down from its stop for the ring of the Slig's
    // drills. The way out is onto that stop: with Mudokons to save (NavInput::mSaves), riding it back up brings it there
    // (Key::LiftAt, "Bring the lift"); in the other runs, as before, nothing does.
    NavInput in;
    in.mLines.push_back(Line(0, 100, 100, 100, 0));
    in.mLines.push_back(Line(0, 300, 100, 300, 0));
    NavFeature top = Feature(FeatureKind::eLiftStop, 100, 100, 176, 124);
    top.mSwitch = 160;
    in.mFeatures.push_back(top);
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 100, 300, 176, 324));
    World world;
    world.mSwitches[160] = 1;
    world.mLifts.push_back({104, 172, 300});
    const auto brings = [&](bool saves)
    {
        in.mSaves = saves;
        NavGraph g;
        g.Build(in);
        const Domain d = Domain::Build(g, world, g.NodeAt(12, 300, false), nullptr, false, saves);
        s32 found = 0;
        for (const Goap::Action& a : d.mActions)
        {
            const bool gives = std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::LiftAt(0), 1}) != a.mEffects.end();
            if (gives && a.mName.rfind("Bring the lift", 0) == 0)
            {
                found++;
            }
            // (and walked off it there, where that is a step of its own: it is there)
            if (a.mName.rfind("Cross walk 112,100->87,100", 0) == 0)
            {
                EXPECT_EQ(gives, saves) << a.mName;
            }
        }
        return found;
    };
    EXPECT_GE(brings(true), 1);
    EXPECT_EQ(brings(false), 0);
}

TEST(BotDomain, AnAoLiftIsWhereItWasLastRiddenToForTheMudokonsWayOntoItInSaveAll)
{
    // The Rupture Farms return's path 7: #5005 and #5006 to be led onto the lift's bottom stop at 1274 for the portal up at 814,
    // the plan "Bring the lift from 415,314 to 415,1274", then off it at the top, 390,314->365,314, and round to them from above:
    // the lift was at the top again, and led to the bottom stop they had no way on, "the Mudokon keeps wandering off", every try.
    // AO, saving them: the stop the lift is at is in the start (Key::LiftAt), a way off one of its stops puts it there and at none
    // of the others, and a way onto a stop from off it, his or a Mudokon's led to its portal, wants it there.
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mLiftsStay = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(300, 100, 400, 100, 0));
    in.mLines.push_back(Line(300, 300, 400, 300, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 400, 100, 476, 124));
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 400, 300, 476, 324));
    NavGraph g;
    g.Build(in);
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 1002, 330, 280, 354, 300));
    Entity portal = MakeEntity(EntityKind::eBirdPortal, 1003, 300, 80, 324, 104);
    portal.mRescuePortal = true;
    world.mEntities.push_back(portal);
    world.mLifts.push_back({404, 472, 300});
    const auto has = [](const std::vector<Goap::Fact>& facts, const Goap::Fact& f)
    {
        return std::find(facts.begin(), facts.end(), f) != facts.end();
    };
    const auto check = [&](bool saves)
    {
        in.mSaves = saves;
        NavGraph graph;
        graph.Build(in);
        const Domain d = Domain::Build(graph, world, graph.NodeAt(312, 300, false), nullptr, false, saves);
        EXPECT_EQ(d.mStart.Get(Key::LiftAt(1)), saves ? 1 : 0);
        EXPECT_EQ(d.mStart.Get(Key::LiftAt(0)), 0);
        s32 offTop = 0;
        s32 onto = 0;
        s32 rescues = 0;
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.rfind("Cross ", 0) == 0 && a.mName.find(",100->3") != std::string::npos)
            {
                offTop++;
                EXPECT_EQ(has(a.mEffects, {Key::LiftAt(1), 0}), saves) << a.mName;
                EXPECT_EQ(has(a.mEffects, {Key::LiftAt(0), 1}), saves) << a.mName;
            }
            if (a.mName.rfind("Cross ", 0) == 0 && a.mName.find(",300->4") != std::string::npos)
            {
                onto++;
                EXPECT_EQ(has(a.mPre, {Key::LiftAt(1), 1}), saves) << a.mName;
            }
            if (a.mName.rfind("Rescue Mudokon#1002 via BirdPortal#1003", 0) == 0)
            {
                rescues++;
                EXPECT_EQ(has(a.mPre, {Key::LiftAt(1), 1}), saves) << a.mName;
            }
        }
        EXPECT_GE(offTop, 1) << graph.Text();
        // (the walk onto the bottom stop, with the lift there, is no way between regions here, so no Cross action: the pre is only
        // checked where it is one, as at the Rupture Farms return's path 7, where the stops are a region of their own)
        (void) onto;
        EXPECT_GE(rescues, 1) << graph.Text();
        if (saves)
        {
            // (the lift at the bottom and he by it: saved from here, the lift still there)
            const Goap::Plan plan = Goap::Planner::Find(d.mStart, {{Key::Mud(1002), 1}}, d.mActions);
            EXPECT_TRUE(plan.mFound) << plan.mMiss;
            // (and gone up off the lift at the top first, none: nothing brings it back down for the Mudokon)
            Goap::State up = d.mStart;
            up.Set(Key::LiftAt(1), 0);
            up.Set(Key::LiftAt(0), 1);
            EXPECT_FALSE(Goap::Planner::Find(up, {{Key::Mud(1002), 1}}, d.mActions).mFound);
            // (and what the rescue wants of the lift is not kept from its own lead, which rides it: Bot::PlanLiftStops. Kept, the
            // lead had "no way the ones following him can come by" for #8007, the lift refused to it.)
            std::vector<s32> rescue;
            for (std::size_t i = 0; i < d.mActions.size(); i++)
            {
                if (d.mActions[i].mName.rfind("Rescue Mudokon#1002 via BirdPortal#1003", 0) == 0 && has(d.mActions[i].mPre, {Key::LiftAt(1), 1}))
                {
                    rescue.push_back(static_cast<s32>(i));
                    break;
                }
            }
            ASSERT_EQ(rescue.size(), 1u);
            EXPECT_TRUE(::Bot::Bot::PlanLiftStops(rescue, d.mActions, d, &graph, false, true).empty());
            const std::vector<s32> kept = ::Bot::Bot::PlanLiftStops(rescue, d.mActions, d, &graph, true, true);
            EXPECT_NE(std::find(kept.begin(), kept.end(), 1), kept.end());
        }
    };
    check(true);
    // (the other runs as before)
    check(false);
}

TEST(BotAoSaves, ALeadIsNoFallOffALiftsStop)
{
    // The Rupture Farms return's path 7: #3006 led down from the top, by the fall off the lift's stop of 694 to the portal's floor
    // of 814 under it: it stayed on the lift at 440,694, with no floor's end to be called down off. A lead's way has no fall off a
    // lift's stop (GoToTask::AoLeadFallOffLift); off a floor's end it may.
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mLiftsStay = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(300, 100, 400, 100, 0));
    in.mLines.push_back(Line(476, 220, 700, 220, 0));
    in.mLines.push_back(Line(300, 300, 400, 300, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 400, 100, 476, 124));
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 400, 300, 476, 324));
    NavGraph g;
    g.Build(in);
    s32 offLift = 0;
    for (const NavEdge& e : g.Edges())
    {
        const bool fromStop = g.Nodes()[e.mFrom].mLiftStop >= 0 && g.Nodes()[e.mTo].mLiftStop < 0;
        if (e.mKind == EdgeKind::eFall && fromStop)
        {
            offLift++;
            EXPECT_TRUE(::Bot::GoToTask::AoLeadFallOffLift(g, e));
        }
        else
        {
            EXPECT_FALSE(::Bot::GoToTask::AoLeadFallOffLift(g, e)) << EdgeKindName(e.mKind);
        }
    }
    EXPECT_GE(offLift, 1) << g.Text();
}

TEST(BotDomain, ABlindMudokonsLiftAbeBringsIsGotOntoWhereItsMoverBringsItInAeSaveAll)
{
    // The Mines' path 4: the lift of 161 brought down to 2020 for the blind Mudokon of 562, riding it from its stop at 1500,
    // where its mover's switch (160) brings it: Abe gets onto it there only with that on. With Mudokons to save the rescue
    // wants it on; before, it was planned without it and failed on "no route".
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(0, 100, 300, 100, 0));
    in.mLines.push_back(Line(0, 300, 300, 300, 0));
    NavFeature top = Feature(FeatureKind::eLiftStop, 300, 100, 375, 124);
    top.mSwitch = 160;
    top.mB = 161;
    in.mFeatures.push_back(top);
    NavFeature bottom = Feature(FeatureKind::eLiftStop, 300, 300, 375, 324);
    bottom.mB = 161;
    in.mFeatures.push_back(bottom);
    World world;
    world.mLifts.push_back({304, 372, 200});
    Entity blind = MakeEntity(EntityKind::eMudokon, 14005, 40, 280, 64, 300);
    blind.mBlind = true;
    world.mEntities.push_back(blind);
    Entity portal = MakeEntity(EntityKind::eBirdPortal, 7000, 40, 80, 64, 104);
    portal.mRescuePortal = true;
    world.mEntities.push_back(portal);
    const auto wants = [&](bool saves)
    {
        in.mSaves = saves;
        NavGraph g;
        g.Build(in);
        const Domain d = Domain::Build(g, world, g.NodeAt(212, 100, false), nullptr, false, saves);
        s32 found = 0;
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.rfind("Rescue Mudokon#14005", 0) == 0)
            {
                found = std::max(found, 1);
                if (std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Switch(160), 1}) != a.mPre.end())
                {
                    found = 2;
                }
            }
        }
        return found;
    };
    EXPECT_EQ(wants(true), 2);
    EXPECT_LT(wants(false), 2);
}

TEST(BotDomain, ALiftAwayIsCalledBackWithItsMoversLeverOnlyAsALastResortInAe)
{
    // Zulag 10 (Brewery path 10), the lift at 1962: its mover's switch on, the lift away (sent back up by a rewind), and its
    // lever by the stop. The walk onto the stop wants the lift brought back (Key::LiftAt); with World::mCallLifts that is
    // Abe pulling the lever until it comes (eLiftCall, LiftCallTask), and without it nothing gives it, as before.
    NavInput in;
    in.mLines.push_back(Line(0, 100, 300, 100, 0));
    NavFeature stop = Feature(FeatureKind::eLiftStop, 300, 100, 375, 124);
    stop.mSwitch = 74;
    in.mFeatures.push_back(stop);
    NavGraph g;
    g.Build(in);
    World world;
    Entity lever = MakeEntity(EntityKind::eLever, 14008, 100, 80, 176, 104);
    lever.mSwitch = 74;
    lever.mOp = 2;
    world.mEntities.push_back(lever);
    world.mSwitches[74] = 1;
    ASSERT_FALSE(world.LiftAtStop(300, 375, 100, false));
    const auto calls = [&g](const World& w)
    {
        const Domain d = Domain::Build(g, w, g.NodeAt(12, 100, false), nullptr);
        std::vector<const Goap::Action*> found;
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.rfind("Call the lift back", 0) == 0)
            {
                EXPECT_EQ(d.mSteps[a.mTag].mKind, StepKind::eLiftCall);
                EXPECT_EQ(d.mSteps[a.mTag].mEntity, 14008u);
                EXPECT_EQ(d.mSteps[a.mTag].mEdge, 0);
                EXPECT_NE(std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::LiftAt(0), 1}), a.mEffects.end());
                found.push_back(&a);
            }
        }
        return found.size();
    };
    EXPECT_EQ(calls(world), 0u) << "not without the last resort";
    world.mCallLifts = true;
    EXPECT_EQ(calls(world), 1u);
    // (not with the lift at the stop; and whichever way the switch is: which way the mover sends the lift for it is
    // LiftCallTask's to find out)
    world.mLifts.push_back({304, 371, 100});
    EXPECT_EQ(calls(world), 0u);
    world.mLifts.clear();
    world.mSwitches[74] = 0;
    EXPECT_EQ(calls(world), 1u);
    world.mCallLifts = false;
    EXPECT_EQ(calls(world), 0u);
    world.mCallLifts = true;
    // (nor in AO)
    world.mSwitches[74] = 1;
    in.mIsAe = false;
    g.Build(in);
    EXPECT_EQ(calls(world), 0u);
}

// AE, saving them, the Brewery's path 9 (Zulag 11): sick pairs on the floors beside a lift no one calls, the way on from the
// lowest. A rescue of one pair takes the lift down for good: 2 of 6 saved every run. The pairs above are each cured with a
// ring, ridden down and left there (eSickGather), and he rides back up for the next ring; then all are led on together
// (eSickGroup). Elsewhere: as before.
TEST(BotDomain, ZulagElevensSickPairsAreGatheredDownTheLiftFirst)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 100, 100, 0));
    in.mLines.push_back(Line(176, 300, 300, 300, 0));
    in.mLines.push_back(Line(176, 500, 400, 500, 0));
    in.mLines.push_back(Line(400, 600, 600, 600, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 100, 100, 176, 124));
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 100, 300, 176, 324));
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 100, 500, 176, 524));
    in.mIsAe = true;
    in.mSaves = true;
    in.mPath = 9;
    World world;
    world.mBrewery = true;
    world.mLifts.push_back({104, 172, 100});
    Entity giver = MakeEntity(EntityKind::eMudokon, 2, 50, 80, 74, 100);
    giver.mRingGiver = true;
    world.mEntities.push_back(giver);
    for (const std::array<s32, 3>& m : {std::array<s32, 3>{3, 200, 300}, {4, 225, 300}, {5, 200, 500}, {6, 225, 500}})
    {
        Entity mud = MakeEntity(EntityKind::eMudokon, static_cast<u32>(m[0]), m[1], m[2] - 20, m[1] + 24, m[2]);
        mud.mSick = true;
        world.mEntities.push_back(mud);
    }
    Entity portal = MakeEntity(EntityKind::eBirdPortal, 9, 560, 580, 584, 600);
    portal.mRescuePortal = true;
    world.mEntities.push_back(portal);
    const auto kinds = [&world](const NavInput& input, std::vector<StepKind>& plan)
    {
        NavGraph g;
        g.Build(input);
        const Domain d = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr, false, true);
        plan.clear();
        const Goap::Plan p = Goap::Planner::Find(d.mStart, {{Key::Mud(3), 1}}, d.mActions);
        for (const s32 k : p.mSteps)
        {
            plan.push_back(d.mSteps[d.mActions[static_cast<std::size_t>(k)].mTag].mKind);
        }
        s32 gathers = 0;
        for (const DomainStep& st : d.mSteps)
        {
            gathers += st.mKind == StepKind::eSickGather || st.mKind == StepKind::eSickGroup ? 1 : 0;
        }
        return std::make_pair(gathers, d.Text());
    };
    std::vector<StepKind> plan;
    const auto [gathers, text] = kinds(in, plan);
    EXPECT_EQ(gathers, 2) << text;
    EXPECT_NE(std::find(plan.begin(), plan.end(), StepKind::eSickGather), plan.end()) << text;
    ASSERT_FALSE(plan.empty()) << text;
    EXPECT_EQ(plan.back(), StepKind::eSickGroup) << text;
    // (and with one already led off the edge of the lift's bottom floor, as on the way on after a death: still together)
    world.mEntities[3].mX1 = 450;
    world.mEntities[3].mX2 = 474;
    world.mEntities[3].mY1 = 580;
    world.mEntities[3].mY2 = 600;
    std::vector<StepKind> partWay;
    const auto [gathersPartWay, textPartWay] = kinds(in, partWay);
    EXPECT_EQ(gathersPartWay, 2) << textPartWay;
    ASSERT_FALSE(partWay.empty()) << textPartWay;
    EXPECT_EQ(partWay.back(), StepKind::eSickGroup) << textPartWay;
    // (elsewhere, none)
    in.mPath = 10;
    EXPECT_EQ(kinds(in, plan).first, 0);
}

TEST(BotDomain, ZulagElevensLiftStaysWhereItWasRiddenTo)
{
    // AE, saving them, the Brewery's path 9 (Zulag 11): the walk onto the stop of a lift that is away wants the lift brought
    // there first (Key::LiftAt). Up by the door of 1962,1500 to 662,460 with the lift down at 1140, he was shut in up there
    // for good. Elsewhere in AE, as before: no such wait.
    NavInput in;
    in.mLines.push_back(Line(0, 100, 300, 100, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 300, 100, 375, 124));
    in.mIsAe = true;
    in.mSaves = true;
    in.mPath = 9;
    World world;
    world.mBrewery = true;
    world.mLifts.push_back({304, 371, 400});
    ASSERT_FALSE(world.LiftAtStop(300, 375, 100, false));
    const auto wants = [&world](const NavInput& input)
    {
        NavGraph g;
        g.Build(input);
        const Domain d = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr, false, true);
        s32 n = 0;
        for (const Goap::Action& a : d.mActions)
        {
            n += std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::LiftAt(0), 1}) != a.mPre.end() ? 1 : 0;
        }
        return n;
    };
    EXPECT_GT(wants(in), 0);
    // (its stops have a mover's switch, a mover that never sends it)
    in.mFeatures[0].mSwitch = 74;
    EXPECT_GT(wants(in), 0);
    in.mFeatures[0].mSwitch = 0;
    in.mPath = 10;
    EXPECT_EQ(wants(in), 0);
    in.mPath = 9;
    world.mBrewery = false;
    EXPECT_EQ(wants(in), 0);
    // (with the lift there: nothing to wait for)
    world.mBrewery = true;
    world.mLifts[0].mY = 100;
    EXPECT_EQ(wants(in), 0);
}

TEST(BotDomain, NoLeverNoPlanAndItSaysWhy)
{
    NavGraph g;
    g.Build(CorridorWithDoor());
    World world;
    const Domain domain = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr);
    const Goap::Plan plan = Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}}, domain.mActions);
    EXPECT_FALSE(plan.mFound);
    EXPECT_FALSE(plan.mMiss.empty());
}

TEST(BotDomain, ARescueOpensTheDoorItsSwitchIsOn)
{
    // The tutorial's trick: the door opens when the Mudokon is saved
    NavGraph g;
    g.Build(CorridorWithDoor());
    World world;
    Entity mud = MakeEntity(EntityKind::eMudokon, 1002, 100, 80, 124, 100);
    mud.mSwitch = 5;
    world.mEntities.push_back(mud);
    Entity portal = MakeEntity(EntityKind::eBirdPortal, 1003, 150, 80, 174, 104);
    portal.mRescuePortal = true;
    world.mEntities.push_back(portal);

    const Domain domain = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr);
    ASSERT_EQ(domain.mRescuable.size(), 1u);
    const Goap::Plan plan = Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}}, domain.mActions);
    ASSERT_TRUE(plan.mFound) << plan.mMiss;
    const DomainStep& first = domain.mSteps[domain.mActions[plan.mSteps.front()].mTag];
    EXPECT_EQ(first.mKind, StepKind::eRescue);
    EXPECT_EQ(first.mEntity, 1002u);
    EXPECT_EQ(first.mOther, 1003u);
}

// AE save_all: a drill at work between a Mudokon and its portal that an angry worker's wheel keeps going (the Mudomo
// vault's path 15, sw23): "sorry" to that one first
TEST(BotDomain, ADrillAnAngryWorkersWheelRunsWantsHimCalmBeforeARescuePastIt)
{
    NavInput in = CorridorWithDoor();
    in.mIsAe = true;
    in.mSaves = true;
    NavGraph g;
    g.Build(in);
    World world;
    Entity mud = MakeEntity(EntityKind::eMudokon, 1002, 100, 80, 124, 100);
    world.mEntities.push_back(mud);
    Entity portal = MakeEntity(EntityKind::eBirdPortal, 1003, 160, 80, 184, 104);
    portal.mRescuePortal = true;
    world.mEntities.push_back(portal);
    Entity drill = MakeEntity(EntityKind::eDrill, 1004, 125, 60, 165, 80);
    drill.mSwitch = 23;
    drill.mInputs[0] = 1;
    world.mEntities.push_back(drill);
    world.mSwitches[23] = 1;
    Entity wheel = MakeEntity(EntityKind::eWorkWheel, 1005, 25, 80, 49, 100);
    wheel.mSwitch = 23;
    world.mEntities.push_back(wheel);
    Entity angry = MakeEntity(EntityKind::eMudokon, 1006, 25, 80, 49, 100);
    angry.mInputs[3] = 1;
    world.mEntities.push_back(angry);
    const auto rescuePre = [&g](const World& w, bool saves)
    {
        const Domain d = Domain::Build(g, w, g.NodeAt(12, 100, false), nullptr, false, saves);
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.rfind("Rescue Mudokon#1002 via", 0) == 0)
            {
                return a.mPre;
            }
        }
        return std::vector<Goap::Fact>{};
    };
    const std::vector<Goap::Fact> pre = rescuePre(world, true);
    EXPECT_NE(std::find(pre.begin(), pre.end(), Goap::Fact{Key::Calm(1006), 1}), pre.end());
    // (not in `any`, nor with the drill stopped)
    const std::vector<Goap::Fact> any = rescuePre(world, false);
    EXPECT_EQ(std::find(any.begin(), any.end(), Goap::Fact{Key::Calm(1006), 1}), any.end());
    World off = world;
    off.mSwitches[23] = 0;
    const std::vector<Goap::Fact> stopped = rescuePre(off, true);
    EXPECT_EQ(std::find(stopped.begin(), stopped.end(), Goap::Fact{Key::Calm(1006), 1}), stopped.end());
}

TEST(BotDomain, AMudokonAlreadyGoneIsNotAGoalAgain)
{
    NavGraph g;
    g.Build(CorridorWithDoor());
    World world;
    Entity mud = MakeEntity(EntityKind::eMudokon, 1002, 100, 80, 124, 100);
    mud.mGone = true;
    world.mEntities.push_back(mud);
    const Domain domain = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr);
    EXPECT_TRUE(domain.mRescuable.empty());
    EXPECT_EQ(domain.mStart.Get(Key::Mud(1002)), 1);
}

TEST(BotDomain, SwitchLogicNeedsAllItsInputs)
{
    NavGraph g;
    g.Build(CorridorWithDoor());
    World world;
    Entity leverA = MakeEntity(EntityKind::eLever, 1, 25, 80, 99, 104);
    leverA.mSwitch = 10;
    Entity leverB = MakeEntity(EntityKind::eLever, 2, 100, 80, 174, 104);
    leverB.mSwitch = 11;
    Entity logic = MakeEntity(EntityKind::eSwitchLogic, 3, 0, 0, 10, 10);
    logic.mSwitch = 5;
    logic.mInputs[0] = 10;
    logic.mInputs[1] = 11;
    // The switch that is always on doesn't count as an input
    logic.mInputs[2] = 1;
    world.mEntities = {leverA, leverB, logic};
    const Domain domain = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr);
    const Goap::Plan plan = Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}}, domain.mActions);
    ASSERT_TRUE(plan.mFound) << plan.mMiss;
    s32 uses = 0;
    for (s32 step : plan.mSteps)
    {
        uses += domain.mSteps[domain.mActions[step].mTag].mKind == StepKind::eUse ? 1 : 0;
    }
    EXPECT_EQ(uses, 2);
}

TEST(BotDomain, WheelsTurnedTogetherNeedAMudokonEach)
{
    NavGraph g;
    g.Build(CorridorWithDoor());
    World world = TwoWheels();
    // Abe has one pair of hands
    Domain domain = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr);
    EXPECT_FALSE(Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}}, domain.mActions).mFound);

    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 4, 25, 80, 49, 100));
    domain = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr);
    const Goap::Plan plan = Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}}, domain.mActions);
    ASSERT_TRUE(plan.mFound) << plan.mMiss << "\n" << domain.Text();
    EXPECT_EQ(domain.mSteps[domain.mActions[plan.mSteps.front()].mTag].mKind, StepKind::eTogether);

    Team team;
    std::vector<Goap::Fact> pre;
    ASSERT_TRUE(Domain::PlanTogether(g, world, world.mEntities[2], team, pre));
    ASSERT_EQ(team.mMuds.size(), 1u);
    EXPECT_EQ(team.mMuds[0], 4u);
    EXPECT_EQ(team.mWheels.size(), 2u);
    // Abe's is the one the Mudokon gets to last
    EXPECT_EQ(team.mAbeWheel, 2u);
}

// A ring giver in the path is what cures a sick Mudokon, in whatever level the data has one (no level flag in it)
TEST(BotDomain, ASickMudokonWithARingGiverInItsPathIsNotLeftOutInAnyLevel)
{
    for (const bool brewery : {true, false})
    {
        World world;
        world.mBrewery = brewery;
        Entity sick = MakeEntity(EntityKind::eMudokon, 4, 25, 80, 49, 100);
        sick.mSick = true;
        EXPECT_TRUE(world.CantCure(sick));
        Entity giver = MakeEntity(EntityKind::eMudokon, 5, 125, 80, 149, 100);
        giver.mRingGiver = true;
        world.mEntities.push_back(giver);
        EXPECT_TRUE(world.RingGiverHere());
        EXPECT_FALSE(world.CantCure(sick));
        // Gone, it can't give the ring
        world.mEntities[0].mGone = true;
        EXPECT_TRUE(world.CantCure(sick));
        // With the power already, nothing is left out
        world.mHealing = true;
        EXPECT_FALSE(world.CantCure(sick));
    }
}

TEST(BotDomain, ASickMudokonWithNoRingGiverIsLeftOutInEveryLevelUntilAbeCanHeal)
{
    for (const bool brewery : {true, false})
    {
        World world;
        world.mBrewery = brewery;
        Entity sick = MakeEntity(EntityKind::eMudokon, 4, 25, 80, 49, 100);
        sick.mSick = true;
        EXPECT_FALSE(world.RingGiverHere());
        EXPECT_TRUE(world.CantCure(sick));
        world.mHealing = true;
        EXPECT_FALSE(world.CantCure(sick));
    }
}

// AE, saving them: three blind Mudokons over the Slogs' floor all listen and face their way before the follow me
TEST(BotTasks, ThreeBlindMudokonsAllListenAndFaceTheirWayBeforeTheFollowMe)
{
    std::vector<Entity> muds;
    for (u32 i = 0; i < 3; i++)
    {
        Entity m = MakeEntity(EntityKind::eMudokon, 10 + i, 25 + static_cast<s32>(i) * 30, 80, 49 + static_cast<s32>(i) * 30, 100);
        m.mState = 400;
        m.mLiveMoving = false;
        m.mLiveFacingLeft = false;
        muds.push_back(m);
    }
    const auto run = [&muds](s32 dir, bool& deaf, bool& ready)
    {
        std::vector<const Entity*> ptrs;
        for (const Entity& m : muds)
        {
            ptrs.push_back(&m);
        }
        deaf = false;
        ready = true;
        BlindEscortTask::ListenFacing(ptrs, dir, deaf, ready);
    };
    bool deaf = true;
    bool ready = false;
    run(1, deaf, ready);
    EXPECT_FALSE(deaf);
    EXPECT_TRUE(ready);
    // Facing the other way: not ready
    run(-1, deaf, ready);
    EXPECT_FALSE(deaf);
    EXPECT_FALSE(ready);
    // One walking
    muds[1].mLiveMoving = true;
    run(1, deaf, ready);
    EXPECT_FALSE(ready);
    muds[1].mLiveMoving = false;
    // One not listening yet: deaf, and not ready
    muds[2].mState = 300;
    run(1, deaf, ready);
    EXPECT_TRUE(deaf);
    EXPECT_FALSE(ready);
}

// AE save_all: a sick Mudokon hears nothing until a chant with the healing power cures it (Necrum's path 3 before the
// trials): it is no one of a wheel team and no rescue until he has that power, and the level counts it only then
TEST(BotDomain, ASickMudokonIsLeftOutUntilAbeCanHeal)
{
    NavInput in = CorridorWithDoor();
    in.mIsAe = true;
    in.mSaves = true;
    NavGraph g;
    g.Build(in);
    World world = TwoWheels();
    Entity mud = MakeEntity(EntityKind::eMudokon, 4, 25, 80, 49, 100);
    mud.mSick = true;
    world.mEntities.push_back(mud);
    Entity portal = MakeEntity(EntityKind::eBirdPortal, 6, 60, 80, 84, 100);
    portal.mRescuePortal = true;
    world.mEntities.push_back(portal);
    const auto rescues = [](const Domain& domain)
    {
        bool found = false;
        for (const DomainStep& step : domain.mSteps)
        {
            found = found || (step.mKind == StepKind::eRescue && step.mEntity == 4u);
        }
        return found;
    };

    Domain domain = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr, false, true);
    EXPECT_FALSE(Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}}, domain.mActions).mFound) << domain.Text();
    EXPECT_FALSE(rescues(domain)) << domain.Text();
    Team team;
    std::vector<Goap::Fact> pre;
    EXPECT_FALSE(Domain::PlanTogether(g, world, world.mEntities[2], team, pre));
    SideTrip trip = Domain::WeighSideTrip(g, world, g.NodeAt(12, 100, false), nullptr);
    EXPECT_EQ(trip.mThere, 0);
    // Nor wheels that stay on, where the logic wants them all on within 60 frames (a multi switch controller sets
    // them back): he can't turn both in time alone (Necrum's path 3)
    {
        World onTime = world;
        onTime.mEntities[0].mHoldOnly = false;
        onTime.mEntities[1].mHoldOnly = false;
        onTime.mEntities[2].mState = 60;
        const Domain alone = Domain::Build(g, onTime, g.NodeAt(12, 100, false), nullptr, false, true);
        EXPECT_FALSE(Goap::Planner::Find(alone.mStart, {{Key::kExited, 1}}, alone.mActions).mFound) << alone.Text();
        // (given as long as he likes, one after the other will do)
        onTime.mEntities[2].mState = 0;
        const Domain slow = Domain::Build(g, onTime, g.NodeAt(12, 100, false), nullptr, false, true);
        EXPECT_TRUE(Goap::Planner::Find(slow.mStart, {{Key::kExited, 1}}, slow.mActions).mFound) << slow.Text();
    }

    // With the power: as any other
    world.mHealing = true;
    domain = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr, false, true);
    const Goap::Plan plan = Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}}, domain.mActions);
    ASSERT_TRUE(plan.mFound) << plan.mMiss << "\n" << domain.Text();
    EXPECT_TRUE(rescues(domain)) << domain.Text();
    EXPECT_TRUE(Domain::PlanTogether(g, world, world.mEntities[2], team, pre));
    trip = Domain::WeighSideTrip(g, world, g.NodeAt(12, 100, false), nullptr);
    EXPECT_EQ(trip.mThere, 1);
    EXPECT_EQ(trip.mRescuable, 1);

    // Cured, the power used up by that chant: as any other
    world.mHealing = false;
    world.mEntities[3].mLive = true;
    world.mEntities[3].mLiveX = 37;
    world.mEntities[3].mLiveY = 100;
    world.mEntities[3].mMood = MudMood::eNormal;
    EXPECT_TRUE(Domain::PlanTogether(g, world, world.mEntities[2], team, pre));
    // (still sick as seen: not)
    world.mEntities[3].mMood = MudMood::eSick;
    EXPECT_FALSE(Domain::PlanTogether(g, world, world.mEntities[2], team, pre));
    world.mEntities[3].mLive = false;

    // Not saving them (the any ending): as it was, sick or not
    in.mSaves = false;
    g.Build(in);
    EXPECT_TRUE(Domain::PlanTogether(g, world, world.mEntities[2], team, pre));

    // The level's count of a path's Mudokons, without the sick ones
    LevelGraph level;
    PathSummary path;
    path.mPath = 3;
    path.mMudokons = 7;
    path.mSick = 5;
    level.Build(0, {path});
    EXPECT_EQ(level.Mudokons(3), 7);
    EXPECT_EQ(level.Mudokons(3, false), 2);
}

// AE: wheels on a floor Abe can't get to, with Mudokons on the floor over it behind an electric wall, dropped onto
// theirs through a trap door his lever opens (the Mines' path 7)
TEST(BotDomain, WheelsOnAFloorHeCantGetToAreWorkedFromUnderItWithMudokonsDroppedOntoIt)
{
    NavInput in;
    // His floor, the wheels' floor 80 over it, and the Mudokons' 80 over that, with the trap door at 100..150
    in.mLines.push_back(Line(0, 240, 370, 240, 0));
    in.mLines.push_back(Line(100, 160, 300, 160, 0));
    in.mLines.push_back(Line(0, 80, 100, 80, 0));
    in.mLines.push_back(Line(150, 80, 360, 80, 0));
    NavFeature trap = Feature(FeatureKind::eTrapDoor, 100, 80, 150, 100);
    trap.mSwitch = 7;
    trap.mStartClosed = true;
    in.mFeatures.push_back(trap);
    NavFeature wall = Feature(FeatureKind::eBarrier, 200, 60, 224, 84);
    wall.mSwitch = 7;
    wall.mStartClosed = true;
    in.mFeatures.push_back(wall);
    NavGraph g;
    g.Build(in);
    World world;
    Entity lever = MakeEntity(EntityKind::eLever, 1, 25, 220, 99, 240);
    lever.mSwitch = 7;
    Entity wheelA = MakeEntity(EntityKind::eWorkWheel, 2, 200, 140, 224, 160);
    wheelA.mSwitch = 10;
    Entity wheelB = MakeEntity(EntityKind::eWorkWheel, 3, 250, 140, 274, 160);
    wheelB.mSwitch = 11;
    Entity logic = MakeEntity(EntityKind::eSwitchLogic, 4, 0, 0, 10, 10);
    logic.mSwitch = 5;
    logic.mInputs[0] = 10;
    logic.mInputs[1] = 11;
    world.mEntities = {lever, wheelA, wheelB, logic};
    for (u32 i = 0; i < 3; i++)
    {
        world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 10 + i, 250 + 30 * static_cast<s32>(i), 60, 274 + 30 * static_cast<s32>(i), 80));
    }
    const s32 abe = g.NodeAt(37, 240, false);

    Team team;
    std::vector<Goap::Fact> pre;
    ASSERT_TRUE(Domain::PlanFromBelow(g, world, world.mEntities[3], abe, team, pre));
    EXPECT_TRUE(team.mBelow);
    EXPECT_EQ(team.mAbeWheel, 0u);
    EXPECT_EQ(team.mLever, 1u);
    EXPECT_EQ(team.mBarrier, 1);
    ASSERT_GE(team.mDrop, 0);
    EXPECT_EQ(g.Nodes()[g.Edges()[team.mDrop].mTo].mY, 160);
    EXPECT_EQ(g.Nodes()[team.mLead].mY, 240);
    // The last of them first: each comes down onto the one before it at the wheel there, and a hello is answered by
    // the one first in the game's list
    ASSERT_EQ(team.mMuds.size(), 2u);
    EXPECT_EQ(team.mMuds[0], 12u);
    EXPECT_EQ(team.mMuds[1], 11u);

    // Planned when saving Mudokons, and not otherwise. Nor in AO.
    const auto together = [&](const Domain& domain)
    {
        bool found = false;
        for (const Goap::Action& a : domain.mActions)
        {
            found = found || (domain.mSteps[a.mTag].mKind == StepKind::eTogether && a.mName.find("under their floor") != std::string::npos);
        }
        return found;
    };
    EXPECT_TRUE(together(Domain::Build(g, world, abe, nullptr, false, true)));
    EXPECT_FALSE(together(Domain::Build(g, world, abe, nullptr, false, false)));
    NavInput ao = in;
    ao.mIsAe = false;
    NavGraph gao;
    gao.Build(ao);
    EXPECT_FALSE(Domain::PlanFromBelow(gao, world, world.mEntities[3], gao.NodeAt(37, 240, false), team, pre));

    // Once one is on the wheels' floor, by the portal there: chanted for from his floor under it
    Entity portal = MakeEntity(EntityKind::eBirdPortal, 20, 276, 140, 300, 160);
    portal.mRescuePortal = true;
    world.mEntities.push_back(portal);
    Entity& down = world.mEntities[4];
    down.mLive = true;
    down.mLiveX = 212;
    down.mLiveY = 160;
    const Domain domain = Domain::Build(g, world, abe, nullptr, false, true);
    bool chant = false;
    for (const Goap::Action& a : domain.mActions)
    {
        const DomainStep& step = domain.mSteps[a.mTag];
        if (step.mKind == StepKind::eRescue && step.mEntity == 10u && step.mEdge >= 0)
        {
            chant = true;
            EXPECT_EQ(g.Nodes()[step.mEdge].mY, 240);
            // (it leaves its wheel: what the wheels hold goes back)
            bool leaves = false;
            for (const Goap::Fact& f : a.mEffects)
            {
                leaves = leaves || (f.mKey == Key::Switch(5) && f.mValue == 0);
            }
            EXPECT_TRUE(leaves);
        }
    }
    EXPECT_TRUE(chant) << domain.Text();

    // With a slam door on his floor that the wheels hold open: chanted for from under the wheels, the side he gets out
    // by once it shuts again, not from the other side (the Mines' path 7: 1287,980, not 1137,980)
    NavInput doored = in;
    NavFeature slam = Feature(FeatureKind::eBarrier, 120, 200, 130, 240);
    slam.mSwitch = 5;
    slam.mStartClosed = true;
    doored.mFeatures.push_back(slam);
    NavGraph gd;
    gd.Build(doored);
    const Domain shut = Domain::Build(gd, world, gd.NodeAt(37, 240, false), nullptr, false, true);
    bool under = false;
    for (const Goap::Action& a : shut.mActions)
    {
        const DomainStep& step = shut.mSteps[a.mTag];
        if (step.mKind == StepKind::eRescue && step.mEntity == 10u && step.mEdge >= 0)
        {
            EXPECT_GT(gd.Nodes()[step.mEdge].mX, 130) << a.mName;
            under = under || gd.Nodes()[step.mEdge].mX > 130;
        }
    }
    EXPECT_TRUE(under) << shut.Text();
}

TEST(BotDomain, AMudokonAtAWheelAlreadyHasIt)
{
    NavGraph g;
    g.Build(CorridorWithDoor());
    World world = TwoWheels();
    // One stands at the first wheel: the other wheel is Abe's, and nobody has to be brought
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 4, 100, 80, 124, 100));
    Team team;
    std::vector<Goap::Fact> pre;
    ASSERT_TRUE(Domain::PlanTogether(g, world, world.mEntities[2], team, pre));
    ASSERT_EQ(team.mMuds.size(), 1u);
    EXPECT_EQ(team.mMuds[0], 4u);
    ASSERT_EQ(team.mFree.size(), 1u);
    EXPECT_EQ(team.mFree[0], 2u);
    EXPECT_EQ(team.mAbeWheel, 2u);
    ASSERT_EQ(pre.size(), 1u);
    EXPECT_EQ(pre[0], (Goap::Fact{Key::Mud(4), 0}));

    // One at that place on a floor far below is at no wheel, and has no way up
    world.mEntities.back().mY1 = 280;
    world.mEntities.back().mY2 = 300;
    EXPECT_FALSE(Domain::PlanTogether(g, world, world.mEntities[2], team, pre));
    // And one that is gone turns nothing
    world.mEntities.back().mY1 = 80;
    world.mEntities.back().mY2 = 100;
    world.mEntities.back().mGone = true;
    EXPECT_FALSE(Domain::PlanTogether(g, world, world.mEntities[2], team, pre));
}

TEST(BotDomain, ABlindMudokonWithNoWayToTheWheelsIsOneOfTheTeamFromWhereItIsLedDown)
{
    // The Mines' path 4, Secret 7: Secret 6's blind Mudokons have no way to the wheels as they stand, and walk to them
    // from their portal's floor once led down there (Key::LedDown)
    NavGraph g;
    g.Build(CorridorWithDoor());
    World world = TwoWheels();
    Entity blind = MakeEntity(EntityKind::eMudokon, 4, 25, 280, 49, 300);
    blind.mBlind = true;
    world.mEntities.push_back(blind);
    Team team;
    std::vector<Goap::Fact> pre;
    EXPECT_FALSE(Domain::PlanTogether(g, world, world.mEntities[2], team, pre));
    std::map<u32, s32> ledDown{{4u, g.NodeAt(37, 100, false)}};
    ASSERT_TRUE(Domain::PlanTogether(g, world, world.mEntities[2], team, pre, &ledDown));
    ASSERT_EQ(team.mMuds.size(), 1u);
    EXPECT_EQ(team.mMuds[0], 4u);
    EXPECT_NE(std::find(pre.begin(), pre.end(), Goap::Fact{Key::LedDown(4), 1}), pre.end());
    EXPECT_EQ(team.mAbeWheel, 2u);
    // (a sighted one is not led down: it follows from where it is, or not at all)
    world.mEntities.back().mBlind = false;
    EXPECT_FALSE(Domain::PlanTogether(g, world, world.mEntities[2], team, pre, &ledDown));

    // The first wheel of the logic up on a ledge it can't walk to (Secret 7's top wheel at 3287,880): to the other, and
    // the one up there is Abe's
    NavInput in = CorridorWithDoor();
    in.mLines.push_back(Line(100, 40, 130, 40, 0));
    g.Build(in);
    world.mEntities.back().mBlind = true;
    world.mEntities[0].mY1 = 20;
    world.mEntities[0].mY2 = 44;
    ledDown = {{4u, g.NodeAt(37, 100, false)}};
    ASSERT_TRUE(Domain::PlanTogether(g, world, world.mEntities[2], team, pre, &ledDown));
    EXPECT_EQ(team.mAbeWheel, 1u);

    // Once down there, the same without the led-down map (WorkTogetherTask plans it so): in AE save_all only
    world.mEntities.back().mX1 = 25;
    world.mEntities.back().mX2 = 49;
    world.mEntities.back().mY1 = 80;
    world.mEntities.back().mY2 = 100;
    EXPECT_FALSE(Domain::PlanTogether(g, world, world.mEntities[2], team, pre));
    in.mIsAe = true;
    in.mSaves = true;
    g.Build(in);
    ASSERT_TRUE(Domain::PlanTogether(g, world, world.mEntities[2], team, pre));
    ASSERT_EQ(team.mMuds.size(), 1u);
    EXPECT_EQ(team.mMuds[0], 4u);
    EXPECT_EQ(team.mAbeWheel, 1u);
}

TEST(BotDomain, MudokonsForTheWheelsComeUpByLift)
{
    NavGraph g;
    g.Build(WheelsOverALift());
    World world;
    Entity wheelA = MakeEntity(EntityKind::eWorkWheel, 1, 100, 80, 124, 104);
    wheelA.mSwitch = 10;
    Entity wheelB = MakeEntity(EntityKind::eWorkWheel, 2, 500, 80, 524, 104);
    wheelB.mSwitch = 11;
    Entity wheelC = MakeEntity(EntityKind::eWorkWheel, 5, 150, 80, 174, 104);
    wheelC.mSwitch = 12;
    Entity logic = MakeEntity(EntityKind::eSwitchLogic, 3, 0, 0, 10, 10);
    logic.mSwitch = 5;
    logic.mInputs[0] = 10;
    logic.mInputs[1] = 11;
    logic.mInputs[2] = 12;
    world.mEntities = {wheelA, wheelB, logic, wheelC};
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 6, 150, 80, 174, 100));
    Team team;
    std::vector<Goap::Fact> pre;
    // Two wheels without a Mudokon and one pair of hands
    EXPECT_FALSE(Domain::PlanTogether(g, world, world.mEntities[2], team, pre));

    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 4, 25, 280, 49, 300));
    ASSERT_TRUE(Domain::PlanTogether(g, world, world.mEntities[2], team, pre));
    // The one at its wheel, then the one brought
    ASSERT_EQ(team.mMuds.size(), 2u);
    EXPECT_EQ(team.mMuds[0], 6u);
    EXPECT_EQ(team.mMuds[1], 4u);
    EXPECT_EQ(team.mWheels.size(), 3u);
    ASSERT_EQ(team.mFree.size(), 2u);
    EXPECT_EQ(team.mFree[0], 1u);
    EXPECT_EQ(team.mFree[1], 2u);
    // It comes onto the wheels' floor off the lift, and Abe's wheel is the one further from there
    EXPECT_GT(team.mFromX, 300);
    EXPECT_LT(team.mFromX, 375);
    EXPECT_EQ(team.mAbeWheel, 1u);
    // The wall between it and the lift has to be open
    EXPECT_NE(std::find(pre.begin(), pre.end(), Goap::Fact{Key::Switch(7), 1}), pre.end());
    EXPECT_NE(std::find(pre.begin(), pre.end(), Goap::Fact{Key::Mud(4), 0}), pre.end());
    EXPECT_NE(std::find(pre.begin(), pre.end(), Goap::Fact{Key::Mud(6), 0}), pre.end());

    // Without the one at its wheel: three wheels, and only two pairs of hands
    world.mEntities[4].mGone = true;
    EXPECT_FALSE(Domain::PlanTogether(g, world, world.mEntities[2], team, pre));
}

TEST(BotDomain, AMudokonBehindTheDoorCannotHelpOpenIt)
{
    NavGraph g;
    g.Build(CorridorWithDoor());
    World world = TwoWheels();
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 4, 300, 80, 324, 100));
    const Domain domain = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr);
    // It would have to come through the door the wheels open
    EXPECT_FALSE(Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}}, domain.mActions).mFound);
}

TEST(BotDomain, KillsOnlyWhenAskedAndNotWhatTheWayOutNeeds)
{
    NavGraph g;
    g.Build(CorridorWithDoor());
    World world;
    Entity needed = MakeEntity(EntityKind::eMudokon, 1002, 100, 80, 124, 100);
    needed.mSwitch = 5;
    world.mEntities.push_back(needed);
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 1004, 25, 80, 49, 100));
    Entity portal = MakeEntity(EntityKind::eBirdPortal, 1003, 150, 80, 174, 104);
    portal.mRescuePortal = true;
    world.mEntities.push_back(portal);

    const Domain peaceful = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr);
    EXPECT_FALSE(Goap::Planner::Find(peaceful.mStart, {{Key::Mud(1004), 2}}, peaceful.mActions).mFound);

    const Domain domain = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr, true);
    // The one that is only in the way: killed, and the way out is still there
    Goap::Plan kill = Goap::Planner::Find(domain.mStart, {{Key::Mud(1004), 2}}, domain.mActions);
    ASSERT_TRUE(kill.mFound) << kill.mMiss;
    EXPECT_EQ(domain.mSteps[domain.mActions[kill.mSteps.back()].mTag].mKind, StepKind::eKill);
    EXPECT_TRUE(Goap::Planner::Find(Goap::Planner::Apply(domain.mStart, kill, domain.mActions), {{Key::kExited, 1}}, domain.mActions).mFound);
    // The one whose rescue opens the door: it can be killed, and then there's no way out
    kill = Goap::Planner::Find(domain.mStart, {{Key::Mud(1002), 2}}, domain.mActions);
    ASSERT_TRUE(kill.mFound) << kill.mMiss;
    EXPECT_FALSE(Goap::Planner::Find(Goap::Planner::Apply(domain.mStart, kill, domain.mActions), {{Key::kExited, 1}}, domain.mActions).mFound);
}

TEST(BotDomain, OnlySwitchesSomethingWaitsForAreWorthTrying)
{
    NavGraph g;
    g.Build(CorridorWithDoor());
    World world;
    Entity opens = MakeEntity(EntityKind::eLever, 1, 25, 80, 99, 104);
    opens.mSwitch = 5;
    opens.mOp = 2;
    // Nothing in the path is on switch 66: a trap, for all the bot knows
    Entity trap = MakeEntity(EntityKind::eLever, 2, 100, 80, 174, 104);
    trap.mSwitch = 66;
    trap.mOp = 2;
    world.mEntities = {opens, trap};
    const Domain domain = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr);
    const std::vector<Goap::Fact> worth = domain.Reachable();
    ASSERT_EQ(worth.size(), 1u);
    EXPECT_EQ(worth[0].mKey, Key::Switch(5));
    EXPECT_EQ(worth[0].mValue, 1);
}

TEST(BotDomain, ALevelLoaderIsAnExitThatNeedsItsSwitch)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    NavFeature loader = Feature(FeatureKind::eLevelLoader, 300, 0, 324, 24);
    loader.mSwitch = 9;
    loader.mDestPath = 2;
    in.mFeatures.push_back(loader);
    NavGraph g;
    g.Build(in);
    ASSERT_EQ(g.Exits().size(), 1u);
    EXPECT_LT(g.Exits()[0].mNode, 0);

    World world;
    Domain domain = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr);
    EXPECT_FALSE(Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}}, domain.mActions).mFound);
    Entity lever = MakeEntity(EntityKind::eLever, 1, 25, 80, 99, 104);
    lever.mSwitch = 9;
    world.mEntities.push_back(lever);
    domain = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr);
    const Goap::Plan plan = Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}}, domain.mActions);
    ASSERT_TRUE(plan.mFound) << plan.mMiss;
    EXPECT_EQ(plan.mSteps.size(), 2u);
}

TEST(BotNavGraph, AFallIntoAWellComesOutWhereTheWellThrows)
{
    // A floor that ends over a deep shaft, a well at the bottom under its end, and a ledge the well throws to:
    // it aims at a point in the air just short of the ledge
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(0, 100, 200, 100, 0));
    in.mLines.push_back(Line(100, 900, 300, 900, 0));
    in.mLines.push_back(Line(450, 840, 600, 840, 0));
    NavFeature well = Feature(FeatureKind::eWellLocal, 250, 880, 274, 900);
    well.mC = 425;
    well.mD = 760;
    in.mFeatures.push_back(well);
    NavGraph g;
    g.Build(in);

    const s32 top = g.NodeAt(187, 100, false);
    const s32 ledge = g.NodeAt(462, 840, false);
    const s32 bottom = g.NodeAt(262, 900, false);
    ASSERT_GE(top, 0);
    ASSERT_GE(ledge, 0);
    ASSERT_GE(bottom, 0);
    // The fall would kill, but for the well
    EXPECT_TRUE(HasEdge(g, top, ledge, EdgeKind::eFall));
    // And used from beside it, the well goes to the same place
    EXPECT_TRUE(HasEdge(g, bottom, ledge, EdgeKind::eWell));
}

TEST(BotTasks, ASlogTrapNeedsWallsAndTheirLeverOnTheFloor)
{
    NavInput in;
    in.mLines.push_back(Line(0, 500, 1000, 500, 0));
    NavFeature wall = Feature(FeatureKind::eBarrier, 425, 500, 449, 524);
    wall.mSwitch = 35;
    in.mFeatures.push_back(wall);
    wall.mX1 = 475;
    wall.mX2 = 499;
    in.mFeatures.push_back(wall);
    NavGraph g;
    g.Build(in);
    World world;
    Entity lever = MakeEntity(EntityKind::eLever, 5, 275, 480, 351, 504);
    lever.mSwitch = 35;
    world.mEntities.push_back(lever);

    SlogTrapTask::Setup setup;
    ASSERT_TRUE(SlogTrapTask::Find(g, world, 500, false, setup));
    EXPECT_EQ(setup.mLever, 5u);
    EXPECT_EQ(setup.mX1, 425);
    EXPECT_EQ(setup.mX2, 499);
    EXPECT_EQ(setup.mLeverSide, -1);
    // Not from another floor, and not with a lever for something else
    EXPECT_FALSE(SlogTrapTask::Find(g, world, 380, false, setup));
    world.mEntities[0].mSwitch = 36;
    EXPECT_FALSE(SlogTrapTask::Find(g, world, 500, false, setup));

    // A Slog on the floor above isn't coming; one dropping from it is, and one asleep never
    SlogAt slog;
    slog.mX = 600;
    slog.mY = 380;
    world.mSlogs.push_back(slog);
    EXPECT_TRUE(SlogTrapTask::AnyAwake(world));
    EXPECT_FALSE(SlogTrapTask::Coming(world, 500));
    world.mSlogs[0].mY = 440;
    EXPECT_TRUE(SlogTrapTask::Coming(world, 500));
    world.mSlogs[0].mAsleep = true;
    EXPECT_FALSE(SlogTrapTask::Coming(world, 500));
    EXPECT_FALSE(SlogTrapTask::AnyAwake(world));
}

TEST(BotTasks, QuietLastsUntilTheSligTurnsAtTheEndOfItsBeat)
{
    std::vector<SligAt> sligs(1);
    sligs[0].mX = 600;
    sligs[0].mY = 399;
    sligs[0].mFacingLeft = true;
    std::vector<SligBeat> beats = {{400, false, 300, 900}};

    // The Mudokon is at 800, Abe's screen is 750 to 1125: the Slig is off it, walking away to 300
    EXPECT_EQ(World::QuietFrames(sligs, beats, 800, 400, false, 750, 1125), 150);
    // Still on the screen it would turn to a sound
    EXPECT_EQ(World::QuietFrames(sligs, beats, 800, 400, false, 375, 1125), 0);
    // Facing that way it shoots at what the Mudokon says
    sligs[0].mFacingLeft = false;
    EXPECT_EQ(World::QuietFrames(sligs, beats, 800, 400, false, 750, 1125), 0);
    // A beat not seen yet can't be counted on
    sligs[0].mFacingLeft = true;
    beats[0].mMinX = 590;
    beats[0].mMaxX = 610;
    EXPECT_EQ(World::QuietFrames(sligs, beats, 800, 400, false, 750, 1125), 0);
    // Another floor, a sleeping Slig, no Slig: all the quiet in the world
    EXPECT_GT(World::QuietFrames(sligs, beats, 800, 520, false, 750, 1125), 10000);
    sligs[0].mAsleep = true;
    EXPECT_GT(World::QuietFrames(sligs, beats, 800, 400, false, 750, 1125), 10000);
    EXPECT_GT(World::QuietFrames({}, beats, 800, 400, false, 750, 1125), 10000);
}

TEST(BotTasks, AUxbUnderAHopIsFoundWhileItIsOn)
{
    World world;
    UxbAt uxb;
    uxb.mX = 1713;
    uxb.mY = 1400;
    world.mUxbs.push_back(uxb);

    // Either way over it
    EXPECT_NE(DisarmTask::Under(world, 1762, 1687, 1400, false), nullptr);
    EXPECT_NE(DisarmTask::Under(world, 1687, 1762, 1400, false), nullptr);
    // A hop beside it, one on another floor, and one over it once it is off
    EXPECT_EQ(DisarmTask::Under(world, 1687, 1612, 1400, false), nullptr);
    EXPECT_EQ(DisarmTask::Under(world, 1762, 1687, 1500, false), nullptr);
    world.mUxbs[0].mOff = true;
    EXPECT_EQ(DisarmTask::Under(world, 1762, 1687, 1400, false), nullptr);
}

TEST(BotTasks, AUxbOnAWayIsTheOneItsHopGoesOver)
{
    // A floor with a UXB in the middle of it: the walk over it waits for it to be off, the hop goes over it on
    // (Mines path 1: Mudokon#8005 led west past the UXBs at 1663 and 1713, which they can't hop, so they are
    // turned off for them first)
    NavInput in;
    in.mLines.push_back(Line(0, 100, 800, 100, 0));
    NavFeature bomb = Feature(FeatureKind::eHazard, 400, 80, 424, 104);
    bomb.mSwitch = World::HazardSwitch(6003);
    in.mFeatures.push_back(bomb);
    NavGraph g;
    g.Build(in);
    const auto unconditioned = [&g](const NavEdge& e) -> s32
    {
        s32 sw = 0;
        s32 value = 0;
        return g.Condition(e, &sw, &value) ? -1 : e.mCost;
    };
    std::vector<s32> way;
    ASSERT_TRUE(g.FindPath(g.NodeAt(312, 100, false), g.NodeAt(512, 100, false), unconditioned, way)) << g.Text();

    World world;
    UxbAt uxb;
    uxb.mX = 412;
    uxb.mY = 100;
    world.mUxbs.push_back(uxb);
    const UxbAt* on = DisarmTask::OnWay(world, g, way);
    ASSERT_NE(on, nullptr);
    EXPECT_EQ(on->mX, 412);

    // Once it is off, or on a way that doesn't go over it, none
    world.mUxbs[0].mOff = true;
    EXPECT_EQ(DisarmTask::OnWay(world, g, way), nullptr);
    world.mUxbs[0].mOff = false;
    std::vector<s32> before;
    ASSERT_TRUE(g.FindPath(g.NodeAt(112, 100, false), g.NodeAt(312, 100, false), unconditioned, before));
    EXPECT_EQ(DisarmTask::OnWay(world, g, before), nullptr);
    EXPECT_EQ(DisarmTask::OnWay(world, g, {}), nullptr);
}

TEST(BotTasks, ASligWatchesItsOwnFloorWhenAwake)
{
    World world;
    SligAt slig;
    slig.mX = 500;
    slig.mY = 399;
    world.mSligs.push_back(slig);

    NavInput in;
    in.mLines.push_back(Line(0, 400, 1500, 400, 0));
    NavGraph nav;
    nav.Build(in);

    // On its floor, a screen away or less
    EXPECT_NE(ClearSligTask::Watcher(nav, world, 300, 400, false), nullptr);
    // The floor below, the far end of the floor, the other scale
    EXPECT_EQ(ClearSligTask::Watcher(nav, world, 300, 500, false), nullptr);
    EXPECT_EQ(ClearSligTask::Watcher(nav, world, 1200, 400, false), nullptr);
    EXPECT_EQ(ClearSligTask::Watcher(nav, world, 300, 400, true), nullptr);

    // Nor with a wall between it and the thing: it sees nothing through that
    NavInput walled = in;
    walled.mLines.push_back(Line(400, 340, 400, 400, 1));
    NavGraph walledNav;
    walledNav.Build(walled);
    EXPECT_EQ(ClearSligTask::Watcher(walledNav, world, 300, 400, false), nullptr);

    world.mSligs[0].mAsleep = true;
    EXPECT_EQ(ClearSligTask::Watcher(nav, world, 300, 400, false), nullptr);
}

// AO, saving them: a Slig asleep by a lift stop that wakes it, with no orb on its screen, is one for a grenade from its own
// screen (asleep, it sees nothing). RuptureFarms' path 15: Slig#7004 asleep at 9781,313 by the lift's top stop; with Slig#4009
// spent on Slig#13005, nothing had it dead for the ride back up after #5004, and #4002 was lost. One asleep with no lift stop by
// it is not (sneaked by): grenades for those lost four in RuptureFarms' path 16.
TEST(BotGrenadeTargets, AnAoSligAsleepIsOneForAGrenadeWhenSavingThem)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    // (thrown from another floor than its own: the floor he stands on up to the Slig's, as the top floor of 9456..9756 and the
    // Slig's of 9756..9831 there)
    in.mLines.push_back(Line(240, 313, 540, 313, 0));
    in.mLines.push_back(Line(540, 313, 640, 313, 0));
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eRockSack, 13003, 250, 280, 274, 313));
    world.mEntities.back().mInputs[1] = 2;
    Entity slig = MakeEntity(EntityKind::eSlig, 7004, 580, 290, 604, 313);
    slig.mState = 1;
    slig.mInputs[2] = 9;
    world.mEntities.push_back(slig);
    // no lift stop by it: left asleep
    EXPECT_TRUE(Domain::GrenadeTargets(in, world).empty());
    // a lift stop by it, out of its wake reach: the same
    NavInput farStop = in;
    farStop.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 250, 313, 326, 337));
    world.mEntities.back().mInputs[2] = 2;
    EXPECT_TRUE(Domain::GrenadeTargets(farStop, world).empty());
    world.mEntities.back().mInputs[2] = 9;
    // the lift stop of 470..546 by it, 84 off: its stopping wakes it
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 470, 313, 546, 337));
    const std::vector<Domain::GrenadeTarget> targets = Domain::GrenadeTargets(in, world);
    ASSERT_EQ(targets.size(), 1u);
    EXPECT_EQ(targets[0].mSlig, 7004u);
    EXPECT_FALSE(targets[0].mShots.empty());
    // (not outside a run that saves them, as before)
    NavInput any = in;
    any.mSaves = false;
    EXPECT_TRUE(Domain::GrenadeTargets(any, world).empty());
}

// AO: on the screen of a Slig asleep, the lead onto a lift goes on at a sneak and with no word (a word anywhere on its screen
// wakes it, Slig::Brain_Sleeping). RuptureFarms' path 15: the lift of 9670..9744 by Slig#7004 asleep at 9781,313, the
// "follow me again" from the lift's far end woke it, and #5004 and #4002 were given up.
TEST(BotTasks, AnAoSligAsleepOnTheScreenKeepsTheLeadQuiet)
{
    NavInput in;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(9456, 313, 9831, 313, 0));
    NavGraph nav;
    nav.Build(in);
    World world;
    SligAt slig;
    slig.mX = 9781;
    slig.mY = 313;
    slig.mAsleep = true;
    world.mSligs.push_back(slig);
    EXPECT_TRUE(GoToTask::AoSleeperOnScreen(nav, world, 9706, 313));
    // (not from another screen)
    EXPECT_FALSE(GoToTask::AoSleeperOnScreen(nav, world, 8657, 316));
    // (nor once it is awake, or taken over)
    world.mSligs[0].mAsleep = false;
    EXPECT_FALSE(GoToTask::AoSleeperOnScreen(nav, world, 9706, 313));
    world.mSligs[0].mAsleep = true;
    world.mSligs[0].mPossessed = true;
    EXPECT_FALSE(GoToTask::AoSleeperOnScreen(nav, world, 9706, 313));
}

TEST(BotTasks, AsASligWalksUpTurnsAndShoots)
{
    World world;
    SligAt me;
    me.mX = 500;
    me.mY = 400;
    me.mPossessed = true;
    world.mSligs.push_back(me);
    SligAt other;
    other.mX = 1100;
    other.mY = 399;
    world.mSligs.push_back(other);
    Entity mud = MakeEntity(EntityKind::eMudokon, 7, 300, 380, 324, 400);
    mud.mLive = true;
    mud.mLiveX = 312;
    mud.mLiveY = 400;

    // The other Slig first: too far to hit, so towards it
    s32 x = 0;
    ASSERT_TRUE(ClearSligTask::Target(world, me, &mud, x));
    EXPECT_EQ(x, 1100);
    EXPECT_EQ(ClearSligTask::AsSlig(me, &x), static_cast<u32>(Btn::eRight));
    // In range and facing it: shoot
    me.mX = 950;
    EXPECT_EQ(ClearSligTask::AsSlig(me, &x), static_cast<u32>(Btn::eThrow));
    // In range with its back to it: turn
    me.mFacingLeft = true;
    EXPECT_EQ(ClearSligTask::AsSlig(me, &x), static_cast<u32>(Btn::eRight));

    // With that one dead, the Mudokon that is to die; and no Mudokon when it isn't
    world.mSligs.pop_back();
    ASSERT_TRUE(ClearSligTask::Target(world, me, &mud, x));
    EXPECT_EQ(x, 312);
    EXPECT_FALSE(ClearSligTask::Target(world, me, nullptr, x));
    // One on another floor is out of its line of fire
    mud.mLiveY = 500;
    EXPECT_FALSE(ClearSligTask::Target(world, me, &mud, x));
    EXPECT_EQ(ClearSligTask::AsSlig(me, nullptr), 0u);
}

TEST(BotTasks, ZulagFoursSligNeverShootsAlongTheFloorThroughAStandingMudokon)
{
    // Zulag 4's Slogs (z18/runs/pd2): Slig at 2112,719, the Mudokon at 2087, standing (top 665) or ducked (top 706)
    World world;
    SligAt me;
    me.mX = 2112;
    me.mY = 719;
    me.mPossessed = true;
    Entity mud = MakeEntity(EntityKind::eMudokon, 8008, 2075, 670, 2099, 719);
    mud.mLive = true;
    mud.mLiveX = 2087;
    mud.mLiveY = 719;
    mud.mLiveTop = 665;
    world.mEntities.push_back(mud);

    // Standing, on the side shot at: in the way, even with the Slog nearer than it
    EXPECT_FALSE(SligCallTask::SligShotClearOfMudokons(world, me, 2000, 237));
    EXPECT_FALSE(SligCallTask::SligShotClearOfMudokons(world, me, 2100, 237));
    // The other way is clear
    EXPECT_TRUE(SligCallTask::SligShotClearOfMudokons(world, me, 2160, 138));
    // Ducked, under the bullet; crouching up again, still under it
    world.mEntities[0].mLiveTop = 706;
    EXPECT_TRUE(SligCallTask::SligShotClearOfMudokons(world, me, 2000, 237));
    world.mEntities[0].mLiveTop = 701;
    EXPECT_FALSE(SligCallTask::SligShotClearOfMudokons(world, me, 2000, 237));
    // Off the screen, a bullet doesn't get to it
    world.mEntities[0].mLiveTop = 665;
    EXPECT_TRUE(SligCallTask::SligShotClearOfMudokons(world, me, 2000, 20));
    // One on another floor, or gone, is not in the way
    world.mEntities[0].mLiveTop = 665;
    world.mEntities[0].mLiveY = 620;
    EXPECT_TRUE(SligCallTask::SligShotClearOfMudokons(world, me, 2000, 237));
    world.mEntities[0].mLiveY = 719;
    world.mEntities[0].mGone = true;
    EXPECT_TRUE(SligCallTask::SligShotClearOfMudokons(world, me, 2000, 237));
}

// The Brewery's path 15, Secret 27: where the Slig the Glukkon has along is known, only that one is its Slig, and only while it is
// the nearest of its screen ("Hey" is heard by the nearest alone); unknown, the nearest
TEST(BotTasks, AGlukkonsOwnSligIsTheOneItHasAlongWhileNearest)
{
    NavInput in;
    in.mLines.push_back(Line(1125, 460, 1875, 460, 0));
    NavGraph nav;
    nav.Build(in);
    World world;
    GlukkonAt me;
    me.mX = 1437;
    me.mY = 460;
    me.mPossessed = true;
    SligAt own;
    own.mX = 1400;
    own.mY = 459;
    SligAt beat;
    beat.mX = 1262;
    beat.mY = 459;
    world.mSligs = {own, beat};
    GlukkonOrders orders;
    ASSERT_NE(VoiceLockTask::OrderedSlig(nav, world, me, orders), nullptr);
    EXPECT_EQ(VoiceLockTask::OrderedSlig(nav, world, me, orders)->mX, 1400);
    orders.mFollowX = 1410;
    ASSERT_NE(VoiceLockTask::OrderedSlig(nav, world, me, orders), nullptr);
    EXPECT_EQ(VoiceLockTask::OrderedSlig(nav, world, me, orders)->mX, 1400);
    // (its own gone off behind, the one of the beat nearer: none, not the stranger)
    world.mSligs[0].mX = 1700;
    orders.mFollowX = 1700;
    EXPECT_EQ(VoiceLockTask::OrderedSlig(nav, world, me, orders), nullptr);
    orders.mFollowX = -1;
    ASSERT_NE(VoiceLockTask::OrderedSlig(nav, world, me, orders), nullptr);
    EXPECT_EQ(VoiceLockTask::OrderedSlig(nav, world, me, orders)->mX, 1262);
}

TEST(BotTasks, ZulagFourteensGlukkonHasItsSligShootTheOneChosen)
{
    // Zulag 14's floor 1400 (camera 1125..1500): the Glukkon and its Slig at 1212, the floor's Sligs at 1150 and 1290,
    // a Mudokon scrubbing at 1312 behind the one on the right. The one on the left chosen (no Mudokon ahead of it),
    // the last of the floor's would be shot in its place, and the shots go on to the Mudokon.
    NavInput in;
    in.mLines.push_back(Line(750, 1400, 1500, 1400, 0));
    NavGraph nav;
    nav.Build(in);
    World world;
    GlukkonAt me;
    me.mX = 1212;
    me.mY = 1400;
    me.mPossessed = true;
    SligAt with;
    with.mX = 1212;
    with.mY = 1400;
    SligAt left;
    left.mX = 1150;
    left.mY = 1399;
    SligAt right;
    right.mX = 1290;
    right.mY = 1399;
    world.mSligs = {with, left, right};
    const SligAt* w = &world.mSligs[0];

    // Any: the last of them, the one with the Mudokon behind it
    ASSERT_NE(VoiceLockTask::SligToShoot(nav, world, me, w, nullptr), nullptr);
    EXPECT_EQ(VoiceLockTask::SligToShoot(nav, world, me, w, nullptr)->mX, 1290);
    // Told which: that one
    ASSERT_NE(VoiceLockTask::SligToShoot(nav, world, me, w, &world.mSligs[1]), nullptr);
    EXPECT_EQ(VoiceLockTask::SligToShoot(nav, world, me, w, &world.mSligs[1])->mX, 1150);
    // Never its own Slig, nor one taken over, asleep, off its screen or by it
    EXPECT_EQ(VoiceLockTask::SligToShoot(nav, world, me, w, w), nullptr);
    world.mSligs[1].mAsleep = true;
    EXPECT_EQ(VoiceLockTask::SligToShoot(nav, world, me, w, &world.mSligs[1]), nullptr);
    world.mSligs[1].mAsleep = false;
    world.mSligs[1].mX = 1100;
    EXPECT_EQ(VoiceLockTask::SligToShoot(nav, world, me, w, &world.mSligs[1]), nullptr);
    world.mSligs[1].mX = 1225;
    EXPECT_EQ(VoiceLockTask::SligToShoot(nav, world, me, w, &world.mSligs[1]), nullptr);
    // No Slig with it: none
    EXPECT_EQ(VoiceLockTask::SligToShoot(nav, world, me, nullptr, nullptr), nullptr);
}

TEST(BotTasks, ZulagFourteensGlukkonStandsShortOfTheMudokonForTheSligs)
{
    // Floor 1400, its lock to the right: Mudokon#15003 scrubbing at 1312 on the screen of 1125..1500, the floor's Slig at 1362
    NavInput in;
    in.mLines.push_back(Line(750, 1400, 1500, 1400, 0));
    NavGraph nav;
    nav.Build(in);
    World world;
    Entity mud = MakeEntity(EntityKind::eMudokon, 15003, 1300, 1380, 1324, 1404);
    mud.mLive = true;
    mud.mLiveX = 1312;
    mud.mLiveY = 1399;
    world.mEntities.push_back(mud);
    SligAt enemy;
    enemy.mX = 1362;
    enemy.mY = 1399;
    world.mSligs = {enemy};
    GlukkonAt me;
    me.mY = 1400;
    me.mPossessed = true;
    SligAt with;
    with.mY = 1400;

    // Just onto the screen: no room behind its Slig yet, and none shot from there
    me.mX = 1162;
    with.mX = 1140;
    EXPECT_FALSE(VoiceLockTask::Zulag14Stands(nav, world, me, with, 1));
    EXPECT_TRUE(VoiceLockTask::Zulag14HoldsFire(nav, world, me, with, 1));
    // The screen before, its Mudokons behind it: shoots as before
    me.mX = 1043;
    with.mX = 1020;
    EXPECT_FALSE(VoiceLockTask::Zulag14HoldsFire(nav, world, me, with, 1));
    // Room behind it, the Mudokon ahead: stands
    me.mX = 1237;
    with.mX = 1215;
    EXPECT_TRUE(VoiceLockTask::Zulag14Stands(nav, world, me, with, 1));
    EXPECT_FALSE(VoiceLockTask::Zulag14HoldsFire(nav, world, me, with, 1));
    // Its Slig still coming up behind it: it stands, and holds its fire until the Slig has the room
    me.mX = 1262;
    with.mX = 1205;
    EXPECT_TRUE(VoiceLockTask::Zulag14Stands(nav, world, me, with, 1));
    EXPECT_TRUE(VoiceLockTask::Zulag14HoldsFire(nav, world, me, with, 1));
    // Too near the Mudokon
    me.mX = 1287;
    with.mX = 1262;
    EXPECT_FALSE(VoiceLockTask::Zulag14Stands(nav, world, me, with, 1));
    // A Mudokon behind its Slig on the screen
    me.mX = 1237;
    with.mX = 1215;
    Entity other = MakeEntity(EntityKind::eMudokon, 15004, 1138, 1380, 1162, 1404);
    world.mEntities.push_back(other);
    EXPECT_FALSE(VoiceLockTask::Zulag14Stands(nav, world, me, with, 1));
    // ... but one on the screen before it is no matter (the shots stop at the edge)
    world.mEntities[1] = MakeEntity(EntityKind::eMudokon, 15004, 900, 1380, 924, 1404);
    EXPECT_TRUE(VoiceLockTask::Zulag14Stands(nav, world, me, with, 1));
    // The floor's Slig by the Mudokon at 1312: no shots while it is (p4/runs/r6_s4); at 1362, clear of it
    world.mSligs[0].mX = 1312;
    EXPECT_TRUE(VoiceLockTask::Zulag14SligByMudokon(nav, world, me, with));
    world.mSligs[0].mX = 1362;
    EXPECT_FALSE(VoiceLockTask::Zulag14SligByMudokon(nav, world, me, with));
    // ... and its own Slig by one is no matter
    world.mSligs.push_back(with);
    world.mSligs[1].mX = 1300;
    EXPECT_FALSE(VoiceLockTask::Zulag14SligByMudokon(nav, world, me, world.mSligs[1]));
    world.mSligs.pop_back();
    // No Sligs of its floor left: walks on
    world.mSligs.clear();
    EXPECT_FALSE(VoiceLockTask::Zulag14Stands(nav, world, me, with, 1));
    world.mSligs = {enemy};
    world.mSligs[0].mY = 1499;
    EXPECT_FALSE(VoiceLockTask::Zulag14Stands(nav, world, me, with, 1));
}

TEST(BotTasks, AnAoSligsShotTakesAMudokonBetweenItAndItsTargetDuckedOrNot)
{
    // RuptureFarms' path 16: Slig#7011 at 6434,313, Slig#7012 at 6734, Mudokon#7006 scrubbing at 6685,321
    World world;
    SligAt me;
    me.mX = 6434;
    me.mY = 313;
    me.mPossessed = true;
    Entity mud = MakeEntity(EntityKind::eMudokon, 7006, 6673, 297, 6697, 321);
    mud.mLive = true;
    mud.mLiveX = 6685;
    mud.mLiveY = 321;
    mud.mLiveTop = 318;
    world.mEntities.push_back(mud);
    EXPECT_TRUE(ClearSligTask::AoMudInLine(world, me, 6734, 0));
    // the target come nearer than it on its beat, or the other way, or it the one to die: clear
    EXPECT_FALSE(ClearSligTask::AoMudInLine(world, me, 6584, 0));
    EXPECT_FALSE(ClearSligTask::AoMudInLine(world, me, 6200, 0));
    EXPECT_FALSE(ClearSligTask::AoMudInLine(world, me, 6734, 7006));
    // on another floor: clear
    world.mEntities[0].mLiveY = 420;
    EXPECT_FALSE(ClearSligTask::AoMudInLine(world, me, 6734, 0));
}

TEST(BotTasks, ASligShootsOverAMudokonThatHasDucked)
{
    World world;
    SligAt me;
    me.mX = 500;
    me.mY = 400;
    me.mPossessed = true;
    Entity mud = MakeEntity(EntityKind::eMudokon, 7, 600, 380, 624, 400);
    mud.mLive = true;
    mud.mLiveX = 612;
    mud.mLiveY = 400;
    mud.mLiveTop = 345;
    world.mEntities.push_back(mud);

    // Standing between the Slig and what it shoots at, it would take the bullet
    EXPECT_FALSE(ClearSligTask::LevelShotClear(world, me, 800, 0));
    // Not when it is the one to shoot, behind the target, or on the other side
    EXPECT_TRUE(ClearSligTask::LevelShotClear(world, me, 800, 7));
    EXPECT_TRUE(ClearSligTask::LevelShotClear(world, me, 560, 0));
    EXPECT_TRUE(ClearSligTask::LevelShotClear(world, me, 200, 0));
    // Ducked, it is under the gun
    world.mEntities[0].mLiveTop = 398;
    EXPECT_TRUE(ClearSligTask::LevelShotClear(world, me, 800, 0));
}

// AO: the bullet flies at some 19 over the Slig's feet and takes the nearest Mudokon meeting the band 15 over to 5 under that,
// from the Slig's own x on (Bullet::ShootObject). A Mudokon ducked (top some 10 over its feet) is under it, one crouched scrubbing
// (some 32) is in it; one ducked at top 300 by a Slig at 314 was shot (the Rupture Farms return's path 16). Judged from where the target and the Mudokon are now, and where the target will be as the shot goes off.
TEST(BotTasks, AoASligShootsOverAMudokonThatHasDuckedNotOneCrouched)
{
    World world;
    SligAt me;
    me.mX = 5685;
    me.mY = 316;
    me.mPossessed = true;
    me.mFacingLeft = true;
    Entity mud = MakeEntity(EntityKind::eMudokon, 4004, 5573, 296, 5597, 320);
    mud.mLive = true;
    mud.mLiveX = 5585;
    mud.mLiveY = 316;
    mud.mLiveTop = 284;
    world.mEntities.push_back(mud);
    // crouched scrubbing: in the band
    EXPECT_FALSE(ClearSligTask::AoLevelShotClear(world, me, 5560, 0, 5560));
    // ducked: under it (AE's band, by a gun 12 over the feet, has it in it)
    world.mEntities[0].mLiveTop = 304;
    EXPECT_TRUE(ClearSligTask::AoLevelShotClear(world, me, 5560, 0, 5560));
    EXPECT_FALSE(ClearSligTask::LevelShotClear(world, me, 5560, 0));
    // not as low as that: the band's foot is some 14 over the Slig's
    world.mEntities[0].mLiveTop = 302;
    EXPECT_FALSE(ClearSligTask::AoLevelShotClear(world, me, 5560, 0, 5560));
    // the one to die, or the other way: clear
    world.mEntities[0].mLiveTop = 284;
    EXPECT_TRUE(ClearSligTask::AoLevelShotClear(world, me, 5560, 4004, 5560));
    EXPECT_TRUE(ClearSligTask::AoLevelShotClear(world, me, 5900, 0, 5900));
    // one stood at the Slig's own place is taken too, not once it has ducked
    world.mEntities[0].mLiveTop = 304;
    Entity at = MakeEntity(EntityKind::eMudokon, 4005, 5674, 296, 5698, 320);
    at.mLive = true;
    at.mLiveX = 5686;
    at.mLiveY = 316;
    at.mLiveTop = 258;
    world.mEntities.push_back(at);
    EXPECT_FALSE(ClearSligTask::AoLevelShotClear(world, me, 5560, 0, 5560));
    world.mEntities[1].mLiveTop = 305;
    EXPECT_TRUE(ClearSligTask::AoLevelShotClear(world, me, 5560, 0, 5560));
}

// AO: a target that walks past a crouched Mudokon in the line of the shot. Nearer than it by more than a cell, the shot takes the
// target; once (or by the time the shot goes off) it is past the Mudokon, the shot would take the Mudokon. The Stock Yards' path
// 2: the Slig taken over at 5710 fired at a target walking 5612..5657 by #8011 crouched at 5635, dead.
TEST(BotTasks, AoAShotAtATargetWalkingPastAMudokonIsHeldWhileItIsInTheBand)
{
    World world;
    SligAt me;
    me.mX = 5450;
    me.mY = 795;
    me.mPossessed = true;
    me.mFacingLeft = false;
    Entity mud = MakeEntity(EntityKind::eMudokon, 8011, 5624, 775, 5648, 799);
    mud.mLive = true;
    mud.mLiveX = 5636;
    mud.mLiveY = 795;
    mud.mLiveTop = 764;
    world.mEntities.push_back(mud);
    // the target well short of it, standing: the shot takes the target
    EXPECT_TRUE(ClearSligTask::AoLevelShotClear(world, me, 5560, 0, 5560));
    // walking on toward it: where it is now is short of it, where it is when the shot goes off is not
    EXPECT_FALSE(ClearSligTask::AoLevelShotClear(world, me, 5600, 0, 5628));
    // walked past it
    EXPECT_FALSE(ClearSligTask::AoLevelShotClear(world, me, 5657, 0, 5657));
    // walked past it with the Mudokon ducked: under the shot
    world.mEntities[0].mLiveTop = 782;
    EXPECT_TRUE(ClearSligTask::AoLevelShotClear(world, me, 5657, 0, 5680));
    // and the other way, coming at the Slig past it: held till it is a cell nearer than the Mudokon
    world.mEntities[0].mLiveTop = 764;
    EXPECT_FALSE(ClearSligTask::AoLevelShotClear(world, me, 5657, 0, 5640));
    EXPECT_FALSE(ClearSligTask::AoLevelShotClear(world, me, 5620, 0, 5600));
    EXPECT_TRUE(ClearSligTask::AoLevelShotClear(world, me, 5600, 0, 5580));
}

// AO, saving them: the Slig taken over stops on #4005 stood scrubbing at 5686 (the Rupture Farms return's path 15), which hardly
// ever ducks: it walks on past it toward its target first, and stays where it is for one crouched
TEST(BotTasks, AoASligWalksOnPastAMudokonStoodInTheLineOfItsShot)
{
    World world;
    SligAt me;
    me.mX = 5685;
    me.mY = 316;
    me.mPossessed = true;
    me.mFacingLeft = true;
    Entity stood = MakeEntity(EntityKind::eMudokon, 4005, 5674, 296, 5698, 320);
    stood.mLive = true;
    stood.mLiveX = 5686;
    stood.mLiveY = 316;
    stood.mLiveTop = 258;
    world.mEntities.push_back(stood);
    Entity crouched = MakeEntity(EntityKind::eMudokon, 4004, 5573, 296, 5597, 320);
    crouched.mLive = true;
    crouched.mLiveX = 5585;
    crouched.mLiveY = 316;
    crouched.mLiveTop = 284;
    world.mEntities.push_back(crouched);
    // past the stood one, a cell on
    EXPECT_EQ(ClearSligTask::AoStandPastMud(world, me, 5560, 0), 5656);
    // the stood one ducked, or crouched: nothing to walk past
    world.mEntities[0].mLiveTop = 304;
    EXPECT_EQ(ClearSligTask::AoStandPastMud(world, me, 5560, 0), 5685);
    world.mEntities[0].mLiveTop = 258;
    // past another Slig of its floor on the way all the same
    SligAt other;
    other.mX = 5670;
    other.mY = 316;
    world.mSligs.push_back(other);
    EXPECT_EQ(ClearSligTask::AoStandPastMud(world, me, 5560, 0), 5656);
    world.mSligs.clear();
    // nor with the target too near for it
    EXPECT_EQ(ClearSligTask::AoStandPastMud(world, me, 5640, 0), 5685);
    // the other way: the one at its own place is in that line too
    EXPECT_EQ(ClearSligTask::AoStandPastMud(world, me, 5900, 0), 5716);
    // and with it gone, nothing in the line (the crouched one is the other side)
    world.mEntities[0].mGone = true;
    EXPECT_EQ(ClearSligTask::AoStandPastMud(world, me, 5900, 0), 5685);
}

TEST(BotTasks, AShotFromBehindTakesWhatIsNearest)
{
    World world;
    SligAt me;
    me.mX = 3137;
    me.mY = 1361;
    me.mHalf = true;
    me.mPossessed = true;
    Entity mud = MakeEntity(EntityKind::eMudokon, 7, 3150, 1380, 3174, 1400);
    mud.mLive = true;
    mud.mLiveX = 3162;
    mud.mLiveY = 1400;
    world.mEntities.push_back(mud);

    // The Slig in front is nearer than the Mudokon and stays so
    EXPECT_TRUE(ClearSligTask::BehindShotClear(world, me, 3137, 3137));
    // Walking off towards the Mudokon, it won't be by the time the shot goes off
    EXPECT_FALSE(ClearSligTask::BehindShotClear(world, me, 3140, 3160));
    // Too far to the side to be hit at all
    EXPECT_FALSE(ClearSligTask::BehindShotClear(world, me, 3037, 3037));
    // Right behind the Mudokon it is the Mudokon that gets it
    me.mX = 3162;
    EXPECT_FALSE(ClearSligTask::BehindShotClear(world, me, 3170, 3170));
}

TEST(BotTasks, ATeleporterLeadsToAFloorNotSeenYet)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 300, 100, 0));
    in.mLines.push_back(Line(400, 200, 700, 200, 0));
    NavGraph g;
    g.Build(in);
    World world;
    Entity a = MakeEntity(EntityKind::eTeleporter, 1, 100, 80, 124, 100);
    a.mCamera = 1;
    a.mInputs[0] = 2;
    a.mInputs[1] = 10;
    a.mInputs[2] = 11;
    world.mEntities.push_back(a);
    Entity b = MakeEntity(EntityKind::eTeleporter, 2, 500, 180, 524, 200);
    b.mCamera = 2;
    b.mInputs[0] = 1;
    b.mInputs[1] = 11;
    b.mInputs[2] = 10;
    world.mEntities.push_back(b);
    const s32 first = g.Nodes()[g.NodeAt(112, 100, false)].mLine;
    const s32 second = g.Nodes()[g.NodeAt(512, 200, false)].mLine;

    const Entity* dest = nullptr;
    const Entity* tele = ClearSligTask::NextTeleporter(g, world, 0, 300, 100, false, {first}, &dest);
    ASSERT_NE(tele, nullptr);
    EXPECT_EQ(tele->mId, 1u);
    ASSERT_NE(dest, nullptr);
    EXPECT_EQ(dest->mId, 2u);
    // Not back to where it has been, and not one that is off its floor
    EXPECT_EQ(ClearSligTask::NextTeleporter(g, world, 400, 700, 200, false, {first, second}, nullptr), nullptr);
    EXPECT_EQ(ClearSligTask::NextTeleporter(g, world, 150, 300, 100, false, {first}, nullptr), nullptr);
}

// The Mines' path 1: the Slig of 812,1140 taken where it woke, its floor's teleporter, and the Slig of 3012..3287 under the
// orb by #33006
TEST(BotTasks, ASligTakenWhereItWokeIsSentRoundToOneThatKeepsAMudokonForGood)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 300, 100, 0));
    in.mLines.push_back(Line(400, 200, 700, 200, 0));
    in.mLines.push_back(Line(760, 200, 1490, 200, 0));
    in.mLines.push_back(Line(0, 230, 300, 230, 0));
    NavGraph g;
    g.Build(in);
    World world;
    Entity a = MakeEntity(EntityKind::eTeleporter, 1, 100, 80, 124, 100);
    a.mCamera = 1;
    a.mInputs[0] = 2;
    a.mInputs[1] = 10;
    a.mInputs[2] = 11;
    world.mEntities.push_back(a);
    Entity b = MakeEntity(EntityKind::eTeleporter, 2, 500, 180, 524, 200);
    b.mCamera = 2;
    b.mInputs[0] = 1;
    b.mInputs[1] = 11;
    b.mInputs[2] = 10;
    world.mEntities.push_back(b);
    Entity keeper = MakeEntity(EntityKind::eSlig, 3, 1200, 180, 1224, 200);
    keeper.mBeatMin = 1140;
    keeper.mBeatMax = 1460;
    world.mEntities.push_back(keeper);
    world.mEntities.push_back(MakeEntity(EntityKind::eSecurityOrb, 4, 1300, 120, 1324, 144));
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 5, 1250, 180, 1274, 200));
    SligAt me;
    me.mX = 212;
    me.mY = 100;
    me.mPossessed = true;
    me.mId = 6;

    EXPECT_TRUE(ClearSligTask::RaidFromHere(g, world, me));
    // Not from a floor with no teleporter on it
    SligAt below = me;
    below.mY = 230;
    EXPECT_FALSE(ClearSligTask::RaidFromHere(g, world, below));
    // Nor for one whose beat goes off its screen (it is waited out), one with no orb by it (it is chanted at), one
    // asleep, or one with no Mudokon left on its floor
    world.mEntities[2].mBeatMin = 900;
    EXPECT_FALSE(ClearSligTask::RaidFromHere(g, world, me));
    world.mEntities[2].mBeatMin = 1140;
    world.mEntities[3].mGone = true;
    EXPECT_FALSE(ClearSligTask::RaidFromHere(g, world, me));
    world.mEntities[3].mGone = false;
    world.mEntities[2].mState = 1;
    EXPECT_FALSE(ClearSligTask::RaidFromHere(g, world, me));
    world.mEntities[2].mState = 0;
    world.mEntities[4].mGone = true;
    EXPECT_FALSE(ClearSligTask::RaidFromHere(g, world, me));
}

// The Mines' path 1: #33001 by the lever of 115 that Abe can pull too, and the wired Mudokons of the wheels of 110
TEST(BotDomain, AMudokonIsWantedAsItIsOnlyForWhatCantBeHadWithoutIt)
{
    const u32 here = Key::kRegion;
    const Goap::Fact saved{Key::Mud(7), 1};
    std::vector<Goap::Action> actions;
    actions.push_back({"Rescue", {{here, 1}, {Key::Mud(7), 0}}, {saved}, 400});
    actions.push_back({"Have it work the lever", {{here, 1}, {Key::Mud(7), 0}, {Key::Switch(115), 0}}, {{Key::Switch(115), 1}}, 100});
    Goap::State start;
    start.Set(here, 1);
    EXPECT_TRUE(Domain::WantedAsItIs(start, saved, actions, false));
    EXPECT_TRUE(Domain::WantedAsItIs(start, saved, actions, true));
    // Abe can pull it as well: no use of it, once that is looked at
    actions.push_back({"Use the lever", {{here, 1}, {Key::Switch(115), 0}}, {{Key::Switch(115), 1}}, 100});
    EXPECT_TRUE(Domain::WantedAsItIs(start, saved, actions, false));
    EXPECT_FALSE(Domain::WantedAsItIs(start, saved, actions, true));
    // Nothing wants it as it is
    actions.erase(actions.begin() + 1);
    EXPECT_FALSE(Domain::WantedAsItIs(start, saved, actions, false));
}

// FeeCo's path 5, the last time: the blind #2006 at the wheels of sw159, which the way out doesn't need
TEST(BotDomain, FeecoBlindMudokonIsNotLeftForASwitchTheWayOutDoesntNeed)
{
    const u32 here = Key::kRegion;
    const Goap::Fact saved{Key::Mud(2006), 1};
    std::vector<Goap::Action> actions;
    actions.push_back({"Rescue Mudokon#2006", {{here, 6}, {Key::Mud(2006), 0}}, {saved, {Key::Switch(154), 1}}, 400});
    actions.push_back({"Work together SwitchLogic#7006 sw159", {{here, 6}, {Key::Mud(2006), 0}, {Key::Mud(2007), 0}}, {{Key::Switch(159), 1}}, 600});
    actions.push_back({"Exit to path 10", {{here, 6}, {Key::Switch(151), 1}}, {{Key::kExited, 1}}, 200});
    actions.push_back({"Use WorkWheel#3000 sw151 on", {{here, 6}, {Key::Switch(151), 0}}, {{Key::Switch(151), 1}}, 150});
    Goap::State start;
    start.Set(here, 6);
    EXPECT_TRUE(Domain::WantedAsItIs(start, saved, actions, true));
    EXPECT_FALSE(Domain::WantedAsItIs(start, saved, actions, true, nullptr, true));
    // The only way out through what the wheels open: it is left for that still
    actions.erase(actions.begin() + 2);
    actions.push_back({"Exit to path 16", {{here, 6}, {Key::Switch(159), 1}}, {{Key::kExited, 1}}, 200});
    EXPECT_TRUE(Domain::WantedAsItIs(start, saved, actions, true, nullptr, true));
    // The way out from where he is, but not from the portal's floor the rescue leaves him on (c62): not left for the wheels
    {
        std::vector<Goap::Action> round;
        round.push_back({"Rescue Mudokon#2006", {{here, 5}, {Key::Mud(2006), 0}}, {saved, {here, 6}}, 400});
        round.push_back({"Work together SwitchLogic#7006 sw159", {{here, 5}, {Key::Mud(2006), 0}}, {{Key::Switch(159), 1}}, 600});
        round.push_back({"Exit to path 16", {{here, 5}, {Key::Switch(159), 1}}, {{Key::kExited, 1}}, 200});
        round.push_back({"Use Lever#2016 sw154 on", {{here, 5}, {Key::Switch(154), 0}}, {{Key::Switch(154), 1}}, 100});
        round.push_back({"Exit by the gate", {{here, 5}, {Key::Switch(154), 1}}, {{Key::kExited, 1}}, 300});
        Goap::State ledge;
        ledge.Set(here, 5);
        EXPECT_FALSE(Domain::WantedAsItIs(ledge, saved, round, true, nullptr, true));
        // Only by the wheels: left for them still
        round.pop_back();
        EXPECT_TRUE(Domain::WantedAsItIs(ledge, saved, round, true, nullptr, true));
    }
    // No way out of this path at all (the level is left through its other paths): not left for the wheels
    actions.pop_back();
    EXPECT_TRUE(Domain::WantedAsItIs(start, saved, actions, true));
    EXPECT_FALSE(Domain::WantedAsItIs(start, saved, actions, true, nullptr, true));
}

// FeeCo's path 5, the last time: where the blind ones are, for calling the upper pair down off the ledge (lo/ex3, ex6 dumps)
TEST(BotTasks, FeecoBlindLedgePlaces)
{
    // On the ledge of 2062..2112,620, on lift 158 beside it, or on the lift of 1975..2051 up at 619
    EXPECT_TRUE(Domain::FeecoOnLedge(2087, 620));
    EXPECT_TRUE(Domain::FeecoOnLedge(2112, 619));
    EXPECT_TRUE(Domain::FeecoOnLedge(2187, 620));
    EXPECT_TRUE(Domain::FeecoOnLedge(2012, 619));
    EXPECT_FALSE(Domain::FeecoOnLedge(2187, 720));
    EXPECT_FALSE(Domain::FeecoOnLedge(1962, 719));
    EXPECT_EQ(BlindLedgeTask::Where(2087, 620), 0);
    EXPECT_EQ(BlindLedgeTask::Where(2037, 720), 1);
    EXPECT_EQ(BlindLedgeTask::Where(1912, 720), 2);
    EXPECT_EQ(BlindLedgeTask::Where(1962, 719), 2);
    // Fallen past the lift to 980, or on the floor right of the wall at 2075
    EXPECT_EQ(BlindLedgeTask::Where(2042, 979), -1);
    EXPECT_EQ(BlindLedgeTask::Where(2187, 720), -1);
}

TEST(BotDomain, AMudokonIsSentThroughAPortalItCanWalkTo)
{
    // Two floors and a hoist between them: Abe gets to both portals, the Mudokon only to the one on its floor,
    // though the other is nearer
    NavInput in;
    in.mLines.push_back(Line(0, 200, 1600, 200, 0));
    in.mLines.push_back(Line(300, 100, 500, 100, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 350, 100, 374, 195));
    NavGraph g;
    g.Build(in);
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 1002, 400, 180, 424, 200));
    Entity up = MakeEntity(EntityKind::eBirdPortal, 1003, 400, 80, 424, 100);
    up.mRescuePortal = true;
    world.mEntities.push_back(up);
    Entity along = MakeEntity(EntityKind::eBirdPortal, 1004, 1500, 180, 1524, 200);
    along.mRescuePortal = true;
    world.mEntities.push_back(along);

    const Domain domain = Domain::Build(g, world, g.NodeAt(12, 200, false), nullptr);
    ASSERT_EQ(domain.mRescuable.size(), 1u);
    bool found = false;
    for (const DomainStep& step : domain.mSteps)
    {
        if (step.mKind == StepKind::eRescue)
        {
            found = true;
            EXPECT_EQ(step.mOther, 1004u);
        }
    }
    EXPECT_TRUE(found);
}

TEST(BotDomain, MinesInTheWayAreBlownUpWithRocksFromTheSack)
{
    NavGraph g;
    g.Build(CorridorWithMines());
    World world = WorldWithMines(true);
    const Domain domain = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr);
    const Goap::Plan plan = Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}}, domain.mActions);
    ASSERT_TRUE(plan.mFound) << plan.mMiss << "\n" << domain.Text();
    EXPECT_EQ(domain.mSteps[domain.mActions[plan.mSteps.front()].mTag].mKind, StepKind::eRocks);
    EXPECT_EQ(domain.mSteps[domain.mActions[plan.mSteps.back()].mTag].mKind, StepKind::eExit);
    s32 blown = 0;
    for (s32 step : plan.mSteps)
    {
        blown += domain.mSteps[domain.mActions[step].mTag].mKind == StepKind::eBlow ? 1 : 0;
    }
    // (the last two can be hopped, so it need not be all six)
    EXPECT_GE(blown, 4);
    EXPECT_LE(blown, 6);

    // With rocks in hand the sack is left alone
    world.mRocks = 4;
    const Domain armed = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr);
    const Goap::Plan armedPlan = Goap::Planner::Find(armed.mStart, {{Key::kExited, 1}}, armed.mActions);
    ASSERT_TRUE(armedPlan.mFound);
    EXPECT_EQ(armed.mSteps[armed.mActions[armedPlan.mSteps.front()].mTag].mKind, StepKind::eBlow);

    // And mines that are gone are floor
    world.mRocks = 0;
    for (Entity& e : world.mEntities)
    {
        e.mGone = e.mKind == EntityKind::eMine;
    }
    EXPECT_EQ(world.Switch(World::HazardSwitch(2001)), 1);
    const Domain clear = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr);
    const Goap::Plan clearPlan = Goap::Planner::Find(clear.mStart, {{Key::kExited, 1}}, clear.mActions);
    ASSERT_TRUE(clearPlan.mFound);
    for (s32 step : clearPlan.mSteps)
    {
        const StepKind kind = clear.mSteps[clear.mActions[step].mTag].mKind;
        EXPECT_TRUE(kind == StepKind::eCross || kind == StepKind::eExit);
    }
}

TEST(BotDomain, AnAeSackIsPlannedWithWhileARockOfHisIsStillOut)
{
    NavInput in = CorridorWithMines();
    in.mIsAe = true;
    in.mSaves = true;
    NavGraph g;
    g.Build(in);
    World world = WorldWithMines(true);
    world.mRocks = 1;
    world.mAeThrowablesOut = 1;
    world.mAeOutFor = 10;
    const Domain domain = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr);
    const Goap::Plan plan = Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}}, domain.mActions);
    ASSERT_TRUE(plan.mFound) << plan.mMiss << "\n" << domain.Text();
    bool blown = false;
    bool refilled = false;
    for (s32 step : plan.mSteps)
    {
        const StepKind kind = domain.mSteps[domain.mActions[step].mTag].mKind;
        blown = blown || kind == StepKind::eBlow;
        refilled = refilled || (kind == StepKind::eRocks && blown);
    }
    EXPECT_TRUE(refilled);
}

TEST(BotDomain, AnAeSackIsPlannedWithWithNoneInHandAndOneOut)
{
    NavInput in = CorridorWithMines();
    in.mIsAe = true;
    in.mSaves = true;
    NavGraph g;
    g.Build(in);
    World world = WorldWithMines(true);
    world.mRocks = 0;
    world.mAeThrowablesOut = 1;
    world.mAeOutFor = 10;
    const Domain domain = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr);
    const Goap::Plan plan = Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}}, domain.mActions);
    ASSERT_TRUE(plan.mFound) << plan.mMiss << "\n" << domain.Text();
    EXPECT_EQ(FirstKind(domain, plan), StepKind::eRocks);
}

TEST(BotTasks, AnAeSackIsWaitedAtWhileWhatHeThrewIsOut)
{
    World world;
    world.mRocks = 0;
    world.mAeThrowablesOut = 1;
    world.mAeOutFor = 10;
    Entity sack = MakeEntity(EntityKind::eRockSack, 3000, 100, 10, 124, 34);
    EXPECT_TRUE(GetRocksTask::WaitsForWhatIsOut(true, true, world, sack));
    EXPECT_FALSE(GetRocksTask::WaitsForWhatIsOut(false, true, world, sack));
    EXPECT_FALSE(GetRocksTask::WaitsForWhatIsOut(true, false, world, sack));
    World w = world;
    w.mAeOutFor = 600;
    EXPECT_FALSE(GetRocksTask::WaitsForWhatIsOut(true, true, w, sack));
    w = world;
    w.mAeThrowablesOut = 0;
    EXPECT_FALSE(GetRocksTask::WaitsForWhatIsOut(true, true, w, sack));
    w = world;
    w.mRocks = 1;
    EXPECT_FALSE(GetRocksTask::WaitsForWhatIsOut(true, true, w, sack));
    sack.mInputs[1] = 2;
    EXPECT_FALSE(GetRocksTask::WaitsForWhatIsOut(true, true, world, sack));
}

TEST(BotDomain, NoSackNoWayThroughTheMines)
{
    NavGraph g;
    g.Build(CorridorWithMines());
    const World world = WorldWithMines(false);
    const Domain domain = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr);
    EXPECT_FALSE(Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}}, domain.mActions).mFound);
}

TEST(BotDomain, RocksAreThrownFromOutOfTheBlast)
{
    NavInput in;
    in.mLines.push_back(Line(0, 200, 800, 200, 0));
    // A low tunnel over the right of it
    in.mLines.push_back(Line(500, 160, 800, 160, 3));
    in.mLines.push_back(Line(300, 100, 400, 100, 0));
    NavGraph g;
    g.Build(in);

    // On the floor: from out of the blast, which reaches four and a half cells
    const std::vector<ThrowSpot> level = Domain::ThrowSpots(g, 312, 200, false);
    ASSERT_FALSE(level.empty());
    EXPECT_TRUE(level.front().mSure);
    for (const ThrowSpot& spot : level)
    {
        // (the ledge over it is a place to throw down from, too)
        if (spot.mLevel == 0)
        {
            EXPECT_GE(spot.mCells, 5);
            EXPECT_EQ(g.Nodes()[spot.mNode].mY, 200);
        }
    }
    // On the ledge above: from under it, up
    const std::vector<ThrowSpot> above = Domain::ThrowSpots(g, 362, 100, false);
    ASSERT_FALSE(above.empty());
    EXPECT_EQ(above.front().mKind, ThrowSpot::eUp);
    EXPECT_EQ(above.front().mLevel, -1);
    EXPECT_EQ(g.Nodes()[above.front().mNode].mY, 200);
    // In the tunnel there is no standing up: crouched throws only from in there
    const std::vector<ThrowSpot> tunnel = Domain::ThrowSpots(g, 762, 200, false);
    ASSERT_FALSE(tunnel.empty());
    for (const ThrowSpot& spot : tunnel)
    {
        if (g.Nodes()[spot.mNode].mLow)
        {
            EXPECT_EQ(spot.mKind, ThrowSpot::eCrouched);
        }
    }
    EXPECT_EQ(tunnel.front().mKind, ThrowSpot::eCrouched);
}

// The flight of a rock as it was measured in the Mines (path 4, thrown from 962,460 to the right, a wall at 1100)
TEST(BotThrowArc, ARockFliesAsItWasMeasured)
{
    NavInput in;
    in.mLines.push_back(Line(750, 460, 1125, 460, 0));
    // (the wall stops short of the floor: the crouched throw went under it)
    in.mLines.push_back(Line(1100, 300, 1100, 400, 2));
    const auto at = [&](ThrowSpot::Kind kind, s32 frame)
    {
        const std::vector<ThrowArc::Point> flight = ThrowArc::Throw(in, 962, 460, false, false, kind).mPoints;
        return frame < static_cast<s32>(flight.size()) ? std::make_pair(flight[frame].mX, flight[frame].mY) : std::make_pair(-1, -1);
    };
    // Up: off the wall, down to the floor, a bounce
    EXPECT_EQ(at(ThrowSpot::eUp, 0), std::make_pair(973, 405));
    EXPECT_EQ(at(ThrowSpot::eUp, 10), std::make_pair(1073, 360));
    EXPECT_EQ(at(ThrowSpot::eUp, 13).first, 1100);
    EXPECT_EQ(at(ThrowSpot::eUp, 14), std::make_pair(1095, 370));
    EXPECT_EQ(at(ThrowSpot::eUp, 23), std::make_pair(1050, 452));
    EXPECT_EQ(at(ThrowSpot::eUp, 24), std::make_pair(1045, 460));
    EXPECT_EQ(at(ThrowSpot::eUp, 25), std::make_pair(1042, 453));
    EXPECT_EQ(at(ThrowSpot::eUp, 38), std::make_pair(1010, 460));
    // Forward
    EXPECT_EQ(at(ThrowSpot::eForward, 8), std::make_pair(1093, 377));
    EXPECT_EQ(at(ThrowSpot::eForward, 9), std::make_pair(1100, 377));
    EXPECT_EQ(at(ThrowSpot::eForward, 21), std::make_pair(1010, 460));
    // Down: one bounce, and too slow for a second: through the floor
    EXPECT_EQ(at(ThrowSpot::eDown, 8), std::make_pair(1053, 460));
    EXPECT_EQ(at(ThrowSpot::eDown, 9), std::make_pair(1058, 455));
    EXPECT_EQ(at(ThrowSpot::eDown, 18), std::make_pair(1103, 460));
    EXPECT_EQ(at(ThrowSpot::eDown, 19), std::make_pair(1108, 465));
    // Crouched: from lower and further forward
    EXPECT_EQ(at(ThrowSpot::eCrouched, 0), std::make_pair(984, 445));
    EXPECT_EQ(at(ThrowSpot::eCrouched, 10), std::make_pair(1084, 460));
    EXPECT_EQ(at(ThrowSpot::eCrouched, 15), std::make_pair(1109, 459));
    // Lob
    EXPECT_EQ(at(ThrowSpot::eLob, 31), std::make_pair(1066, 460));
}

// A mine goes off when the rock's box touches it: up to a dozen pixels over the mine's floor, not higher
TEST(BotThrowArc, ARockSetsOffTheMineItComesDownOnAndFliesOverTheNearOnes)
{
    NavInput in;
    in.mLines.push_back(Line(0, 460, 1500, 460, 0));
    const auto hits = [&](ThrowSpot::Kind kind, s32 mineX, bool left)
    {
        const ThrowArc::Point mine{mineX, 460};
        const ThrowArc::Flight flight = ThrowArc::Throw(in, 512, 460, false, left, kind, &mine);
        return flight.mHit >= 0 && flight.mSure;
    };
    // Crouched: over the mines up to three cells off, onto the ones four to six off
    EXPECT_FALSE(hits(ThrowSpot::eCrouched, 562, false));
    EXPECT_FALSE(hits(ThrowSpot::eCrouched, 587, false));
    EXPECT_TRUE(hits(ThrowSpot::eCrouched, 612, false));
    EXPECT_TRUE(hits(ThrowSpot::eCrouched, 637, false));
    EXPECT_TRUE(hits(ThrowSpot::eCrouched, 662, false));
    // To the left it is the same the other way round
    EXPECT_TRUE(hits(ThrowSpot::eCrouched, 387, true));
    // As measured (Mines path 4): thrown crouched from 3587, the rock was at 3679 and fifteen over the floor, then
    // on the mine at 3687, and came back off its side at half the speed
    NavInput mines;
    mines.mLines.push_back(Line(3400, 2280, 3750, 2280, 0));
    const ThrowArc::Point mine{3687, 2280};
    const ThrowArc::Flight flight = ThrowArc::Throw(mines, 3587, 2280, false, false, ThrowSpot::eCrouched, &mine);
    ASSERT_EQ(flight.mHit, 8);
    EXPECT_EQ(flight.mPoints[7].mX, 3679);
    EXPECT_EQ(flight.mPoints[7].mY, 2265);
    EXPECT_EQ(flight.mPoints[8].mX, 3679);
    EXPECT_EQ(flight.mPoints[8].mY, 2269);
    EXPECT_EQ(flight.mPoints[9].mX, 3674);
    // A lob comes down on a mine two cells off
    EXPECT_TRUE(hits(ThrowSpot::eLob, 612, false) || hits(ThrowSpot::eLob, 587, false) || hits(ThrowSpot::eLob, 637, false));
}

TEST(BotTasks, AThrowIsAimedWithTheDirectionHeld)
{
    EXPECT_EQ(BlowMineTask::AimBits(ThrowSpot::eUp, false), static_cast<u32>(Btn::eUp));
    EXPECT_EQ(BlowMineTask::AimBits(ThrowSpot::eDown, true), static_cast<u32>(Btn::eDown));
    // Forward is the way he faces, the lob the other way
    EXPECT_EQ(BlowMineTask::AimBits(ThrowSpot::eForward, false), static_cast<u32>(Btn::eRight));
    EXPECT_EQ(BlowMineTask::AimBits(ThrowSpot::eForward, true), static_cast<u32>(Btn::eLeft));
    EXPECT_EQ(BlowMineTask::AimBits(ThrowSpot::eLob, false), static_cast<u32>(Btn::eLeft));
    EXPECT_EQ(BlowMineTask::AimBits(ThrowSpot::eCrouched, true), static_cast<u32>(Btn::eLeft));
}

TEST(BotDomain, ASideTripIsWeighedByWhatIsInReachThere)
{
    // A secret area: in by a door at the left, two Mudokons, one of them behind a wall, a portal, and the door
    // back out
    NavInput in;
    in.mLines.push_back(Line(0, 100, 200, 100, 0));
    in.mLines.push_back(Line(300, 100, 400, 100, 0));
    NavFeature back = Feature(FeatureKind::eDoor, 0, 80, 24, 104);
    back.mDestPath = 1;
    back.mDestLevel = 5;
    in.mFeatures.push_back(back);
    NavGraph g;
    g.Build(in);
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 1, 100, 80, 124, 100));
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 2, 350, 80, 374, 100));
    Entity portal = MakeEntity(EntityKind::eBirdPortal, 3, 150, 80, 174, 104);
    portal.mRescuePortal = true;
    world.mEntities.push_back(portal);
    const auto leadsOn = [](const NavFeature& f)
    {
        return f.mDestPath == 1;
    };

    SideTrip trip = Domain::WeighSideTrip(g, world, g.NodeAt(12, 100, false), leadsOn);
    EXPECT_EQ(trip.mThere, 2);
    EXPECT_EQ(trip.mMudokons, 1);
    EXPECT_EQ(trip.mRescuable, 1);
    EXPECT_TRUE(trip.mWayBack);

    // No portal: something to kill, nothing to save
    world.mEntities.pop_back();
    trip = Domain::WeighSideTrip(g, world, g.NodeAt(12, 100, false), leadsOn);
    EXPECT_EQ(trip.mMudokons, 1);
    EXPECT_EQ(trip.mRescuable, 0);

    // A Mudokon already dealt with isn't a reason to go
    world.mEntities[0].mGone = true;
    EXPECT_EQ(Domain::WeighSideTrip(g, world, g.NodeAt(12, 100, false), leadsOn).mMudokons, 0);

    // The only door leads somewhere that is no way on: a one way trip
    EXPECT_FALSE(Domain::WeighSideTrip(g, world, g.NodeAt(12, 100, false), [](const NavFeature&)
                                       { return false; }).mWayBack);
}

// ---- The paths of a level ----

TEST(BotLevel, CountsThePathsToTheWayOut)
{
    // 1 -> 2 -> 3 -> another level, with 7 a dead end off 1 that only leads back
    std::vector<PathSummary> paths(4);
    paths[0].mPath = 1;
    paths[0].mExits = {{5, 2}, {5, 7}};
    paths[1].mPath = 2;
    paths[1].mExits = {{5, 3}};
    paths[2].mPath = 3;
    paths[2].mExits = {{6, 1}};
    paths[3].mPath = 7;
    paths[3].mMudokons = 12;
    paths[3].mExits = {{5, 1}};
    LevelGraph level;
    level.Build(5, paths);
    EXPECT_EQ(level.Distance(3), 0);
    EXPECT_EQ(level.Distance(2), 1);
    EXPECT_EQ(level.Distance(1), 2);
    EXPECT_EQ(level.Distance(7), 3);
    EXPECT_EQ(level.Distance(9), -1);
    EXPECT_EQ(level.Mudokons(7), 12);
    EXPECT_EQ(level.Mudokons(1), 0);
}

TEST(BotPilot, MoveToEndsInTheCell)
{
    FakeAbe abe;
    EXPECT_EQ(RunPrim(abe, Prim::MoveTo(212)), PilotStatus::eDone);
    EXPECT_EQ(abe.mState.mX, 212);
    EXPECT_EQ(abe.mState.mMove, Move::eIdle);
    // And back, which needs a turn
    EXPECT_EQ(RunPrim(abe, Prim::MoveTo(62)), PilotStatus::eDone);
    EXPECT_EQ(abe.mState.mX, 62);
    EXPECT_TRUE(abe.mState.mFacingLeft);
}

// (crouched where he can't stand, under a low ceiling: up held a while, then rolled towards the cell he goes to. The Rupture
// Farms return's path 12, carried on into the crawl at 2338 by a walk to 2313, up held for 3000 frames)
TEST(BotPilot, ACrouchThatCantStandRollsOnToTheCell)
{
    AbeState abe;
    abe.mX = 2338;
    abe.mY = 215;
    abe.mMove = Move::eCrouch;
    abe.mFacingLeft = true;
    abe.mValid = true;
    Pilot pilot;
    pilot.Start(Prim::MoveTo(2313), abe);
    u32 bits = 0;
    EXPECT_EQ(pilot.Step(abe, bits), PilotStatus::eRunning);
    EXPECT_EQ(bits, static_cast<u32>(Btn::eUp));
    for (s32 i = 0; i < 25; i++)
    {
        bits = 0;
        pilot.Step(abe, bits);
    }
    EXPECT_EQ(bits, static_cast<u32>(Btn::eLeft));
}

TEST(BotPilot, MoveToAlreadyThereIsDoneAtOnce)
{
    FakeAbe abe;
    EXPECT_EQ(RunPrim(abe, Prim::MoveTo(15), 5), PilotStatus::eDone);
    EXPECT_EQ(abe.mState.mX, 12);
}

TEST(BotPilot, FaceTurnsAndStops)
{
    FakeAbe abe;
    EXPECT_EQ(RunPrim(abe, Prim::Face(true)), PilotStatus::eDone);
    EXPECT_TRUE(abe.mState.mFacingLeft);
    EXPECT_EQ(abe.mState.mX, 12);
    EXPECT_EQ(RunPrim(abe, Prim::Face(true), 3), PilotStatus::eDone);
}

TEST(BotPilot, WaitHoldsItsButtonsForItsFrames)
{
    Pilot pilot;
    FakeAbe abe;
    pilot.Start(Prim::Wait(3, Btn::eChant), abe.mState);
    u32 bits = 0;
    for (s32 i = 0; i < 3; i++)
    {
        EXPECT_EQ(pilot.Step(abe.mState, bits), PilotStatus::eRunning);
        EXPECT_EQ(bits, static_cast<u32>(Btn::eChant));
    }
    EXPECT_EQ(pilot.Step(abe.mState, bits), PilotStatus::eDone);
    EXPECT_EQ(bits, 0u);
}

TEST(BotPilot, PressFailsWhenNothingHappens)
{
    FakeAbe abe;
    EXPECT_EQ(RunPrim(abe, Prim::Press(Btn::eAction, 5)), PilotStatus::eFailed);
}

TEST(BotPilot, ADeadAbeFailsWhateverIsRunning)
{
    FakeAbe abe;
    Pilot pilot;
    pilot.Start(Prim::MoveTo(500), abe.mState);
    u32 bits = 0;
    EXPECT_EQ(pilot.Step(abe.mState, bits), PilotStatus::eRunning);
    abe.mState.mMove = Move::eDead;
    EXPECT_EQ(pilot.Step(abe.mState, bits), PilotStatus::eFailed);
    EXPECT_EQ(pilot.Why(), "dead");
    EXPECT_EQ(bits, 0u);
}

// Out of a well with the next move's buttons to hold: nothing while he goes in and flies, the buttons from when
// his feet touch, and done as soon as he is off (the game goes from the landing straight into the run then)
TEST(BotPilot, AWellLandsStraightIntoTheRunThatIsNext)
{
    FakeAbe abe;
    Pilot pilot;
    Prim press = Prim::Press(Btn::eUp);
    press.mAfter = Btn::eRight | Btn::eRun;
    pilot.Start(press, abe.mState);
    u32 bits = 0;
    EXPECT_EQ(pilot.Step(abe.mState, bits), PilotStatus::eRunning);
    EXPECT_EQ(bits, static_cast<u32>(Btn::eUp));
    // Into the well, still on the floor
    abe.mState.mMotion = 81;
    abe.mState.mMove = Move::eBusy;
    EXPECT_EQ(pilot.Step(abe.mState, bits), PilotStatus::eRunning);
    EXPECT_EQ(bits, 0u);
    EXPECT_EQ(pilot.Step(abe.mState, bits), PilotStatus::eRunning);
    EXPECT_EQ(bits, 0u);
    // Shot out
    abe.mState.mOnGround = false;
    EXPECT_EQ(pilot.Step(abe.mState, bits), PilotStatus::eRunning);
    EXPECT_EQ(bits, 0u);
    // Down
    abe.mState.mOnGround = true;
    EXPECT_EQ(pilot.Step(abe.mState, bits), PilotStatus::eRunning);
    EXPECT_EQ(bits, static_cast<u32>(Btn::eRight | Btn::eRun));
    abe.mState.mMove = Move::eRun;
    EXPECT_EQ(pilot.Step(abe.mState, bits), PilotStatus::eDone);
    EXPECT_EQ(bits, static_cast<u32>(Btn::eRight | Btn::eRun));
}

// With nothing to hold he lands, stands up, and only then is it done
TEST(BotPilot, AWellWithNothingNextEndsStanding)
{
    FakeAbe abe;
    Pilot pilot;
    pilot.Start(Prim::Press(Btn::eUp), abe.mState);
    u32 bits = 0;
    EXPECT_EQ(pilot.Step(abe.mState, bits), PilotStatus::eRunning);
    abe.mState.mMotion = 81;
    abe.mState.mMove = Move::eBusy;
    abe.mState.mOnGround = false;
    EXPECT_EQ(pilot.Step(abe.mState, bits), PilotStatus::eRunning);
    abe.mState.mOnGround = true;
    EXPECT_EQ(pilot.Step(abe.mState, bits), PilotStatus::eRunning);
    EXPECT_EQ(bits, 0u);
    abe.mState.mMove = Move::eIdle;
    EXPECT_EQ(pilot.Step(abe.mState, bits), PilotStatus::eRunning);
    EXPECT_EQ(pilot.Step(abe.mState, bits), PilotStatus::eDone);
    EXPECT_EQ(bits, 0u);
}

TEST(BotSweep, ADrillIsFollowedOutAndBack)
{
    // Parked at the left end with nothing to wait for: it sets off at once, to the right
    const SweepAt sweep = DrillAt(200, 0);
    s32 x1 = 0;
    s32 y1 = 0;
    s32 x2 = 0;
    s32 y2 = 0;
    EXPECT_FALSE(sweep.At(0, x1, y1, x2, y2));
    ASSERT_TRUE(sweep.At(11, x1, y1, x2, y2));
    EXPECT_EQ(x1, 287 + 30);
    // At the far end after 200 / 3 frames, and coming back after that
    ASSERT_TRUE(sweep.At(1 + 67, x1, y1, x2, y2));
    EXPECT_GE(x1, 487);
    ASSERT_TRUE(sweep.At(1 + 67 + 30, x1, y1, x2, y2));
    EXPECT_LT(x1, 487 - 80);
    // A place near the right end is safe only until it gets there
    EXPECT_FALSE(sweep.Hits(0, 40, 440, 40, 460, 100));
    EXPECT_TRUE(sweep.Hits(0, 70, 440, 40, 460, 100));
    // Higher up it is never reached
    EXPECT_FALSE(sweep.Hits(0, 300, 440, 0, 460, 60));

    // One that won't start again hurts nothing
    SweepAt stopped = DrillAt(200, 0);
    stopped.mWillStart = false;
    EXPECT_FALSE(stopped.Hits(0, 400, 0, 0, 1000, 1000));
    // One that waits is safe for as long as it does
    SweepAt waiting = DrillAt(200, 0);
    waiting.mPause = 50;
    EXPECT_FALSE(waiting.Hits(0, 50, 290, 40, 310, 100));
    EXPECT_TRUE(waiting.Hits(0, 60, 290, 40, 310, 100));
}

TEST(BotNav, ANarrowGapToALowerFloorIsRolledOffInAeSaveAll)
{
    // (the Mudomo vault's path 12, the way back from Secret 17: walked off 637,1220 to the left he falls past the end of the
    // floor at 1240 to his death at 1500; rolled off from crouched he comes down on it at 587)
    for (const bool saves : {false, true})
    {
        NavInput in;
        in.mIsAe = true;
        in.mSaves = saves;
        in.mLines.push_back(Line(625, 1220, 1100, 1220, 0));
        in.mLines.push_back(Line(475, 1240, 600, 1240, 0));
        in.mLines.push_back(Line(300, 1500, 800, 1500, 0));
        NavGraph g;
        g.Build(in);
        const s32 from = g.NodeAt(637, 1220, false);
        const s32 to = g.NodeAt(587, 1240, false);
        ASSERT_GE(from, 0);
        ASSERT_GE(to, 0);
        bool rolled = false;
        for (const NavEdge& e : g.Edges())
        {
            rolled = rolled || (e.mFrom == from && e.mTo == to && e.mKind == EdgeKind::eFall && e.mCrouched);
        }
        EXPECT_EQ(rolled, saves);
    }
}

TEST(BotSweep, APortalUnderADrillIsChantedForFromThreeCellsOffInAeSaveAll)
{
    // (the Mudomo vault's path 15: the portal at 1262,719 on a floor that is rolls only for the drills over it. Stood at it
    // to chant, he scared its doves off; three cells off, as on a floor that is walked, they stay)
    for (const bool saves : {false, true})
    {
        NavInput in;
        in.mIsAe = true;
        in.mSaves = saves;
        in.mLines.push_back(Line(0, 100, 800, 100, 0));
        in.mFeatures.push_back(Feature(FeatureKind::eSweep, 200, 40, 600, 64));
        NavGraph g;
        g.Build(in);
        const s32 at = g.NodeAt(400, 100, false);
        ASSERT_GE(at, 0);
        ASSERT_TRUE(g.Nodes()[at].mLow);
        const Entity portal = MakeEntity(EntityKind::eBirdPortal, 7, 388, 80, 412, 100);
        const s32 node = Domain::UseNode(g, portal, nullptr);
        ASSERT_GE(node, 0);
        if (saves)
        {
            EXPECT_EQ(std::abs(g.Nodes()[node].mX - g.Nodes()[at].mX), 75);
        }
        else
        {
            EXPECT_EQ(node, at);
        }
    }
}

TEST(BotSweep, AHopToHangAcrossAGapLooksAtTheDrillsInTheGap)
{
    // (FeeCo's lobby, Secret 26: off 1837,360 to hang from the ledge at 1737, its edge ending on the floor under it at 460, over
    // the drills of 1750..1800 that come down from 280 to that floor)
    NavInput in;
    in.mLines.push_back(Line(1812, 360, 1900, 360, 0));
    in.mLines.push_back(Line(1600, 460, 1740, 460, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eSweep, 1750, 280, 1775, 459));
    in.mFeatures.push_back(Feature(FeatureKind::eSweep, 1775, 280, 1800, 459));
    NavGraph g;
    g.Build(in);
    NavEdge hop;
    hop.mKind = EdgeKind::eHop;
    hop.mFrom = g.NodeAt(1837, 360, false);
    hop.mTo = g.NodeAt(1737, 460, false);
    ASSERT_GE(hop.mFrom, 0);
    ASSERT_GE(hop.mTo, 0);
    hop.mHung = true;
    // By the floor it ends on, a hop down: not looked at
    EXPECT_FALSE(GoToTask::DrillInHopGap(g, hop, false));
    // By the ledge he hangs from, at his own height: the drills are in its gap
    EXPECT_TRUE(GoToTask::DrillInHopGap(g, hop, true));
    // Nor where there is none in the gap
    NavInput clear = in;
    clear.mFeatures.clear();
    NavGraph c;
    c.Build(clear);
    hop.mFrom = c.NodeAt(1837, 360, false);
    hop.mTo = c.NodeAt(1737, 460, false);
    EXPECT_FALSE(GoToTask::DrillInHopGap(c, hop, true));
}

TEST(BotSweep, TheWayPastADrillIsTakenBehindIt)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 800, 100, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eSweep, 300, 70, 500, 94));
    NavGraph g;
    g.Build(in);
    EXPECT_GE(g.Nodes()[g.NodeAt(312, 100, false)].mSweep, 0);
    EXPECT_GE(g.Nodes()[g.NodeAt(512, 100, false)].mSweep, 0);
    EXPECT_LT(g.Nodes()[g.NodeAt(262, 100, false)].mSweep, 0);
    EXPECT_LT(g.Nodes()[g.NodeAt(537, 100, false)].mSweep, 0);

    World world;
    Entity drill = MakeEntity(EntityKind::eDrill, 9, 300, 70, 500, 94);
    drill.mSwitch = 5;
    drill.mInputs[0] = 1;
    drill.mInputs[1] = 1;
    world.mEntities.push_back(drill);
    EXPECT_EQ(GoToTask::SweepOver(g, world, g.NodeAt(262, 100, false)), nullptr);
    ASSERT_NE(GoToTask::SweepOver(g, world, g.NodeAt(312, 100, false)), nullptr);

    // Three cells into its reach and out again, at a walk
    std::vector<s32> path;
    const s32 from = g.NodeAt(262, 100, false);
    ASSERT_TRUE(g.FindPath(from, g.NodeAt(337, 100, false), nullptr, path));
    ASSERT_EQ(path.size(), 3u);
    // With the drill over those cells but on its way out, faster than he walks: it is gone before he is there
    world.mSweeps.push_back(DrillAt(170, 1));
    EXPECT_TRUE(GoToTask::SweepsClear(g, world, path, path.size()));
    // Near the far end already: back before he is through
    world.mSweeps[0] = DrillAt(10, 1);
    world.mSweeps[0].mSpeed = 8 * 256;
    EXPECT_FALSE(GoToTask::SweepsClear(g, world, path, path.size()));
    // Well past them and still going away: yes
    world.mSweeps[0] = DrillAt(60, 1);
    EXPECT_TRUE(GoToTask::SweepsClear(g, world, path, path.size()));
    // Coming back and nearly there: no
    world.mSweeps[0] = DrillAt(120, 2);
    EXPECT_FALSE(GoToTask::SweepsClear(g, world, path, path.size()));
    // If Abe is taken to be a good deal later than worked out, the first is no good either way and the second
    // still is
    world.mSweeps[0] = DrillAt(60, 1);
    EXPECT_TRUE(GoToTask::SweepsClear(g, world, path, path.size(), 12));

    // Its switch on stops it (it started on): once parked the cells are floor like any other
    world.mSweeps[0] = DrillAt(200, 0);
    world.mSweeps[0].mWillStart = false;
    world.mSwitches[5] = 1;
    EXPECT_FALSE(world.SweepRuns(world.mEntities[0]));
    EXPECT_EQ(GoToTask::SweepOver(g, world, g.NodeAt(312, 100, false)), nullptr);
    // ...but not while it is still finishing its stroke
    world.mSweeps[0].mPhase = 2;
    EXPECT_NE(GoToTask::SweepOver(g, world, g.NodeAt(312, 100, false)), nullptr);
}

TEST(BotSweep, NoThrowingFromWhereADrillComesBy)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 800, 100, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eSweep, 300, 70, 500, 94));
    NavGraph g;
    g.Build(in);
    World world;
    Entity drill = MakeEntity(EntityKind::eDrill, 9, 300, 70, 500, 94);
    drill.mSwitch = 5;
    drill.mInputs[0] = 1;
    drill.mInputs[1] = 1;
    world.mEntities.push_back(drill);
    // A mine at 562: five cells to its left is under the drill
    const auto hasSpotAt = [&](s32 x)
    {
        for (const ThrowSpot& spot : Domain::ThrowSpots(g, 562, 100, false, &world))
        {
            if (g.Nodes()[spot.mNode].mX == x)
            {
                return true;
            }
        }
        return false;
    };
    EXPECT_FALSE(hasSpotAt(437));
    EXPECT_TRUE(hasSpotAt(687));
    world.mSwitches[5] = 1;
    EXPECT_TRUE(hasSpotAt(437));
}

// ---- Trap doors, drills overhead, blind Mudokons, lift shafts ----

TEST(BotNav, ATrapDoorIsFloorWhileItIsShut)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 200, 100, 0));
    in.mLines.push_back(Line(250, 100, 400, 100, 0));
    in.mLines.push_back(Line(0, 200, 400, 200, 0));
    NavFeature trap = Feature(FeatureKind::eTrapDoor, 200, 100, 250, 120);
    trap.mSwitch = 7;
    trap.mStartClosed = true;
    in.mFeatures.push_back(trap);
    NavGraph g;
    g.Build(in);
    const s32 before = g.NodeAt(187, 100, false);
    const s32 on = g.NodeAt(212, 100, false);
    const s32 under = g.NodeAt(212, 200, false);
    ASSERT_GE(before, 0);
    ASSERT_GE(on, 0);
    ASSERT_GE(under, 0);
    EXPECT_EQ(g.Nodes()[on].mTrapDoor, 0);
    // Walked onto while its switch is off, fallen through once it is on
    bool walk = false;
    bool fall = false;
    for (const NavEdge& e : g.Edges())
    {
        s32 sw = 0;
        s32 value = -1;
        if (e.mFrom == before && e.mTo == on && e.mKind == EdgeKind::eWalk)
        {
            walk = g.Condition(e, &sw, &value) && sw == 7 && value == 0;
        }
        if (e.mFrom == on && e.mTo == under && e.mKind == EdgeKind::eFall)
        {
            fall = g.Condition(e, &sw, &value) && sw == 7 && value == 1;
        }
    }
    EXPECT_TRUE(walk);
    EXPECT_TRUE(fall);
}

TEST(BotNav, UnderADrillThatGoesOverheadIsRolled)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 800, 100, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eSweep, 300, 40, 500, 64));
    NavGraph g;
    g.Build(in);
    const s32 under = g.NodeAt(412, 100, false);
    ASSERT_GE(under, 0);
    EXPECT_TRUE(g.Nodes()[under].mLow);
    EXPECT_EQ(g.Nodes()[under].mSweepHigh, 0);
    EXPECT_EQ(g.Nodes()[under].mSweep, -1);
    EXPECT_FALSE(g.Nodes()[g.NodeAt(612, 100, false)].mLow);

    // One that comes lower gets him crouched too: its cells are crossed when it is away
    in.mFeatures[0] = Feature(FeatureKind::eSweep, 300, 70, 500, 94);
    g.Build(in);
    EXPECT_EQ(g.Nodes()[g.NodeAt(412, 100, false)].mSweep, 0);
    EXPECT_EQ(g.Nodes()[g.NodeAt(412, 100, false)].mSweepHigh, -1);
    EXPECT_FALSE(g.Nodes()[g.NodeAt(412, 100, false)].mLow);
}

TEST(BotDomain, ABlindMudokonsWayNeedsTheDrillOnItStopped)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 800, 100, 0));
    NavFeature sweep = Feature(FeatureKind::eSweep, 300, 40, 500, 64);
    sweep.mId = 9;
    in.mFeatures.push_back(sweep);
    NavGraph g;
    g.Build(in);
    World world;
    Entity drill = MakeEntity(EntityKind::eDrill, 9, 300, 40, 500, 64);
    drill.mSwitch = 5;
    drill.mInputs[0] = 1;
    drill.mInputs[1] = 1;
    world.mEntities.push_back(drill);
    Entity portal = MakeEntity(EntityKind::eBirdPortal, 20, 700, 80, 724, 104);
    portal.mRescuePortal = true;
    const s32 from = g.NodeAt(112, 100, false);
    std::vector<s32> way;
    // There is a way once the drill is stopped: not as things are
    EXPECT_TRUE(Domain::BlindWay(g, world, from, portal, false, way));
    EXPECT_FALSE(way.empty());
    EXPECT_FALSE(Domain::BlindWay(g, world, from, portal, true, way));
    world.mSwitches[5] = 1;
    ASSERT_TRUE(Domain::BlindWay(g, world, from, portal, true, way));
    ASSERT_FALSE(way.empty());
    // It ends where the Mudokon would see the portal open: within a screen of it
    EXPECT_LT(std::abs(g.Nodes()[g.Edges()[way.back()].mTo].mX - 712), 300);
    // From there it is there already
    EXPECT_TRUE(Domain::BlindWay(g, world, g.NodeAt(612, 100, false), portal, true, way));
    EXPECT_TRUE(way.empty());
}

// (AE, saving them: the Mudanchee hub's Secret 13, the drills of 875..975,1240 that Lever#9018 starts and Lever#9005 stops,
// between the Mudokons and their portal: a Mudokon that is led there wants them stopped, as a blind one does)
TEST(BotDomain, ALedMudokonsWayNeedsTheDrillsAtWorkOnItStoppedInAeSaveAll)
{
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(0, 100, 800, 100, 0));
    NavFeature sweep = Feature(FeatureKind::eSweep, 300, 70, 324, 94);
    sweep.mId = 9;
    in.mFeatures.push_back(sweep);
    World world;
    Entity drill = MakeEntity(EntityKind::eDrill, 9, 300, 70, 324, 94);
    drill.mSwitch = 151;
    drill.mInputs[0] = 1;
    world.mEntities.push_back(drill);
    Entity portal = MakeEntity(EntityKind::eBirdPortal, 20, 700, 80, 724, 104);
    portal.mRescuePortal = true;
    world.mEntities.push_back(portal);
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 30, 100, 80, 124, 100));
    const auto wants = [&](bool saves)
    {
        in.mSaves = saves;
        NavGraph g;
        g.Build(in);
        const Domain d = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr, false, saves);
        bool found = false;
        bool stopped = false;
        for (const Goap::Action& a : d.mActions)
        {
            if (d.mSteps[a.mTag].mKind == StepKind::eRescue && d.mSteps[a.mTag].mEntity == 30u)
            {
                found = true;
                stopped = std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Switch(151), 0}) != a.mPre.end();
            }
        }
        EXPECT_TRUE(found);
        return stopped;
    };
    // Stopped: nothing wanted
    EXPECT_FALSE(wants(true));
    // At work
    world.mSwitches[151] = 1;
    EXPECT_TRUE(wants(true));
    // (the other runs as before)
    EXPECT_FALSE(wants(false));
}

// (AO's automatic meat saw: a lever pulled during a stroke sets how the strokes after it go, and one that a switch stops is a
// drill its switch turns. The Rupture Farms' path 18: saws 5000/5001 of sw39 that rest 45 frames or none between strokes,
// and saw 1001 of sw37 between Mudokon#1007 and its portal, stopped by Lever#1003.)
TEST(BotSweep, AnAoMeatSawsNextStrokesGoAsItsSwitchIsNowAndOneItStopsWantsItForALedMudokon)
{
    // Going down, on a stroke that rests 45 after it; its switch now says none
    SweepAt saw;
    saw.mX1 = 300;
    saw.mY1 = 30;
    saw.mX2 = 324;
    saw.mY2 = 54;
    saw.mVertical = true;
    saw.mSign = -1;
    saw.mTravel = 60 * 256;
    saw.mOffset = 60 * 256;
    saw.mSpeed = 6 * 256;
    saw.mPhase = 1;
    saw.mRest = 45;
    s32 x1 = 0;
    s32 y1 = 0;
    s32 x2 = 0;
    s32 y2 = 0;
    // (down in 10, up in 10 more: parked at 20)
    EXPECT_FALSE(saw.At(20, x1, y1, x2, y2));
    EXPECT_FALSE(saw.At(40, x1, y1, x2, y2));
    const s32 restMode = saw.Mode();
    saw.mNextSpeed = 6 * 256;
    saw.mNextRest = 0;
    saw.mNextWillStart = 1;
    EXPECT_NE(saw.Mode(), restMode);
    // (on again at once: down by 30)
    EXPECT_TRUE(saw.At(30, x1, y1, x2, y2));
    // and one its switch stops now ends this stroke and stays up
    saw.mNextWillStart = 0;
    EXPECT_FALSE(saw.At(30, x1, y1, x2, y2));
    EXPECT_FALSE(saw.Hits(25, 300, 0, 0, 1000, 1000));

    // A led Mudokon's way under one its switch stops: with that switch so, where a lever sets it (AO's cells lie between
    // 240 and 615 of each camera)
    NavInput in;
    in.mIsAe = false;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mSaves = true;
    in.mLines.push_back(Line(0, 195, 1000, 195, 0));
    NavFeature sweep = Feature(FeatureKind::eSweep, 400, 130, 424, 195);
    sweep.mId = 9;
    in.mFeatures.push_back(sweep);
    World world;
    Entity drill = MakeEntity(EntityKind::eDrill, 9, 400, 130, 424, 195);
    drill.mSwitch = 37;
    drill.mInputs[0] = 1;
    drill.mInputs[1] = 1;
    world.mEntities.push_back(drill);
    Entity portal = MakeEntity(EntityKind::eBirdPortal, 20, 260, 171, 284, 195);
    portal.mRescuePortal = true;
    world.mEntities.push_back(portal);
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 30, 550, 171, 574, 195));
    const auto wants = [&]()
    {
        NavGraph g;
        g.Build(in);
        const Domain d = Domain::Build(g, world, g.NodeAt(512, 195, false), nullptr, false, true);
        bool found = false;
        bool stopped = false;
        for (const Goap::Action& a : d.mActions)
        {
            if (d.mSteps[a.mTag].mKind == StepKind::eRescue && d.mSteps[a.mTag].mEntity == 30u)
            {
                found = true;
                stopped = stopped || std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Switch(37), 1}) != a.mPre.end();
            }
        }
        EXPECT_TRUE(found);
        return stopped;
    };
    // (no lever: timed, as before)
    EXPECT_FALSE(wants());
    Entity lever = MakeEntity(EntityKind::eLever, 40, 475, 171, 499, 195);
    lever.mSwitch = 37;
    world.mEntities.push_back(lever);
    EXPECT_TRUE(wants());
    // (stopped already: nothing wanted)
    world.mSwitches[37] = 1;
    EXPECT_FALSE(wants());
}

// (AE, saving them: a gate taken away once it opened (World::mGatesGone) stays open, so a lever that sets its switch back
// leaves it as it is. The Mudanchee hub's slam door #9017 (sw144) and Lever#9005, which sets 144 off.)
TEST(BotDomain, ALeverLeavesTheSwitchOfAGateGoneForGoodAsItIsInAeSaveAll)
{
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(0, 100, 800, 100, 0));
    World world;
    Entity lever = MakeEntity(EntityKind::eLever, 9005, 300, 80, 374, 104);
    lever.mSwitch = 144;
    // (set_false)
    lever.mOp = 1;
    world.mEntities.push_back(lever);
    world.mSwitches[144] = 1;
    const auto sets = [&](bool saves, bool gone)
    {
        in.mSaves = saves;
        world.mGatesGone.clear();
        if (gone)
        {
            world.mGatesGone[144] = 1;
        }
        NavGraph g;
        g.Build(in);
        const Domain d = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr, false, saves);
        bool found = false;
        bool off = false;
        for (const Goap::Action& a : d.mActions)
        {
            if (d.mSteps[a.mTag].mKind == StepKind::eUse && d.mSteps[a.mTag].mEntity == 9005u)
            {
                found = true;
                off = off || std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Switch(144), 0}) != a.mEffects.end();
            }
        }
        EXPECT_TRUE(found) << d.Text();
        return off;
    };
    EXPECT_TRUE(sets(true, false));
    EXPECT_FALSE(sets(true, true));
    EXPECT_TRUE(sets(false, true));
}

// (AE, saving them: a timer trigger follows the switch of a gate gone for good as the game has it, not as the gate
// counts it: the Mudanchee hub's Lever#9005, pulled already (sw144 off, gate #9017 gone at 1), stopped drills 151 it
// was then planned to stop again for good)
TEST(BotDomain, ATimerTriggerFollowsTheRealSwitchOfAGateGoneInAeSaveAll)
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = true;
    in.mLines.push_back(Line(0, 100, 800, 100, 0));
    World world;
    Entity lever = MakeEntity(EntityKind::eLever, 9005, 300, 80, 374, 104);
    lever.mSwitch = 144;
    lever.mOp = 1;
    world.mEntities.push_back(lever);
    Entity timer = MakeEntity(EntityKind::eSwitchLogic, 9013, 500, 80, 524, 104);
    timer.mHoldOnly = true;
    timer.mInputs[0] = 144;
    timer.mSwitch = 151;
    world.mEntities.push_back(timer);
    world.mGatesGone[144] = 1;
    const auto drills = [&](s8 now)
    {
        world.mSwitches[144] = now;
        world.mSwitches[151] = now;
        NavGraph g;
        g.Build(in);
        const Domain d = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr, false, true);
        s32 value = -1;
        for (const Goap::Action& a : d.mActions)
        {
            for (const Goap::Fact& f : a.mEffects)
            {
                if (d.mSteps[a.mTag].mKind == StepKind::eUse && d.mSteps[a.mTag].mEntity == 9005u && f.mKey == Key::Switch(151))
                {
                    value = f.mValue;
                }
            }
        }
        return value;
    };
    // Not pulled yet: it stops them
    EXPECT_EQ(drills(1), 0);
    // Pulled: they are left off (it toggled them on again, as the gate had 144)
    EXPECT_EQ(drills(0), 0);
}

// (AE, saving them: the Mines' path 5, #10005 at 2937 led back behind the mine car of 2612 past the motion detector of
// 2825..2927: told from out of the beam, on its screen, as far from it as that goes)
TEST(BotDomain, ABlindMudokonLedBackPastABeamIsToldFromOutOfIt)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 1000, 100, 0));
    NavGraph g;
    g.Build(in);
    World world;
    BeamArea beam;
    beam.mX1 = 500;
    beam.mY1 = 80;
    beam.mX2 = 600;
    beam.mY2 = 104;
    beam.mDisable = 9;
    beam.mAlarm = 7;
    world.mBeamAreas.push_back(beam);
    const s32 mud = g.NodeAt(662, 100, false);
    ASSERT_GE(mud, 0);
    // Left of it, behind the car of 300: out of the beam by a cell, on its screen (375..749), the furthest such cell
    const s32 spot = Domain::BeamTalkSpot(g, world, mud, 662, 300, -1);
    ASSERT_GE(spot, 0);
    const NavNode& at = g.Nodes()[spot];
    EXPECT_LT(at.mX, 500 - 25);
    EXPECT_EQ(g.CameraOf(at.mX, at.mY - 5), g.CameraOf(662, 95));
    EXPECT_LT(at.mX, 400);
    // No beam between it and the car: told from by it as ever
    EXPECT_LT(Domain::BeamTalkSpot(g, world, mud, 662, 900, 1), 0);
    // Nor once the beam is turned off
    world.mSwitches[9] = 1;
    EXPECT_LT(Domain::BeamTalkSpot(g, world, mud, 662, 300, -1), 0);
}

// (AE, saving them: the Mines' path 4, the blind Mudokon of 562,2020 brought back up the lift of 400..476, which no
// switch brings down: Abe rides it to it)
TEST(BotDomain, ABlindMudokonRidesALiftAbeBringsToIt)
{
    NavGraph g;
    g.Build(WheelsOverALift());
    World world;
    Entity portal = MakeEntity(EntityKind::eBirdPortal, 20, 600, 80, 624, 104);
    portal.mRescuePortal = true;
    const s32 from = g.NodeAt(212, 300, false);
    ASSERT_GE(from, 0);
    std::vector<s32> way;
    // Up the lift: not without Abe to bring it
    EXPECT_FALSE(Domain::BlindWay(g, world, from, portal, false, way));
    ASSERT_TRUE(Domain::BlindWay(g, world, from, portal, false, way, true));
    bool ride = false;
    for (const s32 idx : way)
    {
        ride = ride || g.Edges()[idx].mKind == EdgeKind::eLift;
    }
    EXPECT_TRUE(ride);
    // It is brought down to the Mudokon's floor first
    const s32 bring = Domain::BlindLiftAway(g, world, way);
    ASSERT_GE(bring, 0);
    EXPECT_EQ(g.Nodes()[bring].mY, 300);
    EXPECT_FALSE(Domain::BlindWay(g, world, from, portal, true, way));
    // Once it is there, it is walked on and ridden up as things are
    world.mLifts.push_back({304, 371, 300});
    ASSERT_TRUE(Domain::BlindWay(g, world, from, portal, true, way));
    EXPECT_LT(Domain::BlindLiftAway(g, world, way), 0);
}

// (the Mines' path 4, secret 6: Lever#17002 of switch 170 opens and shuts the trap doors of 171 and 172 through a timer)
TEST(BotDomain, ATrapDoorsLeverIsFoundThroughATimer)
{
    World world;
    Entity lever = MakeEntity(EntityKind::eLever, 1, 100, 80, 176, 104);
    lever.mSwitch = 170;
    lever.mOp = 2;
    Entity timer = MakeEntity(EntityKind::eSwitchLogic, 2, 200, 80, 224, 104);
    timer.mSwitch = 171;
    timer.mInputs[0] = 170;
    timer.mHoldOnly = true;
    world.mEntities = {lever, timer};
    s32 leverSwitch = 0;
    const Entity* found = Domain::SwitchLever(world, 171, false, &leverSwitch);
    ASSERT_NE(found, nullptr);
    EXPECT_EQ(found->mId, 1u);
    EXPECT_EQ(leverSwitch, 170);
    ASSERT_NE(Domain::SwitchLever(world, 170, false, &leverSwitch), nullptr);
    EXPECT_EQ(leverSwitch, 170);
    // Nothing for another switch, nor for a lever that only sets it one way
    EXPECT_EQ(Domain::SwitchLever(world, 172, false, &leverSwitch), nullptr);
    world.mEntities[0].mOp = 0;
    EXPECT_EQ(Domain::SwitchLever(world, 171, false, &leverSwitch), nullptr);
}

TEST(BotDomain, APortalIsStoodByOnItsOwnSideOfAWall)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    in.mLines.push_back(Line(75, 0, 75, 100, 1));
    NavGraph g;
    g.Build(in);
    // Three cells to its left is behind the wall
    const Entity portal = MakeEntity(EntityKind::eBirdPortal, 20, 125, 80, 149, 104);
    const s32 node = Domain::UseNode(g, portal, nullptr);
    ASSERT_GE(node, 0);
    EXPECT_GT(g.Nodes()[node].mX, 137);
}

TEST(BotSweep, ADrillOverHisHeadStoodIsNoPartOfTheBrewerysCellsAndTheLiftUnderItIsRiddenThroughIt)
{
    NavGraph g;
    g.Build(Zulag7Shaft(true));
    const s32 low = g.NodeAt(987, 720, false);
    const s32 high = g.NodeAt(987, 460, false);
    ASSERT_GE(low, 0);
    ASSERT_GE(high, 0);
    EXPECT_FALSE(g.Nodes()[low].mLow);
    EXPECT_LT(g.Nodes()[low].mSweep, 0);
    EXPECT_FALSE(g.Nodes()[g.NodeAt(1037, 720, false)].mLow);
    ASSERT_TRUE(HasEdge(g, low, high, EdgeKind::eLift));
    for (const NavEdge& e : g.Edges())
    {
        if (e.mFrom == low && e.mTo == high && e.mKind == EdgeKind::eLift)
        {
            EXPECT_TRUE(GoToTask::LiftThroughSweep(g, e));
        }
    }
    // Elsewhere, as it was: low, rolled under, and no ride up from there
    NavGraph old;
    old.Build(Zulag7Shaft(false));
    EXPECT_TRUE(old.Nodes()[old.NodeAt(987, 720, false)].mLow);
    EXPECT_FALSE(HasEdge(old, old.NodeAt(987, 720, false), old.NodeAt(987, 460, false), EdgeKind::eLift));
    // A lift with no drill across its shaft
    NavInput plain = Zulag7Shaft(true);
    plain.mFeatures.pop_back();
    NavGraph p;
    p.Build(plain);
    for (const NavEdge& e : p.Edges())
    {
        if (e.mKind == EdgeKind::eLift)
        {
            EXPECT_FALSE(GoToTask::LiftThroughSweep(p, e));
        }
    }
}

// A fall past where a drill or a meat saw goes: clear only with it out of his way down while he goes by its height. A meat saw
// grinds where it is parked too (Rupture Farms' path 16, the fall 3637,795 -> 3562,1174 by the saw parked at 3572..3596,
// 1083..1106, fallen into twice leading #9008, dead at 3587,1104)
TEST(BotSweep, AFallPastASawsWayIsClearOnlyWithTheSawOutOfHisWayDown)
{
    World world;
    SweepAt saw;
    saw.mX1 = 3571;
    saw.mX2 = 3595;
    saw.mY1 = 1084;
    saw.mY2 = 1107;
    saw.mVertical = true;
    saw.mSign = -1;
    saw.mTravel = 52 * 256;
    saw.mOffset = 52 * 256;
    saw.mSpeed = 6 * 256;
    saw.mRest = 30;
    // a drill going down from the top as he goes off the edge
    saw.mPhase = 1;
    world.mSweeps.push_back(saw);
    EXPECT_FALSE(GoToTask::FallClear(world, 3637, 795, 3562, 1174, false, 0));
    // parked at the top for a long while yet
    world.mSweeps[0].mPhase = 0;
    world.mSweeps[0].mPause = 1000;
    EXPECT_TRUE(GoToTask::FallClear(world, 3637, 795, 3562, 1174, false, 0));
    // a meat saw parked there all the same: it grinds as it is
    world.mSweeps[0].mByMiddle = true;
    world.mSweeps[0].mWillStart = false;
    world.mSweeps[0].mSpeed = 0;
    EXPECT_FALSE(GoToTask::FallClear(world, 3637, 795, 3562, 1174, false, 0));
    EXPECT_FALSE(GoToTask::FallClear(world, 3637, 795, 3562, 1174, false, 300));
    // and beside his way down: clear
    EXPECT_TRUE(GoToTask::FallClear(world, 3637, 795, 3637, 1174, false, 0));
    world.mSweeps[0].mByMiddle = false;
    world.mSweeps[0].mWillStart = true;
    world.mSweeps[0].mSpeed = 6 * 256;
    // parked, and off down again as he goes by it
    world.mSweeps[0].mPause = 12;
    EXPECT_FALSE(GoToTask::FallClear(world, 3637, 795, 3562, 1174, false, 0));
    // going down, off to the side of his way down
    world.mSweeps[0].mPhase = 1;
    world.mSweeps[0].mX1 = 3700;
    world.mSweeps[0].mX2 = 3724;
    EXPECT_TRUE(GoToTask::FallClear(world, 3637, 795, 3562, 1174, false, 0));
    // going down, under where he lands
    world.mSweeps[0].mX1 = 3571;
    world.mSweeps[0].mX2 = 3595;
    world.mSweeps[0].mY1 = 1300;
    world.mSweeps[0].mY2 = 1320;
    EXPECT_TRUE(GoToTask::FallClear(world, 3637, 795, 3562, 1174, false, 0));
    // the fall later than now, given as late frames: the next stroke
    world.mSweeps[0].mY1 = 1084;
    world.mSweeps[0].mY2 = 1107;
    world.mSweeps[0].mPhase = 0;
    world.mSweeps[0].mPause = 60;
    EXPECT_TRUE(GoToTask::FallClear(world, 3637, 795, 3562, 1174, false, 0));
    EXPECT_FALSE(GoToTask::FallClear(world, 3637, 795, 3562, 1174, false, 50));
    // a stroke over where he stands, done before he goes: clear later (he is waited with where he stands, not falling)
    world.mSweeps[0].mX1 = 3630;
    world.mSweeps[0].mX2 = 3645;
    world.mSweeps[0].mY1 = 760;
    world.mSweeps[0].mY2 = 790;
    world.mSweeps[0].mPhase = 1;
    world.mSweeps[0].mRest = 1000;
    EXPECT_FALSE(GoToTask::FallClear(world, 3637, 795, 3562, 1174, false, 0));
    EXPECT_TRUE(GoToTask::FallClear(world, 3637, 795, 3562, 1174, false, 100));
}

// A lift ride through where a drill goes across the shaft: clear only with the drill off the shaft for as long as he and one
// beside him are at its height (p6/m/death)
TEST(BotSweep, ALiftRideThroughADrillsWayIsClearOnlyWithTheDrillAwayFromTheShaft)
{
    World world;
    SweepAt sweep;
    sweep.mX1 = 975;
    sweep.mX2 = 1000;
    sweep.mY1 = 637;
    sweep.mY2 = 657;
    sweep.mVertical = false;
    sweep.mSign = 1;
    sweep.mOffset = 0;
    sweep.mTravel = 100 * 256;
    sweep.mSpeed = 2 * 256;
    sweep.mPhase = 2;
    world.mSweeps.push_back(sweep);
    // Over the shaft as he goes up past it
    EXPECT_FALSE(GoToTask::RideClear(world, 987, 720, 460, false, 0));
    // Gone on past it, along the far side
    world.mSweeps[0].mX1 = 1100;
    world.mSweeps[0].mX2 = 1125;
    EXPECT_TRUE(GoToTask::RideClear(world, 987, 720, 460, false, 0));
    // Down from over it: clear until he is down at its height
    world.mSweeps[0].mX1 = 975;
    world.mSweeps[0].mX2 = 1000;
    EXPECT_FALSE(GoToTask::RideClear(world, 987, 600, 720, false, 0));
    // A ride that never comes to its height
    EXPECT_TRUE(GoToTask::RideClear(world, 987, 380, 460, false, 0));
}

TEST(BotSlogs, TheSlogsOfTheNextScreenShutTheStretchTheyFollowOntoUntilTheShrykullZapsThem)
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = true;
    in.mLines.push_back(Line(0, 100, 749, 100, 0));
    NavGraph g;
    g.Build(in);
    World world = Zulag7Slogs();
    const s32 sw = World::SlogFloorSwitch(100, 1);
    const auto onto = Domain::SlogsFollowOnto(g, world);
    ASSERT_EQ(onto.size(), 1u);
    EXPECT_EQ(onto[0].first, sw);
    ASSERT_EQ(onto[0].second.size(), 1u);
    EXPECT_EQ(onto[0].second[0], 7u);
    const auto zaps = [](const Domain& d, s32 stretch)
    {
        bool found = false;
        for (const Goap::Action& a : d.mActions)
        {
            found = found || (a.mName.rfind("Zap the screen", 0) == 0 && std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Switch(stretch), 1}) != a.mEffects.end());
        }
        return found;
    };
    // Without the power: shut, and nothing opens it
    {
        const Domain d = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr, false, true);
        EXPECT_EQ(d.mStart.Get(Key::Switch(sw)), 0);
        EXPECT_FALSE(zaps(d, sw));
    }
    // With it: the zap of their screen
    world.mShrykull = true;
    {
        const Domain d = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr, false, true);
        EXPECT_EQ(d.mStart.Get(Key::Switch(sw)), 0);
        EXPECT_TRUE(zaps(d, sw));
    }
    // The same in any level
    world.mBrewery = false;
    {
        const Domain d = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr, false, true);
        EXPECT_EQ(d.mStart.Get(Key::Switch(sw)), 0);
        EXPECT_TRUE(zaps(d, sw));
    }
    world.mBrewery = true;
    // Gone, nothing holds the stretch
    world.mEntities[0].mGone = true;
    EXPECT_TRUE(Domain::SlogsFollowOnto(g, world).empty());
    world.mEntities[0].mGone = false;
    // A floor with a slam door across it is the gates' (PenGates)
    NavFeature door = Feature(FeatureKind::eBarrier, 360, 40, 370, 100);
    door.mSolid = true;
    door.mSwitch = 50;
    in.mFeatures.push_back(door);
    NavGraph gated;
    gated.Build(in);
    EXPECT_TRUE(Domain::SlogsFollowOnto(gated, world).empty());
}

TEST(BotNav, ALiftsShaftIsHoppedWhileTheLiftIsAway)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 300, 100, 0));
    in.mLines.push_back(Line(375, 100, 700, 100, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 300, 100, 375, 124));
    NavFeature ledge = Feature(FeatureKind::eEdge, 375, 100, 399, 124);
    ledge.mA = 1;
    in.mFeatures.push_back(ledge);
    NavGraph g;
    g.Build(in);
    const s32 from = g.NodeAt(287, 100, false);
    const s32 to = g.NodeAt(387, 100, false);
    ASSERT_GE(from, 0);
    ASSERT_GE(to, 0);
    bool hop = false;
    for (const NavEdge& e : g.Edges())
    {
        hop = hop || (e.mFrom == from && e.mTo == to && e.mKind == EdgeKind::eHop && e.mShaft == 0);
    }
    EXPECT_TRUE(hop);

    // The lift is where it starts until it is seen somewhere else
    World world;
    EXPECT_TRUE(world.LiftAtStop(300, 375, 100, true));
    EXPECT_FALSE(world.LiftAtStop(300, 375, 100, false));
    world.mLiftsSeen.push_back({304, 371, 300});
    EXPECT_FALSE(world.LiftAtStop(300, 375, 100, true));
    world.mLifts.push_back({304, 371, 100});
    EXPECT_TRUE(world.LiftAtStop(300, 375, 100, false));
    // (a lift of another shaft that only partly overlaps this one is not this one's)
    World two;
    two.mLifts.push_back({354, 421, 100});
    EXPECT_FALSE(two.LiftAtStop(300, 375, 100, false));
    EXPECT_TRUE(two.LiftAtStop(300, 375, 100, true));
    EXPECT_TRUE(two.LiftAtStop(350, 425, 100, false));
}

TEST(BotSweep, ARollFitsUnderADrillWhereAWalkNeverDoes)
{
    // A drill that comes down on the cell at 412, with a stroke so short it is never above a standing head
    NavInput in;
    in.mLines.push_back(Line(0, 100, 800, 100, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eSweep, 400, 20, 424, 104));
    NavGraph g;
    g.Build(in);
    World world;
    SweepAt sweep;
    sweep.mId = 9;
    sweep.mVertical = true;
    sweep.mSign = -1;
    sweep.mTravel = 70 * 256;
    sweep.mSpeed = 5 * 256;
    sweep.mPhase = 2;
    sweep.mOffset = 0;
    sweep.mX1 = 400;
    sweep.mX2 = 424;
    sweep.mY1 = 94;
    sweep.mY2 = 100;
    world.mSweeps.push_back(sweep);
    std::vector<s32> path;
    ASSERT_TRUE(g.FindPath(g.NodeAt(387, 100, false), g.NodeAt(437, 100, false), [](const NavEdge& e)
                           { return e.mCost; }, path));
    bool walks = false;
    bool rolls = false;
    for (s32 late = 0; late < 30; late++)
    {
        walks = walks || GoToTask::SweepsClear(g, world, path, path.size(), late, false);
        rolls = rolls || GoToTask::SweepsClear(g, world, path, path.size(), late, true);
    }
    EXPECT_FALSE(walks);
    EXPECT_TRUE(rolls);
}

TEST(BotSweep, AMeatSawThatNeverRestsIsRolledUnderBothWaysInARunThatSavesThem)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mLines.push_back(Line(0, 100, 800, 100, 0));
    // (the map's box of the saw, as path 18's 6471..6495 is to the cells 6459, 6484, 6509: the graph's cells are 390, 415, 440)
    in.mFeatures.push_back(Feature(FeatureKind::eSweep, 402, 41, 426, 130));
    NavGraph g;
    g.Build(in);
    World world;
    SweepAt saw;
    saw.mId = 9;
    saw.mVertical = true;
    saw.mSign = -1;
    saw.mTravel = 65 * 256;
    saw.mOffset = 65 * 256;
    saw.mSpeed = 6 * 256;
    saw.mPhase = 0;
    saw.mPause = 0;
    saw.mRest = 0;
    saw.mWillStart = true;
    saw.mX1 = 396; // (the live box: 6 left of the map's)
    saw.mX2 = 422;
    saw.mY1 = 11; // (parked: bottom 65 over the floor)
    saw.mY2 = 35;
    saw.mByMiddle = true;
    world.mSweeps.push_back(saw);
    std::vector<s32> left, right;
    ASSERT_TRUE(g.FindPath(g.NodeAt(437, 100, false), g.NodeAt(387, 100, false), [](const NavEdge& e)
                           { return e.mCost; }, left));
    ASSERT_TRUE(g.FindPath(g.NodeAt(387, 100, false), g.NodeAt(437, 100, false), [](const NavEdge& e)
                           { return e.mCost; }, right));
    ASSERT_EQ(left.size(), 2u);
    const auto any = [&](const NavGraph& nav, const std::vector<s32>& path, bool rolled)
    {
        bool ok = false;
        for (s32 late = 0; late < 23; late++)
        {
            ok = ok || GoToTask::SweepsClear(nav, world, path, path.size(), late, rolled);
        }
        return ok;
    };
    EXPECT_TRUE(any(g, right, true));  // (as before)
    EXPECT_TRUE(any(g, left, true));   // (the fix: false before it)
    EXPECT_FALSE(any(g, left, false)); // (walked: never, it is 17 + 9 frames under it)
    // (a run that only gets through, and AE: the old test, never clear to the left)
    NavInput anyIn = in;
    anyIn.mSaves = false;
    NavGraph ga;
    ga.Build(anyIn);
    std::vector<s32> leftAny;
    ASSERT_TRUE(ga.FindPath(ga.NodeAt(437, 100, false), ga.NodeAt(387, 100, false), [](const NavEdge& e)
                            { return e.mCost; }, leftAny));
    EXPECT_FALSE(any(ga, leftAny, true));
    // (and a sweep that is no meat saw, in a run that saves them: the old test too)
    world.mSweeps[0].mByMiddle = false;
    EXPECT_FALSE(any(g, left, true));
}

TEST(BotDomain, WheelsThatStayOnAreTurnedOneAfterTheOther)
{
    // Mines path 6: three wheels and a syncer on a slam door, and nobody to help
    NavGraph g;
    g.Build(CorridorWithDoor());
    World world = TwoWheels();
    world.mEntities[0].mHoldOnly = false;
    world.mEntities[1].mHoldOnly = false;
    const Domain domain = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr);
    const Goap::Plan plan = Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}}, domain.mActions);
    ASSERT_TRUE(plan.mFound) << plan.mMiss << "\n" << domain.Text();
    s32 uses = 0;
    for (s32 step : plan.mSteps)
    {
        uses += domain.mSteps[domain.mActions[step].mTag].mKind == StepKind::eUse ? 1 : 0;
    }
    EXPECT_EQ(uses, 2);
}

TEST(BotNav, ATeleporterIsAWayToTheOneItLeadsTo)
{
    // A half size floor with a teleporter that leads to one on the full size floor below (Mines path 10)
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(0, 100, 200, 100, 4));
    in.mLines.push_back(Line(0, 300, 400, 300, 0));
    NavFeature up = Feature(FeatureKind::eTeleporter, 87, 80, 100, 104);
    up.mHalf = true;
    up.mA = 0;
    up.mB = 1;
    up.mSwitch = 217;
    up.mCamera = 26;
    up.mDestCamera = 26;
    in.mFeatures.push_back(up);
    NavFeature down = Feature(FeatureKind::eTeleporter, 300, 280, 324, 304);
    down.mA = 1;
    down.mB = 0;
    down.mSwitch = 218;
    down.mCamera = 26;
    down.mDestCamera = 26;
    in.mFeatures.push_back(down);
    NavGraph g;
    g.Build(in);

    const s32 to = g.NodeAt(312, 300, false);
    ASSERT_GE(to, 0);
    s32 from = -1;
    for (const NavEdge& e : g.Edges())
    {
        if (e.mKind == EdgeKind::eTeleport && e.mTo == to)
        {
            from = e.mFrom;
        }
    }
    ASSERT_GE(from, 0);
    EXPECT_TRUE(g.Nodes()[from].mHalf);
    EXPECT_TRUE(up.Contains(g.Nodes()[from].mX, g.Nodes()[from].mY));
    // And the two floors are one way round joined: there's a route across
    std::vector<s32> path;
    EXPECT_TRUE(g.FindPath(g.NodeAt(12, 100, true), to, nullptr, path));
}

TEST(BotNav, TheWayOutCanBeACrawl)
{
    // The floor goes on under a 40 high ceiling, and the path ends in there (Mines path 6)
    NavInput in;
    in.mLines.push_back(Line(0, 100, 300, 100, 0));
    in.mLines.push_back(Line(200, 60, 300, 60, 3));
    in.mLines.push_back(Line(200, 0, 200, 60, 2));
    NavFeature out = Feature(FeatureKind::ePathExit, 225, 80, 400, 200);
    out.mAnyScale = true;
    out.mDestPath = 2;
    out.mDestLevel = 3;
    in.mFeatures.push_back(out);
    NavGraph g;
    g.Build(in);

    const s32 under = g.NodeAt(237, 100, false);
    ASSERT_GE(under, 0);
    EXPECT_TRUE(g.Nodes()[under].mLow);
    bool found = false;
    for (const NavExit& x : g.Exits())
    {
        found = found || (x.mNode >= 0 && g.Nodes()[x.mNode].mLow && g.Input().mFeatures[x.mFeature].mKind == FeatureKind::ePathExit);
    }
    EXPECT_TRUE(found);
}

TEST(BotNav, ATeleporterItsPlateSetsOffIsTakenFromThePlate)
{
    // The Mudanchee trial: a teleporter three cells wide with a foot switch in the middle of it that sets it
    // off. Stood beside the plate nothing happens.
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(0, 300, 400, 300, 0));
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    NavFeature tele = Feature(FeatureKind::eTeleporter, 100, 220, 175, 304);
    tele.mA = 0;
    tele.mB = 1;
    tele.mSwitch = 195;
    tele.mCamera = 5;
    tele.mDestCamera = 5;
    in.mFeatures.push_back(tele);
    NavFeature out = Feature(FeatureKind::eTeleporter, 300, 20, 374, 104);
    out.mA = 1;
    out.mB = 0;
    out.mCamera = 5;
    out.mDestCamera = 5;
    in.mFeatures.push_back(out);
    NavFeature plate = Feature(FeatureKind::ePlate, 125, 280, 149, 304);
    plate.mSwitch = 195;
    in.mFeatures.push_back(plate);
    NavGraph g;
    g.Build(in);

    const s32 to = g.NodeAt(337, 100, false);
    ASSERT_GE(to, 0);
    EXPECT_TRUE(HasEdge(g, g.NodeAt(137, 300, false), to, EdgeKind::eTeleport));
    EXPECT_FALSE(HasEdge(g, g.NodeAt(112, 300, false), to, EdgeKind::eTeleport));
    EXPECT_FALSE(HasEdge(g, g.NodeAt(162, 300, false), to, EdgeKind::eTeleport));
}

TEST(BotNav, ATeleporterPutsHimOnTheFloorInItsBox)
{
    // The Mudanchee trial: one teleporter right under the floor of the one that leads to it. Where he comes out is
    // the floor in its box, not the floor its top touches.
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    in.mLines.push_back(Line(0, 200, 400, 200, 0));
    NavFeature up = Feature(FeatureKind::eTeleporter, 100, 20, 175, 100);
    up.mA = 0;
    up.mB = 1;
    up.mCamera = 5;
    up.mDestCamera = 5;
    in.mFeatures.push_back(up);
    NavFeature down = Feature(FeatureKind::eTeleporter, 100, 116, 175, 206);
    down.mA = 1;
    down.mB = 2;
    down.mCamera = 5;
    down.mDestCamera = 5;
    in.mFeatures.push_back(down);
    NavGraph g;
    g.Build(in);

    const s32 from = g.NodeAt(137, 100, false);
    const s32 to = g.NodeAt(137, 200, false);
    ASSERT_GE(from, 0);
    ASSERT_GE(to, 0);
    EXPECT_TRUE(HasEdge(g, from, to, EdgeKind::eTeleport));
}

TEST(BotNav, RolledOffOverAGapHeComesDownOnTheFloorBeyond)
{
    // The Mudanchee trial: the upper floor ends under a low wall with a pit below its end, and the floor a level
    // down starts two cells further out. Rolled off he clears the pit (measured: off 587,360, down on 662,460).
    NavInput in;
    in.mLines.push_back(Line(0, 100, 200, 100, 0));
    in.mLines.push_back(Line(150, 60, 200, 60, 3));
    in.mLines.push_back(Line(150, 0, 150, 60, 2));
    in.mLines.push_back(Line(250, 200, 500, 200, 0));
    NavGraph g;
    g.Build(in);

    const s32 under = g.NodeAt(187, 100, false);
    const s32 beyond = g.NodeAt(262, 200, false);
    ASSERT_GE(under, 0);
    ASSERT_GE(beyond, 0);
    EXPECT_TRUE(g.Nodes()[under].mLow);
    EXPECT_TRUE(HasEdge(g, under, beyond, EdgeKind::eFall));
    // (walked off the end of a floor with room to stand he comes straight down, into the pit: no way)
    NavInput open;
    open.mLines.push_back(Line(0, 100, 200, 100, 0));
    open.mLines.push_back(Line(250, 200, 500, 200, 0));
    NavGraph h;
    h.Build(open);
    EXPECT_FALSE(HasEdge(h, h.NodeAt(187, 100, false), h.NodeAt(262, 200, false), EdgeKind::eFall));
}

TEST(BotNav, TheWayOutCanBeADropOffTheEndOfAFloor)
{
    // The Mudanchee trial's first path ends in a drop: the next path begins under the end of the last floor
    NavInput in;
    in.mLines.push_back(Line(0, 100, 200, 100, 0));
    NavFeature out = Feature(FeatureKind::ePathExit, 150, 160, 330, 280);
    out.mAnyScale = true;
    out.mDestPath = 10;
    out.mDestLevel = 3;
    in.mFeatures.push_back(out);
    NavGraph g;
    g.Build(in);

    const s32 end = g.NodeAt(187, 100, false);
    ASSERT_GE(end, 0);
    s32 exits = 0;
    for (const NavExit& x : g.Exits())
    {
        if (x.mNode >= 0 && g.Input().mFeatures[x.mFeature].mKind == FeatureKind::ePathExit)
        {
            exits++;
            EXPECT_EQ(x.mNode, end);
        }
    }
    EXPECT_EQ(exits, 1);
}

TEST(BotNav, FromALedgeTheHoistOfTheLedgeAcrossIsCaughtAtARunningJump)
{
    // The Mudanchee trial's last room: two ledges a level over the floor, five cells apart, each with a hoist at
    // its inner end. The left one is three cells long, too short for the run-up a jump to a landing wants.
    NavInput in;
    in.mLines.push_back(Line(0, 200, 300, 200, 0));
    in.mLines.push_back(Line(0, 100, 75, 100, 0));
    in.mLines.push_back(Line(175, 100, 300, 100, 0));
    NavFeature left = Feature(FeatureKind::eHoist, 50, 100, 75, 200);
    left.mDir = 0;
    in.mFeatures.push_back(left);
    NavFeature right = Feature(FeatureKind::eHoist, 175, 100, 199, 200);
    right.mDir = 1;
    in.mFeatures.push_back(right);
    NavGraph g;
    g.Build(in);

    const s32 from = g.NodeAt(37, 100, false);
    const s32 to = g.NodeAt(187, 100, false);
    ASSERT_GE(from, 0);
    ASSERT_GE(to, 0);
    const NavEdge* over = FindEdge(g, from, to, EdgeKind::eRunJump);
    ASSERT_NE(over, nullptr);
    EXPECT_EQ(over->mX, 62);
    EXPECT_FALSE(over->mLeft);
    // And back: off at 187 to the hoist at 62
    const NavEdge* back = FindEdge(g, g.NodeAt(212, 100, false), g.NodeAt(62, 100, false), EdgeKind::eRunJump);
    ASSERT_NE(back, nullptr);
    EXPECT_EQ(back->mX, 187);
    EXPECT_TRUE(back->mLeft);
    // Not with a hoist that faces the other way at the far end: there is nothing to catch
    in.mFeatures[1].mDir = 0;
    NavGraph h;
    h.Build(in);
    EXPECT_EQ(FindEdge(h, h.NodeAt(37, 100, false), h.NodeAt(187, 100, false), EdgeKind::eRunJump), nullptr);
}

TEST(BotVault, ATeleporterMadeOfSwitchesWantsTheOthersOnFirst)
{
    // The Mudanchee trial: the teleporter to the last room has a switch that is on when three locks are slapped
    // and the plate in it is stood on. The plate is his to step on; the locks have to be done before.
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(0, 300, 400, 300, 0));
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    NavFeature tele = Feature(FeatureKind::eTeleporter, 100, 220, 175, 304);
    tele.mA = 0;
    tele.mB = 1;
    tele.mSwitch = 197;
    tele.mCamera = 5;
    tele.mDestCamera = 5;
    in.mFeatures.push_back(tele);
    NavFeature out = Feature(FeatureKind::eTeleporter, 300, 20, 374, 104);
    out.mA = 1;
    // (one way: the room it leads to is another part of the path)
    out.mB = 2;
    out.mCamera = 5;
    out.mDestCamera = 5;
    in.mFeatures.push_back(out);
    NavGraph g;
    g.Build(in);
    World world;
    Entity logic = MakeEntity(EntityKind::eSwitchLogic, 1, 0, 0, 24, 24);
    logic.mSwitch = 197;
    logic.mInputs[0] = 198;
    logic.mInputs[1] = 154;
    logic.mInputs[2] = 159;
    world.mEntities.push_back(logic);
    Entity plate = MakeEntity(EntityKind::eFootSwitch, 2, 125, 280, 149, 304);
    plate.mSwitch = 159;
    world.mEntities.push_back(plate);

    s32 crossings = 0;
    for (const Goap::Action& a : Domain::Build(g, world, g.NodeAt(12, 300, false), nullptr).mActions)
    {
        if (a.mName.rfind("Cross teleport", 0) != 0)
        {
            continue;
        }
        crossings++;
        const auto wants = [&a](s32 sw)
        {
            return std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Switch(sw), 1}) != a.mPre.end();
        };
        EXPECT_TRUE(wants(198)) << a.mName;
        EXPECT_TRUE(wants(154)) << a.mName;
        EXPECT_FALSE(wants(159)) << a.mName;
    }
    EXPECT_GT(crossings, 0);
}

TEST(BotTasks, ABeamThatWaitsAtItsEndLeavesTimeForAStep)
{
    // A motion detector's beam, 20 wide, that goes between 925 and 1075 at 8 a frame and waits 16 frames at
    // each end. It has just got to the right end.
    World world;
    BeamAt beam;
    beam.mX1 = 1065;
    beam.mX2 = 1085;
    beam.mY1 = 700;
    beam.mY2 = 720;
    beam.mMinX = 925;
    beam.mMaxX = 1075;
    beam.mVel256 = -8 * 256;
    beam.mPause = 16;
    beam.mEndPause = 16;
    world.mBeams.push_back(beam);

    // A sneaked cell at 1012 (13 frames) is over before it has come back that far
    EXPECT_TRUE(world.BeamClear(1012, 720, false, -1, 25, 13));
    // Without the wait it would be on him
    world.mBeams[0].mPause = 0;
    EXPECT_FALSE(world.BeamClear(1012, 720, false, -1, 25, 13));
    // Under it he keeps still whatever it does
    world.mBeams[0].mPause = 16;
    EXPECT_FALSE(world.BeamClear(1070, 720, false, -1, 25, 13));
    // Another floor, another size: not his beam
    EXPECT_TRUE(world.BeamClear(1070, 500, false, -1, 25, 13));
    EXPECT_TRUE(world.BeamClear(1070, 720, true, -1, 25, 13));
}

TEST(BotTasks, ABeamThatIsCarriedAboutMayBeNearerByWhatItsCarrierMoves)
{
    // A Greeter's beam, 20 wide, that waits at the end of its sweep 28 from where he stands. The Greeter goes 3
    // a frame, and which way is its own business.
    World world;
    BeamAt beam;
    beam.mX1 = 1040;
    beam.mX2 = 1060;
    beam.mY1 = 700;
    beam.mY2 = 720;
    beam.mMinX = 900;
    beam.mMaxX = 1050;
    beam.mVel256 = -2 * 256;
    beam.mPause = 16;
    beam.mEndPause = 16;
    world.mBeams.push_back(beam);

    // Fixed where it is, a turn on the spot at 1012 (12 frames) is clear of it
    EXPECT_TRUE(world.BeamClear(1012, 720, false, 0, 0, 12));
    // Carried, it may be 36 nearer by the end of the turn: not clear
    world.mBeams[0].mDrift256 = 3 * 256;
    EXPECT_FALSE(world.BeamClear(1012, 720, false, 0, 0, 12));
    // From further off the same turn is
    EXPECT_TRUE(world.BeamClear(962, 720, false, 0, 0, 12));
    // and something shorter where he was is: it has not had the time
    EXPECT_TRUE(world.BeamClear(1012, 720, false, 0, 0, 5));
    // nor has it at the start of a run away from it, which outpaces it
    EXPECT_TRUE(world.BeamClear(1012, 720, false, -1, 100, 12));
}

TEST(BotTasks, ASligCannotShootBeforeItHasWalkedItsBeat)
{
    // A half size Slig that walks 1275 to 1550 and waits 85 frames before it shoots at what it sees. The
    // lever is at 1742, on the screen that starts at 1500.
    SligAt slig;
    slig.mHalf = true;
    slig.mX = 1404;
    slig.mBeatMin = 1275;
    slig.mBeatMax = 1550;
    slig.mSightDelay = 85;
    // Walking away: to the end of its beat, back to that screen, and its wait (1.2 pixels a frame)
    slig.mFacingLeft = true;
    EXPECT_EQ(slig.FramesUntilSees(1742, 1500, 1875), (129 + 225) * 10 / 12 + 85);
    // Coming: only as far as the screen
    slig.mFacingLeft = false;
    EXPECT_EQ(slig.FramesUntilSees(1742, 1500, 1875), 96 * 10 / 12 + 85);
    // What is on its beat it can come upon at any time, and a beat not known can't be counted on
    EXPECT_EQ(slig.FramesUntilSees(1400, 1125, 1500), 0);
    slig.mBeatMin = 0;
    slig.mBeatMax = 0;
    EXPECT_EQ(slig.FramesUntilSees(1742, 1500, 1875), 0);
}

TEST(BotDomain, AnAoSligsBeatOverAScreensEdgeIsMeasuredAlongItsFloor)
{
    // AO's cameras are 1024 apart in the world and a floor's cells span 240..640 of each: a walk off 615 goes on at
    // 1264. The Rupture Farms return's path 14: the Slig of 490..1414 on the floor of the lever at 1539, its screen
    // 1024..2047. Walking left from 1380 it was back on the lever's screen some 240 frames on, where the world's x
    // said 629: shot as he came away from the lever, at 1552 each time.
    NavInput in;
    in.mIsAe = false;
    in.mLines.push_back(Line(240, 215, 640, 215, 0));
    in.mLines.push_back(Line(1264, 215, 1664, 215, 0));
    NavGraph nav;
    nav.Build(in);
    // Along the floor: the screens' cells end to end, the gap past them counted as nothing
    EXPECT_EQ(nav.AlongX(240, false), 0);
    EXPECT_EQ(nav.AlongX(615, false), 375);
    EXPECT_EQ(nav.AlongX(1264, false), 400);
    EXPECT_EQ(nav.AlongX(1242, false), 400);
    EXPECT_EQ(nav.AlongX(1539, false), 675);
    EXPECT_EQ(nav.AlongX(640, false), nav.AlongX(1264, false));
    SligAt slig;
    slig.mX = 1380;
    slig.mY = 215;
    slig.mFacingLeft = true;
    slig.mBeatMin = 490;
    slig.mBeatMax = 1414;
    slig.mSightDelay = 46;
    // To its beat's end at 490 and back to the lever's screen: 266 + 150 along the floor, not 890 + 509 in x
    EXPECT_EQ(slig.FramesUntilSees(1539, 999, 2072), (890 + 509) * 10 / 24 + 46);
    EXPECT_EQ(Domain::FramesUntilSees(nav, slig, 1539, 999, 2072), (266 + 150) * 10 / 24 + 46);
    // Coming from the screen before: 37 from its edge, where the world's x has it 396 off
    slig.mX = 603;
    slig.mFacingLeft = false;
    EXPECT_EQ(Domain::FramesUntilSees(nav, slig, 1539, 999, 2072), 37 * 10 / 24 + 46);
    // AE's floors are where their x is
    in.mIsAe = true;
    NavGraph ae;
    ae.Build(in);
    EXPECT_EQ(ae.AlongX(1539, false), 1539);
    EXPECT_EQ(Domain::FramesUntilSees(ae, slig, 1539, 999, 2072), slig.FramesUntilSees(1539, 999, 2072));
}

TEST(BotDomain, TheMineCarNeedsTheDoorsAcrossItsTrackOpen)
{
    // A floor with the car's own floor 20 over it, a slam door across both, the car on the right of it
    NavInput in;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    in.mLines.push_back(Line(0, 80, 400, 80, 11));
    NavFeature door = Feature(FeatureKind::eBarrier, 200, 80, 224, 104);
    door.mSwitch = 219;
    door.mStartClosed = true;
    in.mFeatures.push_back(door);
    NavGraph g;
    g.Build(in);
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eMineCar, 7, 300, 80, 324, 100));
    const Domain domain = Domain::Build(g, world, g.NodeAt(312, 100, false), nullptr);

    bool ride = false;
    for (const Goap::Action& a : domain.mActions)
    {
        if (domain.mSteps[a.mTag].mKind != StepKind::eRide)
        {
            continue;
        }
        ride = true;
        bool needsDoor = false;
        for (const Goap::Fact& f : a.mPre)
        {
            needsDoor = needsDoor || f == Goap::Fact{Key::Switch(219), 1};
        }
        EXPECT_TRUE(needsDoor) << a.mName;
    }
    EXPECT_TRUE(ride) << domain.Text();
}

TEST(BotDomain, SavingMudokonsTheCarIsRiddenToAStretchOfItsFloorWalledOffForHimToo)
{
    // The Mines' path 5: a car floor with walls across his floor at 300 and 600; the middle stretch has no end of the
    // car's floor in it, so only riding to it as a stretch gets him there
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(0, 100, 900, 100, 0));
    in.mLines.push_back(Line(0, 80, 900, 80, 11));
    in.mLines.push_back(Line(300, 0, 300, 200, 1));
    in.mLines.push_back(Line(600, 0, 600, 200, 1));
    NavGraph g;
    g.Build(in);
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eMineCar, 7, 100, 80, 124, 100));
    const s32 middle = g.NodeAt(450, 100, false);
    ASSERT_GE(middle, 0);
    for (const bool saves : {false, true})
    {
        const Domain domain = Domain::Build(g, world, g.NodeAt(112, 100, false), nullptr, false, saves);
        bool toMiddle = false;
        // (and on from there to the far end, where the car was left: he can't get into the middle but by car)
        bool onFromMiddle = false;
        for (const Goap::Action& a : domain.mActions)
        {
            const DomainStep& step = domain.mSteps[a.mTag];
            toMiddle = toMiddle || (step.mKind == StepKind::eRide && domain.mRegions[step.mEdge] == domain.mRegions[middle]);
            bool fromMiddle = false;
            for (const Goap::Fact& f : a.mPre)
            {
                fromMiddle = fromMiddle || (f.mKey == Key::kRegion && f.mValue == domain.mRegions[middle] + 1);
            }
            onFromMiddle = onFromMiddle || (step.mKind == StepKind::eRide && fromMiddle && g.Nodes()[step.mEdge].mX > 600);
        }
        EXPECT_EQ(toMiddle, saves) << domain.Text();
        EXPECT_EQ(onFromMiddle, saves) << domain.Text();
    }
}

TEST(BotDomain, SavingMudokonsTheCarIsRiddenOnFromAStretchWhoseOnlyWayInOnFootIsFromNowhere)
{
    // The Mines' path 5: the floor under the ceiling the car hangs from, with a ledge over it that a fall goes from into the
    // stretch, and nothing leads to the ledge. Ridden to the stretch (dropped onto it), the car is ridden on from there.
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(0, 100, 900, 100, 0));
    in.mLines.push_back(Line(0, 80, 900, 80, 11));
    in.mLines.push_back(Line(300, 0, 300, 200, 1));
    in.mLines.push_back(Line(600, 0, 600, 200, 1));
    in.mLines.push_back(Line(300, 40, 350, 40, 0));
    NavGraph g;
    g.Build(in);
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eMineCar, 7, 100, 80, 124, 100));
    const s32 middle = g.NodeAt(450, 100, false);
    const s32 ledge = g.NodeAt(312, 40, false);
    ASSERT_GE(middle, 0);
    ASSERT_GE(ledge, 0);
    const Domain domain = Domain::Build(g, world, g.NodeAt(112, 100, false), nullptr, false, true);
    // (the way in from the ledge is there)
    bool fromLedge = false;
    for (const NavEdge& e : g.Edges())
    {
        fromLedge = fromLedge || (domain.mRegions[e.mFrom] == domain.mRegions[ledge] && domain.mRegions[e.mTo] == domain.mRegions[middle]);
    }
    ASSERT_TRUE(fromLedge) << domain.Text();
    bool onFromMiddle = false;
    for (const Goap::Action& a : domain.mActions)
    {
        const DomainStep& step = domain.mSteps[a.mTag];
        const bool fromMiddle = std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::kRegion, domain.mRegions[middle] + 1}) != a.mPre.end();
        onFromMiddle = onFromMiddle || (step.mKind == StepKind::eRide && fromMiddle && g.Nodes()[step.mEdge].mX > 600);
    }
    EXPECT_TRUE(onFromMiddle) << domain.Text();
}

TEST(BotDomain, SavingMudokonsTheCarIsRiddenToWhereItCanStandInAStretch)
{
    // The Mines' path 5: the stretch by the portal of 3312, with the wall of the car's track at 3325: the car goes up it from
    // 13 short of it, so the stretch is ridden to the cell of it that is further off than that
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(0, 100, 900, 100, 0));
    in.mLines.push_back(Line(0, 80, 900, 80, 11));
    in.mLines.push_back(Line(300, 0, 300, 200, 1));
    in.mLines.push_back(Line(600, 0, 600, 200, 1));
    in.mLines.push_back(Line(575, -100, 575, 200, 12));
    NavGraph g;
    g.Build(in);
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eMineCar, 7, 100, 80, 124, 100));
    const s32 middle = g.NodeAt(450, 100, false);
    ASSERT_GE(middle, 0);
    ASSERT_GE(g.NodeAt(587, 100, false), 0);
    const Domain domain = Domain::Build(g, world, g.NodeAt(112, 100, false), nullptr, false, true);
    bool toMiddle = false;
    for (const Goap::Action& a : domain.mActions)
    {
        const DomainStep& step = domain.mSteps[a.mTag];
        if (step.mKind == StepKind::eRide && domain.mRegions[step.mEdge] == domain.mRegions[middle])
        {
            toMiddle = true;
            EXPECT_EQ(g.Nodes()[step.mEdge].mX, 562) << a.mName;
        }
    }
    EXPECT_TRUE(toMiddle) << domain.Text();
}

TEST(BotDomain, SavingMudokonsAeTheCarBlowsUpTheUxbsItIsDrivenOver)
{
    // The Mines' path 5: the three UXBs by the portal of 3312, "use the car to blow up the three UXBs on the right by the
    // bird portal". Saving them, the ride past one gives it as off; not one behind the car, nor without saves.
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(0, 100, 900, 100, 0));
    in.mLines.push_back(Line(0, 80, 900, 80, 11));
    in.mLines.push_back(Line(300, 0, 300, 200, 1));
    in.mLines.push_back(Line(600, 0, 600, 200, 1));
    NavGraph g;
    g.Build(in);
    for (const bool saves : {false, true})
    {
        World world;
        world.mEntities.push_back(MakeEntity(EntityKind::eMineCar, 7, 100, 80, 124, 100));
        Entity uxb = MakeEntity(EntityKind::eUxb, 4000, 438, 80, 462, 104);
        uxb.mSwitch = World::HazardSwitch(uxb.mId);
        world.mEntities.push_back(uxb);
        Entity behind = MakeEntity(EntityKind::eUxb, 4001, 38, 80, 62, 104);
        behind.mSwitch = World::HazardSwitch(behind.mId);
        world.mEntities.push_back(behind);
        const Domain domain = Domain::Build(g, world, g.NodeAt(112, 100, false), nullptr, false, saves);
        s32 rides = 0;
        for (const Goap::Action& a : domain.mActions)
        {
            const DomainStep& step = domain.mSteps[a.mTag];
            if (step.mKind != StepKind::eRide || a.mName.find(" on from ") != std::string::npos)
            {
                continue;
            }
            const bool past = g.Nodes()[step.mEdge].mX > 450;
            rides += past ? 1 : 0;
            const auto gives = [&a](u32 id)
            {
                return std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Switch(World::HazardSwitch(id)), 1}) != a.mEffects.end();
            };
            EXPECT_EQ(gives(4000), saves && past) << a.mName;
            EXPECT_EQ(gives(4001), saves && g.Nodes()[step.mEdge].mX < 50) << a.mName;
        }
        EXPECT_GE(rides, 1) << domain.Text();
    }
}

TEST(BotDomain, SavingMudokonsAeTheCarIsNotRiddenAtTheBlindMudokonJustLedBehindIt)
{
    // The Mines' path 5: #9000 led back to 2212 from the car of 2287. Saving them, it isn't ridden that way, only on.
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(0, 100, 900, 100, 0));
    in.mLines.push_back(Line(0, 80, 900, 80, 11));
    in.mLines.push_back(Line(300, 0, 300, 200, 1));
    in.mLines.push_back(Line(600, 0, 600, 200, 1));
    NavGraph g;
    g.Build(in);
    for (const bool saves : {false, true})
    {
        World world;
        world.mEntities.push_back(MakeEntity(EntityKind::eMineCar, 7, 438, 80, 462, 100));
        Entity mud = MakeEntity(EntityKind::eMudokon, 9000, 388, 80, 412, 100);
        mud.mBlind = true;
        world.mEntities.push_back(mud);
        const Domain domain = Domain::Build(g, world, g.NodeAt(462, 100, false), nullptr, false, saves);
        bool left = false;
        bool right = false;
        for (const Goap::Action& a : domain.mActions)
        {
            const DomainStep& step = domain.mSteps[a.mTag];
            if (step.mKind == StepKind::eRide && a.mName.find(" on from ") == std::string::npos)
            {
                left = left || g.Nodes()[step.mEdge].mX < 300;
                right = right || g.Nodes()[step.mEdge].mX > 600;
            }
        }
        EXPECT_EQ(left, !saves) << domain.Text();
        EXPECT_TRUE(right) << domain.Text();
    }
}

TEST(BotNav, SavingMudokonsAeAHoistJustOverHisHeadIsJumpedUpInto)
{
    // The Mines' path 5, the way back up out of Secret 10: the hoist of 2700..2724,100..182 over the ledge at 2712,200
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(0, 200, 50, 200, 0));
    in.mLines.push_back(Line(0, 100, 300, 100, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 0, 100, 24, 182));
    for (const bool saves : {false, true})
    {
        in.mSaves = saves;
        NavGraph g;
        g.Build(in);
        const s32 low = g.NodeAt(12, 200, false);
        const s32 high = g.NodeAt(12, 100, false);
        ASSERT_GE(low, 0);
        ASSERT_GE(high, 0);
        EXPECT_EQ(HasEdge(g, low, high, EdgeKind::eHoistUp), saves);
    }
}

TEST(BotDomain, SavingMudokonsTheCarWaitsOnTheSligAmongThemThatASligBehindShoots)
{
    for (const bool saves : {false, true})
    {
        NavGraph g;
        World world;
        CarStopSligScene(g, world);
        const Domain domain = Domain::Build(g, world, g.NodeAt(2012, 720, false), nullptr, false, saves);
        bool shoot = false;
        bool ride = false;
        for (const Goap::Action& a : domain.mActions)
        {
            const DomainStep& step = domain.mSteps[a.mTag];
            if (step.mKind == StepKind::eBurstSlig && step.mEntity == 19002 && step.mTarget == 20008 + 1)
            {
                shoot = true;
                EXPECT_NE(std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Mud(20008), 2}), a.mEffects.end()) << a.mName;
            }
            if (step.mKind == StepKind::eUse && step.mEntity == 19001)
            {
                // (the sleeper taken over first, before the lever's pull wakes it)
                EXPECT_EQ(std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Mud(19002), 2}) != a.mPre.end(), saves) << a.mName;
            }
            if (step.mKind != StepKind::eRide || g.Nodes()[step.mEdge].mX > 1600)
            {
                continue;
            }
            ride = true;
            const bool waits = std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Mud(20008), 2}) != a.mPre.end();
            EXPECT_EQ(waits, saves) << a.mName;
        }
        EXPECT_EQ(shoot, saves) << domain.Text();
        EXPECT_TRUE(ride) << domain.Text();
    }
}

// ---- What Necrum took (measured on its path 2 and 3) ----

TEST(BotNecrum, AHopOffALedgeEndComesDownFourCellsOutOnAFloorBelow)
{
    // As measured: from 662,880 to the left onto the ledge at 960, he ends at 562
    NavInput in;
    in.mLines.push_back(Line(650, 880, 850, 880, 0));
    in.mLines.push_back(Line(475, 960, 575, 960, 0));
    NavGraph g;
    g.Build(in);
    const s32 top = g.NodeAt(662, 880, false);
    const s32 low = g.NodeAt(562, 960, false);
    ASSERT_GE(top, 0);
    ASSERT_GE(low, 0);
    EXPECT_TRUE(HasEdge(g, top, low, EdgeKind::eHop));
    // Not off the other end, where there is nothing to come down on
    for (const NavEdge& e : g.Edges())
    {
        EXPECT_FALSE(e.mFrom == g.NodeAt(837, 880, false) && e.mKind == EdgeKind::eHop);
    }
}

TEST(BotNecrum, AHopDownAShortDropComesDownACellNearer)
{
    // As measured in the Barracks' rifle range: from 1437,380 to the left onto the floor at 420 that ends at 1362, he
    // ends in that last cell (he meets the floor at 1350, between where the frames before and after have him)
    NavInput in;
    in.mLines.push_back(Line(1425, 380, 1475, 380, 0));
    in.mLines.push_back(Line(1250, 420, 1375, 420, 0));
    NavGraph g;
    g.Build(in);
    const s32 top = g.NodeAt(1437, 380, false);
    ASSERT_GE(top, 0);
    EXPECT_TRUE(HasEdge(g, top, g.NodeAt(1362, 420, false), EdgeKind::eHop)) << g.Text();
    EXPECT_FALSE(HasEdge(g, top, g.NodeAt(1337, 420, false), EdgeKind::eHop));
}

TEST(BotNecrum, NoHopDownThroughADrill)
{
    // The same ledges with a drill between them (the Mines' path 4, off 2537,1400)
    NavInput in;
    in.mLines.push_back(Line(650, 880, 850, 880, 0));
    in.mLines.push_back(Line(475, 960, 575, 960, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eSweep, 600, 800, 624, 960));
    NavGraph g;
    g.Build(in);
    EXPECT_FALSE(HasEdge(g, g.NodeAt(662, 880, false), g.NodeAt(562, 960, false), EdgeKind::eHop));
}

TEST(BotNecrum, AHopToALedgeFourCellsOffNeedsAHoistThereToCatch)
{
    // As measured: Necrum's path 6, from 1187,360 to 1287,360, where a hoist at the far ledge's end catches him as
    // he drops short of it. The Mines' path 4, from 2062,1400 at 2162,1400, has none: he went on down.
    NavInput in;
    in.mLines.push_back(Line(1050, 360, 1200, 360, 0));
    in.mLines.push_back(Line(1275, 360, 1350, 360, 0));
    in.mLines.push_back(Line(900, 460, 1500, 460, 0));
    {
        NavGraph g;
        g.Build(in);
        EXPECT_FALSE(HasEdge(g, g.NodeAt(1187, 360, false), g.NodeAt(1287, 360, false), EdgeKind::eHop));
    }
    NavFeature hoist = Feature(FeatureKind::eHoist, 1275, 360, 1299, 462);
    hoist.mDir = 1;
    in.mFeatures.push_back(hoist);
    NavGraph g;
    g.Build(in);
    EXPECT_TRUE(HasEdge(g, g.NodeAt(1187, 360, false), g.NodeAt(1287, 360, false), EdgeKind::eHop));
}

TEST(BotNecrum, AHopCatchesALedgeTwoCellsOffAndHigher)
{
    // As measured: from 487,960 to the left he catches the ledge at 437,880
    NavInput in;
    in.mLines.push_back(Line(475, 960, 575, 960, 0));
    in.mLines.push_back(Line(300, 880, 450, 880, 0));
    NavFeature edge = Feature(FeatureKind::eEdge, 425, 880, 449, 904);
    edge.mA = 1;
    edge.mDir = 0;
    in.mFeatures.push_back(edge);
    NavGraph g;
    g.Build(in);
    const s32 from = g.NodeAt(487, 960, false);
    const s32 to = g.NodeAt(437, 880, false);
    ASSERT_GE(from, 0);
    ASSERT_GE(to, 0);
    EXPECT_TRUE(HasEdge(g, from, to, EdgeKind::eHop));
}

TEST(BotMines, AHopHangsFromALedgeAcrossAGapAndLetsGoOntoTheFloorUnderIt)
{
    // As measured in the Mines' path 4, the way into the guide's Secret 6: off 1612,460 he hangs from the ledge at
    // 1712 and lets go onto 1712,640, 180 under it, on his feet
    NavInput in;
    in.mSaves = true;
    in.mLines.push_back(Line(1500, 460, 1625, 460, 0));
    in.mLines.push_back(Line(1700, 460, 1800, 460, 0));
    in.mLines.push_back(Line(1650, 640, 1850, 640, 0));
    NavFeature edge = Feature(FeatureKind::eEdge, 1700, 460, 1724, 484);
    edge.mA = 1;
    edge.mDir = 1;
    in.mFeatures.push_back(edge);
    NavGraph g;
    g.Build(in);
    const s32 from = g.NodeAt(1612, 460, false);
    const s32 to = g.NodeAt(1712, 640, false);
    ASSERT_GE(from, 0);
    ASSERT_GE(to, 0);
    EXPECT_TRUE(HasEdge(g, from, to, EdgeKind::eHop));

    // Further down than that he does not live through
    in.mLines[2] = Line(1650, 700, 1850, 700, 0);
    g.Build(in);
    EXPECT_FALSE(HasEdge(g, g.NodeAt(1612, 460, false), g.NodeAt(1712, 700, false), EdgeKind::eHop));

    // And only for a run that saves Mudokons: the others' graphs are as they were
    in.mLines[2] = Line(1650, 640, 1850, 640, 0);
    in.mSaves = false;
    g.Build(in);
    EXPECT_FALSE(HasEdge(g, g.NodeAt(1612, 460, false), g.NodeAt(1712, 640, false), EdgeKind::eHop));
}

TEST(BotNav, AHopThatHangsFromAHalfScaleLedgeCountsTheDropAtHisScale)
{
    // The Mudanchee vault's path 2 (half scale): off 253,320 he hung from the ledge at 292,320, let go and died on
    // 460, 140 under it: 280 at his scale, where 180 is the most he lives through
    NavInput in;
    in.mSaves = true;
    in.mLines.push_back(Line(149, 320, 266, 320, 4));
    in.mLines.push_back(Line(292, 320, 446, 320, 4));
    in.mLines.push_back(Line(19, 460, 331, 460, 4));
    NavFeature edge = Feature(FeatureKind::eEdge, 288, 320, 300, 332);
    edge.mA = 1;
    edge.mDir = 1;
    edge.mHalf = true;
    in.mFeatures.push_back(edge);
    NavGraph g;
    g.Build(in);
    const s32 from = g.NodeAt(253, 320, true);
    const s32 to = g.NodeAt(292, 460, true);
    ASSERT_GE(from, 0);
    ASSERT_GE(to, 0);
    EXPECT_FALSE(HasEdge(g, from, to, EdgeKind::eHop));

    // 80 under it (160 at his scale) he lives through
    in.mLines[2] = Line(19, 400, 331, 400, 4);
    g.Build(in);
    EXPECT_TRUE(HasEdge(g, g.NodeAt(253, 320, true), g.NodeAt(292, 400, true), EdgeKind::eHop));
}

TEST(BotMines, ARunningJumpWithTwoCellsOfRunUpToTheFloorsEndUnderALowCeiling)
{
    // As measured in the Mines' path 4, the way into the guide's Secret 9: the floor of 1825..2075,1400 under a low
    // ceiling to 2000, from a stand at 2012 two cells of run, off at 2062 and down at 2161 on the floor past the gap
    NavInput in;
    in.mSaves = true;
    in.mLines.push_back(Line(1825, 1400, 2075, 1400, 0));
    in.mLines.push_back(Line(2150, 1400, 2425, 1400, 0));
    in.mLines.push_back(Line(1850, 1360, 2000, 1360, 3));
    in.mLines.push_back(Line(2000, 1300, 2000, 1360, 1));
    in.mLines.push_back(Line(1825, 1500, 2425, 1500, 0));
    NavGraph g;
    g.Build(in);
    const s32 from = g.NodeAt(2012, 1400, false);
    const s32 to = g.NodeAt(2162, 1400, false);
    ASSERT_GE(from, 0);
    ASSERT_GE(to, 0);
    EXPECT_TRUE(HasEdge(g, from, to, EdgeKind::eRunJump));

    // Only for a run that saves Mudokons: the others' graphs are as they were
    in.mSaves = false;
    g.Build(in);
    EXPECT_FALSE(HasEdge(g, g.NodeAt(2012, 1400, false), g.NodeAt(2162, 1400, false), EdgeKind::eRunJump));
}

TEST(BotNecrum, AFallThroughAWellInTheAirGoesWhereTheWellThrows)
{
    // A shaft with no floor, a well's box in it, and the ledge the well throws to
    NavInput in;
    in.mLines.push_back(Line(50, 620, 250, 620, 0));
    in.mLines.push_back(Line(50, 340, 100, 340, 0));
    NavFeature hoist = Feature(FeatureKind::eHoist, 50, 620, 74, 644);
    in.mFeatures.push_back(hoist);
    NavFeature well = Feature(FeatureKind::eWellLocal, 50, 980, 74, 1004);
    well.mC = 87;
    well.mD = 325;
    in.mFeatures.push_back(well);
    NavGraph g;
    g.Build(in);
    const s32 top = g.NodeAt(62, 620, false);
    const s32 ledge = g.NodeAt(87, 340, false);
    ASSERT_GE(top, 0);
    ASSERT_GE(ledge, 0);
    EXPECT_TRUE(HasEdge(g, top, ledge, EdgeKind::eHoistDown));
}

TEST(BotNecrum, AWellGoesOneWayWithItsSwitchOffAndAnotherWithItOn)
{
    // An express well that comes back out of itself until switch 100 is on, and then leads to a well on another
    // screen, which has nowhere to throw him and lets him out two cells to its right
    NavInput in;
    in.mLines.push_back(Line(300, 1240, 575, 1240, 0));
    in.mLines.push_back(Line(650, 980, 1200, 980, 0));
    NavFeature well = Feature(FeatureKind::eWellExpress, 500, 1220, 524, 1244);
    well.mB = 1;
    well.mA = 1;
    well.mCamera = 6;
    well.mDestCamera = 6;
    well.mSwitch = 100;
    well.mC = 470;
    well.mD = 1237;
    well.mOnA = 0;
    well.mOnDestCamera = 4;
    in.mFeatures.push_back(well);
    NavFeature out = Feature(FeatureKind::eWellLocal, 925, 960, 949, 984);
    out.mCamera = 4;
    in.mFeatures.push_back(out);
    NavGraph g;
    g.Build(in);
    const s32 at = g.NodeAt(512, 1240, false);
    const s32 landing = g.NodeAt(987, 980, false);
    ASSERT_GE(at, 0);
    ASSERT_GE(landing, 0);
    const NavEdge* on = FindEdge(g, at, landing, EdgeKind::eWell);
    ASSERT_NE(on, nullptr);
    s32 sw = 0;
    s32 value = 0;
    EXPECT_TRUE(g.Condition(*on, &sw, &value));
    EXPECT_EQ(sw, 100);
    EXPECT_EQ(value, 1);
    // (off, it shoots him out at its own exit point, two cells from where he stood)
    const NavEdge* off = FindEdge(g, at, g.NodeAt(462, 1240, false), EdgeKind::eWell);
    ASSERT_NE(off, nullptr);
    EXPECT_TRUE(g.Condition(*off, &sw, &value));
    EXPECT_EQ(value, 0);
    // And it is no way out of the path
    EXPECT_TRUE(g.Exits().empty());
}

TEST(BotNecrum, ABirdPortalOfAbesOwnIsAWayOnceItsSwitchIsOn)
{
    // A gap too wide to jump, a portal at its near side made by switch 198, and the portal's exit at the far side
    NavInput in;
    in.mLines.push_back(Line(275, 460, 525, 460, 0));
    in.mLines.push_back(Line(650, 460, 1150, 460, 0));
    NavFeature portal = Feature(FeatureKind::ePortal, 500, 440, 524, 464);
    portal.mDir = 0;
    portal.mSwitch = 198;
    portal.mCamera = 11;
    portal.mDestCamera = 11;
    in.mFeatures.push_back(portal);
    NavFeature out = Feature(FeatureKind::ePortalExit, 650, 440, 674, 464);
    out.mCamera = 11;
    in.mFeatures.push_back(out);
    NavGraph g;
    g.Build(in);
    const s32 far = g.NodeAt(662, 460, false);
    ASSERT_GE(far, 0);
    // From two to five cells before it (it is chanted open from where its doves are not scared off), not nearer
    const NavEdge* through = FindEdge(g, g.NodeAt(412, 460, false), far, EdgeKind::ePortal);
    ASSERT_NE(through, nullptr);
    EXPECT_NE(FindEdge(g, g.NodeAt(462, 460, false), far, EdgeKind::ePortal), nullptr);
    EXPECT_EQ(FindEdge(g, g.NodeAt(487, 460, false), far, EdgeKind::ePortal), nullptr);
    s32 sw = 0;
    s32 value = 0;
    EXPECT_TRUE(g.Condition(*through, &sw, &value));
    EXPECT_EQ(sw, 198);
    EXPECT_EQ(value, 1);
}

TEST(BotNav, AHalfScalePortalWithAFullScaleExitInItsPathIsAWayInARunThatSavesMudokons)
{
    // The Mudanchee vault's path 2, Secret 15: Abe's half scale portal of 52..66,708..726 (entered from the right) in
    // camera 5, its exit of 301..326,860..900 at full scale in camera 6 of the same path
    NavInput in;
    in.mLines.push_back(Line(25, 720, 375, 720, 4));
    in.mLines.push_back(Line(250, 900, 367, 900, 0));
    NavFeature portal = Feature(FeatureKind::ePortal, 52, 708, 66, 726);
    portal.mDir = 1;
    portal.mHalf = true;
    portal.mSwitch = 1;
    portal.mCamera = 5;
    portal.mDestCamera = 6;
    in.mFeatures.push_back(portal);
    NavFeature out = Feature(FeatureKind::ePortalExit, 301, 860, 326, 900);
    out.mCamera = 6;
    in.mFeatures.push_back(out);
    NavGraph g;
    g.Build(in);
    // (a run that doesn't save them: a way out of the path, as before)
    EXPECT_FALSE(g.Exits().empty());

    in.mSaves = true;
    g.Build(in);
    const s32 from = g.NodeAt(84, 720, true);
    const s32 to = g.NodeAt(312, 900, false);
    ASSERT_GE(from, 0);
    ASSERT_GE(to, 0);
    EXPECT_NE(FindEdge(g, from, to, EdgeKind::ePortal), nullptr);
    EXPECT_TRUE(g.Exits().empty());
}

TEST(BotNecrum, ATasksDoorIsOpenOnceAllItsHubsAreOn)
{
    World world;
    Entity door;
    door.mKind = EntityKind::eSwitchLogic;
    door.mId = 3004;
    door.mSwitch = World::DoorSwitch(3004);
    door.mInputs[0] = 100;
    door.mInputs[1] = 101;
    world.mEntities.push_back(door);
    EXPECT_EQ(world.Switch(World::DoorSwitch(3004)), 0);
    world.mSwitches[100] = 1;
    EXPECT_EQ(world.Switch(World::DoorSwitch(3004)), 0);
    world.mSwitches[101] = 1;
    EXPECT_EQ(world.Switch(World::DoorSwitch(3004)), 1);
}

TEST(BotNecrum, AWayBackToALevelPlayedIsNoWayOutOfThisOne)
{
    // Path 3 leads back to level 1 and on to path 1; only path 5 leaves for a new level
    std::vector<PathSummary> paths(3);
    paths[0].mPath = 3;
    paths[0].mExits = {{1, 1}, {2, 1}};
    paths[1].mPath = 1;
    paths[1].mExits = {{2, 5}};
    paths[2].mPath = 5;
    paths[2].mExits = {{4, 6}};
    LevelGraph naive;
    naive.Build(2, paths);
    EXPECT_EQ(naive.Distance(3), 0);
    LevelGraph level;
    level.Build(2, paths, {1});
    EXPECT_EQ(level.Distance(5), 0);
    EXPECT_EQ(level.Distance(1), 1);
    EXPECT_EQ(level.Distance(3), 2);
}

TEST(BotNecrum, AFootIsNotPutDownOnASlurg)
{
    World world;
    SlurgAt slurg;
    slurg.mX = 537;
    slurg.mY = 460;
    slurg.mX1 = 527;
    slurg.mX2 = 558;
    slurg.mDir = -1;
    world.mSlurgs.push_back(slurg);
    // A hop that comes down at 587 in 24 frames is clear of it (it crawls away to the left); one at 512 is
    // not (it will be there by then), nor one at 562 (its box reaches 558 and the foot comes down at 553)
    EXPECT_FALSE(world.SlurgWhereHeLands(587, 460, false, false, 24));
    EXPECT_TRUE(world.SlurgWhereHeLands(512, 460, false, false, 24));
    EXPECT_TRUE(world.SlurgWhereHeLands(562, 460, false, false, 24));
    // Its own cell and the ones a step's reach either side; not two cells off, not another floor
    EXPECT_TRUE(world.SlurgBy(537, 460, false));
    EXPECT_TRUE(world.SlurgBy(512, 460, false));
    EXPECT_TRUE(world.SlurgBy(562, 460, false));
    EXPECT_FALSE(world.SlurgBy(587, 460, false));
    EXPECT_FALSE(world.SlurgBy(487, 460, false));
    EXPECT_FALSE(world.SlurgBy(537, 360, false));
    EXPECT_FALSE(world.SlurgBy(537, 460, true));
}

TEST(BotNecrum, TheLeverNearestTheDoorIsPulledLastWhereLeversWakeFleeches)
{
    // A room: a door on switch 46 that levers 43 (far) and 44 (by the door) open between them, and a Fleech
    // that 44 wakes
    NavInput in;
    in.mLines.push_back(Line(800, 460, 1075, 460, 0));
    NavFeature door = Feature(FeatureKind::eDoor, 1025, 440, 1049, 464);
    door.mSwitch = 46;
    door.mStartClosed = true;
    in.mFeatures.push_back(door);
    NavGraph g;
    g.Build(in);
    World world;
    Entity far;
    far.mKind = EntityKind::eLever;
    far.mId = 1;
    far.mX1 = 825;
    far.mX2 = 902;
    far.mY1 = 440;
    far.mY2 = 464;
    far.mSwitch = 43;
    Entity near = far;
    near.mId = 2;
    near.mX1 = 925;
    near.mX2 = 1002;
    near.mSwitch = 44;
    Entity logic;
    logic.mKind = EntityKind::eSwitchLogic;
    logic.mId = 3;
    logic.mSwitch = 46;
    logic.mInputs[0] = 43;
    logic.mInputs[1] = 44;
    Entity fleech;
    fleech.mKind = EntityKind::eFleech;
    fleech.mId = 4;
    fleech.mSwitch = 44;
    world.mEntities = {far, near, logic, fleech};
    EXPECT_TRUE(Domain::PulledFirst(g, world, far).empty());
    EXPECT_EQ(Domain::PulledFirst(g, world, near), std::vector<s32>{43});
    // With no Fleech to wake the order does not matter
    world.mEntities.pop_back();
    EXPECT_TRUE(Domain::PulledFirst(g, world, near).empty());
}

// ---- What the Mudanchee vault took ----

TEST(BotVault, AbeKeepsOffAFloorALooseScrabCanGetAtHimOn)
{
    // A floor with a gate in the middle (shut until switch 228 is on) and a Scrab to the left of it
    NavInput in;
    in.mLines.push_back(Line(2600, 1240, 3275, 1240, 0));
    NavFeature gate = Feature(FeatureKind::eBarrier, 2926, 1220, 2950, 1244);
    gate.mSolid = true;
    gate.mStartClosed = true;
    gate.mSwitch = 228;
    in.mFeatures.push_back(gate);
    NavGraph g;
    g.Build(in);
    World world;
    Entity scrab;
    scrab.mKind = EntityKind::eScrab;
    scrab.mId = 1;
    scrab.mX1 = 2725;
    scrab.mX2 = 2749;
    scrab.mY1 = 1220;
    scrab.mY2 = 1244;
    world.mEntities.push_back(scrab);
    // On its side of the gate, not on the other, and not on another floor
    EXPECT_TRUE(Domain::ScrabReaches(g, world, 2837, 1240, false));
    EXPECT_FALSE(Domain::ScrabReaches(g, world, 3087, 1240, false));
    EXPECT_FALSE(Domain::ScrabReaches(g, world, 2837, 1140, false));
    // With the gate open it gets everywhere
    world.mSwitches[228] = 1;
    EXPECT_TRUE(Domain::ScrabReaches(g, world, 3087, 1240, false));
    // Invisible (or with the power to be) he is not minded; a dead Scrab minds nothing
    world.mInvisCharge = true;
    EXPECT_FALSE(Domain::ScrabReaches(g, world, 3087, 1240, false));
    world.mInvisCharge = false;
    world.mScrabsKilled.insert(1);
    EXPECT_FALSE(Domain::ScrabReaches(g, world, 2837, 1240, false));
}

TEST(BotVault, AFloorALooseScrabIsOnIsCrossedOntoOnlyUnseen)
{
    NavInput in;
    in.mLines.push_back(Line(2600, 1140, 2700, 1140, 0));
    in.mLines.push_back(Line(2600, 1240, 3275, 1240, 0));
    NavGraph g;
    g.Build(in);
    World world;
    Entity scrab;
    scrab.mKind = EntityKind::eScrab;
    scrab.mId = 1;
    scrab.mX1 = 2925;
    scrab.mX2 = 2949;
    scrab.mY1 = 1220;
    scrab.mY2 = 1244;
    world.mEntities.push_back(scrab);
    const s32 ledge = g.NodeAt(2662, 1140, false, 6);
    ASSERT_GE(ledge, 0);
    s32 downs = 0;
    for (const Goap::Action& a : Domain::Build(g, world, ledge, nullptr).mActions)
    {
        if (a.mName.rfind("Cross fall", 0) == 0)
        {
            downs++;
            EXPECT_TRUE(NeedsUnseen(a)) << a.mName;
        }
    }
    EXPECT_GT(downs, 0);
    // The power not yet used does for finding a route, and so does its ring on the way; for the plan it is still
    // a floor to be unseen on, and its start says he can be
    world.mInvisComing = true;
    EXPECT_FALSE(Domain::ScrabReaches(g, world, 2837, 1240, false));
    EXPECT_TRUE(Domain::ScrabReaches(g, world, 2837, 1240, false, false));
    const Domain coming = Domain::Build(g, world, ledge, nullptr);
    EXPECT_EQ(coming.mStart.Get(Key::kInvisNow), 1);
    // Invisible, it is a floor like any other
    world.mInvisComing = false;
    world.mInvisible = true;
    for (const Goap::Action& a : Domain::Build(g, world, ledge, nullptr).mActions)
    {
        EXPECT_FALSE(NeedsUnseen(a)) << a.mName;
    }
}

// A Fleech that hangs over a lock has to be dead before the lock is slapped; one that hangs over a floor that is
// over the lock does not
TEST(BotVault, AFleechOverAnotherFloorDoesNotGuardALock)
{
    for (s32 pass = 0; pass < 2; pass++)
    {
        NavInput in;
        in.mLines.push_back(Line(700, 460, 1084, 460, 0));
        if (pass == 1)
        {
            in.mLines.push_back(Line(700, 380, 1024, 380, 0));
        }
        NavGraph g;
        g.Build(in);
        World world;
        Entity lock;
        lock.mKind = EntityKind::eSlapLock;
        lock.mId = 1;
        lock.mX1 = 876;
        lock.mX2 = 900;
        lock.mY1 = 440;
        lock.mY2 = 464;
        lock.mSwitch = 177;
        Entity fleech;
        fleech.mKind = EntityKind::eFleech;
        fleech.mId = 2;
        fleech.mX1 = 850;
        fleech.mX2 = 874;
        fleech.mY1 = 300;
        fleech.mY2 = 364;
        world.mEntities = {lock, fleech};
        s32 uses = 0;
        for (const Goap::Action& a : Domain::Build(g, world, g.NodeAt(762, 460, false, 6), nullptr).mActions)
        {
            // (the way past the guard unseen is another action, with its own test)
            if (a.mName.rfind("Use SlapLock#1", 0) != 0 || a.mName.find("unseen") != std::string::npos)
            {
                continue;
            }
            uses++;
            bool guarded = false;
            for (const Goap::Fact& f : a.mPre)
            {
                guarded = guarded || (f.mKey == Key::Mud(2) && f.mValue == 2);
            }
            EXPECT_EQ(guarded, pass == 0) << a.mName;
        }
        EXPECT_GT(uses, 0);
    }
}

TEST(BotVault, AScrabShutInBehindAGateIsWhereItWasLeft)
{
    NavInput in;
    in.mLines.push_back(Line(438, 1240, 2214, 1240, 0));
    NavFeature gate = Feature(FeatureKind::eBarrier, 600, 1216, 624, 1240);
    gate.mSolid = true;
    gate.mStartClosed = true;
    gate.mSwitch = 230;
    in.mFeatures.push_back(gate);
    NavGraph g;
    g.Build(in);
    World world;
    Entity scrab;
    scrab.mKind = EntityKind::eScrab;
    scrab.mId = 7;
    scrab.mX1 = 1249;
    scrab.mX2 = 1273;
    scrab.mY1 = 1220;
    scrab.mY2 = 1244;
    world.mEntities.push_back(scrab);
    EXPECT_TRUE(Domain::ScrabReaches(g, world, 1012, 1240, false));
    // Walked in behind the gate at 509 and let go there
    world.mScrabParked[7] = 509;
    EXPECT_FALSE(Domain::ScrabReaches(g, world, 1012, 1240, false));
    EXPECT_TRUE(Domain::ScrabReaches(g, world, 562, 1240, false));
}

// AE, the Barracks' path 1: Slig#13005 walking 87..187 on the floor of 1240 was given no beat: the last pair found was not around it
TEST(BotSligBeat, ThePairNearestTheSligIsTakenWhenTheLastFoundGivesNone)
{
    using B = SligBeat::Bound;
    // 87..187 on the floor of 1240, and a left bound of the same id on a screen above at 600 (found last): the last left is right of the last right
    const std::vector<B> bounds = {{false, 9, 87, 1200, 100, 1240}, {true, 9, 175, 1200, 187, 1240}, {false, 9, 600, 400, 612, 440}};
    s32 lo = 0;
    s32 hi = 0;
    s32 turn = 0;
    // AE's own way finds 600 and 187, no pair: the nearest pair around a Slig at 130 is taken
    SligBeat::Choose(bounds, 9, 130, 1240, false, lo, hi, &turn);
    EXPECT_EQ(lo, 87);
    EXPECT_EQ(hi, 187);
    EXPECT_EQ(turn, 175);
    // and the nearest alone, as AO has it, is the same
    lo = hi = 0;
    SligBeat::Choose(bounds, 9, 130, 1240, true, lo, hi, nullptr);
    EXPECT_EQ(lo, 87);
    EXPECT_EQ(hi, 187);
    // none when there is no pair of its id
    lo = hi = 0;
    SligBeat::Choose(bounds, 4, 130, 1240, false, lo, hi, nullptr);
    EXPECT_EQ(lo, 0);
    EXPECT_EQ(hi, 0);
}

TEST(BotGoap, OfTwoErrandsThatCanGoEitherWayRoundTheLowerKeyIsFirst)
{
    std::vector<Goap::Action> actions = {
        Act("far lever", {}, {{1, 1}}, 900),
        Act("near lever", {}, {{2, 1}}, 750),
    };
    actions[0].mOrderKey = 900;
    actions[1].mOrderKey = 750;
    const Goap::Plan plan = Goap::Planner::Find({}, {{1, 1}, {2, 1}}, actions);
    ASSERT_TRUE(plan.mFound);
    ASSERT_EQ(plan.mSteps.size(), 2u);
    EXPECT_EQ(actions[plan.mSteps[0]].mName, "near lever");
    EXPECT_EQ(actions[plan.mSteps[1]].mName, "far lever");
}

TEST(BotGoap, AnErrandThatNeedsAnotherStaysAfterIt)
{
    std::vector<Goap::Action> actions = {
        Act("far lever", {}, {{1, 1}}, 900),
        Act("near lever", {{1, 1}}, {{2, 1}}, 750),
    };
    actions[0].mOrderKey = 900;
    actions[1].mOrderKey = 750;
    const Goap::Plan plan = Goap::Planner::Find({}, {{2, 1}}, actions);
    ASSERT_TRUE(plan.mFound);
    ASSERT_EQ(plan.mSteps.size(), 2u);
    EXPECT_EQ(actions[plan.mSteps[0]].mName, "far lever");
}
