#include "../BotTestsShared.hpp"
#include "../../Bot/Actions/ActionTask.hpp"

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

TEST(BotTasks, DISABLED_AUxbOnAWayIsTheOneItsHopGoesOver)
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

TEST(BotTasks, DISABLED_ASligWatchesItsOwnFloorWhenAwake)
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

TEST(BotTasks, DISABLED_ATeleporterLeadsToAFloorNotSeenYet)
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
TEST(BotTasks, DISABLED_ASligTakenWhereItWokeIsSentRoundToOneThatKeepsAMudokonForGood)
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

TEST(BotTasks, AnAeSackIsWaitedAtWhileWhatHeThrewIsOut)
{
    World world;
    world.mRocks = 0;
    world.mAeThrowablesOut = 1;
    world.mAeOutFor = 10;
    Entity sack = MakeEntity(EntityKind::eRockSack, 3000, 100, 10, 124, 34);
    EXPECT_FALSE(GetRocksTask::WaitsForWhatIsOut(true, world, sack));
    World w = world;
    w.mAeOutFor = 600;
    w = world;
    w.mAeThrowablesOut = 0;
    w = world;
    w.mRocks = 1;
    sack.mInputs[1] = 2;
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

// ---- Switches of gates that are gone ----

TEST(BotWorld, ASwitchOfAGateThatIsGoneIsAsItWasSeenExceptWhereTheRealOneIsAsked)
{
    World world;
    world.mSwitches[5] = 0;
    EXPECT_EQ(world.Switch(5), 0);
    world.mGatesGone[5] = 1;
    EXPECT_EQ(world.Switch(5), 1);
    EXPECT_EQ(world.Switch(5, true), 0);
    // (others are as they are)
    world.mSwitches[6] = 1;
    EXPECT_EQ(world.Switch(6), 1);
}

TEST(BotLossRewind, LossRewindKeyIsByPathAndAction)
{
    EXPECT_NE(::Bot::Bot::LossRewindKey(true, 5, 12, "Pull Lever#10000"), ::Bot::Bot::LossRewindKey(true, 5, 12, "Pull Lever#13000"));
    EXPECT_NE(::Bot::Bot::LossRewindKey(true, 5, 12, "Pull Lever#10000"), ::Bot::Bot::LossRewindKey(true, 5, 13, "Pull Lever#10000"));
    EXPECT_EQ(::Bot::Bot::LossRewindKey(true, 5, 12, "Pull Lever#10000"), ::Bot::Bot::LossRewindKey(true, 5, 12, "Pull Lever#10000"));
    EXPECT_EQ(::Bot::Bot::LossRewindKey(false, 5, 12, "Pull Lever#10000"), 0);
}

TEST(BotLossRewind, Bot_FlierLostAt_NotAPlaceAgain)
{
    const std::vector<std::pair<s32, s32>> lost = {{2308, 327}, {2471, 339}};
    EXPECT_TRUE(::Bot::Bot::PlaceWasLost(lost, 2310, 330));
    EXPECT_TRUE(::Bot::Bot::PlaceWasLost(lost, 2471, 379));
    EXPECT_FALSE(::Bot::Bot::PlaceWasLost(lost, 2308, 400));
    EXPECT_FALSE(::Bot::Bot::PlaceWasLost({}, 2308, 327));
}

TEST(BotHurry, FeedSlogsRunLastsForEveryBoneLying)
{
    EXPECT_EQ(FeedSlogsTask::RunFrames(60, 1, false), 60);
    EXPECT_EQ(FeedSlogsTask::RunFrames(60, 2, false), 120);
    EXPECT_EQ(FeedSlogsTask::RunFrames(60, 0, false), 60);
    EXPECT_EQ(FeedSlogsTask::RunFrames(10, 1, false), 30);
    EXPECT_EQ(FeedSlogsTask::RunFrames(60, 3, true), 200);
    const s32 f = 1000;
    const s32 until = GoToTask::HurryUntil(f, FeedSlogsTask::RunFrames(60, 2, false));
    EXPECT_TRUE(GoToTask::HurryOn(f + 119, until, 5002, 5002));
    EXPECT_FALSE(GoToTask::HurryOn(f + 120, until, 5002, 5002));
}

TEST(BotHurry, SpareBoneIsThrownFromTheUseCell)
{
    EXPECT_TRUE(::Bot::Bot::SpareBoneWaits(1, true, true, false));
    EXPECT_FALSE(::Bot::Bot::SpareBoneWaits(0, true, true, false));
    EXPECT_FALSE(::Bot::Bot::SpareBoneWaits(1, false, true, false));
    EXPECT_FALSE(::Bot::Bot::SpareBoneWaits(1, true, false, false));
    EXPECT_FALSE(::Bot::Bot::SpareBoneWaits(1, true, true, true));
}

TEST(BotHurry, AHurryLastsAFewSecondsAtMostAndEndsWithThePathItWasAskedIn)
{
    EXPECT_EQ(GoToTask::HurryUntil(1000, 60), 1060);
    // (a Slog's eating time of three hundred is not three hundred frames of running)
    EXPECT_EQ(GoToTask::HurryUntil(1000, 300), 1200);
    EXPECT_TRUE(GoToTask::HurryOn(1100, 1200, 5002, 5002));
    EXPECT_FALSE(GoToTask::HurryOn(1200, 1200, 5002, 5002));
    EXPECT_FALSE(GoToTask::HurryOn(1100, 1200, 5002, 5003));
}

// ---- Necrum's secret 12 ----

TEST(BotTasks, DISABLED_AShutAwayMudokonIsFreedByATripOverNoOtherFootSwitch)
{
    NavInput in;
    World world;
    Zulag13Doors(in, world);
    NavGraph g;
    g.Build(in);
    // (each door's switch value that opens it, from the walk through it)
    s32 open[2] = {-1, -1};
    const s32 through[2][2] = {{2337, 2362}, {2437, 2462}};
    for (s32 i = 0; i < 2; i++)
    {
        const s32 a = g.NodeAt(through[i][0], 1260, false, 10);
        const s32 b = g.NodeAt(through[i][1], 1260, false, 10);
        for (const NavEdge& e : g.Edges())
        {
            s32 sw = 0;
            s32 value = 0;
            if (e.mKind == EdgeKind::eWalk && e.mFrom == a && e.mTo == b && g.Condition(e, &sw, &value))
            {
                open[i] = value;
            }
        }
        ASSERT_GE(open[i], 0);
    }
    // The door of 2362 shut, the one of 2462 open; Abe at 2612, the Mudokon at 2312 behind both
    world.mSwitches[115] = 1 - open[0];
    world.mSwitches[150] = open[1];
    Entity mud = MakeEntity(EntityKind::eMudokon, 1, 2300, 1236, 2324, 1260);
    mud.mLive = true;
    mud.mLiveX = 2312;
    mud.mLiveY = 1260;
    const s32 abe = g.NodeAt(2612, 1260, false, 10);
    ASSERT_GE(abe, 0);
    EXPECT_TRUE(GoToTask::ShutAway(g, world, mud, abe));
    // To the plate of 2412 and back: walked over, the plate of 2512 would shut the door of 2462 in front of him. Hopped
    // over both ways, only switch 115 is changed, and the Mudokon has his way to him.
    const Entity& plate = world.mEntities[1];
    std::map<s32, s32> state;
    std::vector<std::array<s32, 3>> steps;
    ASSERT_TRUE(GoToTask::PlateTrip(g, world, abe, g.NodeAt(2412, 1260, false, 10), plate, state, steps));
    EXPECT_EQ(state.count(150), 0u);
    ASSERT_EQ(state.count(115), 1u);
    EXPECT_EQ(state[115], open[0]);
    s32 hops = 0;
    for (const std::array<s32, 3>& step : steps)
    {
        hops += step[1] == 1 ? 1 : 0;
    }
    EXPECT_GE(hops, 2);
    EXPECT_FALSE(GoToTask::ShutAway(g, world, mud, abe, &state));
    // With the door of 2462 shut there is no way to the plate of 2412 at all
    world.mSwitches[150] = 1 - open[1];
    state.clear();
    steps.clear();
    EXPECT_FALSE(GoToTask::PlateTrip(g, world, abe, g.NodeAt(2412, 1260, false, 10), plate, state, steps));
}

// Brewery path 1 (Zulag 1), its rescue spent: given up, back to the first save of the path's last stretch (where he came in);
// the probe died 430 times at the lift and ended STUCK, b23/runs/b1p1
TEST(BotTasks, ASpentZulag1GoesBackToWhereHeCameIn)
{
    const s32 key = 6001;
    EXPECT_EQ(::Bot::Bot::FirstSaveOfPath({6023, key, key, key}, key), 1);
    // (been in it before, out and back: the newest coming in)
    EXPECT_EQ(::Bot::Bot::FirstSaveOfPath({key, key, 6023, key, key}, key), 3);
    EXPECT_EQ(::Bot::Bot::FirstSaveOfPath({key, key, 6023}, key), -1);
    EXPECT_EQ(::Bot::Bot::FirstSaveOfPath({}, key), -1);
    EXPECT_EQ(::Bot::Bot::FirstSaveOfPath({key}, key), 0);
    EXPECT_FALSE(::Bot::Bot::ZulagOneSpent(0, 0));
    EXPECT_FALSE(::Bot::Bot::ZulagOneSpent(::Bot::Bot::kZulagOneTries - 1, ::Bot::Bot::kZulagOneFrames - 1));
    EXPECT_TRUE(::Bot::Bot::ZulagOneSpent(::Bot::Bot::kZulagOneTries, 0));
    EXPECT_TRUE(::Bot::Bot::ZulagOneSpent(0, ::Bot::Bot::kZulagOneFrames));
}

// The Brewery's path 5: Slig#5003's floor over the floor of Lever sw37, whose wall only flashes on (a zone over the lever's
// floor puts 37 off again), and a wall of 36 the Slig's beat never reaches. Saving them there, the Slig is zapped by pulls of
// that lever timed to it (eZapPulse), and no wait for a wall is planned; elsewhere as before.
// The Barracks' Block 1 (path 10): #6008 led to lift 116 (575..652 at 480) walks on to it from 567 and stops at 587, on it. He
// stepped out of the pipe's cover to the far end for it, and the Sligs in the background shot it
TEST(BotTasks, BarracksMudokonWalkingOnToTheLiftHasNotStoppedOffIt)
{
    LiftAt lift;
    lift.mX1 = 575;
    lift.mX2 = 652;
    lift.mY = 480;
    Entity mud;
    mud.mKind = EntityKind::eMudokon;
    mud.mLive = true;
    mud.mFollowing = true;
    mud.mLiveX = 567;
    mud.mLiveY = 479;
    mud.mLiveMoving = true;
    EXPECT_EQ(GoToTask::OffLiftFarEnd(mud, lift, false), 638);
    EXPECT_EQ(GoToTask::OffLiftFarEnd(mud, lift, true), 0);
    // Stopped there: to the far end, as before
    mud.mLiveMoving = false;
    EXPECT_EQ(GoToTask::OffLiftFarEnd(mud, lift, true), 638);
    mud.mLiveX = 670;
    EXPECT_EQ(GoToTask::OffLiftFarEnd(mud, lift, true), 589);
    // On it, or too far off
    mud.mLiveX = 587;
    EXPECT_EQ(GoToTask::OffLiftFarEnd(mud, lift, true), 0);
    mud.mLiveX = 450;
    EXPECT_EQ(GoToTask::OffLiftFarEnd(mud, lift, true), 0);
}

TEST(BotTasks, BreweryZulagFoursSligThatStaysOnItsFloorIsHungUnderAgain)
{
    // Still on the floor at 340 after 300 frames: again, three times at most
    EXPECT_TRUE(SligCallTask::SligStaysOver(339, 340, false, 300, 0));
    EXPECT_FALSE(SligCallTask::SligStaysOver(339, 340, false, 299, 0));
    EXPECT_FALSE(SligCallTask::SligStaysOver(339, 340, false, 300, 3));
    // Coming down off it
    EXPECT_FALSE(SligCallTask::SligStaysOver(404, 340, false, 300, 0));
    EXPECT_FALSE(SligCallTask::SligStaysOver(347, 340, true, 300, 0));
}

TEST(BotTasks, BreweryZulagTensTopSligIsWaitedForOffTheScreenAsItIs)
{
    EXPECT_EQ(ClearSligTask::ChantWaitUnits(true, true), 20);
    EXPECT_EQ(ClearSligTask::ChantWaitUnits(false, true), 6);
    EXPECT_EQ(ClearSligTask::ChantWaitUnits(false, false), 20);
}

// Zulag 13's plate of 1937 under him for the switch (119) of his electric wall at 2012 further on: not done leading the
// Mudokons over it with him short of it, or they go over it again after him as he goes through the wall
TEST(BotTasks, LeadingThemOverAWallsPlateEndsPastIt)
{
    NavInput in;
    NavFeature wall = Feature(FeatureKind::eBarrier, 2000, 1100, 2025, 1140);
    wall.mSwitch = 119;
    wall.mBeam = true;
    in.mFeatures.push_back(wall);
    EXPECT_FALSE(LeadBelowTask::SideDone(in, 119, 1937, 1887));
    EXPECT_FALSE(LeadBelowTask::SideDone(in, 119, 1937, 1937));
    EXPECT_TRUE(LeadBelowTask::SideDone(in, 119, 1937, 1962));
    // (another switch's plate, or one past the wall: as before)
    EXPECT_TRUE(LeadBelowTask::SideDone(in, 120, 1937, 1887));
    EXPECT_TRUE(LeadBelowTask::SideDone(in, 119, 2061, 2037));
    // (a wall that isn't electric: as before)
    in.mFeatures[0].mBeam = false;
    EXPECT_TRUE(LeadBelowTask::SideDone(in, 119, 1937, 1887));
}

// Brewery path 20 (Zulag 13): the Mudokons a floor under him, at 1260, through the pair of slam doors of 1612/1712 and the
// one of 2362/2462, he up at 1140 on their far side. Each pair's first door shut on some: his plate for it; all through
// it and the second shut: his plate between his doors (1612/1712), or theirs on his side (2362/2462, where his own would
// shut him in). Left at 1687 and at 2343, p20/runs/base_*.

// Brewery path 20 (Zulag 13), stuck after a rescue there: back to the first save made after it (2912,880, just after the
// rescue), not to a newer one made where he was stuck, nor, from the fourth time, to the path's start: 3 saved were lost,
// p20/runs/base_sw
TEST(BotTasks, AStuckZulag13GoesBackToTheFirstSaveAfterItsLastRescue)
{
    const s32 key = 6020;
    // (the path before, then this path: its start 240, two more, the rescue to 243, saves after it)
    const std::vector<std::pair<s32, s32>> saves{{6025, 240}, {key, 240}, {key, 240}, {key, 240}, {key, 243}, {key, 243}, {key, 243}};
    EXPECT_EQ(::Bot::Bot::FirstSaveAfterRescue(saves, key), 4);
    // (a second rescue: after that one)
    std::vector<std::pair<s32, s32>> more = saves;
    more.push_back({key, 244});
    more.push_back({key, 244});
    EXPECT_EQ(::Bot::Bot::FirstSaveAfterRescue(more, key), 7);
    // (none saved on this path: none; the rescue before the path came in is not this path's)
    EXPECT_EQ(::Bot::Bot::FirstSaveAfterRescue({{6025, 240}, {6025, 241}, {key, 241}, {key, 241}}, key), -1);
    EXPECT_EQ(::Bot::Bot::FirstSaveAfterRescue({}, key), -1);
}

// Zulag 7's last lift (1625..1701,1500): the group led onto it together is the blind ones live on the floor by the one led,
// not one on another floor, too far off, sighted or gone
TEST(BotTasks, TheBlindGroupByALiftIsTheBlindOnesOfItsFloorNearIt)
{
    World world;
    const auto mud = [&world](u32 id, s32 x, s32 y, bool blind)
    {
        Entity e = MakeEntity(EntityKind::eMudokon, id, x - 12, y - 40, x + 12, y);
        e.mBlind = blind;
        e.mLive = true;
        e.mLiveX = x;
        e.mLiveY = y;
        world.mEntities.push_back(e);
    };
    mud(1000, 1537, 1500, true);
    mud(3003, 1562, 1500, true);
    mud(3004, 1537, 1420, true);
    mud(3005, 1800, 1500, true);
    mud(3006, 1512, 1500, false);
    mud(3007, 1587, 1500, true);
    world.mEntities.back().mGone = true;
    const std::vector<const Entity*> group = RescueTask::BlindGroupBy(world, world.mEntities[0], 100);
    std::vector<u32> ids;
    for (const Entity* e : group)
    {
        ids.push_back(e->mId);
    }
    EXPECT_EQ(ids, (std::vector<u32>{1000, 3003}));
}

// FeeCo's path 10: the drop off the ledge onto the Greeters' floor is dear by the fall where the hoist down goes there too
// FeeCo's path 5: of two blind Mudokons following him, the one ahead on the floor where they are to stop is found; not one
// behind, on another floor, not following, sighted or gone
TEST(BotTasks, TheBlindOneAheadOnTheStopsFloorIsFound)
{
    World world;
    const auto mud = [&world](u32 id, s32 x, s32 y, bool blind, bool following)
    {
        Entity e = MakeEntity(EntityKind::eMudokon, id, x - 12, y - 40, x + 12, y);
        e.mBlind = blind;
        e.mFollowing = following;
        e.mLive = true;
        e.mLiveX = x;
        e.mLiveY = y;
        world.mEntities.push_back(e);
    };
    mud(2006, 1950, 720, true, true);
    mud(2007, 1987, 879, true, true);
    mud(2008, 1990, 720, true, true);
    mud(2009, 1995, 880, true, false);
    mud(2010, 2000, 880, false, true);
    mud(2011, 1960, 880, true, true);
    mud(2012, 2002, 880, true, true);
    world.mEntities.back().mGone = true;
    const Entity* front = RescueTask::BlindAheadOf(world, world.mEntities[0], 880, 1);
    ASSERT_NE(front, nullptr);
    EXPECT_EQ(front->mId, 2007u);
    EXPECT_EQ(RescueTask::BlindAheadOf(world, world.mEntities[0], 880, -1), nullptr);
    EXPECT_EQ(RescueTask::BlindAheadOf(world, world.mEntities[1], 880, 1), nullptr);
    // And on its own floor, the one that set off first and is ahead of it there (seed 5, fe3/d5)
    const Entity* own = RescueTask::BlindAheadOf(world, world.mEntities[0], 720, 1);
    ASSERT_NE(own, nullptr);
    EXPECT_EQ(own->mId, 2008u);
}

// Zulag 8's floor under the pens, cut down: the Slogs of 1059 (two) on the floor of 720 are a flying Slig's grenade targets as
// mines are, thrown at from over that floor; the Slogs of 1808 and one on the upper floor are not. Saving them in the
// Brewery's path 3, the levers on the floor of 620 between 850 and 2150 are the pens' (pulled once those Slogs are got).
// Zulag 8's way to the last pen, some 4,300 from the spawner: saving them in the Brewery's path 3 a flying Slig's way is looked
// for as far as 5,500; elsewhere as far as 4,000.
// The Brewery's path 20: the nearest Mudokon of his floor not following him is found; not one following, gone, a ring giver,
// on another floor or out of reach
TEST(BotTasks, TheStragglerOfAGroupIsTheNearestNotFollowing)
{
    World world;
    const auto mud = [&world](u32 id, s32 x, s32 y, bool following)
    {
        Entity e = MakeEntity(EntityKind::eMudokon, id, x - 12, y - 40, x + 12, y);
        e.mFollowing = following;
        e.mLive = true;
        e.mLiveX = x;
        e.mLiveY = y;
        world.mEntities.push_back(e);
    };
    mud(1015, 2537, 1260, true);
    mud(1012, 2512, 1260, true);
    mud(1017, 2562, 1260, false);
    mud(1013, 2537, 1260, false);
    world.mEntities.back().mGone = true;
    mud(1014, 2537, 880, false);
    mud(3006, 2520, 1260, false);
    world.mEntities.back().mRingGiver = true;
    mud(1018, 2900, 1260, false);
    const Entity* s = RescueTask::StragglerBy(world, world.mEntities[0], 2512, 1260, 250);
    ASSERT_NE(s, nullptr);
    EXPECT_EQ(s->mId, 1017u);
    world.mEntities[2].mFollowing = true;
    EXPECT_EQ(RescueTask::StragglerBy(world, world.mEntities[0], 2512, 1260, 250), nullptr);
}
