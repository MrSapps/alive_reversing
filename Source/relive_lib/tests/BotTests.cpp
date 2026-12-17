#include <iostream>
#include <gtest/gtest.h>
#include <cmath>
#include "Bot/Bot.hpp"
#include "Bot/BeatWay.hpp"
#include "Bot/BotRng.hpp"
#include "Bot/Domain.hpp"
#include "Bot/FartFlight.hpp"
#include "Bot/GameView.hpp"
#include "Bot/Goap.hpp"
#include "Bot/LevelGraph.hpp"
#include "Bot/Lookahead.hpp"
#include "Bot/FlierFlight.hpp"
#include "Bot/NavGraph.hpp"
#include "Bot/Pilot.hpp"
#include "Bot/Profile.hpp"
#include "Bot/BombCycle.hpp"
#include "Bot/SligCycle.hpp"
#include "Bot/Task.hpp"
#include "Bot/ThrowArc.hpp"
#include "data_conversion/relive_tlvs.hpp"
#include "Bot/World.hpp"

using namespace Bot;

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

// ---- Goap ----

static Goap::Action Act(const char* name, std::vector<Goap::Fact> pre, std::vector<Goap::Fact> effects, s32 cost = 1)
{
    Goap::Action a;
    a.mName = name;
    a.mPre = std::move(pre);
    a.mEffects = std::move(effects);
    a.mCost = cost;
    return a;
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

// Whether a plan can be done step by step from a state, and ends with the goal
static bool PlanWorks(Goap::State state, const Goap::Plan& plan, const std::vector<Goap::Action>& actions, const std::vector<Goap::Fact>& goal)
{
    for (s32 step : plan.mSteps)
    {
        if (!Goap::Planner::Can(state, actions[step]))
        {
            return false;
        }
        Goap::Planner::Do(state, actions[step]);
    }
    return state.HasAll(goal);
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

static std::vector<Goap::Action> PocketActions(bool withExit2)
{
    const u32 kAt = Key::kRegion;
    const u32 kSw = 1210;
    const u32 kMine = 38012;
    std::vector<Goap::Action> actions = {
        Act("into", {{kAt, 1}}, {{kAt, 2}}),
        Act("lever", {{kAt, 2}}, {{kSw, 1}}),
        Act("back", {{kAt, 2}, {kMine, 1}}, {{kAt, 1}}),
        Act("blow", {{kAt, 1}}, {{kMine, 1}}),
        Act("exit", {{kAt, 1}}, {{Key::kExited, 1}}),
    };
    if (withExit2)
    {
        actions.push_back(Act("exit2", {{kAt, 2}}, {{Key::kExited, 1}}));
    }
    return actions;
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

static std::vector<Goap::Action> OneWayHoistActions(bool exitOpen)
{
    const u32 kAt = Key::kRegion;
    std::vector<Goap::Action> actions = {
        Act("hoist down", {{kAt, 1}}, {{kAt, 2}}),
        Act("slap lock", {{kAt, 2}}, {{1111, 1}}),
        Act("back up", {{kAt, 2}, {1011, 1}}, {{kAt, 1}}), // nothing gives 1011
    };
    if (exitOpen)
    {
        actions.push_back(Act("exit", {{kAt, 1}}, {{Key::kExited, 1}}));
    }
    else
    {
        actions.push_back(Act("exit", {{kAt, 1}, {602001, 1}}, {{Key::kExited, 1}})); // nothing known gives 602001
    }
    return actions;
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

// ---- NavGraph ----

static NavLine Line(s32 x1, s32 y1, s32 x2, s32 y2, s32 type)
{
    NavLine l;
    l.mX1 = x1;
    l.mY1 = y1;
    l.mX2 = x2;
    l.mY2 = y2;
    l.mType = type;
    return l;
}

static NavFeature Feature(FeatureKind kind, s32 x1, s32 y1, s32 x2, s32 y2)
{
    NavFeature f;
    f.mKind = kind;
    f.mX1 = x1;
    f.mY1 = y1;
    f.mX2 = x2;
    f.mY2 = y2;
    return f;
}

static bool HasEdge(const NavGraph& g, s32 from, s32 to, EdgeKind kind)
{
    for (const NavEdge& e : g.Edges())
    {
        if (e.mFrom == from && e.mTo == to && e.mKind == kind)
        {
            return true;
        }
    }
    return false;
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

static const NavEdge* FindEdge(const NavGraph& g, s32 from, s32 to, EdgeKind kind)
{
    for (const NavEdge& e : g.Edges())
    {
        if (e.mFrom == from && e.mTo == to && e.mKind == kind)
        {
            return &e;
        }
    }
    return nullptr;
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

// ---- Regions and the planning domain ----

// A corridor cut in two by a slam door on switch 5, a lever on the near side, the way out on the far side
static NavInput CorridorWithDoor()
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    NavFeature door = Feature(FeatureKind::eBarrier, 200, 80, 224, 104);
    door.mSwitch = 5;
    door.mStartClosed = true;
    in.mFeatures.push_back(door);
    NavFeature exit = Feature(FeatureKind::eDoor, 350, 80, 374, 104);
    exit.mDestPath = 2;
    exit.mDestCamera = 1;
    in.mFeatures.push_back(exit);
    return in;
}

static Entity MakeEntity(EntityKind kind, u32 id, s32 x1, s32 y1, s32 x2, s32 y2)
{
    Entity e;
    e.mKind = kind;
    e.mId = id;
    e.mX1 = x1;
    e.mY1 = y1;
    e.mX2 = x2;
    e.mY2 = y2;
    return e;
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

// FeeCo's path 4, Secret 21 as its data has it: a blind Mudokon, a Slog and four slam doors on the floor of 480, their levers
// on the floors of 380 above, and the foot switches that flip them as the Mudokon walks to the portal
static void SlogPenSecret(NavInput& in, World& world)
{
    in.mIsAe = true;
    in.mLines.push_back(Line(3012, 480, 3712, 480, 0));
    in.mLines.push_back(Line(3037, 380, 3187, 380, 0));
    in.mLines.push_back(Line(3262, 380, 3487, 380, 0));
    in.mLines.push_back(Line(3562, 380, 3687, 380, 0));
    const s32 doorX[4] = {3125, 3300, 3450, 3575};
    const s32 sw[4] = {2, 3, 4, 6};
    const s32 leverX[4] = {3100, 3251, 3425, 3600};
    for (s32 i = 0; i < 4; i++)
    {
        NavFeature door = Feature(FeatureKind::eBarrier, doorX[i], 480, doorX[i] + 24, 504);
        door.mSwitch = sw[i];
        door.mSolid = true;
        in.mFeatures.push_back(door);
        Entity lever = MakeEntity(EntityKind::eLever, 100 + static_cast<u32>(i), leverX[i], 360, leverX[i] + 76, 384);
        lever.mSwitch = sw[i];
        lever.mOp = 2;
        world.mEntities.push_back(lever);
    }
    const s32 plateX[4] = {3101, 3225, 3500, 3600};
    const s32 plateSw[4] = {6, 4, 3, 2};
    for (s32 i = 0; i < 4; i++)
    {
        Entity plate = MakeEntity(EntityKind::eFootSwitch, 200 + static_cast<u32>(i), plateX[i], 460, plateX[i] + 24, 484);
        plate.mSwitch = plateSw[i];
        plate.mInputs[0] = 1;
        world.mEntities.push_back(plate);
    }
    world.mEntities.push_back(MakeEntity(EntityKind::eSlog, 300, 3175, 459, 3200, 479));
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

// Two wheels that open the corridor's door only turned at the same time
static World TwoWheels()
{
    World world;
    // (wheels whose switch is only on while they turn)
    Entity wheelA = MakeEntity(EntityKind::eWorkWheel, 1, 100, 80, 124, 104);
    wheelA.mSwitch = 10;
    wheelA.mHoldOnly = true;
    Entity wheelB = MakeEntity(EntityKind::eWorkWheel, 2, 150, 80, 174, 104);
    wheelB.mSwitch = 11;
    wheelB.mHoldOnly = true;
    Entity logic = MakeEntity(EntityKind::eSwitchLogic, 3, 0, 0, 10, 10);
    logic.mSwitch = 5;
    logic.mInputs[0] = 10;
    logic.mInputs[1] = 11;
    world.mEntities = {wheelA, wheelB, logic};
    return world;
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

// Three wheels on a floor a lift's shaft goes through, a Mudokon at the middle one, and another on the floor below
// behind a wall a switch opens (the Slig Barracks' wheel room)
static NavInput WheelsOverALift()
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 300, 100, 0));
    in.mLines.push_back(Line(375, 100, 700, 100, 0));
    in.mLines.push_back(Line(0, 300, 300, 300, 0));
    in.mLines.push_back(Line(375, 300, 700, 300, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 300, 100, 375, 124));
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 300, 300, 375, 324));
    NavFeature wall = Feature(FeatureKind::eBarrier, 100, 280, 124, 304);
    wall.mSwitch = 7;
    wall.mStartClosed = true;
    in.mFeatures.push_back(wall);
    return in;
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

static NavInput CorridorWithMines()
{
    // Six mines in a row: too many to hop or to clear with a running jump
    NavInput in;
    in.mLines.push_back(Line(0, 100, 800, 100, 0));
    for (s32 i = 0; i < 6; i++)
    {
        NavFeature mine = Feature(FeatureKind::eHazard, 400 + i * 25, 80, 424 + i * 25, 104);
        mine.mSwitch = World::HazardSwitch(2000 + i);
        in.mFeatures.push_back(mine);
    }
    NavFeature exit = Feature(FeatureKind::eDoor, 700, 80, 724, 104);
    exit.mDestPath = 2;
    exit.mDestCamera = 1;
    in.mFeatures.push_back(exit);
    return in;
}

static World WorldWithMines(bool sack)
{
    World world;
    for (u32 i = 0; i < 6; i++)
    {
        Entity mine = MakeEntity(EntityKind::eMine, 2000 + i, 400 + i * 25, 80, 424 + i * 25, 104);
        mine.mSwitch = World::HazardSwitch(mine.mId);
        world.mEntities.push_back(mine);
    }
    if (sack)
    {
        world.mEntities.push_back(MakeEntity(EntityKind::eRockSack, 3000, 100, 10, 124, 34));
    }
    return world;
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

static StepKind FirstKind(const Domain& d, const Goap::Plan& plan)
{
    return d.mSteps[d.mActions[plan.mSteps.front()].mTag].mKind;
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

// ---- Pilot ----

// A stand-in for Abe: walks 5 pixels a frame while a direction is held, turns in 3 frames
struct FakeAbe final
{
    AbeState mState;
    s32 mTurning = 0;

    FakeAbe()
    {
        mState.mValid = true;
        mState.mMove = Move::eIdle;
        mState.mOnGround = true;
        mState.mX = 12;
        mState.mY = 100;
    }

    void Step(u32 bits)
    {
        mState.mFrame++;
        if (mTurning > 0)
        {
            if (--mTurning == 0)
            {
                mState.mFacingLeft = !mState.mFacingLeft;
                mState.mMove = Move::eIdle;
                mState.mMotion = 0;
            }
            return;
        }
        const bool left = (bits & Btn::eLeft) != 0;
        const bool right = (bits & Btn::eRight) != 0;
        if (left || right)
        {
            if (left != mState.mFacingLeft)
            {
                mTurning = 3;
                mState.mMove = Move::eTurn;
                mState.mMotion = 2;
                return;
            }
            mState.mMove = Move::eWalk;
            mState.mMotion = 1;
            mState.mX += left ? -5 : 5;
        }
        else if (mState.mMove == Move::eWalk)
        {
            // Stops on the grid, as the game does
            const s32 off = ((mState.mX - 12) % 25 + 25) % 25;
            if (off == 0)
            {
                mState.mMove = Move::eIdle;
                mState.mMotion = 0;
            }
            else
            {
                mState.mX += mState.mFacingLeft ? -5 : 5;
            }
        }
    }
};

static PilotStatus RunPrim(FakeAbe& abe, const Prim& prim, s32 maxFrames = 2000)
{
    Pilot pilot;
    pilot.Start(prim, abe.mState);
    for (s32 i = 0; i < maxFrames; i++)
    {
        u32 bits = 0;
        const PilotStatus status = pilot.Step(abe.mState, bits);
        if (status != PilotStatus::eRunning)
        {
            return status;
        }
        abe.Step(bits);
    }
    return PilotStatus::eRunning;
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

// A drill over a floor from x 300 to 500, parked at the left end; it goes out to the right and comes back
static SweepAt DrillAt(s32 offsetFromRight, s32 phase)
{
    SweepAt sweep;
    sweep.mId = 9;
    sweep.mSign = -1;
    sweep.mTravel = 200 * 256;
    sweep.mOffset = offsetFromRight * 256;
    sweep.mSpeed = 3 * 256;
    sweep.mPhase = phase;
    const s32 x = 500 - offsetFromRight;
    sweep.mX1 = x - 13;
    sweep.mX2 = x + 13;
    sweep.mY1 = 70;
    sweep.mY2 = 90;
    return sweep;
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

// AE, saving them, the Brewery: a drill that goes along over his head stood (its bottom over his box's top, 53 up) is no
// part of the cells under it, and the lift's stop there is ridden up from; the ride goes through the drill's way (p6/m/stand2)
static NavInput Zulag7Shaft(bool brewery)
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = true;
    in.mZulag7 = brewery;
    in.mLines.push_back(Line(775, 720, 950, 720, 0));
    in.mLines.push_back(Line(1025, 720, 1075, 720, 0));
    in.mLines.push_back(Line(787, 460, 950, 460, 0));
    NavFeature top = Feature(FeatureKind::eLiftStop, 950, 460, 1025, 484);
    top.mC = 1;
    NavFeature bottom = Feature(FeatureKind::eLiftStop, 950, 720, 1025, 744);
    bottom.mC = 2;
    in.mFeatures.push_back(top);
    in.mFeatures.push_back(bottom);
    in.mFeatures.push_back(Feature(FeatureKind::eSweep, 938, 639, 1050, 663));
    return in;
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

// AE, saving them, the Brewery: the Slogs of a screen come along their floor onto the next after him, where no bone of
// theirs holds them: that stretch is shut until they are gone, and the Shrykull's zap of their screen opens it (p6/r2)
static World Zulag7Slogs()
{
    World world;
    world.mBrewery = true;
    Entity slog = MakeEntity(EntityKind::eSlog, 7, 290, 76, 314, 100);
    slog.mSwitch = World::HazardSwitch(7);
    slog.mInputs[2] = 100;
    slog.mInputs[3] = 374;
    slog.mInputs[4] = 100;
    world.mEntities.push_back(slog);
    World::SlogFloor floor;
    floor.mSwitch = World::SlogFloorSwitch(100, 1);
    floor.mX1 = 375;
    floor.mX2 = 749;
    floor.mFloorY = 100;
    world.mSlogFloors.push_back(floor);
    return world;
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

// The Mines' path 10: the car comes down onto the screen of blind Mudokons that a Slig walks among. Saving them, the
// ride there waits on that Slig, shot from behind by the half-scale Slig over it, taken over from a ledge.
static void CarStopSligScene(NavGraph& g, World& world)
{
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(500, 600, 1350, 600, 4));
    in.mLines.push_back(Line(1050, 560, 1120, 560, 4));
    in.mLines.push_back(Line(250, 720, 1550, 720, 0));
    in.mLines.push_back(Line(260, 700, 1540, 700, 11));
    in.mLines.push_back(Line(1700, 720, 2400, 720, 0));
    in.mLines.push_back(Line(1710, 700, 2390, 700, 11));
    g.Build(in);
    Entity sleeper = MakeEntity(EntityKind::eSlig, 19002, 933, 580, 957, 604);
    sleeper.mHalf = true;
    sleeper.mState = 1;
    world.mEntities.push_back(sleeper);
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 20008, 1275, 700, 1299, 724));
    for (const s32 x : {1175, 1300})
    {
        Entity mud = MakeEntity(EntityKind::eMudokon, static_cast<u32>(20000 + x), x, 700, x + 24, 724);
        mud.mBlind = true;
        world.mEntities.push_back(mud);
    }
    world.mEntities.push_back(MakeEntity(EntityKind::eMineCar, 25000, 2000, 700, 2024, 724));
    // (and a lever by the sleeper: its pull wakes it)
    Entity lever = MakeEntity(EntityKind::eLever, 19001, 854, 580, 894, 604);
    lever.mHalf = true;
    lever.mSwitch = 221;
    lever.mOp = 2;
    world.mEntities.push_back(lever);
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

// A ledge over a floor a Scrab is loose on: the way down is there for the planner, for an Abe who is unseen
static bool NeedsUnseen(const Goap::Action& a)
{
    bool needs = false;
    for (const Goap::Fact& f : a.mPre)
    {
        needs = needs || (f.mKey == Key::kInvisNow && f.mValue == 1);
    }
    return needs;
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

TEST(BotVault, APortalIsHoppedIntoFromTwoCellsOffWhereverItsMiddleIs)
{
    // The portal's middle is 438, a pixel short of two cells from 487 (the Mudanchee vault's path 7)
    NavInput in;
    in.mLines.push_back(Line(378, 360, 675, 360, 0));
    in.mLines.push_back(Line(1575, 460, 1776, 460, 0));
    NavFeature portal = Feature(FeatureKind::ePortal, 426, 340, 450, 364);
    portal.mDir = 1;
    portal.mSwitch = 1;
    portal.mCamera = 2;
    portal.mDestCamera = 4;
    in.mFeatures.push_back(portal);
    NavFeature out = Feature(FeatureKind::ePortalExit, 1601, 440, 1626, 460);
    out.mCamera = 4;
    in.mFeatures.push_back(out);
    NavGraph g;
    g.Build(in);
    const s32 far = g.NodeAt(1612, 460, false);
    ASSERT_GE(far, 0);
    EXPECT_NE(FindEdge(g, g.NodeAt(487, 360, false), far, EdgeKind::ePortal), nullptr);
    EXPECT_EQ(FindEdge(g, g.NodeAt(462, 360, false), far, EdgeKind::ePortal), nullptr);
}

TEST(BotVault, ARunningJumpThroughAHoistCatchesTheLedgeOverIt)
{
    // A long floor, a ledge 100 over its right end with a hoist up to it that is taken facing right
    NavInput in;
    in.mLines.push_back(Line(1000, 460, 1400, 460, 0));
    in.mLines.push_back(Line(1325, 360, 1550, 360, 0));
    NavFeature hoist = Feature(FeatureKind::eHoist, 1326, 361, 1350, 463);
    hoist.mDir = 1;
    in.mFeatures.push_back(hoist);
    NavGraph g;
    g.Build(in);
    const s32 top = g.NodeAt(1337, 360, false);
    ASSERT_GE(top, 0);
    // From where a run is under way, well back along the floor
    const NavEdge* jump = FindEdge(g, g.NodeAt(1062, 460, false), top, EdgeKind::eRunJump);
    ASSERT_NE(jump, nullptr);
    // (dear, so that it is only taken with something after him)
    EXPECT_GE(jump->mCost, 400);
    // Not facing the other way
    EXPECT_EQ(FindEdge(g, g.NodeAt(1387, 460, false), top, EdgeKind::eRunJump), nullptr);
}

TEST(BotVault, WellsOfAChainThatGoByTheSameSwitchGoTheSameWay)
{
    // As in the Mudanchee vault's path 3: a well that with switch 145 on throws to a point over a second well,
    // which by the same switch throws up to a ledge (and with it off only along the floor)
    NavInput in;
    in.mLines.push_back(Line(419, 720, 705, 720, 0));
    in.mLines.push_back(Line(576, 460, 1830, 460, 0));
    in.mLines.push_back(Line(500, 80, 648, 80, 0));
    in.mLines.push_back(Line(550, 640, 623, 640, 0));
    NavFeature first = Feature(FeatureKind::eWellLocal, 500, 700, 525, 724);
    first.mSwitch = 145;
    first.mC = 611;
    first.mD = 636;
    first.mOnC = 587;
    first.mOnD = 407;
    in.mFeatures.push_back(first);
    NavFeature second = Feature(FeatureKind::eWellLocal, 577, 440, 601, 464);
    second.mSwitch = 145;
    second.mC = 634;
    second.mD = 455;
    second.mOnC = 561;
    second.mOnD = 92;
    in.mFeatures.push_back(second);
    NavGraph g;
    g.Build(in);
    const s32 at = g.NodeAt(512, 720, false);
    const s32 ledge = g.NodeAt(562, 80, false);
    ASSERT_GE(at, 0);
    ASSERT_GE(ledge, 0);
    const NavEdge* on = FindEdge(g, at, ledge, EdgeKind::eWell);
    ASSERT_NE(on, nullptr);
    s32 sw = 0;
    s32 value = 0;
    EXPECT_TRUE(g.Condition(*on, &sw, &value));
    EXPECT_EQ(sw, 145);
    EXPECT_EQ(value, 1);
}

// ---- What the Mudanchee vault's path 5 took ----

// Its first screen: a floor over another, a hoist at each end of the upper one, a Scrab up there and one shut in
// behind a gate below with the lock, and the gate's lever on the upper floor
static NavInput ScrabPenScreen()
{
    NavInput in;
    in.mLines.push_back(Line(18, 200, 1083, 200, 0));
    in.mLines.push_back(Line(100, 100, 948, 100, 0));
    NavFeature right = Feature(FeatureKind::eHoist, 925, 100, 950, 200);
    right.mDir = 0;
    in.mFeatures.push_back(right);
    NavFeature left = Feature(FeatureKind::eHoist, 100, 100, 124, 202);
    left.mDir = 1;
    in.mFeatures.push_back(left);
    NavFeature gate = Feature(FeatureKind::eBarrier, 200, 180, 224, 204);
    gate.mSolid = true;
    gate.mStartClosed = true;
    gate.mSwitch = 207;
    in.mFeatures.push_back(gate);
    return in;
}

static World ScrabPenWorld()
{
    World world;
    Entity up;
    up.mKind = EntityKind::eScrab;
    up.mId = 1;
    up.mX1 = 501;
    up.mX2 = 525;
    up.mY1 = 80;
    up.mY2 = 104;
    world.mEntities.push_back(up);
    Entity pen = up;
    pen.mId = 2;
    pen.mX1 = 100;
    pen.mX2 = 124;
    pen.mY1 = 180;
    pen.mY2 = 204;
    world.mEntities.push_back(pen);
    Entity lever;
    lever.mKind = EntityKind::eLever;
    lever.mId = 3;
    lever.mX1 = 300;
    lever.mX2 = 375;
    lever.mY1 = 80;
    lever.mY2 = 100;
    lever.mSwitch = 207;
    lever.mOp = 2;
    world.mEntities.push_back(lever);
    Entity lock;
    lock.mKind = EntityKind::eSlapLock;
    lock.mId = 4;
    lock.mX1 = 151;
    lock.mX2 = 175;
    lock.mY1 = 179;
    lock.mY2 = 203;
    lock.mSwitch = 219;
    world.mEntities.push_back(lock);
    return world;
}

TEST(BotVault, AScrabChasedOffTheEndOfItsFloorComesDownOnTheOneBelow)
{
    NavInput in = ScrabPenScreen();
    NavGraph g;
    g.Build(in);
    // From the hoist at the right end it lands a cell on, on the floor below
    EXPECT_EQ(Domain::LureLanding(g, g.NodeAt(937, 100, false)), g.NodeAt(962, 200, false));
    // Not from the middle of the floor
    EXPECT_EQ(Domain::LureLanding(g, g.NodeAt(512, 100, false)), -1);
    // And with floor at its height within three cells it jumps the gap instead
    in.mLines.push_back(Line(990, 100, 1070, 100, 0));
    NavGraph gap;
    gap.Build(in);
    EXPECT_EQ(Domain::LureLanding(gap, gap.NodeAt(937, 100, false)), -1);
}

TEST(BotVault, AScrabIsOnTheFloorItIsOnNotTheOneTheMapPutItOn)
{
    NavGraph g;
    g.Build(ScrabPenScreen());
    World world = ScrabPenWorld();
    EXPECT_TRUE(Domain::ScrabReaches(g, world, 512, 100, false));
    EXPECT_FALSE(Domain::ScrabReaches(g, world, 512, 200, false));
    // Lured off its floor, it is on the one below
    ScrabAt live;
    live.mId = 1;
    live.mX = 962;
    live.mY = 200;
    world.mScrabs.push_back(live);
    EXPECT_FALSE(Domain::ScrabReaches(g, world, 512, 100, false));
    EXPECT_TRUE(Domain::ScrabReaches(g, world, 512, 200, false));
    // And not past the gate, which is shut: with the one behind it dead, nothing gets at him there
    world.mScrabsKilled.insert(2);
    EXPECT_FALSE(Domain::ScrabReaches(g, world, 137, 200, false));
    EXPECT_TRUE(Domain::GateBetween(g, world, 137, 512, 200, false));
    world.mSwitches[207] = 1;
    EXPECT_FALSE(Domain::GateBetween(g, world, 137, 512, 200, false));
}

TEST(BotVault, ScrabsAreLuredOffALedgeAndShutInBehindAGateToGetAtALock)
{
    NavGraph g;
    g.Build(ScrabPenScreen());
    const World world = ScrabPenWorld();
    const s32 abe = g.NodeAt(512, 200, false);
    ASSERT_GE(abe, 0);
    const Domain d = Domain::Build(g, world, abe, [](s32)
                                   { return true; });
    const Goap::Plan plan = Goap::Planner::Find(d.mStart, {{Key::Switch(219), 1}}, d.mActions);
    ASSERT_TRUE(plan.mFound);
    std::vector<std::string> names;
    for (s32 step : plan.mSteps)
    {
        if (d.mSteps[d.mActions[step].mTag].mKind != StepKind::eCross)
        {
            names.push_back(d.mActions[step].mName);
        }
    }
    ASSERT_EQ(names.size(), 3u);
    EXPECT_EQ(names[0], "Lure the Scrabs off the ledge at 937,100");
    EXPECT_EQ(names[1], "Shut the Scrabs in right of the gate at 212,204 with Lever#3");
    EXPECT_EQ(names[2], "Use SlapLock#4 sw219 on");
    EXPECT_EQ(d.mSteps[d.mActions[plan.mSteps[0]].mTag].mKind, StepKind::eScrabLure);
}

TEST(BotVault, AMudokonsGateByAScrabIsOpenedWithTheScrabShutInBehindAnotherGateInAeSaveAll)
{
    // The Mudanchee vault's path 2, camera 6 (Secret 15): the Mudokon behind the gate of 87 (lever 5, which only sets
    // it), the Scrab that walks the floor, and the gate of 287 that the lever on the ledge over them toggles
    NavInput in;
    in.mLines.push_back(Line(25, 200, 350, 200, 0));
    in.mLines.push_back(Line(75, 100, 125, 100, 0));
    NavFeature hoist = Feature(FeatureKind::eHoist, 100, 100, 124, 202);
    hoist.mDir = 0;
    in.mFeatures.push_back(hoist);
    NavFeature muds = Feature(FeatureKind::eBarrier, 75, 180, 99, 204);
    muds.mSolid = true;
    muds.mStartClosed = true;
    muds.mSwitch = 210;
    in.mFeatures.push_back(muds);
    NavFeature pen = Feature(FeatureKind::eBarrier, 275, 180, 300, 204);
    pen.mSolid = true;
    pen.mStartClosed = false;
    pen.mSwitch = 209;
    in.mFeatures.push_back(pen);
    NavGraph g;
    g.Build(in);
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 6, 25, 180, 50, 200));
    world.mEntities.push_back(MakeEntity(EntityKind::eScrab, 2, 125, 180, 149, 204));
    Entity top = MakeEntity(EntityKind::eLever, 3, 50, 80, 125, 100);
    top.mSwitch = 209;
    top.mOp = 2;
    world.mEntities.push_back(top);
    Entity low = MakeEntity(EntityKind::eLever, 5, 99, 180, 174, 200);
    low.mSwitch = 210;
    world.mEntities.push_back(low);
    const s32 abe = g.NodeAt(112, 100, false);
    ASSERT_GE(abe, 0);
    const auto names = [&](bool saves)
    {
        std::vector<std::string> out;
        const Domain d = Domain::Build(g, world, abe, nullptr, false, saves);
        const Goap::Plan plan = Goap::Planner::Find(d.mStart, {{Key::Switch(210), 1}}, d.mActions);
        for (s32 step : plan.mFound ? plan.mSteps : std::vector<s32>())
        {
            if (d.mSteps[d.mActions[step].mTag].mKind != StepKind::eCross)
            {
                out.push_back(d.mActions[step].mName);
            }
        }
        return out;
    };
    // (without the power to go unseen, as here, there was no way)
    EXPECT_TRUE(names(false).empty());
    const std::vector<std::string> plan = names(true);
    ASSERT_EQ(plan.size(), 2u);
    EXPECT_EQ(plan[0].rfind("Shut the Scrabs in right of the gate at 287", 0), 0u);
    EXPECT_EQ(plan[1], "Use Lever#5 sw210 on, the Scrabs shut in");
}

TEST(BotVault, AHopDownOntoAWellGoesWhereTheWellLeads)
{
    // As measured in the Mudanchee vault's path 5: off the platform at 312,620 he comes down in the well at 212,
    // which throws him out at 612
    NavInput in;
    in.mLines.push_back(Line(301, 620, 475, 620, 0));
    in.mLines.push_back(Line(0, 720, 700, 720, 0));
    NavFeature well = Feature(FeatureKind::eWellLocal, 201, 700, 225, 724);
    well.mC = 612;
    well.mD = 716;
    in.mFeatures.push_back(well);
    NavGraph g;
    g.Build(in);
    const s32 from = g.NodeAt(312, 620, false);
    const s32 to = g.NodeAt(612, 720, false);
    ASSERT_GE(from, 0);
    ASSERT_GE(to, 0);
    bool found = false;
    for (const NavEdge& e : g.Edges())
    {
        if (e.mFrom == from && e.mTo == to && e.mKind == EdgeKind::eHop)
        {
            found = true;
            // (and it says which well, for what walks the floor the well is in)
            EXPECT_GE(e.mWell, 0);
        }
    }
    EXPECT_TRUE(found);
}

// A lock in a room with two Fleeches, as in the Mudanchee vault's path 2: a floor that leads west from the room, a
// floor over that with a hoist up to it at each end, and a well by the lock that throws him out far away
static NavInput FleechRoom(bool eastHoist)
{
    NavInput in;
    in.mLines.push_back(Line(430, 700, 1075, 700, 0));
    in.mLines.push_back(Line(526, 620, 900, 620, 0));
    in.mLines.push_back(Line(1200, 300, 1500, 300, 0));
    NavFeature west = Feature(FeatureKind::eHoist, 526, 620, 550, 700);
    west.mDir = 1;
    in.mFeatures.push_back(west);
    if (eastHoist)
    {
        NavFeature east = Feature(FeatureKind::eHoist, 876, 620, 900, 700);
        east.mDir = 0;
        in.mFeatures.push_back(east);
    }
    NavFeature well = Feature(FeatureKind::eWellLocal, 951, 680, 975, 704);
    well.mC = 1312;
    well.mD = 296;
    in.mFeatures.push_back(well);
    return in;
}

static World FleechRoomWorld()
{
    World world;
    Entity fleech;
    fleech.mKind = EntityKind::eFleech;
    fleech.mId = 1;
    fleech.mX1 = 901;
    fleech.mX2 = 925;
    fleech.mY1 = 679;
    fleech.mY2 = 703;
    world.mEntities.push_back(fleech);
    fleech.mId = 2;
    fleech.mX1 = 1026;
    fleech.mX2 = 1050;
    world.mEntities.push_back(fleech);
    Entity lock;
    lock.mKind = EntityKind::eSlapLock;
    lock.mId = 3;
    lock.mX1 = 1002;
    lock.mX2 = 1026;
    lock.mY1 = 680;
    lock.mY2 = 704;
    lock.mSwitch = 124;
    world.mEntities.push_back(lock);
    return world;
}

TEST(BotVault, ALockFleechesGuardIsAlsoSlappedUnseenWhileThePowerLasts)
{
    // The Mudanchee trial's last lock: its Fleeches take no notice of him unseen. So besides the way that wants
    // them dead there is one that wants him unseen, and it is only offered while there is time left for it.
    NavGraph g;
    g.Build(FleechRoom(true));
    World world = FleechRoomWorld();
    const s32 from = g.NodeAt(587, 700, false);
    const auto unseen = [&](const Domain& d) -> const Goap::Action*
    {
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.size() > 10 && a.mName.compare(a.mName.size() - 10, 10, " on unseen") == 0)
            {
                return &a;
            }
        }
        return nullptr;
    };
    {
        const Domain d = Domain::Build(g, world, from, nullptr);
        const Goap::Action* a = unseen(d);
        ASSERT_NE(a, nullptr);
        EXPECT_NE(std::find(a->mPre.begin(), a->mPre.end(), Goap::Fact{Key::kInvisNow, 1}), a->mPre.end());
        EXPECT_EQ(std::find(a->mPre.begin(), a->mPre.end(), Goap::Fact{Key::Mud(1), 2}), a->mPre.end());
        EXPECT_EQ(std::find(a->mPre.begin(), a->mPre.end(), Goap::Fact{Key::Mud(2), 2}), a->mPre.end());
    }
    // Unseen already and most of it gone: not enough for the way there, the slap and the way off
    world.mInvisible = true;
    world.mInvisLeft = 100;
    {
        const Domain d = Domain::Build(g, world, from, nullptr);
        EXPECT_EQ(unseen(d), nullptr);
    }
    world.mInvisLeft = 200;
    {
        const Domain d = Domain::Build(g, world, from, nullptr);
        EXPECT_NE(unseen(d), nullptr);
    }
}

TEST(BotVault, AFleechCrawlsClimbsAHoistAndFallsButTakesNoWell)
{
    NavGraph g;
    g.Build(FleechRoom(true));
    const World world = FleechRoomWorld();
    s32 walked = 0;
    for (const NavEdge& e : g.Edges())
    {
        const s32 frames = Domain::FleechFrames(g, world, e);
        switch (e.mKind)
        {
            case EdgeKind::eWalk:
                // (a cell every seven frames)
                EXPECT_EQ(frames, 7);
                walked++;
                break;
            case EdgeKind::eHoistUp:
                EXPECT_EQ(frames, 40);
                break;
            case EdgeKind::eFall:
            case EdgeKind::eHoistDown:
                EXPECT_EQ(frames, 21);
                break;
            default:
                EXPECT_EQ(frames, -1) << EdgeKindName(e.mKind);
                break;
        }
    }
    EXPECT_GT(walked, 0);
    // From the far end of the floor to the lock: as long as the floor is, and never to where the well leads
    const s32 lock = g.NodeAt(987, 700, false);
    const std::vector<s32> times = Domain::FleechTimes(g, world, {lock});
    EXPECT_EQ(times[g.NodeAt(537, 700, false)], 18 * 7);
    EXPECT_EQ(times[g.NodeAt(1312, 300, false)], 100000);
    // (and the other way round: from the lock to there)
    const std::vector<s32> from = Domain::FleechTimes(g, world, {lock}, -1, true);
    EXPECT_EQ(from[g.NodeAt(537, 700, false)], 18 * 7);
    EXPECT_EQ(from[g.NodeAt(1312, 300, false)], 100000);
}

TEST(BotVault, FleechesAreLedToTheFootOfAHoistAndTheLockGotAtTheOtherWay)
{
    NavGraph g;
    g.Build(FleechRoom(true));
    const World world = FleechRoomWorld();
    const NavGraph::EdgeCost any = [](const NavEdge& e) -> s32
    {
        return std::max(1, e.mCost);
    };
    const s32 lock = g.NodeAt(987, 700, false);
    const std::vector<s32> homes{g.NodeAt(912, 700, false), g.NodeAt(1037, 700, false)};
    const Domain::FleechLure lure = Domain::LureFleeches(g, world, homes, lock, any, any);
    ASSERT_TRUE(lure.mFound);
    // To the west hoist along the floor, back over the top, and whether to go on is settled at the top's east end
    EXPECT_EQ(lure.mBait, g.NodeAt(537, 700, false));
    EXPECT_EQ(lure.mCommit, g.NodeAt(887, 620, false));
    ASSERT_FALSE(lure.mBack.empty());
    EXPECT_EQ(g.Edges()[lure.mBack.front()].mKind, EdgeKind::eHoistUp);
    EXPECT_EQ(g.Edges()[lure.mBack.back()].mTo, lock);
    // (they lose three frames a cell on him)
    EXPECT_GE(lure.mLead, 40);
    // He shows himself along the floor, and leaves by the well
    ASSERT_FALSE(lure.mOut.empty());
    EXPECT_EQ(g.Nodes()[g.Edges()[lure.mOut.back()].mTo].mY, 700);
    ASSERT_FALSE(lure.mAway.empty());
    EXPECT_EQ(g.Edges()[lure.mAway.back()].mTo, g.NodeAt(1312, 300, false));
    // From where they would be at the hoist before him there is no such way
    const Domain::FleechLure late = Domain::LureFleeches(g, world, {g.NodeAt(587, 700, false)}, lock, any, any, -1, g.NodeAt(462, 700, false));
    EXPECT_FALSE(late.mFound);
}

TEST(BotVault, ALockFleechesGuardIsPlannedByLeadingThemOff)
{
    NavGraph g;
    g.Build(FleechRoom(true));
    const World world = FleechRoomWorld();
    const s32 abe = g.NodeAt(462, 700, false);
    ASSERT_GE(abe, 0);
    const Domain d = Domain::Build(g, world, abe, [](s32)
                                   { return true; });
    const Goap::Plan plan = Goap::Planner::Find(d.mStart, {{Key::Switch(124), 1}}, d.mActions);
    ASSERT_TRUE(plan.mFound);
    std::vector<std::string> names;
    for (s32 step : plan.mSteps)
    {
        if (d.mSteps[d.mActions[step].mTag].mKind != StepKind::eCross)
        {
            names.push_back(d.mActions[step].mName);
        }
    }
    ASSERT_EQ(names.size(), 1u);
    EXPECT_EQ(names[0], "Lead the Fleeches off and use SlapLock#3");
    EXPECT_EQ(d.mSteps[d.mActions[plan.mSteps.back()].mTag].mKind, StepKind::eFleechLure);
}

TEST(BotVault, FleechesShutInWithALockAreLetOutFirstToBeLedOff)
{
    // No hoist out of the room, and a gate across the floor that a lever at the far end opens
    NavInput in = FleechRoom(false);
    NavFeature gate = Feature(FeatureKind::eBarrier, 838, 680, 862, 704);
    gate.mSolid = true;
    gate.mStartClosed = true;
    gate.mSwitch = 121;
    in.mFeatures.push_back(gate);
    NavGraph g;
    g.Build(in);
    World world = FleechRoomWorld();
    Entity lever;
    lever.mKind = EntityKind::eLever;
    lever.mId = 4;
    lever.mX1 = 437;
    lever.mX2 = 512;
    lever.mY1 = 680;
    lever.mY2 = 700;
    lever.mSwitch = 121;
    lever.mOp = 2;
    world.mEntities.push_back(lever);
    const s32 abe = g.NodeAt(462, 700, false);
    ASSERT_GE(abe, 0);
    const Domain d = Domain::Build(g, world, abe, [](s32)
                                   { return true; });
    const Goap::Plan plan = Goap::Planner::Find(d.mStart, {{Key::Switch(124), 1}}, d.mActions);
    ASSERT_TRUE(plan.mFound);
    std::vector<std::string> names;
    for (s32 step : plan.mSteps)
    {
        if (d.mSteps[d.mActions[step].mTag].mKind != StepKind::eCross)
        {
            names.push_back(d.mActions[step].mName);
        }
    }
    ASSERT_EQ(names.size(), 2u);
    EXPECT_EQ(names[0], "Use Lever#4 sw121 on");
    EXPECT_EQ(names[1], "Lead the Fleeches off and use SlapLock#3");
}

// The Fleech room with a gate across its floor, a Scrab on the near side of it, the Fleeches asleep on the far side
// by a lock that gives the power to go unseen, and the gate's lever up on the ledge
static World ScrabHuntWorld()
{
    World world = FleechRoomWorld();
    for (Entity& e : world.mEntities)
    {
        if (e.mKind == EntityKind::eFleech)
        {
            e.mInputs[0] = 1;
        }
        if (e.mKind == EntityKind::eSlapLock)
        {
            e.mInputs[0] = 120;
        }
    }
    Entity scrab;
    scrab.mKind = EntityKind::eScrab;
    scrab.mId = 5;
    scrab.mX1 = 588;
    scrab.mX2 = 612;
    scrab.mY1 = 676;
    scrab.mY2 = 700;
    world.mEntities.push_back(scrab);
    Entity lever;
    lever.mKind = EntityKind::eLever;
    lever.mId = 4;
    lever.mX1 = 637;
    lever.mX2 = 712;
    lever.mY1 = 600;
    lever.mY2 = 620;
    lever.mSwitch = 121;
    lever.mOp = 2;
    world.mEntities.push_back(lever);
    return world;
}

static NavInput ScrabHuntRoom()
{
    NavInput in = FleechRoom(true);
    NavFeature gate = Feature(FeatureKind::eBarrier, 838, 680, 862, 704);
    gate.mSolid = true;
    gate.mStartClosed = true;
    gate.mSwitch = 121;
    in.mFeatures.push_back(gate);
    return in;
}

TEST(BotVault, AGateBetweenAScrabAndAPlaceIsWhatKeepsItOffOrCouldIfShut)
{
    NavGraph g;
    g.Build(ScrabHuntRoom());
    World world = ScrabHuntWorld();
    std::vector<Goap::Fact> keep;
    std::vector<Goap::Fact> shut;
    bool canShut = false;
    // Shut: it does not get to the far side, and the gate staying shut is why
    EXPECT_FALSE(Domain::ScrabReaches(g, world, 950, 700, false, false, &keep, &shut, &canShut));
    ASSERT_EQ(keep.size(), 1u);
    EXPECT_TRUE(keep[0] == (Goap::Fact{Key::Switch(121), 0}));
    EXPECT_TRUE(shut.empty());
    // Its own side it has
    EXPECT_TRUE(Domain::ScrabReaches(g, world, 700, 700, false, false));
    // Open: it does, and shutting the gate would stop it
    world.mSwitches[121] = 1;
    keep.clear();
    EXPECT_TRUE(Domain::ScrabReaches(g, world, 950, 700, false, false, &keep, &shut, &canShut));
    EXPECT_TRUE(keep.empty());
    ASSERT_EQ(shut.size(), 1u);
    EXPECT_TRUE(shut[0] == (Goap::Fact{Key::Switch(121), 0}));
    EXPECT_TRUE(canShut);
    // No gate between it and its own side: nothing to shut
    EXPECT_TRUE(Domain::ScrabReaches(g, world, 700, 700, false, false, &keep, &shut, &canShut));
    EXPECT_FALSE(canShut);
}

TEST(BotVault, FleechesOnAScrabsFloorAreKilledWithItBeforeTheLockTheyLieBy)
{
    NavGraph g;
    g.Build(ScrabHuntRoom());
    const World world = ScrabHuntWorld();
    const s32 abe = g.NodeAt(662, 620, false);
    ASSERT_GE(abe, 0);
    const Domain d = Domain::Build(g, world, abe, [](s32)
                                   { return true; });
    // The hunt: with the gate open and no power in hand (the chant would spend it), both Fleeches dead by it
    const Goap::Action* hunt = nullptr;
    const Goap::Action* lock = nullptr;
    for (const Goap::Action& a : d.mActions)
    {
        const DomainStep& step = d.mSteps[a.mTag];
        hunt = step.mKind == StepKind::eScrabHunt && step.mEntity == 5 && !hunt ? &a : hunt;
        lock = step.mKind == StepKind::eUse && step.mEntity == 3 && !lock ? &a : lock;
    }
    ASSERT_NE(hunt, nullptr);
    const auto has = [](const std::vector<Goap::Fact>& facts, const Goap::Fact& f)
    {
        return std::find(facts.begin(), facts.end(), f) != facts.end();
    };
    EXPECT_TRUE(has(hunt->mPre, {Key::Switch(121), 1}));
    EXPECT_TRUE(has(hunt->mPre, {Key::kInvisNow, 0}));
    EXPECT_TRUE(has(hunt->mEffects, {Key::Mud(1), 2}));
    EXPECT_TRUE(has(hunt->mEffects, {Key::Mud(2), 2}));
    // The lock: the one asleep beside it is its guard now that there is a way to kill it
    ASSERT_NE(lock, nullptr);
    EXPECT_TRUE(has(lock->mPre, {Key::Mud(2), 2}));
    // And the lever that opens the Scrab's gate for the hunt is not held back for the power
    for (const Goap::Action& a : d.mActions)
    {
        const DomainStep& step = d.mSteps[a.mTag];
        if (step.mKind == StepKind::eUse && step.mEntity == 4)
        {
            EXPECT_FALSE(has(a.mPre, {Key::kInvisNow, 1})) << a.mName;
        }
    }
    // Without the Scrab the Fleech asleep on the floor is no guard: the lock is slapped among them
    World none = world;
    none.mEntities.erase(std::remove_if(none.mEntities.begin(), none.mEntities.end(), [](const Entity& e)
                                        { return e.mKind == EntityKind::eScrab; }),
                         none.mEntities.end());
    const Domain plain = Domain::Build(g, none, abe, [](s32)
                                       { return true; });
    for (const Goap::Action& a : plain.mActions)
    {
        const DomainStep& step = plain.mSteps[a.mTag];
        EXPECT_NE(step.mKind, StepKind::eScrabHunt);
        if (step.mKind == StepKind::eUse && step.mEntity == 3)
        {
            EXPECT_FALSE(has(a.mPre, {Key::Mud(2), 2}));
        }
    }
}

TEST(BotVault, ASwitchThatFollowsAnotherIsSetAndUnsetWithIt)
{
    // A timer trigger's output: the lever's switch 121 moves 122 with it, both ways, and there is no step for it
    NavGraph g;
    g.Build(ScrabHuntRoom());
    World world = ScrabHuntWorld();
    Entity timer;
    timer.mKind = EntityKind::eSwitchLogic;
    timer.mId = 9;
    timer.mInputs[0] = 121;
    timer.mSwitch = 122;
    timer.mHoldOnly = true;
    world.mEntities.push_back(timer);
    const s32 abe = g.NodeAt(662, 620, false);
    ASSERT_GE(abe, 0);
    const Domain d = Domain::Build(g, world, abe, [](s32)
                                   { return true; });
    s32 on = 0;
    s32 off = 0;
    for (const Goap::Action& a : d.mActions)
    {
        const DomainStep& step = d.mSteps[a.mTag];
        EXPECT_FALSE(step.mKind == StepKind::eLogic && step.mEntity == 9);
        if (step.mKind == StepKind::eUse && step.mEntity == 4)
        {
            const bool setsOn = std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Switch(121), 1}) != a.mEffects.end();
            const Goap::Fact with{Key::Switch(122), setsOn ? 1 : 0};
            EXPECT_TRUE(std::find(a.mEffects.begin(), a.mEffects.end(), with) != a.mEffects.end()) << a.mName;
            on += setsOn ? 1 : 0;
            off += setsOn ? 0 : 1;
        }
    }
    EXPECT_GE(on, 1);
    EXPECT_GE(off, 1);
}

// The first screen of the sixth Mudanchee vault in small: a Scrab in a pen under a gap in the floor above, Fleeches
// shut in further on behind a gate with its lever outside, and a hoist up to the floor above beyond that
static NavInput FleechLeadRoom()
{
    NavInput in;
    in.mLines.push_back(Line(0, 460, 1456, 460, 0));
    in.mLines.push_back(Line(101, 360, 475, 360, 0));
    in.mLines.push_back(Line(525, 360, 1325, 360, 0));
    in.mLines.push_back(Line(250, 362, 250, 480, 1));
    in.mLines.push_back(Line(700, 360, 700, 480, 1));
    in.mLines.push_back(Line(825, 360, 825, 480, 1));
    NavFeature up = Feature(FeatureKind::eHoist, 1300, 360, 1324, 466);
    up.mDir = 0;
    in.mFeatures.push_back(up);
    NavFeature start = Feature(FeatureKind::eHoist, 100, 360, 124, 466);
    start.mDir = 1;
    in.mFeatures.push_back(start);
    NavFeature gate = Feature(FeatureKind::eBarrier, 975, 440, 999, 464);
    gate.mSolid = true;
    gate.mStartClosed = true;
    gate.mSwitch = 103;
    in.mFeatures.push_back(gate);
    return in;
}

static World FleechLeadWorld()
{
    World world;
    Entity fleech;
    fleech.mKind = EntityKind::eFleech;
    fleech.mY1 = 440;
    fleech.mY2 = 464;
    for (u32 i = 0; i < 3; i++)
    {
        fleech.mId = 1 + i;
        fleech.mX1 = 901 + 24 * static_cast<s32>(i);
        fleech.mX2 = fleech.mX1 + 24;
        world.mEntities.push_back(fleech);
    }
    Entity lever;
    lever.mKind = EntityKind::eLever;
    lever.mId = 4;
    lever.mX1 = 1025;
    lever.mX2 = 1100;
    lever.mY1 = 440;
    lever.mY2 = 460;
    lever.mSwitch = 103;
    lever.mOp = 2;
    world.mEntities.push_back(lever);
    Entity scrab;
    scrab.mKind = EntityKind::eScrab;
    scrab.mId = 5;
    scrab.mX1 = 427;
    scrab.mX2 = 452;
    scrab.mY1 = 442;
    scrab.mY2 = 462;
    world.mEntities.push_back(scrab);
    Entity lock;
    lock.mKind = EntityKind::eSlapLock;
    lock.mId = 6;
    lock.mX1 = 876;
    lock.mX2 = 900;
    lock.mY1 = 439;
    lock.mY2 = 463;
    lock.mSwitch = 106;
    lock.mInputs[0] = 120;
    world.mEntities.push_back(lock);
    return world;
}

TEST(BotVault, FleechesLetOutAreLedOverAGapToDropToAScrab)
{
    NavGraph g;
    g.Build(FleechLeadRoom());
    const World world = FleechLeadWorld();
    const s32 from = Domain::UseNode(g, world.mEntities[3], nullptr);
    ASSERT_GE(from, 0);
    const Domain::FleechLead lead = Domain::LeadFleeches(g, world, from, 103);
    ASSERT_TRUE(lead.mFound);
    EXPECT_EQ(lead.mScrab, 5u);
    EXPECT_EQ(lead.mGroup.size(), 3u);
    // They come up the hoist after him and along the floor above to its end over the pen
    bool hoist = false;
    for (s32 edge : lead.mWay)
    {
        hoist = hoist || g.Edges()[edge].mKind == EdgeKind::eHoistUp;
        EXPECT_GE(Domain::FleechFrames(g, world, g.Edges()[edge], 103), 0);
    }
    EXPECT_TRUE(hoist);
    EXPECT_EQ(g.Nodes()[lead.mDrop].mY, 360);
    EXPECT_GT(g.Nodes()[lead.mDrop].mX, 525);
    // He goes on by a hop they cannot make, and they come down in the pen
    EXPECT_LT(Domain::FleechFrames(g, world, g.Edges()[lead.mOver], 103), 0);
    EXPECT_EQ(g.Nodes()[lead.mLand].mY, 460);
    EXPECT_GT(g.Nodes()[lead.mLand].mX, 250);
    EXPECT_LT(g.Nodes()[lead.mLand].mX, 700);
    // The Scrab is taken over from across the gap, out of its reach and not right over them
    EXPECT_EQ(g.Nodes()[lead.mSpot].mY, 360);
    EXPECT_LT(g.Nodes()[lead.mSpot].mX, 475);
    EXPECT_FALSE(Domain::ScrabReaches(g, world, g.Nodes()[lead.mSpot].mX, 360, false, false));
    // With the gate open already there is nothing to let out
    World open = world;
    open.mSwitches[103] = 1;
    EXPECT_FALSE(Domain::LeadFleeches(g, open, from, 103).mFound);
    // Nor is there anywhere to lead them without the Scrab
    World none = world;
    none.mEntities.erase(std::remove_if(none.mEntities.begin(), none.mEntities.end(), [](const Entity& e)
                                        { return e.mKind == EntityKind::eScrab; }),
                         none.mEntities.end());
    EXPECT_FALSE(Domain::LeadFleeches(g, none, from, 103).mFound);
}

TEST(BotVault, LedFleechesGoneUpAHoistAreNotWaitedFor)
{
    World world;
    const s32 floorY = 400;
    const auto fleech = [](s32 x, s32 y, bool half, bool climbing)
    {
        RockAt f;
        f.mX = x;
        f.mY = y;
        f.mHalf = half;
        f.mClimbing = climbing;
        return f;
    };
    EXPECT_EQ(ScrabHuntTask::LedLeft(world, 500, floorY, false, false), ScrabHuntTask::Led::eNone);
    world.mFleechesAwake = {fleech(500, floorY, false, false)};
    EXPECT_EQ(ScrabHuntTask::LedLeft(world, 500, floorY, false, true), ScrabHuntTask::Led::eNear);
    world.mFleechesAwake = {fleech(500, floorY - 100, false, false)};
    EXPECT_EQ(ScrabHuntTask::LedLeft(world, 500, floorY, false, false), ScrabHuntTask::Led::eOffFloor);
    world.mFleechesAwake = {fleech(500, floorY - 10, false, true)};
    EXPECT_EQ(ScrabHuntTask::LedLeft(world, 500, floorY, false, false), ScrabHuntTask::Led::eOffFloor);
    world.mFleechesAwake = {fleech(500, floorY - 100, true, false)};
    EXPECT_EQ(ScrabHuntTask::LedLeft(world, 500, floorY, false, false), ScrabHuntTask::Led::eNone);
    world.mFleechesAwake = {fleech(1700, floorY - 100, false, false)};
    EXPECT_EQ(ScrabHuntTask::LedLeft(world, 500, floorY, false, false), ScrabHuntTask::Led::eNone);
}

TEST(BotVault, FledFleechesAreLedToTheScrabAgainTwice)
{
    EXPECT_TRUE(FleechLeadTask::LeadsAgain(true, true, 0));
    EXPECT_TRUE(FleechLeadTask::LeadsAgain(true, true, 1));
    EXPECT_FALSE(FleechLeadTask::LeadsAgain(true, true, 2));
    EXPECT_FALSE(FleechLeadTask::LeadsAgain(true, false, 0));
    EXPECT_FALSE(FleechLeadTask::LeadsAgain(false, true, 0));
}

TEST(BotVault, TheLeverThatLetsFleechesOutIsPulledToLeadThemToTheScrab)
{
    NavGraph g;
    g.Build(FleechLeadRoom());
    const World world = FleechLeadWorld();
    const s32 abe = g.NodeAt(137, 460, false);
    ASSERT_GE(abe, 0);
    const Domain d = Domain::Build(g, world, abe, [](s32)
                                   { return true; });
    const auto has = [](const std::vector<Goap::Fact>& facts, const Goap::Fact& f)
    {
        return std::find(facts.begin(), facts.end(), f) != facts.end();
    };
    const Goap::Action* lead = nullptr;
    for (const Goap::Action& a : d.mActions)
    {
        const DomainStep& step = d.mSteps[a.mTag];
        lead = step.mKind == StepKind::eFleechLead && step.mEntity == 4 ? &a : lead;
        // (pulled plainly it wants them dead first)
        if (step.mKind == StepKind::eUse && step.mEntity == 4 && has(a.mEffects, {Key::Switch(103), 1}))
        {
            EXPECT_TRUE(has(a.mPre, {Key::Mud(1), 2})) << a.mName;
        }
    }
    ASSERT_NE(lead, nullptr);
    // Not with the power in hand: the chant for the Scrab would spend it
    EXPECT_TRUE(has(lead->mPre, {Key::kInvisNow, 0}));
    EXPECT_TRUE(has(lead->mEffects, {Key::Switch(103), 1}));
    for (u32 f = 1; f <= 3; f++)
    {
        EXPECT_TRUE(has(lead->mEffects, {Key::Mud(f), 2}));
    }
    // And that is how the lock in their pen is got at
    const Goap::Plan plan = Goap::Planner::Find(d.mStart, {{Key::Switch(106), 1}}, d.mActions);
    ASSERT_TRUE(plan.mFound);
    std::vector<std::string> names;
    for (s32 step : plan.mSteps)
    {
        if (d.mSteps[d.mActions[step].mTag].mKind != StepKind::eCross)
        {
            names.push_back(d.mActions[step].mName);
        }
    }
    ASSERT_EQ(names.size(), 2u);
    EXPECT_EQ(names[0], "Let the Fleeches out with Lever#4 and lead them to Scrab#5");
    EXPECT_EQ(names[1], "Use SlapLock#6 sw106 on");
}

TEST(BotVault, AThingOnAScrabsFloorUnderALedgeIsUsedUnseen)
{
    // A floor with a Scrab that strikes at once, a ledge over it with a hoist down, and a lock on each
    NavInput in;
    in.mLines.push_back(Line(0, 460, 700, 460, 0));
    in.mLines.push_back(Line(200, 360, 300, 360, 0));
    NavFeature hoist = Feature(FeatureKind::eHoist, 200, 360, 224, 466);
    hoist.mDir = 1;
    in.mFeatures.push_back(hoist);
    NavGraph g;
    g.Build(in);
    World world;
    Entity scrab;
    scrab.mKind = EntityKind::eScrab;
    scrab.mId = 1;
    scrab.mX1 = 500;
    scrab.mX2 = 524;
    scrab.mY1 = 440;
    scrab.mY2 = 460;
    world.mEntities.push_back(scrab);
    Entity lock;
    lock.mKind = EntityKind::eSlapLock;
    lock.mId = 2;
    lock.mX1 = 400;
    lock.mX2 = 424;
    lock.mY1 = 440;
    lock.mY2 = 464;
    lock.mSwitch = 108;
    world.mEntities.push_back(lock);
    lock.mId = 3;
    lock.mX1 = 250;
    lock.mX2 = 274;
    lock.mY1 = 340;
    lock.mY2 = 364;
    lock.mSwitch = 107;
    world.mEntities.push_back(lock);
    const s32 abe = g.NodeAt(237, 360, false);
    ASSERT_GE(abe, 0);
    const auto unseen = [&](const World& w, u32 id) -> s32
    {
        const Domain d = Domain::Build(g, w, abe, [](s32)
                                       { return true; });
        s32 found = -1;
        for (const Goap::Action& a : d.mActions)
        {
            const DomainStep& step = d.mSteps[a.mTag];
            if (step.mKind == StepKind::eUse && step.mEntity == id)
            {
                found = std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::kInvisNow, 1}) != a.mPre.end() ? 1 : 0;
            }
        }
        return found;
    };
    // The one on its floor only unseen; the one on the ledge as he is
    EXPECT_EQ(unseen(world, 2), 1);
    EXPECT_EQ(unseen(world, 3), 0);
    // One that waits before it strikes is run from instead (the crossing is timed against its beat)
    World waits = world;
    waits.mEntities[0].mInputs[0] = 40;
    EXPECT_EQ(unseen(waits, 2), 0);
    // And with no Scrab there is nothing to hide from
    World none = world;
    none.mEntities.erase(none.mEntities.begin());
    EXPECT_EQ(unseen(none, 2), 0);
}

// The Mudomo hub's third ring: a floor with a Paramite on it, a ledge over it with the ring, and a web from the one
// up to the other
static NavInput WebRoom(bool web)
{
    NavInput in;
    in.mLines.push_back(Line(3000, 460, 3375, 460, 0));
    in.mLines.push_back(Line(3125, 340, 3250, 340, 0));
    if (web)
    {
        in.mLines.push_back(Line(3250, 340, 3250, 440, 8));
    }
    return in;
}

static World WebRoomWorld()
{
    World world;
    Entity ring;
    ring.mKind = EntityKind::ePullRing;
    ring.mId = 1;
    ring.mX1 = 3175;
    ring.mX2 = 3200;
    ring.mY1 = 250;
    ring.mY2 = 274;
    ring.mInputs[0] = 44;
    ring.mSwitch = 156;
    world.mEntities.push_back(ring);
    Entity paramite;
    paramite.mKind = EntityKind::eParamite;
    paramite.mId = 2;
    paramite.mX1 = 3200;
    paramite.mX2 = 3224;
    paramite.mY1 = 440;
    paramite.mY2 = 464;
    world.mEntities.push_back(paramite);
    return world;
}

static s32 ParamitePulls(const Domain& d)
{
    s32 count = 0;
    for (const Goap::Action& a : d.mActions)
    {
        count += a.mName.compare(0, 14, "Have Paramite#") == 0 ? 1 : 0;
    }
    return count;
}

TEST(BotParamite, AWebLeadsFromTheFloorAtItsFootToTheOneByItsTop)
{
    NavGraph g;
    g.Build(WebRoom(true));
    const s32 below = g.NodeAt(3212, 460, false);
    const s32 above = g.NodeAt(3187, 340, false);
    ASSERT_GE(below, 0);
    ASSERT_GE(above, 0);
    s32 webX = 0;
    EXPECT_TRUE(Domain::WebUp(g, below, above, &webX));
    EXPECT_EQ(webX, 3250);
    // (up only: it is got on from a jump at its foot)
    EXPECT_FALSE(Domain::WebUp(g, above, below, nullptr));
    NavGraph none;
    none.Build(WebRoom(false));
    EXPECT_FALSE(Domain::WebUp(none, none.NodeAt(3212, 460, false), none.NodeAt(3187, 340, false), nullptr));
}

TEST(BotParamite, AParamiteThatCanGetUnderARingIsHadToPullIt)
{
    // Taken over from a place on its screen that is not on its level, where no orb stops the chant
    NavGraph g;
    g.Build(WebRoom(true));
    World world = WebRoomWorld();
    const s32 from = g.NodeAt(3137, 340, false);
    {
        const Domain d = Domain::Build(g, world, from, nullptr);
        EXPECT_GT(ParamitePulls(d), 0);
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.compare(0, 14, "Have Paramite#") == 0)
            {
                // (never from its own floor: cornered it strikes)
                EXPECT_EQ(a.mName.find(",460"), std::string::npos) << a.mName;
                EXPECT_NE(std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Switch(156), 0}), a.mPre.end());
            }
        }
    }
    // No web: it cannot get to the ring's floor
    {
        NavGraph none;
        none.Build(WebRoom(false));
        const Domain d = Domain::Build(none, world, none.NodeAt(3137, 340, false), nullptr);
        EXPECT_EQ(ParamitePulls(d), 0);
    }
    // An orb on the screen: no chant
    {
        World orbed = world;
        Entity orb;
        orb.mKind = EntityKind::eSecurityOrb;
        orb.mId = 3;
        orb.mX1 = 3300;
        orb.mX2 = 3324;
        orb.mY1 = 380;
        orb.mY2 = 404;
        orbed.mEntities.push_back(orb);
        const Domain d = Domain::Build(g, orbed, from, nullptr);
        EXPECT_EQ(ParamitePulls(d), 0);
    }
    // One that is spawned later is not there to be taken over
    {
        World spawned = world;
        spawned.mEntities[1].mInputs[0] = 2;
        const Domain d = Domain::Build(g, spawned, from, nullptr);
        EXPECT_EQ(ParamitePulls(d), 0);
    }
}

// A floor 400 wide with Paramites seen on it
static NavInput ParamiteFloor(bool wall)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    if (wall)
    {
        in.mLines.push_back(Line(125, 40, 125, 100, 1));
    }
    return in;
}

static ParamiteAt SeenParamite(s32 x, s32 brain)
{
    ParamiteAt p;
    p.mId = 1;
    p.mX = x;
    p.mY = 100;
    p.mBrain = brain;
    return p;
}

TEST(BotParamite, ALoneParamiteWithLessThanEightCellsBehindItHasHimCornered)
{
    NavGraph g;
    g.Build(ParamiteFloor(false));
    World world;
    world.mParamites.push_back(SeenParamite(100, 0));
    // Its side of the floor ends 162 back from him: under the eight cells (200) it needs
    EXPECT_TRUE(Domain::ParamiteCornered(g, world, 162, 100, false));
    // 237 back is room enough
    EXPECT_FALSE(Domain::ParamiteCornered(g, world, 237, 100, false));
    // (a Paramite to his right is backed off to the right end instead)
    World right;
    right.mParamites.push_back(SeenParamite(300, 0));
    EXPECT_TRUE(Domain::ParamiteCornered(g, right, 237, 100, false));
    EXPECT_FALSE(Domain::ParamiteCornered(g, right, 12, 100, false));
    // Up its web it is not there, and one that is possessed is not a threat
    World hidden;
    hidden.mParamites.push_back(SeenParamite(100, 3));
    EXPECT_FALSE(Domain::ParamiteCornered(g, hidden, 162, 100, false));
    World possessed = world;
    possessed.mParamites[0].mPossessed = true;
    EXPECT_FALSE(Domain::ParamiteCornered(g, possessed, 162, 100, false));
}

TEST(BotParamite, AWallBetweenAParamiteAndHimTakesItsCornerAway)
{
    NavGraph g;
    g.Build(ParamiteFloor(true));
    World world;
    world.mParamites.push_back(SeenParamite(50, 0));
    EXPECT_FALSE(Domain::ParamiteCornered(g, world, 162, 100, false));
    EXPECT_FALSE(Domain::ParamitePack(g, world, 237, 100, false));
    // Without the wall the same place is a corner
    NavGraph open;
    open.Build(ParamiteFloor(false));
    EXPECT_TRUE(Domain::ParamiteCornered(open, world, 162, 100, false));
}

TEST(BotParamite, TwoSeenParamitesOnHisFloorMakeAPackButOneDoesNot)
{
    NavGraph g;
    g.Build(ParamiteFloor(false));
    World world;
    world.mParamites.push_back(SeenParamite(50, 0));
    EXPECT_FALSE(Domain::ParamitePack(g, world, 237, 100, false));
    world.mParamites.push_back(SeenParamite(300, 0));
    EXPECT_TRUE(Domain::ParamitePack(g, world, 237, 100, false));
    // One of the two up its web is not seen
    World hidden = world;
    hidden.mParamites[1].mBrain = 9;
    EXPECT_FALSE(Domain::ParamitePack(g, hidden, 237, 100, false));
    // Nor are two that are on another floor
    NavInput in = ParamiteFloor(false);
    in.mLines.push_back(Line(0, 300, 400, 300, 0));
    NavGraph two;
    two.Build(in);
    World below = world;
    below.mParamites[0].mY = 300;
    below.mParamites[1].mY = 300;
    EXPECT_FALSE(Domain::ParamitePack(two, below, 237, 100, false));
}

TEST(BotVault, AFleechEntirelyUnderALocksFloorIsNoGuardOfIt)
{
    NavGraph g;
    g.Build(FleechRoom(true));
    World world = FleechRoomWorld();
    const s32 abe = g.NodeAt(462, 700, false);
    ASSERT_GE(abe, 0);
    const auto guarded = [&](const World& w, u32 fleech) -> bool
    {
        const Domain d = Domain::Build(g, w, abe, [](s32)
                                       { return true; });
        for (const Goap::Action& a : d.mActions)
        {
            const DomainStep& step = d.mSteps[a.mTag];
            if (step.mKind == StepKind::eUse && step.mEntity == 3 && std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Mud(fleech), 2}) != a.mPre.end())
            {
                return true;
            }
        }
        return false;
    };
    EXPECT_TRUE(guarded(world, 2));
    // The same Fleech hung from the underside of the lock's floor
    world.mEntities[1].mY1 = 705;
    world.mEntities[1].mY2 = 729;
    EXPECT_FALSE(guarded(world, 2));
}

TEST(BotNav, ABirdPortalToAnotherPathIsAWayOutFromTwoCellsBeforeIt)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    NavFeature portal = Feature(FeatureKind::ePortal, 160, 80, 184, 104);
    portal.mDir = 0;
    portal.mDestPath = 5;
    portal.mDestCamera = 2;
    in.mFeatures.push_back(portal);
    NavGraph g;
    g.Build(in);
    ASSERT_EQ(g.Exits().size(), 1u);
    // (hopped into from two cells to its left)
    EXPECT_EQ(g.Exits()[0].mNode, g.NodeAt(112, 100, false));
    // One that stays in the path, into a screen it comes out on, is no exit
    in.mFeatures[0].mDestPath = -1;
    NavFeature out = Feature(FeatureKind::ePortalExit, 300, 80, 324, 104);
    out.mCamera = 2;
    in.mFeatures.push_back(out);
    NavGraph local;
    local.Build(in);
    EXPECT_TRUE(local.Exits().empty());
    // One into a screen of the path with nowhere there to come out is the game's end: a way out
    in.mFeatures.pop_back();
    NavGraph end;
    end.Build(in);
    EXPECT_EQ(end.Exits().size(), 1u);
}

static NavInput PackCorridor()
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 370, 100, 0));
    NavFeature exit = Feature(FeatureKind::eDoor, 346, 80, 370, 104);
    exit.mDestPath = 2;
    exit.mDestCamera = 1;
    in.mFeatures.push_back(exit);
    return in;
}

static World PackWorld(s32 paramites, bool meat, bool invisLock)
{
    World world;
    if (meat)
    {
        Entity sack = MakeEntity(EntityKind::eRockSack, 3000, 20, 80, 44, 104);
        sack.mInputs[1] = 1;
        world.mEntities.push_back(sack);
    }
    for (s32 i = 0; i < paramites; i++)
    {
        world.mEntities.push_back(MakeEntity(EntityKind::eParamite, 10 + i, 150 + i * 60, 80, 174 + i * 60, 104));
    }
    if (invisLock)
    {
        Entity lock = MakeEntity(EntityKind::eSlapLock, 4000, 60, 80, 84, 104);
        lock.mInputs[0] = 1;
        world.mEntities.push_back(lock);
    }
    return world;
}

// (the exit's preconditions, or none if it is not offered; and whether meat is thrown for the pack)
static bool PackExitNeedsFeeding(const World& world, bool* throws)
{
    NavGraph g;
    g.Build(PackCorridor());
    const Domain d = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr);
    bool fed = false;
    *throws = false;
    for (const Goap::Action& a : d.mActions)
    {
        if (a.mName.compare(0, 5, "Exit ") == 0)
        {
            fed = std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::kPackFed, 1}) != a.mPre.end();
        }
        *throws = *throws || a.mName.compare(0, 24, "Throw meat for the Param") == 0;
    }
    return fed;
}

TEST(BotParamite, AWayOutPastTwoParamitesOnItsLevelWantsMeatThrownFirst)
{
    bool throws = false;
    EXPECT_TRUE(PackExitNeedsFeeding(PackWorld(2, true, false), &throws));
    EXPECT_TRUE(throws);
}

TEST(BotParamite, OneParamiteOrNoMeatOrAGhostLockLeavesTheWayOutAlone)
{
    bool throws = true;
    // (one alone is cornered and left, not fed)
    EXPECT_FALSE(PackExitNeedsFeeding(PackWorld(1, true, false), &throws));
    EXPECT_FALSE(throws);
    EXPECT_FALSE(PackExitNeedsFeeding(PackWorld(2, false, false), &throws));
    EXPECT_FALSE(throws);
    // (he runs past them unseen instead)
    EXPECT_FALSE(PackExitNeedsFeeding(PackWorld(2, true, true), &throws));
    EXPECT_FALSE(throws);
}

// AE save_all: a door at the end of a short floor with a Paramite on its own on it (the Mudomo vault's path 12, door
// #8007 to path 15): it turns on him there, so the way out is only taken unseen. Not in `any`, nor with room behind it.
static bool CorneredExitWantsUnseen(s32 floorEnd, bool saves, bool possessed)
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = saves;
    in.mLines.push_back(Line(0, 100, floorEnd, 100, 0));
    NavFeature exit = Feature(FeatureKind::eDoor, 10, 80, 34, 104);
    exit.mDestPath = 2;
    exit.mDestCamera = 1;
    in.mFeatures.push_back(exit);
    NavGraph g;
    g.Build(in);
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eParamite, 10, 100, 80, 124, 104));
    if (possessed)
    {
        ParamiteAt p = SeenParamite(112, 0);
        p.mId = 10;
        p.mPossessed = true;
        world.mParamites.push_back(p);
    }
    const Domain d = Domain::Build(g, world, g.NodeAt(62, 100, false), nullptr, false, saves);
    bool unseen = false;
    bool offered = false;
    for (const Goap::Action& a : d.mActions)
    {
        if (a.mName.compare(0, 5, "Exit ") == 0)
        {
            offered = true;
            unseen = std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::kInvisNow, 1}) != a.mPre.end();
        }
    }
    EXPECT_TRUE(offered);
    return unseen;
}

TEST(BotParamite, ADoorWhereALoneParamiteCornersHimIsGoneThroughUnseen)
{
    EXPECT_TRUE(CorneredExitWantsUnseen(175, true, false));
    // (room behind it to back off into)
    EXPECT_FALSE(CorneredExitWantsUnseen(400, true, false));
    // (not saving them all: as before)
    EXPECT_FALSE(CorneredExitWantsUnseen(175, false, false));
    // (one he is in is no threat)
    EXPECT_FALSE(CorneredExitWantsUnseen(175, true, true));
}

// AE save_all: down onto a short floor with a Paramite on its own on it (the Mudomo vault's path 12, the hop onto the
// narrow ledge of 612,940): only unseen, or dearly as he is. Not in `any`, nor with room behind it, nor one he is in.
static bool CorneredLandingWantsUnseen(s32 floorEnd, bool saves, bool possessed, bool* seenToo)
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = saves;
    in.mLines.push_back(Line(0, 100, 100, 100, 0));
    in.mLines.push_back(Line(100, 200, floorEnd, 200, 0));
    NavGraph g;
    g.Build(in);
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eParamite, 10, 175, 180, 199, 204));
    ParamiteAt p = SeenParamite(187, 0);
    p.mId = 10;
    p.mY = 200;
    p.mPossessed = possessed;
    world.mParamites.push_back(p);
    const Domain d = Domain::Build(g, world, g.NodeAt(62, 100, false), nullptr, false, saves);
    bool unseen = false;
    bool offered = false;
    *seenToo = false;
    for (const Goap::Action& a : d.mActions)
    {
        // (and no dash past a Scrab there is none of, for the power it wants: the Mudomo vault's path 7, the drop onto the
        // Paramites' floor of 1460, 17 deaths)
        EXPECT_EQ(a.mName.find("past the Scrab"), std::string::npos) << a.mName;
        if (a.mName.compare(0, 11, "Cross fall ") == 0)
        {
            offered = true;
            const bool u = std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::kInvisNow, 1}) != a.mPre.end();
            unseen = unseen || u;
            *seenToo = *seenToo || !u;
        }
    }
    EXPECT_TRUE(offered);
    return unseen;
}

TEST(BotParamite, ALandingWhereALoneParamiteCornersHimIsCrossedOntoUnseen)
{
    bool seenToo = false;
    EXPECT_TRUE(CorneredLandingWantsUnseen(250, true, false, &seenToo));
    // (and as he is, dearly, where there is no power to be had)
    EXPECT_TRUE(seenToo);
    // (room behind it to back off into)
    EXPECT_FALSE(CorneredLandingWantsUnseen(600, true, false, &seenToo));
    // (not saving them all: as before)
    EXPECT_FALSE(CorneredLandingWantsUnseen(250, false, false, &seenToo));
    // (one he is in is no threat)
    EXPECT_FALSE(CorneredLandingWantsUnseen(250, true, true, &seenToo));
}

// AE save_all: down onto a floor of Fleeches a Paramite walks to: with them eaten first, or (dearly) unseen. The Mudomo
// vault's path 12 back from path 15: from 487,1380 onto the Fleeches of 1500, no Paramite to be taken over from there.
static void FleechFloorWays(bool saves, bool* eaten, bool* unseen)
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = saves;
    in.mLines.push_back(Line(0, 100, 100, 100, 0));
    in.mLines.push_back(Line(100, 200, 800, 200, 0));
    NavGraph g;
    g.Build(in);
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eParamite, 10, 575, 180, 599, 204));
    world.mEntities.push_back(MakeEntity(EntityKind::eFleech, 11, 300, 180, 324, 204));
    ParamiteAt p = SeenParamite(587, 0);
    p.mId = 10;
    p.mY = 200;
    world.mParamites.push_back(p);
    const Domain d = Domain::Build(g, world, g.NodeAt(62, 100, false), nullptr, false, saves);
    *eaten = false;
    *unseen = false;
    for (const Goap::Action& a : d.mActions)
    {
        if (a.mName.compare(0, 11, "Cross fall ") == 0)
        {
            *eaten = *eaten || std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Mud(11), 2}) != a.mPre.end();
            *unseen = *unseen || std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::kInvisNow, 1}) != a.mPre.end();
        }
    }
}

TEST(BotParamite, AWayOntoFleechesAParamiteEatsIsAlsoTakenUnseen)
{
    bool eaten = false;
    bool unseen = false;
    FleechFloorWays(true, &eaten, &unseen);
    EXPECT_TRUE(eaten);
    EXPECT_TRUE(unseen);
    // (not saving them all: as before)
    FleechFloorWays(false, &eaten, &unseen);
    EXPECT_FALSE(unseen);
}

TEST(BotParamite, ParamitesOnAnotherFloorOfTheScreenAreNotOnTheWaysLevel)
{
    NavInput in = PackCorridor();
    in.mLines.push_back(Line(0, 220, 370, 220, 0));
    NavGraph g;
    g.Build(in);
    World world = PackWorld(2, true, false);
    const s32 up = g.NodeAt(162, 100, false);
    const s32 down = g.NodeAt(162, 220, false);
    ASSERT_GE(up, 0);
    ASSERT_GE(down, 0);
    EXPECT_TRUE(Domain::PackLevel(g, world, up));
    EXPECT_FALSE(Domain::PackLevel(g, world, down));
    world.mEntities.pop_back();
    EXPECT_FALSE(Domain::PackLevel(g, world, up));
}

// A floor cut by a gate that starts shut: a lever on the left whose switch wakes a Fleech, and a foot switch at
// each end of the floor that works the gate (the one beyond it sets, the other clears, unless they are swapped)
static NavInput FleechPenRoom()
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    NavFeature gate = Feature(FeatureKind::eBarrier, 200, 80, 224, 104);
    gate.mSwitch = 60;
    gate.mStartClosed = true;
    gate.mSolid = true;
    in.mFeatures.push_back(gate);
    return in;
}

static World FleechPenWorld(bool sameSide)
{
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eLever, 1, 25, 80, 99, 104));
    world.mEntities.back().mSwitch = 50;
    world.mEntities.push_back(MakeEntity(EntityKind::eFleech, 2, 300, 80, 324, 104));
    world.mEntities.back().mSwitch = 50;
    Entity on = MakeEntity(EntityKind::eFootSwitch, 3, 340, 90, 364, 104);
    on.mSwitch = 60;
    on.mOp = 0;
    world.mEntities.push_back(on);
    Entity off = MakeEntity(EntityKind::eFootSwitch, 4, 100, 90, 124, 104);
    off.mSwitch = 60;
    off.mOp = 1;
    if (sameSide)
    {
        off.mX1 = 240;
        off.mX2 = 264;
    }
    world.mEntities.push_back(off);
    return world;
}

TEST(BotVault, AFleechPenNeedsOneFootSwitchEachSideOfTheGate)
{
    NavGraph g;
    g.Build(FleechPenRoom());
    const World world = FleechPenWorld(false);
    s32 gate = -1;
    s32 open = -1;
    s32 shut = -1;
    std::vector<u32> group;
    ASSERT_TRUE(Domain::FleechPen(g, world, world.mEntities[0], &gate, &open, &shut, &group));
    EXPECT_EQ(g.Input().mFeatures[gate].mSwitch, 60);
    EXPECT_EQ(open, g.NodeAt(352, 100, false));
    EXPECT_EQ(shut, g.NodeAt(112, 100, false));
    ASSERT_EQ(group.size(), 1u);
    EXPECT_EQ(group[0], 2u);
    // Both on the lever's side: nothing beyond the gate to open it from
    const World same = FleechPenWorld(true);
    EXPECT_FALSE(Domain::FleechPen(g, same, same.mEntities[0], &gate, &open, &shut, &group));
    // A lever that wakes no Fleech has no pen
    World calm = world;
    calm.mEntities[1].mSwitch = 51;
    EXPECT_FALSE(Domain::FleechPen(g, calm, calm.mEntities[0], &gate, &open, &shut, &group));
}

TEST(BotVault, ALeverThatWakesFleechesIsOfferedWithTheGateShutBehindThem)
{
    NavGraph g;
    g.Build(FleechPenRoom());
    const auto offered = [&](const World& w) -> bool
    {
        const Domain d = Domain::Build(g, w, g.NodeAt(12, 100, false), nullptr);
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.find("and shut its Fleeches in behind the gate") != std::string::npos)
            {
                return true;
            }
        }
        return false;
    };
    EXPECT_TRUE(offered(FleechPenWorld(false)));
    EXPECT_FALSE(offered(FleechPenWorld(true)));
}

// The fourth Mudanchee vault's Secret 14, cut down: a lever on a top floor whose electric wall a zone round it puts off
// again at once (a flash), a Fleech on the floor under the wall and a Mudokon further along that floor
static NavInput WallFryRoom(bool flash)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    in.mLines.push_back(Line(0, 200, 400, 200, 0));
    NavFeature wall = Feature(FeatureKind::eBarrier, 200, 80, 224, 104);
    wall.mSwitch = 39;
    wall.mBeam = true;
    in.mFeatures.push_back(wall);
    if (flash)
    {
        NavFeature zone = Feature(FeatureKind::eSwitchZone, 0, 0, 400, 250);
        zone.mSwitch = 39;
        zone.mA = 1;
        in.mFeatures.push_back(zone);
    }
    return in;
}

static World WallFryWorld()
{
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eLever, 1, 25, 80, 99, 104));
    world.mEntities.back().mSwitch = 39;
    world.mEntities.back().mOp = 2;
    world.mEntities.push_back(MakeEntity(EntityKind::eFleech, 2, 300, 180, 324, 204));
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 3, 25, 180, 49, 204));
    return world;
}

TEST(BotVault, FleechesUnderAWallThatFlashesAreFriedForTheMudokonsAlongTheirFloor)
{
    NavGraph g;
    g.Build(WallFryRoom(true));
    const World world = WallFryWorld();
    Domain::WallFry fry;
    ASSERT_TRUE(Domain::WallFleeches(g, world, world.mEntities[0], &fry));
    ASSERT_EQ(fry.mFleeches.size(), 1u);
    EXPECT_EQ(fry.mFleeches[0], 2u);
    ASSERT_EQ(fry.mMuds.size(), 1u);
    EXPECT_EQ(fry.mMuds[0], 3u);
    EXPECT_EQ(fry.mBeamX1, 200);
    EXPECT_EQ(fry.mWallY, 100);
    EXPECT_EQ(fry.mFloorY, 204);
    // A wall that stays on is not this (nor is a run with no Mudokons to save)
    NavGraph steady;
    steady.Build(WallFryRoom(false));
    EXPECT_FALSE(Domain::WallFleeches(steady, world, world.mEntities[0], &fry));
    World none = world;
    none.mEntities.pop_back();
    EXPECT_FALSE(Domain::WallFleeches(g, none, none.mEntities[0], &fry));
    // Offered only when saving them
    const auto offered = [&](bool saves)
    {
        const Domain d = Domain::Build(g, world, g.NodeAt(112, 100, false), nullptr, false, saves);
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.rfind("Fry the Fleeches with Lever#1", 0) == 0)
            {
                return std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Mud(2), 2}) != a.mEffects.end();
            }
        }
        return false;
    };
    EXPECT_TRUE(offered(true));
    EXPECT_FALSE(offered(false));
}

static const NavEdge* FindWellEdge(const NavGraph& g, s32 from, s32 to)
{
    for (const NavEdge& e : g.Edges())
    {
        if (e.mFrom == from && e.mTo == to && e.mWell >= 0)
        {
            return &e;
        }
    }
    return nullptr;
}

// A well that names no place to throw him to, on a floor with a ledge up and to its right whose hoist ends above
// the floor but reaches into the rise
static NavInput RiseRoom(bool hoist)
{
    NavInput in;
    in.mLines.push_back(Line(0, 724, 400, 724, 0));
    in.mLines.push_back(Line(250, 600, 400, 600, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eWellLocal, 201, 700, 225, 724));
    if (hoist)
    {
        in.mFeatures.push_back(Feature(FeatureKind::eHoist, 250, 600, 275, 690));
    }
    return in;
}

TEST(BotNav, AWellThatNamesNoPlaceLeavesHimHungFromAHoistInItsRise)
{
    NavGraph g;
    g.Build(RiseRoom(true));
    const s32 well = g.NodeAt(212, 724, false);
    const s32 ledge = g.NodeAt(262, 600, false);
    ASSERT_GE(well, 0);
    ASSERT_GE(ledge, 0);
    EXPECT_NE(FindWellEdge(g, well, ledge), nullptr);
    // Without the hoist he comes down on the floor, two cells to the right
    NavGraph none;
    none.Build(RiseRoom(false));
    EXPECT_EQ(FindWellEdge(none, well, none.NodeAt(262, 600, false)), nullptr);
    EXPECT_NE(FindWellEdge(none, well, none.NodeAt(262, 724, false)), nullptr);
}

TEST(BotNav, LettingGoDownAHoistOntoAWellOnTheFloorBelowGoesWhereTheWellLeads)
{
    // The well stands on the floor under the hoist, its box reaching well up from it
    NavInput in;
    in.mLines.push_back(Line(150, 100, 400, 100, 0));
    in.mLines.push_back(Line(0, 400, 400, 400, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 200, 100, 224, 400));
    NavFeature well = Feature(FeatureKind::eWellLocal, 200, 340, 224, 404);
    well.mC = 337;
    well.mD = 396;
    in.mFeatures.push_back(well);
    NavGraph g;
    g.Build(in);
    const s32 top = g.NodeAt(212, 100, false);
    ASSERT_GE(top, 0);
    const NavEdge* out = FindEdge(g, top, g.NodeAt(337, 400, false), EdgeKind::eHoistDown);
    ASSERT_NE(out, nullptr);
    EXPECT_GE(out->mWell, 0);
    // (not straight down to the floor under him)
    EXPECT_EQ(FindEdge(g, top, g.NodeAt(212, 400, false), EdgeKind::eHoistDown), nullptr);
    // A well beside the shaft is not one he lands in
    in.mFeatures[1].mX1 = 300;
    in.mFeatures[1].mX2 = 324;
    NavGraph apart;
    apart.Build(in);
    EXPECT_NE(FindEdge(apart, top, apart.NodeAt(212, 400, false), EdgeKind::eHoistDown), nullptr);
}

TEST(BotNav, AnOpenTrapDoorOverAWellItsSwitchTurnsDropsHimWhereTheWellThrowsHimWhileItIsOn)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 200, 100, 0));
    in.mLines.push_back(Line(250, 100, 400, 100, 0));
    in.mLines.push_back(Line(250, 300, 400, 300, 0));
    in.mLines.push_back(Line(0, 400, 400, 400, 0));
    NavFeature trap = Feature(FeatureKind::eTrapDoor, 200, 100, 250, 120);
    trap.mSwitch = 7;
    trap.mStartClosed = true;
    in.mFeatures.push_back(trap);
    // (it names no place with its switch off; with it on it throws him onto the floor between)
    NavFeature well = Feature(FeatureKind::eWellLocal, 205, 200, 230, 224);
    well.mSwitch = 7;
    well.mOnC = 337;
    well.mOnD = 296;
    in.mFeatures.push_back(well);
    NavGraph g;
    g.Build(in);
    const s32 on = g.NodeAt(212, 100, false);
    const s32 thrown = g.NodeAt(337, 300, false);
    const s32 under = g.NodeAt(212, 400, false);
    ASSERT_GE(on, 0);
    ASSERT_GE(thrown, 0);
    ASSERT_GE(under, 0);
    const NavEdge* fall = FindEdge(g, on, thrown, EdgeKind::eFall);
    ASSERT_NE(fall, nullptr);
    EXPECT_GE(fall->mWell, 0);
    EXPECT_EQ(FindEdge(g, on, under, EdgeKind::eFall), nullptr);
    // (and it is only open with the switch on)
    s32 sw = 0;
    s32 value = -1;
    EXPECT_TRUE(g.Condition(*fall, &sw, &value));
    EXPECT_EQ(sw, 7);
    EXPECT_EQ(value, 1);
}

TEST(BotNav, RolledOffALowEndOverAGapHeClearsItToTheFloorFortyDown)
{
    // A drill that comes over the end of the floor keeps him rolling, and the next floor starts two cells out
    NavInput in;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    in.mLines.push_back(Line(450, 140, 700, 140, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eSweep, 300, 40, 420, 64));
    NavGraph g;
    g.Build(in);
    const s32 end = g.NodeAt(387, 100, false);
    const s32 over = g.NodeAt(462, 140, false);
    ASSERT_GE(end, 0);
    ASSERT_GE(over, 0);
    EXPECT_TRUE(g.Nodes()[end].mLow);
    EXPECT_NE(FindEdge(g, end, over, EdgeKind::eFall), nullptr);
    // Standing upright he walks off the end into the gap instead
    NavInput tall = in;
    tall.mFeatures.clear();
    NavGraph upright;
    upright.Build(tall);
    EXPECT_EQ(FindEdge(upright, upright.NodeAt(387, 100, false), upright.NodeAt(462, 140, false), EdgeKind::eFall), nullptr);
    // A drop of 20 is a step down, not one that carries him that far
    NavInput shallow = in;
    shallow.mLines[1] = Line(450, 120, 700, 120, 0);
    NavGraph step;
    step.Build(shallow);
    EXPECT_EQ(FindEdge(step, step.NodeAt(387, 100, false), step.NodeAt(462, 120, false), EdgeKind::eFall), nullptr);
}

// ---- A Paramite that is played: its way, its floors, its rings ----

static bool HasLeg(const std::vector<Domain::ParaLeg>& legs, Domain::ParaLeg::Kind kind)
{
    for (const Domain::ParaLeg& leg : legs)
    {
        if (leg.mKind == kind)
        {
            return true;
        }
    }
    return false;
}

TEST(BotParamite, AWalkAlongOneFloorIsOneLeg)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    NavGraph g;
    g.Build(in);
    const World world;
    std::vector<Domain::ParaLeg> legs;
    ASSERT_TRUE(Domain::ParamiteRoute(g, world, g.NodeAt(12, 100, false), g.NodeAt(312, 100, false), &legs));
    ASSERT_EQ(legs.size(), 1u);
    EXPECT_EQ(legs[0].mKind, Domain::ParaLeg::eWalk);
    EXPECT_EQ(legs[0].mTo, g.NodeAt(312, 100, false));
}

TEST(BotParamite, AWebIsClimbedDownFromTheLedgeAndUpFromTheFloor)
{
    // A ledge too high to fall from (210), so the web is the way down
    NavInput in;
    in.mLines.push_back(Line(0, 460, 400, 460, 0));
    in.mLines.push_back(Line(100, 250, 250, 250, 0));
    in.mLines.push_back(Line(250, 250, 250, 440, 8));
    NavGraph g;
    g.Build(in);
    const World world;
    const s32 ledge = g.NodeAt(212, 250, false);
    const s32 floor = g.NodeAt(212, 460, false);
    ASSERT_GE(ledge, 0);
    ASSERT_GE(floor, 0);
    std::vector<Domain::ParaLeg> down;
    ASSERT_TRUE(Domain::ParamiteRoute(g, world, ledge, floor, &down));
    EXPECT_TRUE(HasLeg(down, Domain::ParaLeg::eWebDown));
    EXPECT_FALSE(HasLeg(down, Domain::ParaLeg::eWebUp));
    for (const Domain::ParaLeg& leg : down)
    {
        if (leg.mKind == Domain::ParaLeg::eWebDown)
        {
            EXPECT_EQ(leg.mX, 250);
        }
    }
    std::vector<Domain::ParaLeg> up;
    ASSERT_TRUE(Domain::ParamiteRoute(g, world, floor, ledge, &up));
    EXPECT_TRUE(HasLeg(up, Domain::ParaLeg::eWebUp));
    // Without the web there is no way up at all
    in.mLines.pop_back();
    NavGraph none;
    none.Build(in);
    EXPECT_FALSE(Domain::ParamiteRoute(none, world, none.NodeAt(212, 460, false), none.NodeAt(212, 250, false), nullptr));
}

TEST(BotParamite, AWebAFewCellsOffTheEndOfAFloorIsHoppedInto)
{
    // AE, saving them: a web hanging past the end of a floor, 88 off it, its top by a ledge 80 up (the Mudomo vault's
    // path 14: from 662,700 into the web at 625 and up it to 612,640)
    NavInput in;
    in.mLines.push_back(Line(0, 460, 200, 460, 0));
    in.mLines.push_back(Line(275, 380, 450, 380, 0));
    in.mLines.push_back(Line(275, 380, 275, 520, 8));
    in.mSaves = true;
    NavGraph g;
    g.Build(in);
    const World world;
    const s32 floor = g.NodeAt(187, 460, false);
    const s32 ledge = g.NodeAt(312, 380, false);
    ASSERT_GE(floor, 0);
    ASSERT_GE(ledge, 0);
    std::vector<Domain::ParaLeg> legs;
    ASSERT_TRUE(Domain::ParamiteRoute(g, world, floor, ledge, &legs));
    EXPECT_TRUE(HasLeg(legs, Domain::ParaLeg::eHop));
    // Not when he is not saving them, nor in AO
    in.mSaves = false;
    NavGraph plain;
    plain.Build(in);
    EXPECT_FALSE(Domain::ParamiteRoute(plain, world, plain.NodeAt(187, 460, false), plain.NodeAt(312, 380, false), nullptr));
    in.mSaves = true;
    in.mIsAe = false;
    NavGraph ao;
    ao.Build(in);
    EXPECT_FALSE(Domain::ParamiteRoute(ao, world, ao.NodeAt(187, 460, false), ao.NodeAt(312, 380, false), nullptr));
    // Nor when asked for the ways along its floors only (ParamiteFleeches: the Mudomo vault's path 12)
    EXPECT_FALSE(Domain::ParamiteRoute(g, world, floor, ledge, nullptr, nullptr, false));
}

static World OrdersWorld()
{
    // Two Paramites on a floor of one screen, a ring over each and one over where each stops when followed: the Mudomo
    // vault's path 14, camera 9
    World world;
    const auto add = [&](EntityKind kind, u32 id, s32 x, s32 y, s32 sw)
    {
        Entity e;
        e.mKind = kind;
        e.mId = id;
        e.mX1 = x - 12;
        e.mX2 = x + 12;
        e.mY1 = y - 24;
        e.mY2 = y;
        e.mSwitch = sw;
        if (kind == EntityKind::ePullRing)
        {
            e.mInputs[0] = 44;
        }
        world.mEntities.push_back(e);
    };
    add(EntityKind::eParamite, 1, 3337, 360, 0);
    add(EntityKind::eParamite, 2, 3137, 360, 0);
    add(EntityKind::ePullRing, 3, 3337, 294, 171);
    add(EntityKind::ePullRing, 4, 3137, 294, 172);
    add(EntityKind::ePullRing, 5, 3287, 294, 173);
    add(EntityKind::ePullRing, 6, 3187, 294, 174);
    // the one played, on another screen below
    add(EntityKind::eParamite, 7, 3062, 700, 0);
    return world;
}

TEST(BotParamite, TheOtherParamitesOfAScreenAreHadToPullTheirRingsByGameSpeak)
{
    NavInput in;
    in.mLines.push_back(Line(3100, 360, 3375, 360, 0));
    in.mLines.push_back(Line(3000, 460, 3375, 460, 0));
    in.mLines.push_back(Line(3000, 700, 3375, 700, 0));
    in.mLines.push_back(Line(3025, 460, 3025, 700, 8));
    in.mSaves = true;
    NavGraph g;
    g.Build(in);
    const World world = OrdersWorld();
    const s32 from = g.NodeAt(3062, 700, false);
    ASSERT_GE(from, 0);
    Domain::ParamiteOrders orders;
    ASSERT_TRUE(Domain::ParamiteOrdersFrom(g, world, 7, from, orders));
    EXPECT_EQ(orders.mHeard.size(), 2u);
    EXPECT_EQ(orders.mWork.size(), 2u);
    EXPECT_NE(std::find(orders.mWork.begin(), orders.mWork.end(), 3u), orders.mWork.end());
    EXPECT_NE(std::find(orders.mWork.begin(), orders.mWork.end(), 4u), orders.mWork.end());
    // (it speaks off their floor)
    EXPECT_NE(g.Nodes()[orders.mTalk].mY, 360);
    // Their rings pulled already: nothing to have them do
    World pulled = world;
    pulled.mSwitches[171] = 1;
    pulled.mSwitches[172] = 1;
    EXPECT_FALSE(Domain::ParamiteOrdersFrom(g, pulled, 7, from, orders));
}

TEST(BotParamite, AGapOfThreeCellsIsHoppedToTheFourthAndOneOfFourIsNot)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 100, 100, 0));
    in.mLines.push_back(Line(175, 100, 300, 100, 0));
    NavGraph g;
    g.Build(in);
    const World world;
    std::vector<Domain::ParaLeg> legs;
    ASSERT_TRUE(Domain::ParamiteRoute(g, world, g.NodeAt(12, 100, false), g.NodeAt(212, 100, false), &legs));
    ASSERT_TRUE(HasLeg(legs, Domain::ParaLeg::eHop));
    for (const Domain::ParaLeg& leg : legs)
    {
        if (leg.mKind == Domain::ParaLeg::eHop)
        {
            EXPECT_EQ(leg.mTo, g.NodeAt(187, 100, false));
        }
    }
    // One cell wider and the fourth cell is no floor
    in.mLines[1] = Line(200, 100, 325, 100, 0);
    NavGraph wide;
    wide.Build(in);
    EXPECT_FALSE(Domain::ParamiteRoute(wide, world, wide.NodeAt(12, 100, false), wide.NodeAt(212, 100, false), nullptr));
}

TEST(BotParamite, ADropOffTheEndOfAFloorIsAFallOnlyUnderOneHundredAndSeventy)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 200, 100, 0));
    in.mLines.push_back(Line(0, 250, 400, 250, 0));
    NavGraph g;
    g.Build(in);
    const World world;
    std::vector<Domain::ParaLeg> legs;
    ASSERT_TRUE(Domain::ParamiteRoute(g, world, g.NodeAt(12, 100, false), g.NodeAt(312, 250, false), &legs));
    EXPECT_TRUE(HasLeg(legs, Domain::ParaLeg::eFall));
    // 200 down is too far for it
    in.mLines[1] = Line(0, 300, 400, 300, 0);
    NavGraph deep;
    deep.Build(in);
    EXPECT_FALSE(Domain::ParamiteRoute(deep, world, deep.NodeAt(12, 100, false), deep.NodeAt(312, 300, false), nullptr));
}

TEST(BotParamite, ABlockThatStopsShortOfItsWallHeightIsWalkedUnderAndAWallToTheFloorIsNot)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    // Down to 21 over the floor: under the 20 it looks at
    in.mLines.push_back(Line(200, 0, 200, 79, 1));
    NavGraph g;
    g.Build(in);
    const World world;
    EXPECT_TRUE(Domain::ParamiteRoute(g, world, g.NodeAt(12, 100, false), g.NodeAt(387, 100, false), nullptr));
    EXPECT_FALSE(Domain::ParamiteWall(g, 100, 300, 100, false));
    in.mLines[1] = Line(200, 0, 200, 100, 1);
    NavGraph wall;
    wall.Build(in);
    EXPECT_FALSE(Domain::ParamiteRoute(wall, world, wall.NodeAt(12, 100, false), wall.NodeAt(387, 100, false), nullptr));
    EXPECT_TRUE(Domain::ParamiteWall(wall, 100, 300, 100, false));
}

TEST(BotParamite, ABlockHangingFortyOverTheFloorStopsAScrabButNotAParamite)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    in.mLines.push_back(Line(200, 0, 200, 60, 1));
    NavGraph g;
    g.Build(in);
    // (a Scrab looks 45 over its feet, a Paramite 20)
    EXPECT_TRUE(Domain::WallBetween(g, 100, 300, 100, false));
    EXPECT_FALSE(Domain::ParamiteWall(g, 100, 300, 100, false));
    // Not a wall that is not between the two places
    EXPECT_FALSE(Domain::WallBetween(g, 250, 300, 100, false));
}

TEST(BotParamite, ALiftsStopIsFloorForAParamiteOnlyWhileTheLiftIsAtIt)
{
    NavInput in;
    in.mLines.push_back(Line(0, 300, 400, 300, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 100, 100, 200, 110));
    NavGraph g;
    g.Build(in);
    const s32 stop = g.NodeAt(137, 100, false);
    ASSERT_GE(stop, 0);
    ASSERT_GE(g.Nodes()[stop].mLiftStop, 0);
    World world;
    EXPECT_EQ(Domain::ParamiteFloor(g, world, 137, 100, false), -1);
    LiftAt away;
    away.mX1 = 100;
    away.mX2 = 200;
    away.mY = 300;
    world.mLifts.push_back(away);
    EXPECT_EQ(Domain::ParamiteFloor(g, world, 137, 100, false), -1);
    world.mLifts[0].mY = 100;
    EXPECT_EQ(Domain::ParamiteFloor(g, world, 137, 100, false), stop);
    // (a plain floor needs no lift)
    EXPECT_GE(Domain::ParamiteFloor(g, world, 337, 300, false), 0);
}

TEST(BotParamite, ACellInsideAShutGateIsNoFloorForAParamite)
{
    NavGraph g;
    g.Build(FleechPenRoom());
    World world;
    EXPECT_EQ(Domain::ParamiteFloor(g, world, 212, 100, false), -1);
    EXPECT_GE(Domain::ParamiteFloor(g, world, 162, 100, false), 0);
    // Open, the cell is floor
    world.mSwitches[60] = 1;
    EXPECT_GE(Domain::ParamiteFloor(g, world, 212, 100, false), 0);
}

static Entity TourRing(u32 id, s32 centreX, s32 sw)
{
    Entity ring = MakeEntity(EntityKind::ePullRing, id, centreX - 12, 40, centreX + 12, 64);
    ring.mSwitch = sw;
    return ring;
}

TEST(BotParamite, RingsComeNearestFirstEachFromTheOneBefore)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    NavGraph g;
    g.Build(in);
    World world;
    world.mEntities.push_back(TourRing(1, 312, 5));
    world.mEntities.push_back(TourRing(2, 112, 6));
    world.mEntities.push_back(TourRing(3, 212, 7));
    const std::vector<u32> tour = Domain::ParamiteTour(g, world, g.NodeAt(12, 100, false));
    ASSERT_EQ(tour.size(), 3u);
    EXPECT_EQ(tour[0], 2u);
    EXPECT_EQ(tour[1], 3u);
    EXPECT_EQ(tour[2], 1u);
    // From the far end the order is the other way round
    const std::vector<u32> back = Domain::ParamiteTour(g, world, g.NodeAt(387, 100, false));
    ASSERT_EQ(back.size(), 3u);
    EXPECT_EQ(back[0], 1u);
}

TEST(BotParamite, ARingWhoseSwitchIsOnOrBehindAShutGateIsLeftOutOfTheTour)
{
    NavGraph g;
    g.Build(FleechPenRoom());
    World world;
    world.mEntities.push_back(TourRing(1, 62, 5));
    world.mEntities.push_back(TourRing(2, 112, 6));
    world.mEntities.push_back(TourRing(3, 312, 7));
    world.mSwitches[5] = 1;
    // (ring 1 is pulled already, ring 3 is past the gate that is shut)
    std::vector<u32> tour = Domain::ParamiteTour(g, world, g.NodeAt(12, 100, false));
    ASSERT_EQ(tour.size(), 1u);
    EXPECT_EQ(tour[0], 2u);
    // With the gate open it is gone to as well
    world.mSwitches[60] = 1;
    tour = Domain::ParamiteTour(g, world, g.NodeAt(12, 100, false));
    ASSERT_EQ(tour.size(), 2u);
    EXPECT_EQ(tour[1], 3u);
}

// ---- Rolling off and jumping to ledges ----

TEST(BotNav, RolledOffALowEndHeCatchesALedgeOutAndBelowThatFacesTheWayHeGoes)
{
    // A drill over the end of the floor keeps him low there; no floor under what is past it
    NavInput in;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    in.mLines.push_back(Line(480, 200, 700, 200, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eSweep, 300, 40, 420, 64));
    NavFeature ledge = Feature(FeatureKind::eEdge, 470, 200, 495, 224);
    ledge.mDir = 1;
    in.mFeatures.push_back(ledge);
    NavGraph g;
    g.Build(in);
    const s32 end = g.NodeAt(387, 100, false);
    const s32 hung = g.NodeAt(487, 200, false);
    ASSERT_GE(end, 0);
    ASSERT_GE(hung, 0);
    ASSERT_TRUE(g.Nodes()[end].mLow);
    EXPECT_NE(FindEdge(g, end, hung, EdgeKind::eFall), nullptr);
    // A ledge that is caught the other way round is not
    in.mFeatures[1].mDir = 0;
    NavGraph other;
    other.Build(in);
    EXPECT_EQ(FindEdge(other, other.NodeAt(387, 100, false), other.NodeAt(487, 200, false), EdgeKind::eFall), nullptr);
    // And a hoist that faces him is caught the same
    in.mFeatures[1].mKind = FeatureKind::eHoist;
    in.mFeatures[1].mDir = 1;
    NavGraph hoist;
    hoist.Build(in);
    EXPECT_NE(FindEdge(hoist, hoist.NodeAt(387, 100, false), hoist.NodeAt(487, 200, false), EdgeKind::eFall), nullptr);
}

TEST(BotNav, OffTheLastCellOfAFloorARunningJumpCatchesAnEdgeUpToAHundredHigher)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 100, 100, 0));
    in.mLines.push_back(Line(140, 40, 300, 40, 0));
    NavFeature ledge = Feature(FeatureKind::eEdge, 147, 40, 171, 64);
    ledge.mDir = 1;
    in.mFeatures.push_back(ledge);
    NavGraph g;
    g.Build(in);
    const s32 from = g.NodeAt(62, 100, false);
    const s32 top = g.NodeAt(162, 40, false);
    ASSERT_GE(from, 0);
    ASSERT_GE(top, 0);
    const NavEdge* jump = FindEdge(g, from, top, EdgeKind::eRunJump);
    ASSERT_NE(jump, nullptr) << g.Text();
    // (off the last cell, 87)
    EXPECT_EQ(jump->mX, 87);
    // 150 up is out of its reach
    NavInput high;
    high.mLines.push_back(Line(0, 100, 100, 100, 0));
    high.mLines.push_back(Line(140, -50, 300, -50, 0));
    NavFeature far = Feature(FeatureKind::eEdge, 147, -50, 171, -26);
    far.mDir = 1;
    high.mFeatures.push_back(far);
    NavGraph none;
    none.Build(high);
    EXPECT_EQ(FindEdge(none, none.NodeAt(62, 100, false), none.NodeAt(162, -50, false), EdgeKind::eRunJump), nullptr);
}

// ---- Wells ----

// A floor with a well on it that throws to (x, y), and what is under that place
static NavInput ThrowRoom(s32 x, s32 y)
{
    NavInput in;
    in.mLines.push_back(Line(0, 300, 200, 300, 0));
    NavFeature well = Feature(FeatureKind::eWellLocal, 100, 276, 124, 300);
    well.mC = x;
    well.mD = y;
    in.mFeatures.push_back(well);
    return in;
}

TEST(BotNav, ThrownToAPointWellOverAFloorHeComesDownACellAndAHalfOn)
{
    NavInput in = ThrowRoom(330, 400);
    in.mLines.push_back(Line(250, 500, 700, 500, 0));
    NavGraph g;
    g.Build(in);
    const s32 well = g.NodeAt(112, 300, false);
    ASSERT_GE(well, 0);
    // 100 over the floor he flies on to the right, from 337 to 362
    EXPECT_NE(FindWellEdge(g, well, g.NodeAt(362, 500, false)), nullptr);
    EXPECT_EQ(FindWellEdge(g, well, g.NodeAt(337, 500, false)), nullptr);
    // Only 40 over it he comes straight down
    NavInput low = ThrowRoom(330, 460);
    low.mLines.push_back(Line(250, 500, 700, 500, 0));
    NavGraph near;
    near.Build(low);
    EXPECT_NE(FindWellEdge(near, near.NodeAt(112, 300, false), near.NodeAt(337, 500, false)), nullptr);
    EXPECT_EQ(FindWellEdge(near, near.NodeAt(112, 300, false), near.NodeAt(362, 500, false)), nullptr);
}

TEST(BotNav, AWellThrowsHimThroughAWallOnTheWayUpButNotOneHeComesToOnTheWayDown)
{
    // As Necrum's path 1: well #3000 at 650..675, 1140 throws him at 550,400, up past the wall at 600 that reaches from
    // 220 to 520 and over the top of his flight (some 576): he lands by the slap lock at 512, not past the wall at 612
    NavInput up;
    up.mIsAe = true;
    up.mSaves = true;
    up.mLines.push_back(Line(600, 1140, 725, 1140, 0));
    up.mLines.push_back(Line(450, 460, 625, 460, 0));
    up.mLines.push_back(Line(600, 220, 600, 520, 2));
    NavFeature well = Feature(FeatureKind::eWellLocal, 650, 1120, 675, 1140);
    well.mC = 550;
    well.mD = 400;
    up.mFeatures.push_back(well);
    NavGraph g;
    g.Build(up);
    const s32 in = g.NodeAt(662, 1140, false);
    ASSERT_GE(in, 0);
    EXPECT_EQ(FindWellEdge(g, in, g.NodeAt(612, 460, false)), nullptr);
    bool left = false;
    for (const NavEdge& e : g.Edges())
    {
        left = left || (e.mFrom == in && e.mWell >= 0 && e.mTo >= 0 && g.Nodes()[e.mTo].mY == 460 && g.Nodes()[e.mTo].mX < 600);
    }
    EXPECT_TRUE(left);
    // As Necrum's path 2, Secret 11: well #8000 at 1199..1223, 1782 throws him at 1161,1580, the top of his flight at
    // some 1178, and he comes down onto the wall at 1150 that reaches from 1540: on this side of it, at 1162,1660
    NavInput down;
    down.mIsAe = true;
    down.mSaves = true;
    down.mLines.push_back(Line(1175, 1782, 1300, 1782, 0));
    down.mLines.push_back(Line(1050, 1660, 1175, 1660, 0));
    down.mLines.push_back(Line(1150, 1540, 1150, 1820, 1));
    NavFeature express = Feature(FeatureKind::eWellLocal, 1199, 1758, 1223, 1782);
    express.mC = 1161;
    express.mD = 1580;
    down.mFeatures.push_back(express);
    NavGraph h;
    h.Build(down);
    const s32 from = h.NodeAt(1212, 1782, false);
    ASSERT_GE(from, 0);
    EXPECT_NE(FindWellEdge(h, from, h.NodeAt(1162, 1660, false)), nullptr);
    EXPECT_EQ(FindWellEdge(h, from, h.NodeAt(1112, 1660, false)), nullptr);
}

TEST(BotNav, ThrownToAPointWithNoFloorUnderItHeDriftsOnlyAsFarAsTheFallLetsHim)
{
    // Far below a cell on; a ledge three cells on and 20 lower than the point
    NavInput in = ThrowRoom(330, 400);
    in.mLines.push_back(Line(345, 900, 700, 900, 0));
    in.mLines.push_back(Line(395, 420, 500, 420, 0));
    NavGraph g;
    g.Build(in);
    const s32 well = g.NodeAt(112, 300, false);
    ASSERT_GE(well, 0);
    EXPECT_NE(FindWellEdge(g, well, g.NodeAt(362, 900, false)), nullptr);
    EXPECT_EQ(FindWellEdge(g, well, g.NodeAt(412, 420, false)), nullptr);
    // With only the ledge, 20 of fall is not time to get three cells on
    in.mLines.erase(in.mLines.begin() + 1);
    NavGraph shallow;
    shallow.Build(in);
    EXPECT_EQ(FindWellEdge(shallow, shallow.NodeAt(112, 300, false), shallow.NodeAt(412, 420, false)), nullptr);
}

// A way out through an express well that is open only with its switch on
static NavInput OnlyWithSwitchWellRoom(s32 onDestPath)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    NavFeature well = Feature(FeatureKind::eWellExpress, 100, 76, 124, 100);
    well.mSwitch = 9;
    well.mOnDestPath = onDestPath;
    well.mOnDestCamera = 1;
    in.mFeatures.push_back(well);
    return in;
}

TEST(BotNav, AWellThatLeadsOutOfThePathOnlyWithItsSwitchOnIsAnExit)
{
    NavGraph g;
    g.Build(OnlyWithSwitchWellRoom(4));
    ASSERT_FALSE(g.Exits().empty());
    EXPECT_EQ(g.Input().mFeatures[g.Exits()[0].mFeature].mKind, FeatureKind::eWellExpress);
    NavGraph stays;
    stays.Build(OnlyWithSwitchWellRoom(-1));
    EXPECT_TRUE(stays.Exits().empty());
}

TEST(BotNav, TheExitThroughAWellThatIsOpenOnlyWithItsSwitchOnWaitsForTheSwitch)
{
    NavGraph g;
    g.Build(OnlyWithSwitchWellRoom(4));
    const Domain d = Domain::Build(g, World(), g.NodeAt(12, 100, false), nullptr);
    bool found = false;
    for (const Goap::Action& a : d.mActions)
    {
        if (a.mName.compare(0, 5, "Exit ") == 0)
        {
            found = true;
            EXPECT_NE(std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Switch(9), 1}), a.mPre.end());
        }
    }
    EXPECT_TRUE(found);
}

TEST(BotNav, AWellWhoseSwitchIsSetByTheZoneHeStandsInGoesWhereThatSetsItTo)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 200, 100, 0));
    in.mLines.push_back(Line(250, 300, 400, 300, 0));
    NavFeature well = Feature(FeatureKind::eWellLocal, 100, 76, 124, 100);
    well.mSwitch = 7;
    well.mC = 287;
    well.mD = 300;
    well.mOnC = 362;
    well.mOnD = 300;
    in.mFeatures.push_back(well);
    NavGraph both;
    both.Build(in);
    const s32 from = both.NodeAt(112, 100, false);
    const s32 off = both.NodeAt(287, 300, false);
    const s32 on = both.NodeAt(362, 300, false);
    ASSERT_GE(from, 0);
    // Without a zone it goes by the switch: one edge for each value
    const NavEdge* byOff = FindWellEdge(both, from, off);
    const NavEdge* byOn = FindWellEdge(both, from, on);
    ASSERT_NE(byOff, nullptr);
    ASSERT_NE(byOn, nullptr);
    EXPECT_EQ(byOff->mWhen, 0);
    EXPECT_EQ(byOn->mWhen, 1);
    // A zone that turns it on, where he stands: the one edge, to where on leads, whatever the switch is
    NavFeature zone = Feature(FeatureKind::eSwitchZone, 100, 80, 124, 95);
    zone.mSwitch = 7;
    zone.mA = 0;
    in.mFeatures.push_back(zone);
    NavGraph set;
    set.Build(in);
    const NavEdge* only = FindWellEdge(set, from, on);
    ASSERT_NE(only, nullptr);
    EXPECT_EQ(only->mWhen, -1);
    EXPECT_EQ(FindWellEdge(set, from, off), nullptr);
    // And one that turns it off sends him to the other place
    in.mFeatures.back().mA = 1;
    NavGraph unset;
    unset.Build(in);
    EXPECT_NE(FindWellEdge(unset, from, off), nullptr);
    EXPECT_EQ(FindWellEdge(unset, from, on), nullptr);
}

// ---- Foot switches that turn a gate over ----

static World PlateWorld()
{
    World world;
    // The nearer to the gate (centre 212) is id 3, the one beyond it id 4
    Entity near = MakeEntity(EntityKind::eFootSwitch, 3, 150, 90, 174, 104);
    near.mSwitch = 60;
    near.mOp = 2;
    world.mEntities.push_back(near);
    Entity far = MakeEntity(EntityKind::eFootSwitch, 4, 340, 90, 364, 104);
    far.mSwitch = 60;
    far.mOp = 2;
    world.mEntities.push_back(far);
    return world;
}

TEST(BotFlierSight, AFloorCeilingOrWallBetweenTwoPointsBlocksTheSightOfAFlyingSlig)
{
    // A wall from 100,0 to 100,50: between points either side of it at 25, not at 80 (under its end), and not
    // between two on one side of it
    NavInput in;
    in.mLines.push_back(Line(100, 0, 100, 50, 1));
    EXPECT_TRUE(Domain::SightBlocked(in, false, 50, 25, 150, 25));
    EXPECT_FALSE(Domain::SightBlocked(in, false, 50, 80, 150, 80));
    EXPECT_FALSE(Domain::SightBlocked(in, false, 20, 25, 80, 25));
    // (a line of the other scale is none)
    EXPECT_FALSE(Domain::SightBlocked(in, true, 50, 25, 150, 25));
    // A line that only stops what flies (17) counts for a grenade's flight, not for sight
    NavInput fence;
    fence.mLines.push_back(Line(100, 0, 100, 50, 17));
    EXPECT_FALSE(Domain::SightBlocked(fence, false, 50, 25, 150, 25));
    EXPECT_TRUE(Domain::SightBlocked(fence, false, 50, 25, 150, 25, true));
    // (a floor too: from over it to under it)
    NavInput floor;
    floor.mLines.push_back(Line(0, 100, 200, 100, 0));
    EXPECT_TRUE(Domain::SightBlocked(floor, false, 50, 60, 150, 140));
    EXPECT_FALSE(Domain::SightBlocked(floor, false, 50, 60, 150, 90));
}

TEST(BotFlierSight, ATracksStretchesAreJoinedWhenTheirEndsAreAsNearAsAskedFor)
{
    // The Barracks' path 14: two stretches of one track with ends 3 apart (808,1442 and 811,1439)
    NavInput in;
    in.mLines.push_back(Line(786, 1350, 808, 1442, 8));
    in.mLines.push_back(Line(811, 1439, 977, 1439, 8));
    s32 x1 = 0;
    s32 y1 = 0;
    s32 x2 = 0;
    s32 y2 = 0;
    ASSERT_TRUE(Domain::FlierTrack(in, 790, 1360, x1, y1, x2, y2));
    EXPECT_EQ(x2, 808);
    ASSERT_TRUE(Domain::FlierTrack(in, 790, 1360, x1, y1, x2, y2, nullptr, nullptr, 3));
    EXPECT_EQ(x1, 786);
    EXPECT_EQ(x2, 977);
    EXPECT_EQ(y1, 1350);
    EXPECT_EQ(y2, 1442);
}

TEST(BotFlierSight, ALeverUnderTheTrackOfAFlyingSligThatIsAboutIsDearForHimButNotOneItsScreenOnlyJustHas)
{
    // A floor at 1500 from 400 to 1900 (screens are 375 wide), a flying Slig about on a track from 1186 to 1551
    // at 1440, and three levers: at 1300 under the middle of it, at 1564 on the next screen (which has 51 of the
    // track), and at 600 with no track near
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(400, 1500, 1900, 1500, 0));
    in.mLines.push_back(Line(1186, 1440, 1551, 1440, 8));
    World world;
    Entity under = MakeEntity(EntityKind::eLever, 11, 1263, 1480, 1337, 1504);
    under.mSwitch = 30;
    under.mOp = 2;
    Entity edge = MakeEntity(EntityKind::eLever, 12, 1527, 1480, 1601, 1504);
    edge.mSwitch = 31;
    edge.mOp = 2;
    Entity off = MakeEntity(EntityKind::eLever, 13, 551, 1480, 627, 1504);
    off.mSwitch = 32;
    off.mOp = 2;
    world.mEntities.push_back(under);
    world.mEntities.push_back(edge);
    world.mEntities.push_back(off);
    FlierAt flier;
    flier.mX = 1300;
    flier.mY = 1455;
    world.mFliers.push_back(flier);
    NavGraph g;
    g.Build(in);
    const auto cost = [&g](const World& w, u32 lever)
    {
        const Domain d = Domain::Build(g, w, g.NodeAt(412, 1500, false), nullptr);
        s32 least = -1;
        for (const Goap::Action& a : d.mActions)
        {
            const DomainStep& step = d.mSteps[a.mTag];
            if (step.mKind == StepKind::eUse && step.mEntity == lever && (least < 0 || a.mCost < least))
            {
                least = a.mCost;
            }
        }
        return least;
    };
    const s32 plain = cost(world, 13);
    ASSERT_GT(plain, 0);
    EXPECT_EQ(cost(world, 11), plain + 1500);
    EXPECT_EQ(cost(world, 12), plain);
    // With no flying Slig about none is dear
    World quiet = world;
    quiet.mFliers.clear();
    EXPECT_EQ(cost(quiet, 11), plain);
}

TEST(BotFlierSight, ATasksDoorWithLeversForHubsSetsItsOwnSwitchWhenTheyAreAllOn)
{
    // The Barracks' path 14: a tasks door (its "all hubs on" a switch of the bot's own, 256 and up) whose own
    // switch is 218 and whose hubs are 208 and 210, each a lever's
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(0, 100, 600, 100, 0));
    World world;
    Entity a = MakeEntity(EntityKind::eLever, 1, 88, 80, 112, 104);
    a.mSwitch = 208;
    Entity b = MakeEntity(EntityKind::eLever, 2, 288, 80, 312, 104);
    b.mSwitch = 210;
    Entity door = MakeEntity(EntityKind::eSwitchLogic, 3, 488, 80, 512, 104);
    door.mSwitch = World::DoorSwitch(3);
    door.mState = 218;
    door.mInputs[0] = 208;
    door.mInputs[1] = 210;
    world.mEntities.push_back(a);
    world.mEntities.push_back(b);
    world.mEntities.push_back(door);
    NavGraph g;
    g.Build(in);
    const auto gives = [&g](const World& w)
    {
        const Domain d = Domain::Build(g, w, g.NodeAt(12, 100, false), nullptr);
        for (const Goap::Action& act : d.mActions)
        {
            if (d.mSteps[act.mTag].mKind == StepKind::eLogic && std::find(act.mEffects.begin(), act.mEffects.end(), Goap::Fact{Key::Switch(218), 1}) != act.mEffects.end())
            {
                EXPECT_NE(std::find(act.mPre.begin(), act.mPre.end(), Goap::Fact{Key::Switch(208), 1}), act.mPre.end());
                EXPECT_NE(std::find(act.mPre.begin(), act.mPre.end(), Goap::Fact{Key::Switch(210), 1}), act.mPre.end());
                return true;
            }
        }
        return false;
    };
    EXPECT_TRUE(gives(world));
    // Not with a hub that no lever sets (a wheel's, a lock's): those blocks are got through one switch at a time
    World wheel = world;
    wheel.mEntities[1].mKind = EntityKind::eWorkWheel;
    EXPECT_FALSE(gives(wheel));
    // Nor a logic that is no tasks door (its switch one of the game's)
    World plain = world;
    plain.mEntities[2].mSwitch = 99;
    EXPECT_FALSE(gives(plain));
}

TEST(BotZone, AZoneThatSetsASwitchWhenHeIsInItIsAThingToDoWhereACellIsInIt)
{
    // A floor from 0 to 400 at 100, and over 200 to 250 of it a zone that sets switch 77 (the Barracks' path 14:
    // the trap door at 1700,1420 is opened by the zone he drops into)
    NavInput in;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    NavFeature zone = Feature(FeatureKind::eSwitchZone, 200, 80, 250, 104);
    zone.mSwitch = 77;
    zone.mA = 0;
    in.mFeatures.push_back(zone);
    NavGraph g;
    g.Build(in);
    const World world;
    const Domain d = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr);
    s32 found = 0;
    for (const Goap::Action& a : d.mActions)
    {
        const DomainStep& step = d.mSteps[a.mTag];
        if (step.mKind != StepKind::eZone)
        {
            continue;
        }
        found++;
        EXPECT_EQ(step.mOther, 77u);
        // (a cell of the floor that is in it)
        EXPECT_GE(g.Nodes()[step.mEdge].mX, 200);
        EXPECT_LE(g.Nodes()[step.mEdge].mX, 250);
        EXPECT_NE(std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Switch(77), 0}), a.mPre.end());
        EXPECT_NE(std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Switch(77), 1}), a.mEffects.end());
    }
    EXPECT_EQ(found, 1);
    // Not one that is over no cell (up off the floor), one that sets its switch off, or one whose switch is on
    const auto count = [&world](const NavInput& input, const World& w)
    {
        NavGraph graph;
        graph.Build(input);
        const Domain domain = Domain::Build(graph, w, graph.NodeAt(12, 100, false), nullptr);
        s32 n = 0;
        for (const Goap::Action& a : domain.mActions)
        {
            n += domain.mSteps[a.mTag].mKind == StepKind::eZone ? 1 : 0;
        }
        return n;
    };
    NavInput high = in;
    high.mFeatures[0].mY1 = 20;
    high.mFeatures[0].mY2 = 60;
    EXPECT_EQ(count(high, world), 0);
    NavInput off = in;
    off.mFeatures[0].mA = 1;
    EXPECT_EQ(count(off, world), 0);
    World on;
    on.mSwitches[77] = 1;
    EXPECT_EQ(count(in, on), 0);
    EXPECT_EQ(count(in, world), 1);
}

TEST(BotVault, AToggleFootSwitchOfAGatesSwitchIsSteppedOnAndTheShutGateWantsTheNearestOne)
{
    NavGraph g;
    g.Build(FleechPenRoom());
    const World world = PlateWorld();
    const Domain d = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr);
    s32 steps = 0;
    s32 gateCrossings = 0;
    s32 nearCrossings = 0;
    for (const Goap::Action& a : d.mActions)
    {
        if (a.mName.compare(0, 18, "Step on FootSwitch") == 0)
        {
            steps++;
        }
        const DomainStep& step = d.mSteps[a.mTag];
        if (step.mKind != StepKind::eCross || g.Edges()[step.mEdge].mFeature < 0 || g.Input().mFeatures[g.Edges()[step.mEdge].mFeature].mKind != FeatureKind::eBarrier)
        {
            continue;
        }
        gateCrossings++;
        // (from the side of the near one only: from the far side it is behind the gate, and from the gate's own cell
        // there is no side. The far one is too far off the gate to be its plate.)
        const s32 fromX = g.Nodes()[g.Edges()[step.mEdge].mFrom].mX;
        const bool wantsNear = std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::kPlate, 3}) != a.mPre.end();
        EXPECT_EQ(wantsNear, fromX < 212 - 6) << a.mName;
        nearCrossings += wantsNear ? 1 : 0;
        EXPECT_EQ(std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::kPlate, 4}), a.mPre.end()) << a.mName;
    }
    // (each plate either way: it turns the gate over each time)
    EXPECT_EQ(steps, 4);
    EXPECT_GT(gateCrossings, 0);
    EXPECT_GT(nearCrossings, 0);
    // A plate that sets rather than turns over (mOp 0) is no such step, and the crossing wants none
    World sets = world;
    sets.mEntities[0].mOp = 0;
    sets.mEntities[1].mOp = 0;
    const Domain e = Domain::Build(g, sets, g.NodeAt(12, 100, false), nullptr);
    for (const Goap::Action& a : e.mActions)
    {
        EXPECT_NE(a.mName.compare(0, 18, "Step on FootSwitch"), 0) << a.mName;
        for (const Goap::Fact& f : a.mPre)
        {
            EXPECT_NE(f.mKey, Key::kPlate) << a.mName;
        }
    }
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

// ---- AO (Rupture Farms) ----

static NavInput AoInput()
{
    NavInput in;
    in.mIsAe = false;
    in.mCamW = 1024;
    in.mCamH = 480;
    return in;
}

static const ThrowSpot::Kind kAllThrows[] = {ThrowSpot::eUp, ThrowSpot::eLob, ThrowSpot::eForward, ThrowSpot::eDown, ThrowSpot::eCrouched};

TEST(BotThrowArc, AnAoGrenadeFliesAndLiesOutItsFuseOnTheFloor)
{
    NavInput in = AoInput();
    // (on past the next screen: one that flies into the gap between screens is put on at the near side of the next one, as
    // AO's grenades are, and a forward throw from 512 does)
    in.mLines.push_back(Line(0, 460, 3000, 460, 0));
    for (ThrowSpot::Kind kind : kAllThrows)
    {
        const ThrowArc::Flight flight = ThrowArc::Throw(in, 512, 460, false, false, kind);
        // The hand and the 76 frames of the fuse, and nothing hit with no mine to aim at
        ASSERT_EQ(flight.mPoints.size(), 77u);
        EXPECT_EQ(flight.mHit, -1);
        // It comes to rest on the floor, sliding on less and less
        EXPECT_EQ(flight.mPoints.back().mY, 460);
        EXPECT_LE(std::abs(flight.mPoints.back().mX - flight.mPoints[flight.mPoints.size() - 2].mX), 1);
    }
    // A crouched throw bounces past 632, into the gap between screens (CamX_VoidSkipper: 256..632 is camera 0's floor), so
    // it is put on at the near side of the next screen and lies at 1304. (Before the skip was modelled it lay at 666, in
    // the gap, where the game never leaves one.)
    EXPECT_EQ(ThrowArc::Throw(in, 512, 460, false, false, ThrowSpot::eCrouched).mPoints.back().mX, 1304);
}

TEST(BotThrowArc, AThrowIsAGrenadeInAoAndARockInAe)
{
    NavInput in = AoInput();
    in.mLines.push_back(Line(0, 460, 1500, 460, 0));
    const ThrowArc::Point rest = ThrowArc::Throw(in, 512, 460, false, false, ThrowSpot::eCrouched).mPoints.back();
    const ThrowArc::Point mine{rest.mX + 10, 460};
    // The grenade lies there till its fuse is out, and then it goes off with the mine in reach
    const ThrowArc::Flight ao = ThrowArc::Throw(in, 512, 460, false, false, ThrowSpot::eCrouched, &mine);
    EXPECT_EQ(ao.mHit, 76);
    EXPECT_EQ(ao.mPoints.size(), 77u);
    // A rock does not: it flies over a mine that far off and is not a fuse's worth of frames in the air
    in.mIsAe = true;
    const ThrowArc::Flight ae = ThrowArc::Throw(in, 512, 460, false, false, ThrowSpot::eCrouched, &mine);
    EXPECT_NE(ae.mHit, 76);
    EXPECT_NE(ae.mPoints.size(), 77u);
}

TEST(BotThrowArc, AGrenadeThatLiesWithinFortyFivePixelsOfAMineSetsItOff)
{
    NavInput in = AoInput();
    in.mLines.push_back(Line(0, 460, 1500, 460, 0));
    const s32 rest = ThrowArc::Throw(in, 512, 460, false, false, ThrowSpot::eCrouched).mPoints.back().mX;
    const auto hit = [&](s32 mineX)
    {
        const ThrowArc::Point mine{mineX, 460};
        return ThrowArc::Throw(in, 512, 460, false, false, ThrowSpot::eCrouched, &mine).mHit;
    };
    EXPECT_EQ(hit(rest + 45), 76);
    EXPECT_EQ(hit(rest + 46), -1);
    // Behind it, too: only that the rock never touched it on its way
    EXPECT_EQ(hit(rest + 1), 76);
}

TEST(BotThrowArc, AGrenadeIsSureOfAMineOnlyTillThirtySevenPixelsOff)
{
    NavInput in = AoInput();
    in.mLines.push_back(Line(0, 460, 1500, 460, 0));
    const s32 rest = ThrowArc::Throw(in, 512, 460, false, false, ThrowSpot::eCrouched).mPoints.back().mX;
    const auto flight = [&](s32 mineX)
    {
        const ThrowArc::Point mine{mineX, 460};
        return ThrowArc::Throw(in, 512, 460, false, false, ThrowSpot::eCrouched, &mine);
    };
    EXPECT_GE(flight(rest + 37).mHit, 0);
    EXPECT_TRUE(flight(rest + 37).mSure);
    EXPECT_GE(flight(rest + 38).mHit, 0);
    EXPECT_FALSE(flight(rest + 38).mSure);
}

TEST(BotThrowArc, AGrenadeReachesAMineOnlyFifteenPixelsAboveOrBelowItsFloor)
{
    NavInput in = AoInput();
    in.mLines.push_back(Line(0, 460, 1500, 460, 0));
    const s32 rest = ThrowArc::Throw(in, 512, 460, false, false, ThrowSpot::eCrouched).mPoints.back().mX;
    const auto hit = [&](s32 mineY)
    {
        const ThrowArc::Point mine{rest + 10, mineY};
        return ThrowArc::Throw(in, 512, 460, false, false, ThrowSpot::eCrouched, &mine).mHit;
    };
    EXPECT_EQ(hit(460), 76);
    EXPECT_EQ(hit(445), 76);
    EXPECT_EQ(hit(444), -1);
    EXPECT_EQ(hit(475), 76);
    EXPECT_EQ(hit(476), -1);
}

TEST(BotThrowArc, AGrenadeThatTouchesAMineOnItsWayDownSetsItOffAtOnce)
{
    // The place of the Mines' rock: it comes down on the mine at 3687 on the ninth frame, and does not lie to the end
    NavInput in = AoInput();
    in.mLines.push_back(Line(3400, 2280, 3750, 2280, 0));
    const ThrowArc::Point mine{3687, 2280};
    const ThrowArc::Flight flight = ThrowArc::Throw(in, 3587, 2280, false, false, ThrowSpot::eCrouched, &mine);
    EXPECT_EQ(flight.mHit, 8);
    EXPECT_EQ(flight.mPoints.size(), 9u);
    EXPECT_TRUE(flight.mSure);
}

// Which spots to throw a grenade at a mine from the rule says there are, counted the long way round: every cell and
// throw whose grenade comes to the mine, bar those in the mine's own blast and those the grenade's blast kills
// (85 either side of where it lies, 70 under to 95 over his feet)
struct BlastCount final
{
    s32 mNearAcross = 0;
    s32 mKilled = 0;
    s32 mKept = 0;
    s32 mWrong = 0;
};

static BlastCount CountBlastSpots(const NavInput& in, s32 mineX, s32 mineY)
{
    NavGraph g;
    g.Build(in);
    const std::vector<ThrowSpot> spots = Domain::ThrowSpots(g, mineX, mineY, false);
    const s32 mineNode = g.NodeAt(mineX, mineY, false, 12);
    BlastCount count;
    if (mineNode < 0)
    {
        count.mWrong = 1000000;
        return count;
    }
    const s32 mx = g.Nodes()[mineNode].mX;
    const s32 my = g.Nodes()[mineNode].mY;
    const ThrowArc::Point target{mx, my};
    for (std::size_t i = 0; i < g.Nodes().size(); i++)
    {
        const NavNode& n = g.Nodes()[i];
        const s32 dx = std::abs(n.mX - mx);
        const s32 dy = n.mY - my;
        if (dx == 0 || dx > 450 || std::abs(dy) > 200 || (dx <= 118 && std::abs(dy) <= 55))
        {
            continue;
        }
        for (ThrowSpot::Kind kind : kAllThrows)
        {
            const ThrowArc::Flight flight = ThrowArc::Throw(in, n.mX, n.mY, false, mx < n.mX, kind, &target);
            if (flight.mHit < 0)
            {
                continue;
            }
            const ThrowArc::Point& end = flight.mPoints.back();
            const bool across = std::abs(end.mX - n.mX) <= 85;
            const bool killed = across && n.mY - end.mY >= -70 && n.mY - end.mY <= 95;
            bool present = false;
            for (const ThrowSpot& spot : spots)
            {
                present = present || (spot.mNode == static_cast<s32>(i) && spot.mKind == kind);
            }
            count.mNearAcross += across ? 1 : 0;
            count.mKilled += killed ? 1 : 0;
            count.mKept += killed ? 0 : 1;
            count.mWrong += present == killed ? 1 : 0;
        }
    }
    return count;
}

// (a wall in the way throws the grenade back, so that it lies near him: the only way it comes to a mine more than
// the mine's own blast away and lies within the grenade's)
TEST(BotDomain, NoGrenadeIsThrownFromWhereItsOwnBlastReachesAlongTheFloor)
{
    NavInput in = AoInput();
    in.mLines.push_back(Line(0, 300, 640, 300, 0));
    in.mLines.push_back(Line(490, 100, 490, 300, 2));
    const BlastCount count = CountBlastSpots(in, 515, 300);
    EXPECT_GT(count.mKilled, 0);
    EXPECT_GT(count.mKept, 0);
    EXPECT_EQ(count.mWrong, 0);
}

TEST(BotDomain, ALedgeSixtyOverWhereAGrenadeLiesIsInItsBlastAndOneEightyOverIsNot)
{
    NavInput in = AoInput();
    in.mLines.push_back(Line(0, 300, 640, 300, 0));
    in.mLines.push_back(Line(300, 240, 420, 240, 0));
    in.mLines.push_back(Line(510, 100, 510, 300, 2));
    const BlastCount near = CountBlastSpots(in, 515, 300);
    EXPECT_GT(near.mKilled, 0);
    EXPECT_EQ(near.mWrong, 0);

    in.mLines[1] = Line(300, 220, 420, 220, 0);
    const BlastCount far = CountBlastSpots(in, 515, 300);
    EXPECT_GT(far.mNearAcross, 0);
    EXPECT_EQ(far.mKilled, 0);
    EXPECT_EQ(far.mWrong, 0);
}

TEST(BotDomain, AFloorEightyUnderWhereAGrenadeLiesIsInItsBlastAndOneAHundredAndTwentyUnderIsNot)
{
    NavInput in = AoInput();
    in.mLines.push_back(Line(0, 200, 640, 200, 0));
    in.mLines.push_back(Line(300, 280, 420, 280, 0));
    in.mLines.push_back(Line(514, 0, 514, 280, 2));
    const BlastCount near = CountBlastSpots(in, 515, 200);
    EXPECT_GT(near.mKilled, 0);
    EXPECT_EQ(near.mWrong, 0);

    in.mLines[1] = Line(300, 320, 420, 320, 0);
    in.mLines[2] = Line(514, 0, 514, 320, 2);
    const BlastCount far = CountBlastSpots(in, 515, 200);
    EXPECT_GT(far.mNearAcross, 0);
    EXPECT_EQ(far.mKilled, 0);
    EXPECT_EQ(far.mWrong, 0);
}

// ---- AO nav ----

static NavInput TwoLifts(s32 secondX1)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 100, 100, 0));
    in.mLines.push_back(Line(0, 300, 100, 300, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 100, 100, 176, 124));
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, secondX1, 300, secondX1 + 76, 324));
    return in;
}

// (the map's points of one lift are a few pixels out of line at times: Scrabania's path 6, 4576 and 4572)
TEST(BotNav, LiftStopsUpToSixPixelsOffEachOtherAreOneLift)
{
    for (s32 x1 : {100, 102, 104, 106})
    {
        NavGraph g;
        g.Build(TwoLifts(x1));
        const s32 top = g.NodeAt(137, 100, false);
        const s32 bottom = g.NodeAt(137, 300, false);
        ASSERT_GE(top, 0);
        ASSERT_GE(bottom, 0);
        EXPECT_TRUE(HasEdge(g, top, bottom, EdgeKind::eLift)) << x1;
        EXPECT_TRUE(HasEdge(g, bottom, top, EdgeKind::eLift)) << x1;
    }
}

TEST(BotNav, LiftStopsSevenPixelsOrMoreOffEachOtherAreNotOneLift)
{
    for (s32 x1 : {107, 130})
    {
        NavGraph g;
        g.Build(TwoLifts(x1));
        const s32 top = g.NodeAt(137, 100, false);
        const s32 bottom = g.NodeAt(137, 300, false);
        ASSERT_GE(top, 0);
        ASSERT_GE(bottom, 0);
        EXPECT_FALSE(HasEdge(g, top, bottom, EdgeKind::eLift)) << x1;
        EXPECT_FALSE(HasEdge(g, bottom, top, EdgeKind::eLift)) << x1;
    }
}

// The cell a fall off the right end of the floor at upY (at 287) comes down in, or -1 for no fall
static s32 FallsTo(bool ae, s32 upY, s32 lowY, s32 lowX2, bool soft = false)
{
    NavInput in = AoInput();
    in.mIsAe = ae;
    in.mLines.push_back(Line(0, upY, 300, upY, 0));
    in.mLines.push_back(Line(0, lowY, lowX2, lowY, 0));
    if (soft)
    {
        in.mFeatures.push_back(Feature(FeatureKind::eSoftLanding, 0, lowY - 30, 2000, lowY + 20));
        in.mFeatures.back().mAnyScale = true;
    }
    NavGraph g;
    g.Build(in);
    const s32 from = g.NodeAt(287, upY, false);
    for (const NavEdge& e : g.Edges())
    {
        if (e.mFrom == from && e.mKind == EdgeKind::eFall)
        {
            return g.Nodes()[e.mTo].mX;
        }
    }
    return -1;
}

TEST(BotNav, AoWalkedOffALedgeAHundredAndFiftyHighLandsOneCellFurtherOut)
{
    // Not to the cell by the ledge's end as AE's does: he keeps the walk's speed all the way down, short falls too
    // (measured in Scrabania's path 1: 99 down off the end at 3525, he came down at 3562)
    EXPECT_EQ(FallsTo(true, 100, 251, 2000), 312);
    EXPECT_EQ(FallsTo(false, 100, 250, 2000), 340);
    EXPECT_EQ(FallsTo(false, 100, 251, 2000), 340);
    EXPECT_EQ(FallsTo(false, 100, 279, 2000), 340);
}

TEST(BotNav, AoWalkedOffAHighLedgeLandsFurtherOutTheHigherItIs)
{
    // 300 down onto a soft landing: five frames and the rest at 20 pixels a frame, 2.77 pixels each
    EXPECT_EQ(FallsTo(false, 10, 310, 2000, true), 365);
    // AE comes straight down
    EXPECT_EQ(FallsTo(true, 10, 310, 2000, true), 312);
}

TEST(BotNav, AoWalkedOffALedgeAScreenUpLandsFurtherOutForTheChangeOfScreen)
{
    // The same 400 down but over a change of screen (five frames more) and the fall is a little longer
    EXPECT_EQ(FallsTo(false, 400, 800, 2000, true), 365);
}

TEST(BotNav, AoWalkedOffALedgeThereIsNoWayDownWhereThereIsNoFloorOutThere)
{
    // The floor below ends at 345, which a fall of 160 reaches (340) and at 330 it does not
    EXPECT_EQ(FallsTo(false, 100, 260, 345), 340);
    EXPECT_EQ(FallsTo(false, 100, 260, 330), -1);
    // AE comes down by the ledge's end, where there is floor
    EXPECT_EQ(FallsTo(true, 100, 260, 330), 312);
}

// ---- AO saw ----

static NavInput SawRoom(s32 exitX)
{
    NavInput in;
    // The lever's ledge, joined to the floor under it by a hoist, and the saw over the floor
    in.mLines.push_back(Line(0, 100, 200, 100, 0));
    in.mLines.push_back(Line(0, 200, 600, 200, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 100, 100, 124, 195));
    NavFeature saw = Feature(FeatureKind::eSaw, 300, 170, 350, 200);
    saw.mSwitch = 9;
    in.mFeatures.push_back(saw);
    NavFeature exit = Feature(FeatureKind::eDoor, exitX, 80, exitX + 24, 104);
    exit.mDestPath = 2;
    exit.mDestCamera = 1;
    in.mFeatures.push_back(exit);
    return in;
}

static World SawWorld()
{
    World world;
    Entity lever = MakeEntity(EntityKind::eLever, 1001, 20, 80, 94, 104);
    lever.mSwitch = 9;
    lever.mOp = 2;
    world.mEntities.push_back(lever);
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 2001, 300, 170, 324, 200));
    return world;
}

static bool ExitNeedsSligDead(const Domain& domain, u32 sligId)
{
    bool any = false;
    for (const Goap::Action& a : domain.mActions)
    {
        if (domain.mSteps[a.mTag].mKind != StepKind::eExit)
        {
            continue;
        }
        any = true;
        bool needs = false;
        for (const Goap::Fact& f : a.mPre)
        {
            needs = needs || (f.mKey == Key::Mud(sligId) && f.mValue == 2);
        }
        if (!needs)
        {
            return false;
        }
    }
    return any;
}

TEST(BotDomain, ASligIsSawnWithTheLeverThatBringsTheSawDown)
{
    NavInput in = SawRoom(550);
    // (exit on the floor under the saw)
    in.mFeatures.back().mY1 = 180;
    in.mFeatures.back().mY2 = 204;
    NavGraph g;
    g.Build(in);
    const Domain domain = Domain::Build(g, SawWorld(), g.NodeAt(12, 100, false), nullptr);
    bool drop = false;
    for (const Goap::Action& a : domain.mActions)
    {
        const DomainStep& s = domain.mSteps[a.mTag];
        if (s.mKind == StepKind::eSligDrop)
        {
            drop = true;
            EXPECT_EQ(s.mEntity, 1001u);
            EXPECT_EQ(s.mOther, 2001u);
            ASSERT_EQ(a.mEffects.size(), 1u);
            EXPECT_EQ(a.mEffects[0].mKey, Key::Mud(2001));
        }
    }
    EXPECT_TRUE(drop) << domain.Text();
}

TEST(BotDomain, TheWayOutOnTheFloorOfTheSawNeedsTheSligDeadWhenTheWayFromTheLeverGoesAlongIt)
{
    NavInput in = SawRoom(550);
    in.mFeatures.back().mY1 = 180;
    in.mFeatures.back().mY2 = 204;
    NavGraph g;
    g.Build(in);
    const Domain domain = Domain::Build(g, SawWorld(), g.NodeAt(12, 100, false), nullptr);
    EXPECT_TRUE(ExitNeedsSligDead(domain, 2001)) << domain.Text();
}

TEST(BotDomain, TheWayOutOnTheLeversLedgeNeedsNoSligDeadForTheSaw)
{
    NavGraph g;
    g.Build(SawRoom(150));
    const Domain domain = Domain::Build(g, SawWorld(), g.NodeAt(12, 100, false), nullptr);
    bool exit = false;
    for (const Goap::Action& a : domain.mActions)
    {
        exit = exit || domain.mSteps[a.mTag].mKind == StepKind::eExit;
    }
    ASSERT_TRUE(exit) << domain.Text();
    EXPECT_FALSE(ExitNeedsSligDead(domain, 2001));
}

// ---- A fart that is flown (Feeco Depot) ----

// A room 600 wide and 200 high with a wall down its middle that stops 60 short of the ceiling
static NavInput FartRoom(bool wallToCeiling)
{
    NavInput in;
    in.mLines.push_back(Line(0, 300, 600, 300, 0));
    in.mLines.push_back(Line(0, 100, 600, 100, 3));
    in.mLines.push_back(Line(0, 100, 0, 300, 1));
    in.mLines.push_back(Line(600, 100, 600, 300, 2));
    in.mLines.push_back(Line(300, wallToCeiling ? 100 : 160, 300, 300, 1));
    return in;
}

static bool WayCrosses(FartFlight::Point from, const std::vector<FartFlight::Point>& corners, const NavLine& line)
{
    return FartFlight::Through(from, corners, line);
}

TEST(BotFart, WithNothingBetweenTheWayIsOneLegStraightThere)
{
    std::vector<FartFlight::Point> corners;
    s32 length = 0;
    ASSERT_TRUE(FartFlight::Route(FartRoom(false), false, {50, 250}, {250, 200}, 2000, corners, &length));
    ASSERT_EQ(corners.size(), 1u);
    EXPECT_EQ(corners[0].mX, 250);
    EXPECT_EQ(corners[0].mY, 200);
    EXPECT_EQ(length, 250);
}

TEST(BotFart, AWallInTheWayIsFlownOverWhereItStopsShortOfTheCeiling)
{
    const NavInput in = FartRoom(false);
    std::vector<FartFlight::Point> corners;
    s32 length = 0;
    ASSERT_TRUE(FartFlight::Route(in, false, {50, 250}, {550, 250}, 2000, corners, &length));
    EXPECT_GE(corners.size(), 3u);
    EXPECT_EQ(corners.back().mX, 550);
    EXPECT_FALSE(WayCrosses({50, 250}, corners, in.mLines[4]));
    // (up over the wall's top at 160 and down again: more than straight across)
    EXPECT_GT(length, 500 + 2 * 80);
    bool over = false;
    for (const FartFlight::Point& p : corners)
    {
        over = over || p.mY < 160;
    }
    EXPECT_TRUE(over);
}

TEST(BotFart, AWallFromFloorToCeilingLeavesNoWayAndNeitherDoesAWayTooLong)
{
    std::vector<FartFlight::Point> corners;
    EXPECT_FALSE(FartFlight::Route(FartRoom(true), false, {50, 250}, {550, 250}, 2000, corners));
    EXPECT_FALSE(FartFlight::Route(FartRoom(false), false, {50, 250}, {550, 250}, 600, corners));
    // (a floor stops it up and down but not along: under the room's floor there is no getting in)
    EXPECT_FALSE(FartFlight::Route(FartRoom(false), false, {50, 250}, {50, 350}, 2000, corners));
}

TEST(BotFart, AWallOfTheOtherScaleIsNothingToIt)
{
    NavInput in = FartRoom(true);
    // (the middle wall as a half scale one: types 5 and 6)
    in.mLines[4].mType = 5;
    std::vector<FartFlight::Point> corners;
    EXPECT_TRUE(FartFlight::Route(in, false, {50, 250}, {550, 250}, 2000, corners));
    EXPECT_EQ(corners.size(), 1u);
}

TEST(BotFart, AShutGateIsInTheWayAndAnOpenOneIsNot)
{
    NavInput in = FartRoom(false);
    // A gate in the gap over the wall, on switch 40, shut until it is on
    NavFeature gate = Feature(FeatureKind::eBarrier, 288, 140, 312, 160);
    gate.mSwitch = 40;
    gate.mStartClosed = true;
    in.mFeatures.push_back(gate);
    World world;
    std::vector<s32> which;
    const std::vector<NavLine> all = FartFlight::Gates(in, false, nullptr, &which);
    ASSERT_EQ(all.size(), 1u);
    EXPECT_EQ(which[0], 0);
    std::vector<FartFlight::Point> corners;
    EXPECT_FALSE(FartFlight::Route(in, false, {50, 250}, {550, 250}, 2000, corners, nullptr, &all));
    // Shut in the world as it is: the same. Open: no line for it.
    EXPECT_EQ(FartFlight::Gates(in, false, &world).size(), 1u);
    world.mSwitches[40] = 1;
    const std::vector<NavLine> open = FartFlight::Gates(in, false, &world);
    EXPECT_TRUE(open.empty());
    EXPECT_TRUE(FartFlight::Route(in, false, {50, 250}, {550, 250}, 2000, corners, nullptr, &open));
    // (and the way through says which gate it goes through)
    EXPECT_TRUE(FartFlight::Through({50, 250}, corners, all[0]));
}

// The fart as EvilFart.cpp moves it: a fifth of a pixel a frame more each frame a way is held, up to 4, and a
// fifth less each frame it is not
static void FlyFart(s32& x100, s32& y100, s32& vx, s32& vy, u32 held)
{
    const auto axis = [](s32& v, bool more, bool less)
    {
        if (more && v < 400)
        {
            v += 20;
        }
        if (less && v > -400)
        {
            v -= 20;
        }
        if (!more && !less)
        {
            v += v > 0 ? -20 : (v < 0 ? 20 : 0);
        }
    };
    axis(vx, (held & Btn::eRight) != 0, (held & Btn::eLeft) != 0);
    axis(vy, (held & Btn::eDown) != 0, (held & Btn::eUp) != 0);
    x100 += vx;
    y100 += vy;
}

TEST(BotFart, SteeredItStopsWhereItIsToWithoutGoingPast)
{
    s32 x = 100 * 100;
    s32 y = 500 * 100;
    s32 vx = 0;
    s32 vy = 0;
    s32 furthest = x;
    s32 frames = 0;
    for (; frames < 400; frames++)
    {
        const u32 held = FartFlight::Steer(x, y, vx, vy, 600, 380);
        if (held == 0 && vx == 0 && vy == 0)
        {
            break;
        }
        FlyFart(x, y, vx, vy, held);
        furthest = std::max(furthest, x);
    }
    // 500 across at up to 4 a frame, with the speeding up and the slowing down: some 150 frames
    EXPECT_LT(frames, 170);
    EXPECT_NEAR(x / 100, 600, 1);
    EXPECT_NEAR(y / 100, 380, 1);
    EXPECT_LE(furthest, 601 * 100);
}

TEST(BotFart, AtFullSpeedItCoastsThirtyEightPixels)
{
    EXPECT_EQ(FartFlight::Coast(400), 3800);
    EXPECT_EQ(FartFlight::Coast(-400), 3800);
    EXPECT_EQ(FartFlight::Coast(20), 0);
    s32 x = 0;
    s32 y = 0;
    s32 vx = 400;
    s32 vy = 0;
    while (vx != 0)
    {
        FlyFart(x, y, vx, vy, 0);
    }
    EXPECT_EQ(x, 3800);
}

TEST(BotFart, TheBlastReachesSixtyToEachSideSixtyUpAndThirtyDown)
{
    const FartFlight::Point at{500, 400};
    EXPECT_TRUE(FartFlight::Hits(at, 550, 390, 560, 410));
    EXPECT_FALSE(FartFlight::Hits(at, 561, 390, 580, 410));
    EXPECT_TRUE(FartFlight::Hits(at, 490, 330, 510, 340));
    EXPECT_FALSE(FartFlight::Hits(at, 490, 320, 510, 339));
    EXPECT_TRUE(FartFlight::Hits(at, 490, 430, 510, 450));
    EXPECT_FALSE(FartFlight::Hits(at, 490, 431, 510, 450));
}

// A floor with a Brew machine at its left, a mine in the way and the way out beyond it; a wall between them that
// leaves a gap over it, and a gate in that gap if asked for
static NavInput BrewCorridor(bool gate)
{
    NavInput in;
    in.mLines.push_back(Line(0, 300, 800, 300, 0));
    in.mLines.push_back(Line(0, 100, 800, 100, 3));
    in.mLines.push_back(Line(0, 100, 0, 300, 1));
    in.mLines.push_back(Line(800, 100, 800, 300, 2));
    // (four in a row: too many to hop)
    for (s32 i = 0; i < 4; i++)
    {
        NavFeature mine = Feature(FeatureKind::eHazard, 500 + i * 25, 280, 524 + i * 25, 304);
        mine.mSwitch = World::HazardSwitch(2000 + i);
        in.mFeatures.push_back(mine);
    }
    NavFeature exit = Feature(FeatureKind::eDoor, 700, 280, 724, 304);
    exit.mDestPath = 2;
    exit.mDestCamera = 1;
    in.mFeatures.push_back(exit);
    if (gate)
    {
        NavFeature g = Feature(FeatureKind::eBarrier, 388, 200, 412, 300);
        g.mSwitch = 40;
        g.mStartClosed = true;
        in.mFeatures.push_back(g);
        // (and nothing gets over it)
        in.mLines.push_back(Line(400, 100, 400, 220, 1));
    }
    return in;
}

static World BrewWorld(bool orb)
{
    World world;
    for (u32 i = 0; i < 4; i++)
    {
        Entity mine = MakeEntity(EntityKind::eMine, 2000 + i, 500 + i * 25, 280, 524 + i * 25, 304);
        mine.mSwitch = World::HazardSwitch(mine.mId);
        world.mEntities.push_back(mine);
    }
    Entity brew = MakeEntity(EntityKind::eBrew, 3000, 100, 266, 124, 302);
    brew.mCamera = 1;
    // (the Brews it has, as the game's map gives them, and left: GameView)
    brew.mInputs[0] = 4;
    brew.mState = 4;
    world.mEntities.push_back(brew);
    if (orb)
    {
        Entity o = MakeEntity(EntityKind::eSecurityOrb, 3001, 200, 150, 224, 174);
        o.mCamera = 1;
        world.mEntities.push_back(o);
    }
    return world;
}

static const Goap::Action* FartAction(const Domain& d, u32 target)
{
    for (const Goap::Action& a : d.mActions)
    {
        const DomainStep& s = d.mSteps[a.mTag];
        // (flown from a machine: one left by the mine names no machine)
        if (s.mKind == StepKind::eFartBomb && s.mEntity == target && s.mOther != 0)
        {
            return &a;
        }
    }
    return nullptr;
}

TEST(BotFart, AMineInTheWayIsBlownUpWithAFartFlownFromTheBrewMachine)
{
    NavGraph g;
    g.Build(BrewCorridor(false));
    World world = BrewWorld(false);
    const Domain domain = Domain::Build(g, world, g.NodeAt(12, 300, false), nullptr);
    const Goap::Plan plan = Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}}, domain.mActions);
    ASSERT_TRUE(plan.mFound) << plan.mMiss << "\n" << domain.Text();
    bool flown = false;
    for (s32 step : plan.mSteps)
    {
        const DomainStep& s = domain.mSteps[domain.mActions[step].mTag];
        flown = flown || (s.mKind == StepKind::eFartBomb && s.mEntity >= 2000 && s.mEntity <= 2003 && s.mOther == 3000);
    }
    EXPECT_TRUE(flown) << domain.Text();
}

TEST(BotFart, WithAnOrbOnTheMachinesScreenAFartIsFlownFromItOnlyOnceTheOrbIsGone)
{
    NavGraph g;
    g.Build(BrewCorridor(false));
    World world = BrewWorld(true);
    const Domain domain = Domain::Build(g, world, g.NodeAt(12, 300, false), nullptr);
    const Goap::Action* fart = FartAction(domain, 2000);
    ASSERT_NE(fart, nullptr) << domain.Text();
    const Goap::Fact orbGone{Key::Switch(World::HazardSwitch(3001)), 1};
    EXPECT_NE(std::find(fart->mPre.begin(), fart->mPre.end(), orbGone), fart->mPre.end());
}

TEST(BotFart, AFartThatHasToGoThroughAGateWaitsForTheGatesSwitch)
{
    NavGraph g;
    g.Build(BrewCorridor(true));
    World world = BrewWorld(false);
    const Domain domain = Domain::Build(g, world, g.NodeAt(12, 300, false), nullptr);
    const Goap::Action* fart = FartAction(domain, 2000);
    ASSERT_NE(fart, nullptr) << domain.Text();
    const Goap::Fact open{Key::Switch(40), 1};
    EXPECT_NE(std::find(fart->mPre.begin(), fart->mPre.end(), open), fart->mPre.end());
    // (with no gate there it waits for nothing but being at the machine with no Brew in him)
    NavGraph plain;
    plain.Build(BrewCorridor(false));
    const Domain free = Domain::Build(plain, world, plain.NodeAt(12, 300, false), nullptr);
    const Goap::Action* direct = FartAction(free, 2000);
    ASSERT_NE(direct, nullptr);
    EXPECT_EQ(std::find(direct->mPre.begin(), direct->mPre.end(), open), direct->mPre.end());
}

TEST(BotFart, AFlyingSligsTrackIsTheLinesJoinedEndToEndThatGoByIt)
{
    NavInput in;
    // Two tracks: a low one of three lines and a high one of one
    in.mLines.push_back(Line(100, 500, 300, 520, 8));
    in.mLines.push_back(Line(300, 520, 600, 510, 8));
    in.mLines.push_back(Line(600, 510, 900, 515, 8));
    in.mLines.push_back(Line(400, 420, 800, 430, 8));
    s32 x1 = 0;
    s32 y1 = 0;
    s32 x2 = 0;
    s32 y2 = 0;
    std::vector<std::pair<s32, s32>> ends;
    std::vector<NavLine> lines;
    ASSERT_TRUE(Domain::FlierTrack(in, 450, 510, x1, y1, x2, y2, &ends, &lines));
    EXPECT_EQ(x1, 100);
    EXPECT_EQ(x2, 900);
    EXPECT_EQ(y1, 500);
    EXPECT_EQ(y2, 520);
    EXPECT_EQ(lines.size(), 3u);
    ASSERT_EQ(ends.size(), 2u);
    EXPECT_EQ(std::min(ends[0].first, ends[1].first), 100);
    EXPECT_EQ(std::max(ends[0].first, ends[1].first), 900);
    ASSERT_TRUE(Domain::FlierTrack(in, 600, 425, x1, y1, x2, y2, &ends));
    EXPECT_EQ(x1, 400);
    EXPECT_EQ(x2, 800);
    // (no track at all: none)
    NavInput bare;
    bare.mLines.push_back(Line(0, 300, 800, 300, 0));
    EXPECT_FALSE(Domain::FlierTrack(bare, 100, 100, x1, y1, x2, y2));
}

TEST(BotFart, NothingIsCrossedIntoAFlyingSligsStretchUntilItIsGone)
{
    NavInput in;
    in.mLines.push_back(Line(0, 300, 800, 300, 0));
    NavFeature zone = Feature(FeatureKind::eDanger, 400, 200, 800, 340);
    zone.mSwitch = World::HazardSwitch(5000);
    zone.mA = 1;
    in.mFeatures.push_back(zone);
    NavGraph g;
    g.Build(in);
    const s32 before = g.NodeAt(387, 300, false);
    const s32 inside = g.NodeAt(412, 300, false);
    const s32 further = g.NodeAt(437, 300, false);
    ASSERT_GE(before, 0);
    ASSERT_GE(inside, 0);
    const NavEdge* in1 = FindEdge(g, before, inside, EdgeKind::eWalk);
    ASSERT_NE(in1, nullptr);
    s32 sw = 0;
    s32 value = 0;
    EXPECT_TRUE(g.Condition(*in1, &sw, &value));
    EXPECT_EQ(sw, World::HazardSwitch(5000));
    EXPECT_EQ(value, 1);
    // (out of it, and along inside it, wait for nothing)
    EXPECT_FALSE(g.Condition(*FindEdge(g, inside, before, EdgeKind::eWalk), &sw, &value));
    EXPECT_FALSE(g.Condition(*FindEdge(g, inside, further, EdgeKind::eWalk), &sw, &value));
    // The world gives the switch as on once the Slig is dead, and all along for one that is not to be got rid of
    World world;
    Entity flier = MakeEntity(EntityKind::eFlier, 5000, 600, 240, 624, 264);
    flier.mSwitch = World::HazardSwitch(5000);
    flier.mInputs[0] = 1;
    world.mEntities.push_back(flier);
    EXPECT_EQ(world.Switch(flier.mSwitch), 0);
    world.mFleechKilled.insert(5000);
    EXPECT_EQ(world.Switch(flier.mSwitch), 1);
    world.mFleechKilled.clear();
    world.mEntities[0].mInputs[0] = 0;
    EXPECT_EQ(world.Switch(flier.mSwitch), 1);
}

TEST(BotFart, TheWayIntoTheStretchOfAFlyingSligThatIsLeftAliveIsADearOne)
{
    NavInput in;
    in.mLines.push_back(Line(0, 300, 800, 300, 0));
    NavGraph plain;
    plain.Build(in);
    NavFeature zone = Feature(FeatureKind::eDanger, 400, 200, 800, 340);
    zone.mSwitch = World::HazardSwitch(5000);
    zone.mA = 0;
    in.mFeatures.push_back(zone);
    NavGraph g;
    g.Build(in);
    const NavEdge* dear = FindEdge(g, g.NodeAt(387, 300, false), g.NodeAt(412, 300, false), EdgeKind::eWalk);
    const NavEdge* was = FindEdge(plain, plain.NodeAt(387, 300, false), plain.NodeAt(412, 300, false), EdgeKind::eWalk);
    ASSERT_NE(dear, nullptr);
    ASSERT_NE(was, nullptr);
    EXPECT_EQ(dear->mCost, was->mCost + 1500);
}

TEST(BotFart, RunningJumpsThatComeDownInTheNextOnesRunUpAreAlsoOneEdge)
{
    // Three mines, each a running jump apart
    NavInput in;
    in.mLines.push_back(Line(0, 300, 1200, 300, 0));
    for (s32 x : {300, 325, 475, 650})
    {
        in.mFeatures.push_back(Feature(FeatureKind::eHazard, x, 280, x + 24, 304));
    }
    NavGraph g;
    g.Build(in);
    s32 singles = 0;
    s32 doubles = 0;
    s32 triples = 0;
    for (const NavEdge& e : g.Edges())
    {
        if (e.mKind != EdgeKind::eRunJump || e.mLeft)
        {
            continue;
        }
        singles += e.mX2 == 0 ? 1 : 0;
        doubles += e.mX2 != 0 && e.mX3 == 0 ? 1 : 0;
        triples += e.mX3 != 0 ? 1 : 0;
        if (e.mX2 != 0)
        {
            // (each take-off further on than the one before, and the edge ends where its last jump does)
            EXPECT_GT(e.mX2, e.mX);
            EXPECT_GT(g.Nodes()[e.mTo].mX, e.mX2);
        }
        if (e.mX3 != 0)
        {
            EXPECT_GT(e.mX3, e.mX2);
            EXPECT_GT(g.Nodes()[e.mTo].mX, e.mX3);
        }
    }
    EXPECT_GE(singles, 3);
    EXPECT_GE(doubles, 1);
    EXPECT_GE(triples, 1);
}

TEST(BotFart, AFartIsLeftByAMineFromTwoCellsOffItWithTheBrewHeHasInHim)
{
    NavGraph g;
    g.Build(BrewCorridor(false));
    // (an orb on the machine's screen: nothing is flown, so a fart left by the mines is what there is)
    World world = BrewWorld(true);
    const Domain domain = Domain::Build(g, world, g.NodeAt(12, 300, false), nullptr);
    const Goap::Action* left = nullptr;
    for (const Goap::Action& a : domain.mActions)
    {
        const DomainStep& s = domain.mSteps[a.mTag];
        if (s.mKind == StepKind::eFartBomb && s.mEntity == 2000 && s.mOther == 0)
        {
            left = &a;
            // (from the cell two off the first mine, on the side that is floor: the other side is the next mine)
            EXPECT_EQ(g.Nodes()[s.mEdge].mX, 462);
        }
    }
    ASSERT_NE(left, nullptr) << domain.Text();
    const Goap::Fact brew{Key::kBrew, 1};
    EXPECT_NE(std::find(left->mPre.begin(), left->mPre.end(), brew), left->mPre.end());
    const Goap::Fact spent{Key::kBrew, 0};
    EXPECT_NE(std::find(left->mEffects.begin(), left->mEffects.end(), spent), left->mEffects.end());
    // The way out is then: drink, leave farts, go
    const Goap::Plan plan = Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}}, domain.mActions);
    ASSERT_TRUE(plan.mFound) << plan.mMiss << "\n" << domain.Text();
    EXPECT_EQ(domain.mSteps[domain.mActions[plan.mSteps.front()].mTag].mKind, StepKind::eDrink);
}

TEST(BotFart, AHopDownOntoAMinesCellIsThereOnlyWhereThereIsABrewMachineAndWaitsForTheMine)
{
    // A ledge forty over a floor that begins a cell out from it, with a mine where the hop comes down: three cells
    // out (as measured in Feeco's Terminal 2, off 1187,420: he ends at 1262,460)
    NavInput in;
    in.mLines.push_back(Line(1175, 420, 1200, 420, 0));
    in.mLines.push_back(Line(1225, 460, 1400, 460, 0));
    NavFeature mine = Feature(FeatureKind::eHazard, 1250, 440, 1274, 464);
    mine.mSwitch = World::HazardSwitch(7005);
    in.mFeatures.push_back(mine);
    NavGraph plain;
    plain.Build(in);
    EXPECT_EQ(FindEdge(plain, plain.NodeAt(1187, 420, false), plain.NodeAt(1262, 460, false), EdgeKind::eHop), nullptr);
    in.mBrew = true;
    NavGraph g;
    g.Build(in);
    const NavEdge* hop = FindEdge(g, g.NodeAt(1187, 420, false), g.NodeAt(1262, 460, false), EdgeKind::eHop);
    ASSERT_NE(hop, nullptr);
    s32 sw = 0;
    s32 value = 0;
    EXPECT_TRUE(g.Condition(*hop, &sw, &value));
    EXPECT_EQ(sw, World::HazardSwitch(7005));
}

// A lobby (2) with its own door out of the level and one to a path (5) that leaves it too, both of which can be
// shut; and a junction (9) that leads to the paths 3 and 4, which leave the level
static LevelGraph LobbyLevel()
{
    std::vector<PathSummary> paths(5);
    paths[0].mPath = 2;
    paths[0].mExits = {{12, 11}, {5, 5}, {5, 9}};
    paths[1].mPath = 5;
    paths[1].mExits = {{9, 16}, {5, 2}};
    paths[2].mPath = 9;
    paths[2].mExits = {{5, 3}, {5, 4}, {5, 2}};
    paths[3].mPath = 3;
    paths[3].mExits = {{6, 1}, {5, 9}};
    paths[4].mPath = 4;
    paths[4].mExits = {{8, 1}, {5, 9}};
    LevelGraph level;
    level.Build(5, paths);
    return level;
}

TEST(BotLevel, APathWhoseWayOutOfTheLevelIsShutIsMeasuredByItsOtherWays)
{
    LevelGraph level = LobbyLevel();
    EXPECT_EQ(level.Distance(2), 0);
    EXPECT_EQ(level.Distance(9), 1);
    // Its own door out is not to be had: one path away, through 5
    EXPECT_TRUE(level.Shut(2));
    EXPECT_EQ(level.Distance(2), 1);
    // Nor is the door to 5: two away, through the junction
    EXPECT_TRUE(level.Shut(2));
    EXPECT_EQ(level.Distance(2), 2);
    EXPECT_EQ(level.Distance(9), 1);
    EXPECT_EQ(level.Distance(5), 0);
}

TEST(BotLevel, TheOnlyWayOutShutGoesRoundThroughAPathThatLeadsBackIn)
{
    std::vector<PathSummary> paths(5);
    paths[0].mPath = 5;
    paths[0].mExits = {{9, 16}, {5, 2}, {5, 10}};
    paths[1].mPath = 2;
    paths[1].mExits = {{5, 9}, {5, 5}};
    paths[2].mPath = 10;
    paths[2].mExits = {{5, 5}, {5, 2}};
    paths[3].mPath = 9;
    paths[3].mExits = {{5, 3}};
    paths[4].mPath = 3;
    paths[4].mExits = {{5, 9}};
    LevelGraph level;
    level.Build(5, paths);
    EXPECT_EQ(level.Distance(5), 0);
    EXPECT_EQ(level.Distance(10), 1);
    EXPECT_TRUE(level.Shut(5));
    EXPECT_EQ(level.Distance(5), 1);
    EXPECT_EQ(level.Distance(10), 0);
    EXPECT_EQ(level.Distance(2), 0);
    EXPECT_FALSE(level.Shut(5));
    EXPECT_EQ(level.Distance(5), 1);
    EXPECT_EQ(level.Distance(10), 0);
    EXPECT_EQ(level.Distance(2), 0);
    level.Build(5, paths);
    EXPECT_EQ(level.Distance(5), 0);
}

TEST(BotLevel, TheOnlyWayOutShutWithNoWayBackInStaysAsItWas)
{
    std::vector<PathSummary> paths(2);
    paths[0].mPath = 5;
    paths[0].mExits = {{9, 16}, {5, 3}};
    paths[1].mPath = 3;
    LevelGraph level;
    level.Build(5, paths);
    EXPECT_FALSE(level.Shut(5));
    EXPECT_EQ(level.Distance(5), 0);
    EXPECT_EQ(level.Distance(3), -1);
}

// Killing them, Mudokons upset between slaps are upset at him: no "Stop it!" rounds; saving them, they are a fight
TEST(BotReflex, StopIt_UpsetAtHimIsNoFight)
{
    EXPECT_FALSE(::Bot::Bot::AngerBetweenSlapsIsAFight(::Bot::Ending::eKillAll));
    EXPECT_TRUE(::Bot::Bot::AngerBetweenSlapsIsAFight(::Bot::Ending::eSaveAll));
    EXPECT_TRUE(::Bot::Bot::AngerBetweenSlapsIsAFight(::Bot::Ending::eAny));
}

TEST(BotReflex, AWiredMudokonHeHasNoWayToIsNotGoneFor)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 100, 100, 0));
    in.mLines.push_back(Line(200, 100, 300, 100, 0));
    NavGraph g;
    g.Build(in);
    const s32 a = g.NodeAt(12, 100, false);
    ASSERT_GE(a, 0);
    const s32 y = 100;
    const NavGraph::EdgeCost none = nullptr;
    EXPECT_FALSE(::Bot::Bot::WiredInReach(g, a, 250, y, false, none));
    EXPECT_TRUE(::Bot::Bot::WiredInReach(g, a, 50, y, false, none));
    EXPECT_TRUE(::Bot::Bot::WiredInReach(g, a, 12 + NavGraph::GridStep(false), y, false, none));
    EXPECT_FALSE(::Bot::Bot::WiredInReach(g, -1, 50, y, false, none));
    // A walk shut between two halves of a floor
    const NavGraph::EdgeCost shut = [&](const NavEdge& e)
    {
        const NavNode& from = g.Nodes()[e.mFrom];
        const NavNode& to = g.Nodes()[e.mTo];
        return (from.mX < 60) != (to.mX < 60) ? -1 : e.mCost;
    };
    EXPECT_FALSE(::Bot::Bot::WiredInReach(g, a, 90, y, false, shut));
    EXPECT_TRUE(::Bot::Bot::WiredInReach(g, a, 30, y, false, shut));
}

// A hub (2) whose door out of the level wants a switch from each of the paths around it: 10 sets its own, 9 leads on
// to 14 which sets it, 7 sets a switch nothing wants, 1 is where he came from, and 12 is a side room of 10
static LevelGraph HubLevel()
{
    std::vector<PathSummary> paths(6);
    paths[5].mPath = 12;
    paths[5].mExits = {{6, 10}};
    // (its door back wants what 7 sets: 7 is nearer the level's end, he is past that door when he is there)
    paths[5].mWants = {{6, 10, 77}};
    paths[0].mPath = 2;
    paths[0].mExits = {{6, 1}, {6, 10}, {6, 9}, {6, 7}, {13, 11}};
    paths[0].mWants = {{13, 11, 116}, {13, 11, 218}};
    paths[1].mPath = 10;
    paths[1].mExits = {{6, 2}, {6, 12}};
    paths[1].mSets = {116, 30};
    // (its own door back wants the same switch)
    paths[1].mWants = {{6, 2, 116}};
    paths[2].mPath = 9;
    paths[2].mExits = {{6, 14}, {6, 2}};
    paths[2].mSets = {208};
    // (a door further in, away from the level's end, wants one of the hub's too: that is not a way on)
    paths[2].mWants = {{6, 14, 116}};
    paths[3].mPath = 14;
    paths[3].mExits = {{6, 2}};
    paths[3].mSets = {218};
    paths[3].mWants = {{6, 2, 208}};
    paths[4].mPath = 7;
    paths[4].mExits = {{6, 2}};
    paths[4].mSets = {77};
    LevelGraph level;
    level.Build(6, paths);
    return level;
}

TEST(BotLevel, ASwitchADoorOfAnotherPathWantsIsWhatASidePathIsFor)
{
    const LevelGraph level = HubLevel();
    // In 10: the hub wants 116 and 218, 14's door wants 208 (its own door's want is no one else's)
    EXPECT_EQ(level.Wanted(10), (std::vector<s32>{116, 208, 218}));
    // (in the hub nothing is: its own door's are not "elsewhere", and the doors of the paths around it are
    // farther from the level's end than it is)
    EXPECT_TRUE(level.Wanted(2).empty());
    EXPECT_EQ(level.Wanted(12), (std::vector<s32>{116, 208, 218}));
    EXPECT_EQ(level.Errands(10), (std::vector<s32>{116}));
    EXPECT_EQ(level.Errands(9), (std::vector<s32>{208}));
    EXPECT_EQ(level.Errands(14), (std::vector<s32>{218}));
    EXPECT_TRUE(level.Errands(7).empty());
    EXPECT_TRUE(level.Errands(2).empty());
}

TEST(BotLevel, FromAHubTheWaysToWhatItsDoorWantsAreTheWaysOut)
{
    const LevelGraph level = HubLevel();
    std::set<std::pair<s32, s32>> done;
    const auto open = [&done](s32 path, s32 sw)
    {
        return done.count({path, sw}) == 0;
    };
    // 10 sets one, 9 sets one for 14 and leads to 14; not 7 (nothing wanted there) and not back to 1
    EXPECT_EQ(level.ErrandExits(2, open), (std::set<s32>{9, 10}));
    done.insert({10, 116});
    EXPECT_EQ(level.ErrandExits(2, open), (std::set<s32>{9}));
    // In 9 with its own done: on to 14, not back through the hub whose door it is for
    done.insert({9, 208});
    EXPECT_EQ(level.ErrandExits(2, open), (std::set<s32>{9}));
    EXPECT_EQ(level.ErrandExits(9, open), (std::set<s32>{14}));
    done.insert({14, 218});
    EXPECT_TRUE(level.ErrandExits(2, open).empty());
    EXPECT_TRUE(level.ErrandExits(9, open).empty());
    // From the path before the hub nothing is seen through it
    done.clear();
    EXPECT_TRUE(level.ErrandExits(1, open).empty());
    EXPECT_TRUE(level.ErrandExits(7, open).empty());
    // What is to be set where he is is not a reason to go out and come back in
    EXPECT_TRUE(level.ErrandExits(10, open).empty());
}

// ---- Mudanchee Vault 5's express wells on the switch that is always on ----

static NavFeature ExpressWell(s32 sw, s32 destPath, s32 onDestPath)
{
    NavFeature f = Feature(FeatureKind::eWellExpress, 100, 100, 124, 124);
    f.mSwitch = sw;
    f.mDestLevel = 6;
    f.mDestPath = destPath;
    f.mOnDestLevel = 6;
    f.mOnDestPath = onDestPath;
    return f;
}

TEST(BotLevel, AWellOnTheAlwaysOnSwitchLeadsOnlyWhereItsOnSideDoes)
{
    const NavFeature always = ExpressWell(1, 1, -1);
    PathSummary saving;
    GameView::SummaryExits(always, true, saving);
    EXPECT_TRUE(saving.mExits.empty());
    PathSummary other;
    GameView::SummaryExits(always, false, other);
    EXPECT_EQ(other.mExits, (std::vector<std::pair<s32, s32>>{{6, 1}}));
    // a switch of its own: both sides, and the want kept
    const NavFeature own = ExpressWell(100, 1, 7);
    PathSummary both;
    GameView::SummaryExits(own, true, both);
    EXPECT_EQ(both.mExits, (std::vector<std::pair<s32, s32>>{{6, 1}, {6, 7}}));
    ASSERT_EQ(both.mWants.size(), 1u);
    EXPECT_EQ(both.mWants[0].mSwitch, 100);
}

TEST(BotLevel, AWellsOffSideIsNoWayOutWithItsSwitchAlwaysOn)
{
    EXPECT_TRUE(NavGraph::WellLeadsOut(ExpressWell(0, 1, 7), false));
    EXPECT_FALSE(NavGraph::WellLeadsOut(ExpressWell(1, 1, 7), false));
    EXPECT_TRUE(NavGraph::WellLeadsOut(ExpressWell(100, 1, 7), false));
    EXPECT_FALSE(NavGraph::WellLeadsOut(ExpressWell(0, 1, 7), true));
    EXPECT_TRUE(NavGraph::WellLeadsOut(ExpressWell(1, 1, 7), true));
    EXPECT_TRUE(NavGraph::WellLeadsOut(ExpressWell(100, 1, 7), true));
    EXPECT_FALSE(NavGraph::WellLeadsOut(ExpressWell(100, 1, -1), true));
}

TEST(BotLevel, FromAPathOffTheHubAnotherPathsErrandIsNotAWayOut)
{
    // the hub 7 has a door to 9 that wants 110 (path 1 sets it) and 203 (path 5 sets it, done)
    const auto build = [](bool phantom)
    {
        std::vector<PathSummary> paths(4);
        paths[0].mPath = 7;
        paths[0].mExits = {{6, 1}, {6, 5}, {6, 9}, {13, 11}};
        paths[0].mWants = {{13, 11, 110}, {13, 11, 203}};
        paths[1].mPath = 1;
        paths[1].mExits = {{6, 7}};
        paths[1].mSets = {110};
        paths[2].mPath = 5;
        paths[2].mExits = {{6, 7}};
        if (phantom)
        {
            paths[2].mExits.push_back({6, 1});
        }
        paths[2].mSets = {203};
        paths[3].mPath = 9;
        paths[3].mExits = {{6, 7}};
        LevelGraph level;
        level.Build(6, paths);
        return level;
    };
    const auto open = [](s32 path, s32 sw)
    {
        return !(path == 5 && sw == 203);
    };
    EXPECT_TRUE(build(false).ErrandExits(5, open).empty());
    // the way a well that leads nowhere gave him: the errand to path 1, which nothing in path 5 leads to
    EXPECT_EQ(build(true).ErrandExits(5, open), (std::set<s32>{1}));
}

TEST(BotLevel, ADoorBackToALevelHeHasBeenInWantsNothing)
{
    std::vector<PathSummary> paths(2);
    paths[0].mPath = 2;
    paths[0].mExits = {{13, 11}, {6, 10}, {4, 3}};
    paths[0].mWants = {{4, 3, 50}};
    paths[1].mPath = 10;
    paths[1].mExits = {{6, 2}};
    paths[1].mSets = {50};
    LevelGraph level;
    level.Build(6, paths);
    EXPECT_EQ(level.Errands(10), (std::vector<s32>{50}));
    level.Build(6, paths, {4});
    EXPECT_TRUE(level.Errands(10).empty());
}

TEST(BotLevel, APathWithNoOtherWayStaysAsItWas)
{
    LevelGraph level = LobbyLevel();
    EXPECT_TRUE(level.Shut(2));
    EXPECT_TRUE(level.Shut(2));
    // From the junction the ways on are to 3 and 4: with them shut there is only the way back to the lobby, which
    // leads nowhere but here. Nothing changes.
    EXPECT_FALSE(level.Shut(9));
    EXPECT_EQ(level.Distance(9), 1);
    EXPECT_EQ(level.Distance(2), 2);
    // (3's own way out shut, it is two from the end: back through the junction to 4)
    EXPECT_TRUE(level.Shut(3));
    EXPECT_EQ(level.Distance(3), 2);
    // And one the level does not know is not shut
    EXPECT_FALSE(level.Shut(77));
}

// A lever ledge with a Slig spawner's floor under it on the same screen; that floor goes on through a gate (switch
// 20) and off its end down to a lower floor with a Slig on it. One Slig lock before the gate (it opens the gate),
// one on the lower floor.
static NavInput SligLockRoom()
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 100, 100, 0));
    in.mLines.push_back(Line(150, 200, 700, 200, 0));
    in.mLines.push_back(Line(600, 300, 1000, 300, 0));
    NavFeature gate = Feature(FeatureKind::eBarrier, 400, 180, 424, 204);
    gate.mSwitch = 20;
    gate.mStartClosed = true;
    in.mFeatures.push_back(gate);
    return in;
}

static World SligLockWorld()
{
    World world;
    Entity lever = MakeEntity(EntityKind::eLever, 1, 25, 80, 99, 104);
    lever.mSwitch = 7;
    lever.mOp = 2;
    world.mEntities.push_back(lever);
    Entity spawned = MakeEntity(EntityKind::eSlig, 2, 212, 180, 236, 204);
    spawned.mSwitch = 7;
    world.mEntities.push_back(spawned);
    Entity first = MakeEntity(EntityKind::eSligLock, 3, 300, 150, 350, 204);
    first.mSwitch = 20;
    world.mEntities.push_back(first);
    Entity second = MakeEntity(EntityKind::eSligLock, 4, 900, 250, 975, 304);
    second.mSwitch = 21;
    world.mEntities.push_back(second);
    Entity guard = MakeEntity(EntityKind::eSlig, 5, 800, 280, 824, 304);
    world.mEntities.push_back(guard);
    world.mLockCodes[3] = {5, 6, 8};
    world.mLockCodes[4] = {6, 5, 8};
    return world;
}

static const Goap::Action* SligLockAction(const Domain& d, u32 lock)
{
    for (const Goap::Action& a : d.mActions)
    {
        if (a.mName.find("Open SligLock#" + std::to_string(lock) + " ") == 0)
        {
            return &a;
        }
    }
    return nullptr;
}

static bool HasFact(const std::vector<Goap::Fact>& facts, u32 key, s32 value)
{
    return std::find(facts.begin(), facts.end(), Goap::Fact{key, value}) != facts.end();
}

TEST(BotSligLock, ASligsWayGoesAlongFloorsAndOffTheirEndsAndSaysWhichGatesItNeeds)
{
    NavGraph g;
    g.Build(SligLockRoom());
    const World world = SligLockWorld();
    const s32 start = Domain::SligNode(g, world.mEntities[1]);
    ASSERT_EQ(start, g.NodeAt(212, 200, false));
    const auto at = [&](std::size_t lock)
    {
        return [&g, &world, lock](s32 n)
        {
            return Domain::AtSligLock(g, world.mEntities[lock], n);
        };
    };
    // (a Slig the map puts in the air over a floor is not on that floor; one a spawner makes comes down to it)
    Entity boxed = MakeEntity(EntityKind::eSlig, 9, 212, 120, 236, 144);
    EXPECT_LT(Domain::SligNode(g, boxed), 0);
    boxed.mSwitch = 7;
    EXPECT_EQ(Domain::SligNode(g, boxed), start);
    // To the first lock: along its floor, nothing shut on the way
    std::vector<Goap::Fact> gates;
    const std::vector<s32> near = Domain::SligWay(g, start, at(2), &gates, nullptr);
    ASSERT_FALSE(near.empty());
    EXPECT_TRUE(gates.empty());
    EXPECT_TRUE(Domain::AtSligLock(g, world.mEntities[2], g.Edges()[near.back()].mTo));
    // To the second: through the gate and off the end of the floor
    const std::vector<s32> far = Domain::SligWay(g, start, at(3), &gates, nullptr);
    ASSERT_FALSE(far.empty());
    ASSERT_EQ(gates.size(), 1u);
    EXPECT_TRUE(HasFact(gates, Key::Switch(20), 1));
    bool drops = false;
    for (s32 idx : far)
    {
        drops = drops || g.Edges()[idx].mKind == EdgeKind::eFall;
    }
    EXPECT_TRUE(drops);
    // And none back up: it can't climb
    const s32 below = g.NodeAt(812, 300, false);
    ASSERT_GE(below, 0);
    EXPECT_TRUE(Domain::SligWay(g, below, at(2), &gates, nullptr).empty());
    // (where it is already there, there is no way to go)
    EXPECT_TRUE(Domain::SligWay(g, g.NodeAt(312, 200, false), at(2), nullptr, nullptr).empty());
}

TEST(BotSligLock, AsThingsStandOnlyAnOpenGateIsGoneThrough)
{
    NavGraph g;
    g.Build(SligLockRoom());
    World world = SligLockWorld();
    const s32 start = Domain::SligNode(g, world.mEntities[1]);
    const auto second = [&](s32 n)
    {
        return Domain::AtSligLock(g, world.mEntities[3], n);
    };
    EXPECT_TRUE(Domain::SligWay(g, start, second, nullptr, &world).empty());
    world.mSwitches[20] = 1;
    EXPECT_FALSE(Domain::SligWay(g, start, second, nullptr, &world).empty());
}

TEST(BotSligLock, ALockIsOpenedWithTheSligItsLeverCalls)
{
    NavGraph g;
    g.Build(SligLockRoom());
    World world = SligLockWorld();
    const s32 abe = g.NodeAt(12, 100, false);
    const Domain d = Domain::Build(g, world, abe, nullptr);
    const Goap::Action* first = SligLockAction(d, 3);
    const Goap::Action* second = SligLockAction(d, 4);
    ASSERT_NE(first, nullptr) << d.Text();
    ASSERT_NE(second, nullptr) << d.Text();
    EXPECT_EQ(d.mSteps[first->mTag].mKind, StepKind::eSligLock);
    EXPECT_EQ(d.mSteps[first->mTag].mEntity, 3u);
    EXPECT_EQ(d.mSteps[first->mTag].mOther, 2u);
    EXPECT_EQ(d.mSteps[first->mTag].mEdge, 1);
    // The first gives its switch and wants nothing but Abe by the lever
    EXPECT_TRUE(HasFact(first->mEffects, Key::Switch(20), 1));
    EXPECT_EQ(first->mPre.size(), 1u);
    EXPECT_FALSE(HasFact(first->mEffects, Key::Mud(5), 2));
    // The second wants the gate on the Slig's way open, and the Slig it walks into is shot
    EXPECT_TRUE(HasFact(second->mPre, Key::Switch(20), 1));
    EXPECT_TRUE(HasFact(second->mEffects, Key::Switch(21), 1));
    EXPECT_TRUE(HasFact(second->mEffects, Key::Mud(5), 2));

    // One that is open already is not opened again
    world.mSwitches[20] = 1;
    EXPECT_EQ(SligLockAction(Domain::Build(g, world, abe, nullptr), 3), nullptr);
    world.mSwitches[20] = 0;
    // With an orb on the lever's screen there is no chant, so no Slig to take over
    World watched = world;
    watched.mEntities.push_back(MakeEntity(EntityKind::eSecurityOrb, 6, 300, 20, 324, 44));
    EXPECT_EQ(SligLockAction(Domain::Build(g, watched, abe, nullptr), 3), nullptr);
    // (an orb on another screen is nothing to it)
    watched.mEntities.back() = MakeEntity(EntityKind::eSecurityOrb, 6, 800, 20, 824, 44);
    EXPECT_NE(SligLockAction(Domain::Build(g, watched, abe, nullptr), 3), nullptr);
    // And a lock whose code is not known is left alone
    World unknown = world;
    unknown.mLockCodes.erase(3);
    EXPECT_EQ(SligLockAction(Domain::Build(g, unknown, abe, nullptr), 3), nullptr);
}

// AO, saving them, RuptureFarms' return, Zulag 3: "possess the second Slig and head off to the right ... go to the voice
// print machine", two screens off. A Slig the map puts there is walked to a lock as far as its way goes, not only from
// the screen next to it (AE keeps its reach of one screen).
TEST(BotSligLock, AnAoSligIsWalkedToALockSeveralScreensOff)
{
    NavInput in;
    in.mIsAe = false;
    in.mLines.push_back(Line(0, 300, 3000, 300, 0));
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 1, 300, 280, 324, 304));
    Entity lock = MakeEntity(EntityKind::eSligLock, 2, 2500, 250, 2575, 304);
    lock.mSwitch = 20;
    world.mEntities.push_back(lock);
    world.mLockCodes[2] = {5, 6, 8};
    NavGraph ao;
    ao.Build(in);
    const s32 abe = ao.NodeAt(600, 300, false);
    ASSERT_GE(abe, 0);
    const Domain d = Domain::Build(ao, world, abe, nullptr);
    const Goap::Action* open = SligLockAction(d, 2);
    ASSERT_NE(open, nullptr) << d.Text();
    EXPECT_NE(open->mName.find("with Slig#1 taken over from"), std::string::npos) << open->mName;
    EXPECT_TRUE(HasFact(open->mEffects, Key::Switch(20), 1));
    // (with the Slig alive: not after a plan has had it shot)
    EXPECT_TRUE(HasFact(open->mPre, Key::Mud(1), 0));

    in.mIsAe = true;
    NavGraph ae;
    ae.Build(in);
    EXPECT_EQ(SligLockAction(Domain::Build(ae, world, ae.NodeAt(600, 300, false), nullptr), 2), nullptr);
}

// AO, saving them, Zulag 3's path 9: "you can do anything BUT kill this Slig. A team of Commando Sligs is hiding in the
// ceiling". A Slig that doesn't shoot a Slig taken over, on the screen of a claw whose alarm lets Sligs out, is walked
// past, not met and shot: a shot there sets the alarm off.
TEST(BotSligLock, AnAoSligUnderAnAlarmClawIsWalkedPastNotShot)
{
    NavInput in;
    in.mIsAe = false;
    in.mLines.push_back(Line(0, 300, 3000, 300, 0));
    NavGraph ao;
    ao.Build(in);
    relive::Path_SecurityClaw claw;
    claw.mAlarmSwitchId = 90;
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eSecurityOrb, 1, 1150, 270, 1174, 294));
    world.mTlvs.push_back(&claw);
    Entity commando = MakeEntity(EntityKind::eSlig, 2, 1160, 262, 1184, 286);
    commando.mSwitch = 90;
    world.mEntities.push_back(commando);
    world.mTlvs.push_back(nullptr);
    // (on a cell of the floor, under the claw's screen)
    s32 gx = -1000;
    for (const NavNode& n : ao.Nodes())
    {
        gx = std::abs(n.mX - 1200) < std::abs(gx - 1200) ? n.mX : gx;
    }
    ASSERT_EQ(ao.CameraOf(gx, 295), ao.CameraOf(1150, 270));
    Entity guard = MakeEntity(EntityKind::eSlig, 3, gx - 12, 280, gx + 12, 300);
    world.mEntities.push_back(guard);
    world.mTlvs.push_back(nullptr);
    const s32 from = ao.NodeAt(300, 300, false);
    ASSERT_GE(from, 0);
    const Entity& g = world.mEntities[2];
    EXPECT_TRUE(Domain::WalkedPast(ao, world, g, g.CentreX(), g.mY2));
    EXPECT_TRUE(Domain::SligsMet(ao, world, from, {}, 0).empty());

    // One that shoots a Slig taken over is met (and shot)
    world.mEntities[2].mInputs[Domain::kSligShootsPossessed] = 1;
    EXPECT_EQ(Domain::SligsMet(ao, world, from, {}, 0), std::vector<u32>{3});
    world.mEntities[2].mInputs[Domain::kSligShootsPossessed] = 0;
    // and so is one off the claw's screen
    EXPECT_FALSE(Domain::WalkedPast(ao, world, g, 2500, g.mY2));
    // or under a claw whose alarm lets nobody out
    World quiet = world;
    quiet.mEntities[1].mGone = true;
    EXPECT_EQ(Domain::SligsMet(ao, quiet, from, {}, 0), std::vector<u32>{3});
    // (AE as it was)
    in.mIsAe = true;
    NavGraph ae;
    ae.Build(in);
    EXPECT_FALSE(Domain::WalkedPast(ae, world, g, g.CentreX(), g.mY2));
}

// AO, saving them, Zulag 3's path 9: "go to the voice print machine and once again say "hi" and repeat the VPIC to turn off
// the energy field. Call the Slog and lead him back to the left where you can NOW have the Slog attack the Slig. Lead the
// Slog back to the right and kill him. Do NOT fire in the Commando room!" A Slig it mustn't shoot (under a claw whose alarm
// lets Sligs out) has a Slog set on it by the Slig taken over, a Slog shut away behind a Slig lock's electric wall: the
// lock's code said with that Slig first. No wall between the two Sligs, and none needed.
TEST(BotSligLock, AnAoSlogIsLetOutByASligLockAndSetOnASligUnderAnAlarmClaw)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mSligsPullLevers = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(0, 315, 3000, 315, 0));
    in.mLines.push_back(Line(100, 200, 600, 200, 0));
    NavFeature wall = Feature(FeatureKind::eBarrier, 2466, 245, 2490, 312);
    wall.mSwitch = 20;
    wall.mStartClosed = true;
    wall.mBeam = true;
    in.mFeatures.push_back(wall);
    // (AO's cells are only in 240..615 of each 1024 of a camera: the lock of 2338 and the wall of 2478 as the map has them)
    NavGraph g;
    g.Build(in);
    relive::Path_SecurityClaw claw;
    claw.mAlarmSwitchId = 90;
    // (each entity's TLV: Domain looks at some of them)
    relive::Path_TLV none;
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 1, 388, 291, 412, 315));
    world.mTlvs.push_back(&none);
    world.mEntities.push_back(MakeEntity(EntityKind::eSecurityOrb, 6, 1150, 170, 1174, 194));
    world.mTlvs.push_back(&claw);
    Entity commando = MakeEntity(EntityKind::eSlig, 2, 1160, 162, 1184, 186);
    commando.mSwitch = 90;
    world.mEntities.push_back(commando);
    world.mTlvs.push_back(&none);
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 3, 1388, 291, 1412, 315));
    world.mTlvs.push_back(&none);
    Entity lock = MakeEntity(EntityKind::eSligLock, 4, 2300, 260, 2375, 315);
    lock.mSwitch = 20;
    world.mEntities.push_back(lock);
    world.mTlvs.push_back(&none);
    world.mLockCodes[4] = {5, 6, 8};
    world.mAoSlogsAsleep.push_back(MakeEntity(EntityKind::eSlog, 5, 2588, 295, 2612, 315));
    ASSERT_TRUE(Domain::OnAlarmCam(g, world, 1400, 315));
    ASSERT_FALSE(Domain::OnAlarmCam(g, world, 2340, 315));
    const auto setAction = [](const Domain& d) -> const Goap::Action*
    {
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.rfind("Take over Slig#1 ", 0) == 0 && a.mName.find(" and set Slog#5 on Slig#3") != std::string::npos)
            {
                return &a;
            }
        }
        return nullptr;
    };
    const Domain d = Domain::Build(g, world, g.NodeAt(300, 200, false), nullptr, false, true);
    const Goap::Action* set = setAction(d);
    ASSERT_NE(set, nullptr) << d.Text();
    EXPECT_NE(set->mName.find(", open SligLock#4 with it"), std::string::npos) << set->mName;
    EXPECT_EQ(d.mSteps[set->mTag].mLockFirst, 5u);
    EXPECT_EQ(d.mSteps[set->mTag].mSetSlog, 6u);
    EXPECT_TRUE(HasFact(set->mEffects, Key::Switch(20), 1));
    EXPECT_TRUE(HasFact(set->mEffects, Key::Mud(3), 2));
    // (the claw gone: no alarm, and the Slig there is shot, not set on)
    World quiet = world;
    quiet.mEntities[1].mGone = true;
    EXPECT_FALSE(Domain::OnAlarmCam(g, quiet, 1400, 315));
    EXPECT_EQ(setAction(Domain::Build(g, quiet, g.NodeAt(300, 200, false), nullptr, false, true)), nullptr);
    // (the lock open already: the Slog set on it with no lock first)
    World open = world;
    open.mSwitches[20] = 1;
    const Domain od = Domain::Build(g, open, g.NodeAt(300, 200, false), nullptr, false, true);
    const Goap::Action* plain = setAction(od);
    ASSERT_NE(plain, nullptr) << od.Text();
    EXPECT_EQ(od.mSteps[plain->mTag].mLockFirst, 0u);
    // (two on the screen taken over on: the first shot by the second, and the second sets the Slog on it)
    World pair = world;
    pair.mEntities.push_back(MakeEntity(EntityKind::eSlig, 7, 488, 291, 512, 315));
    pair.mTlvs.push_back(&none);
    const Domain pd = Domain::Build(g, pair, g.NodeAt(300, 200, false), nullptr, false, true);
    const Goap::Action* second = setAction(pd);
    ASSERT_NE(second, nullptr) << pd.Text();
    EXPECT_NE(second->mName.find(" for Slig#7 to shoot, then that one, from "), std::string::npos) << second->mName;
    EXPECT_EQ(pd.mSteps[second->mTag].mPair, 8u);
    EXPECT_EQ(pd.mSteps[second->mTag].mLockFirst, 5u);
    EXPECT_TRUE(HasFact(second->mEffects, Key::Mud(7), 2));
}

// AO: a blast on the screen of a claw whose alarm lets out Sligs sets the alarm off (AirExplosion broadcasts kEventShooting,
// which the claw answers before the blast gets it). Such a claw is not burst with a grenade, and a grenade at a Slig there is
// dear. The Rupture Farms return's path 9: the claw of 1348 burst to stock up, and the three Sligs of its alarm shot him.
TEST(BotGrenade, AnAoBlastOnTheScreenOfAClawWithAnAlarmIsNotPlanned)
{
    NavInput in;
    in.mIsAe = false;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(0, 315, 3000, 315, 0));
    NavGraph g;
    g.Build(in);
    relive::Path_SecurityClaw claw;
    claw.mAlarmSwitchId = 90;
    relive::Path_TLV none;
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eSecurityOrb, 6, 1150, 170, 1174, 194));
    world.mTlvs.push_back(&claw);
    Entity commando = MakeEntity(EntityKind::eSlig, 2, 1160, 162, 1184, 186);
    commando.mSwitch = 90;
    world.mEntities.push_back(commando);
    world.mTlvs.push_back(&none);
    // (a blast at the claw, or anywhere on its screen)
    EXPECT_TRUE(Domain::OnAlarmCam(g, world, 1162, 194));
    EXPECT_TRUE(Domain::OnAlarmCam(g, world, 1600, 315));
    // (not on the next screen)
    EXPECT_FALSE(Domain::OnAlarmCam(g, world, 2300, 315));
    // (an alarm that lets nothing out, or a claw that is gone, sets nothing off)
    World empty = world;
    empty.mEntities[1].mSwitch = 0;
    EXPECT_FALSE(Domain::OnAlarmCam(g, empty, 1162, 194));
    World gone = world;
    gone.mEntities[0].mGone = true;
    EXPECT_FALSE(Domain::OnAlarmCam(g, gone, 1162, 194));
    // (AE has no such claw)
    NavInput ae = in;
    ae.mIsAe = true;
    NavGraph gae;
    gae.Build(ae);
    EXPECT_FALSE(Domain::OnAlarmCam(gae, world, 1162, 194));
}

// Saving them: a grenade throw is no good while its blast gets a Mudokon still to be saved. The blast is the box the game's
// AirExplosion deals its last damage over: 60 either side of where it goes off, 60 up and 30 down at full scale, half that at
// half scale, and in AO widened by 656 past a screen's edge. Both games.
TEST(BotGrenade, AThrowWhoseBlastGetsAMudokonToBeSavedIsNoGood)
{
    NavInput ao;
    ao.mIsAe = false;
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 5004, 3625, 730, 3649, 754));
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 5000, 3525, 704, 3549, 754));
    Domain::GrenadeTarget target;
    target.mSlig = 5004;
    target.mFloorY = 754;
    Domain::GrenadeShot shot;
    shot.mX = 2663;
    shot.mY = 756;
    shot.mOffScreen = true;
    // (the Rupture Farms return's path 9: off at 3642, the Mudokon at 3537 is 105 away, out of it)
    shot.mLandX = 3642;
    EXPECT_FALSE(Domain::GrenadeGetsMud(ao, world, target, shot, false));
    // (in it: 60 either side)
    shot.mLandX = 3590;
    EXPECT_TRUE(Domain::GrenadeGetsMud(ao, world, target, shot, false));
    // (another scale, or saved already, is nothing to it; at half scale the blast is half as wide)
    EXPECT_FALSE(Domain::GrenadeGetsMud(ao, world, target, shot, true));
    world.mEntities[1].mGone = true;
    EXPECT_FALSE(Domain::GrenadeGetsMud(ao, world, target, shot, false));
    world.mEntities[1].mGone = false;
    // (on a floor above, out of its reach)
    world.mEntities[1] = MakeEntity(EntityKind::eMudokon, 5000, 3525, 584, 3549, 634);
    EXPECT_FALSE(Domain::GrenadeGetsMud(ao, world, target, shot, false));
    // (AO: a blast by a screen's right edge reaches 656 further, as the game's does; AE's does not)
    shot.mLandX = 2620;
    world.mEntities[1] = MakeEntity(EntityKind::eMudokon, 5000, 3300, 704, 3324, 754);
    EXPECT_TRUE(Domain::GrenadeGetsMud(ao, world, target, shot, false));
    NavInput ae = ao;
    ae.mIsAe = true;
    EXPECT_FALSE(Domain::GrenadeGetsMud(ae, world, target, shot, false));
    shot.mLandX = 3290;
    EXPECT_TRUE(Domain::GrenadeGetsMud(ae, world, target, shot, false));
}

// Zulag 3's path 9: the lock of 2375..2476 shuts the electric wall of 2478 itself. The Slig said Hi at 2438, facing the
// wall, and its speaking stance reached the beam: not a cell to say the code from.
TEST(BotSligLock, TheCodeIsNotSaidByAnElectricWall)
{
    NavInput in;
    in.mIsAe = false;
    in.mLines.push_back(Line(0, 300, 1000, 300, 0));
    NavFeature wall = Feature(FeatureKind::eBarrier, 578, 260, 602, 304);
    wall.mSwitch = 20;
    wall.mStartClosed = true;
    wall.mBeam = true;
    in.mFeatures.push_back(wall);
    NavGraph g;
    g.Build(in);
    const Entity lock = MakeEntity(EntityKind::eSligLock, 1, 475, 250, 576, 304);
    const s32 far = g.NodeAt(525, 300, false);
    const s32 near = g.NodeAt(550, 300, false);
    ASSERT_GE(far, 0);
    ASSERT_GE(near, 0);
    EXPECT_TRUE(Domain::AtSligLock(g, lock, far));
    EXPECT_FALSE(Domain::AtSligLock(g, lock, near));
    // And walked there it is stopped in single steps, not let go to come on into the beam (going away from it, it is)
    EXPECT_TRUE(SligLockTask::BeamAhead(g, 525, 300, false, false));
    EXPECT_FALSE(SligLockTask::BeamAhead(g, 525, 300, false, true));
    EXPECT_FALSE(SligLockTask::BeamAhead(g, 300, 300, false, false));
    // (a barrier that is no beam is nothing to it)
    in.mFeatures[0].mBeam = false;
    NavGraph plain;
    plain.Build(in);
    EXPECT_TRUE(Domain::AtSligLock(plain, lock, plain.NodeAt(550, 300, false)));
}

TEST(BotSligLock, TheSligSaysHiOnceAndThenTheCodeAPartAtATime)
{
    const std::vector<s32> code{5, 6, 8};
    bool hi = false;
    s32 said = 0;
    // Idle, and while the lock says its own Hi: nothing
    EXPECT_EQ(SligLockTask::Say(0, code, true, hi, said), 0u);
    // It waits for Hi: once, when the Slig can speak
    EXPECT_EQ(SligLockTask::Say(1, code, false, hi, said), 0u);
    EXPECT_EQ(SligLockTask::Say(1, code, true, hi, said), static_cast<u32>(Btn::eSpeak1));
    EXPECT_EQ(SligLockTask::Say(1, code, true, hi, said), 0u);
    // It says its code: nothing
    EXPECT_EQ(SligLockTask::Say(2, code, true, hi, said), 0u);
    // It listens: the code, a part each time the Slig stands again
    EXPECT_EQ(SligLockTask::Say(3, code, true, hi, said), static_cast<u32>(Btn::eSpeak5));
    EXPECT_EQ(SligLockTask::Say(3, code, false, hi, said), 0u);
    EXPECT_EQ(SligLockTask::Say(3, code, true, hi, said), static_cast<u32>(Btn::eSpeak6));
    EXPECT_EQ(SligLockTask::Say(3, code, true, hi, said), static_cast<u32>(Btn::eSpeak8));
    EXPECT_EQ(SligLockTask::Say(3, code, true, hi, said), 0u);
    // It said no: the next time round starts with Hi again and the whole code
    EXPECT_EQ(SligLockTask::Say(5, code, true, hi, said), 0u);
    EXPECT_EQ(SligLockTask::Say(1, code, true, hi, said), static_cast<u32>(Btn::eSpeak1));
    EXPECT_EQ(SligLockTask::Say(3, code, true, hi, said), static_cast<u32>(Btn::eSpeak5));
}

TEST(BotSligLock, ItDropsOntoAFloorOnlyBehindSligsThatWalkAway)
{
    NavGraph g;
    g.Build(SligLockRoom());
    World world;
    // Down to 712,300 going right, with nobody there
    EXPECT_TRUE(SligLockTask::DropClear(g, world, 712, 300, false, false));
    SligAt slig;
    slig.mX = 900;
    slig.mY = 300;
    slig.mMotion = SligLockTask::kSligWalking;
    world.mSligs.push_back(slig);
    // One ahead that walks away: yes
    EXPECT_TRUE(SligLockTask::DropClear(g, world, 800, 300, false, false));
    // One that faces the place: no
    world.mSligs[0].mFacingLeft = true;
    EXPECT_FALSE(SligLockTask::DropClear(g, world, 800, 300, false, false));
    // One that faces away but stands (the end of its beat: it turns next): no
    world.mSligs[0].mFacingLeft = false;
    world.mSligs[0].mMotion = 0;
    EXPECT_FALSE(SligLockTask::DropClear(g, world, 800, 300, false, false));
    // One behind where it lands, or right next to it: no
    world.mSligs[0].mMotion = SligLockTask::kSligWalking;
    world.mSligs[0].mX = 770;
    EXPECT_FALSE(SligLockTask::DropClear(g, world, 800, 300, false, false));
    world.mSligs[0].mX = 840;
    EXPECT_FALSE(SligLockTask::DropClear(g, world, 800, 300, false, false));
    // One on the next screen sees nothing of it, whichever way it faces
    world.mSligs[0].mX = 900;
    world.mSligs[0].mFacingLeft = true;
    EXPECT_TRUE(SligLockTask::DropClear(g, world, 712, 300, false, false));
    // Nor does one on another floor, or one that is asleep
    world.mSligs[0].mX = 730;
    world.mSligs[0].mY = 200;
    EXPECT_TRUE(SligLockTask::DropClear(g, world, 712, 300, false, false));
    world.mSligs[0].mY = 300;
    world.mSligs[0].mAsleep = true;
    EXPECT_TRUE(SligLockTask::DropClear(g, world, 712, 300, false, false));
}

// A ledge over the end of a floor a Slig walks, all on one screen. shadow: with an invisible zone on that floor.
static NavInput WatchedFloor(bool shadow)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 100, 100, 0));
    in.mLines.push_back(Line(0, 200, 370, 200, 0));
    if (shadow)
    {
        in.mFeatures.push_back(Feature(FeatureKind::eInvisibleZone, 150, 60, 250, 204));
    }
    return in;
}

static World WatchedWorld(bool lock)
{
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 1, 250, 180, 274, 204));
    if (lock)
    {
        Entity ghost = MakeEntity(EntityKind::eSlapLock, 2, 25, 80, 49, 104);
        ghost.mInputs[0] = 95;
        world.mEntities.push_back(ghost);
    }
    return world;
}

TEST(BotSligWatch, AFloorASligWatchesWithNoShadowOnItIsAPlaceToBeOnlyUnseen)
{
    NavGraph g;
    g.Build(WatchedFloor(false));
    World world = WatchedWorld(true);
    std::vector<u32> watchers;
    EXPECT_TRUE(Domain::SligWatched(g, world, 112, 200, false, &watchers));
    ASSERT_EQ(watchers.size(), 1u);
    EXPECT_EQ(watchers[0], 1u);
    // Not the ledge over it: another floor
    EXPECT_FALSE(Domain::SligWatched(g, world, 62, 100, false));
    // Not in a path where the power to go unseen is not to be had: there it is crossed behind the Slig's back
    EXPECT_FALSE(Domain::SligWatched(g, WatchedWorld(false), 112, 200, false));
    // (in hand counts as to be had)
    World charged = WatchedWorld(false);
    charged.mInvisCharge = true;
    EXPECT_TRUE(Domain::SligWatched(g, charged, 112, 200, false));
    // Not with the Slig dead, asleep, or one a spawner has not made
    world.mEntities[0].mGone = true;
    EXPECT_FALSE(Domain::SligWatched(g, world, 112, 200, false));
    world.mEntities[0].mGone = false;
    world.mEntities[0].mState = 1;
    EXPECT_FALSE(Domain::SligWatched(g, world, 112, 200, false));
    world.mEntities[0].mState = 0;
    world.mEntities[0].mSwitch = 9;
    EXPECT_FALSE(Domain::SligWatched(g, world, 112, 200, false));
    // (nor with its switch on: one a spawner makes counts when it is seen on the floor, and then as one
    // that is not the map's)
    world.mSwitches[9] = 1;
    EXPECT_FALSE(Domain::SligWatched(g, world, 112, 200, false));
    SligAt made;
    made.mX = 262;
    made.mY = 200;
    world.mSligs.push_back(made);
    bool anon = false;
    watchers.clear();
    EXPECT_TRUE(Domain::SligWatched(g, world, 112, 200, false, &watchers, &anon));
    EXPECT_TRUE(anon);
    EXPECT_TRUE(watchers.empty());
    world.mSligs[0].mAsleep = true;
    EXPECT_FALSE(Domain::SligWatched(g, world, 112, 200, false));
    // Not with a shadow on that floor on that screen: the way there is from shadow to shadow
    NavGraph shaded;
    shaded.Build(WatchedFloor(true));
    EXPECT_FALSE(Domain::SligWatched(shaded, WatchedWorld(true), 112, 200, false));
    // And a Slig on the next screen does not see him
    World next = WatchedWorld(true);
    next.mEntities[0] = MakeEntity(EntityKind::eSlig, 1, 400, 180, 424, 204);
    NavInput wide = WatchedFloor(false);
    wide.mLines[1] = Line(0, 200, 700, 200, 0);
    NavGraph two;
    two.Build(wide);
    EXPECT_FALSE(Domain::SligWatched(two, next, 112, 200, false));
    EXPECT_TRUE(Domain::SligWatched(two, next, 387, 200, false));
}

TEST(BotSligWatch, TheWayOntoSuchAFloorIsPlannedUnseenOrWithItsSligsDead)
{
    NavGraph g;
    g.Build(WatchedFloor(false));
    const s32 abe = g.NodeAt(12, 100, false);
    const auto crossings = [&](const World& world, s32& unseen, s32& dead, s32& plain)
    {
        unseen = 0;
        dead = 0;
        plain = 0;
        const Domain d = Domain::Build(g, world, abe, nullptr);
        for (const Goap::Action& a : d.mActions)
        {
            if (d.mSteps[a.mTag].mKind != StepKind::eCross || g.Nodes()[g.Edges()[d.mSteps[a.mTag].mEdge].mTo].mY != 200)
            {
                continue;
            }
            if (NeedsUnseen(a))
            {
                unseen++;
            }
            else if (HasFact(a.mPre, Key::Mud(1), 2))
            {
                dead++;
            }
            else
            {
                plain++;
            }
        }
    };
    s32 unseen = 0;
    s32 dead = 0;
    s32 plain = 0;
    crossings(WatchedWorld(true), unseen, dead, plain);
    EXPECT_GE(unseen, 1);
    EXPECT_EQ(dead, unseen);
    EXPECT_EQ(plain, 0);
    // With no power to be had it is a crossing like any other
    crossings(WatchedWorld(false), unseen, dead, plain);
    EXPECT_EQ(unseen, 0);
    EXPECT_EQ(dead, 0);
    EXPECT_GE(plain, 1);
}

TEST(BotNav, AHopCatchesALedgeHighOverHisFloorWithFloorStillUnderHim)
{
    // Feeco's path 3: from 787,1500 up to the ledge at 837,1420, two cells off. From the last cell of the floor,
    // one cell off, he goes by under it.
    NavInput in;
    in.mLines.push_back(Line(0, 100, 75, 100, 0));
    in.mLines.push_back(Line(75, 20, 150, 20, 0));
    NavFeature ledge = Feature(FeatureKind::eEdge, 75, 20, 99, 44);
    ledge.mA = 1;
    ledge.mDir = 1;
    in.mFeatures.push_back(ledge);
    NavGraph g;
    g.Build(in);
    const s32 top = g.NodeAt(87, 20, false);
    ASSERT_GE(top, 0);
    EXPECT_TRUE(HasEdge(g, g.NodeAt(37, 100, false), top, EdgeKind::eHop)) << g.Text();
    EXPECT_TRUE(HasEdge(g, g.NodeAt(12, 100, false), top, EdgeKind::eHop)) << g.Text();
    EXPECT_FALSE(HasEdge(g, g.NodeAt(62, 100, false), top, EdgeKind::eHop)) << g.Text();

    // A ledge only a little over his floor is not caught that way: he lands on his own floor first
    in.mLines[1] = Line(75, 60, 150, 60, 0);
    in.mFeatures[0] = Feature(FeatureKind::eEdge, 75, 60, 99, 84);
    in.mFeatures[0].mA = 1;
    in.mFeatures[0].mDir = 1;
    NavGraph low;
    low.Build(in);
    const s32 lowTop = low.NodeAt(87, 60, false);
    ASSERT_GE(lowTop, 0);
    EXPECT_FALSE(HasEdge(low, low.NodeAt(37, 100, false), lowTop, EdgeKind::eHop)) << low.Text();
}

// A Slig that walks a beat: stands `pauseLeft` frames at its left end facing left, turns for 12 (blind), walks
// right a pixel a frame, stands `pauseRight` at the right end, turns, walks back
static SligCycle::Seen BeatAt(s32 frame, s32 minX, s32 maxX, s32 pauseLeft, s32 pauseRight, s32 phase)
{
    const s32 walk = maxX - minX;
    const s32 period = pauseLeft + 12 + walk + pauseRight + 12 + walk;
    s32 t = (frame + phase) % period;
    SligCycle::Seen s;
    if (t < pauseLeft)
    {
        s.mX = minX;
        s.mFacingLeft = true;
        return s;
    }
    t -= pauseLeft;
    if (t < 12)
    {
        s.mX = minX;
        s.mFacingLeft = t < 6;
        s.mBlind = true;
        return s;
    }
    t -= 12;
    if (t < walk)
    {
        s.mX = minX + t;
        return s;
    }
    t -= walk;
    if (t < pauseRight)
    {
        s.mX = maxX;
        return s;
    }
    t -= pauseRight;
    if (t < 12)
    {
        s.mX = maxX;
        s.mFacingLeft = t >= 6;
        s.mBlind = true;
        return s;
    }
    t -= 12;
    s.mX = maxX - t;
    s.mFacingLeft = true;
    return s;
}

TEST(BotSligCycle, ASligOnABeatIsKnownOnceItHasComeRoundAndThenToldAhead)
{
    SligCycle cycle;
    // Two out of step, the same period: 30 + 12 + 80 + 20 + 12 + 80 = 234
    const auto at = [](s32 frame)
    {
        return std::vector<SligCycle::Seen>{BeatAt(frame, 500, 580, 30, 20, 0), BeatAt(frame, 520, 600, 20, 30, 70)};
    };
    s32 knownAt = -1;
    for (s32 f = 1; f <= 500; f++)
    {
        cycle.Observe(static_cast<u32>(f), 7, at(f));
        if (cycle.Known() && knownAt < 0)
        {
            knownAt = f;
        }
    }
    // Once each has been seen to go round twice
    EXPECT_EQ(knownAt, 2 * 234);
    EXPECT_EQ(cycle.Period(0), 234);
    EXPECT_EQ(cycle.Period(1), 234);
    for (s32 ahead = 0; ahead < 600; ahead += 7)
    {
        EXPECT_TRUE(cycle.Ahead(0, ahead) == at(500 + ahead)[0]) << ahead;
        EXPECT_TRUE(cycle.Ahead(1, ahead) == at(500 + ahead)[1]) << ahead;
    }
    // One that stands still the whole time tells nothing
    SligCycle still;
    for (s32 f = 1; f <= 500; f++)
    {
        still.Observe(static_cast<u32>(f), 7, {SligCycle::Seen{}});
    }
    EXPECT_FALSE(still.Known());
    // Put off its beat, it has to be watched round again; a frame missed or another screen and all of it is
    SligCycle::Seen off = at(501)[0];
    off.mX += 3;
    cycle.Observe(501, 7, {off, at(501)[1]});
    EXPECT_FALSE(cycle.Known());
    EXPECT_EQ(cycle.Period(1), 234);
    // (and not by the first stretch that looks the same: the whole period has to)
    for (s32 f = 502; f < 501 + 2 * 234; f++)
    {
        cycle.Observe(static_cast<u32>(f), 7, at(f));
        EXPECT_FALSE(cycle.Known()) << f;
    }
    cycle.Observe(501 + 2 * 234, 7, at(501 + 2 * 234));
    EXPECT_TRUE(cycle.Known());
    cycle.Observe(503 + 2 * 234, 7, at(503));
    EXPECT_EQ(cycle.Watched(), 1);
    cycle.Observe(504 + 2 * 234, 8, at(504));
    EXPECT_EQ(cycle.Watched(), 1);
}

// Cells 25 apart from 625 down to 475: cover at both ends, the open between
static std::vector<SligCycle::Cell> OpenBetweenCovers()
{
    std::vector<SligCycle::Cell> cells;
    for (s32 x = 625; x >= 475; x -= 25)
    {
        cells.push_back({x, x == 625 || x == 475});
    }
    return cells;
}

// Plays a crossing out a move at a time against what the Sligs really do (`at`), asking again after each roll as
// the task does. Gives how many of them saw him, or -1 if he never got there.
static s32 PlayCrossing(const std::function<std::vector<SligCycle::Seen>(s32)>& at, s32 from, std::vector<s32>* stops = nullptr)
{
    SligCycle cycle;
    for (s32 f = 1; f <= from; f++)
    {
        cycle.Observe(static_cast<u32>(f), 1, at(f));
    }
    std::vector<SligCycle::Cell> cells = OpenBetweenCovers();
    const auto covered = [](s32 x, bool)
    {
        return x >= 625 || x <= 475;
    };
    u32 seen = 0;
    s32 frame = from;
    const auto step = [&](s32 x, bool cover)
    {
        frame++;
        const std::vector<SligCycle::Seen> now = at(frame);
        cycle.Observe(static_cast<u32>(frame), 1, now);
        for (std::size_t i = 0; i < now.size() && !cover; i++)
        {
            if (!now[i].mBlind && (now[i].mFacingLeft ? x <= now[i].mX : x >= now[i].mX))
            {
                seen |= 1u << i;
            }
        }
    };
    for (s32 tries = 0; tries < 20 && cells.size() > 1; tries++)
    {
        const SligCycle::Move move = cycle.Cross(cells, covered);
        for (s32 f = 0; f < move.mDelay; f++)
        {
            step(cells[0].mX, cells[0].mCover);
        }
        step(cells[0].mX, cells[0].mCover);
        for (s32 x = cells[0].mX - 6; x > cells[move.mTo].mX; x -= 6)
        {
            step(x, covered(x, true));
        }
        for (s32 f = 0; f <= SligCycle::kRollEnd; f++)
        {
            step(cells[move.mTo].mX, cells[move.mTo].mCover);
        }
        if (stops)
        {
            stops->push_back(cells[move.mTo].mX);
        }
        cells.erase(cells.begin(), cells.begin() + move.mTo);
    }
    return cells.size() == 1 ? static_cast<s32>(seen == 0 ? 0 : (seen & 1) + ((seen >> 1) & 1) + ((seen >> 2) & 1)) : -1;
}

TEST(BotSligCycle, TheOpenIsCrossedWhenNoneLooks)
{
    // One Slig on a beat over the open, 500 to 580. He has to pass under it, so it sees him unless that is while
    // it turns at its left end: right of it while it still faces left, left of it once it faces right
    const auto one = [](s32 frame)
    {
        return std::vector<SligCycle::Seen>{BeatAt(frame, 500, 580, 30, 20, 0)};
    };
    SligCycle cycle;
    for (s32 f = 1; f <= 500; f++)
    {
        cycle.Observe(static_cast<u32>(f), 1, one(f));
    }
    ASSERT_TRUE(cycle.Known());
    const SligCycle::Move move = cycle.Cross(OpenBetweenCovers(), [](s32 x, bool)
                                             { return x >= 625 || x <= 475; });
    EXPECT_EQ(move.mSpotters, 0);
    EXPECT_GT(move.mDelay, 0);
    // (and it works out, from whenever he starts to look)
    for (s32 from = 500; from < 740; from += 37)
    {
        EXPECT_EQ(PlayCrossing(one, from), 0) << from;
    }
    // In cover all the way there is nothing to wait for
    const SligCycle::Move hidden = cycle.Cross(OpenBetweenCovers(), [](s32, bool)
                                               { return true; });
    EXPECT_EQ(hidden.mSpotters, 0);
    EXPECT_EQ(hidden.mDelay, 0);
    EXPECT_EQ(hidden.mTo, 6);
}

TEST(BotSligCycle, ASligThatWalksHisWayIsNotRolledPast)
{
    // One that walks left from 600 to 470 (past the far cover) a pixel a frame and stands there a long time. He
    // rolls six a frame: setting out behind it he would pass it and be seen. He waits until it is far enough on.
    const auto slow = [](s32 frame)
    {
        return std::vector<SligCycle::Seen>{BeatAt(frame, 470, 600, 100, 100, 100 + 12 + 130 + 100 + 12)};
    };
    // (1028: it is on its way left, in the middle of the open)
    ASSERT_TRUE(slow(1028)[0].mFacingLeft);
    ASSERT_GT(slow(1028)[0].mX, 500);
    std::vector<s32> stops;
    EXPECT_EQ(PlayCrossing(slow, 1028, &stops), 0);
    ASSERT_FALSE(stops.empty());
    EXPECT_EQ(stops.back(), 475);
    // With a second one that always looks his way there is no way unseen: the best is with only that one
    const auto two = [&](s32 frame)
    {
        SligCycle::Seen stare;
        stare.mX = 300;
        // (it has to be seen to do something to be known: it shifts a pixel to and fro)
        stare.mX += (frame / 50) % 2;
        return std::vector<SligCycle::Seen>{slow(frame)[0], stare};
    };
    EXPECT_EQ(PlayCrossing(two, 1028), 1);
}

TEST(BotNav, ACellIsCoverFromTheBackgroundOnlyWithAllOfHimInside)
{
    NavInput in;
    in.mLines.push_back(Line(0, 200, 375, 200, 0));
    // (a rock 44 wide: one cell of it holds him standing, 26 wide and 52 high)
    NavFeature rock = Feature(FeatureKind::eZCover, 143, 140, 187, 202);
    rock.mAnyScale = true;
    in.mFeatures.push_back(rock);
    NavGraph g;
    g.Build(in);
    EXPECT_TRUE(g.Nodes()[g.NodeAt(162, 200, false)].mZCover);
    EXPECT_FALSE(g.Nodes()[g.NodeAt(137, 200, false)].mZCover);
    EXPECT_FALSE(g.Nodes()[g.NodeAt(187, 200, false)].mZCover);
    // Rolling his box is 37 wide, further ahead of him than behind: in it for less of the way
    EXPECT_TRUE(g.ZCovered(170, 200, -24, 13, 34));
    EXPECT_FALSE(g.ZCovered(162, 200, -24, 13, 34));
    // One that begins just 52 over the floor still holds him; a unit lower it does not
    NavInput just = in;
    just.mFeatures[0].mY1 = 148;
    NavGraph j;
    j.Build(just);
    EXPECT_TRUE(j.Nodes()[j.NodeAt(162, 200, false)].mZCover);
    just.mFeatures[0].mY1 = 149;
    NavGraph k;
    k.Build(just);
    EXPECT_FALSE(k.Nodes()[k.NodeAt(162, 200, false)].mZCover);
    // Too low a cover is none to one who stands
    NavInput low = in;
    low.mFeatures[0].mY1 = 160;
    NavGraph h;
    h.Build(low);
    EXPECT_FALSE(h.Nodes()[h.NodeAt(162, 200, false)].mZCover);
    EXPECT_TRUE(h.ZCovered(162, 200, -13, 13, 34));
    // but one to him crouched, as the higher one is too
    EXPECT_TRUE(h.Nodes()[h.NodeAt(162, 200, false)].mZLow);
    EXPECT_FALSE(h.Nodes()[h.NodeAt(137, 200, false)].mZLow);
    EXPECT_TRUE(g.Nodes()[g.NodeAt(162, 200, false)].mZLow);
}

TEST(BotNav, ACoverOfTheNextScreenThatReachesOverIsNone)
{
    // (the game looks for the cover among what belongs to the screen he is on)
    NavInput in;
    in.mLines.push_back(Line(0, 200, 375, 200, 0));
    NavFeature rock = Feature(FeatureKind::eZCover, 143, 140, 187, 202);
    rock.mAnyScale = true;
    rock.mCell = 1;
    in.mFeatures.push_back(rock);
    NavGraph next;
    next.Build(in);
    EXPECT_FALSE(next.Nodes()[next.NodeAt(162, 200, false)].mZCover);
    EXPECT_FALSE(next.ZCovered(162, 200, -13, 13, 34));
    in.mFeatures[0].mCell = 0;
    NavGraph own;
    own.Build(in);
    EXPECT_TRUE(own.Nodes()[own.NodeAt(162, 200, false)].mZCover);
}

TEST(BotGoTo, ARunPastAWellIsOnlyMadeOverAFallHeLivesThrough)
{
    // The Barracks' war room: off the ledge at 2162,340 to the floor at 461, a well between. Run off, he comes down past it
    // (a fall of 121: lived through)
    NavInput in;
    in.mLines.push_back(Line(2000, 461, 2300, 461, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eWellLocal, 2125, 441, 2149, 461));
    // The Barracks' path 7: off 887,720 to the floor at 980, a well between. A fall of 260 kills him past the well
    in.mLines.push_back(Line(700, 980, 1300, 980, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eWellLocal, 912, 960, 936, 980));
    NavGraph g;
    g.Build(in);
    const auto node = [](s32 x, s32 y)
    {
        NavNode n;
        n.mX = x;
        n.mY = y;
        return n;
    };
    EXPECT_TRUE(GoToTask::RunPastWell(g, node(2162, 340), node(2112, 461)));
    EXPECT_FALSE(GoToTask::RunPastWell(g, node(887, 720), node(962, 980)));
    // No well on the way: nothing to run past
    EXPECT_FALSE(GoToTask::RunPastWell(g, node(1100, 860), node(1150, 980)));
}

TEST(BotSligCycle, ASpotIsWatchedWhileItsPeriodIsUnknownOrItLooksThereSoon)
{
    // One Slig on a beat from 500 to 580: x 450 is looked at whenever it faces left
    const auto one = [](s32 frame)
    {
        return std::vector<SligCycle::Seen>{BeatAt(frame, 500, 580, 30, 20, 0)};
    };
    SligCycle cycle;
    for (s32 f = 1; f <= 100; f++)
    {
        cycle.Observe(static_cast<u32>(f), 1, one(f));
    }
    // (not watched long enough for its period: anywhere it can see is taken as watched)
    ASSERT_FALSE(cycle.Known());
    EXPECT_TRUE(cycle.WatchedFor(450, 10));
    for (s32 f = 101; f <= 700; f++)
    {
        cycle.Observe(static_cast<u32>(f), 1, one(f));
    }
    ASSERT_TRUE(cycle.Known());
    // Over a whole lap it faces left some time: watched
    EXPECT_TRUE(cycle.WatchedFor(450, 234));
    // A stretch of frames on which it faces right all the way (and is not turning): not watched then
    s32 from = -1;
    for (s32 f = 0; f < 234 && from < 0; f++)
    {
        bool away = true;
        for (s32 k = -1; k <= 21; k++)
        {
            const SligCycle::Seen s = one(700 + f + k)[0];
            away = away && !s.mFacingLeft && !s.mBlind;
        }
        from = away ? f : -1;
    }
    ASSERT_GE(from, 0);
    SligCycle later;
    for (s32 f = 1; f <= 700 + from; f++)
    {
        later.Observe(static_cast<u32>(f), 1, one(f));
    }
    EXPECT_FALSE(later.WatchedFor(450, 20));
}

TEST(BotSligCycle, AWaitIsFoundAsAFrameByFrameLookFindsIt)
{
    // Two Sligs on beats of different lengths, a long way in the open through the beat of the second (it always sees some of
    // it, so no wait is unseen and every wait is looked at): Through (which works out each wait of a lap of both
    // once) gives what a look at every wait does, with and without waits ruled out, landing or not
    const auto two = [](s32 frame)
    {
        return std::vector<SligCycle::Seen>{BeatAt(frame, 500, 580, 30, 20, 0), BeatAt(frame, 380, 409, 25, 10, 0)};
    };
    SligCycle cycle;
    for (s32 f = 1; f <= 1500; f++)
    {
        cycle.Observe(static_cast<u32>(f), 1, two(f));
    }
    ASSERT_TRUE(cycle.Known());
    // (234 and 117 frames: a lap of both is 234, well within the waits looked at)
    ASSERT_EQ(cycle.Period(0), 234);
    ASSERT_EQ(cycle.Period(1), 117);
    std::vector<SligCycle::Cell> track(3, SligCycle::Cell{475, true});
    for (s32 x = 470; x > 360; x -= 1)
    {
        track.push_back(SligCycle::Cell{x, x % 41 == 0});
    }
    track.insert(track.end(), 3, SligCycle::Cell{340, true});
    const std::vector<SligCycle::Shooter> shooters{{10, 1}, {6, 2}};
    const std::function<bool(s32)> some = [](s32 delay)
    {
        return delay % 5 != 2 && (delay < 40 || delay > 900);
    };
    for (const bool landing : {false, true})
    {
        for (const std::function<bool(s32)>* ok : {static_cast<const std::function<bool(s32)>*>(nullptr), &some})
        {
            s32 best = 99;
            s32 bestDelay = 0;
            for (s32 delay = 0; delay <= 3000 && best > 0; delay++)
            {
                if (ok && !(*ok)(delay))
                {
                    continue;
                }
                const s32 bursts = cycle.Bursts(track, shooters, delay, landing);
                if (bursts < best)
                {
                    best = bursts;
                    bestDelay = delay;
                }
            }
            const SligCycle::Move move = cycle.Through(track, shooters, 3000, ok, landing);
            // (none is unseen: every wait is looked at, past a lap of both)
            EXPECT_GT(best, 0);
            EXPECT_EQ(move.mSpotters, best);
            EXPECT_EQ(move.mDelay, bestDelay);
        }
    }
}

TEST(BotSligCycle, ALeapIsMadeWhenTheFewestSeeHimOnIt)
{
    // One Slig on a beat from 500 to 580, and a way that has him at 450 in the open for a while: it sees him
    // there whenever it faces left
    const auto one = [](s32 frame)
    {
        return std::vector<SligCycle::Seen>{BeatAt(frame, 500, 580, 30, 20, 0)};
    };
    SligCycle cycle;
    for (s32 f = 1; f <= 700; f++)
    {
        cycle.Observe(static_cast<u32>(f), 1, one(f));
    }
    ASSERT_TRUE(cycle.Known());
    const auto way = [](s32 open)
    {
        std::vector<SligCycle::Cell> track(5, SligCycle::Cell{475, true});
        track.insert(track.end(), static_cast<std::size_t>(open), SligCycle::Cell{450, false});
        track.insert(track.end(), 5, SligCycle::Cell{425, true});
        return track;
    };
    const std::vector<SligCycle::Shooter> shooters{{10, 1}};
    // Short enough to be made while it faces right: then, and it is not seen
    const std::vector<SligCycle::Cell> quick = way(30);
    const SligCycle::Move move = cycle.Through(quick, shooters, 600);
    EXPECT_EQ(move.mSpotters, 0);
    s32 seen = 0;
    s32 seenAtOnce = 0;
    for (s32 t = 0; t < static_cast<s32>(quick.size()); t++)
    {
        const SligCycle::Seen then = one(700 + move.mDelay + t + 1)[0];
        const SligCycle::Seen now = one(700 + t + 1)[0];
        seen += !quick[t].mCover && !then.mBlind && then.mFacingLeft ? 1 : 0;
        seenAtOnce += !quick[t].mCover && !now.mBlind && now.mFacingLeft ? 1 : 0;
    }
    EXPECT_EQ(seen, 0);
    // (frame 700 is the end of its walk left: made at once it would have been)
    EXPECT_GT(seenAtOnce, 0);
    EXPECT_GT(move.mDelay, 0);
    // Longer than it ever faces right for: it shoots, and again while he is still out there
    const SligCycle::Move slow = cycle.Through(way(300), shooters, 600);
    EXPECT_GE(slow.mSpotters, 2);
    // One that only just can't be made unseen: one burst
    EXPECT_EQ(cycle.Through(way(150), shooters, 600).mSpotters, 1);
    // In cover all the way there is nothing to wait for
    const SligCycle::Move hidden = cycle.Through(way(0), shooters, 600);
    EXPECT_EQ(hidden.mSpotters, 0);
    EXPECT_EQ(hidden.mDelay, 0);
    // With something else that has to let him go too (flying mines over the same stretch): the first wait both
    // allow, which is a later one
    const std::function<bool(s32)> later = [&move](s32 delay)
    {
        return delay > move.mDelay + 20 && delay % 2 == 0;
    };
    const SligCycle::Move both = cycle.Through(quick, shooters, 600, &later);
    EXPECT_EQ(both.mSpotters, 0);
    EXPECT_GT(both.mDelay, move.mDelay + 20);
    EXPECT_EQ(both.mDelay % 2, 0);
    // (in cover all the way as well: not before it is let)
    const std::function<bool(s32)> from50 = [](s32 delay)
    {
        return delay >= 50;
    };
    EXPECT_EQ(cycle.Through(way(0), shooters, 600, &from50).mDelay, 50);
    // And with no wait let at all there is none: 99
    const std::function<bool(s32)> never = [](s32)
    {
        return false;
    };
    EXPECT_EQ(cycle.Through(quick, shooters, 600, &never).mSpotters, 99);
}

// A floor, a ledge over it from 100 on with a hoist up to its end, and something that shuts in the ledge's
// second cell
static NavInput LedgeWithFence(s32 hoistDir, bool solid)
{
    NavInput in;
    in.mLines.push_back(Line(0, 200, 370, 200, 0));
    in.mLines.push_back(Line(100, 100, 300, 100, 0));
    NavFeature hoist = Feature(FeatureKind::eHoist, 100, 100, 124, 195);
    hoist.mDir = hoistDir;
    in.mFeatures.push_back(hoist);
    NavFeature fence = Feature(FeatureKind::eBarrier, 125, 60, 149, 104);
    fence.mSwitch = 7;
    fence.mStartClosed = true;
    fence.mSolid = solid;
    in.mFeatures.push_back(fence);
    return in;
}

TEST(BotNav, APullUpOntoALedgeBesideAnElectricWallWaitsForItToBeOff)
{
    // Facing the wall as he comes up he reaches into its cell: only with it off
    NavGraph g;
    g.Build(LedgeWithFence(1, false));
    const NavEdge* up = FindEdge(g, g.NodeAt(112, 200, false), g.NodeAt(112, 100, false), EdgeKind::eHoistUp);
    ASSERT_NE(up, nullptr);
    s32 gate = 0;
    s32 open = 0;
    ASSERT_TRUE(g.Condition(*up, &gate, &open));
    EXPECT_EQ(gate, 7);
    EXPECT_EQ(open, 1);
    // (so the cell up there is not of a piece with the floor below)
    World world;
    const Domain d = Domain::Build(g, world, g.NodeAt(12, 200, false), nullptr);
    EXPECT_NE(d.mRegions[g.NodeAt(112, 200, false)], d.mRegions[g.NodeAt(112, 100, false)]);
    // Facing away from it there is nothing to it
    NavGraph away;
    away.Build(LedgeWithFence(0, false));
    up = FindEdge(away, away.NodeAt(112, 200, false), away.NodeAt(112, 100, false), EdgeKind::eHoistUp);
    ASSERT_NE(up, nullptr);
    EXPECT_FALSE(away.Condition(*up, nullptr, nullptr));
    // Nor to a door that is only shut: that hurts nobody
    NavGraph door;
    door.Build(LedgeWithFence(1, true));
    up = FindEdge(door, door.NodeAt(112, 200, false), door.NodeAt(112, 100, false), EdgeKind::eHoistUp);
    ASSERT_NE(up, nullptr);
    EXPECT_FALSE(door.Condition(*up, nullptr, nullptr));
}

TEST(BotSligWatch, AWayOntoAFloorASligWalksIsDearerThanOneThatKeepsOffIt)
{
    // A ledge (0..100 at 100) over a floor a Slig walks (at 200)
    NavGraph g;
    g.Build(WatchedFloor(false));
    World world = WatchedWorld(false);
    const s32 ledge = g.NodeAt(87, 100, false);
    const s32 floor = g.NodeAt(112, 200, false);
    ASSERT_GE(ledge, 0);
    ASSERT_GE(floor, 0);
    EXPECT_LT(Domain::SligBeat(g, world, ledge), 0);
    EXPECT_EQ(Domain::SligBeat(g, world, floor), g.Nodes()[floor].mLine);
    const auto downCost = [&](const World& w)
    {
        const Domain d = Domain::Build(g, w, ledge, nullptr);
        s32 cost = -1;
        for (const Goap::Action& a : d.mActions)
        {
            if (d.mSteps[a.mTag].mKind == StepKind::eCross && g.Nodes()[g.Edges()[d.mSteps[a.mTag].mEdge].mTo].mY == 200)
            {
                cost = cost < 0 ? a.mCost : std::min(cost, a.mCost);
            }
        }
        return cost;
    };
    const s32 watched = downCost(world);
    // Not with the Slig gone, nor with one asleep
    world.mEntities[0].mGone = true;
    const s32 gone = downCost(world);
    world.mEntities[0].mGone = false;
    world.mEntities[0].mState = 1;
    const s32 asleep = downCost(world);
    ASSERT_GT(gone, 0);
    EXPECT_EQ(watched, gone + Domain::kSligBeatCost);
    EXPECT_EQ(asleep, gone);
}

TEST(BotSligWatch, ASligOffTheScreenAndWalkingAwayIsNothingToASortie)
{
    NavGraph g;
    g.Build(WatchedFloor(true));
    SligAt slig;
    slig.mX = 300;
    slig.mY = 200;
    // On his screen
    EXPECT_EQ(ClearSligTask::SligAbout(g, slig, 112, 200, false), 1);
    // Off it: walking away, and standing or coming
    slig.mX = 400;
    slig.mMotion = 2;
    EXPECT_EQ(ClearSligTask::SligAbout(g, slig, 112, 200, false), 3);
    slig.mMotion = 0;
    EXPECT_EQ(ClearSligTask::SligAbout(g, slig, 112, 200, false), 2);
    slig.mMotion = 2;
    slig.mFacingLeft = true;
    EXPECT_EQ(ClearSligTask::SligAbout(g, slig, 112, 200, false), 2);
    // Another floor, asleep or taken over: nothing to him
    slig.mY = 100;
    EXPECT_EQ(ClearSligTask::SligAbout(g, slig, 112, 200, false), 0);
    slig.mY = 200;
    slig.mAsleep = true;
    EXPECT_EQ(ClearSligTask::SligAbout(g, slig, 112, 200, false), 0);
    // The place to make a sortie from: the nearest cell by the thing that its floor's Slig doesn't see. Here the
    // shadow (150..250: the cells 187 and 212 are wholly in it) for a thing at 262, and none for one too far
    // from it
    const auto plain = [](const NavEdge& e) -> s32
    {
        return e.mCost + 1;
    };
    const s32 haven = ClearSligTask::Haven(g, plain, g.NodeAt(262, 200, false));
    ASSERT_GE(haven, 0);
    EXPECT_TRUE(g.Nodes()[haven].mHidden);
    EXPECT_EQ(g.Nodes()[haven].mX, 212);
    EXPECT_LT(ClearSligTask::Haven(g, plain, g.NodeAt(337, 200, false)), 0);
    // With no shadow there is nowhere on that floor
    NavGraph bare;
    bare.Build(WatchedFloor(false));
    EXPECT_LT(ClearSligTask::Haven(bare, plain, bare.NodeAt(262, 200, false)), 0);
}

// ---- A Slig that stands guard (the Slig Barracks' first path) ----

// A floor (0..370 at 200) with a ledge over its right part (175..300 at 100) and a hoist up to the ledge's end
static NavInput GuardedLedge(s32 hoistDir)
{
    NavInput in;
    in.mLines.push_back(Line(0, 200, 370, 200, 0));
    in.mLines.push_back(Line(175, 100, 300, 100, 0));
    NavFeature hoist = Feature(FeatureKind::eHoist, 175, 100, 199, 195);
    hoist.mDir = hoistDir;
    in.mFeatures.push_back(hoist);
    return in;
}

static SligAt GuardAt(s32 x, s32 y, bool facingLeft, s32 motion)
{
    SligAt slig;
    slig.mX = x;
    slig.mY = y;
    slig.mFacingLeft = facingLeft;
    slig.mMotion = motion;
    return slig;
}

TEST(BotNav, AFallALedgeCatchesEndsHungHoweverHeWentOff)
{
    // (the room of RolledOffALowEndHeCatchesALedgeOutAndBelowThatFacesTheWayHeGoes)
    NavInput in;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    in.mLines.push_back(Line(480, 200, 700, 200, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eSweep, 300, 40, 420, 64));
    NavFeature ledge = Feature(FeatureKind::eEdge, 470, 200, 495, 224);
    ledge.mDir = 1;
    in.mFeatures.push_back(ledge);
    NavGraph g;
    g.Build(in);
    const s32 end = g.NodeAt(387, 100, false);
    const s32 hung = g.NodeAt(487, 200, false);
    ASSERT_GE(end, 0);
    ASSERT_GE(hung, 0);
    s32 falls = 0;
    for (const NavEdge& e : g.Edges())
    {
        if (e.mKind == EdgeKind::eFall && e.mFrom == end && e.mTo == hung)
        {
            falls++;
            EXPECT_TRUE(e.mHung);
        }
    }
    EXPECT_GE(falls, 1);
    // A walk off a ledge onto the floor under it is a landing
    NavInput plain;
    plain.mLines.push_back(Line(0, 100, 100, 100, 0));
    plain.mLines.push_back(Line(0, 200, 400, 200, 0));
    NavGraph p;
    p.Build(plain);
    s32 landings = 0;
    for (const NavEdge& e : p.Edges())
    {
        if (e.mKind == EdgeKind::eFall)
        {
            landings++;
            EXPECT_FALSE(e.mHung);
        }
    }
    EXPECT_GE(landings, 1);
}

TEST(BotSligGuard, TheGuardIsTheNearestSligThatStandsAwakeOnThatFloor)
{
    World world;
    EXPECT_EQ(GoToTask::Sentry(world, 100, 200, false), nullptr);
    // One that walks its beat is none, nor one a step lower, asleep, taken over or far off
    world.mSligs.push_back(GuardAt(150, 200, false, 2));
    world.mSligs.push_back(GuardAt(150, 200, false, 4));
    world.mSligs.push_back(GuardAt(150, 221, false, 0));
    world.mSligs.push_back(GuardAt(150, 200, false, 0));
    world.mSligs.back().mAsleep = true;
    world.mSligs.push_back(GuardAt(150, 200, false, 0));
    world.mSligs.back().mPossessed = true;
    world.mSligs.push_back(GuardAt(360, 200, false, 0));
    EXPECT_EQ(GoToTask::Sentry(world, 100, 200, false), nullptr);
    // At half size the cells are half as long
    world.mSligs.push_back(GuardAt(200, 200, false, 0));
    world.mSligs.back().mHalf = true;
    EXPECT_EQ(GoToTask::Sentry(world, 100, 200, false), nullptr);
    ASSERT_NE(GoToTask::Sentry(world, 100, 200, true), nullptr);
    EXPECT_EQ(GoToTask::Sentry(world, 60, 200, true), nullptr);
    // One that stands, or turns where it stands: the nearer of two
    world.mSligs.push_back(GuardAt(340, 200, true, 0));
    world.mSligs.push_back(GuardAt(150, 206, true, 5));
    const SligAt* guard = GoToTask::Sentry(world, 100, 200, false);
    ASSERT_NE(guard, nullptr);
    EXPECT_EQ(guard->mX, 150);
    guard = GoToTask::Sentry(world, 300, 200, false);
    ASSERT_NE(guard, nullptr);
    EXPECT_EQ(guard->mX, 340);
}

TEST(BotSligGuard, ItHasBegunToTurnItsBackOnlyWhileItTurnsFromFacingHim)
{
    // He is at 100, it at 150: turned his way it faces left
    EXPECT_TRUE(GoToTask::TurnsFrom(GuardAt(150, 200, true, 5), 100));
    EXPECT_FALSE(GoToTask::TurnsFrom(GuardAt(150, 200, true, 0), 100));
    // (turning from its back to him it comes round to face him)
    EXPECT_FALSE(GoToTask::TurnsFrom(GuardAt(150, 200, false, 5), 100));
    EXPECT_TRUE(GoToTask::TurnsFrom(GuardAt(150, 200, false, 5), 200));
    EXPECT_FALSE(GoToTask::TurnsFrom(GuardAt(150, 200, true, 5), 200));
}

TEST(BotSligGuard, HungUnderAGuardHeComesUpAsItTurnsAwayWithNoOtherSligAboutToSee)
{
    NavGraph g;
    g.Build(GuardedLedge(1));
    const s32 ledge = g.NodeAt(262, 200, false);
    ASSERT_GE(ledge, 0);
    World world;
    const SligAt* why = nullptr;
    // No guard there: up at once
    EXPECT_TRUE(GoToTask::UpBehind(g, world, ledge, &why));
    EXPECT_EQ(why, nullptr);
    // One that faces him, or has its back to him for who knows how much longer: not yet
    world.mSligs.push_back(GuardAt(312, 200, true, 0));
    EXPECT_FALSE(GoToTask::UpBehind(g, world, ledge, &why));
    ASSERT_NE(why, nullptr);
    EXPECT_EQ(why->mX, 312);
    world.mSligs[0].mFacingLeft = false;
    EXPECT_FALSE(GoToTask::UpBehind(g, world, ledge, &why));
    // As it begins to turn away
    world.mSligs[0] = GuardAt(312, 200, true, 5);
    EXPECT_TRUE(GoToTask::UpBehind(g, world, ledge, &why));
    // Another, on a floor a step lower, whose beat ends short of him: not while it is nearly where it sees him
    SligAt walker = GuardAt(20, 221, false, 2);
    walker.mBeatMin = 0;
    walker.mBeatMax = 40;
    world.mSligs.push_back(walker);
    EXPECT_FALSE(GoToTask::UpBehind(g, world, ledge, &why));
    ASSERT_NE(why, nullptr);
    EXPECT_EQ(why->mX, 20);
    // (it has to walk to the far end of its beat and back first: 170 pixels is 70 frames, 130 is 54)
    world.mSligs[1].mFacingLeft = true;
    world.mSligs[1].mBeatMax = 170;
    world.mSligs[1].mX = 170;
    EXPECT_TRUE(GoToTask::UpBehind(g, world, ledge, &why));
    world.mSligs[1].mX = 130;
    EXPECT_FALSE(GoToTask::UpBehind(g, world, ledge, &why));
    // One asleep, or on another floor altogether, is no matter
    world.mSligs[1].mAsleep = true;
    EXPECT_TRUE(GoToTask::UpBehind(g, world, ledge, &why));
    world.mSligs[1].mAsleep = false;
    world.mSligs[1].mY = 300;
    EXPECT_TRUE(GoToTask::UpBehind(g, world, ledge, &why));
}

static SligAt BeatSligAt(s32 x, s32 y, bool facingLeft, s32 motion)
{
    SligAt slig = GuardAt(x, y, facingLeft, motion);
    slig.mSeen = true;
    slig.mBeatMin = 270;
    slig.mBeatMax = 370;
    return slig;
}

TEST(BotSligGuard, PullUpSeen_ASligWalkingAtTheLedgeIsWaitedFor)
{
    NavGraph g;
    g.Build(GuardedLedge(1));
    const s32 ledge = g.NodeAt(262, 200, false);
    ASSERT_GE(ledge, 0);
    World world;
    world.mSligs.push_back(BeatSligAt(360, 200, true, 2));
    const SligAt* why = nullptr;
    EXPECT_TRUE(GoToTask::UpBehind(g, world, ledge, &why));
    EXPECT_TRUE(GoToTask::PullUpSeen(g, world, ledge, &why));
    EXPECT_EQ(why, &world.mSligs[0]);
}

TEST(BotSligGuard, PullUpSeen_OneWalkingAwayWithItsBeatAheadIsNot)
{
    NavGraph g;
    g.Build(GuardedLedge(1));
    const s32 ledge = g.NodeAt(262, 200, false);
    ASSERT_GE(ledge, 0);
    World world;
    world.mSligs.push_back(BeatSligAt(275, 200, false, 2));
    world.mSligs[0].mPauseRight = 0;
    EXPECT_FALSE(GoToTask::PullUpSeen(g, world, ledge, nullptr));
}

TEST(BotSligGuard, PullUpSeen_OneAtItsBeatsEndWithItsPauseNearlyOverIs)
{
    NavGraph g;
    g.Build(GuardedLedge(1));
    const s32 ledge = g.NodeAt(262, 200, false);
    ASSERT_GE(ledge, 0);
    World world;
    world.mSligs.push_back(BeatSligAt(370, 200, false, 0));
    world.mSligs[0].mPauseLeftNow = 10;
    EXPECT_TRUE(GoToTask::PullUpSeen(g, world, ledge, nullptr));
    world.mSligs[0].mPauseLeftNow = 40;
    EXPECT_FALSE(GoToTask::PullUpSeen(g, world, ledge, nullptr));
}

TEST(BotSligGuard, PullUpSeen_NotTheSligOfTheFloorBelowNorOneAsleepNorOneThatTurnsAway)
{
    NavGraph g;
    g.Build(GuardedLedge(1));
    const s32 ledge = g.NodeAt(262, 200, false);
    ASSERT_GE(ledge, 0);
    World world;
    world.mSligs.push_back(BeatSligAt(360, 221, true, 2));
    EXPECT_FALSE(GoToTask::PullUpSeen(g, world, ledge, nullptr));
    world.mSligs[0] = BeatSligAt(360, 200, true, 2);
    world.mSligs[0].mAsleep = true;
    EXPECT_FALSE(GoToTask::PullUpSeen(g, world, ledge, nullptr));
    world.mSligs[0] = BeatSligAt(360, 200, true, 5);
    EXPECT_FALSE(GoToTask::PullUpSeen(g, world, ledge, nullptr));
}

TEST(BotGoTo, ShadowToHoist_TheTopSligOfAShadowLedgeIsTimedForThePullUp)
{
    // (the hoist's top at 100, the floor's Slig at 200; the Sligs' beat 270..370)
    // top Slig walking at the ledge: wait
    EXPECT_TRUE(GoToTask::HoistSortieWaits(BeatSligAt(360, 100, true, 2), true, true, 262, 200));
    // turning away: go
    EXPECT_FALSE(GoToTask::HoistSortieWaits(BeatSligAt(360, 100, true, 5), true, true, 262, 200));
    // walking away with 60 px of beat left and a pause of 45: go (60 * 100 / 275 + 45 + 10 >= 75)
    SligAt away = BeatSligAt(310, 100, false, 2);
    away.mPauseRight = 45;
    EXPECT_FALSE(GoToTask::HoistSortieWaits(away, true, true, 262, 200));
    // the floor's own Slig with its back for 40 frames: wait
    SligAt own = BeatSligAt(370, 200, false, 0);
    own.mPauseLeftNow = 30;
    EXPECT_TRUE(GoToTask::HoistSortieWaits(own, false, true, 262, 200));
    // a top Slig of a hoist that comes up in the open is timed for the whole 70: this one's 76 will do
    EXPECT_FALSE(GoToTask::HoistSortieWaits(away, true, false, 262, 200));
    away.mPauseRight = 20;
    EXPECT_TRUE(GoToTask::HoistSortieWaits(away, true, false, 262, 200));
}

TEST(BotSligGuard, PastAGuardTheHoistThreeCellsOnIsCaughtAtARunningJumpFromAStand)
{
    NavGraph g;
    g.Build(GuardedLedge(1));
    const NavEdge* up = FindEdge(g, g.NodeAt(187, 200, false), g.NodeAt(187, 100, false), EdgeKind::eHoistUp);
    ASSERT_NE(up, nullptr);
    const s32 from = g.NodeAt(112, 200, false);
    World world;
    // With no guard there it is walked to and jumped up at
    EXPECT_EQ(GoToTask::JumpUpPastGuard(g, world, from, *up), 0);
    // One between him and the hoist, or past it: off two cells on
    world.mSligs.push_back(GuardAt(162, 200, false, 0));
    EXPECT_EQ(GoToTask::JumpUpPastGuard(g, world, from, *up), 162);
    world.mSligs[0].mX = 212;
    EXPECT_EQ(GoToTask::JumpUpPastGuard(g, world, from, *up), 162);
    // Further on than that only in a hurry, from a Slig that has woken: one that walks a beat beyond the hoist
    // and has stopped at its end is not run past for nothing
    world.mSligs[0].mX = 262;
    EXPECT_EQ(GoToTask::JumpUpPastGuard(g, world, from, *up), 0);
    EXPECT_EQ(GoToTask::JumpUpPastGuard(g, world, from, *up, true), 162);
    world.mSligs[0].mX = 212;
    // Behind him it is not on the way, and one that walks is not a guard
    world.mSligs[0].mX = 62;
    EXPECT_EQ(GoToTask::JumpUpPastGuard(g, world, from, *up), 0);
    world.mSligs[0] = GuardAt(162, 200, false, 2);
    EXPECT_EQ(GoToTask::JumpUpPastGuard(g, world, from, *up), 0);
    world.mSligs[0] = GuardAt(162, 200, false, 0);
    // Only from three cells off: the run has to be two cells, and the hoist in the next
    EXPECT_EQ(GoToTask::JumpUpPastGuard(g, world, g.NodeAt(137, 200, false), *up), 0);
    EXPECT_EQ(GoToTask::JumpUpPastGuard(g, world, g.NodeAt(87, 200, false), *up), 0);
    // Not to a hoist that is caught the other way round, nor by any other kind of step
    NavGraph other;
    other.Build(GuardedLedge(0));
    const NavEdge* wrong = FindEdge(other, other.NodeAt(187, 200, false), other.NodeAt(187, 100, false), EdgeKind::eHoistUp);
    ASSERT_NE(wrong, nullptr);
    EXPECT_EQ(GoToTask::JumpUpPastGuard(other, world, other.NodeAt(112, 200, false), *wrong), 0);
    const NavEdge* walk = FindEdge(g, g.NodeAt(162, 200, false), g.NodeAt(187, 200, false), EdgeKind::eWalk);
    ASSERT_NE(walk, nullptr);
    EXPECT_EQ(GoToTask::JumpUpPastGuard(g, world, from, *walk), 0);
}

// A lever on a floor (0..400 at 200), its box from 150 to 226: it is pulled from 162 or from 212
static Entity LeverBetween()
{
    Entity lever = MakeEntity(EntityKind::eLever, 1001, 150, 180, 226, 204);
    lever.mSwitch = 9;
    return lever;
}

TEST(BotDomain, ALeverIsPulledFromTheSideThatIsNotTheCellADoorStandsIn)
{
    NavInput in;
    in.mLines.push_back(Line(0, 200, 400, 200, 0));
    NavGraph open;
    open.Build(in);
    bool left = true;
    EXPECT_EQ(Domain::UseNode(open, LeverBetween(), &left), open.NodeAt(162, 200, false));
    EXPECT_FALSE(left);
    // With a door shut in that cell
    NavFeature door = Feature(FeatureKind::eBarrier, 150, 150, 174, 204);
    door.mSwitch = 8;
    door.mStartClosed = true;
    door.mSolid = true;
    in.mFeatures.push_back(door);
    NavGraph shut;
    shut.Build(in);
    EXPECT_EQ(Domain::UseNode(shut, LeverBetween(), &left), shut.NodeAt(212, 200, false));
    EXPECT_TRUE(left);
    // (a lever with nowhere else to stand is pulled from there all the same)
    Entity atEnd = LeverBetween();
    atEnd.mX2 = 200;
    EXPECT_EQ(Domain::UseNode(shut, atEnd, &left), shut.NodeAt(162, 200, false));
}

// A lever on the floor (0..600 at 200) and a trap door in the floor over it (250..400 at 100), with a Slig by the
// door. The lever's switch 9 opens the door itself, or sets off a timer that does (the door's switch 7).
static NavInput TrapOverLever(bool timer)
{
    NavInput in;
    in.mLines.push_back(Line(0, 200, 600, 200, 0));
    in.mLines.push_back(Line(250, 100, 300, 100, 0));
    in.mLines.push_back(Line(350, 100, 400, 100, 0));
    NavFeature trap = Feature(FeatureKind::eTrapDoor, 300, 100, 350, 120);
    trap.mSwitch = timer ? 7 : 9;
    trap.mStartClosed = true;
    in.mFeatures.push_back(trap);
    return in;
}

static World TrapWorld(bool timer)
{
    World world;
    Entity lever = MakeEntity(EntityKind::eLever, 1001, 20, 180, 94, 204);
    lever.mSwitch = 9;
    lever.mOp = 2;
    world.mEntities.push_back(lever);
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 2001, 300, 76, 324, 100));
    if (timer)
    {
        Entity logic = MakeEntity(EntityKind::eSwitchLogic, 3001, 500, 20, 524, 44);
        logic.mInputs[0] = 9;
        logic.mSwitch = 7;
        logic.mHoldOnly = true;
        world.mEntities.push_back(logic);
    }
    return world;
}

static bool UsesNeedSligDown(const Domain& domain, u32 lever, u32 slig, bool* any)
{
    bool all = true;
    *any = false;
    for (const Goap::Action& a : domain.mActions)
    {
        const DomainStep& s = domain.mSteps[a.mTag];
        if (s.mKind != StepKind::eUse || s.mEntity != lever)
        {
            continue;
        }
        *any = true;
        bool needs = false;
        for (const Goap::Fact& f : a.mPre)
        {
            needs = needs || (f.mKey == Key::Mud(slig) && f.mValue == 2);
        }
        all = all && needs;
    }
    return all;
}

static bool HasDrop(const Domain& domain)
{
    for (const Goap::Action& a : domain.mActions)
    {
        if (domain.mSteps[a.mTag].mKind == StepKind::eSligDrop)
        {
            return true;
        }
    }
    return false;
}

TEST(BotDomain, ALeverWhoseTimerOpensATrapDoorUnderASligIsLeftAloneWhileTheSligIsThere)
{
    // The lever's own switch on the door: the Slig is let down by it, and the lever is free to pull
    NavGraph direct;
    direct.Build(TrapOverLever(false));
    const Domain plain = Domain::Build(direct, TrapWorld(false), direct.NodeAt(12, 200, false), nullptr);
    bool any = false;
    EXPECT_TRUE(HasDrop(plain)) << plain.Text();
    EXPECT_FALSE(UsesNeedSligDown(plain, 1001, 2001, &any));
    EXPECT_TRUE(any);
    // Through a timer: no letting it down, and no pulling the lever until it is gone
    NavGraph g;
    g.Build(TrapOverLever(true));
    World world = TrapWorld(true);
    const Domain timed = Domain::Build(g, world, g.NodeAt(12, 200, false), nullptr);
    EXPECT_FALSE(HasDrop(timed)) << timed.Text();
    EXPECT_TRUE(UsesNeedSligDown(timed, 1001, 2001, &any));
    EXPECT_TRUE(any);
    EXPECT_NE(timed.mStart.Get(Key::Mud(2001)), 2);
    // A timer that works some other door is nothing to it
    World elsewhere = TrapWorld(true);
    elsewhere.mEntities[2].mSwitch = 6;
    const Domain other = Domain::Build(g, elsewhere, g.NodeAt(12, 200, false), nullptr);
    EXPECT_FALSE(UsesNeedSligDown(other, 1001, 2001, &any));
    EXPECT_TRUE(any);
    // Seen on the floor under the one it was put on, it has come down
    world.mEntities[1].mLive = true;
    world.mEntities[1].mLiveX = 312;
    world.mEntities[1].mLiveY = 199;
    const Domain down = Domain::Build(g, world, g.NodeAt(12, 200, false), nullptr);
    EXPECT_EQ(down.mStart.Get(Key::Mud(2001)), 2);
    // (not while it is seen where it was put)
    world.mEntities[1].mLiveY = 100;
    const Domain up = Domain::Build(g, world, g.NodeAt(12, 200, false), nullptr);
    EXPECT_NE(up.mStart.Get(Key::Mud(2001)), 2);
}

TEST(BotLookahead, TheDelaysGoFromCoarseToFineAndNoneComesTwice)
{
    std::set<s32> seen;
    for (s32 i = 0; i < Bot::Lookahead::Count(); i++)
    {
        const s32 delay = Bot::Lookahead::Delay(i);
        ASSERT_GE(delay, 0) << i;
        ASSERT_LT(delay, Bot::Lookahead::kWindow) << i;
        ASSERT_EQ(delay % Bot::Lookahead::kFinest, 0) << i;
        ASSERT_TRUE(seen.insert(delay).second) << "delay " << delay << " twice";
    }
    // (every 8th frame of the window, so all of them)
    ASSERT_EQ(static_cast<s32>(seen.size()), Bot::Lookahead::kWindow / Bot::Lookahead::kFinest);
    ASSERT_EQ(Bot::Lookahead::Delay(Bot::Lookahead::Count()), -1);
    ASSERT_EQ(Bot::Lookahead::Delay(-1), -1);
    // The first pass is the coarse one, straight on first; the next halves it
    ASSERT_EQ(Bot::Lookahead::Delay(0), 0);
    ASSERT_EQ(Bot::Lookahead::Delay(1), 32);
    ASSERT_EQ(Bot::Lookahead::Delay(9), 288);
    ASSERT_EQ(Bot::Lookahead::Delay(10), 16);
    ASSERT_EQ(Bot::Lookahead::Delay(11), 48);
    ASSERT_EQ(Bot::Lookahead::Delay(20), 8);
    ASSERT_EQ(Bot::Lookahead::Delay(39), 312);
}

// (a try's failure for these: so long after the save, each at a place of its own unless said otherwise)
static s32 FailedSomewhereElse(Bot::Lookahead::Stretch& stretch, s32 frames)
{
    static s32 place = 0;
    return Bot::Lookahead::Failed(stretch, frames, ++place);
}

TEST(BotLookahead, ATryThatFailedOnceItHadBegunIsFollowedByTheNextDelay)
{
    Bot::Lookahead::Stretch stretch;
    ASSERT_EQ(stretch.mDelay, 0);
    // (straight on, hurt 100 frames in; then held back 32 and hurt 33 in: a frame after it began)
    ASSERT_EQ(FailedSomewhereElse(stretch, 100), 32);
    ASSERT_EQ(stretch.mDelay, 32);
    ASSERT_EQ(FailedSomewhereElse(stretch, 33), 64);
    ASSERT_EQ(stretch.mCeiling, Bot::Lookahead::kWindow + 1);
    // All of them fail: each is given once, then there is none
    s32 given = 3;
    while (FailedSomewhereElse(stretch, 1000) >= 0)
    {
        given++;
    }
    // (of the same buttons again: every coarsest step of the window)
    ASSERT_EQ(given, Bot::Lookahead::kWindow / Bot::Lookahead::kCoarsest);
    ASSERT_EQ(FailedSomewhereElse(stretch, 1000), -1);
    ASSERT_EQ(stretch.mWay, Bot::Lookahead::Way::eSame);
}

TEST(BotLookahead, HurtWhileItStillHeldBackRulesOutEveryDelayThatLong)
{
    Bot::Lookahead::Stretch stretch;
    ASSERT_EQ(FailedSomewhereElse(stretch, 200), 32);
    ASSERT_EQ(FailedSomewhereElse(stretch, 200), 64);
    // Holding back 64, hurt 50 frames in: he had done nothing yet, so 50 and over is no use. The rest of the
    // coarse pass is passed over
    ASSERT_EQ(FailedSomewhereElse(stretch, 50), -1);
    ASSERT_EQ(stretch.mCeiling, 50);
    // and so is it of whatever else is tried
    std::vector<std::pair<Bot::Lookahead::Way, s32>> rest;
    for (s32 delay = Bot::Lookahead::NextWay(stretch); delay >= 0; delay = Bot::Lookahead::NextWay(stretch))
    {
        for (; delay >= 0; delay = FailedSomewhereElse(stretch, 60))
        {
            rest.push_back({stretch.mWay, delay});
        }
    }
    using Way = Bot::Lookahead::Way;
    ASSERT_EQ(rest, (std::vector<std::pair<Way, s32>>{{Way::eAgain, 32}, {Way::eQuiet, 0}, {Way::eQuiet, 32}, {Way::eFast, 0}, {Way::eFast, 32}, {Way::eFine, 16}, {Way::eFine, 48}, {Way::eFine, 8}, {Way::eFine, 24}, {Way::eFine, 40}}));
    // (hurt on the very frame it was to begin counts as while it held back)
    Bot::Lookahead::Stretch other;
    ASSERT_EQ(FailedSomewhereElse(other, 100), 32);
    ASSERT_EQ(FailedSomewhereElse(other, 32), -1);
    ASSERT_EQ(other.mCeiling, 32);
    ASSERT_EQ(Bot::Lookahead::NextWay(other), 0);
    ASSERT_EQ(other.mWay, Way::eQuiet);
}

TEST(BotLookahead, BegunAgainEveryDelayIsTriedOnceMoreButForTheOnesKnownTooLong)
{
    Bot::Lookahead::Stretch stretch;
    ASSERT_EQ(FailedSomewhereElse(stretch, 200), 32);
    ASSERT_EQ(FailedSomewhereElse(stretch, 24), -1);
    ASSERT_EQ(Bot::Lookahead::NextWay(stretch), 0);
    ASSERT_EQ(stretch.mWay, Bot::Lookahead::Way::eQuiet);
    ASSERT_EQ(Bot::Lookahead::Again(stretch), 0);
    ASSERT_EQ(stretch.mRounds, 1);
    ASSERT_EQ(stretch.mDelay, 0);
    ASSERT_EQ(stretch.mWay, Bot::Lookahead::Way::eSame);
    // (24 itself is too long: he was hurt 24 frames in while he held back. No coarse step is under that)
    ASSERT_EQ(FailedSomewhereElse(stretch, 200), -1);
    ASSERT_EQ(Bot::Lookahead::NextWay(stretch), 0);
    ASSERT_EQ(stretch.mWay, Bot::Lookahead::Way::eQuiet);
    ASSERT_EQ(FailedSomewhereElse(stretch, 200), -1);
    ASSERT_EQ(Bot::Lookahead::NextWay(stretch), 0);
    ASSERT_EQ(stretch.mWay, Bot::Lookahead::Way::eFast);
    ASSERT_EQ(FailedSomewhereElse(stretch, 200), -1);
    ASSERT_EQ(Bot::Lookahead::NextWay(stretch), 16);
    ASSERT_EQ(stretch.mWay, Bot::Lookahead::Way::eFine);
    ASSERT_EQ(FailedSomewhereElse(stretch, 200), 8);
    ASSERT_EQ(FailedSomewhereElse(stretch, 200), -1);
    ASSERT_EQ(Bot::Lookahead::NextWay(stretch), -1);
    ASSERT_EQ(Bot::Lookahead::NextWay(stretch), -1);
}

TEST(BotLookahead, TriesThatFailAlikeHoweverLateTheyBeganAreNotAMatterOfWhen)
{
    // Each fails 40 frames after it began (a frame's difference is nothing), at the same place: after the
    // sixth there is no more to try
    Bot::Lookahead::Stretch stretch;
    ASSERT_EQ(Bot::Lookahead::Failed(stretch, 40, 7), 32);
    ASSERT_EQ(Bot::Lookahead::Failed(stretch, 32 + 41, 7), 64);
    ASSERT_EQ(Bot::Lookahead::Failed(stretch, 64 + 39, 7), 96);
    ASSERT_EQ(Bot::Lookahead::Failed(stretch, 96 + 40, 7), 128);
    ASSERT_EQ(Bot::Lookahead::Failed(stretch, 128 + 40, 7), 160);
    ASSERT_EQ(Bot::Lookahead::Failed(stretch, 160 + 40, 7), -1);
    ASSERT_EQ(Bot::Lookahead::Failed(stretch, 160 + 40, 7), -1);
    // (and that is the end of the same thing begun later, however the next one fails)
    ASSERT_EQ(Bot::Lookahead::Failed(stretch, 500, 99), -1);

    // One that failed elsewhere, or two frames sooner after it began: it does depend on when, and the count
    // is from the next one (the first try, which the bot played itself, often fails unlike the rest)
    Bot::Lookahead::Stretch elsewhere;
    Bot::Lookahead::Stretch sooner;
    for (s32 i = 0; i < 5; i++)
    {
        ASSERT_EQ(Bot::Lookahead::Failed(elsewhere, elsewhere.mDelay + 40, i == 2 ? 8 : 7), 32 * (i + 1));
        ASSERT_EQ(Bot::Lookahead::Failed(sooner, sooner.mDelay + (i == 2 ? 38 : 40), 7), 32 * (i + 1));
    }
    // (the sixth try is only the third alike in a row: the ninth is the sixth)
    for (s32 i = 5; i < 8; i++)
    {
        ASSERT_EQ(Bot::Lookahead::Failed(elsewhere, elsewhere.mDelay + 40, 7), 32 * (i + 1));
        ASSERT_EQ(Bot::Lookahead::Failed(sooner, sooner.mDelay + 40, 7), 32 * (i + 1));
    }
    ASSERT_EQ(Bot::Lookahead::Failed(elsewhere, elsewhere.mDelay + 40, 7), -1);
    ASSERT_EQ(Bot::Lookahead::Failed(sooner, sooner.mDelay + 40, 7), -1);

    // Hurt while it still held back says nothing about what it would have done
    Bot::Lookahead::Stretch held;
    for (s32 i = 0; i < 5; i++)
    {
        ASSERT_GE(Bot::Lookahead::Failed(held, held.mDelay + 40, 7), 0);
    }
    ASSERT_EQ(held.mDelay, 160);
    ASSERT_EQ(Bot::Lookahead::Failed(held, 150, 7), -1);
    ASSERT_EQ(held.mAlike, 5);
    ASSERT_EQ(held.mCeiling, 150);

    // Nor do tries that did something else count with these
    Bot::Lookahead::Stretch other;
    for (s32 i = 0; i < 5; i++)
    {
        ASSERT_GE(Bot::Lookahead::Failed(other, other.mDelay + 40, 7), 0);
    }
    ASSERT_EQ(Bot::Lookahead::NextWay(other), 32);
    ASSERT_EQ(Bot::Lookahead::Failed(other, 32 + 40, 7), 64);

    // Begun again with something ruled out, it is counted anew
    Bot::Lookahead::Stretch again;
    for (s32 i = 0; i < 5; i++)
    {
        ASSERT_GE(Bot::Lookahead::Failed(again, again.mDelay + 40, 7), 0);
    }
    ASSERT_EQ(Bot::Lookahead::Again(again), 0);
    ASSERT_EQ(Bot::Lookahead::Failed(again, 40, 7), 32);
}

TEST(BotLookahead, WhenNoMomentGetsItThroughSomethingElseIsTriedAtEachMoment)
{
    using Way = Bot::Lookahead::Way;
    // Every try fails, each somewhere else: what is tried, in order
    Bot::Lookahead::Stretch stretch;
    std::vector<std::pair<Way, s32>> tried;
    s32 delay = FailedSomewhereElse(stretch, 1000);
    for (;;)
    {
        if (delay < 0)
        {
            delay = Bot::Lookahead::NextWay(stretch);
            if (delay < 0)
            {
                break;
            }
        }
        ASSERT_EQ(stretch.mDelay, delay);
        tried.push_back({stretch.mWay, delay});
        delay = FailedSomewhereElse(stretch, 1000);
    }
    const s32 coarse = Bot::Lookahead::kWindow / Bot::Lookahead::kCoarsest;
    // The same buttons and planned anew, at the coarse moments (not straight on again for either: the first try
    // was that); sneaked and run, straight on too; last the same buttons at the moments in between
    ASSERT_EQ(static_cast<s32>(tried.size()), (coarse - 1) * 2 + coarse * 2 + Bot::Lookahead::Count() - coarse);
    ASSERT_EQ(tried[0], (std::pair<Way, s32>{Way::eSame, 32}));
    ASSERT_EQ(tried[coarse - 2], (std::pair<Way, s32>{Way::eSame, 288}));
    ASSERT_EQ(tried[coarse - 1], (std::pair<Way, s32>{Way::eAgain, 32}));
    ASSERT_EQ(tried[2 * coarse - 2], (std::pair<Way, s32>{Way::eQuiet, 0}));
    ASSERT_EQ(tried[3 * coarse - 3], (std::pair<Way, s32>{Way::eQuiet, 288}));
    ASSERT_EQ(tried[3 * coarse - 2], (std::pair<Way, s32>{Way::eFast, 0}));
    ASSERT_EQ(tried[4 * coarse - 2], (std::pair<Way, s32>{Way::eFine, 16}));
    ASSERT_EQ(tried.back(), (std::pair<Way, s32>{Way::eFine, 312}));
    ASSERT_EQ(Bot::Lookahead::NextWay(stretch), -1);
    // Only the tries with the same buttons press what the first try pressed
    ASSERT_TRUE(Bot::Lookahead::Repeats(Way::eSame));
    ASSERT_TRUE(Bot::Lookahead::Repeats(Way::eFine));
    ASSERT_FALSE(Bot::Lookahead::Repeats(Way::eAgain));
    ASSERT_FALSE(Bot::Lookahead::Repeats(Way::eQuiet));
    ASSERT_FALSE(Bot::Lookahead::Repeats(Way::eFast));
}

// One frame of a flying Slig that is flown, as FlierFlight has it: its speed changed by what is held, then moved
static void FlyAFrame(s32& x, s32& y, s32& velX, s32& velY, u32 held)
{
    Bot::FlierFlight::Step(velX, velY, held);
    x += velX;
    y += velY;
}

TEST(BotFlierFlight, FlierFlight_InFoeFire_AtItsLevelEightyInFront)
{
    EXPECT_TRUE(Bot::FlierFlight::InFoeFire(2378, 1125, true, 2303, 1113));
    EXPECT_FALSE(Bot::FlierFlight::InFoeFire(2489, 1126, true, 2305, 1150));
    EXPECT_FALSE(Bot::FlierFlight::InFoeFire(2378, 1125, true, 2460, 1113));
}

TEST(BotFlierFlight, FlierFlight_InFoeFire_UnderAStandOffFoe)
{
    for (const s32 under : {40, 60, 75, 90, 110})
    {
        EXPECT_TRUE(Bot::FlierFlight::InFoeFire(2388, 1125, true, 2308, 1105 + under)) << under;
    }
    EXPECT_FALSE(Bot::FlierFlight::InFoeFire(2388, 1125, true, 2308, 1105 + 125));
}

TEST(BotFlierFlight, FlierFlight_FoeRestX_BrakesAtPointFour)
{
    EXPECT_NEAR(Bot::FlierFlight::FoeRestX(2600, -2458), 2490, 6);
    EXPECT_NEAR(Bot::FlierFlight::FoeRestX(2000, 2458), 2110, 6);
    EXPECT_EQ(Bot::FlierFlight::FoeRestX(2000, 0), 2000);
}

TEST(BotFlierFlight, FlierFlight_FoeAmbushPlace_NinetyFiveOffAndOver)
{
    s32 x = 0;
    s32 y = 0;
    ASSERT_TRUE(Bot::FlierFlight::FoeAmbushPlace(2490, 1126, true, [](s32, s32) { return true; }, x, y));
    EXPECT_GE(x, 2390);
    EXPECT_LE(x, 2398);
    EXPECT_GE(y, 1086);
    EXPECT_LE(y, 1096);
    for (const s32 speed : {500, 570, 640})
    {
        s32 frames = 0;
        s32 burstOff = 0;
        EXPECT_TRUE(Bot::FlierFlight::GrenadeMeetsBox(x, y, false, speed, 2490, 1126, frames, burstOff)) << speed;
        EXPECT_GE(burstOff, 62);
        EXPECT_GE(frames, 11);
        EXPECT_LE(frames, 15);
    }
    // nothing over its level reachable: its level, 85..88 in front
    ASSERT_TRUE(Bot::FlierFlight::FoeAmbushPlace(2490, 1126, true, [](s32, s32 ty) { return ty >= 1106; }, x, y));
    EXPECT_EQ(y, 1106);
    EXPECT_GE(x, 2490 - 88);
    EXPECT_LE(x, 2490 - 85);
    EXPECT_FALSE(Bot::FlierFlight::FoeAmbushPlace(2490, 1126, true, [](s32, s32) { return false; }, x, y));
}

TEST(BotFlierFlight, FlierFlight_GrenadeMeetsBox_NotFromAHundredAndTenAtItsLevel)
{
    for (const s32 speed : {500, 570, 640})
    {
        s32 frames = 0;
        s32 burstOff = 0;
        EXPECT_FALSE(Bot::FlierFlight::GrenadeMeetsBox(2380, 1106, false, speed, 2490, 1126, frames, burstOff)) << speed;
    }
}

static std::vector<Bot::NavLine> FoeTrackL()
{
    std::vector<Bot::NavLine> lines(3);
    lines[0] = {2493, 292, 2455, 375, 8, -1};
    lines[1] = {2455, 375, 2403, 367, 8, -1};
    lines[2] = {2403, 367, 2387, 303, 8, -1};
    return lines;
}

TEST(BotFlierFlight, FlierFlight_FoeStandOff_SteepLineSitsFortyOverHim)
{
    const auto l = FoeTrackL();
    std::vector<std::pair<s32, s32>> at;
    ASSERT_TRUE(Bot::FlierFlight::FoeStandOff(l, 2283, 325, &at));
    ASSERT_EQ(at.size(), 1u);
    EXPECT_GE(at[0].first, 2387);
    EXPECT_LE(at[0].first, 2390);
    EXPECT_NEAR(at[0].second, 305, 1);
    EXPECT_FALSE(Bot::FlierFlight::FoeStandOff(l, 2265, 325, nullptr));
    EXPECT_TRUE(Bot::FlierFlight::FoeStandOff(l, 2316, 327, nullptr));
    EXPECT_FALSE(Bot::FlierFlight::FoeStandOff(l, 2320, 305, nullptr));
}

TEST(BotFlierFlight, FlierFlight_FoeStandOff_GentleLineEightyBeside)
{
    const auto l = FoeTrackL();
    std::vector<std::pair<s32, s32>> at;
    ASSERT_TRUE(Bot::FlierFlight::FoeStandOff(l, 2541, 313, &at));
    EXPECT_EQ(at[0].first, 2461);
    EXPECT_NEAR(at[0].second, 362, 1);
    at.clear();
    ASSERT_TRUE(Bot::FlierFlight::FoeStandOff(l, 2385, 305, &at));
    EXPECT_EQ(at[0].first, 2465);
    std::vector<Bot::NavLine> flat = {{2746, 1116, 2175, 1100, 8, -1}};
    at.clear();
    ASSERT_TRUE(Bot::FlierFlight::FoeStandOff(flat, 2303, 1113, &at));
    bool found = false;
    for (const auto& p : at)
    {
        found = found || (p.first == 2383 && std::abs(p.second - 1106) <= 1);
    }
    EXPECT_TRUE(found);
    // the line ending at 2390: no place at 2383 on it (nor at 2223)
    std::vector<Bot::NavLine> shortLine = {{2746, 1116, 2390, 1105, 8, -1}};
    EXPECT_FALSE(Bot::FlierFlight::FoeStandOff(shortLine, 2303, 1113, nullptr));
}

TEST(BotFlierFlight, FlierFlight_FoeCanHit_NotUnderTheCeilingOfTheCageRoom)
{
    const auto l = FoeTrackL();
    for (s32 x = 2300; x <= 2364; x++)
    {
        EXPECT_FALSE(Bot::FlierFlight::FoeCanHit(l, x, 303)) << x;
        EXPECT_FALSE(Bot::FlierFlight::FoeCanHit(l, x, 308)) << x;
    }
    EXPECT_TRUE(Bot::FlierFlight::FoeCanHit(l, 2308, 327));
    EXPECT_TRUE(Bot::FlierFlight::FoeCanHit(l, 2471, 339));
}

TEST(BotFlierFlight, FlierFlight_FoeThrowPlace_SkipsWhatItCanHit)
{
    const auto l = FoeTrackL();
    const auto always = [](s32, s32) { return true; };
    const auto safe = [&l](s32 x, s32 y) { return !Bot::FlierFlight::FoeCanHit(l, x, y); };
    s32 x = 0;
    s32 y = 0;
    ASSERT_TRUE(Bot::FlierFlight::FoeThrowPlace(2390, 335, true, -1, 80, always, x, y));
    s32 sx = 0;
    s32 sy = 0;
    if (Bot::FlierFlight::FoeThrowPlace(2390, 335, true, -1, 80, always, sx, sy, safe))
    {
        EXPECT_FALSE(Bot::FlierFlight::FoeCanHit(l, sx, sy));
    }
    EXPECT_FALSE(Bot::FlierFlight::FoeThrowPlace(2390, 335, true, -1, 80, always, sx, sy, [](s32, s32) { return false; }));
}

TEST(BotFlierFlight, FlierFlight_FoeTrack_TheLinesOnFromTheNearest)
{
    auto l = FoeTrackL();
    l[0].mNext = 1;
    l[1].mNext = 2;
    l.push_back({0, 0, 50, 0, 8, -1});
    l.push_back({2000, 2000, 2100, 2000, 4, -1});
    EXPECT_EQ(Bot::FlierFlight::FoeTrack(l, 2475, 320).size(), 3u);
}

TEST(BotFlierFlight, FlierFlight_FoeClearPlace_BackOutOfTheBandByTwenty)
{
    const auto l = FoeTrackL();
    const auto air = [](s32 x, s32 y) { return x >= 1700 && y >= (x >= 2300 ? 303 : 323); };
    s32 x = 0;
    s32 y = 0;
    ASSERT_TRUE(Bot::FlierFlight::FoeClearPlace(l, 2285, 329, 2392, air, x, y));
    EXPECT_LE(x, 2260);
    EXPECT_FALSE(Bot::FlierFlight::FoeCanHit(l, x, y));
    EXPECT_FALSE(Bot::FlierFlight::FoeCanHit(l, x + 20, y));
    ASSERT_TRUE(Bot::FlierFlight::FoeClearPlace(l, 2240, 323, 2392, air, x, y));
    EXPECT_EQ(x, 2240);
    EXPECT_EQ(y, 323);
    // a place it was lost at is not clear
    ASSERT_TRUE(Bot::FlierFlight::FoeClearPlace(l, 2240, 323, 2392, air, x, y, [](s32 px, s32) { return px > 2200; }));
    EXPECT_LE(x, 2200);
}

TEST(BotFlierFlight, FlierFlight_FoeCanHit_TheTunnelsMouth)
{
    const auto l = FoeTrackL();
    for (s32 x = 2273; x <= 2299; x++)
    {
        EXPECT_TRUE(Bot::FlierFlight::FoeCanHit(l, x, 323)) << x;
    }
    for (s32 x = 2255; x <= 2267; x++)
    {
        EXPECT_FALSE(Bot::FlierFlight::FoeCanHit(l, x, 323)) << x;
    }
}

TEST(BotFlierFlight, FlierFlight_FoeOverPlace_OverTheBottomOfTheGentleLine)
{
    const auto l = FoeTrackL();
    const auto air = [](s32 x, s32 y) { return x >= 1700 && y >= (x >= 2300 ? 303 : 323); };
    s32 x = 0;
    s32 y = 0;
    s32 sx = 0;
    s32 sy = 0;
    ASSERT_TRUE(Bot::FlierFlight::FoeOverPlace(l, air, x, y, sx, sy));
    EXPECT_GE(x, 2370);
    EXPECT_LE(x, 2396);
    EXPECT_GE(y, 303);
    EXPECT_LE(y, 320);
    EXPECT_GT(sy, y);
    EXPECT_FALSE(Bot::FlierFlight::FoeCanHit(l, x, y));
    for (const s32 speed : {500, 570, 640})
    {
        s32 frames = 0;
        s32 burstOff = 0;
        EXPECT_TRUE(Bot::FlierFlight::GrenadeMeetsBox(x, y, sx < x, speed, sx, sy + Bot::FlierFlight::kBody, frames, burstOff)) << speed;
        EXPECT_GE(burstOff, Bot::FlierFlight::kBurstLeast) << speed;
    }
    // with the ceiling at 300 everywhere (no place at 303..320 that is out of its reach)
    const auto low = [](s32 px, s32 py) { return px >= 1700 && py >= 323; };
    if (Bot::FlierFlight::FoeOverPlace(l, low, x, y, sx, sy))
    {
        EXPECT_GE(y, 323);
        EXPECT_FALSE(Bot::FlierFlight::FoeCanHit(l, x, y));
    }
}

TEST(BotLossRewind, LossRewindKeyIsByPathAndAction)
{
    EXPECT_NE(::Bot::Bot::LossRewindKey(true, 5, 12, "Pull Lever#10000"), ::Bot::Bot::LossRewindKey(true, 5, 12, "Pull Lever#13000"));
    EXPECT_NE(::Bot::Bot::LossRewindKey(true, 5, 12, "Pull Lever#10000"), ::Bot::Bot::LossRewindKey(true, 5, 13, "Pull Lever#10000"));
    EXPECT_EQ(::Bot::Bot::LossRewindKey(true, 5, 12, "Pull Lever#10000"), ::Bot::Bot::LossRewindKey(true, 5, 12, "Pull Lever#10000"));
    EXPECT_EQ(::Bot::Bot::LossRewindKey(false, 5, 12, "Pull Lever#10000"), 0);
}

TEST(BotFlierFlight, FlierFlight_FoeAmbushPlace_NotInItsFire)
{
    s32 x = 0;
    s32 y = 0;
    ASSERT_TRUE(Bot::FlierFlight::FoeAmbushPlace(2490, 1128, true, [](s32, s32) { return true; }, x, y));
    EXPECT_FALSE(Bot::FlierFlight::InFoeFire(2490, 1128, true, x, y));
    for (const s32 speed : {500, 570, 640})
    {
        s32 frames = 0;
        s32 burstOff = 0;
        EXPECT_TRUE(Bot::FlierFlight::GrenadeMeetsBox(x, y, false, speed, 2490, 1128, frames, burstOff)) << speed;
    }
    EXPECT_TRUE(Bot::FlierFlight::InFoeFire(2490, 1128, true, 2396, 1098));
}

TEST(BotLossRewind, Bot_FlierLostAt_NotAPlaceAgain)
{
    const std::vector<std::pair<s32, s32>> lost = {{2308, 327}, {2471, 339}};
    EXPECT_TRUE(::Bot::Bot::PlaceWasLost(lost, 2310, 330));
    EXPECT_TRUE(::Bot::Bot::PlaceWasLost(lost, 2471, 379));
    EXPECT_FALSE(::Bot::Bot::PlaceWasLost(lost, 2308, 400));
    EXPECT_FALSE(::Bot::Bot::PlaceWasLost({}, 2308, 327));
}

TEST(BotFlierFlight, AHeldDirectionSpeedsItUpAndTheFasterItGoesTheMoreItLoses)
{
    s32 velX = 0;
    s32 velY = 0;
    // From rest: 0.7 of a pixel a frame more each frame, and nothing lost under one pixel a frame
    Bot::FlierFlight::Step(velX, velY, Bot::Btn::eRight);
    ASSERT_EQ(velX, 70);
    Bot::FlierFlight::Step(velX, velY, Bot::Btn::eRight);
    ASSERT_EQ(velX, 140);
    // At one whole pixel a frame it loses a quarter of its speed, at two an eighth
    Bot::FlierFlight::Step(velX, velY, Bot::Btn::eRight);
    ASSERT_EQ(velX, 140 + 70 - 35);
    Bot::FlierFlight::Step(velX, velY, Bot::Btn::eRight);
    ASSERT_EQ(velX, 175 + 70 - 43);
    Bot::FlierFlight::Step(velX, velY, Bot::Btn::eRight);
    ASSERT_EQ(velX, 202 + 70 - 25);
    ASSERT_EQ(velY, 0);
    // Held on, it never gets to six pixels a frame: there it is cut to 5.5
    s32 top = 0;
    for (s32 i = 0; i < 100; i++)
    {
        Bot::FlierFlight::Step(velX, velY, Bot::Btn::eRight);
        top = std::max(top, velX);
    }
    ASSERT_GE(top, 550);
    ASSERT_LT(top, 600);
    // The other way it slows down faster than it sped up, and then goes that way
    const s32 before = velX;
    Bot::FlierFlight::Step(velX, velY, Bot::Btn::eLeft);
    ASSERT_LT(velX, before - 70);
    for (s32 i = 0; i < 100; i++)
    {
        Bot::FlierFlight::Step(velX, velY, Bot::Btn::eLeft);
    }
    ASSERT_LE(velX, -500);
    ASSERT_GT(velX, -600);
}

TEST(BotFlierFlight, UpAndDownGoWithLeftAndRightAtSevenTenthsEachAndUpAndLeftWin)
{
    const s32 diagonal = Bot::FlierFlight::kSpeedUp * 707 / 1000;
    struct Case final
    {
        u32 mHeld;
        s32 mX;
        s32 mY;
    };
    const Case cases[] = {
        {Bot::Btn::eUp, 0, -70},
        {Bot::Btn::eDown, 0, 70},
        {Bot::Btn::eLeft, -70, 0},
        {Bot::Btn::eRight, 70, 0},
        {Bot::Btn::eUp | Bot::Btn::eLeft, -diagonal, -diagonal},
        {Bot::Btn::eUp | Bot::Btn::eRight, diagonal, -diagonal},
        {Bot::Btn::eDown | Bot::Btn::eLeft, -diagonal, diagonal},
        {Bot::Btn::eDown | Bot::Btn::eRight, diagonal, diagonal},
        // (both of a pair held: the game asks for up before down and left before right)
        {Bot::Btn::eUp | Bot::Btn::eDown, 0, -70},
        {Bot::Btn::eLeft | Bot::Btn::eRight, -70, 0},
        {0, 0, 0},
    };
    for (const Case& c : cases)
    {
        s32 velX = 0;
        s32 velY = 0;
        Bot::FlierFlight::Step(velX, velY, c.mHeld);
        ASSERT_EQ(velX, c.mX) << c.mHeld;
        ASSERT_EQ(velY, c.mY) << c.mHeld;
    }
}

TEST(BotFlierFlight, LetGoItStopsDeadUnderAPixelAFrameAndCoastsFromOver)
{
    s32 velX = 90;
    s32 velY = -30;
    Bot::FlierFlight::Step(velX, velY, 0);
    ASSERT_EQ(velX, 0);
    ASSERT_EQ(velY, 0);
    s32 dx = 1;
    s32 dy = 1;
    Bot::FlierFlight::Rest(90, -30, dx, dy);
    ASSERT_EQ(dx, 0);
    ASSERT_EQ(dy, 0);

    // From its top speed: what Rest says is what a flight with nothing held comes to
    velX = 550;
    velY = 0;
    Bot::FlierFlight::Rest(velX, velY, dx, dy);
    s32 x = 0;
    s32 y = 0;
    s32 frames = 0;
    while (velX != 0 || velY != 0)
    {
        FlyAFrame(x, y, velX, velY, 0);
        frames++;
    }
    ASSERT_EQ(dx, x);
    ASSERT_EQ(dy, 0);
    // (about twenty frames and fifty pixels)
    ASSERT_GT(frames, 12);
    ASSERT_LT(frames, 30);
    ASSERT_GT(x, 3000);
    ASSERT_LT(x, 7000);
    // And up and to the left as far the other way
    Bot::FlierFlight::Rest(-389, -389, dx, dy);
    ASSERT_LT(dx, -2000);
    ASSERT_EQ(dx, dy);
}

TEST(BotFlierFlight, SteeredItComesToRestAtThePlaceAskedFor)
{
    struct Case final
    {
        s32 mX;
        s32 mY;
        s32 mFrames;
    };
    // (pixels from where it starts, and the frames it may take)
    const Case cases[] = {{200, -150, 90}, {-300, 0, 90}, {0, 260, 80}, {3, 0, 12}, {-40, 35, 40}, {0, 0, 2}};
    for (const Case& c : cases)
    {
        s32 x = 100000;
        s32 y = 50000;
        s32 velX = 0;
        s32 velY = 0;
        const s32 tx = 1000 + c.mX;
        const s32 ty = 500 + c.mY;
        s32 there = -1;
        for (s32 frame = 0; frame < 200; frame++)
        {
            FlyAFrame(x, y, velX, velY, Bot::FlierFlight::Steer(x, y, velX, velY, tx, ty));
            const bool at = velX == 0 && velY == 0 && std::abs(x - tx * 100) <= Bot::FlierFlight::kNear && std::abs(y - ty * 100) <= Bot::FlierFlight::kNear;
            if (at && there < 0)
            {
                there = frame;
            }
            // (and there it stays)
            ASSERT_TRUE(at || there < 0) << c.mX << "," << c.mY << " left at " << frame;
            // It lets go in time: never more than three pixels past the place
            ASSERT_LE((x - tx * 100) * (c.mX >= 0 ? 1 : -1), 300) << c.mX << "," << c.mY << " at " << frame;
            ASSERT_LE((y - ty * 100) * (c.mY >= 0 ? 1 : -1), 300) << c.mX << "," << c.mY << " at " << frame;
        }
        ASSERT_GE(there, 0) << c.mX << "," << c.mY;
        ASSERT_LE(there, c.mFrames) << c.mX << "," << c.mY;
        ASSERT_EQ(velX, 0);
        ASSERT_EQ(velY, 0);
        ASSERT_LE(std::abs(x - tx * 100), Bot::FlierFlight::kNear);
        ASSERT_LE(std::abs(y - ty * 100), Bot::FlierFlight::kNear);
    }
}

TEST(BotFlierFlight, ItsGrenadeRisesALittleAndComesDownFurtherOffTheFurtherItFalls)
{
    // Thrown 5 over the Slig's point at 6 up, a pixel a frame slower each frame: level with the Slig again on
    // the twelfth frame, 90 under it on the twenty-first
    ASSERT_EQ(Bot::FlierFlight::GrenadeFrames(0), 12);
    ASSERT_EQ(Bot::FlierFlight::GrenadeFrames(1), 12);
    ASSERT_EQ(Bot::FlierFlight::GrenadeFrames(2), 13);
    ASSERT_EQ(Bot::FlierFlight::GrenadeFrames(90), 21);
    ASSERT_EQ(Bot::FlierFlight::GrenadeFrames(100), 21);
    ASSERT_EQ(Bot::FlierFlight::GrenadeFrames(101), 22);
    // (5.7 pixels a frame along)
    ASSERT_EQ(Bot::FlierFlight::GrenadeReach(90), 21 * 570 / 100);
    ASSERT_EQ(Bot::FlierFlight::GrenadeReach(0), 12 * 570 / 100);
}

TEST(BotFlierFlight, ItThrowsFromOffTheSligsLevelToEitherSideSoThatTheGrenadeComesDownOnIt)
{
    // A Slig in the middle of a wide floor: from over its head only
    const std::vector<Bot::FlierFlight::Shot> shots = Bot::FlierFlight::Shots(1000, 700, 800, 1200);
    ASSERT_EQ(shots.size(), 6u);
    for (std::size_t i = 0; i < shots.size(); i++)
    {
        const Bot::FlierFlight::Shot& shot = shots[i];
        // Over the Slig's head, facing it, as far to the side as the grenade goes while it falls to the floor
        ASSERT_LE(shot.mY, 700 - Bot::FlierFlight::kOver);
        ASSERT_EQ(shot.mFaceLeft, shot.mX > 1000);
        const s32 reach = Bot::FlierFlight::GrenadeReach(700 - shot.mY);
        ASSERT_EQ(shot.mX + (shot.mFaceLeft ? -reach : reach), 1000);
        ASSERT_EQ(shot.mLandX, 1000);
        ASSERT_EQ(shot.mFrames, Bot::FlierFlight::GrenadeFrames(700 - shot.mY));
        // (from the right, then from the left, at each height: the lowest first)
        ASSERT_EQ(shot.mFaceLeft, i % 2 == 0);
        ASSERT_EQ(shot.mY, 700 - Bot::FlierFlight::kOver - 20 * static_cast<s32>(i / 2));
    }
}

TEST(BotFlierFlight, NearAnEndOfItsFloorTheGrenadeIsFirstThrownUpOverThatEndFromUnderIt)
{
    // The grenade is over a floor 12 over the Slig's point from its fourth frame, and comes down on it on the
    // tenth
    ASSERT_EQ(Bot::FlierFlight::GrenadeFrames(-Bot::FlierFlight::kUnder), 10);
    // (20 over the Slig's point is as high as it gets, on its fifth and sixth frames: down from there on the
    // seventh)
    ASSERT_EQ(Bot::FlierFlight::GrenadeFrames(-20), 7);
    // A Slig on a ledge from 950 to 1040, near both ends: from under the right end, then the left, then from
    // over its head
    const std::vector<Bot::FlierFlight::Shot> shots = Bot::FlierFlight::Shots(1000, 700, 950, 1040);
    ASSERT_EQ(shots.size(), 8u);
    ASSERT_EQ(shots[0].mX, 1040 + Bot::FlierFlight::kOut);
    ASSERT_EQ(shots[0].mY, 700 + Bot::FlierFlight::kUnder);
    ASSERT_TRUE(shots[0].mFaceLeft);
    ASSERT_EQ(shots[0].mFrames, 10);
    // (57 pixels along in ten frames: 17 in from the end)
    ASSERT_EQ(shots[0].mLandX, 1040 + Bot::FlierFlight::kOut - 57);
    ASSERT_EQ(shots[1].mX, 950 - Bot::FlierFlight::kOut);
    ASSERT_EQ(shots[1].mY, 700 + Bot::FlierFlight::kUnder);
    ASSERT_FALSE(shots[1].mFaceLeft);
    ASSERT_EQ(shots[1].mLandX, 950 - Bot::FlierFlight::kOut + 57);
    ASSERT_EQ(shots[2].mY, 700 - Bot::FlierFlight::kOver);
    // From under the floor it may throw from nearer, up to 20 out from the end: its side is 17 from its point.
    // From over the Slig's head there is one place.
    ASSERT_EQ(shots[0].mNearer, Bot::FlierFlight::kOut - Bot::FlierFlight::kOutLeast);
    ASSERT_EQ(shots[1].mNearer, 20);
    ASSERT_EQ(shots[2].mNearer, 0);
    ASSERT_EQ(shots[0].mWaitX, shots[0].mX);
    ASSERT_EQ(shots[0].mWaitY, 700 + Bot::FlierFlight::kWaitUnder);
    ASSERT_EQ(shots[2].mWaitX, shots[2].mX);
    ASSERT_EQ(shots[2].mWaitY, shots[2].mY);

    // Only the end it is near (90 at most)
    ASSERT_EQ(Bot::FlierFlight::Shots(1000, 700, 900, 1090).size(), 7u);
    ASSERT_TRUE(Bot::FlierFlight::Shots(1000, 700, 900, 1090)[0].mFaceLeft);
    ASSERT_EQ(Bot::FlierFlight::Shots(1000, 700, 910, 1091).size(), 7u);
    ASSERT_FALSE(Bot::FlierFlight::Shots(1000, 700, 910, 1091)[0].mFaceLeft);
    ASSERT_EQ(Bot::FlierFlight::Shots(1000, 700, 909, 1091).size(), 6u);
    // And not onto a floor too short for the grenade to come down on
    ASSERT_EQ(Bot::FlierFlight::Shots(1000, 700, 990, 1006).size(), 6u);
    ASSERT_EQ(Bot::FlierFlight::Shots(1000, 700, 990, 1007).size(), 8u);
}

// A column of three screens (375 by 260 each): a floor along the bottom one, where a flying Slig spawner is, and
// on the middle one a ledge from 0 to 240 at 440 with a Slig at 200 and a security orb
static NavInput FlierColumn()
{
    NavInput in;
    in.mLines.push_back(Line(0, 700, 375, 700, 0));
    in.mLines.push_back(Line(0, 440, 240, 440, 0));
    in.mLines.push_back(Line(300, 100, 375, 100, 0));
    return in;
}

static World FlierColumnWorld()
{
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eFlierSpawner, 2001, 188, 600, 212, 624));
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 1001, 188, 420, 212, 444));
    world.mEntities.push_back(MakeEntity(EntityKind::eSecurityOrb, 1002, 300, 300, 324, 324));
    return world;
}

TEST(BotFlierTargets, NothingIsPlannedWithAFlyingSligOfASpawnerThatGaveNoneWhenWaitedFor)
{
    NavGraph g;
    g.Build(FlierColumn());
    World world = FlierColumnWorld();
    const auto fliers = [&g](const World& w)
    {
        const Domain domain = Domain::Build(g, w, g.NodeAt(12, 700, false), nullptr);
        s32 count = 0;
        for (const DomainStep& step : domain.mSteps)
        {
            count += step.mKind == StepKind::eFlierBomb || step.mKind == StepKind::eFlierPull || step.mKind == StepKind::eFlierLock ? 1 : 0;
        }
        return count;
    };
    EXPECT_GT(fliers(world), 0);
    world.mNoFlier.insert(2001);
    EXPECT_EQ(fliers(world), 0);
    // (another spawner's is none of that one's)
    world.mNoFlier.clear();
    world.mNoFlier.insert(2002);
    EXPECT_GT(fliers(world), 0);
}

// AE, saving them, the Brewery: on a path where a flying Slig is had (to bomb Sligs, to pull a lever), the healing ring
// is got only once all of that is done: its spawner's lever lets it out, and it shoots him on his way to the giver.
// Zulag 11: Lever#1004 pulled, then "Get the healing ring from Mudokon#2001" died 8 times and was given up.
TEST(BotFlierTargets, TheBreweryHealingRingWaitsForWhatTheFlyingSligIsHadFor)
{
    NavInput in = FlierColumn();
    in.mIsAe = true;
    in.mSaves = true;
    NavGraph g;
    g.Build(in);
    World world = FlierColumnWorld();
    world.mBrewery = true;
    Entity giver = MakeEntity(EntityKind::eMudokon, 3001, 300, 680, 324, 700);
    giver.mRingGiver = true;
    world.mEntities.push_back(giver);
    const auto check = [&g](const World& w)
    {
        const Domain domain = Domain::Build(g, w, g.NodeAt(12, 700, false), nullptr, false, true);
        std::vector<Goap::Fact> flier;
        const Goap::Action* ring = nullptr;
        for (const Goap::Action& a : domain.mActions)
        {
            const DomainStep* st = a.mTag >= 0 && a.mTag < static_cast<s32>(domain.mSteps.size()) ? &domain.mSteps[a.mTag] : nullptr;
            if (st && st->mKind == StepKind::eFlierBomb && a.mName.rfind("Bomb Sligs", 0) == 0)
            {
                flier.push_back({Key::Switch(World::HazardSwitch(1001)), 1});
            }
            ring = a.mName.rfind("Get the healing ring", 0) == 0 ? &a : ring;
        }
        ASSERT_NE(ring, nullptr) << domain.Text();
        ASSERT_FALSE(flier.empty()) << domain.Text();
        for (const Goap::Fact& f : flier)
        {
            EXPECT_NE(std::find(ring->mPre.begin(), ring->mPre.end(), f), ring->mPre.end()) << domain.Text();
        }
    };
    check(world);
}

// AE, saving them, the Brewery's path 15, Secret 27: the healing ring of Mudokon#3006 only once the Glukkon has said "Do it"
// to the voice lock of switch 113 that drops the sick ones ("Return to the tear extractor machine and talk to the Glukkon
// Voice Lock ... Get Abe to run back to the Mudokons, picking up the yellow chant ring"); not on another path
TEST(BotFlierTargets, SecretTwentySevensRingWaitsForTheVoiceLock)
{
    const auto ringNeeds113 = [](s32 path, u32 giverId)
    {
        NavInput in = FlierColumn();
        in.mIsAe = true;
        in.mSaves = true;
        in.mPath = path;
        NavGraph g;
        g.Build(in);
        World world = FlierColumnWorld();
        world.mBrewery = true;
        Entity giver = MakeEntity(EntityKind::eMudokon, giverId, 300, 680, 324, 700);
        giver.mRingGiver = true;
        world.mEntities.push_back(giver);
        const Domain domain = Domain::Build(g, world, g.NodeAt(12, 700, false), nullptr, false, true);
        for (const Goap::Action& a : domain.mActions)
        {
            if (a.mName.rfind("Get the healing ring", 0) == 0)
            {
                return std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Switch(113), 1}) != a.mPre.end() ? 1 : 0;
            }
        }
        return -1;
    };
    EXPECT_EQ(ringNeeds113(15, 3006), 1);
    EXPECT_EQ(ringNeeds113(14, 3006), 0);
    EXPECT_EQ(ringNeeds113(15, 3001), 0);
}

// AE, saving them, the Brewery's path 15, Secret 27: the floor of 460's Slig furthest right is taken over from the lock's
// floor of 340 once the lock is answered, to shoot the others, and the ring is got only once it is gone ("Get a Slig and
// have him shoot all the others"). Not in another path, nor once it is gone.
TEST(BotFlierTargets, SecretTwentySevensSligIsTakenOverFromTheLocksFloorBeforeTheRing)
{
    const auto build = [](s32 path, bool gone, bool& takeOver, s32& ringNeedsIt)
    {
        NavInput in;
        in.mLines.push_back(Line(475, 460, 2275, 460, 0));
        in.mLines.push_back(Line(1500, 340, 2025, 340, 0));
        in.mIsAe = true;
        in.mSaves = true;
        in.mPath = path;
        NavGraph g;
        g.Build(in);
        World world;
        world.mBrewery = true;
        world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 1003, 525, 440, 549, 460));
        world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 3008, 1450, 440, 1474, 460));
        world.mEntities.back().mGone = gone;
        Entity giver = MakeEntity(EntityKind::eMudokon, 3006, 1325, 440, 1349, 460);
        giver.mRingGiver = true;
        world.mEntities.push_back(giver);
        const Domain domain = Domain::Build(g, world, g.NodeAt(2037, 460, false), nullptr, false, true);
        takeOver = false;
        ringNeedsIt = -1;
        for (const Goap::Action& a : domain.mActions)
        {
            takeOver = takeOver || a.mName.rfind("Take over Slig#3008 and burst it from 1", 0) == 0;
            if (a.mName.rfind("Get the healing ring", 0) == 0)
            {
                ringNeedsIt = std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Mud(3008), 2}) != a.mPre.end() ? 1 : 0;
            }
        }
    };
    bool takeOver = false;
    s32 ringNeedsIt = -1;
    build(15, false, takeOver, ringNeedsIt);
    EXPECT_TRUE(takeOver);
    EXPECT_EQ(ringNeedsIt, 1);
    build(14, false, takeOver, ringNeedsIt);
    EXPECT_FALSE(takeOver);
    EXPECT_EQ(ringNeedsIt, 0);
    build(15, true, takeOver, ringNeedsIt);
    EXPECT_FALSE(takeOver);
    EXPECT_EQ(ringNeedsIt, 0);
}

TEST(BotFlierTargets, ASligUnderASecurityOrbIsOneForTheFlyingSligWithThePlacesToThrowFrom)
{
    const NavInput in = FlierColumn();
    World world = FlierColumnWorld();
    const std::vector<Domain::FlierTarget> targets = Domain::FlierTargets(in, world, world.mEntities[0]);
    ASSERT_EQ(targets.size(), 1u);
    EXPECT_EQ(targets[0].mSlig, 1001u);
    EXPECT_EQ(targets[0].mX, 200);
    EXPECT_EQ(targets[0].mFloorY, 440);
    EXPECT_TRUE(targets[0].mNeeds.empty());
    // From under the right end of its ledge (it is 40 from it; the left end is too far), then from over its head
    // to either side at three heights
    ASSERT_EQ(targets[0].mShots.size(), 7u);
    EXPECT_EQ(targets[0].mShots[0].mX, 240 + FlierFlight::kOut);
    EXPECT_EQ(targets[0].mShots[0].mY, 440 + FlierFlight::kUnder);
    EXPECT_TRUE(targets[0].mShots[0].mFaceLeft);
    EXPECT_EQ(targets[0].mShots[1].mY, 440 - FlierFlight::kOver);

    // Not one he can take over himself (no orb on its screen), one that is dead, one the grenades did not get,
    // or one further from the spawner than a flight
    World noOrb = FlierColumnWorld();
    noOrb.mEntities[2].mY1 = 30;
    noOrb.mEntities[2].mY2 = 54;
    EXPECT_TRUE(Domain::FlierTargets(in, noOrb, noOrb.mEntities[0]).empty());
    World gone = FlierColumnWorld();
    gone.mEntities[1].mGone = true;
    EXPECT_TRUE(Domain::FlierTargets(in, gone, gone.mEntities[0]).empty());
    World killed = FlierColumnWorld();
    killed.mFleechKilled.insert(1001);
    EXPECT_TRUE(Domain::FlierTargets(in, killed, killed.mEntities[0]).empty());
    World given = FlierColumnWorld();
    given.mNoBomb.insert(1001);
    EXPECT_TRUE(Domain::FlierTargets(in, given, given.mEntities[0]).empty());
    // (twice a flight for a Slig, Domain::FlierTargets: Zulag 11's are four screens down from the spawner)
    World far = FlierColumnWorld();
    far.mEntities[0].mX1 += 2500;
    far.mEntities[0].mX2 += 2500;
    EXPECT_TRUE(Domain::FlierTargets(in, far, far.mEntities[0]).empty());
    // (a Slig a spawner makes is not there to be thrown at)
    World spawned = FlierColumnWorld();
    spawned.mEntities[1].mSwitch = 40;
    EXPECT_TRUE(Domain::FlierTargets(in, spawned, spawned.mEntities[0]).empty());
}

TEST(BotFlierTargets, AGrenadeIsNotThrownUpUnderATrapDoorThatIsShut)
{
    // A trap door from the end of the ledge on: the grenade thrown from under the end would come up under it
    NavInput in = FlierColumn();
    NavFeature door;
    door.mKind = FeatureKind::eTrapDoor;
    door.mX1 = 240;
    door.mY1 = 440;
    door.mX2 = 300;
    door.mY2 = 460;
    door.mSwitch = 50;
    door.mStartClosed = true;
    in.mFeatures.push_back(door);
    World world = FlierColumnWorld();
    std::vector<Domain::FlierTarget> targets = Domain::FlierTargets(in, world, world.mEntities[0]);
    ASSERT_EQ(targets.size(), 1u);
    for (const FlierFlight::Shot& shot : targets[0].mShots)
    {
        EXPECT_LE(shot.mY, 440 - FlierFlight::kOver);
    }
    EXPECT_EQ(targets[0].mShots.size(), 6u);
    // Open, it is
    world.mSwitches[50] = 1;
    targets = Domain::FlierTargets(in, world, world.mEntities[0]);
    ASSERT_EQ(targets.size(), 1u);
    ASSERT_EQ(targets[0].mShots.size(), 7u);
    EXPECT_EQ(targets[0].mShots[0].mY, 440 + FlierFlight::kUnder);
}

TEST(BotFlierTargets, WithAnElectricWallByTheOnlyPlaceToThrowFromTheWallIsToBeOffFirst)
{
    // A ceiling over the ledge's screen keeps the flying Slig from over the Slig's head: the place under the end
    // of the ledge is the only one. An electric wall stands 20 from it.
    NavInput in = FlierColumn();
    in.mLines.push_back(Line(0, 400, 375, 400, 3));
    NavFeature wall;
    wall.mKind = FeatureKind::eBarrier;
    wall.mX1 = 288;
    wall.mY1 = 440;
    wall.mX2 = 312;
    wall.mY2 = 520;
    wall.mSwitch = 50;
    wall.mStartClosed = true;
    in.mFeatures.push_back(wall);
    World world = FlierColumnWorld();
    std::vector<Domain::FlierTarget> targets = Domain::FlierTargets(in, world, world.mEntities[0]);
    ASSERT_EQ(targets.size(), 1u);
    EXPECT_TRUE(targets[0].mShots.empty());
    ASSERT_EQ(targets[0].mNeeds.size(), 1u);
    EXPECT_EQ(targets[0].mNeeds[0], (std::pair<s32, s32>{50, 1}));
    // Off: thrown from there as things are
    world.mSwitches[50] = 1;
    targets = Domain::FlierTargets(in, world, world.mEntities[0]);
    ASSERT_EQ(targets.size(), 1u);
    EXPECT_EQ(targets[0].mShots.size(), 1u);
    EXPECT_TRUE(targets[0].mNeeds.empty());
    // A wall no switch turns off: no place at all, and the Slig is not one for the flying Slig
    in.mFeatures[0].mSwitch = 0;
    world.mSwitches[50] = 0;
    EXPECT_TRUE(Domain::FlierTargets(in, world, world.mEntities[0]).empty());
    // And one far from the place is nothing to it
    in.mFeatures[0].mSwitch = 50;
    in.mFeatures[0].mX1 = 340;
    in.mFeatures[0].mX2 = 364;
    targets = Domain::FlierTargets(in, world, world.mEntities[0]);
    ASSERT_EQ(targets.size(), 1u);
    EXPECT_EQ(targets[0].mShots.size(), 1u);
}

TEST(BotFlierTargets, AWayThroughTheAirKeepsToTheScreensThePathHas)
{
    const NavInput in = FlierColumn();
    std::vector<std::pair<s32, s32>> corners;
    // Up the column, round the end of the ledge
    ASSERT_TRUE(Domain::FlierWay(in, false, 200, 600, 100, 300, nullptr, corners));
    ASSERT_FALSE(corners.empty());
    EXPECT_EQ(corners.back(), (std::pair<s32, s32>{100, 300}));
    // To the screen beside the bottom one, where the path has nothing: no
    EXPECT_FALSE(Domain::FlierWay(in, false, 200, 600, 500, 600, nullptr, corners));
    EXPECT_TRUE(corners.empty());
    // With something of the path there, it does
    NavInput wider = in;
    wider.mLines.push_back(Line(375, 700, 750, 700, 0));
    EXPECT_TRUE(Domain::FlierWay(wider, false, 200, 600, 500, 600, nullptr, corners));
    // Not through what is shut
    const std::vector<NavLine> shut{Line(300, 500, 300, 700, 1)};
    EXPECT_FALSE(Domain::FlierWay(wider, false, 200, 600, 500, 600, &shut, corners));
}

TEST(BotFlierFlight, ALeverIsPulledFromACellAndABitToEitherSideOfItFacingIt)
{
    // The lever stands at 2137 on the floor at 460. From its left the flying Slig faces right, 46 from it and 23
    // over the floor; from its right it faces left. It waits where it pulls from.
    const Bot::FlierFlight::Shot left = Bot::FlierFlight::LeverPull(2137, 460, false);
    EXPECT_EQ(left.mX, 2137 - Bot::FlierFlight::kLeverAlong);
    EXPECT_EQ(left.mY, 460 - Bot::FlierFlight::kLeverOver);
    EXPECT_FALSE(left.mFaceLeft);
    EXPECT_EQ(left.mWaitX, left.mX);
    EXPECT_EQ(left.mWaitY, left.mY);
    EXPECT_EQ(left.mNearer, 0);
    const Bot::FlierFlight::Shot right = Bot::FlierFlight::LeverPull(2137, 460, true);
    EXPECT_EQ(right.mX, 2137 + 46);
    EXPECT_EQ(right.mY, 437);
    EXPECT_TRUE(right.mFaceLeft);
    EXPECT_EQ(right.mWaitX, right.mX);
    EXPECT_EQ(right.mWaitY, right.mY);
}

TEST(BotFlierTargets, AWayThroughTheAirKeepsTheFlyingSligsSidesClearOfTheEndsOfFloors)
{
    // A room from 400 to 775 with a ledge from 400 to 600 at 300
    NavInput in;
    in.mLines.push_back(Line(400, 500, 775, 500, 0));
    in.mLines.push_back(Line(400, 20, 775, 20, 3));
    in.mLines.push_back(Line(400, 20, 400, 500, 1));
    in.mLines.push_back(Line(775, 20, 775, 500, 2));
    in.mLines.push_back(Line(400, 300, 600, 300, 0));
    std::vector<std::pair<s32, s32>> corners;
    // Straight up five pixels past the end of the ledge its point is clear of it and its side is not: round, then
    ASSERT_TRUE(Domain::FlierWay(in, false, 605, 400, 605, 200, nullptr, corners));
    EXPECT_GT(corners.size(), 1u);
    s32 out = 0;
    for (const std::pair<s32, s32>& corner : corners)
    {
        out = std::max(out, corner.first);
    }
    EXPECT_GE(out, 620);
    // (25 past it, it goes straight up)
    ASSERT_TRUE(Domain::FlierWay(in, false, 625, 400, 625, 200, nullptr, corners));
    EXPECT_EQ(corners.size(), 1u);

    // With a floor 20 under the ledge there is no flying in under the ledge from beside it: it is 31 high
    in.mLines.push_back(Line(400, 320, 775, 320, 0));
    EXPECT_FALSE(Domain::FlierWay(in, false, 700, 310, 560, 310, nullptr, corners));
    // (along beside the ledge's end at that height it does fly)
    EXPECT_TRUE(Domain::FlierWay(in, false, 700, 310, 640, 310, nullptr, corners));
}

TEST(BotFlierTargets, APlaceToThrowFromIsOneItCanGetUpToAndOnTheSligsOwnScreen)
{
    // A floor from 250 to 300 at 460, between where it would wait under the end of the Slig's ledge (476) and
    // where it would throw from (452): from over the Slig's head only
    NavInput in = FlierColumn();
    in.mLines.push_back(Line(250, 460, 300, 460, 0));
    World world = FlierColumnWorld();
    std::vector<Domain::FlierTarget> targets = Domain::FlierTargets(in, world, world.mEntities[0]);
    ASSERT_EQ(targets.size(), 1u);
    EXPECT_EQ(targets[0].mShots.size(), 6u);
    for (const FlierFlight::Shot& shot : targets[0].mShots)
    {
        EXPECT_LE(shot.mY, 440 - FlierFlight::kOver);
    }

    // A Slig on a ledge at 300, 40 under the top of its screen: over its head is the next screen, where a
    // grenade thrown finds no Slig. From under the end of the ledge only.
    NavInput high;
    high.mLines.push_back(Line(0, 700, 375, 700, 0));
    high.mLines.push_back(Line(0, 300, 240, 300, 0));
    high.mLines.push_back(Line(300, 100, 375, 100, 0));
    World top = FlierColumnWorld();
    top.mEntities[1].mY1 = 280;
    top.mEntities[1].mY2 = 304;
    targets = Domain::FlierTargets(high, top, top.mEntities[0]);
    ASSERT_EQ(targets.size(), 1u);
    ASSERT_EQ(targets[0].mShots.size(), 1u);
    EXPECT_EQ(targets[0].mShots[0].mY, 300 + FlierFlight::kUnder);
}

// The Barracks' boom machine rooms (path 1, screen 12): the ground with its shadows, the middle ledge and the
// top floor with a Slig each, the short platform by the door, and the machine a screen to the left
static NavInput BoomRooms()
{
    NavInput in;
    in.mLines.push_back(Line(25, 1240, 706, 1240, 0));
    in.mLines.push_back(Line(450, 1180, 525, 1180, 0));
    in.mLines.push_back(Line(499, 1120, 725, 1120, 0));
    in.mLines.push_back(Line(601, 1179, 651, 1179, 0));
    in.mLines.push_back(Line(700, 1040, 700, 1260, 2));
    NavFeature shadow;
    shadow.mKind = FeatureKind::eInvisibleZone;
    shadow.mX1 = 349;
    shadow.mY1 = 1178;
    shadow.mX2 = 467;
    shadow.mY2 = 1248;
    in.mFeatures.push_back(shadow);
    return in;
}

static World BoomRoomsWorld()
{
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eRockSack, 13002, 75, 1208, 99, 1244));
    world.mEntities.back().mInputs[1] = 2;
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 12007, 550, 1100, 575, 1120));
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 12006, 476, 1160, 500, 1184));
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 12005, 525, 1220, 550, 1240));
    world.mEntities.push_back(MakeEntity(EntityKind::eSecurityOrb, 12020, 451, 1099, 475, 1123));
    return world;
}

TEST(BotGrenadeTargets, ASligOnAFloorWithNoShadowUnderAnOrbIsOneForAGrenadeFromWhereItComesToLieOnItsFloor)
{
    const NavInput in = BoomRooms();
    const World world = BoomRoomsWorld();
    const std::vector<Domain::GrenadeTarget> targets = Domain::GrenadeTargets(in, world);
    // Not the one on the ground: there are shadows to go by it in
    ASSERT_EQ(targets.size(), 2u);
    EXPECT_EQ(targets[0].mSlig, 12007u);
    EXPECT_EQ(targets[0].mFloorY, 1120);
    EXPECT_EQ(targets[0].mX1, 499);
    EXPECT_EQ(targets[0].mX2, 725);
    // The top floor: from the left end of the middle ledge only (from under the floor it would come back down),
    // lobbed, thrown up or thrown far (it lies where it first comes down: AE's does not bounce on)
    ASSERT_EQ(targets[0].mShots.size(), 3u);
    for (const Domain::GrenadeShot& shot : targets[0].mShots)
    {
        EXPECT_EQ(shot.mX, 462);
        EXPECT_EQ(shot.mY, 1180);
        EXPECT_FALSE(shot.mFaceLeft);
        EXPECT_GE(shot.mLandX, 499);
        EXPECT_GE(shot.mLandX - shot.mX, static_cast<s32>(ThrowArc::kGrenadeKillX));
    }
    EXPECT_EQ(targets[0].mShots[0].mKind, ThrowSpot::eLob);
    EXPECT_EQ(targets[0].mShots[1].mKind, ThrowSpot::eUp);
    EXPECT_EQ(targets[0].mShots[2].mKind, ThrowSpot::eForward);
    // The middle ledge: from the shadow on the ground first
    EXPECT_EQ(targets[1].mSlig, 12006u);
    ASSERT_FALSE(targets[1].mShots.empty());
    EXPECT_TRUE(targets[1].mShots[0].mHidden);
    EXPECT_EQ(targets[1].mShots[0].mX, 387);
    EXPECT_EQ(targets[1].mShots[0].mY, 1240);
    EXPECT_FALSE(targets[1].mShots.back().mHidden);
    for (std::size_t i = 1; i < targets[1].mShots.size(); i++)
    {
        // (the ones from a shadow first, and all of those from there)
        EXPECT_TRUE(targets[1].mShots[i - 1].mHidden || !targets[1].mShots[i].mHidden);
        EXPECT_EQ(targets[1].mShots[i].mHidden, targets[1].mShots[i].mY == 1240 && targets[1].mShots[i].mX - 25 >= 349 && targets[1].mShots[i].mX + 25 <= 467);
        EXPECT_GE(targets[1].mShots[i].mLandX, 450);
        EXPECT_LE(targets[1].mShots[i].mLandX, 525);
    }

    // None with no machine in the path, with no orb on the Slig's screen (he takes it over), or of a Slig that is dead.
    // AO has them too (Zulag 2's path 3: the Slig asleep by the lever of 3450, under a claw)
    World noMachine = BoomRoomsWorld();
    noMachine.mEntities[0].mInputs[1] = 0;
    EXPECT_TRUE(Domain::GrenadeTargets(in, noMachine).empty());
    World noOrb = BoomRoomsWorld();
    noOrb.mEntities[4].mY1 -= 260;
    EXPECT_TRUE(Domain::GrenadeTargets(in, noOrb).empty());
    NavInput ao = BoomRooms();
    ao.mIsAe = false;
    EXPECT_FALSE(Domain::GrenadeTargets(ao, world).empty());
    World dead = BoomRoomsWorld();
    dead.mEntities[1].mGone = true;
    const std::vector<Domain::GrenadeTarget> left = Domain::GrenadeTargets(in, dead);
    ASSERT_EQ(left.size(), 1u);
    EXPECT_EQ(left[0].mSlig, 12006u);
    // With a shadow on the middle ledge its Slig is gone by unseen
    NavInput dark = BoomRooms();
    dark.mFeatures[0].mY1 = 1100;
    dark.mFeatures[0].mX2 = 500;
    const std::vector<Domain::GrenadeTarget> lit = Domain::GrenadeTargets(dark, world);
    ASSERT_EQ(lit.size(), 1u);
    EXPECT_EQ(lit[0].mSlig, 12007u);
}

// AO: a Slig awake on its beat, an orb on its screen, is thrown at though its floor has a shadow: the shadow is a cell or two of
// the floor it walks and shoots along (RuptureFarms' path 16, Slig #9009 by #9008: "when the Slig approaches the left wall toss a
// grenade at him"). One asleep there is still gone by in the shadow, and AE's as before.
TEST(BotGrenadeTargets, AnAoSligAwakeOnAShadowedFloorUnderAnOrbIsOneForAGrenade)
{
    NavInput ao = BoomRooms();
    ao.mIsAe = false;
    const World world = BoomRoomsWorld();
    const auto has = [](const std::vector<Domain::GrenadeTarget>& targets, u32 id)
    {
        for (const Domain::GrenadeTarget& t : targets)
        {
            if (t.mSlig == id)
            {
                return !t.mShots.empty();
            }
        }
        return false;
    };
    EXPECT_TRUE(has(Domain::GrenadeTargets(ao, world), 12005u));
    // (its floor not shut for it: the shadow is gone by in as before)
    for (const Domain::GrenadeTarget& t : Domain::GrenadeTargets(ao, world))
    {
        EXPECT_EQ(t.mShadowed, t.mSlig == 12005u);
    }
    World asleep = BoomRoomsWorld();
    asleep.mEntities[3].mState = 1;
    EXPECT_FALSE(has(Domain::GrenadeTargets(ao, asleep), 12005u));
    EXPECT_FALSE(has(Domain::GrenadeTargets(BoomRooms(), world), 12005u));
}

// AO: a grenade rolled crouched off the end of a ledge down onto the Slig's floor under it. Rupture Farms' path 15, Secret D:
// Slig#13005 under the boom machine's ledge of 8722..8795,694. Measured: thrown standing to the left from that ledge it came
// back off the wall of 8670 and went off on the ledge by him; crouched at 8757 it rolled off the ledge's end, went off at 8751
// on the floor of 794 and the Slig was dead, with him 100 over the blast. Not AE's.
TEST(BotGrenadeTargets, AnAoSligUnderALedgeIsOneForAGrenadeRolledCrouchedOffTheLedgesEnd)
{
    NavInput ao;
    ao.mIsAe = false;
    ao.mCamW = 1024;
    ao.mCamH = 480;
    ao.mLines.push_back(Line(8722, 694, 8795, 694, 0));
    ao.mLines.push_back(Line(8570, 794, 8795, 794, 0));
    ao.mLines.push_back(Line(8795, 576, 8795, 873, 2));
    ao.mLines.push_back(Line(8670, 576, 8670, 705, 1));
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eRockSack, 13003, 8746, 666, 8770, 701));
    world.mEntities.back().mInputs[1] = 2;
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 13005, 8746, 777, 8770, 801));
    world.mEntities.push_back(MakeEntity(EntityKind::eSecurityOrb, 13004, 8521, 638, 8545, 662));
    const auto crouched = [](const std::vector<Domain::GrenadeTarget>& targets)
    {
        s32 count = 0;
        for (const Domain::GrenadeTarget& t : targets)
        {
            for (const Domain::GrenadeShot& shot : t.mShots)
            {
                if (shot.mKind == ThrowSpot::eCrouched)
                {
                    EXPECT_EQ(t.mSlig, 13005u);
                    EXPECT_EQ(shot.mY, 694);
                    EXPECT_TRUE(shot.mFaceLeft);
                    EXPECT_GE(shot.mLandX, 8700);
                    EXPECT_LE(shot.mLandX, 8795);
                    count++;
                }
            }
        }
        return count;
    };
    EXPECT_GT(crouched(Domain::GrenadeTargets(ao, world)), 0);
    NavInput ae = ao;
    ae.mIsAe = true;
    EXPECT_EQ(crouched(Domain::GrenadeTargets(ae, world)), 0);
}

TEST(BotGrenadeTargets, AnOrbIsGotByAGrenadeHeldUntilItGoesOffInTheAirByIt)
{
    // The Barracks' path 7, its top left: a floor at 100 with an orb at 450,40 over it. A grenade that lay on
    // that floor under it went off and the orb was still there.
    EXPECT_FALSE(Domain::BlastGetsOrb(435, 100, 450, 40, false));
    EXPECT_TRUE(Domain::BlastGetsOrb(435, 70, 450, 40, false));
    EXPECT_TRUE(Domain::BlastGetsOrb(450, 30, 450, 40, false));
    EXPECT_TRUE(Domain::BlastGetsOrb(450, -10, 450, 40, false));
    EXPECT_FALSE(Domain::BlastGetsOrb(450, -11, 450, 40, false));
    EXPECT_TRUE(Domain::BlastGetsOrb(435, 90, 450, 40, false));
    EXPECT_FALSE(Domain::BlastGetsOrb(435, 91, 450, 40, false));
    EXPECT_FALSE(Domain::BlastGetsOrb(495, 60, 450, 40, false));
    // (at half scale all of it is half as far)
    EXPECT_FALSE(Domain::BlastGetsOrb(475, 60, 450, 40, true));
    EXPECT_TRUE(Domain::BlastGetsOrb(465, 50, 450, 40, true));

    NavInput in;
    in.mLines.push_back(Line(300, 100, 700, 100, 0));
    NavFeature shadow;
    shadow.mKind = FeatureKind::eInvisibleZone;
    shadow.mX1 = 525;
    shadow.mY1 = 40;
    shadow.mX2 = 600;
    shadow.mY2 = 104;
    in.mFeatures.push_back(shadow);
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eRockSack, 13002, 675, 68, 699, 104));
    world.mEntities.back().mInputs[1] = 2;
    world.mEntities.push_back(MakeEntity(EntityKind::eSecurityOrb, 12020, 450, 40, 474, 64));
    const std::vector<Domain::OrbTarget> targets = Domain::OrbTargets(in, world);
    ASSERT_EQ(targets.size(), 1u);
    EXPECT_EQ(targets[0].mOrb, 12020u);
    ASSERT_FALSE(targets[0].mShots.empty());
    // From the shadow first
    EXPECT_TRUE(targets[0].mShots[0].mHidden);
    EXPECT_EQ(targets[0].mShots[0].mX, 562);
    for (const Domain::OrbShot& shot : targets[0].mShots)
    {
        EXPECT_EQ(shot.mY, 100);
        // Held, and it goes off where the flight has it that many frames sooner: in the air by the orb, and not
        // by him
        EXPECT_GE(shot.mHold, 4);
        // (it comes back off the orb itself)
        const std::vector<ThrowArc::Box> off{ThrowArc::BoxOf(450, 40, false, world.mOrbBox)};
        const ThrowArc::Flight flight = ThrowArc::Grenade(in, shot.mX, shot.mY, false, shot.mFaceLeft, shot.mKind, ThrowArc::kFuse - shot.mHold, &off);
        EXPECT_EQ(flight.mPoints.size(), static_cast<std::size_t>(ThrowArc::kFuse - shot.mHold) + 1);
        EXPECT_EQ(flight.mPoints.back().mX, shot.mAtX);
        EXPECT_EQ(flight.mPoints.back().mY, shot.mAtY);
        EXPECT_LT(shot.mAtY, 100);
        EXPECT_TRUE(Domain::BlastGetsOrb(shot.mAtX, shot.mAtY, 450, 40, false));
        EXPECT_GE(std::abs(shot.mAtX - shot.mX), static_cast<s32>(ThrowArc::kGrenadeKillX));
        EXPECT_EQ(shot.mFaceLeft, shot.mX > 450);
        EXPECT_EQ(shot.mHidden, shot.mX == 562);
    }
    // Not from where he would be in the blast: an orb a hundred over a floor at 500, and a grenade lobbed from 83
    // to the side of it is by it 24 frames on, 91 over the floor
    NavInput low;
    low.mLines.push_back(Line(300, 500, 1000, 500, 0));
    World over = world;
    over.mEntities[1] = MakeEntity(EntityKind::eSecurityOrb, 12020, 600, 400, 624, 424);
    const ThrowArc::Flight lob = ThrowArc::Grenade(low, 512, 500, false, false, ThrowSpot::eLob, 24);
    EXPECT_TRUE(Domain::BlastGetsOrb(lob.mPoints.back().mX, lob.mPoints.back().mY, 600, 400, false));
    const std::vector<Domain::OrbTarget> far = Domain::OrbTargets(low, over);
    ASSERT_EQ(far.size(), 1u);
    ASSERT_FALSE(far[0].mShots.empty());
    // (nor from the floor of the screen under the orb's: the same, an orb at 200 and the floor at 300)
    World above = world;
    above.mEntities[1] = MakeEntity(EntityKind::eSecurityOrb, 12020, 600, 200, 624, 224);
    NavInput lower;
    lower.mLines.push_back(Line(300, 300, 1000, 300, 0));
    for (const Domain::OrbTarget& target : Domain::OrbTargets(lower, above))
    {
        EXPECT_TRUE(target.mShots.empty());
    }
    // (and from the orb's own screen, 375 to 750: off it the orb is not there to be blown up)
    for (const Domain::OrbShot& shot : far[0].mShots)
    {
        EXPECT_EQ(shot.mX / 375, 1);
    }
    for (const Domain::OrbShot& shot : far[0].mShots)
    {
        EXPECT_TRUE(std::abs(shot.mAtX - shot.mX) >= static_cast<s32>(ThrowArc::kGrenadeKillX) || std::abs(shot.mAtY - shot.mY) >= static_cast<s32>(ThrowArc::kGrenadeKillDown) + 30);
    }
    // None with no machine in the path, of an orb that is gone, or in AO
    World noMachine = world;
    noMachine.mEntities[0].mInputs[1] = 0;
    EXPECT_TRUE(Domain::OrbTargets(in, noMachine).empty());
    World gone = world;
    gone.mEntities[1].mGone = true;
    EXPECT_TRUE(Domain::OrbTargets(in, gone).empty());
    NavInput ao = in;
    ao.mIsAe = false;
    EXPECT_TRUE(Domain::OrbTargets(ao, world).empty());
}

TEST(BotGrenadeTargets, ASligWhoseFloorGoesOnUnderAnOrbsScreenAndTheOnesFromALockerAreOnesForAGrenade)
{
    // The Barracks' path 7, its top right: a ledge from one screen on into the next, which has the orb, and a
    // Slig that starts on the first of them: chanted at it runs off under the orb
    NavInput in;
    in.mLines.push_back(Line(987, 100, 1387, 100, 0));
    in.mLines.push_back(Line(537, 100, 887, 100, 0));
    in.mLines.push_back(Line(862, 200, 1462, 200, 0));
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eRockSack, 1000, 601, 68, 625, 104));
    world.mEntities.back().mInputs[1] = 2;
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 2006, 1012, 80, 1036, 104));
    world.mEntities.push_back(MakeEntity(EntityKind::eSecurityOrb, 3007, 1175, 40, 1199, 64));
    std::vector<Domain::GrenadeTarget> targets = Domain::GrenadeTargets(in, world);
    ASSERT_EQ(targets.size(), 1u);
    EXPECT_EQ(targets[0].mSlig, 2006u);
    EXPECT_EQ(targets[0].mFloorY, 100);
    // (thrown onto the stretch on its own screen; all of its floor is told too)
    EXPECT_EQ(targets[0].mX1, 987);
    EXPECT_EQ(targets[0].mX2, 1125);
    EXPECT_EQ(targets[0].mLineX1, 987);
    EXPECT_EQ(targets[0].mLineX2, 1387);
    // Not with the orb a screen further on than its floor goes, on the screen under, or gone
    World further = world;
    further.mEntities[2] = MakeEntity(EntityKind::eSecurityOrb, 3007, 1550, 40, 1574, 64);
    EXPECT_TRUE(Domain::GrenadeTargets(in, further).empty());
    World under = world;
    under.mEntities[2] = MakeEntity(EntityKind::eSecurityOrb, 3007, 1175, 300, 1199, 324);
    EXPECT_TRUE(Domain::GrenadeTargets(in, under).empty());
    World gone = world;
    gone.mEntities[2].mGone = true;
    EXPECT_TRUE(Domain::GrenadeTargets(in, gone).empty());

    // A locker for guns on the floor under, with a Slig about by it that came by its gun there: the locker stands
    // for it, anywhere along that floor, with no orb
    World armed = gone;
    Entity locker = MakeEntity(EntityKind::ePantsLocker, 3004, 1150, 180, 1174, 204);
    locker.mSwitch = World::HazardSwitch(locker.mId);
    armed.mEntities.push_back(locker);
    EXPECT_TRUE(Domain::GrenadeTargets(in, armed).empty());
    SligAt slig;
    slig.mX = 1062;
    slig.mY = 200;
    armed.mSligs.push_back(slig);
    targets = Domain::GrenadeTargets(in, armed);
    ASSERT_EQ(targets.size(), 1u);
    EXPECT_EQ(targets[0].mSlig, 3004u);
    EXPECT_EQ(targets[0].mFloorY, 200);
    EXPECT_EQ(targets[0].mX1, 862);
    EXPECT_EQ(targets[0].mX2, 1462);
    // Not one that is his, asleep, on another floor or far off along it
    armed.mSligs[0].mPossessed = true;
    EXPECT_TRUE(Domain::GrenadeTargets(in, armed).empty());
    armed.mSligs[0].mPossessed = false;
    armed.mSligs[0].mAsleep = true;
    EXPECT_TRUE(Domain::GrenadeTargets(in, armed).empty());
    armed.mSligs[0].mAsleep = false;
    armed.mSligs[0].mY = 100;
    EXPECT_TRUE(Domain::GrenadeTargets(in, armed).empty());
    armed.mSligs[0].mY = 200;
    armed.mSligs[0].mX = 1162 + 601;
    EXPECT_TRUE(Domain::GrenadeTargets(in, armed).empty());
}

TEST(BotDomain, ANakedSligCanGetToAButtonOnItsFloorWithNothingShutBetween)
{
    NavInput in;
    in.mLines.push_back(Line(1100, 200, 1462, 200, 0));
    NavFeature door = Feature(FeatureKind::eBarrier, 1212, 160, 1224, 204);
    door.mSolid = true;
    door.mSwitch = 187;
    door.mStartClosed = true;
    in.mFeatures.push_back(door);
    World world;
    Entity button = MakeEntity(EntityKind::eSligButton, 3000, 1301, 180, 1325, 204);
    button.mSwitch = 187;
    world.mEntities.push_back(button);
    // The door shut: not through it, on either side of it yes
    EXPECT_FALSE(Domain::FloorOpen(in, world, 1162, 1312, 200, false));
    EXPECT_TRUE(Domain::FloorOpen(in, world, 1237, 1312, 200, false));
    EXPECT_TRUE(Domain::FloorOpen(in, world, 1112, 1187, 200, false));
    // (nor is one of the other scale, or on another level, in the way)
    EXPECT_TRUE(Domain::FloorOpen(in, world, 1162, 1312, 200, true));
    EXPECT_TRUE(Domain::FloorOpen(in, world, 1162, 1312, 100, false));
    // No naked Slig: none for the button
    EXPECT_FALSE(Domain::CrawlerFor(in, world, world.mEntities[0]));
    // One about beyond the door: none; one on the button's side: that one
    RockAt out;
    out.mX = 1162;
    out.mY = 200;
    world.mCrawlers.push_back(out);
    EXPECT_FALSE(Domain::CrawlerFor(in, world, world.mEntities[0]));
    RockAt pen;
    pen.mX = 1262;
    pen.mY = 200;
    world.mCrawlers.push_back(pen);
    s32 x = 0;
    EXPECT_TRUE(Domain::CrawlerFor(in, world, world.mEntities[0], &x));
    EXPECT_EQ(x, 1262);
    // (not one on another level or of the other scale)
    world.mCrawlers[1].mY = 100;
    EXPECT_FALSE(Domain::CrawlerFor(in, world, world.mEntities[0]));
    world.mCrawlers[1].mY = 200;
    world.mCrawlers[1].mHalf = true;
    EXPECT_FALSE(Domain::CrawlerFor(in, world, world.mEntities[0]));
    world.mCrawlers[1].mHalf = false;
    // The door open: the one beyond it too (it is the first found)
    world.mSwitches[187] = 1;
    EXPECT_TRUE(Domain::FloorOpen(in, world, 1162, 1312, 200, false));
    EXPECT_TRUE(Domain::CrawlerFor(in, world, world.mEntities[0], &x));
    EXPECT_EQ(x, 1162);
    world.mSwitches[187] = 0;
    // None about (their screen is not there): the ones of the map, where it has them; but not while he has one
    world.mCrawlers.clear();
    world.mEntities.push_back(MakeEntity(EntityKind::eCrawler, 3005, 1225, 180, 1249, 204));
    EXPECT_TRUE(Domain::CrawlerFor(in, world, world.mEntities[0], &x));
    EXPECT_EQ(x, 1237);
    world.mCrawlerMine = true;
    EXPECT_FALSE(Domain::CrawlerFor(in, world, world.mEntities[0]));
    world.mCrawlerMine = false;
    world.mEntities[1].mGone = true;
    EXPECT_FALSE(Domain::CrawlerFor(in, world, world.mEntities[0]));
}

TEST(BotGrenadeTargets, AGrenadeOfAesLiesWhereItComesDownIfItIsPutOnTheFloorToTheLastBit)
{
    // The Barracks' path 7: thrown up and along from 662,100 over a gap onto the floor at 200. Traced in the
    // game: at 968,200 thirty frames on, and it slid to 970 and lay there.
    NavInput in;
    in.mLines.push_back(Line(537, 100, 887, 100, 0));
    in.mLines.push_back(Line(862, 200, 1462, 200, 0));
    const ThrowArc::Flight flight = ThrowArc::Grenade(in, 662, 100, false, false, ThrowSpot::eUp);
    EXPECT_EQ(flight.mPoints[29].mX, 963);
    EXPECT_EQ(flight.mPoints[29].mY, 190);
    EXPECT_EQ(flight.mPoints[30].mX, 968);
    EXPECT_EQ(flight.mPoints[30].mY, 200);
    EXPECT_EQ(flight.mPoints.back().mX, 970);
    EXPECT_EQ(flight.mPoints.back().mY, 200);
    EXPECT_FALSE(flight.mUnder);
    // AO's bounces on
    NavInput ao = in;
    ao.mIsAe = false;
    EXPECT_GT(ThrowArc::Grenade(ao, 662, 100, false, false, ThrowSpot::eUp).mPoints.back().mX, 1050);
    // And AE's too when it is not put on the floor to the last bit (the game works that out in 256ths, cut off):
    // thrown far from 687,100 onto the ledge across at 100, 13 down in the frame it meets it with 5 to go. Traced:
    // it was still on its way along that ledge at 1119.
    in.mLines.push_back(Line(987, 100, 1387, 100, 0));
    const ThrowArc::Flight far = ThrowArc::Grenade(in, 687, 100, false, false, ThrowSpot::eForward);
    EXPECT_EQ(far.mPoints[20].mY, 95);
    // (six 256ths over it)
    EXPECT_EQ(far.mPoints[21].mY, 99);
    EXPECT_GT(far.mPoints.back().mX, 1119);
    EXPECT_EQ(far.mPoints.back().mY, 100);
}

TEST(BotGrenadeTargets, AGrenadeComesBackOffASecurityOrbAndOneThrownFlatGoesUnderIt)
{
    // The Barracks' path 7, its top left: the ledge he throws from, the one across with the Slig at 462, the wall
    // behind it, and the orb at 450,40 between (its box read from the game: 14 left to 15 right, 36 to 10 over
    // where it is). Traced: a grenade lobbed from 537,100 came down past the orb, stopped going left at 457 and
    // lay at 462, not at the 435 it would have got to.
    NavInput in;
    in.mLines.push_back(Line(525, 100, 899, 100, 0));
    in.mLines.push_back(Line(400, 100, 500, 100, 0));
    in.mLines.push_back(Line(425, 20, 425, 217, 1));
    World world;
    const std::vector<ThrowArc::Box> off{ThrowArc::BoxOf(450, 40, false, world.mOrbBox)};
    EXPECT_EQ(off[0].mX1, 436);
    EXPECT_EQ(off[0].mY1, 4);
    EXPECT_EQ(off[0].mX2, 465);
    EXPECT_EQ(off[0].mY2, 30);
    const ThrowArc::Flight free = ThrowArc::Grenade(in, 537, 100, false, true, ThrowSpot::eLob);
    EXPECT_LT(free.mPoints.back().mX, 445);
    const ThrowArc::Flight lob = ThrowArc::Grenade(in, 537, 100, false, true, ThrowSpot::eLob, ThrowArc::kFuse, &off);
    EXPECT_GE(lob.mPoints.back().mX, 455);
    EXPECT_LE(lob.mPoints.back().mX, 465);
    EXPECT_EQ(lob.mPoints.back().mY, 100);
    s32 least = 9999;
    for (const ThrowArc::Point& at : lob.mPoints)
    {
        least = std::min(least, at.mX);
    }
    EXPECT_GE(least, 455);
    // Thrown down it goes under the orb and lies further off, by the Slig
    const ThrowArc::Flight flat = ThrowArc::Grenade(in, 537, 100, false, true, ThrowSpot::eDown, ThrowArc::kFuse, &off);
    EXPECT_GE(flat.mPoints.back().mX, 425);
    EXPECT_LE(flat.mPoints.back().mX, 452);
    EXPECT_EQ(flat.mPoints.back().mY, 100);
    // And that is the throw for the Slig there: from 537, down
    world.mEntities.push_back(MakeEntity(EntityKind::eRockSack, 1000, 601, 68, 625, 104));
    world.mEntities.back().mInputs[1] = 2;
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 1017, 462, 80, 486, 104));
    world.mEntities.push_back(MakeEntity(EntityKind::eSecurityOrb, 1002, 450, 40, 474, 64));
    const std::vector<Domain::GrenadeTarget> targets = Domain::GrenadeTargets(in, world);
    ASSERT_EQ(targets.size(), 1u);
    bool down = false;
    for (const Domain::GrenadeShot& shot : targets[0].mShots)
    {
        down = down || (shot.mX == 537 && shot.mKind == ThrowSpot::eDown && shot.mFaceLeft);
        // (none lobbed from there: that one is the one that comes back)
        EXPECT_FALSE(shot.mX == 537 && shot.mKind == ThrowSpot::eLob);
    }
    EXPECT_TRUE(down);
    // Up under an orb it comes down again off the orb's underside: thrown from 600,300 it is at 641,221 and
    // then 651,215 on its way up to 200, and an orb at 642,224 has its box down to 214 there
    NavInput flatFloor;
    flatFloor.mLines.push_back(Line(300, 300, 900, 300, 0));
    const std::vector<ThrowArc::Box> over{ThrowArc::BoxOf(642, 224, false, world.mOrbBox)};
    s32 top = 9999;
    s32 topFree = 9999;
    for (const ThrowArc::Point& at : ThrowArc::Grenade(flatFloor, 600, 300, false, false, ThrowSpot::eUp, ThrowArc::kFuse, &over).mPoints)
    {
        top = std::min(top, at.mY);
    }
    for (const ThrowArc::Point& at : ThrowArc::Grenade(flatFloor, 600, 300, false, false, ThrowSpot::eUp).mPoints)
    {
        topFree = std::min(topFree, at.mY);
    }
    EXPECT_GE(top, over[0].mY2);
    // (on its way down from the frame it is put back under it)
    const ThrowArc::Flight hit = ThrowArc::Grenade(flatFloor, 600, 300, false, false, ThrowSpot::eUp, ThrowArc::kFuse, &over);
    const ThrowArc::Flight miss = ThrowArc::Grenade(flatFloor, 600, 300, false, false, ThrowSpot::eUp);
    std::size_t first = 0;
    while (first + 1 < hit.mPoints.size() && first < miss.mPoints.size() && hit.mPoints[first].mY == miss.mPoints[first].mY && hit.mPoints[first].mX == miss.mPoints[first].mX)
    {
        first++;
    }
    ASSERT_LT(first + 1, hit.mPoints.size());
    EXPECT_GT(hit.mPoints[first + 1].mY, hit.mPoints[first].mY);
    // (and down from there to the floor)
    EXPECT_EQ(ThrowArc::Grenade(flatFloor, 600, 300, false, false, ThrowSpot::eUp, ThrowArc::kFuse, &over).mPoints.back().mY, 300);
    EXPECT_LT(topFree, over[0].mY2);
    // (at half scale the box is half as big about the orb)
    const ThrowArc::Box small = ThrowArc::BoxOf(450, 40, true, world.mOrbBox);
    EXPECT_EQ(small.mX1, 443);
    EXPECT_EQ(small.mY2, 35);
}

TEST(BotGrenadeTargets, AGrenadeOfAesComesBackDownOffAFloorItFliesUpUnder)
{
    // Lobbed from under the top floor: up under it and down again, not onto it
    const NavInput in = BoomRooms();
    const ThrowArc::Flight under = ThrowArc::Grenade(in, 512, 1180, false, false, ThrowSpot::eLob);
    EXPECT_TRUE(under.mUnder);
    EXPECT_GT(under.mPoints.back().mY, 1120);
    // From clear of it: onto it, to lie there (it bounces, and is not under the floor for that)
    const ThrowArc::Flight clear = ThrowArc::Grenade(in, 462, 1180, false, false, ThrowSpot::eLob);
    EXPECT_FALSE(clear.mUnder);
    EXPECT_EQ(clear.mPoints.back().mY, 1120);
    EXPECT_EQ(clear.mPoints.size(), static_cast<std::size_t>(ThrowArc::kFuse) + 1);
    // AO's goes through
    NavInput ao = BoomRooms();
    ao.mIsAe = false;
    const ThrowArc::Flight through = ThrowArc::Grenade(ao, 512, 1180, false, false, ThrowSpot::eLob);
    EXPECT_FALSE(through.mUnder);
    EXPECT_EQ(through.mPoints.back().mY, 1120);
}

TEST(BotGrenadeTargets, WhereASligThatWalksItsBeatIsSomeFramesOn)
{
    // 2.2 a frame: on along its beat, back from the end, and round again
    EXPECT_EQ(GrenadeSligTask::SligIn(500, false, 500, 700, 50), 610);
    EXPECT_EQ(GrenadeSligTask::SligIn(650, false, 500, 700, 50), 640);
    EXPECT_EQ(GrenadeSligTask::SligIn(650, true, 500, 700, 50), 540);
    EXPECT_EQ(GrenadeSligTask::SligIn(520, true, 500, 700, 50), 590);
    EXPECT_EQ(GrenadeSligTask::SligIn(600, true, 0, 0, 50), 600);
}

TEST(BotGrenadeTargets, NotThrownFromWhereItComesUpUnderAFloorNorFromWhereItsBlastReachesHim)
{
    // A bit of floor over the way the lob from the shadow takes to the middle ledge: it comes up under that and
    // still comes down on the ledge, but where is not known well, so it is not thrown from there
    NavInput in = BoomRooms();
    const World world = BoomRoomsWorld();
    in.mLines.push_back(Line(415, 1100, 440, 1100, 0));
    const ThrowArc::Flight under = ThrowArc::Grenade(in, 387, 1240, false, false, ThrowSpot::eLob);
    ASSERT_TRUE(under.mUnder);
    ASSERT_EQ(under.mPoints.back().mY, 1180);
    for (const Domain::GrenadeTarget& target : Domain::GrenadeTargets(in, world))
    {
        for (const Domain::GrenadeShot& shot : target.mShots)
        {
            EXPECT_FALSE(target.mSlig == 12006 && shot.mX == 387 && shot.mKind == ThrowSpot::eLob && !shot.mFaceLeft);
        }
    }

    // A Slig on a floor high over the ground: lobbed from the ground it comes to lie on that floor less than a
    // blast from over his head, so not from there
    NavInput high;
    high.mLines.push_back(Line(25, 1240, 706, 1240, 0));
    high.mLines.push_back(Line(440, 1100, 600, 1100, 0));
    World over;
    over.mEntities.push_back(MakeEntity(EntityKind::eRockSack, 13002, 75, 1208, 99, 1244));
    over.mEntities.back().mInputs[1] = 2;
    over.mEntities.push_back(MakeEntity(EntityKind::eSlig, 12007, 500, 1080, 524, 1100));
    over.mEntities.push_back(MakeEntity(EntityKind::eSecurityOrb, 12020, 451, 1099, 475, 1123));
    const ThrowArc::Flight nearBy = ThrowArc::Grenade(high, 387, 1240, false, false, ThrowSpot::eLob);
    ASSERT_FALSE(nearBy.mUnder);
    ASSERT_EQ(nearBy.mPoints.back().mY, 1100);
    ASSERT_LT(nearBy.mPoints.back().mX - 387, static_cast<s32>(ThrowArc::kGrenadeKillX));
    // (and with nowhere else to throw from it is not one for a grenade at all)
    EXPECT_TRUE(Domain::GrenadeTargets(high, over).empty());
}

// AO, Rupture Farms' path 15, Secret Area C as the map has it: the ledge of 791 on camera (6,1), a boom machine on it, and
// a screen down (6,2) the floor of 1174 with a Slig on it under a security claw, walled at 6422 and 6747
static NavInput LedgeOverTheNextScreen()
{
    NavInput in = AoInput();
    in.mLines.push_back(Line(6253, 791, 6647, 791, 0));
    in.mLines.push_back(Line(6248, 1174, 6914, 1174, 0));
    in.mLines.push_back(Line(6423, 574, 6423, 889, 1));
    in.mLines.push_back(Line(6422, 1053, 6422, 1317, 1));
    in.mLines.push_back(Line(6747, 526, 6747, 1354, 2));
    return in;
}

TEST(BotThrowArc, AnAoGrenadeThatFallsOutOfTheBottomOfAScreenIsPutOnAtTheTopOfTheOneUnder)
{
    const NavInput in = LedgeOverTheNextScreen();
    // Thrown far from 6587,791 it comes back off the wall at 6747, falls past the ledge's end, skips the gap between the screens
    // (848..1072: CamY_VoidSkipper) and lies on the floor of 1174 by the Slig at 6511. Fallen through the gap it was still in
    // the air when its fuse ran out.
    const ThrowArc::Flight flight = ThrowArc::Grenade(in, 6587, 791, false, false, ThrowSpot::eForward);
    EXPECT_EQ(flight.mPoints.back().mY, 1174);
    EXPECT_NEAR(flight.mPoints.back().mX, 6483, 10);
    for (const ThrowArc::Point& p : flight.mPoints)
    {
        EXPECT_FALSE(p.mY > 848 && p.mY < 1072) << p.mX << "," << p.mY;
    }
    const ThrowArc::Flight through = ThrowArc::Grenade(in, 6587, 791, false, false, ThrowSpot::eForward, ThrowArc::kFuse, nullptr, false);
    EXPECT_LT(through.mPoints.back().mY, 1174);
}

TEST(BotGrenadeTargets, ASligOnTheScreenUnderALedgeIsThrownAtOffTheLedgesEndAndGoneInAfter)
{
    const NavInput in = LedgeOverTheNextScreen();
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eRockSack, 17003, 6498, 664, 6523, 697));
    world.mEntities.back().mInputs[1] = 2;
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 18006, 6499, 1160, 6523, 1184));
    world.mEntities.push_back(MakeEntity(EntityKind::eSecurityOrb, 18007, 6448, 1125, 6472, 1149));
    const std::vector<Domain::GrenadeTarget> targets = Domain::GrenadeTargets(in, world);
    ASSERT_EQ(targets.size(), 1u);
    EXPECT_EQ(targets[0].mSlig, 18006u);
    EXPECT_EQ(targets[0].mFloorY, 1174);
    // From the ledge a screen up only, thrown right (off its end and back off the wall), each to go off by where the map has
    // the Slig, and each one he goes in after (the Slig is not there till he is on its screen)
    ASSERT_FALSE(targets[0].mShots.empty());
    bool far = false;
    for (const Domain::GrenadeShot& shot : targets[0].mShots)
    {
        EXPECT_EQ(shot.mY, 791);
        EXPECT_FALSE(shot.mFaceLeft);
        EXPECT_TRUE(shot.mOffScreen);
        EXPECT_TRUE(shot.mHidden);
        EXPECT_LE(std::abs(shot.mLandX - 6511), Domain::kGrenadeSure - 15);
        far = far || (shot.mX == 6587 && shot.mKind == ThrowSpot::eForward);
    }
    EXPECT_TRUE(far);
    // Not in AE, whose Sligs are there off his screen too
    NavInput ae = in;
    ae.mIsAe = true;
    EXPECT_TRUE(Domain::GrenadeTargets(ae, world).empty());
}

// AO, the Rupture Farms return's path 15, cameras (5,0) and (6,0): Slig#4008 awake on its beat on the floor of 214, and the
// ledge of 214 on the screen to its right, over the gap between the two
TEST(BotGrenadeTargets, AnAoSligThrownAtFromTheNextScreenIsThrownAtFromACellHeCanStopIn)
{
    NavInput in = AoInput();
    in.mLines.push_back(Line(5241, 214, 5888, 214, 0));
    in.mLines.push_back(Line(6264, 214, 6522, 214, 0));
    in.mLines.push_back(Line(5265, 317, 5882, 317, 0));
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eRockSack, 17013, 5473, 663, 5498, 696));
    world.mEntities.back().mInputs[1] = 2;
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 4008, 5473, 192, 5497, 216));
    // From the screen to the right only from 256 into it on: the first cell of a screen, 240 into it, is past its edge (walked
    // to from 6434 he went on over the gap to 5735, onto the Slig's own screen, to and fro until it shot him). From the
    // ledge's cells he can stop in, none goes off by the Slig: no throw at it from there at all.
    for (const Domain::GrenadeTarget& t : Domain::GrenadeTargets(in, world))
    {
        for (const Domain::GrenadeShot& shot : t.mShots)
        {
            EXPECT_GE(shot.mX % in.mCamW, 256) << shot.mX;
            EXPECT_LE(shot.mX % in.mCamW, 624) << shot.mX;
        }
    }
    EXPECT_TRUE(Domain::GrenadeTargets(in, world).empty());
}

// AO, the Rupture Farms return's path 15, camera (6,0): the zone on the ledge of 214 lets out Slig#5008 onto the floor of 313
// under it, which has Slig#4003 along it. The Slig let out is taken over from the ledge as it comes and walked to the other.
TEST(BotDomain, AnAoSligAZoneLetsOutUnderHimIsTakenOverAsItComesToShootTheOthersOfItsFloor)
{
    const auto build = [](s32 zoneY1, s32 zoneY2, s32 abeY)
    {
        NavInput in = AoInput();
        in.mLines.push_back(Line(6264, 214, 6522, 214, 0));
        in.mLines.push_back(Line(6179, 313, 6909, 313, 0));
        NavFeature zone = Feature(FeatureKind::eSwitchZone, 6428, zoneY1, 6521, zoneY2);
        zone.mSwitch = 181;
        zone.mA = 0;
        in.mFeatures.push_back(zone);
        NavGraph g;
        g.Build(in);
        static relive::Path_SligSpawner tlv;
        World world;
        world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 5008, 6351, 291, 6375, 315));
        world.mEntities.back().mSwitch = 181;
        world.mEntities.back().mInputs[0] = 1;
        world.mTlvs.push_back(&tlv);
        world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 4003, 6800, 290, 6824, 314));
        world.mTlvs.push_back(nullptr);
        const Domain d = Domain::Build(g, world, g.NodeAt(6309, abeY, false), nullptr, false, true);
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.find("Walk into the zone of switch 181") == 0 && a.mName.find("take over Slig#5008 it lets out and shoot Slig#4003") != std::string::npos)
            {
                EXPECT_EQ(d.mSteps[a.mTag].mKind, StepKind::eZone);
                EXPECT_EQ(d.mSteps[a.mTag].mTarget, 4004u);
                return true;
            }
        }
        return false;
    };
    EXPECT_TRUE(build(209, 233, 214));
    // Not where it comes down onto his own floor and gets at him there
    EXPECT_FALSE(build(290, 320, 313));
}

// AO, the Rupture Farms return's path 2: the zone of switch 200 lies on four mines, so each cell of it has a hazard. It is
// still set off from a cell with a hazard once that has a region of its own; a cell without one comes first.
TEST(BotDomain, AnAoSwitchZoneOnMinesIsSetOffFromACellWithAHazard)
{
    NavInput in = AoInput();
    in.mLines.push_back(Line(0, 214, 800, 214, 0));
    NavFeature mine = Feature(FeatureKind::eHazard, 380, 190, 460, 214);
    mine.mSwitch = World::HazardSwitch(3004);
    in.mFeatures.push_back(mine);
    NavGraph g;
    g.Build(in);
    NavFeature zone = Feature(FeatureKind::eSwitchZone, 390, 190, 450, 214);
    zone.mSwitch = 200;
    std::vector<s32> regions(g.Nodes().size(), 0);
    const s32 cell = Domain::ZoneTriggerCell(g, regions, zone);
    ASSERT_GE(cell, 0);
    EXPECT_TRUE(g.Nodes()[cell].mHazard);
    // Not where he has no region
    EXPECT_LT(Domain::ZoneTriggerCell(g, std::vector<s32>(g.Nodes().size(), -1), zone), 0);
    // A cell of it with no hazard comes first
    zone.mX2 = 600;
    const s32 clear = Domain::ZoneTriggerCell(g, regions, zone);
    ASSERT_GE(clear, 0);
    EXPECT_FALSE(g.Nodes()[clear].mHazard);
}

// AO, Rupture Farms' path 15, Secret Area B as the map has it: two pits under a ledge of 213, the left one with two mines and
// the right one with five, the middle of which (5636) lies on the hoist down out of the path
static NavInput MinePits()
{
    NavInput in = AoInput();
    in.mLines.push_back(Line(5246, 213, 5451, 213, 0));
    in.mLines.push_back(Line(5499, 213, 5600, 213, 0));
    in.mLines.push_back(Line(5673, 213, 5886, 213, 0));
    in.mLines.push_back(Line(5278, 316, 5873, 316, 0));
    in.mLines.push_back(Line(5699, 220, 5699, 378, 2));
    in.mLines.push_back(Line(5524, 221, 5524, 387, 2));
    in.mLines.push_back(Line(5424, 219, 5424, 377, 1));
    in.mLines.push_back(Line(5573, 220, 5573, 388, 1));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 5495, 215, 5521, 322));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 5423, 212, 5451, 323));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 5576, 214, 5602, 320));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 5670, 214, 5696, 321));
    static const s32 kMines[] = {5624, 5447, 5471, 5649, 5573, 5598, 5674};
    for (u32 i = 0; i < 7; i++)
    {
        NavFeature mine = Feature(FeatureKind::eHazard, kMines[i], 294, kMines[i] + 24, 318);
        mine.mSwitch = World::HazardSwitch(3004 + i);
        in.mFeatures.push_back(mine);
    }
    return in;
}

TEST(BotDomain, AMineInAPitUnderALedgeIsBlownUpFromTheLedgeNotOnlyPastTheOthersAlongItsFloor)
{
    NavGraph g;
    g.Build(MinePits());
    World world;
    for (u32 i = 0; i < 7; i++)
    {
        const NavFeature& f = g.Input().mFeatures[4 + i];
        Entity mine = MakeEntity(EntityKind::eMine, 3004 + i, f.mX1, f.mY1, f.mX2, f.mY2);
        mine.mSwitch = World::HazardSwitch(mine.mId);
        world.mEntities.push_back(mine);
    }
    world.mRocks = 1;
    const s32 start = g.NodeAt(5535, 213, false);
    ASSERT_GE(start, 0);
    const Domain domain = Domain::Build(g, world, start, nullptr);
    // The best place in his region is along the floor from the left pit, past three of the others, which want to be gone first.
    // From the ledge over the pit the lob comes down on it with none in the way: that one is had too, and with one grenade the
    // mine on the hoist is gone.
    const Goap::Plan plan = Goap::Planner::Find(domain.mStart, {{Key::Switch(World::HazardSwitch(3004)), 1}}, domain.mActions);
    ASSERT_TRUE(plan.mFound) << plan.mMiss << "\n" << domain.Text();
    ASSERT_EQ(plan.mSteps.size(), 1u) << domain.Text();
    const DomainStep& blow = domain.mSteps[domain.mActions[plan.mSteps[0]].mTag];
    EXPECT_EQ(blow.mKind, StepKind::eBlow);
    EXPECT_EQ(g.Nodes()[blow.mEdge].mY, 213);
    // (and the one past the others along the floor is still there)
    bool along = false;
    for (const DomainStep& s : domain.mSteps)
    {
        along = along || (s.mKind == StepKind::eBlow && s.mEntity == 3004 && g.Nodes()[s.mEdge].mY == 316);
    }
    EXPECT_TRUE(along) << domain.Text();
}

// ---- Flying mines ----

// A mine as MovingBomb.cpp has it go: round a closed track, from a stand half a pixel a frame faster each frame
// up to its pace, on from one line to the next with what is left of the step
struct TestMine final
{
    std::vector<s32> mXs;
    std::vector<s32> mYs;
    double mPace = 6.734;
    double mSpeed = 0.0;
    double mAlong = 0.0;
    // Its box changes with its animation, which comes round every 8 frames
    bool mPulses = false;
    s32 mTick = 0;

    double Length() const
    {
        double length = 0.0;
        for (std::size_t i = 0; i + 1 < mXs.size(); i++)
        {
            length += std::hypot(static_cast<double>(mXs[i + 1] - mXs[i]), static_cast<double>(mYs[i + 1] - mYs[i]));
        }
        return length;
    }
    void Step()
    {
        mSpeed = std::min(mPace, mSpeed + 0.5);
        mAlong = std::fmod(mAlong + mSpeed, Length());
        mTick++;
    }
    BombCycle::Seen Seen(u32 id) const
    {
        double left = mAlong;
        double x = static_cast<double>(mXs[0]);
        double y = static_cast<double>(mYs[0]);
        for (std::size_t i = 0; i + 1 < mXs.size(); i++)
        {
            const double dx = static_cast<double>(mXs[i + 1] - mXs[i]);
            const double dy = static_cast<double>(mYs[i + 1] - mYs[i]);
            const double side = std::hypot(dx, dy);
            if (left <= side)
            {
                x = static_cast<double>(mXs[i]) + dx * left / side;
                y = static_cast<double>(mYs[i]) + dy * left / side;
                break;
            }
            left -= side;
        }
        BombCycle::Seen seen;
        seen.mId = id;
        seen.mX = static_cast<s32>(x * 256.0);
        seen.mY = static_cast<s32>(y * 256.0);
        seen.mLeft = mPulses ? -9 - mTick % 8 : -11;
        seen.mTop = mPulses ? -24 - (mTick % 8) / 2 : -26;
        seen.mRight = mPulses ? 14 - (mTick % 8) / 2 : 13;
        seen.mBottom = -4;
        return seen;
    }
};

// The second mine of the Barracks' path 5: round a box 125 wide and 120 high
static TestMine BoxMine()
{
    TestMine mine;
    mine.mXs = {3875, 4000, 4000, 3875, 3875};
    mine.mYs = {340, 340, 460, 460, 340};
    return mine;
}

static bool SameBox(const BombCycle::Box& box, const BombCycle::Seen& seen, s32 within)
{
    return std::abs(box.mX1 - (seen.mX / 256 + seen.mLeft)) <= within && std::abs(box.mY1 - (seen.mY / 256 + seen.mTop)) <= within && std::abs(box.mX2 - (seen.mX / 256 + seen.mRight)) <= within && std::abs(box.mY2 - (seen.mY / 256 + seen.mBottom)) <= within;
}

TEST(BotMines, AMineIsToldAheadOnceItHasBeenWatchedRoundItsTrack)
{
    BombCycle cycle;
    TestMine mine = BoxMine();
    s32 knownAt = -1;
    u32 frame = 0;
    for (frame = 1; frame <= 200; frame++)
    {
        mine.Step();
        cycle.Observe(frame, 5, {mine.Seen(7)});
        if (cycle.Known(7) && knownAt < 0)
        {
            knownAt = static_cast<s32>(frame);
        }
    }
    frame--;
    // A lap is 490 pixels at 6.734 a frame: not known before it is up to its pace and has been round once since
    const s32 lap = 490 * 1000 / 6734;
    EXPECT_GT(knownAt, lap);
    EXPECT_LT(knownAt, lap + 40);
    EXPECT_NEAR(cycle.Lap256(7), 490.0 / 6.734 * 256.0, 100.0);
    EXPECT_EQ(cycle.Count(), 1);
    // Where it will be, for laps to come (a lap is no whole number of frames, so this is more than what it did a
    // lap ago)
    for (s32 ahead = 0; ahead <= 400; ahead += 7)
    {
        TestMine then = mine;
        for (s32 i = 0; i < ahead; i++)
        {
            then.Step();
        }
        BombCycle::Box box;
        ASSERT_TRUE(cycle.At(7, ahead, box));
        EXPECT_TRUE(SameBox(box, then.Seen(7), 3)) << ahead << ": " << box.mX1 << "," << box.mY1 << " for " << then.Seen(7).mX / 256 - 11 << "," << then.Seen(7).mY / 256 - 26;
    }
    // A place on its way is met when it is there and not before; one at the other scale never
    const BombCycle::Box onTop{3930, 300, 3950, 345};
    s32 wrong = 0;
    s32 met = 0;
    TestMine then = mine;
    for (s32 ahead = 0; ahead <= 150; ahead++)
    {
        const BombCycle::Seen seen = then.Seen(7);
        const BombCycle::Box real{seen.mX / 256 + seen.mLeft, seen.mY / 256 + seen.mTop, seen.mX / 256 + seen.mRight, seen.mY / 256 + seen.mBottom};
        wrong += cycle.Hits(false, ahead, onTop) != real.Meets(onTop) ? 1 : 0;
        met += real.Meets(onTop) ? 1 : 0;
        EXPECT_FALSE(cycle.Hits(true, ahead, onTop));
        then.Step();
    }
    EXPECT_GT(met, 8);
    EXPECT_LT(met, 40);
    // (a frame either side of when it comes and goes, at most)
    EXPECT_LE(wrong, 4);
    // And how long until then
    const s32 next = cycle.Next(false, onTop, 0, 200);
    ASSERT_GE(next, 0);
    EXPECT_TRUE(cycle.Hits(false, next, onTop));
    EXPECT_FALSE(next > 0 && cycle.Hits(false, next - 1, onTop));
    EXPECT_EQ(cycle.Next(false, BombCycle::Box{3930, 380, 3950, 420}, 0, 200), -1);
    // There is no telling of one that isn't there
    BombCycle::Box none;
    EXPECT_FALSE(cycle.At(8, 0, none));
    EXPECT_FALSE(cycle.Known(8));
}

TEST(BotMines, ItsBoxChangesWithItsAnimationAndThatIsToldAheadToo)
{
    BombCycle cycle;
    TestMine mine = BoxMine();
    mine.mPulses = true;
    u32 frame = 0;
    // Seen for a few frames only: as wide as it has been so far, whenever
    for (frame = 1; frame <= 6; frame++)
    {
        mine.Step();
        cycle.Observe(frame, 5, {mine.Seen(7)});
    }
    {
        BombCycle::Box box;
        ASSERT_TRUE(cycle.At(7, 0, box));
        const s32 x = mine.Seen(7).mX / 256;
        const s32 y = mine.Seen(7).mY / 256;
        EXPECT_EQ(box.mX1, x - 15);
        EXPECT_EQ(box.mX2, x + 14);
        EXPECT_EQ(box.mY1, y - 27);
        EXPECT_EQ(box.mY2, y - 4);
    }
    for (; frame <= 200; frame++)
    {
        mine.Step();
        cycle.Observe(frame, 5, {mine.Seen(7)});
    }
    ASSERT_TRUE(cycle.Known(7));
    // Round its track and round its animation: the box it will have then, not the one it has now
    s32 differs = 0;
    for (s32 ahead = 0; ahead <= 300; ahead++)
    {
        TestMine then = mine;
        for (s32 i = 0; i < ahead; i++)
        {
            then.Step();
        }
        BombCycle::Box box;
        ASSERT_TRUE(cycle.At(7, ahead, box));
        const BombCycle::Seen real = then.Seen(7);
        EXPECT_TRUE(SameBox(box, real, 3)) << ahead;
        // (how wide it is, to the pixel)
        EXPECT_EQ(box.mX2 - box.mX1, real.mRight - real.mLeft) << ahead;
        EXPECT_EQ(box.mY2 - box.mY1, real.mBottom - real.mTop) << ahead;
        differs += real.mLeft != mine.Seen(7).mLeft ? 1 : 0;
    }
    EXPECT_GT(differs, 200);
    // Not seen for a while, its animation is anywhere: as wide as it gets again, until that has come round twice
    for (s32 i = 0; i < 5; i++)
    {
        mine.Step();
    }
    frame += 5;
    cycle.Observe(frame, 5, {mine.Seen(7)});
    for (s32 i = 0; i < 10; i++)
    {
        mine.Step();
        cycle.Observe(++frame, 5, {mine.Seen(7)});
    }
    {
        BombCycle::Box box;
        ASSERT_TRUE(cycle.At(7, 3, box));
        EXPECT_EQ(box.mX2 - box.mX1, 14 + 16);
    }
    for (s32 i = 0; i < 20; i++)
    {
        mine.Step();
        cycle.Observe(++frame, 5, {mine.Seen(7)});
    }
    {
        TestMine then = mine;
        for (s32 i = 0; i < 3; i++)
        {
            then.Step();
        }
        BombCycle::Box box;
        ASSERT_TRUE(cycle.At(7, 3, box));
        EXPECT_EQ(box.mX2 - box.mX1, then.Seen(7).mRight - then.Seen(7).mLeft);
    }
}

TEST(BotMines, ALapOnceWatchedIsKeptWhileTheMineIsOutOfSight)
{
    BombCycle cycle;
    TestMine mine = BoxMine();
    u32 frame = 0;
    for (frame = 1; frame <= 200; frame++)
    {
        mine.Step();
        cycle.Observe(frame, 5, {mine.Seen(7)});
    }
    ASSERT_TRUE(cycle.Known(7));
    const s32 lap = cycle.Lap256(7);
    // Frames missed (a rewind): where it is on its lap is found again, and how it moves a frame later
    for (s32 i = 0; i < 30; i++)
    {
        mine.Step();
    }
    frame += 30;
    cycle.Observe(frame, 5, {mine.Seen(7)});
    EXPECT_FALSE(cycle.Known(7));
    EXPECT_EQ(cycle.Lap256(7), lap);
    mine.Step();
    cycle.Observe(++frame, 5, {mine.Seen(7)});
    EXPECT_TRUE(cycle.Known(7));
    {
        TestMine then = mine;
        for (s32 i = 0; i < 100; i++)
        {
            then.Step();
        }
        BombCycle::Box box;
        ASSERT_TRUE(cycle.At(7, 100, box));
        EXPECT_TRUE(SameBox(box, then.Seen(7), 3));
    }
    // Its screen gone, it is gone; back, it starts from a stand where it was put: on the lap that is known, but
    // not at its pace yet
    for (s32 i = 0; i < 50; i++)
    {
        cycle.Observe(++frame, 5, {});
    }
    EXPECT_EQ(cycle.Count(), 0);
    EXPECT_FALSE(cycle.Known(7));
    EXPECT_FALSE(cycle.Hits(false, 0, BombCycle::Box{3800, 300, 4100, 500}));
    TestMine back = BoxMine();
    back.mAlong = 50.0;
    cycle.Observe(++frame, 5, {back.Seen(7)});
    EXPECT_FALSE(cycle.Known(7));
    s32 knownAfter = -1;
    for (s32 i = 1; i <= 40; i++)
    {
        back.Step();
        cycle.Observe(++frame, 5, {back.Seen(7)});
        if (cycle.Known(7) && knownAfter < 0)
        {
            knownAfter = i;
        }
    }
    // (half a pixel a frame faster each frame up to 6.734: 14 frames)
    EXPECT_GE(knownAfter, 9);
    EXPECT_LE(knownAfter, 15);
    EXPECT_EQ(cycle.Lap256(7), lap);
    {
        TestMine then = back;
        for (s32 i = 0; i < 100; i++)
        {
            then.Step();
        }
        BombCycle::Box box;
        ASSERT_TRUE(cycle.At(7, 100, box));
        EXPECT_TRUE(SameBox(box, then.Seen(7), 3));
    }
    // One that keeps still is known as soon as it has for a while: it is where it is
    TestMine parked = BoxMine();
    parked.mPace = 0.0;
    BombCycle still;
    for (u32 f = 1; f <= static_cast<u32>(BombCycle::kStill); f++)
    {
        still.Observe(f, 5, {parked.Seen(9)});
        EXPECT_FALSE(still.Known(9));
    }
    still.Observe(static_cast<u32>(BombCycle::kStill) + 1, 5, {parked.Seen(9)});
    EXPECT_TRUE(still.Known(9));
    EXPECT_TRUE(still.Hits(false, 500, BombCycle::Box{3870, 320, 3880, 330}));
    EXPECT_FALSE(still.Hits(false, 500, BombCycle::Box{3900, 320, 3910, 330}));
    // Another path: all of it forgotten
    cycle.Observe(++frame, 6, {back.Seen(7)});
    EXPECT_EQ(cycle.Lap256(7), 0);
}

// The track of BoxMine as the map has it (OGData::eLineTypes: 8 is a track), and a mine put on its top side
static NavInput BoxTrack()
{
    NavInput in;
    in.mLines.push_back(Line(3875, 340, 4000, 340, 8));
    in.mLines.push_back(Line(4000, 340, 4000, 460, 8));
    in.mLines.push_back(Line(4000, 460, 3875, 460, 8));
    in.mLines.push_back(Line(3875, 460, 3875, 340, 8));
    in.mFeatures.push_back(Feature(FeatureKind::eFlyingMine, 3925, 330, 3950, 350));
    return in;
}

// A track whose lines lead into a round it then goes on going round (Scrabania's path 7, by the lever at 1389,2216),
// and a mine on its lead that waits for switch 35, going from 4 a frame up to 8 (AO's start and top speeds, x256)
static NavInput LassoTrack()
{
    NavInput in;
    in.mLines.push_back(Line(1000, 100, 1200, 100, 8));
    in.mLines.push_back(Line(1200, 100, 1300, 100, 8));
    in.mLines.push_back(Line(1300, 100, 1300, 200, 8));
    in.mLines.push_back(Line(1300, 200, 1200, 200, 8));
    in.mLines.push_back(Line(1200, 200, 1200, 100, 8));
    NavFeature mine = Feature(FeatureKind::eFlyingMine, 990, 76, 1014, 100);
    mine.mA = 35;
    mine.mB = 1024;
    mine.mC = 2048;
    in.mFeatures.push_back(mine);
    return in;
}

TEST(BotMines, ATrackThatLeadsIntoARoundGoesRoundFromWhereItComesBack)
{
    const std::vector<BombCycle::Track> tracks = BombCycle::Tracks(LassoTrack());
    ASSERT_EQ(tracks.size(), 1u);
    EXPECT_EQ(tracks[0].mXs, (std::vector<s32>{1000, 1200, 1300, 1300, 1200, 1200}));
    EXPECT_EQ(tracks[0].mYs, (std::vector<s32>{100, 100, 100, 200, 200, 100}));
    EXPECT_EQ(tracks[0].mLoopFrom, 1);
    EXPECT_EQ(tracks[0].mWakeSwitch, 35);
    EXPECT_EQ(tracks[0].mStartX, 1014);
    EXPECT_EQ(tracks[0].mStartY, 100);
    // (one that is closed comes round from its first corner; one that doesn't come round, from none)
    EXPECT_EQ(BombCycle::Tracks(BoxTrack())[0].mLoopFrom, 0);
}

TEST(BotMines, AMineASwitchSetsGoingIsWhereItsTrackAndPaceTakeIt)
{
    BombCycle cycle;
    cycle.SetTracks(5, BombCycle::Tracks(LassoTrack()));
    cycle.Observe(1, 5, {});
    cycle.SetSwitch(35, false);
    EXPECT_EQ(cycle.Sleepers(), (std::vector<s32>{35}));
    // Where it waits, as it is set going
    EXPECT_TRUE(cycle.WokenHits(35, false, 0, BombCycle::Box{1010, 80, 1018, 95}));
    EXPECT_FALSE(cycle.WokenHits(35, false, 0, BombCycle::Box{1040, 80, 1050, 95}));
    EXPECT_FALSE(cycle.WokenHits(35, true, 0, BombCycle::Box{1010, 80, 1018, 95}));
    // 30 frames on: up to 8 a frame in the first 8 (50 in all), then 8 a frame: 226 on from 1014, round the corner
    // at 1200 and 40 along the top of the round
    EXPECT_TRUE(cycle.WokenHits(35, false, 30, BombCycle::Box{1236, 80, 1244, 95}));
    EXPECT_FALSE(cycle.WokenHits(35, false, 30, BombCycle::Box{1150, 80, 1160, 95}));
    // Going round for good: 400 round, 50 frames a lap at 8, from frame 30 on
    EXPECT_TRUE(cycle.WokenHits(35, false, 80, BombCycle::Box{1236, 80, 1244, 95}));
    // On: none waits
    cycle.SetSwitch(35, true);
    EXPECT_TRUE(cycle.Sleepers().empty());
}

TEST(BotMines, AMineOnTheLeadOfARoundIsKnownFromTheMapAtItsPace)
{
    BombCycle cycle;
    cycle.SetTracks(5, BombCycle::Tracks(LassoTrack()));
    const auto seen = [](s32 x, s32 y)
    {
        BombCycle::Seen s;
        s.mId = 7;
        s.mX = x * 256;
        s.mY = y * 256;
        s.mLeft = -11;
        s.mTop = -26;
        s.mRight = 13;
        s.mBottom = -2;
        return s;
    };
    // Along its lead at 8 a frame: known once its pace is, without a lap watched
    u32 frame = 1;
    for (s32 k = 0; k < 12; k++)
    {
        cycle.Observe(frame++, 5, {seen(1020 + 8 * k, 100)}, true);
    }
    ASSERT_TRUE(cycle.Known(7));
    EXPECT_EQ(cycle.Lap256(7), 50 * 256);
    // At 1108 now: into the round at 1200 in 11 or 12 frames, then along its top
    BombCycle::Box box;
    ASSERT_TRUE(cycle.At(7, 5, box));
    EXPECT_NEAR((box.mX1 + box.mX2) / 2, 1108 + 40 + 1, 3);
    ASSERT_TRUE(cycle.At(7, 20, box));
    EXPECT_NEAR((box.mX1 + box.mX2) / 2, 1108 + 160 + 1, 3);
    EXPECT_NEAR((box.mY1 + box.mY2) / 2, 100 - 14, 3);
    // and down its right side, never back along the lead
    ASSERT_TRUE(cycle.At(7, 30, box));
    EXPECT_NEAR((box.mX1 + box.mX2) / 2, 1300 + 1, 3);
    for (s32 f = 30; f < 400; f++)
    {
        EXPECT_FALSE(cycle.Hits(false, f, BombCycle::Box{1000, 80, 1150, 95})) << f;
    }
}

TEST(BotMines, WhereAMineCanEverBeIsItsTrackOnTheMap)
{
    NavInput in = BoxTrack();
    // (a floor line through it is no track; a mine by no track stays where it is put; one on a track that does
    // not come round has all of it both ways)
    in.mLines.push_back(Line(3800, 335, 4100, 335, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eFlyingMine, 3000, 100, 3025, 120));
    in.mLines.push_back(Line(2000, 100, 2100, 100, 8));
    in.mLines.push_back(Line(2100, 100, 2100, 200, 8));
    in.mLines.push_back(Line(2100, 200, 2200, 200, 8));
    in.mFeatures.push_back(Feature(FeatureKind::eFlyingMine, 2090, 140, 2110, 160));
    NavFeature small = Feature(FeatureKind::eFlyingMine, 3925, 330, 3950, 350);
    small.mHalf = true;
    in.mFeatures.push_back(small);
    const std::vector<BombCycle::Track> tracks = BombCycle::Tracks(in);
    ASSERT_EQ(tracks.size(), 4u);
    EXPECT_EQ(tracks[0].mXs, (std::vector<s32>{3875, 4000, 4000, 3875, 3875}));
    EXPECT_EQ(tracks[0].mYs, (std::vector<s32>{340, 340, 460, 460, 340}));
    EXPECT_FALSE(tracks[0].mHalf);
    EXPECT_EQ(tracks[1].mXs, (std::vector<s32>{3000}));
    EXPECT_EQ(tracks[1].mYs, (std::vector<s32>{100}));
    EXPECT_EQ(tracks[2].mXs, (std::vector<s32>{2000, 2100, 2100, 2200}));
    EXPECT_EQ(tracks[2].mYs, (std::vector<s32>{100, 100, 200, 200}));
    EXPECT_TRUE(tracks[3].mHalf);

    BombCycle cycle;
    EXPECT_FALSE(cycle.Any());
    cycle.SetTracks(5, tracks);
    EXPECT_TRUE(cycle.HasTracks(5));
    cycle.Observe(1, 5, {});
    EXPECT_TRUE(cycle.Any());
    // Its box is from 11 left of where it is to 13 right, and from 26 to 4 above: a place just clear of that on
    // each side is never met, one a pixel nearer is
    const auto ever = [&cycle](s32 x1, s32 y1, s32 x2, s32 y2)
    {
        return cycle.Ever(false, BombCycle::Box{x1, y1, x2, y2});
    };
    EXPECT_TRUE(ever(3930, 300, 3950, 320));
    EXPECT_FALSE(ever(3930, 337, 3950, 420));
    EXPECT_TRUE(ever(3930, 336, 3950, 420));
    EXPECT_FALSE(ever(3930, 300, 3950, 313));
    EXPECT_TRUE(ever(3930, 300, 3950, 314));
    EXPECT_FALSE(ever(4014, 380, 4030, 400));
    EXPECT_TRUE(ever(4013, 380, 4030, 400));
    EXPECT_FALSE(ever(3840, 380, 3863, 400));
    EXPECT_TRUE(ever(3840, 380, 3864, 400));
    // (the one that stays put, and the track that does not come round)
    EXPECT_TRUE(ever(2990, 80, 3010, 90));
    EXPECT_TRUE(ever(2150, 180, 2160, 190));
    EXPECT_FALSE(ever(2150, 80, 2160, 90));
    // Half the size at the other scale
    EXPECT_TRUE(cycle.Ever(true, BombCycle::Box{4005, 380, 4030, 400}));
    EXPECT_FALSE(cycle.Ever(true, BombCycle::Box{4007, 380, 4030, 400}));
    // No mine on it yet: its screen has not loaded
    const BombCycle::Box onTop{3930, 300, 3950, 345};
    EXPECT_TRUE(cycle.Missing(false, onTop));
    EXPECT_FALSE(cycle.Watching(false, onTop));
    EXPECT_FALSE(cycle.Missing(false, BombCycle::Box{3930, 380, 3950, 420}));
    // One there, and watched: not known until it has been round
    TestMine mine = BoxMine();
    u32 frame = 1;
    for (s32 i = 0; i < 30; i++)
    {
        mine.Step();
        cycle.Observe(++frame, 5, {mine.Seen(7)});
    }
    EXPECT_FALSE(cycle.Missing(false, onTop));
    EXPECT_TRUE(cycle.Watching(false, onTop));
    EXPECT_FALSE(cycle.Watching(false, BombCycle::Box{3930, 380, 3950, 420}));
    EXPECT_FALSE(cycle.Watching(true, onTop));
    for (s32 i = 0; i < 100; i++)
    {
        mine.Step();
        cycle.Observe(++frame, 5, {mine.Seen(7)});
    }
    EXPECT_FALSE(cycle.Missing(false, onTop));
    EXPECT_FALSE(cycle.Watching(false, onTop));
    EXPECT_TRUE(ever(3930, 300, 3950, 320));
    // Out of sight again (its lap is kept): none on the track
    cycle.Observe(++frame, 5, {});
    EXPECT_TRUE(cycle.Missing(false, onTop));
    EXPECT_FALSE(cycle.Watching(false, onTop));
    EXPECT_TRUE(ever(3930, 300, 3950, 320));
    // The tracks are another path's: nothing of them here
    cycle.Observe(++frame, 6, {});
    EXPECT_FALSE(cycle.Any());
    EXPECT_FALSE(cycle.Ever(false, onTop));
    EXPECT_FALSE(cycle.Missing(false, onTop));
}

static std::vector<GoToTask::Body> BodiesOf(const NavGraph& g, const NavEdge* edge, bool rest)
{
    std::vector<s32> path{static_cast<s32>(edge - g.Edges().data())};
    std::vector<GoToTask::Body> out;
    GoToTask::Bodies(g, path, 0, 1, false, rest, out);
    return out;
}

TEST(BotMines, WhereHeIsFrameByFrameOfAHopAndAFallIsAsMeasured)
{
    // A hop over a gap: 10 frames where he stands (leaning back, then far forward), 5 through the air, 9 landing
    {
        NavInput in;
        in.mLines.push_back(Line(0, 100, 200, 100, 0));
        in.mLines.push_back(Line(250, 100, 400, 100, 0));
        NavGraph g;
        g.Build(in);
        const NavEdge* hop = FindEdge(g, g.NodeAt(187, 100, false), g.NodeAt(262, 100, false), EdgeKind::eHop);
        ASSERT_NE(hop, nullptr);
        const std::vector<GoToTask::Body> at = BodiesOf(g, hop, false);
        ASSERT_EQ(at.size(), 24u);
        for (std::size_t i = 0; i < 24; i++)
        {
            EXPECT_EQ(at[i].mX, i < 10 ? 187 : i < 15 ? 187 + 15 * (static_cast<s32>(i) - 9) : 262) << i;
            EXPECT_EQ(at[i].mY, 100) << i;
        }
        // (his box: 23 behind and 19 ahead at first, 45 ahead as he goes off, trailing in the air, 26 landing)
        const BombCycle::Box lean = GoToTask::BombBody(at[0]);
        EXPECT_EQ(lean.mX1, 187 - 23);
        EXPECT_EQ(lean.mX2, 187 + 19);
        EXPECT_EQ(lean.mY1, 100 - 55 - 1);
        EXPECT_EQ(lean.mY2, 99);
        const BombCycle::Box off = GoToTask::BombBody(at[9]);
        EXPECT_EQ(off.mX1, 187 - 14);
        EXPECT_EQ(off.mX2, 187 + 45);
        const BombCycle::Box air = GoToTask::BombBody(at[14]);
        EXPECT_EQ(air.mX1, 262 - 44);
        EXPECT_EQ(air.mX2, 262 + 9);
        const BombCycle::Box land = GoToTask::BombBody(at[20]);
        EXPECT_EQ(land.mX1, 262 - 26);
        EXPECT_EQ(land.mX2, 262 + 26);
        // And a moment standing where it ends: 14 to either side and 53 high
        const std::vector<GoToTask::Body> rested = BodiesOf(g, hop, true);
        ASSERT_EQ(rested.size(), 36u);
        const BombCycle::Box stood = GoToTask::BombBody(rested[30]);
        EXPECT_EQ(stood.mX1, 262 - 14);
        EXPECT_EQ(stood.mX2, 262 + 14);
        EXPECT_EQ(stood.mY1, 100 - 53 - 1);
        // The other way his box is the other way round
        const NavEdge* back = FindEdge(g, g.NodeAt(262, 100, false), g.NodeAt(187, 100, false), EdgeKind::eHop);
        ASSERT_NE(back, nullptr);
        const BombCycle::Box backOff = GoToTask::BombBody(BodiesOf(g, back, false)[9]);
        EXPECT_EQ(backOff.mX1, 262 - 45);
        EXPECT_EQ(backOff.mX2, 262 + 14);
    }
    // A hop down 100 (the Barracks' path 5, off 4337,340 to the left): level for those 5, then down faster and
    // faster for 6, a cell further out
    {
        NavInput in;
        in.mLines.push_back(Line(4325, 340, 4525, 340, 0));
        in.mLines.push_back(Line(4025, 440, 4250, 440, 0));
        NavGraph g;
        g.Build(in);
        const NavEdge* hop = FindEdge(g, g.NodeAt(4337, 340, false), g.NodeAt(4237, 440, false), EdgeKind::eHop);
        ASSERT_NE(hop, nullptr) << g.Text();
        const std::vector<GoToTask::Body> at = BodiesOf(g, hop, false);
        ASSERT_EQ(at.size(), 30u);
        EXPECT_EQ(at[9].mX, 4337);
        EXPECT_EQ(at[14].mX, 4262);
        EXPECT_EQ(at[14].mY, 340);
        EXPECT_EQ(at[15].mY, 345);
        EXPECT_EQ(at[17].mY, 340 + (90 + 207) / 10);
        EXPECT_LT(at[17].mX, 4262);
        EXPECT_GT(at[17].mX, 4237);
        EXPECT_EQ(at[20].mX, 4237);
        EXPECT_EQ(at[20].mY, 440);
        EXPECT_EQ(at[29].mY, 440);
    }
    // Walked off an edge: 6 frames on the floor, down 0.9 t squared, 10 on his feet again
    {
        NavInput in;
        in.mLines.push_back(Line(0, 100, 200, 100, 0));
        in.mLines.push_back(Line(0, 200, 400, 200, 0));
        NavGraph g;
        g.Build(in);
        const NavEdge* fall = FindEdge(g, g.NodeAt(187, 100, false), g.NodeAt(212, 200, false), EdgeKind::eFall);
        ASSERT_NE(fall, nullptr) << g.Text();
        const std::vector<GoToTask::Body> at = BodiesOf(g, fall, false);
        ASSERT_EQ(at.size(), 27u);
        EXPECT_EQ(at[5].mY, 100);
        EXPECT_EQ(at[5].mX, 199);
        EXPECT_EQ(at[10].mX, 212);
        EXPECT_EQ(at[11].mY, 100 + 9 * 25 / 10);
        EXPECT_EQ(at[16].mY, 190);
        EXPECT_EQ(at[17].mY, 200);
        EXPECT_EQ(at[26].mY, 200);
        // (wider and higher in the air)
        EXPECT_EQ(GoToTask::BombBody(at[11]).mX1, at[11].mX - 35);
        EXPECT_EQ(GoToTask::BombBody(at[11]).mY1, at[11].mY - 64 - 1);
        EXPECT_EQ(GoToTask::BombBody(at[20]).mX1, 212 - 26);
    }
    // A hop up to a ledge: off as any hop, 3 level and 6 up to it, 3 hung under it on the side he came from, then
    // 23 pulling himself up, his box over the ledge long before he stands on it
    {
        NavInput in;
        in.mLines.push_back(Line(475, 960, 575, 960, 0));
        in.mLines.push_back(Line(300, 880, 450, 880, 0));
        NavFeature edge = Feature(FeatureKind::eEdge, 425, 880, 449, 904);
        edge.mA = 1;
        edge.mDir = 0;
        in.mFeatures.push_back(edge);
        NavGraph g;
        g.Build(in);
        const NavEdge* hop = FindEdge(g, g.NodeAt(487, 960, false), g.NodeAt(437, 880, false), EdgeKind::eHop);
        ASSERT_NE(hop, nullptr) << g.Text();
        const std::vector<GoToTask::Body> at = BodiesOf(g, hop, false);
        ASSERT_EQ(at.size(), 45u);
        EXPECT_EQ(at[9].mX, 487);
        EXPECT_EQ(at[12].mX, 487 - 19);
        EXPECT_EQ(at[12].mY, 960);
        EXPECT_EQ(at[18].mX, 448);
        EXPECT_EQ(at[18].mY, 889);
        const BombCycle::Box hung = GoToTask::BombBody(at[20]);
        EXPECT_EQ(hung.mX1, 437 - 6);
        EXPECT_EQ(hung.mX2, 437 + 27);
        EXPECT_EQ(hung.mY1, 880 + 4);
        EXPECT_EQ(hung.mY2, 880 + 64);
        const BombCycle::Box pulling = GoToTask::BombBody(at[30]);
        EXPECT_EQ(pulling.mY1, 880 - 37);
        EXPECT_EQ(pulling.mY2, 880 + 33);
        const BombCycle::Box up = GoToTask::BombBody(at[44]);
        EXPECT_EQ(up.mY1, 880 - 54);
        EXPECT_EQ(up.mY2, 880 + 10);
    }
}

// A floor with a mine that goes up and down through it at 400: down to `bottom`
static TestMine ShaftMine(s32 bottom)
{
    TestMine mine;
    mine.mXs = {400, 409, 409, 400, 400};
    mine.mYs = {-60, -60, bottom, bottom, -60};
    mine.mPace = 3.5;
    return mine;
}

static BombCycle Watched(TestMine& mine, u32& frame)
{
    BombCycle cycle;
    BombCycle::Track track;
    track.mXs = mine.mXs;
    track.mYs = mine.mYs;
    cycle.SetTracks(5, {track});
    for (frame = 1; frame <= 300; frame++)
    {
        mine.Step();
        cycle.Observe(frame, 5, {mine.Seen(7)});
    }
    frame--;
    return cycle;
}

TEST(BotMines, TheWayIsGoneFromOnePlaceNoMineReachesToTheNextWhenAllOfItFitsInBetween)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 800, 100, 0));
    NavGraph g;
    g.Build(in);
    TestMine mine = ShaftMine(79);
    u32 frame = 0;
    BombCycle cycle = Watched(mine, frame);
    ASSERT_TRUE(cycle.Known(7));
    // The two cells it comes down through are no place to wait, standing or crouched; the ones either side are
    bool duck = true;
    EXPECT_TRUE(GoToTask::BombStop(g, cycle, g.NodeAt(362, 100, false), duck));
    EXPECT_FALSE(duck);
    EXPECT_FALSE(GoToTask::BombStop(g, cycle, g.NodeAt(387, 100, false), duck));
    EXPECT_FALSE(GoToTask::BombStop(g, cycle, g.NodeAt(412, 100, false), duck));
    EXPECT_TRUE(GoToTask::BombStop(g, cycle, g.NodeAt(437, 100, false), duck));
    EXPECT_FALSE(duck);
    // One that stops 15 higher goes over a crouched man
    {
        TestMine high = ShaftMine(64);
        u32 f = 0;
        const BombCycle over = Watched(high, f);
        EXPECT_TRUE(GoToTask::BombStop(g, over, g.NodeAt(387, 100, false), duck));
        EXPECT_TRUE(duck);
        EXPECT_TRUE(GoToTask::BombStop(g, over, g.NodeAt(362, 100, false), duck));
        EXPECT_FALSE(duck);
        // (and one rolled under: any time)
        std::vector<s32> under;
        ASSERT_TRUE(g.FindPath(g.NodeAt(362, 100, false), g.NodeAt(437, 100, false), nullptr, under));
        for (s32 later = 0; later < 90; later++)
        {
            EXPECT_TRUE(GoToTask::BombsClear(g, over, under, under.size(), true, 0, later)) << later;
        }
    }

    // Through: three cells at a walk and a moment at the end, 47 frames in which it has to be up out of the way
    std::vector<s32> path;
    ASSERT_TRUE(g.FindPath(g.NodeAt(362, 100, false), g.NodeAt(437, 100, false), nullptr, path));
    ASSERT_EQ(path.size(), 3u);
    std::vector<GoToTask::Body> bodies;
    GoToTask::Bodies(g, path, 0, path.size(), false, true, bodies);
    ASSERT_EQ(bodies.size(), 47u);
    // (and the two frames it takes him to start on it, standing where he is)
    {
        GoToTask::Body standing;
        standing.mX = 362;
        standing.mY = 100;
        bodies.insert(bodies.begin(), 2, standing);
    }
    s32 clear = 0;
    s32 firstClear = -1;
    for (s32 later = 0; later < 85; later++)
    {
        const bool now = GoToTask::BombsClear(g, cycle, path, path.size(), false, 0, later);
        clear += now ? 1 : 0;
        firstClear = now && firstClear < 0 ? later : firstClear;
        // What it says is so: the mine as it then goes meets him on no frame of the way, or does on one
        TestMine then = mine;
        for (s32 i = 0; i < later; i++)
        {
            then.Step();
        }
        // (or he a frame later than that)
        bool met = false;
        bool metLate = false;
        for (const GoToTask::Body& body : bodies)
        {
            const BombCycle::Seen seen = then.Seen(7);
            const BombCycle::Box real{seen.mX / 256 + seen.mLeft, seen.mY / 256 + seen.mTop, seen.mX / 256 + seen.mRight, seen.mY / 256 + seen.mBottom};
            met = met || real.Meets(GoToTask::BombBody(body));
            then.Step();
            const BombCycle::Seen next = then.Seen(7);
            const BombCycle::Box after{next.mX / 256 + next.mLeft, next.mY / 256 + next.mTop, next.mX / 256 + next.mRight, next.mY / 256 + next.mBottom};
            metLate = metLate || after.Meets(GoToTask::BombBody(body));
        }
        if (now)
        {
            EXPECT_FALSE(met) << later;
            EXPECT_FALSE(metLate) << later;
        }
        else
        {
            EXPECT_TRUE(met || metLate) << later;
        }
    }
    // (a lap is 85 frames; it is low enough to meet him for some 20 of them, and he is in its way for some 30
    // of his 47)
    EXPECT_GT(clear, 15);
    EXPECT_LT(clear, 45);
    ASSERT_GE(firstClear, 0);
    // Standing where he is first, it is as if it were that much later
    for (s32 later = 0; later < 60; later += 3)
    {
        EXPECT_EQ(GoToTask::BombsClear(g, cycle, path, path.size(), false, 20, later), GoToTask::BombsClear(g, cycle, path, path.size(), false, 0, later + 20)) << later;
    }
    // And what it says of later is what it says then
    for (s32 later = 1; later <= 40; later++)
    {
        const bool said = GoToTask::BombsClear(g, cycle, path, path.size(), false, 0, later);
        BombCycle then = cycle;
        TestMine moved = mine;
        for (s32 i = 0; i < later; i++)
        {
            moved.Step();
            then.Observe(frame + 1 + static_cast<u32>(i), 5, {moved.Seen(7)});
        }
        if (then.Known(7))
        {
            EXPECT_EQ(GoToTask::BombsClear(g, then, path, path.size(), false, 0, 0), said) << later;
        }
    }
    // Only the first cell of it: the mine is no matter there
    EXPECT_TRUE(GoToTask::BombsClear(g, cycle, std::vector<s32>{}, 0, false, 0, 0));
}

TEST(BotNav, AnOpenTrapDoorIsHoppedOverAndNotFallenThroughIntoADeathDrop)
{
    // The Barracks' path 5: floors with trap doors between them, open until a lever shuts them, a death drop
    // under all of it and a floor below that (which nobody comes down to alive)
    NavInput in;
    in.mLines.push_back(Line(0, 100, 200, 100, 0));
    in.mLines.push_back(Line(250, 100, 400, 100, 0));
    in.mLines.push_back(Line(0, 240, 400, 240, 0));
    NavFeature trap = Feature(FeatureKind::eTrapDoor, 200, 100, 250, 120);
    trap.mSwitch = 7;
    trap.mStartClosed = false;
    in.mFeatures.push_back(trap);
    {
        NavGraph g;
        g.Build(in);
        const s32 before = g.NodeAt(187, 100, false);
        const s32 after = g.NodeAt(262, 100, false);
        const s32 on = g.NodeAt(212, 100, false);
        ASSERT_GE(on, 0);
        ASSERT_EQ(g.Nodes()[on].mTrapDoor, 0);
        // Over it either way, while it is open (its switch off: it starts open); shut it is walked over
        const NavEdge* hop = FindEdge(g, before, after, EdgeKind::eHop);
        ASSERT_NE(hop, nullptr) << g.Text();
        s32 sw = 0;
        s32 value = -1;
        ASSERT_TRUE(g.Condition(*hop, &sw, &value));
        EXPECT_EQ(sw, 7);
        EXPECT_EQ(value, 0);
        const NavEdge* back = FindEdge(g, after, before, EdgeKind::eHop);
        ASSERT_NE(back, nullptr);
        ASSERT_TRUE(g.Condition(*back, &sw, &value));
        EXPECT_EQ(value, 0);
        const NavEdge* walk = FindEdge(g, before, on, EdgeKind::eWalk);
        ASSERT_NE(walk, nullptr);
        ASSERT_TRUE(g.Condition(*walk, &sw, &value));
        EXPECT_EQ(sw, 7);
        EXPECT_EQ(value, 1);
        // (not from on it, nor onto it)
        EXPECT_EQ(FindEdge(g, on, g.NodeAt(287, 100, false), EdgeKind::eHop), nullptr);
        EXPECT_EQ(FindEdge(g, g.NodeAt(162, 100, false), g.NodeAt(237, 100, false), EdgeKind::eHop), nullptr);
        // Through it there is the floor below
        EXPECT_NE(FindEdge(g, before, g.NodeAt(212, 240, false), EdgeKind::eFall), nullptr) << g.Text();
        EXPECT_NE(FindEdge(g, on, g.NodeAt(212, 240, false), EdgeKind::eFall), nullptr);
    }
    // (AO the same. A trap door two of its cells wide, wherever those are.)
    {
        NavInput flat = AoInput();
        flat.mLines.push_back(Line(0, 100, 2000, 100, 0));
        NavGraph cells;
        cells.Build(flat);
        std::vector<s32> xs;
        for (const NavNode& n : cells.Nodes())
        {
            xs.push_back(n.mX);
        }
        std::sort(xs.begin(), xs.end());
        ASSERT_GE(xs.size(), 12u);
        const s32 left = (xs[4] + xs[5]) / 2;
        const s32 right = (xs[6] + xs[7]) / 2;
        NavInput ao = AoInput();
        ao.mLines.push_back(Line(0, 100, left, 100, 0));
        ao.mLines.push_back(Line(right, 100, 2000, 100, 0));
        NavFeature door = Feature(FeatureKind::eTrapDoor, left, 100, right, 120);
        door.mSwitch = 7;
        door.mStartClosed = true;
        ao.mFeatures.push_back(door);
        NavGraph g;
        g.Build(ao);
        ASSERT_GE(g.NodeAt(xs[5], 100, false), 0);
        ASSERT_GE(g.Nodes()[g.NodeAt(xs[5], 100, false)].mTrapDoor, 0) << g.Text();
        ASSERT_GE(g.Nodes()[g.NodeAt(xs[6], 100, false)].mTrapDoor, 0);
        ASSERT_LT(g.Nodes()[g.NodeAt(xs[4], 100, false)].mTrapDoor, 0);
        ASSERT_LT(g.Nodes()[g.NodeAt(xs[7], 100, false)].mTrapDoor, 0);
        // (every hop there is is over it, and only while it is open: its switch on, as it starts shut)
        s32 hops = 0;
        for (const NavEdge& e : g.Edges())
        {
            if (e.mKind == EdgeKind::eHop)
            {
                hops++;
                s32 sw = 0;
                s32 value = -1;
                EXPECT_TRUE(g.Condition(e, &sw, &value)) << g.Nodes()[e.mFrom].mX << " to " << g.Nodes()[e.mTo].mX;
                EXPECT_EQ(sw, 7);
                EXPECT_EQ(value, 1);
            }
        }
        EXPECT_GE(hops, 2);
    }
    // With a death drop between: no way down through it
    in.mFeatures.push_back(Feature(FeatureKind::eDeathDrop, 100, 180, 400, 204));
    {
        NavGraph g;
        g.Build(in);
        const s32 before = g.NodeAt(187, 100, false);
        const s32 on = g.NodeAt(212, 100, false);
        EXPECT_EQ(FindEdge(g, before, g.NodeAt(212, 240, false), EdgeKind::eFall), nullptr);
        EXPECT_EQ(FindEdge(g, on, g.NodeAt(212, 240, false), EdgeKind::eFall), nullptr);
        EXPECT_EQ(FindEdge(g, on, g.NodeAt(237, 240, false), EdgeKind::eFall), nullptr);
        EXPECT_NE(FindEdge(g, before, g.NodeAt(262, 100, false), EdgeKind::eHop), nullptr);
    }
    // However far down the floor below is, without one (Rupture Farms' path 16 is left so)
    {
        NavInput deep;
        deep.mLines.push_back(Line(0, 100, 200, 100, 0));
        deep.mLines.push_back(Line(250, 100, 400, 100, 0));
        deep.mLines.push_back(Line(0, 400, 400, 400, 0));
        deep.mFeatures.push_back(trap);
        NavGraph g;
        g.Build(deep);
        EXPECT_NE(FindEdge(g, g.NodeAt(212, 100, false), g.NodeAt(212, 400, false), EdgeKind::eFall), nullptr);
    }
}

TEST(BotNav, ALiftIsRiddenNoFurtherThanTheStopItsRideEndsAt)
{
    // The Barracks' path 5: a lift a lever brings up from the bottom of its shaft, past a stop that is the end
    // of the ride down ("bottom floor"), to the top. He rides it between the top and that stop and no lower.
    NavInput in;
    in.mLines.push_back(Line(0, 100, 100, 100, 0));
    in.mLines.push_back(Line(0, 300, 100, 300, 0));
    in.mLines.push_back(Line(0, 500, 100, 500, 0));
    NavFeature top = Feature(FeatureKind::eLiftStop, 100, 100, 176, 124);
    top.mC = 1;
    NavFeature mid = Feature(FeatureKind::eLiftStop, 100, 300, 176, 324);
    mid.mC = 2;
    NavFeature low = Feature(FeatureKind::eLiftStop, 100, 500, 176, 524);
    low.mC = 2;
    in.mFeatures = {top, mid, low};
    {
        NavGraph g;
        g.Build(in);
        const s32 a = g.NodeAt(137, 100, false);
        const s32 b = g.NodeAt(137, 300, false);
        const s32 c = g.NodeAt(137, 500, false);
        EXPECT_TRUE(HasEdge(g, a, b, EdgeKind::eLift)) << g.Text();
        EXPECT_TRUE(HasEdge(g, b, a, EdgeKind::eLift));
        EXPECT_FALSE(HasEdge(g, a, c, EdgeKind::eLift));
        EXPECT_FALSE(HasEdge(g, b, c, EdgeKind::eLift));
        // (up from the bottom it goes: nothing ends the ride up before the top)
        EXPECT_TRUE(HasEdge(g, c, b, EdgeKind::eLift));
        EXPECT_TRUE(HasEdge(g, c, a, EdgeKind::eLift));
    }
    // A stop that ends the ride up, in the middle: not on up past it, nor up from it
    in.mFeatures[1].mC = 1;
    {
        NavGraph g;
        g.Build(in);
        const s32 a = g.NodeAt(137, 100, false);
        const s32 b = g.NodeAt(137, 300, false);
        const s32 c = g.NodeAt(137, 500, false);
        EXPECT_FALSE(HasEdge(g, c, a, EdgeKind::eLift)) << g.Text();
        EXPECT_FALSE(HasEdge(g, b, a, EdgeKind::eLift));
        EXPECT_TRUE(HasEdge(g, c, b, EdgeKind::eLift));
        EXPECT_TRUE(HasEdge(g, a, b, EdgeKind::eLift));
        EXPECT_TRUE(HasEdge(g, a, c, EdgeKind::eLift));
    }
    // With stops that end nothing it is ridden all the way either way
    in.mFeatures[0].mC = 0;
    in.mFeatures[1].mC = 0;
    in.mFeatures[2].mC = 0;
    {
        NavGraph g;
        g.Build(in);
        EXPECT_TRUE(HasEdge(g, g.NodeAt(137, 100, false), g.NodeAt(137, 500, false), EdgeKind::eLift));
        EXPECT_TRUE(HasEdge(g, g.NodeAt(137, 500, false), g.NodeAt(137, 100, false), EdgeKind::eLift));
    }
}

// A floor that ends at `end`, a gap, and a ledge `rise` over it whose edge (grabbed going left... right here)
// starts `out` from the last cell
static NavInput HopToLedge(s32 out, s32 rise)
{
    NavInput in;
    in.mLines.push_back(Line(0, 200, 125, 200, 0));
    in.mLines.push_back(Line(112 + out, 200 - rise, 400, 200 - rise, 0));
    NavFeature ledge = Feature(FeatureKind::eEdge, 112 + out, 200 - rise, 112 + out + 24, 224 - rise);
    ledge.mA = 1;
    ledge.mDir = 1;
    in.mFeatures.push_back(ledge);
    return in;
}

TEST(BotNav, AHopCatchesNoLedgeItHasDroppedBelowTheReachOf)
{
    // The Barracks' path 5: from 3637,1500 at the ledge 80 up that ends 88 off he fell past it into the pit. A hop
    // is level for three cells and then drops: 51 by 88 out.
    const auto caught = [](s32 out, s32 rise)
    {
        NavGraph g;
        g.Build(HopToLedge(out, rise));
        const s32 from = g.NodeAt(112, 200, false);
        for (const NavEdge& e : g.Edges())
        {
            if (e.mFrom == from && e.mKind == EdgeKind::eHop && g.Nodes()[e.mTo].mY == 200 - rise)
            {
                return true;
            }
        }
        return false;
    };
    // Three cells out (the edge starts 63 off): caught 80 up
    EXPECT_TRUE(caught(63, 80));
    // Four cells out (88 off): not 80 up, nor 40; level with him and a little over, yes
    EXPECT_FALSE(caught(88, 80));
    EXPECT_FALSE(caught(88, 40));
    EXPECT_TRUE(caught(88, 30));
    EXPECT_TRUE(caught(88, 0));
}

TEST(BotNav, ARunningJumpEndsAtTheLedgeItCatchesOnItsWayUpNotTheOneBeyond)
{
    // The Barracks' path 5 (3300 and 1300 off): off 3637,1500 over the pit, a ledge 80 up whose edge ends 88 off
    // and, under and beyond it, a floor at his own height with an edge of its own. He ends hung from the upper one.
    NavInput in;
    in.mLines.push_back(Line(325, 200, 550, 200, 0));
    in.mLines.push_back(Line(200, 120, 250, 120, 0));
    in.mLines.push_back(Line(150, 200, 225, 200, 0));
    NavFeature upper = Feature(FeatureKind::eEdge, 225, 120, 249, 144);
    upper.mA = 1;
    upper.mDir = 0;
    NavFeature lower = Feature(FeatureKind::eEdge, 200, 200, 233, 228);
    lower.mA = 1;
    lower.mDir = 0;
    in.mFeatures = {upper, lower};
    const auto jumps = [](const NavGraph& g, s32 y)
    {
        s32 count = 0;
        for (const NavEdge& e : g.Edges())
        {
            count += e.mKind == EdgeKind::eRunJump && g.Nodes()[e.mFrom].mY == 200 && g.Nodes()[e.mFrom].mX >= 325 && g.Nodes()[e.mTo].mY == y && g.Nodes()[e.mTo].mX < 300 ? 1 : 0;
        }
        return count;
    };
    {
        NavGraph g;
        g.Build(in);
        ASSERT_GE(g.NodeAt(237, 120, false), 0);
        ASSERT_GE(g.NodeAt(212, 200, false), 0);
        EXPECT_GE(jumps(g, 120), 1) << g.Text();
        EXPECT_EQ(jumps(g, 200), 0) << g.Text();
        // (off the last cell of the floor, 337: the edge ends 88 from it)
        const NavEdge* up = FindEdge(g, g.NodeAt(362, 200, false), g.NodeAt(237, 120, false), EdgeKind::eRunJump);
        ASSERT_NE(up, nullptr) << g.Text();
        EXPECT_EQ(up->mX, 337);
    }
    // An edge that ends 93 off is out of its reach: then it is the lower one the jump ends at
    in.mFeatures[0].mX2 = 244;
    {
        NavGraph g;
        g.Build(in);
        EXPECT_EQ(jumps(g, 120), 0) << g.Text();
        EXPECT_GE(jumps(g, 200), 1) << g.Text();
    }
    // As without the upper ledge
    in.mFeatures = {lower};
    {
        NavGraph g;
        g.Build(in);
        EXPECT_GE(jumps(g, 200), 1) << g.Text();
    }
}

static NavInput CorridorWithUxb()
{
    // Six UXBs in a row: too many to hop or to clear with a running jump
    NavInput in;
    in.mLines.push_back(Line(0, 100, 800, 100, 0));
    for (s32 i = 0; i < 6; i++)
    {
        NavFeature uxb = Feature(FeatureKind::eHazard, 300 + i * 25, 80, 324 + i * 25, 104);
        uxb.mSwitch = World::HazardSwitch(4000 + i);
        in.mFeatures.push_back(uxb);
    }
    NavFeature exit = Feature(FeatureKind::eDoor, 700, 80, 724, 104);
    exit.mDestPath = 2;
    exit.mDestCamera = 1;
    in.mFeatures.push_back(exit);
    return in;
}

TEST(BotDomain, AUxbInTheWayIsTurnedOffFromTheCellBesideItAndIsFloorAfter)
{
    NavGraph g;
    g.Build(CorridorWithUxb());
    World world;
    for (u32 i = 0; i < 6; i++)
    {
        Entity uxb = MakeEntity(EntityKind::eUxb, 4000 + i, 300 + i * 25, 80, 324 + i * 25, 104);
        uxb.mSwitch = World::HazardSwitch(uxb.mId);
        world.mEntities.push_back(uxb);
    }
    EXPECT_EQ(world.Switch(World::HazardSwitch(4000)), 0);
    const s32 start = g.NodeAt(12, 100, false);
    {
        const Domain domain = Domain::Build(g, world, start, nullptr);
        const Goap::Plan plan = Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}}, domain.mActions);
        ASSERT_TRUE(plan.mFound) << plan.mMiss << "\n" << domain.Text() << g.Text();
        // The first of them first, from the cell on his side of it
        const DomainStep* first = nullptr;
        for (s32 step : plan.mSteps)
        {
            const DomainStep& s = domain.mSteps[domain.mActions[step].mTag];
            if (s.mKind == StepKind::eDisarm && !first)
            {
                first = &s;
            }
        }
        ASSERT_NE(first, nullptr) << domain.Text();
        EXPECT_EQ(first->mEntity, 4000u);
        EXPECT_EQ(g.Nodes()[first->mEdge].mX, 287);
        EXPECT_EQ(g.Nodes()[first->mEdge].mY, 100);
        // From either side of each there is a way to do it; from a cell with a UXB of its own, once that is off
        s32 ways = 0;
        bool fromNext = false;
        for (const Goap::Action& a : domain.mActions)
        {
            const DomainStep& s = domain.mSteps[a.mTag];
            if (s.mKind != StepKind::eDisarm)
            {
                continue;
            }
            ways++;
            ASSERT_EQ(a.mEffects.size(), 1u);
            EXPECT_EQ(a.mEffects[0].mKey, Key::Switch(World::HazardSwitch(s.mEntity)));
            EXPECT_EQ(a.mEffects[0].mValue, 1);
            if (s.mEntity == 4000 && g.Nodes()[s.mEdge].mX == 337)
            {
                fromNext = true;
                ASSERT_EQ(a.mPre.size(), 2u);
                EXPECT_EQ(a.mPre[1].mKey, Key::Switch(World::HazardSwitch(4001)));
                EXPECT_EQ(a.mPre[1].mValue, 1);
            }
            if (s.mEntity == 4000 && g.Nodes()[s.mEdge].mX == 287)
            {
                EXPECT_EQ(a.mPre.size(), 1u);
            }
        }
        EXPECT_EQ(ways, 12);
        EXPECT_TRUE(fromNext);
    }
    // Off, they are floor: nothing to turn off, and walked over
    for (Entity& e : world.mEntities)
    {
        e.mGone = true;
    }
    EXPECT_EQ(world.Switch(World::HazardSwitch(4000)), 1);
    {
        const Domain domain = Domain::Build(g, world, start, nullptr);
        const Goap::Plan plan = Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}}, domain.mActions);
        ASSERT_TRUE(plan.mFound) << plan.mMiss;
        for (const DomainStep& s : domain.mSteps)
        {
            EXPECT_NE(s.mKind, StepKind::eDisarm);
        }
    }
    // With no UXB the world knows of (AO, where the bot does not turn them off) there is no way through
    {
        World none;
        const Domain domain = Domain::Build(g, none, start, nullptr);
        const Goap::Plan plan = Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}}, domain.mActions);
        EXPECT_FALSE(plan.mFound);
    }
}

TEST(BotMines, WhereHeIsFrameByFrameOfARunningJumpThatEndsHungFromALedgeIsAsMeasured)
{
    // The Barracks' path 5, off 2012,1660 to the ledge at 2137,1660 with a flying mine going round under it: run to
    // where he takes off, 16 frames through the air (up to 31 over where he left, 15 under it as he catches the
    // ledge), then hung under the ledge and up over it in 26
    NavInput in;
    in.mLines.push_back(Line(0, 100, 100, 100, 0));
    in.mLines.push_back(Line(200, 100, 300, 100, 0));
    NavFeature ledge = Feature(FeatureKind::eEdge, 200, 100, 224, 124);
    ledge.mA = 1;
    ledge.mDir = 1;
    in.mFeatures.push_back(ledge);
    NavGraph g;
    g.Build(in);
    const NavEdge* jump = FindEdge(g, g.NodeAt(12, 100, false), g.NodeAt(212, 100, false), EdgeKind::eRunJump);
    ASSERT_NE(jump, nullptr) << g.Text();
    ASSERT_EQ(jump->mX, 87);
    const std::vector<GoToTask::Body> bodies = BodiesOf(g, jump, false);
    // (the run to the take-off, 75 at 6.25 a frame, then 16 and 26)
    const std::size_t run = 12;
    ASSERT_EQ(bodies.size(), run + 16 + 26);
    EXPECT_EQ(bodies[0].mX, 12);
    EXPECT_EQ(bodies[6].mX, 49);
    EXPECT_EQ(bodies[0].mY, 100);
    EXPECT_EQ(bodies[0].mDown, 0);
    // In the air: up to 31 over the floor in the middle of it, under it at the end, his box 69 high
    EXPECT_EQ(bodies[run].mY, 100);
    EXPECT_EQ(bodies[run + 8].mY, 69);
    EXPECT_EQ(bodies[run + 15].mY, 115);
    EXPECT_EQ(bodies[run + 8].mUp, 69);
    EXPECT_GT(bodies[run + 8].mX, 87);
    EXPECT_LT(bodies[run + 8].mX, 201);
    EXPECT_EQ(bodies[run + 15].mX, 201);
    // Hung: at the ledge, his box from 5 under it to 65 under it, then up
    EXPECT_EQ(bodies[run + 16].mX, 212);
    EXPECT_EQ(bodies[run + 16].mY, 100);
    EXPECT_EQ(bodies[run + 16].mUp, -5);
    EXPECT_EQ(bodies[run + 16].mDown, 65);
    EXPECT_EQ(bodies[run + 16 + 3].mDown, 70);
    EXPECT_EQ(bodies[run + 16 + 7].mDown, 34);
    EXPECT_EQ(bodies[run + 16 + 7].mUp, 36);
    EXPECT_EQ(bodies[run + 16 + 19].mDown, 11);
    EXPECT_EQ(bodies[run + 16 + 25].mUp, 53);
}

TEST(BotNav, FromALiftsPlatformALedgeIsHoppedTo)
{
    // The Barracks' path 5: off the lift at 1362,960 to the ledge at 1437,900, the walkthrough's "hop right and
    // hoist up". (He is only ever on the platform where the lift is.)
    NavInput in;
    in.mLines.push_back(Line(0, 200, 100, 200, 0));
    in.mLines.push_back(Line(225, 140, 325, 140, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 100, 200, 176, 224));
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 100, 500, 176, 524));
    NavFeature ledge = Feature(FeatureKind::eEdge, 225, 140, 249, 164);
    ledge.mA = 1;
    ledge.mDir = 1;
    in.mFeatures.push_back(ledge);
    NavGraph g;
    g.Build(in);
    const s32 on = g.NodeAt(162, 200, false);
    const s32 up = g.NodeAt(237, 140, false);
    ASSERT_GE(on, 0);
    ASSERT_GE(up, 0);
    ASSERT_GE(g.Nodes()[on].mLiftStop, 0);
    EXPECT_NE(FindEdge(g, on, up, EdgeKind::eHop), nullptr) << g.Text();
}

TEST(BotMines, WhereHeIsFrameByFrameOfARideOnALiftIsAsMeasured)
{
    // The Barracks' path 5, the lift at 1362 from 1260 up: 7 frames until it moves, then 4 a frame
    NavInput in;
    in.mLines.push_back(Line(0, 100, 100, 100, 0));
    in.mLines.push_back(Line(0, 300, 100, 300, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 100, 100, 176, 124));
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 100, 300, 176, 324));
    NavGraph g;
    g.Build(in);
    const NavEdge* up = FindEdge(g, g.NodeAt(137, 300, false), g.NodeAt(137, 100, false), EdgeKind::eLift);
    ASSERT_NE(up, nullptr);
    const std::vector<GoToTask::Body> bodies = BodiesOf(g, up, false);
    ASSERT_EQ(bodies.size(), 7u + 50u);
    EXPECT_EQ(bodies[0].mY, 300);
    EXPECT_EQ(bodies[6].mY, 300);
    EXPECT_EQ(bodies[7].mY, 300);
    EXPECT_EQ(bodies[8].mY, 296);
    EXPECT_EQ(bodies[32].mY, 200);
    EXPECT_EQ(bodies[56].mY, 104);
    for (const GoToTask::Body& b : bodies)
    {
        EXPECT_EQ(b.mX, 137);
        EXPECT_EQ(b.mBack, 23);
        EXPECT_EQ(b.mFront, 23);
        EXPECT_EQ(b.mUp, 55);
    }
    // (and down)
    const NavEdge* down = FindEdge(g, g.NodeAt(137, 100, false), g.NodeAt(137, 300, false), EdgeKind::eLift);
    ASSERT_NE(down, nullptr);
    const std::vector<GoToTask::Body> lower = BodiesOf(g, down, false);
    ASSERT_EQ(lower.size(), 57u);
    EXPECT_EQ(lower[6].mY, 100);
    EXPECT_EQ(lower[32].mY, 200);
}

TEST(BotNav, OffAShortLedgeARunningJumpCatchesTheEdgeOfTheLedgeAcross)
{
    // The Barracks' path 7 (the ledges at 720 in its middle): a ledge three cells long, a gap five cells wide and
    // the edge of the ledge across, which faces him. With one cell of run he is hung from it.
    NavInput in;
    in.mLines.push_back(Line(300, 200, 375, 200, 0));
    in.mLines.push_back(Line(75, 200, 200, 200, 0));
    NavFeature edge = Feature(FeatureKind::eEdge, 175, 200, 205, 224);
    edge.mA = 1;
    edge.mDir = 0;
    in.mFeatures.push_back(edge);
    {
        NavGraph g;
        g.Build(in);
        const s32 from = g.NodeAt(337, 200, false);
        const s32 to = g.NodeAt(187, 200, false);
        ASSERT_GE(from, 0);
        ASSERT_GE(to, 0);
        const NavEdge* jump = FindEdge(g, from, to, EdgeKind::eRunJump);
        ASSERT_NE(jump, nullptr) << g.Text();
        EXPECT_EQ(jump->mX, 312);
        EXPECT_EQ(jump->mFeature, 0);
        EXPECT_TRUE(jump->mLeft);
    }
    // An edge that is only caught going the other way is none
    in.mFeatures[0].mDir = 1;
    {
        NavGraph g;
        g.Build(in);
        EXPECT_EQ(FindEdge(g, g.NodeAt(337, 200, false), g.NodeAt(187, 200, false), EdgeKind::eRunJump), nullptr) << g.Text();
    }
    // Nor one a cell further off
    in.mFeatures[0].mDir = 0;
    in.mFeatures[0].mX1 = 150;
    in.mFeatures[0].mX2 = 180;
    {
        NavGraph g;
        g.Build(in);
        for (const NavEdge& e : g.Edges())
        {
            EXPECT_FALSE(e.mKind == EdgeKind::eRunJump && g.Nodes()[e.mFrom].mX >= 300 && g.Nodes()[e.mTo].mX < 300) << g.Text();
        }
    }
}

TEST(BotDomain, TheFloorByALockerForGunsIsKeptOffWhileANakedSligThatIsAwakeCanGetToIt)
{
    // The Barracks' Slig bunks: naked Sligs with a panic switch, a locker along their floor, and something shut
    // between one of them and it
    World world;
    Entity locker = MakeEntity(EntityKind::ePantsLocker, 7000, 500, 80, 524, 104);
    locker.mSwitch = World::HazardSwitch(locker.mId);
    world.mEntities.push_back(locker);
    Entity asleep = MakeEntity(EntityKind::eCrawler, 7001, 100, 80, 124, 104);
    asleep.mInputs[0] = 38;
    asleep.mInputs[1] = 7000;
    world.mEntities.push_back(asleep);
    Entity penned = MakeEntity(EntityKind::eCrawler, 7002, 800, 80, 824, 104);
    penned.mInputs[0] = 1;
    penned.mInputs[1] = 7000;
    penned.mInputs[2] = 79;
    penned.mInputs[3] = 1;
    world.mEntities.push_back(penned);
    const s32 sw = World::HazardSwitch(7000);
    // Asleep, and the one that is always awake shut in: clear
    EXPECT_EQ(world.Switch(sw), 1);
    // The panic switch on: not clear, until that one is gone
    world.mSwitches[38] = 1;
    EXPECT_EQ(world.Switch(sw), 0);
    world.mEntities[1].mGone = true;
    EXPECT_EQ(world.Switch(sw), 1);
    // What shut the other in open: not clear, until that one is gone
    world.mSwitches[79] = 1;
    EXPECT_EQ(world.Switch(sw), 0);
    world.mEntities[2].mGone = true;
    EXPECT_EQ(world.Switch(sw), 1);
    // An armed Slig about by the locker, awake and not his: not clear
    SligAt slig;
    slig.mX = 700;
    slig.mY = 100;
    world.mSligs.push_back(slig);
    EXPECT_EQ(world.Switch(sw), 0);
    world.mSligs[0].mX = 512 + World::kLockerReach + 1;
    EXPECT_EQ(world.Switch(sw), 1);
    world.mSligs[0].mX = 700;
    world.mSligs[0].mPossessed = true;
    EXPECT_EQ(world.Switch(sw), 1);
    world.mSligs[0].mPossessed = false;
    world.mSligs[0].mY = 200;
    EXPECT_EQ(world.Switch(sw), 1);
    // (one of another locker's is nothing to this one)
    Entity other = MakeEntity(EntityKind::eCrawler, 7003, 300, 80, 324, 104);
    other.mInputs[0] = 1;
    other.mInputs[1] = 7999;
    world.mEntities.push_back(other);
    EXPECT_EQ(world.Switch(sw), 1);
}

// A pen: the stretch 0..374 of the floor at 100, with one Slog the map puts there awake
static World PenWorld()
{
    World world;
    Entity slog = MakeEntity(EntityKind::eSlog, 7, 100, 80, 124, 100);
    slog.mSwitch = World::HazardSwitch(7);
    slog.mInputs[0] = 60;
    slog.mInputs[2] = 0;
    slog.mInputs[3] = 374;
    slog.mInputs[4] = 100;
    world.mEntities.push_back(slog);
    return world;
}

TEST(BotSlogs, APenIsOpenWithABoneOnItOrWithItsSlogsOutAtABoneOnTheScreenShown)
{
    World world = PenWorld();
    const s32 sw = world.mEntities[0].mSwitch;
    EXPECT_EQ(world.Switch(sw), 0);
    RockAt bone;
    bone.mX = 200;
    bone.mY = 100;
    world.mBones.push_back(bone);
    EXPECT_EQ(world.Switch(sw), 1);
    // A bone off the stretch, on the screen shown: nothing to a Slog that waits where the map put it
    world.mBones[0].mX = 500;
    world.mBones[0].mShown = true;
    EXPECT_EQ(world.Switch(sw), 0);
    EXPECT_FALSE(world.SlogsOut(world.mEntities[0]));
    // The Slog is out after him: it goes for that bone, and the stretch is empty
    world.mEntities[0].mLive = true;
    world.mEntities[0].mState = 1;
    EXPECT_TRUE(world.SlogsOut(world.mEntities[0]));
    EXPECT_EQ(world.Switch(sw), 1);
    // (not for a bone on another screen)
    world.mBones[0].mShown = false;
    EXPECT_EQ(world.Switch(sw), 0);
    // (nor with a second Slog of the stretch still where it was put)
    world.mBones[0].mShown = true;
    Entity second = world.mEntities[0];
    second.mId = 8;
    second.mSwitch = World::HazardSwitch(8);
    second.mLive = true;
    second.mState = 0;
    world.mEntities.push_back(second);
    EXPECT_FALSE(world.SlogsOut(world.mEntities[0]));
    EXPECT_EQ(world.Switch(sw), 0);
}

TEST(BotSlogs, ASlogThatIsAfterHimIsFedByABoneOnTheScreenShownAndTheFloorBetweenPensIsShutWithoutOne)
{
    World world;
    SlogAt slog;
    slog.mX = 450;
    slog.mY = 100;
    world.mSlogs.push_back(slog);
    World::SlogFloor floor;
    floor.mSwitch = World::SlogFloorSwitch(100, 1);
    floor.mX1 = 375;
    floor.mX2 = 749;
    floor.mFloorY = 100;
    world.mSlogFloors.push_back(floor);
    // No Slog after him: the stretch is free to walk
    EXPECT_EQ(world.Switch(floor.mSwitch), 1);
    // (and at a run from one that is after him it is where he runs)
    world.mSlogs[0].mChasing = true;
    EXPECT_EQ(world.Switch(floor.mSwitch), 0);
    world.mFleeing = true;
    EXPECT_EQ(world.Switch(floor.mSwitch), 1);
    world.mFleeing = false;
    world.mSlogs[0].mChasing = false;
    EXPECT_FALSE(world.SlogFed(world.mSlogs[0]));
    world.mSlogs[0].mChasing = true;
    EXPECT_EQ(world.Switch(floor.mSwitch), 0);
    RockAt bone;
    bone.mX = 600;
    bone.mY = 100;
    world.mBones.push_back(bone);
    // (a bone that is not on the screen shown is none)
    EXPECT_EQ(world.Switch(floor.mSwitch), 0);
    EXPECT_FALSE(world.SlogFed(world.mSlogs[0]));
    world.mBones[0].mShown = true;
    EXPECT_EQ(world.Switch(floor.mSwitch), 1);
    EXPECT_TRUE(world.SlogFed(world.mSlogs[0]));
    // (one that waits where the map put it takes no notice of that bone)
    world.mSlogs[0].mChasing = false;
    EXPECT_FALSE(world.SlogFed(world.mSlogs[0]));
    world.mSlogs[0].mChasing = true;
    // (one on another floor is none either)
    world.mBones[0].mY = 400;
    EXPECT_EQ(world.Switch(floor.mSwitch), 0);
}

// A lever (switch 51) on the corridor's near side; a timer trigger's two outputs (105, 106) that follow it; and a
// logic that toggles 107 when 105 and 106 change together within its delay
static World ToggleWorld()
{
    World world;
    Entity lever = MakeEntity(EntityKind::eLever, 1, 50, 80, 124, 104);
    lever.mSwitch = 51;
    Entity outA = MakeEntity(EntityKind::eSwitchLogic, 20, 0, 0, 10, 10);
    outA.mHoldOnly = true;
    outA.mInputs[0] = 51;
    outA.mSwitch = 105;
    Entity outB = outA;
    outB.mId = 21;
    outB.mSwitch = 106;
    Entity logic = MakeEntity(EntityKind::eSwitchLogic, 22, 0, 0, 10, 10);
    logic.mSwitch = 107;
    logic.mOp = 2;
    logic.mState = 30;
    logic.mInputs[0] = 105;
    logic.mInputs[1] = 106;
    world.mEntities = {lever, outA, outB, logic};
    return world;
}

static const Goap::Action* ActionNamed(const Domain& domain, const std::string& start)
{
    for (const Goap::Action& a : domain.mActions)
    {
        if (a.mName.rfind(start, 0) == 0)
        {
            return &a;
        }
    }
    return nullptr;
}

static bool Gives(const Goap::Action& a, u32 key, s32 value)
{
    return std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{key, value}) != a.mEffects.end();
}

static bool Wants(const Goap::Action& a, u32 key, s32 value)
{
    return std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{key, value}) != a.mPre.end();
}

TEST(BotDomain, ATimerTriggerTogglesItsOutputsAndALogicThatTogglesTurnsItsOutputBack)
{
    NavGraph g;
    g.Build(CorridorWithDoor());
    World world = ToggleWorld();
    // Its outputs off: they come on with it, and the logic's output is left alone (it is off)
    Domain domain = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr);
    const Goap::Action* on = ActionNamed(domain, "Use Lever#1 sw51 on");
    ASSERT_NE(on, nullptr) << domain.Text();
    EXPECT_TRUE(Gives(*on, Key::Switch(105), 1));
    EXPECT_TRUE(Gives(*on, Key::Switch(106), 1));
    EXPECT_FALSE(Gives(*on, Key::Switch(107), 0));
    // Its outputs on, and the logic's output with them: toggled they go off, both at once, and the output with them
    world.mSwitches[105] = 1;
    world.mSwitches[106] = 1;
    world.mSwitches[107] = 1;
    domain = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr);
    on = ActionNamed(domain, "Use Lever#1 sw51 on");
    ASSERT_NE(on, nullptr) << domain.Text();
    EXPECT_TRUE(Gives(*on, Key::Switch(105), 0));
    EXPECT_TRUE(Gives(*on, Key::Switch(106), 0));
    EXPECT_TRUE(Gives(*on, Key::Switch(107), 0));
    EXPECT_FALSE(Gives(*on, Key::Switch(105), 1));
}

// Two levers (switches 10 and 11) and a logic that wants them within `delay` frames of each other
static World TwoLevers(s32 delay)
{
    World world;
    Entity leverA = MakeEntity(EntityKind::eLever, 1, 25, 80, 99, 104);
    leverA.mSwitch = 10;
    Entity leverB = MakeEntity(EntityKind::eLever, 2, 100, 80, 174, 104);
    leverB.mSwitch = 11;
    Entity logic = MakeEntity(EntityKind::eSwitchLogic, 3, 0, 0, 10, 10);
    logic.mSwitch = 5;
    logic.mOp = 2;
    logic.mState = delay;
    logic.mInputs[0] = 10;
    logic.mInputs[1] = 11;
    world.mEntities = {leverA, leverB, logic};
    return world;
}

TEST(BotDomain, LeversThatOnlyCountPulledWithinAShortWhileOfEachOtherAreForAMudokonAndHim)
{
    NavGraph g;
    g.Build(CorridorWithDoor());
    World world = TwoLevers(30);
    Team team;
    std::vector<Goap::Fact> pre;
    // No Mudokon: nobody for the second lever
    EXPECT_FALSE(Domain::PlanTogether(g, world, world.mEntities[2], team, pre));
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 4, 300, 80, 324, 100));
    ASSERT_TRUE(Domain::PlanTogether(g, world, world.mEntities[2], team, pre));
    EXPECT_EQ(team.mWheels.size(), 2u);
    ASSERT_EQ(team.mMuds.size(), 1u);
    EXPECT_EQ(team.mMuds[0], 4u);
    // (his own is the one furthest from where the Mudokon comes from)
    EXPECT_EQ(team.mAbeWheel, 1u);
    const Domain domain = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr);
    EXPECT_NE(ActionNamed(domain, "Work together"), nullptr) << domain.Text();
    // With time enough between them he pulls both himself
    world.mEntities[2].mState = 200;
    EXPECT_FALSE(Domain::PlanTogether(g, world, world.mEntities[2], team, pre));
    // (and a logic with no delay at all is not one of these)
    world.mEntities[2].mState = 0;
    EXPECT_FALSE(Domain::PlanTogether(g, world, world.mEntities[2], team, pre));
}

// A floor at 200 he starts on, and one at 100 over its right half that a Slig walks, with a hoist up to its left
// end and an electric wall (switch 30, off) across it
static NavInput ZapRoom()
{
    NavInput in;
    in.mLines.push_back(Line(0, 200, 400, 200, 0));
    in.mLines.push_back(Line(150, 100, 400, 100, 0));
    NavFeature hoist = Feature(FeatureKind::eHoist, 150, 100, 174, 200);
    hoist.mDir = 2;
    in.mFeatures.push_back(hoist);
    NavFeature wall = Feature(FeatureKind::eBarrier, 250, 60, 274, 100);
    wall.mBeam = true;
    wall.mSwitch = 30;
    in.mFeatures.push_back(wall);
    return in;
}

TEST(BotDomain, ElectricWallsAcrossASligsFloorAreTheWayToBeRidOfItAndTheFloorIsDearUntilTheyHave)
{
    NavGraph g;
    g.Build(ZapRoom());
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 9, 325, 76, 349, 100));
    Domain domain = Domain::Build(g, world, g.NodeAt(12, 200, false), nullptr);
    const Goap::Action* zap = ActionNamed(domain, "ElectricWall sw30 gets Slig#9");
    ASSERT_NE(zap, nullptr) << domain.Text();
    EXPECT_TRUE(Wants(*zap, Key::Switch(30), 1));
    EXPECT_TRUE(Gives(*zap, Key::Mud(9), 2));
    EXPECT_EQ(domain.mSteps[zap->mTag].mKind, StepKind::eZapWait);
    // Along that floor (the wall is where its regions meet): one way with the Slig gone, and one without that
    // costs more
    s32 with = -1;
    s32 without = -1;
    for (const Goap::Action& a : domain.mActions)
    {
        const DomainStep& step = domain.mSteps[a.mTag];
        if (step.mKind == StepKind::eCross && g.Nodes()[g.Edges()[step.mEdge].mTo].mY == 100)
        {
            (Wants(a, Key::Mud(9), 2) ? with : without) = a.mCost;
        }
    }
    ASSERT_GE(with, 0) << domain.Text();
    ASSERT_GE(without, 0) << domain.Text();
    EXPECT_GT(without, with + 1000);
    // The wall on already and the Slig's beat not seen to go through it: nothing to wait for
    world.mSwitches[30] = 1;
    domain = Domain::Build(g, world, g.NodeAt(12, 200, false), nullptr);
    EXPECT_EQ(ActionNamed(domain, "ElectricWall sw30 gets Slig#9"), nullptr);
    // (seen to: waited for)
    world.mEntities[0].mLive = true;
    world.mEntities[0].mLiveX = 337;
    world.mEntities[0].mLiveY = 100;
    SligAt slig;
    slig.mX = 337;
    slig.mY = 100;
    slig.mBeatMin = 200;
    slig.mBeatMax = 380;
    world.mSligs.push_back(slig);
    domain = Domain::Build(g, world, g.NodeAt(12, 200, false), nullptr);
    EXPECT_NE(ActionNamed(domain, "ElectricWall sw30 gets Slig#9"), nullptr) << domain.Text();
    // (one whose beat stops short of the wall is not)
    world.mSligs[0].mBeatMin = 300;
    domain = Domain::Build(g, world, g.NodeAt(12, 200, false), nullptr);
    EXPECT_EQ(ActionNamed(domain, "ElectricWall sw30 gets Slig#9"), nullptr);
}

// A floor at 200 with a ledge 80 over its right part and a hoist up to the ledge's left end at 162; `wall`: a
// wall at 75 that cuts the floor off behind the cell three short of the hoist
static NavInput StandJumpRoom(bool wall)
{
    NavInput in;
    in.mLines.push_back(Line(0, 200, 400, 200, 0));
    in.mLines.push_back(Line(150, 120, 400, 120, 0));
    NavFeature hoist = Feature(FeatureKind::eHoist, 150, 120, 174, 200);
    hoist.mDir = 2;
    in.mFeatures.push_back(hoist);
    if (wall)
    {
        in.mLines.push_back(Line(75, 100, 75, 200, 1));
    }
    return in;
}

static bool HasStandJump(const NavGraph& g, s32 from, s32 to)
{
    for (const NavEdge& e : g.Edges())
    {
        if (e.mFrom == from && e.mTo == to && e.mKind == EdgeKind::eRunJump && e.mCost == NavGraph::kStandJumpCost)
        {
            return true;
        }
    }
    return false;
}

TEST(BotNav, ARunningJumpUpAHoistFromAStandIsThereOnlyWhereTheFloorBehindIsNoRunUp)
{
    NavGraph walled;
    walled.Build(StandJumpRoom(true));
    const s32 from = walled.NodeAt(87, 200, false);
    const s32 top = walled.NodeAt(162, 120, false);
    ASSERT_GE(from, 0);
    ASSERT_GE(top, 0);
    EXPECT_TRUE(HasStandJump(walled, from, top));
    // (from three cells short of the hoist, and nowhere else)
    EXPECT_FALSE(HasStandJump(walled, walled.NodeAt(112, 200, false), top));
    NavGraph open;
    open.Build(StandJumpRoom(false));
    EXPECT_FALSE(HasStandJump(open, open.NodeAt(87, 200, false), open.NodeAt(162, 120, false)));
}

// A floor two screens long at 200 (a screen is 375 wide), and a ledge at 120 from over the first screen's end to the
// middle of the second, with a hoist up to it. `pen`: the first screen is a Slog's stretch (the map's Slog 7), come onto along the floor.
static NavInput TwoScreenFloor(bool pen)
{
    NavInput in;
    in.mLines.push_back(Line(0, 200, 749, 200, 0));
    // (the ledge starts over the first screen's last cells, with a wall at its end down to a tunnel's height over
    // the floor: nothing comes down off it onto the first screen)
    in.mLines.push_back(Line(325, 120, 600, 120, 0));
    in.mLines.push_back(Line(325, 40, 325, 160, 1));
    in.mLines.push_back(Line(325, 40, 325, 160, 2));
    NavFeature hoist = Feature(FeatureKind::eHoist, 450, 120, 474, 200);
    hoist.mDir = 2;
    in.mFeatures.push_back(hoist);
    if (pen)
    {
        NavFeature stretch = Feature(FeatureKind::eDanger, 0, 140, 374, 206);
        stretch.mA = 1;
        stretch.mId = 7;
        stretch.mSwitch = World::HazardSwitch(7);
        in.mFeatures.push_back(stretch);
    }
    return in;
}

TEST(BotSlogs, ABoneIsNotThrownWhereItWouldRollOffTheScreen)
{
    NavGraph g;
    g.Build(TwoScreenFloor(false));
    // From the floor itself, along which a bone rolls half a screen (220): whatever throw is taken from any cell of
    // the first screen, the bone is still on that screen when it has rolled
    s32 thrown = 0;
    for (s32 x = 62; x <= 337; x += 25)
    {
        const s32 at = g.NodeAt(x, 200, false);
        ASSERT_GE(at, 0);
        u32 aim = 0;
        s32 frames = 0;
        s32 downX = 0;
        if (Domain::BoneThrow(g, at, 0, 374, 200, aim, frames, &downX))
        {
            thrown++;
            const s32 rest = downX + (aim % 2 == 1 ? -220 : 220);
            EXPECT_GE(rest, 0) << "from " << x << " down at " << downX;
            EXPECT_LE(rest, 374) << "from " << x << " down at " << downX;
        }
    }
    EXPECT_GT(thrown, 0);
    // (a stretch that ends at a wall short of the screen's edge stops it: more throws do)
    s32 walled = 0;
    for (s32 x = 62; x <= 337; x += 25)
    {
        u32 aim = 0;
        s32 frames = 0;
        walled += Domain::BoneThrow(g, g.NodeAt(x, 200, false), 26, 349, 200, aim, frames) ? 1 : 0;
    }
    EXPECT_GT(walled, thrown);
}

TEST(BotSlogs, AStretchComeOntoAlongTheFloorHasItsSlogsDrawnOutAndTheBoneThrownAwayFromIt)
{
    NavGraph g;
    g.Build(TwoScreenFloor(true));
    World world = PenWorld();
    world.mEntities[0].mInputs[4] = 200;
    world.mEntities[0].mY1 = 180;
    world.mEntities[0].mY2 = 200;
    world.mRocks = 2;
    const s32 abe = g.NodeAt(600, 200, false);
    ASSERT_GE(abe, 0);
    Domain domain = Domain::Build(g, world, abe, nullptr);
    const Goap::Action* draw = ActionNamed(domain, "Draw the Slogs out of");
    ASSERT_NE(draw, nullptr) << domain.Text();
    EXPECT_EQ(domain.mSteps[draw->mTag].mKind, StepKind::eDrawSlogs);
    EXPECT_TRUE(Wants(*draw, Key::SlogsOut(7), 0));
    EXPECT_TRUE(Gives(*draw, Key::SlogsOut(7), 1));
    const Goap::Action* away = ActionNamed(domain, "Throw a bone away from");
    ASSERT_NE(away, nullptr) << domain.Text();
    EXPECT_EQ(domain.mSteps[away->mTag].mKind, StepKind::eFeedAway);
    EXPECT_TRUE(Wants(*away, Key::SlogsOut(7), 1));
    EXPECT_TRUE(Gives(*away, Key::Switch(World::HazardSwitch(7)), 1));
    // (two bones: one buys too little)
    EXPECT_EQ(away->mSpend.mValue, 2);
    // (from over the floor, not from on it)
    EXPECT_LE(g.Nodes()[domain.mSteps[away->mTag].mEdge].mY, 150);
    // And no bone thrown onto the stretch from out there: he would have to get round to it
    EXPECT_EQ(ActionNamed(domain, "Throw a bone to the Slogs at 0..374"), nullptr) << domain.Text();
    // (already out: said so at the start)
    world.mEntities[0].mLive = true;
    world.mEntities[0].mState = 1;
    domain = Domain::Build(g, world, abe, nullptr);
    EXPECT_EQ(domain.mStart.Get(Key::SlogsOut(7)), 1);
}

TEST(BotSlogs, ASlogLooseOnAFloorWithNoStretchIsBaitedUnderAThingThatFallsFromClearOfIt)
{
    NavGraph g;
    g.Build(TwoScreenFloor(false));
    World world;
    world.mRocks = 1;
    const s32 abe = g.NodeAt(600, 120, false);
    ASSERT_GE(abe, 0);
    // Nothing after him: nothing loose
    Domain domain = Domain::Build(g, world, abe, nullptr);
    EXPECT_EQ(domain.mStart.Get(Key::kSlogLoose), 0);
    SlogAt slog;
    slog.mX = 500;
    slog.mY = 200;
    slog.mChasing = true;
    world.mSlogs.push_back(slog);
    domain = Domain::Build(g, world, abe, nullptr);
    EXPECT_EQ(domain.mStart.Get(Key::kSlogLoose), 1);
    // (one that is awake and not after him is not loose on him)
    world.mSlogs[0].mChasing = false;
    domain = Domain::Build(g, world, abe, nullptr);
    EXPECT_EQ(domain.mStart.Get(Key::kSlogLoose), 0);
    world.mSlogs[0].mChasing = true;
    domain = Domain::Build(g, world, abe, nullptr);
    // No thing that falls: nothing to do about it
    EXPECT_EQ(ActionNamed(domain, "Throw a bone under the falling thing"), nullptr);
    // One that falls onto its floor just past the ledge's end (the ledge's last cell is within its reach)
    RockAt faller;
    faller.mX = 637;
    faller.mY = 20;
    faller.mFallIn = 10;
    world.mFallers.push_back(faller);
    domain = Domain::Build(g, world, abe, nullptr);
    const Goap::Action* bait = ActionNamed(domain, "Throw a bone under the falling thing at 637");
    ASSERT_NE(bait, nullptr) << domain.Text();
    EXPECT_EQ(domain.mSteps[bait->mTag].mKind, StepKind::eBaitSlog);
    EXPECT_TRUE(Wants(*bait, Key::kSlogLoose, 1));
    EXPECT_TRUE(Gives(*bait, Key::kSlogLoose, 0));
    EXPECT_EQ(bait->mSpend.mValue, 1);
    // (thrown from the ledge, and from clear of where it comes down)
    const NavNode& stand = g.Nodes()[domain.mSteps[bait->mTag].mEdge];
    EXPECT_EQ(stand.mY, 120);
    EXPECT_GE(std::abs(stand.mX - 637), 60);
    // (one whose reach the ledge's last cell is in: not thrown under from that cell, though it is the one the
    // bone would lie nearest from)
    for (s32 fx = 560; fx <= 700; fx += 5)
    {
        world.mFallers[0].mX = fx;
        domain = Domain::Build(g, world, abe, nullptr);
        if (const Goap::Action* close = ActionNamed(domain, "Throw a bone under the falling thing at " + std::to_string(fx)))
        {
            EXPECT_GE(std::abs(g.Nodes()[domain.mSteps[close->mTag].mEdge].mX - fx), 60) << fx;
        }
    }
    world.mFallers[0].mX = 637;
    // One that falls once only (no interval known) is no such thing
    world.mFallers[0].mFallIn = -1;
    domain = Domain::Build(g, world, abe, nullptr);
    EXPECT_EQ(ActionNamed(domain, "Throw a bone under the falling thing"), nullptr);
    // And on a floor with a stretch of Slogs' own the bones are what opens and shuts it: not loose
    world.mFallers[0].mFallIn = 10;
    World penned = PenWorld();
    penned.mEntities[0].mInputs[4] = 200;
    penned.mSlogs = world.mSlogs;
    penned.mFallers = world.mFallers;
    domain = Domain::Build(g, penned, abe, nullptr);
    EXPECT_EQ(domain.mStart.Get(Key::kSlogLoose), 0);
}

// ---- What Bonewerkz taught (the things that fall, the Sligs asleep, the shot's reach, the far flier) ----

// A half-scale floor with a thing that falls over and over nine pixels left of a lever's cell, as the crates of
// Bonewerkz' path 3 are over Lever#15000: its box is 9 wide, his 13
struct CrateFloor final
{
    NavGraph mNav;
    World mWorld;
    s32 mLeverX = 0;
    s32 mStep = 0;

    // ledge: a ledge at 110 over the lever's cell and two cells each side of it, with a hoist up to it there
    explicit CrateFloor(s32 crateY, s32 fallIn, bool ledge = false)
    {
        NavInput in;
        in.mLines.push_back(Line(0, 160, 400, 160, 4));
        if (ledge)
        {
            NavGraph plain;
            plain.Build(in);
            const s32 x = plain.Nodes()[plain.NodeAt(170, 160, true, 8)].mX;
            const s32 step = NavGraph::GridStep(true);
            in.mLines.push_back(Line(x - 2 * step - step / 2, 110, x + 2 * step + step / 2, 110, 4));
            NavFeature hoist = Feature(FeatureKind::eHoist, x - step / 2, 110, x + step / 2, 160);
            hoist.mHalf = true;
            in.mFeatures.push_back(hoist);
        }
        mNav.Build(in);
        mStep = NavGraph::GridStep(true);
        mLeverX = mNav.Nodes()[mNav.NodeAt(170, 160, true, 8)].mX;
        RockAt crate;
        crate.mX = mLeverX - 9;
        crate.mY = crateY;
        crate.mHalf = true;
        crate.mFallIn = fallIn;
        crate.mBoxX1 = crate.mX - 5;
        crate.mBoxX2 = crate.mX + 4;
        mWorld.mFallers.push_back(crate);
    }

    // What it says of the walk from `cells` cells right of the lever's cell to it
    GoToTask::FallerCall Ask(s32 cells, s32& lastLeft, s32 waits, bool settled = true) const
    {
        const s32 x = mLeverX + cells * mStep;
        const s32 from = mNav.NodeAt(x, 160, true, 2);
        std::vector<s32> path;
        EXPECT_TRUE(mNav.FindPath(from, mNav.NodeAt(mLeverX, 160, true, 2), nullptr, path));
        return GoToTask::Faller(mNav, mWorld, path, from, x - 7, x + 6, settled, lastLeft, waits);
    }
};

TEST(BotFallers, AThingThatFallsTooOftenIsWaitedForFromTheCellBesideWhereItComesDown)
{
    const CrateFloor room(0, 20);
    s32 last = -1;
    // From three cells off: to the cell beside it first (the next one in is under it)
    GoToTask::FallerCall call = room.Ask(3, last, 0);
    EXPECT_EQ(call.mKind, GoToTask::FallerCall::eBeside);
    EXPECT_EQ(call.mBeside, room.mLeverX + room.mStep);
    EXPECT_FALSE(call.mUnder);
    // (what it had left is kept for the next asking)
    EXPECT_EQ(last, call.mLeft);
    EXPECT_GT(call.mNeed, call.mLeft);
    // (not while he is still on the move)
    EXPECT_EQ(room.Ask(3, last, 0, false).mKind, GoToTask::FallerCall::eWait);
    // There: waited for
    call = room.Ask(1, last, 0);
    EXPECT_EQ(call.mKind, GoToTask::FallerCall::eWait);
    ASSERT_NE(call.mWhat, nullptr);
    EXPECT_EQ(call.mWhat->mX, room.mLeverX - 9);
    // A crate 16 left of the lever's cell: his box there is clear of its box, and that is the cell beside it
    CrateFloor off(0, 20);
    off.mWorld.mFallers[0].mX -= 7;
    off.mWorld.mFallers[0].mBoxX1 -= 7;
    off.mWorld.mFallers[0].mBoxX2 -= 7;
    last = -1;
    call = off.Ask(3, last, 0);
    EXPECT_EQ(call.mKind, GoToTask::FallerCall::eBeside);
    EXPECT_EQ(call.mBeside, off.mLeverX);
    // (with no box given for it, the cell before: within reach of it is under it)
    off.mWorld.mFallers[0].mBoxX1 = 0;
    off.mWorld.mFallers[0].mBoxX2 = 0;
    last = -1;
    EXPECT_EQ(off.Ask(3, last, 0).mBeside, off.mLeverX + off.mStep);
    // (one that is not set going falls on nobody)
    CrateFloor still(0, -1);
    EXPECT_EQ(still.Ask(3, last, 0).mKind, GoToTask::FallerCall::eGo);
}

TEST(BotFallers, HeSetsOffFromBesideItJustBeforeItIsDownAndNotSooner)
{
    // His box is 11 from its box: in under it some 9 frames after he sets off. Four frames from the floor: go.
    s32 last = 30;
    CrateFloor low(110, 0);
    GoToTask::FallerCall call = low.Ask(1, last, 5);
    EXPECT_EQ(call.mKind, GoToTask::FallerCall::eGo);
    EXPECT_TRUE(call.mAllButDown);
    EXPECT_EQ(call.mEnters, 9);
    EXPECT_LE(call.mLeft + 5, call.mEnters);
    // (not on the first look at it: he has to have been stood there waiting)
    last = 30;
    EXPECT_EQ(low.Ask(1, last, 0).mKind, GoToTask::FallerCall::eWait);
    // (nor from two cells off: his box is further from it than a cell)
    last = 30;
    EXPECT_FALSE(low.Ask(2, last, 5).mAllButDown);
    // Higher up, with more frames left than that: he would be under it as it lands
    last = 30;
    CrateFloor high(60, 0);
    call = high.Ask(1, last, 5);
    EXPECT_EQ(call.mKind, GoToTask::FallerCall::eWait);
    EXPECT_GT(call.mLeft + 5, call.mEnters);
    // (a box not read from the game says nothing)
    last = 30;
    low.mWorld.mFallers[0].mBoxX1 = 0;
    low.mWorld.mFallers[0].mBoxX2 = 0;
    EXPECT_FALSE(low.Ask(1, last, 5).mAllButDown);
}

TEST(BotFallers, HeGoesAsItSmashesAndWaitsForNothingFromUnderOne)
{
    // It had 3 frames left and now has all its round again: smashed
    CrateFloor room(0, 30);
    s32 last = 3;
    GoToTask::FallerCall call = room.Ask(1, last, 5);
    EXPECT_EQ(call.mKind, GoToTask::FallerCall::eGo);
    EXPECT_TRUE(call.mSmashed);
    EXPECT_FALSE(call.mAllButDown);
    // (counting down as before it is no smash)
    last = call.mLeft + 1;
    EXPECT_EQ(room.Ask(1, last, 5).mKind, GoToTask::FallerCall::eWait);
    // Under it (at the lever's cell, on the way back out): go, whatever it has left
    const s32 x = room.mLeverX;
    const s32 from = room.mNav.NodeAt(x, 160, true, 2);
    std::vector<s32> path;
    ASSERT_TRUE(room.mNav.FindPath(from, room.mNav.NodeAt(x + 3 * room.mStep, 160, true, 2), nullptr, path));
    last = -1;
    call = GoToTask::Faller(room.mNav, room.mWorld, path, from, x - 7, x + 6, true, last, 0);
    EXPECT_TRUE(call.mUnder);
    EXPECT_EQ(call.mKind, GoToTask::FallerCall::eGo);
    // (and whatever else falls on the way out: the next crates along are not stood for under these)
    RockAt next = room.mWorld.mFallers[0];
    next.mX = x + 2 * room.mStep + 4;
    room.mWorld.mFallers.push_back(next);
    last = -1;
    call = GoToTask::Faller(room.mNav, room.mWorld, path, from, x - 7, x + 6, true, last, 0);
    EXPECT_TRUE(call.mUnder);
    EXPECT_EQ(call.mKind, GoToTask::FallerCall::eGo);
    room.mWorld.mFallers.pop_back();
    // (two cells from it he is not under it)
    last = -1;
    EXPECT_FALSE(room.Ask(2, last, 0).mUnder);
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

TEST(BotZ, ASligAsleepInTheBackgroundIsNotWatched)
{
    NavInput in;
    in.mLines.push_back(Line(0, 200, 749, 200, 0));
    NavGraph g;
    g.Build(in);
    World world;
    SligAt slig;
    slig.mX = 200;
    slig.mY = 180;
    slig.mZShoot = true;
    world.mSligs.push_back(slig);
    EXPECT_TRUE(GoToTask::ZShooterAbout(g, world, 100, 200));
    // (on its screen only)
    EXPECT_FALSE(GoToTask::ZShooterAbout(g, world, 500, 200));
    world.mSligs[0].mAsleep = true;
    EXPECT_FALSE(GoToTask::ZShooterAbout(g, world, 100, 200));
    world.mSligs[0].mAsleep = false;
    world.mSligs[0].mPossessed = true;
    EXPECT_FALSE(GoToTask::ZShooterAbout(g, world, 100, 200));
    world.mSligs[0].mPossessed = false;
    world.mSligs[0].mZShoot = false;
    EXPECT_FALSE(GoToTask::ZShooterAbout(g, world, 100, 200));
}

TEST(BotHop, TheHopDownToASligsLevelIsOnABackItHasJustTurned)
{
    // Never seen to face where he lands: its back may have been turned for long already
    s32 faced = -1;
    EXPECT_FALSE(GoToTask::HopOnBack(false, 100, faced));
    EXPECT_FALSE(GoToTask::HopOnBack(false, 5, faced));
    // It faces there: not now, and that is remembered
    EXPECT_FALSE(GoToTask::HopOnBack(true, 110, faced));
    EXPECT_EQ(faced, 110);
    // It has turned: now
    EXPECT_TRUE(GoToTask::HopOnBack(false, 112, faced));
    EXPECT_TRUE(GoToTask::HopOnBack(false, 118, faced));
    // (too long ago: it turns back before he is down and away)
    EXPECT_FALSE(GoToTask::HopOnBack(false, 119, faced));
    EXPECT_EQ(faced, 110);
}

TEST(BotClearSlig, AShotStopsAtTheEdgeOfTheScreenShown)
{
    NavInput in;
    in.mLines.push_back(Line(0, 200, 749, 200, 0));
    NavGraph g;
    g.Build(in);
    SligAt me;
    me.mX = 100;
    me.mY = 200;
    EXPECT_TRUE(ClearSligTask::ShotReaches(g, me, 350));
    EXPECT_FALSE(ClearSligTask::ShotReaches(g, me, 400));
    me.mX = 380;
    EXPECT_TRUE(ClearSligTask::ShotReaches(g, me, 400));
}

TEST(BotFliers, AFlyingSligWhoseTrackIsAScreenAndMoreOffIsNoThreat)
{
    NavInput in;
    in.mLines.push_back(Line(0, 200, 3000, 200, 0));
    in.mLines.push_back(Line(1500, 1000, 2500, 1000, 8));
    FlierAt flier;
    flier.mX = 2000;
    flier.mY = 1015;
    // Him 800 over its track and 700 left of its end, nothing to do near it
    EXPECT_TRUE(Domain::FlierFar(in, flier, 800, 200, nullptr));
    NavNode next;
    next.mX = 600;
    next.mY = 200;
    EXPECT_TRUE(Domain::FlierFar(in, flier, 800, 200, &next));
    // The next thing he has to do is under its track: it is one
    next.mX = 2000;
    next.mY = 1100;
    EXPECT_FALSE(Domain::FlierFar(in, flier, 800, 200, &next));
    // (or he is within a screen of the track's end himself, either way)
    EXPECT_FALSE(Domain::FlierFar(in, flier, 1200, 1000, nullptr));
    EXPECT_TRUE(Domain::FlierFar(in, flier, 1100, 1000, nullptr));
    EXPECT_FALSE(Domain::FlierFar(in, flier, 2000, 760, nullptr));
    EXPECT_TRUE(Domain::FlierFar(in, flier, 2000, 730, nullptr));
    // (a flier with no track found is not said to be far)
    in.mLines.pop_back();
    EXPECT_FALSE(Domain::FlierFar(in, flier, 800, 200, nullptr));
}

TEST(BotSlogs, AStretchWithNoLedgeOverItIsThrownAtFromItsOwnFloor)
{
    // The two-screen floor with nothing over it: the bone goes in from the floor, short of the stretch
    NavInput in;
    in.mLines.push_back(Line(0, 200, 749, 200, 0));
    NavFeature stretch = Feature(FeatureKind::eDanger, 0, 140, 374, 206);
    stretch.mA = 1;
    stretch.mId = 7;
    stretch.mSwitch = World::HazardSwitch(7);
    in.mFeatures.push_back(stretch);
    NavGraph g;
    g.Build(in);
    World world = PenWorld();
    world.mEntities[0].mInputs[4] = 200;
    world.mEntities[0].mY1 = 180;
    world.mEntities[0].mY2 = 200;
    world.mRocks = 2;
    const s32 abe = g.NodeAt(600, 200, false);
    ASSERT_GE(abe, 0);
    const Domain domain = Domain::Build(g, world, abe, nullptr);
    const Goap::Action* level = ActionNamed(domain, "Throw a bone to the Slogs at 0..374");
    ASSERT_NE(level, nullptr) << domain.Text();
    EXPECT_TRUE(Gives(*level, Key::Switch(World::HazardSwitch(7)), 1));
    const NavNode& from = g.Nodes()[domain.mSteps[level->mTag].mEdge];
    EXPECT_EQ(from.mY, 200);
    EXPECT_GT(from.mX, 374);
    // (with a ledge over the floor there is none: AStretchComeOntoAlongTheFloor..., thrown away from there instead)
}

TEST(BotFallers, WhatFallsComesDownAsFarAsTheFirstFloorUnderItAndTheHoistUpThereIsWaitedForFromUnderThatFloor)
{
    // The crate lands on the ledge at 110: the floor at 160 under it is walked whatever it does
    const CrateFloor room(0, 20, true);
    s32 last = -1;
    GoToTask::FallerCall call = room.Ask(3, last, 0);
    EXPECT_EQ(call.mKind, GoToTask::FallerCall::eGo);
    EXPECT_FALSE(call.mUnder);
    // Stood under the ledge at the hoist he is not under it, and the hoist up is waited for: it takes him to
    // where it lands
    const s32 from = room.mNav.NodeAt(room.mLeverX, 160, true, 2);
    const s32 top = room.mNav.NodeAt(room.mLeverX, 110, true, 2);
    ASSERT_GE(top, 0);
    const NavEdge* up = FindEdge(room.mNav, from, top, EdgeKind::eHoistUp);
    ASSERT_NE(up, nullptr);
    const std::vector<s32> path = {static_cast<s32>(up - room.mNav.Edges().data())};
    last = -1;
    call = GoToTask::Faller(room.mNav, room.mWorld, path, from, room.mLeverX - 7, room.mLeverX + 6, true, last, 0);
    EXPECT_FALSE(call.mUnder);
    EXPECT_EQ(call.mKind, GoToTask::FallerCall::eWait);
    // (not as it smashes: pulled up from then he is under the next one)
    last = 2;
    CrateFloor again(0, 30, true);
    call = GoToTask::Faller(again.mNav, again.mWorld, path, from, room.mLeverX - 7, room.mLeverX + 6, true, last, 4);
    EXPECT_EQ(call.mKind, GoToTask::FallerCall::eWait);
    // Gone up so as to hang from the ledge just after it is down: with 8 to 14 frames left of its fall
    const auto goes = [&](s32 fallIn)
    {
        CrateFloor at(0, fallIn, true);
        s32 l = -1;
        const GoToTask::FallerCall c = GoToTask::Faller(at.mNav, at.mWorld, path, from, room.mLeverX - 7, room.mLeverX + 6, true, l, 4);
        return c.mKind == GoToTask::FallerCall::eGo ? c.mLeft : -1;
    };
    s32 first = -1;
    s32 lastGo = -1;
    for (s32 in = 30; in >= 0; in--)
    {
        const s32 left = goes(in);
        if (left >= 0)
        {
            first = first < 0 ? left : first;
            lastGo = left;
        }
    }
    // (it is ten frames from the ceiling to the ledge)
    EXPECT_EQ(first, 14);
    EXPECT_EQ(lastGo, 10);
    // (half way down already is too late for this one)
    CrateFloor late(80, 0, true);
    last = -1;
    EXPECT_EQ(GoToTask::Faller(late.mNav, late.mWorld, path, from, room.mLeverX - 7, room.mLeverX + 6, true, last, 4).mKind, GoToTask::FallerCall::eWait);
    // On the ledge he is under it
    std::vector<s32> along;
    ASSERT_TRUE(room.mNav.FindPath(top, room.mNav.NodeAt(room.mLeverX + 2 * room.mStep, 110, true, 2), nullptr, along));
    last = -1;
    EXPECT_TRUE(GoToTask::Faller(room.mNav, room.mWorld, along, top, room.mLeverX - 7, room.mLeverX + 6, true, last, 0).mUnder);
}

TEST(BotFallers, NoWalkGoesInUnderOneThatIsBackBeforeHeIsThrough)
{
    // The 9-wide crate and his box at a walk: some 19 frames through under it
    CrateFloor room(0, 5);
    const NavNode& under = room.mNav.Nodes()[room.mNav.NodeAt(room.mLeverX, 160, true, 2)];
    const NavNode& beside = room.mNav.Nodes()[room.mNav.NodeAt(room.mLeverX + room.mStep, 160, true, 2)];
    // (how often it falls not known: nothing said)
    EXPECT_FALSE(Domain::TooFastToWalk(room.mNav, room.mWorld, under));
    // Every 15 frames (and three of its fall): no
    room.mWorld.mFallers[0].mEvery = 15;
    EXPECT_TRUE(Domain::TooFastToWalk(room.mNav, room.mWorld, under));
    EXPECT_FALSE(Domain::TooFastToWalk(room.mNav, room.mWorld, beside));
    // (on its way down, nearly at the floor, it is no less so)
    room.mWorld.mFallers[0].mY = 140;
    EXPECT_TRUE(Domain::TooFastToWalk(room.mNav, room.mWorld, under));
    room.mWorld.mFallers[0].mY = 160;
    EXPECT_TRUE(Domain::TooFastToWalk(room.mNav, room.mWorld, under));
    room.mWorld.mFallers[0].mY = 0;
    // Every 23, as over the lever of that path's first screen: walked
    room.mWorld.mFallers[0].mEvery = 23;
    EXPECT_FALSE(Domain::TooFastToWalk(room.mNav, room.mWorld, under));
    // (one that is not set going, or that lands on a ledge over the cell, is nothing)
    room.mWorld.mFallers[0].mEvery = 15;
    room.mWorld.mFallers[0].mFallIn = -1;
    EXPECT_FALSE(Domain::TooFastToWalk(room.mNav, room.mWorld, under));
    CrateFloor ledge(0, 5, true);
    ledge.mWorld.mFallers[0].mEvery = 15;
    EXPECT_FALSE(Domain::TooFastToWalk(ledge.mNav, ledge.mWorld, ledge.mNav.Nodes()[ledge.mNav.NodeAt(ledge.mLeverX, 160, true, 2)]));
    EXPECT_TRUE(Domain::TooFastToWalk(ledge.mNav, ledge.mWorld, ledge.mNav.Nodes()[ledge.mNav.NodeAt(ledge.mLeverX, 110, true, 2)]));
}

TEST(BotNav, AFallOfExactlyNinetyAtHalfScaleIsNoWayDownAndOneOfExactlyAHundredAndEightyAtFullScaleIs)
{
    const auto falls = [](s32 lowY, s32 type)
    {
        NavInput in;
        in.mLines.push_back(Line(100, 60, 200, 60, type));
        in.mLines.push_back(Line(0, lowY, 300, lowY, type));
        NavGraph g;
        g.Build(in);
        for (const NavEdge& e : g.Edges())
        {
            if (e.mKind == EdgeKind::eFall && g.Nodes()[e.mFrom].mY == 60 && g.Nodes()[e.mTo].mY == lowY)
            {
                return true;
            }
        }
        return false;
    };
    // Half scale (measured in Bonewerkz' path 3)
    EXPECT_TRUE(falls(149, 4));
    EXPECT_FALSE(falls(150, 4));
    EXPECT_FALSE(falls(170, 4));
    // Full scale (measured in Necrum's path 3)
    EXPECT_TRUE(falls(240, 0));
    EXPECT_FALSE(falls(241, 0));
}

TEST(BotFallers, OneTooFastToWalkUnderIsHoppedOverFromACellClearOfIt)
{
    CrateFloor room(0, 5);
    room.mWorld.mFallers[0].mEvery = 15;
    const auto way = [&room](s32 fromCells, s32 toCells)
    {
        std::vector<s32> path;
        EXPECT_TRUE(room.mNav.FindPath(room.mNav.NodeAt(room.mLeverX + fromCells * room.mStep, 160, true, 2), room.mNav.NodeAt(room.mLeverX + toCells * room.mStep, 160, true, 2), nullptr, path));
        return path;
    };
    // The crate is over the lever's cell and the one left of it: from a cell right of them to two cells left
    EXPECT_TRUE(GoToTask::HopsOver(room.mNav, room.mWorld, way(1, -2)));
    EXPECT_TRUE(GoToTask::HopsOver(room.mNav, room.mWorld, way(1, -5)));
    // (not from further off: the hop would come down under it)
    EXPECT_FALSE(GoToTask::HopsOver(room.mNav, room.mWorld, way(2, -2)));
    // (nor on a way that stops under it, or goes the other way)
    EXPECT_FALSE(GoToTask::HopsOver(room.mNav, room.mWorld, way(1, -1)));
    EXPECT_FALSE(GoToTask::HopsOver(room.mNav, room.mWorld, way(1, 5)));
    // A walk from further off stops at the cell the hop is from, and not once there
    EXPECT_EQ(GoToTask::StopBefore(room.mNav, room.mWorld, way(4, -5)), room.mLeverX + room.mStep);
    EXPECT_EQ(GoToTask::StopBefore(room.mNav, room.mWorld, way(1, -5)), -1);
    EXPECT_EQ(GoToTask::StopBefore(room.mNav, room.mWorld, way(4, 2)), -1);
    // One slow enough to walk under is walked under
    room.mWorld.mFallers[0].mEvery = 23;
    EXPECT_FALSE(GoToTask::HopsOver(room.mNav, room.mWorld, way(1, -2)));
    EXPECT_EQ(GoToTask::StopBefore(room.mNav, room.mWorld, way(4, -5)), -1);
}

TEST(BotFallers, AWayThatEndsUnderOneTooFastOrJumpsTwoAtOnceIsBarred)
{
    CrateFloor room(0, 5);
    room.mWorld.mFallers[0].mEvery = 15;
    NavEdge e;
    e.mKind = EdgeKind::eFall;
    e.mFrom = room.mNav.NodeAt(room.mLeverX + 3 * room.mStep, 160, true, 2);
    e.mTo = room.mNav.NodeAt(room.mLeverX, 160, true, 2);
    EXPECT_TRUE(Domain::FallersBar(room.mNav, room.mWorld, e));
    // (a walk in under it from a clear cell is not barred where there is a clear cell three on: it is hopped over
    // from there, GoToTask::HopsOver)
    e.mKind = EdgeKind::eWalk;
    e.mFrom = room.mNav.NodeAt(room.mLeverX + room.mStep, 160, true, 2);
    e.mTo = room.mNav.NodeAt(room.mLeverX, 160, true, 2);
    EXPECT_FALSE(Domain::FallersBar(room.mNav, room.mWorld, e));
    // (where the floor ends under it there is none, and the walk in is barred)
    {
        NavInput in;
        in.mLines.push_back(Line(room.mLeverX - room.mStep - room.mStep / 2, 160, 400, 160, 4));
        NavGraph ends;
        ends.Build(in);
        NavEdge walk;
        walk.mKind = EdgeKind::eWalk;
        walk.mFrom = ends.NodeAt(room.mLeverX + room.mStep, 160, true, 2);
        walk.mTo = ends.NodeAt(room.mLeverX, 160, true, 2);
        ASSERT_GE(walk.mFrom, 0);
        ASSERT_GE(walk.mTo, 0);
        EXPECT_TRUE(Domain::FallersBar(ends, room.mWorld, walk));
    }
    e.mKind = EdgeKind::eFall;
    e.mFrom = room.mNav.NodeAt(room.mLeverX + 3 * room.mStep, 160, true, 2);
    // A hop over the one is the way
    e.mKind = EdgeKind::eHop;
    e.mFrom = room.mNav.NodeAt(room.mLeverX + room.mStep, 160, true, 2);
    e.mTo = room.mNav.NodeAt(room.mLeverX - 2 * room.mStep, 160, true, 2);
    EXPECT_FALSE(Domain::FallersBar(room.mNav, room.mWorld, e));
    // A jump over two is not
    RockAt second = room.mWorld.mFallers[0];
    second.mX -= 4 * room.mStep;
    second.mBoxX1 -= 4 * room.mStep;
    second.mBoxX2 -= 4 * room.mStep;
    room.mWorld.mFallers.push_back(second);
    e.mKind = EdgeKind::eRunJump;
    e.mTo = room.mNav.NodeAt(room.mLeverX - 7 * room.mStep, 160, true, 2);
    EXPECT_TRUE(Domain::FallersBar(room.mNav, room.mWorld, e));
    // (whatever they are doing just now: one of them down past his floor is still one jumped over)
    room.mWorld.mFallers[1].mY = 190;
    EXPECT_TRUE(Domain::FallersBar(room.mNav, room.mWorld, e));
    room.mWorld.mFallers[1].mY = 0;
    // (walked, that stretch is not a jump: only where it ends counts)
    e.mKind = EdgeKind::eWalk;
    EXPECT_FALSE(Domain::FallersBar(room.mNav, room.mWorld, e));
    // The same from the map alone, their screen not shown: what is planned from a screen off knows of them
    room.mWorld.mFallersAt = room.mWorld.mFallers;
    room.mWorld.mFallers.clear();
    e.mKind = EdgeKind::eRunJump;
    EXPECT_TRUE(Domain::FallersBar(room.mNav, room.mWorld, e));
    EXPECT_EQ(room.mWorld.FallersKnown().size(), 2u);
    // (one that is there now is not counted twice)
    room.mWorld.mFallers.push_back(room.mWorld.mFallersAt[0]);
    EXPECT_EQ(room.mWorld.FallersKnown().size(), 2u);
    // (nothing falls: nothing barred)
    room.mWorld.mFallersAt.clear();
    room.mWorld.mFallers.clear();
    EXPECT_FALSE(Domain::FallersBar(room.mNav, room.mWorld, e));
}

TEST(BotNav, ALedgeAcrossAGapIsNotHoppedAtWhereHeIsUnderItsFloorByThenAndThatFloorHasAWallForAFace)
{
    // Bonewerkz' path 3 at half scale, the left lift's shaft: a floor that ends at 1927 with its ledge marked, a
    // gap of three cells, and the floor at 379 that begins at 1966. From its first cell the ledge is 4 cells off.
    const auto hops = [](bool wall, s32 leftY)
    {
        NavInput in;
        in.mLines.push_back(Line(1800, leftY, 1927, leftY, 4));
        in.mLines.push_back(Line(1966, 379, 2147, 379, 4));
        in.mLines.push_back(Line(1700, 560, 2200, 560, 4));
        if (wall)
        {
            in.mLines.push_back(Line(1927, leftY, 1927, 560, 5));
        }
        NavFeature edge = Feature(FeatureKind::eEdge, 1914, leftY, 1927, leftY + 12);
        edge.mHalf = true;
        edge.mA = 1;
        edge.mDir = 0;
        in.mFeatures.push_back(edge);
        NavGraph g;
        g.Build(in);
        for (const NavEdge& e : g.Edges())
        {
            if (e.mKind == EdgeKind::eHop && g.Nodes()[e.mFrom].mY == 379 && g.Nodes()[e.mTo].mY == leftY && g.Nodes()[e.mTo].mX < 1927)
            {
                return true;
            }
        }
        return false;
    };
    // No wall under the ledge: caught as he drops
    EXPECT_TRUE(hops(false, 380));
    // A wall for its face: he is up against it under the ledge
    EXPECT_FALSE(hops(true, 380));
    // (a ledge that much lower than his floor he is still over when he gets there)
    EXPECT_TRUE(hops(true, 420));
}

TEST(BotNav, ARunningJumpOverALiftsShaftTakesItsRunUpOverATrapDoorThatIsShut)
{
    // Bonewerkz' path 3: the floor at 379 from the shaft's side at 1966 to 2005, the trap door from 2006 to 2030
    // at 380, the left lift's bottom stop in the shaft (1927..1966), and the floor at 380 on its far side.
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(1890, 380, 1927, 380, 4));
    in.mLines.push_back(Line(1966, 379, 2005, 379, 4));
    in.mLines.push_back(Line(2031, 380, 2147, 380, 4));
    in.mLines.push_back(Line(1800, 560, 2200, 560, 4));
    NavFeature stop = Feature(FeatureKind::eLiftStop, 1927, 379, 1966, 390);
    stop.mHalf = true;
    stop.mId = 6;
    in.mFeatures.push_back(stop);
    NavFeature trap = Feature(FeatureKind::eTrapDoor, 2006, 380, 2030, 390);
    trap.mHalf = true;
    trap.mSwitch = 231;
    in.mFeatures.push_back(trap);
    NavGraph g;
    g.Build(in);
    const s32 land = g.NodeAt(1920, 380, true, 4);
    ASSERT_GE(land, 0);
    bool jump = false;
    for (const NavEdge& e : g.Edges())
    {
        if (e.mKind == EdgeKind::eRunJump && e.mTo == land && e.mLeft)
        {
            jump = true;
            // (from on the trap door, off the floor's last cell, over the lift's shaft)
            EXPECT_GT(g.Nodes()[e.mFrom].mX, 2005);
            EXPECT_EQ(e.mX, g.Nodes()[g.NodeAt(1972, 379, true, 4)].mX);
            EXPECT_GE(e.mShaft, 0);
        }
    }
    EXPECT_TRUE(jump);
}

TEST(BotNav, AHopDownIsNotOntoTheLastPixelsOfAFloorThatEndsThere)
{
    // Bonewerkz' path 3 at half scale: off 2503,61 to the right, at the floor at 99 below
    const auto hops = [](s32 floorEnd)
    {
        NavInput in;
        in.mLines.push_back(Line(2341, 61, 2512, 61, 4));
        in.mLines.push_back(Line(2496, 99, floorEnd, 99, 4));
        in.mLines.push_back(Line(2400, 300, 2700, 300, 4));
        NavGraph g;
        g.Build(in);
        for (const NavEdge& e : g.Edges())
        {
            if (e.mKind == EdgeKind::eHop && !e.mLeft && g.Nodes()[e.mFrom].mY == 61 && g.Nodes()[e.mTo].mY == 99)
            {
                return true;
            }
        }
        return false;
    };
    // The floor goes on past where he comes down: hopped
    EXPECT_TRUE(hops(2600));
    // It ends at 2549, where he comes down: not
    EXPECT_FALSE(hops(2549));
}

TEST(BotNav, AHoistUpFromUnderADrillThatGoesByOverheadIsAWayAndOneFromUnderACeilingIsNot)
{
    // Bonewerkz' path 4: the floor at 1239, the ledge at 1140 over its right end, a hoist up to it, and a drill
    // that goes along 500..651 at 1160..1184, next to the hoist's cell
    const auto up = [](bool drill, bool ceiling)
    {
        NavInput in;
        in.mIsAe = true;
        in.mLines.push_back(Line(479, 1239, 747, 1239, 0));
        in.mLines.push_back(Line(650, 1140, 750, 1140, 0));
        if (ceiling)
        {
            in.mLines.push_back(Line(600, 1210, 750, 1210, 3));
        }
        NavFeature hoist = Feature(FeatureKind::eHoist, 650, 1140, 674, 1240);
        hoist.mDir = 1;
        in.mFeatures.push_back(hoist);
        if (drill)
        {
            in.mFeatures.push_back(Feature(FeatureKind::eSweep, 500, 1160, 651, 1184));
        }
        NavGraph g;
        g.Build(in);
        const s32 foot = g.NodeAt(662, 1239, false, 4);
        const s32 top = g.NodeAt(662, 1140, false, 4);
        EXPECT_GE(foot, 0);
        EXPECT_GE(top, 0);
        if (drill && !ceiling)
        {
            EXPECT_TRUE(g.Nodes()[foot].mLow);
            EXPECT_GE(g.Nodes()[foot].mSweepHigh, 0);
        }
        return FindEdge(g, foot, top, EdgeKind::eHoistUp) != nullptr;
    };
    EXPECT_TRUE(up(false, false));
    EXPECT_TRUE(up(true, false));
    EXPECT_FALSE(up(false, true));
    EXPECT_FALSE(up(true, true));
}

TEST(BotUse, WhatAClockSetsIsOwedUntilItHasFollowedItsInput)
{
    World world;
    Entity clock = MakeEntity(EntityKind::eSwitchLogic, 9, 0, 0, 24, 24);
    clock.mHoldOnly = true;
    clock.mInputs[0] = 132;
    clock.mInputs[5] = 300;
    clock.mSwitch = 142;
    world.mEntities.push_back(clock);
    // The wheel not turned yet: nothing owed
    EXPECT_EQ(UseTask::ClockOwed(world, 132, 1), 0);
    world.mSwitches[132] = 1;
    EXPECT_EQ(UseTask::ClockOwed(world, 132, 1), 300);
    // (another switch's clock is none of this one's)
    EXPECT_EQ(UseTask::ClockOwed(world, 133, 1), 0);
    // It has followed
    world.mSwitches[142] = 1;
    EXPECT_EQ(UseTask::ClockOwed(world, 132, 1), 0);
    // (one with no delay is not waited for, nor a switch made of others that is no clock)
    world.mSwitches[142] = 0;
    world.mEntities[0].mInputs[5] = 0;
    EXPECT_EQ(UseTask::ClockOwed(world, 132, 1), 0);
    world.mEntities[0].mInputs[5] = 300;
    world.mEntities[0].mHoldOnly = false;
    EXPECT_EQ(UseTask::ClockOwed(world, 132, 1), 0);
}

TEST(BotNav, AHoistMarkedShortOfTheFloorIsCaughtByARunningJumpAndNotClimbedFromAStand)
{
    // Bonewerkz' first boiler: the floor at 1760, the ledge at 1660 from 2202, its hoist marked 1663..1743
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(1441, 1760, 3000, 1760, 0));
    in.mLines.push_back(Line(2202, 1660, 2502, 1660, 0));
    NavFeature hoist = Feature(FeatureKind::eHoist, 2200, 1663, 2224, 1743);
    hoist.mDir = 1;
    in.mFeatures.push_back(hoist);
    NavGraph g;
    g.Build(in);
    const s32 top = g.NodeAt(2212, 1660, false, 4);
    const s32 under = g.NodeAt(2212, 1760, false, 4);
    ASSERT_GE(top, 0);
    ASSERT_GE(under, 0);
    EXPECT_EQ(FindEdge(g, under, top, EdgeKind::eHoistUp), nullptr);
    bool jump = false;
    for (const NavEdge& e : g.Edges())
    {
        jump = jump || (e.mKind == EdgeKind::eRunJump && e.mTo == top && !e.mLeft && g.Nodes()[e.mFrom].mY == 1760);
    }
    EXPECT_TRUE(jump);
}

TEST(BotSweep, AHoistIsGoneUpOnlyWhenNoDrillIsInTheWayForAsLongAsItTakes)
{
    // A drill that goes along 300..500 at 70..90 (it is at 500 less its offset, 13 either side), at 3 a frame;
    // a hoist at 480 from the floor at 200 to the ledge at 100: he goes through 40..200 there
    World world;
    // Parked at the left end and off to the right at once: at the hoist within 56 frames
    world.mSweeps.push_back(DrillAt(200, 0));
    EXPECT_TRUE(GoToTask::PastDrills(world, 480, 200, 100, false, false));
    // (not at a hoist it does not come to)
    EXPECT_FALSE(GoToTask::PastDrills(world, 250, 200, 100, false, false));
    // (nor one under a ledge it is well over: he goes through 240..400)
    EXPECT_FALSE(GoToTask::PastDrills(world, 480, 400, 300, false, false));
    // At the hoist now: no
    world.mSweeps[0] = DrillAt(20, 2);
    EXPECT_TRUE(GoToTask::PastDrills(world, 480, 200, 100, false, false));
    // (a drill at the other scale is not his)
    world.mSweeps[0].mHalf = true;
    EXPECT_FALSE(GoToTask::PastDrills(world, 480, 200, 100, false, false));
    // No drill to be seen: gone up, unless he is under one the map has
    world.mSweeps.clear();
    EXPECT_FALSE(GoToTask::PastDrills(world, 480, 200, 100, false, false));
    EXPECT_TRUE(GoToTask::PastDrills(world, 480, 200, 100, false, true));
}

TEST(BotSlogs, HungFromAPlatformASlogIsOnHeStaysHungUntilItIsDownOffIt)
{
    // Bonewerkz' boilers 3 and 4: hung at 1587,1141, a Slog asleep on the next platform at 1650,1120
    World world;
    SlogAt slog;
    slog.mX = 1650;
    slog.mY = 1120;
    slog.mAsleep = true;
    world.mSlogs.push_back(slog);
    // Asleep by it: given the time to wake, and no longer
    EXPECT_TRUE(GoToTask::HungBySlog(world, 1587, 1141, false, 0));
    EXPECT_FALSE(GoToTask::HungBySlog(world, 1587, 1141, false, 30));
    // (one asleep further off, or on a floor well under, is nothing)
    world.mSlogs[0].mX = 1775;
    EXPECT_FALSE(GoToTask::HungBySlog(world, 1587, 1141, false, 0));
    world.mSlogs[0].mX = 1650;
    world.mSlogs[0].mY = 1240;
    EXPECT_FALSE(GoToTask::HungBySlog(world, 1587, 1141, false, 0));
    // Awake and on his platform, or in the air just off it: hung
    world.mSlogs[0].mAsleep = false;
    world.mSlogs[0].mX = 1553;
    world.mSlogs[0].mY = 1141;
    EXPECT_TRUE(GoToTask::HungBySlog(world, 1587, 1141, false, 60));
    world.mSlogs[0].mX = 1611;
    world.mSlogs[0].mY = 1143;
    EXPECT_TRUE(GoToTask::HungBySlog(world, 1587, 1141, false, 60));
    // Down off it: up
    world.mSlogs[0].mX = 1645;
    world.mSlogs[0].mY = 1179;
    EXPECT_FALSE(GoToTask::HungBySlog(world, 1587, 1141, false, 60));
    world.mSlogs[0].mY = 1240;
    EXPECT_FALSE(GoToTask::HungBySlog(world, 1587, 1141, false, 60));
}

TEST(BotNav, ARunningJumpUpAHoistWithTwoCellsOfRunUpWhereTheFloorEndsThere)
{
    // Bonewerkz' boilers 3 and 4: the ledge at 960 from 1650 to 1725, the ledge at 860 beyond the gap with its
    // hoist marked 860..945 at 1575..1599
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(1650, 960, 1725, 960, 0));
    in.mLines.push_back(Line(1525, 860, 1600, 860, 0));
    in.mLines.push_back(Line(1125, 1240, 1872, 1240, 0));
    NavFeature hoist = Feature(FeatureKind::eHoist, 1575, 860, 1599, 945);
    hoist.mDir = 0;
    in.mFeatures.push_back(hoist);
    NavGraph g;
    g.Build(in);
    const s32 from = g.NodeAt(1712, 960, false, 4);
    const s32 top = g.NodeAt(1587, 860, false, 4);
    ASSERT_GE(from, 0);
    ASSERT_GE(top, 0);
    const NavEdge* jump = FindEdge(g, from, top, EdgeKind::eRunJump);
    ASSERT_NE(jump, nullptr);
    // (off the ledge's last cell, two on from where he stands)
    EXPECT_EQ(jump->mX, g.Nodes()[g.NodeAt(1662, 960, false, 4)].mX);
    EXPECT_TRUE(jump->mLeft);
}

TEST(BotSlogs, AZoneThatSetsSlogsOnHimIsGoneThroughAtARunAwayFromThem)
{
    World world = PenWorld();
    world.mEntities[0].mInputs[5] = 23;
    // (the Slog of the stretch is at 112, on the floor at 100)
    EXPECT_EQ(SwitchZoneTask::SetsSlogsOn(world, 23, 300, 100), 1);
    EXPECT_EQ(SwitchZoneTask::SetsSlogsOn(world, 23, 50, 100), -1);
    // (another switch's zone, or Slogs on another floor, or ones that are gone: walked into as ever)
    EXPECT_EQ(SwitchZoneTask::SetsSlogsOn(world, 24, 300, 100), 0);
    EXPECT_EQ(SwitchZoneTask::SetsSlogsOn(world, 23, 300, 300), 0);
    world.mEntities[0].mGone = true;
    EXPECT_EQ(SwitchZoneTask::SetsSlogsOn(world, 23, 300, 100), 0);
}

TEST(BotNav, ARunningJumpOffAFloorsEndDownToAFloorUnderItIsThereAndDear)
{
    // Bonewerkz' Executive Office: the platform at 100 that ends at 1775, the floor at 200 under and past it
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(1625, 100, 1775, 100, 0));
    in.mLines.push_back(Line(375, 200, 2600, 200, 0));
    NavGraph g;
    g.Build(in);
    const s32 from = g.NodeAt(1687, 100, false, 4);
    const s32 land = g.NodeAt(1887, 200, false, 4);
    ASSERT_GE(from, 0);
    ASSERT_GE(land, 0);
    const NavEdge* jump = FindEdge(g, from, land, EdgeKind::eRunJump);
    ASSERT_NE(jump, nullptr);
    // (off the platform's last cell, three cells of run-up before it)
    EXPECT_EQ(jump->mX, g.Nodes()[g.NodeAt(1762, 100, false, 4)].mX);
    EXPECT_FALSE(jump->mLeft);
    // (dear: the hop off the same end is what a way is found by when there is time)
    EXPECT_EQ(jump->mCost, NavGraph::kRunDownCost);
    const NavEdge* hop = FindEdge(g, g.NodeAt(1762, 100, false, 4), g.NodeAt(1862, 200, false, 4), EdgeKind::eHop);
    ASSERT_NE(hop, nullptr);
    EXPECT_LT(hop->mCost, 1000);
}

TEST(BotSweep, ADrillThatStandsStillAsItsSwitchIsIsKnownOfWhereItReaches)
{
    World world;
    Entity drill = MakeEntity(EntityKind::eDrill, 9, 2525, 17, 2549, 80);
    drill.mSwitch = 201;
    // (one that runs while its switch is on, and starts off)
    drill.mInputs[0] = 1;
    drill.mInputs[1] = 0;
    world.mEntities.push_back(drill);
    // Off: it stands, and the cells under it are ones to go a step at a time
    EXPECT_TRUE(GoToTask::DormantDrillOver(world, 2537, 100, false));
    EXPECT_TRUE(GoToTask::DormantDrillOver(world, 2512, 100, false));
    EXPECT_FALSE(GoToTask::DormantDrillOver(world, 2487, 100, false));
    // (not one over a floor well under it)
    EXPECT_FALSE(GoToTask::DormantDrillOver(world, 2537, 200, false));
    // Set going: it is a drill at work, which is timed, and no longer this
    world.mSwitches[201] = 1;
    EXPECT_FALSE(GoToTask::DormantDrillOver(world, 2537, 100, false));
    // (one no switch turns is never this)
    world.mSwitches[201] = 0;
    world.mEntities[0].mInputs[0] = 0;
    EXPECT_FALSE(GoToTask::DormantDrillOver(world, 2537, 100, false));
}

// A floor, a lift from its end down to a floor that goes on from under it
static NavInput GlukkonLiftRoom()
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 100, 100, 0));
    in.mLines.push_back(Line(176, 400, 400, 400, 0));
    NavFeature top = Feature(FeatureKind::eLiftStop, 100, 100, 176, 124);
    top.mA = 1;
    in.mFeatures.push_back(top);
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 100, 400, 176, 424));
    return in;
}

TEST(BotGlukkon, ItsWayGoesDownALiftASligWorksForItFromACellThatIsNotTheMiddle)
{
    // (Slig.cpp: told "Do it" in the middle of a lift, a Slig works it. The Glukkon rides beside it.)
    NavGraph g;
    g.Build(GlukkonLiftRoom());
    std::vector<s32> nodes;
    std::vector<bool> hops;
    std::vector<bool> lifts;
    ASSERT_TRUE(Domain::GlukkonWayTo(g, World(), 37, 100, false, 307, 317, 400, nullptr, &nodes, &hops, &lifts));
    ASSERT_EQ(nodes.size(), lifts.size());
    s32 rides = 0;
    for (std::size_t i = 1; i < nodes.size(); i++)
    {
        if (lifts[i])
        {
            rides++;
            EXPECT_EQ(g.Nodes()[nodes[i - 1]].mY, 100);
            EXPECT_EQ(g.Nodes()[nodes[i]].mY, 400);
            EXPECT_NE(g.Nodes()[nodes[i - 1]].mX, 137);
            EXPECT_EQ(g.Nodes()[nodes[i - 1]].mX, g.Nodes()[nodes[i]].mX);
        }
    }
    EXPECT_EQ(rides, 1);
    // (from the middle of the platform, which is the Slig's, it steps aside first)
    nodes.clear();
    hops.clear();
    lifts.clear();
    ASSERT_TRUE(Domain::GlukkonWayTo(g, World(), 137, 100, false, 307, 317, 400, nullptr, &nodes, &hops, &lifts));
    ASSERT_GE(lifts.size(), 2u);
    EXPECT_FALSE(lifts[1]);
    EXPECT_EQ(g.Nodes()[nodes[1]].mY, 100);
}

TEST(BotGlukkon, ItDoesNotWalkOntoALiftsStopWhereTheLiftIsNot)
{
    // The lift starts at the top: from the floor below there is nothing to stand on at its lower stop
    NavGraph g;
    g.Build(GlukkonLiftRoom());
    EXPECT_FALSE(Domain::GlukkonWayTo(g, World(), 312, 400, false, 30, 40, 100));
    // (with the lift down there, it is walked onto and ridden up)
    World world;
    world.mLifts.push_back({100, 176, 400});
    EXPECT_TRUE(Domain::GlukkonWayTo(g, world, 312, 400, false, 30, 40, 100));
    // (and then the upper stop is the one with no lift at it)
    EXPECT_FALSE(Domain::GlukkonWayTo(g, world, 37, 100, false, 307, 317, 400));
}

TEST(BotGlukkon, ItDoesNotGoIntoACellADrillIsIn)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 300, 100, 0));
    NavGraph g;
    g.Build(in);
    World world;
    SweepAt drill;
    drill.mX1 = 100;
    drill.mX2 = 124;
    drill.mY1 = 60;
    drill.mY2 = 100;
    drill.mOffset = 100 * 256;
    drill.mTravel = 200 * 256;
    drill.mPhase = 1;
    world.mSweeps.push_back(drill);
    EXPECT_FALSE(Domain::GlukkonWayTo(g, world, 37, 100, false, 232, 242, 100));
    // (one that is parked is no bar, nor one well over its head)
    world.mSweeps[0].mPhase = 0;
    world.mSweeps[0].mWillStart = false;
    EXPECT_TRUE(Domain::GlukkonWayTo(g, world, 37, 100, false, 232, 242, 100));
    // (parked, whether or not it would start again: what it is going to do is the lever's to say)
    world.mSweeps[0].mWillStart = true;
    world.mSweeps[0].mSpeed = 256;
    world.mSweeps[0].mVertical = true;
    EXPECT_TRUE(Domain::GlukkonWayTo(g, world, 37, 100, false, 232, 242, 100));
    world.mSweeps[0].mSpeed = 0;
    world.mSweeps[0].mVertical = false;
    world.mSweeps[0].mPhase = 1;
    world.mSweeps[0].mY1 = 0;
    world.mSweeps[0].mY2 = 40;
    EXPECT_TRUE(Domain::GlukkonWayTo(g, world, 37, 100, false, 232, 242, 100));
}

TEST(BotNav, AWellWhoseSwitchIsTheOneAlwaysOnIsAWayOutWhereItLeadsWithItOn)
{
    // (Bonewerkz' Executive Office: the well out of it has switch 1)
    NavInput in;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    NavFeature well = Feature(FeatureKind::eWellExpress, 100, 76, 124, 100);
    well.mSwitch = 1;
    well.mOnDestPath = 4;
    well.mOnDestCamera = 1;
    in.mFeatures.push_back(well);
    NavGraph g;
    g.Build(in);
    ASSERT_EQ(g.Exits().size(), 1u);
    EXPECT_EQ(g.Input().mFeatures[g.Exits()[0].mFeature].mKind, FeatureKind::eWellExpress);
    in.mFeatures[0].mOnDestPath = -1;
    NavGraph stays;
    stays.Build(in);
    EXPECT_TRUE(stays.Exits().empty());
}

// A floor across three screens, with a transition at each end of the middle one to the screen beyond it
static NavInput HiddenPassage()
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 1125, 100, 0));
    NavFeature right = Feature(FeatureKind::ePathExit, 375, 57, 426, 108);
    right.mAnyScale = true;
    right.mDestCamera = 7;
    in.mFeatures.push_back(right);
    NavFeature left = Feature(FeatureKind::ePathExit, 699, 57, 750, 108);
    left.mAnyScale = true;
    left.mDestCamera = 5;
    in.mFeatures.push_back(left);
    // (something of each of those screens, which says where it is)
    NavFeature seven = Feature(FeatureKind::eZCover, 900, 0, 910, 10);
    seven.mCamera = 7;
    seven.mCell = 2;
    in.mFeatures.push_back(seven);
    NavFeature five = Feature(FeatureKind::eZCover, 100, 0, 110, 10);
    five.mCamera = 5;
    five.mCell = 0;
    in.mFeatures.push_back(five);
    return in;
}

TEST(BotNav, ATransitionToAScreenOfThisPathPutsHimOnThatScreenAndIsNoWayOut)
{
    // (Bonewerkz' Executive Office, measured: rolled into at 1862, he was at 2262 the frame after: as far into
    // the screen it names as he was into the one he left)
    NavGraph g;
    g.Build(HiddenPassage());
    EXPECT_TRUE(g.Exits().empty());
    const s32 last = g.NodeAt(362, 100, false);
    const s32 in = g.NodeAt(387, 100, false);
    const s32 beyond = g.NodeAt(762, 100, false);
    ASSERT_GE(last, 0);
    ASSERT_GE(in, 0);
    ASSERT_GE(beyond, 0);
    EXPECT_TRUE(HasEdge(g, last, beyond, EdgeKind::eWalk));
    EXPECT_FALSE(HasEdge(g, last, in, EdgeKind::eWalk));
    // (and back: from the first cell of that screen into the box at the other end of the passage)
    EXPECT_TRUE(HasEdge(g, beyond, last, EdgeKind::eWalk));
    // (a step from one cell of the box to the next is as it was: he is gone by then)
    EXPECT_TRUE(HasEdge(g, in, g.NodeAt(412, 100, false), EdgeKind::eWalk));
    // (a step within a screen is as it was)
    EXPECT_TRUE(HasEdge(g, g.NodeAt(337, 100, false), last, EdgeKind::eWalk));
}

TEST(BotNav, ATransitionThatLeadsToAnotherPathIsStillAWayOut)
{
    NavInput in = HiddenPassage();
    in.mFeatures[0].mDestPath = 3;
    in.mFeatures[0].mDestLevel = 2;
    NavGraph g;
    g.Build(in);
    EXPECT_FALSE(g.Exits().empty());
    EXPECT_TRUE(HasEdge(g, g.NodeAt(362, 100, false), g.NodeAt(387, 100, false), EdgeKind::eWalk));
}

// Two doors that lead to each other, one of which names its path by number and another level
static NavInput TwinLevelDoors(s32 path)
{
    NavInput in;
    in.mPath = path;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    in.mLines.push_back(Line(0, 300, 400, 300, 0));
    NavFeature a = Feature(FeatureKind::eDoor, 350, 80, 374, 104);
    a.mA = 1;
    a.mB = 2;
    a.mCamera = 1;
    a.mDestCamera = 2;
    a.mDestPath = 9;
    a.mDestLevel = 5;
    in.mFeatures.push_back(a);
    NavFeature b = Feature(FeatureKind::eDoor, 50, 280, 74, 304);
    b.mA = 2;
    b.mB = 1;
    b.mCamera = 2;
    b.mDestCamera = 1;
    in.mFeatures.push_back(b);
    return in;
}

TEST(BotNav, ADoorThatNamesThisVeryPathOfAnotherLevelIsADoorOfThisPath)
{
    // (a level that ends in another's paths. Bonewerkz' Executive Office: the door Abe comes out of names
    // Bonewerkz' path 9, which is the one he is in; gone into as a way out, it led back to the hand panel.)
    NavGraph g;
    g.Build(TwinLevelDoors(9));
    EXPECT_TRUE(g.Exits().empty());
    EXPECT_TRUE(HasEdge(g, g.NodeAt(362, 100, false), g.NodeAt(62, 300, false), EdgeKind::eDoor));
    // (of any other path it is the way out it says it is)
    NavGraph other;
    other.Build(TwinLevelDoors(3));
    ASSERT_EQ(other.Exits().size(), 1u);
    EXPECT_FALSE(HasEdge(other, other.NodeAt(362, 100, false), other.NodeAt(62, 300, false), EdgeKind::eDoor));
}

// A floor with a lever at its start, and a drill the lever's switch sets going over a Slog put to sleep
static World DrilledSlogWorld()
{
    World world;
    Entity lever = MakeEntity(EntityKind::eLever, 10, 50, 80, 124, 104);
    lever.mSwitch = 76;
    lever.mOp = 2;
    world.mEntities.push_back(lever);
    Entity drill = MakeEntity(EntityKind::eDrill, 20, 300, 0, 324, 100);
    drill.mSwitch = 76;
    drill.mInputs[0] = 1;
    world.mEntities.push_back(drill);
    RockAt slog;
    slog.mX = 312;
    slog.mY = 100;
    world.mSlogsAsleepAt.push_back(slog);
    world.mSlogsAsleepGone.push_back(false);
    return world;
}

TEST(BotSlogs, ADrillOverSlogsAsleepStandsForThemUntilTheyAreDead)
{
    World world = DrilledSlogWorld();
    const Entity& drill = world.mEntities[1];
    EXPECT_EQ(world.SlogsAsleepUnder(drill), 1);
    EXPECT_EQ(world.Switch(World::HazardSwitch(drill.mId)), 0);
    // (one a cell and more to the side of it is not under it, nor one on another floor)
    world.mSlogsAsleepAt[0].mX = 350;
    EXPECT_EQ(world.SlogsAsleepUnder(drill), 0);
    world.mSlogsAsleepAt[0].mX = 312;
    world.mSlogsAsleepAt[0].mY = 300;
    EXPECT_EQ(world.SlogsAsleepUnder(drill), 0);
    world.mSlogsAsleepAt[0].mY = 100;
    world.mSlogsAsleepGone[0] = true;
    EXPECT_EQ(world.SlogsAsleepUnder(drill), 0);
    EXPECT_EQ(world.Switch(World::HazardSwitch(drill.mId)), 1);
}

TEST(BotSlogs, TheLeverOfDrillsOverSlogsAsleepIsPulledTwiceToBeRidOfThem)
{
    // ("Stand beside the lever and pull it twice, once to drill the Slogs and once to turn the drills back off.")
    NavInput in;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    NavGraph g;
    g.Build(in);
    World world = DrilledSlogWorld();
    const auto drillAction = [&](const Domain& d) -> const Goap::Action*
    {
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.compare(0, 15, "Drill the Slogs") == 0)
            {
                return &a;
            }
        }
        return nullptr;
    };
    const Domain d = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr);
    const Goap::Action* twice = drillAction(d);
    ASSERT_NE(twice, nullptr);
    EXPECT_EQ(d.mSteps[twice->mTag].mKind, StepKind::eDrillSlogs);
    EXPECT_EQ(d.mSteps[twice->mTag].mEntity, 10u);
    // (from where the lever is, with the drills off; what it gives is the Slogs dead, and the switch as it was)
    EXPECT_NE(std::find(twice->mPre.begin(), twice->mPre.end(), Goap::Fact{Key::Switch(76), 0}), twice->mPre.end());
    ASSERT_EQ(twice->mEffects.size(), 1u);
    EXPECT_EQ(twice->mEffects[0], (Goap::Fact{Key::Switch(World::HazardSwitch(20)), 1}));
    // (none with the Slogs dead, nor for a drill no switch turns or one with no Slog under it)
    World dead = world;
    dead.mSlogsAsleepGone[0] = true;
    EXPECT_EQ(drillAction(Domain::Build(g, dead, g.NodeAt(12, 100, false), nullptr)), nullptr);
    World always = world;
    always.mEntities[1].mInputs[0] = 0;
    EXPECT_EQ(drillAction(Domain::Build(g, always, g.NodeAt(12, 100, false), nullptr)), nullptr);
}

TEST(BotSlogs, AWayOutUnderADrillASwitchSetsGoingWantsThatSwitchOff)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    NavFeature well = Feature(FeatureKind::eWellExpress, 300, 76, 324, 100);
    well.mDestPath = 4;
    well.mDestCamera = 1;
    in.mFeatures.push_back(well);
    NavGraph g;
    g.Build(in);
    World world = DrilledSlogWorld();
    const auto exitWants = [&](const World& w)
    {
        const Domain d = Domain::Build(g, w, g.NodeAt(12, 100, false), nullptr);
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.compare(0, 5, "Exit ") == 0)
            {
                return std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Switch(76), 0}) != a.mPre.end();
            }
        }
        ADD_FAILURE() << "no exit";
        return false;
    };
    EXPECT_TRUE(exitWants(world));
    // (a drill that is not over the well is nothing to it)
    World aside = world;
    aside.mEntities[1].mX1 = 200;
    aside.mEntities[1].mX2 = 224;
    EXPECT_FALSE(exitWants(aside));
}

// The Mines' path 2 by Secret 5: a ledge on one screen over the floor of an awake Slig on the screen below, a hoist up from
// that floor a cell past the Slig, and the floor going on left onto the next screen. The Slig is of the map, not made yet.
static NavInput RollPastRoom()
{
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(600, 720, 824, 720, 0));
    in.mLines.push_back(Line(650, 880, 875, 880, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 800, 720, 824, 875));
    return in;
}

TEST(BotDomain, ARunThatSavesRollsPastASligNotMadeYet)
{
    NavGraph g;
    g.Build(RollPastRoom());
    World world;
    // (facing right, on the screen of 750..1125, 780..1040)
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 13000, 775, 860, 799, 884));
    const s32 top = g.NodeAt(612, 720, false);
    const s32 floor = g.NodeAt(712, 880, false);
    ASSERT_GE(top, 0);
    ASSERT_GE(floor, 0);
    const auto stepsOf = [](const Domain& d, const Goap::Plan& plan, StepKind kind)
    {
        s32 n = 0;
        for (s32 s : plan.mSteps)
        {
            n += d.mSteps[d.mActions[s].mTag].mKind == kind ? 1 : 0;
        }
        return n;
    };

    // (a region as the planner has it: its number + 1)
    const auto region = [](const Domain& d, s32 node)
    {
        return Goap::Fact{1, d.mRegions[node] + 1};
    };

    // In: off the ledge in front of it and rolled past it, onto the next screen
    const Domain in = Domain::Build(g, world, top, nullptr, false, true);
    s32 drops = 0;
    for (const Goap::Action& a : in.mActions)
    {
        const DomainStep& st = in.mSteps[a.mTag];
        if (st.mKind == StepKind::eDropPast)
        {
            drops++;
            EXPECT_EQ(st.mEntity, 13000u);
            EXPECT_EQ(g.Nodes()[g.Edges()[st.mEdge].mFrom].mX, 812);
            EXPECT_EQ(g.Nodes()[st.mOther].mX, 712);
            EXPECT_NE(std::find(a.mPre.begin(), a.mPre.end(), region(in, top)), a.mPre.end());
            EXPECT_NE(std::find(a.mEffects.begin(), a.mEffects.end(), region(in, floor)), a.mEffects.end());
        }
    }
    EXPECT_EQ(drops, 1);

    // Out: rolled in behind it, past it and up the hoist; the hoist on its own wants it dead
    const Domain out = Domain::Build(g, world, floor, nullptr, false, true);
    const Goap::Plan up = Goap::Planner::Find(out.mStart, {region(out, top)}, out.mActions);
    ASSERT_TRUE(up.mFound) << up.mMiss;
    EXPECT_EQ(stepsOf(out, up, StepKind::eRollPast), 1);
    for (std::size_t a = 0; a < out.mActions.size(); a++)
    {
        const DomainStep& st = out.mSteps[out.mActions[a].mTag];
        if (st.mKind == StepKind::eCross && g.Edges()[st.mEdge].mKind == EdgeKind::eHoistUp && g.Edges()[st.mEdge].mFrom == g.NodeAt(812, 880, false))
        {
            EXPECT_NE(std::find(out.mActions[a].mPre.begin(), out.mActions[a].mPre.end(), Goap::Fact{Key::Mud(13000), 2}), out.mActions[a].mPre.end());
        }
    }

    // A run that saves nobody leaves it all as it was
    const Domain any = Domain::Build(g, world, top, nullptr);
    for (const DomainStep& st : any.mSteps)
    {
        EXPECT_NE(st.mKind, StepKind::eDropPast);
        EXPECT_NE(st.mKind, StepKind::eRollPast);
    }
}

// The Mines' path 2 by Secret 4: a ledge whose left end is over nothing, and a hidden well far down under the flight off
// that end, which throws him onto a floor further left. Off the end at a run he comes down into the well: a way only in
// the graph of a run that saves Mudokons.
TEST(BotNav, ARunThatSavesRunjumpsOffALedgeEndIntoAHiddenWell)
{
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(650, 960, 800, 960, 0));
    in.mLines.push_back(Line(200, 1020, 500, 1020, 0));
    in.mLines.push_back(Line(500, 1280, 525, 1280, 0));
    NavFeature well = Feature(FeatureKind::eWellLocal, 500, 1256, 524, 1280);
    well.mC = 412;
    well.mD = 1000;
    in.mFeatures.push_back(well);
    // (from the run-up's start, taken off at the end, 662)
    const auto intoWell = [](const NavGraph& g)
    {
        bool found = false;
        for (const NavEdge& e : g.Edges())
        {
            found = found || (g.Nodes()[e.mFrom].mY == 960 && e.mKind == EdgeKind::eRunJump && e.mWell >= 0 && e.mLeft && e.mX == 662);
        }
        return found;
    };
    NavGraph any;
    any.Build(in);
    EXPECT_FALSE(intoWell(any));
    in.mSaves = true;
    NavGraph saves;
    saves.Build(in);
    EXPECT_TRUE(intoWell(saves));
    // (and with a wall behind that leaves two cells to run up in, as by the Mines' ledge: from 712)
    in.mLines.push_back(Line(725, 280, 725, 1400, 2));
    NavGraph walled;
    walled.Build(in);
    EXPECT_TRUE(intoWell(walled));
    // (not into a well a little below: that is a fall, or a walk)
    in.mFeatures[0].mY1 = 1000;
    in.mFeatures[0].mY2 = 1024;
    NavGraph near;
    near.Build(in);
    EXPECT_FALSE(intoWell(near));
}

// The Mines' path 2 by Secret 4: a door on the foreground floor to a background floor on the same screen, along which two
// Sligs walk on the next screen. A run that saves Mudokons draws them to the door and takes them over from it, and goes
// onto their floor only with them dead.
TEST(BotDomain, ARunThatSavesDrawsSligsToADoor)
{
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(200, 1020, 500, 1020, 0));
    in.mLines.push_back(Line(150, 920, 620, 920, 4));
    NavFeature fg = Feature(FeatureKind::eDoor, 300, 996, 324, 1020);
    fg.mA = 1;
    fg.mB = 2;
    fg.mCamera = 1;
    fg.mDestCamera = 1;
    NavFeature bg = Feature(FeatureKind::eDoor, 254, 896, 278, 920);
    bg.mA = 2;
    bg.mB = 1;
    bg.mCamera = 1;
    bg.mDestCamera = 1;
    bg.mHalf = true;
    in.mFeatures = {fg, bg};
    in.mSaves = true;
    NavGraph g;
    g.Build(in);
    const s32 out = g.NodeAt(312, 1020, false);
    const s32 floor = g.NodeAt(266, 920, true);
    ASSERT_GE(out, 0);
    ASSERT_GE(floor, 0);
    ASSERT_TRUE(HasEdge(g, out, floor, EdgeKind::eDoor));
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 27005, 425, 902, 449, 926));
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 27006, 499, 902, 524, 926));
    world.mEntities[0].mHalf = true;
    world.mEntities[1].mHalf = true;
    const auto region = [](const Domain& d, s32 node)
    {
        return Goap::Fact{Key::kRegion, d.mRegions[node] + 1};
    };

    const Domain d = Domain::Build(g, world, out, nullptr, false, true);
    EXPECT_NE(d.mRegions[out], d.mRegions[floor]);
    s32 draws = 0;
    for (const Goap::Action& a : d.mActions)
    {
        const DomainStep& st = d.mSteps[a.mTag];
        if (st.mKind == StepKind::eDoorDraw)
        {
            draws++;
            EXPECT_EQ(st.mEdge >= 0 ? g.Edges()[st.mEdge].mFrom : -1, out);
            EXPECT_NE(std::find(a.mPre.begin(), a.mPre.end(), region(d, out)), a.mPre.end());
            EXPECT_NE(std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Mud(27005), 2}), a.mEffects.end());
            EXPECT_NE(std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Mud(27006), 2}), a.mEffects.end());
        }
        // (the way onto their floor wants them dead)
        if (st.mKind == StepKind::eCross && st.mEdge >= 0 && g.Edges()[st.mEdge].mTo == floor)
        {
            EXPECT_NE(std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Mud(27005), 2}), a.mPre.end());
        }
    }
    EXPECT_EQ(draws, 1);
    const Goap::Plan onto = Goap::Planner::Find(d.mStart, {region(d, floor)}, d.mActions);
    ASSERT_TRUE(onto.mFound) << onto.mMiss;
    EXPECT_EQ(d.mSteps[d.mActions[onto.mSteps[0]].mTag].mKind, StepKind::eDoorDraw);

    // One of them asleep by the map: not drawn
    World asleep = world;
    asleep.mEntities[1].mState = 1;
    const Domain none = Domain::Build(g, asleep, out, nullptr, false, true);
    for (const DomainStep& st : none.mSteps)
    {
        EXPECT_NE(st.mKind, StepKind::eDoorDraw);
    }
    // A run that saves nobody leaves it all as it was
    const Domain any = Domain::Build(g, world, out, nullptr);
    EXPECT_EQ(any.mRegions[out], any.mRegions[floor]);
    for (const DomainStep& st : any.mSteps)
    {
        EXPECT_NE(st.mKind, StepKind::eDoorDraw);
    }
}

// The Mines' path 2 by Secret 4: a mine in front of a door on a floor below the floor of a Slig, whose end it drops off
// onto the mine. A run that saves Mudokons takes the Slig over from the ledge above and walks it onto the mine.
TEST(BotDomain, ARunThatSavesWalksATakenOverSligOntoAMine)
{
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(425, 621, 550, 621, 4));
    in.mLines.push_back(Line(525, 680, 675, 680, 4));
    in.mLines.push_back(Line(475, 740, 600, 740, 4));
    NavGraph g;
    g.Build(in);
    const s32 top = g.NodeAt(487, 621, true);
    ASSERT_GE(top, 0);
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 21004, 625, 660, 649, 684));
    world.mEntities[0].mHalf = true;
    world.mEntities.push_back(MakeEntity(EntityKind::eMine, 21006, 506, 729, 518, 742));
    world.mEntities[1].mHalf = true;
    world.mEntities[1].mSwitch = 22006;
    const auto ontoMine = [](const Domain& d)
    {
        s32 n = 0;
        for (const Goap::Action& a : d.mActions)
        {
            if (d.mSteps[a.mTag].mKind == StepKind::eBurstSlig && d.mSteps[a.mTag].mOnto == 21006 + 1)
            {
                n++;
                EXPECT_NE(std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Switch(22006), 1}), a.mEffects.end());
                EXPECT_NE(std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Mud(21004), 2}), a.mEffects.end());
            }
        }
        return n;
    };
    EXPECT_GE(ontoMine(Domain::Build(g, world, top, nullptr, false, true)), 1);
    EXPECT_EQ(ontoMine(Domain::Build(g, world, top, nullptr)), 0);
}

// A flying Slig that goes round a track (the Mines' path 7's, in 302 or 303 frames): its round is found from what was
// seen of it with frames missed, and where it will be is where it was a round before. One that hangs still, or one
// seen elsewhere than its round has it, is not known.
TEST(BotFliers, FlierClockFindsTheRoundWithFramesMissedAndForgetsAFlierThatLeftIt)
{
    // Round of 302.5 frames: there and back along 300 pixels, a frame of 2 pixels
    const auto place = [](s32 frame, s32& x, s32& y, bool& left)
    {
        const double phase = std::fmod(frame / 302.5, 1.0);
        const double along = phase < 0.5 ? phase * 2.0 : 2.0 - phase * 2.0;
        x = 1250 + static_cast<s32>(along * 300.0);
        y = 580;
        left = phase >= 0.5;
    };
    FlierClock clock;
    std::vector<FlierAt> fliers(1);
    fliers[0].mEntity = 12005;
    for (s32 frame = 100; frame < 600; frame += (frame % 7 == 0 ? 5 : 1))
    {
        place(frame, fliers[0].mX, fliers[0].mY, fliers[0].mFacingLeft);
        clock.See(frame, fliers);
    }
    const s32 round = clock.Round(12005);
    EXPECT_TRUE(round == 302 || round == 303) << round;
    s32 x = 0;
    s32 y = 0;
    bool left = false;
    for (s32 ahead : {0, 40, 150, 290})
    {
        s32 wx = 0;
        s32 wy = 0;
        bool wleft = false;
        place(599 + ahead, wx, wy, wleft);
        ASSERT_TRUE(clock.At(12005, 599 + ahead, x, y, left)) << ahead;
        EXPECT_LE(std::abs(x - wx), 6) << ahead;
    }
    EXPECT_FALSE(clock.At(999, 650, x, y, left));

    // Seen off its round: not known again until it has gone round again
    fliers[0].mX = 1700;
    fliers[0].mY = 400;
    clock.See(600, fliers);
    EXPECT_EQ(clock.Round(12005), 0);
    EXPECT_FALSE(clock.At(12005, 650, x, y, left));

    // Gone back to an earlier frame (a rewind): what was seen after it is let go, and a hundred frames are too few for
    // its round
    FlierClock again;
    for (s32 frame = 100; frame < 600; frame++)
    {
        place(frame, fliers[0].mX, fliers[0].mY, fliers[0].mFacingLeft);
        again.See(frame, fliers);
    }
    place(200, fliers[0].mX, fliers[0].mY, fliers[0].mFacingLeft);
    again.See(200, fliers);
    EXPECT_EQ(again.Round(12005), 0);

    // A round with a stop of 150 frames on the way (it stops when Abe speaks): where it goes on from is matched by
    // where it is, not by the time
    const auto stopping = [&place](s32 frame, s32& x, s32& y, bool& left)
    {
        place(frame >= 700 ? std::max(700, frame - 150) : frame, x, y, left);
    };
    FlierClock stops;
    for (s32 frame = 100; frame < 1000; frame++)
    {
        stopping(frame, fliers[0].mX, fliers[0].mY, fliers[0].mFacingLeft);
        stops.See(frame, fliers);
    }
    for (s32 ahead : {20, 60, 120})
    {
        s32 wx = 0;
        s32 wy = 0;
        bool wleft = false;
        stopping(999 + ahead, wx, wy, wleft);
        ASSERT_TRUE(stops.At(12005, 999 + ahead, x, y, left)) << ahead;
        EXPECT_LE(std::abs(x - wx), 6) << ahead;
    }

    // Hanging still: no round
    std::vector<FlierClock::Seen> still;
    for (s32 frame = 0; frame < 500; frame++)
    {
        still.push_back({frame, 1544, 580, false});
    }
    EXPECT_EQ(FlierClock::RoundOf(still), 0);
}

// The Mines' path 4: the three blind Mudokons of the ledge at 580, facing right, Abe on the floor at 720 under it. A
// hello from 3512 is answered by the one of 3462, the nearest; from 3437, facing left, by the one of 3437 over him.
TEST(BotDomain, AHelloIsAnsweredByTheNearestMudokonAbeFaces)
{
    const Domain::Hearer left{3412, 580, false};
    const Domain::Hearer mid{3437, 580, false};
    const Domain::Hearer right{3462, 580, false};
    EXPECT_FALSE(Domain::HelloReaches(3512, 720, true, mid, {left, right}));
    EXPECT_TRUE(Domain::HelloReaches(3512, 720, true, right, {left, mid}));
    // Level with it he faces it facing the other way to it
    EXPECT_TRUE(Domain::FaceForHello(3437, mid));
    EXPECT_FALSE(Domain::FaceForHello(3512, Domain::Hearer{3600, 580, true}));
    EXPECT_TRUE(Domain::HelloReaches(3437, 720, true, mid, {left, right}));
    EXPECT_FALSE(Domain::HelloReaches(3437, 720, false, mid, {left, right}));
    // From 3462 facing left the one level with him is nearest
    EXPECT_FALSE(Domain::HelloReaches(3462, 720, true, mid, {left, right}));
    // Alone, it answers from anywhere he faces it
    EXPECT_TRUE(Domain::HelloReaches(3512, 720, true, mid, {}));
}

// ---- Necrum's secret 12 ----

TEST(BotDomain, SavingMudokonsAeAUxbIsTurnedOffFromATrapDoorAZoneOpensByTurns)
{
    // Necrum's path 5: the zone of sw22 over the whole screen opens and shuts its trap doors by turns while he is on it,
    // and the UXB between two of them is done from one: "roll to the UXB, deactivate it, and roll forward before the
    // trapdoor drops away". Saving them, the crossings onto the doors want nothing of sw22, and the UXB is turned off
    // from the door; not without saves.
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(0, 100, 225, 100, 0));
    in.mLines.push_back(Line(250, 100, 400, 100, 0));
    in.mLines.push_back(Line(0, 200, 400, 200, 0));
    NavFeature trap = Feature(FeatureKind::eTrapDoor, 225, 100, 250, 120);
    trap.mSwitch = 22;
    trap.mStartClosed = true;
    in.mFeatures.push_back(trap);
    NavFeature zone = Feature(FeatureKind::eSwitchZone, 0, 20, 400, 212);
    zone.mSwitch = 22;
    zone.mA = 2;
    zone.mAnyScale = true;
    in.mFeatures.push_back(zone);
    NavGraph g;
    g.Build(in);
    const s32 door = g.NodeAt(237, 100, false);
    ASSERT_GE(door, 0);
    ASSERT_GE(g.Nodes()[door].mTrapDoor, 0);
    EXPECT_TRUE(Domain::ZoneCycled(g, 22, 237, 100));
    EXPECT_FALSE(Domain::ZoneCycled(g, 22, 500, 100));
    for (const bool saves : {false, true})
    {
        World world;
        Entity uxb = MakeEntity(EntityKind::eUxb, 4000, 250, 80, 274, 104);
        uxb.mSwitch = World::HazardSwitch(uxb.mId);
        world.mEntities.push_back(uxb);
        const Domain domain = Domain::Build(g, world, g.NodeAt(112, 100, false), nullptr, false, saves);
        bool fromDoor = false;
        bool wants22 = false;
        for (const Goap::Action& a : domain.mActions)
        {
            const DomainStep& step = domain.mSteps[a.mTag];
            fromDoor = fromDoor || (step.mKind == StepKind::eDisarm && step.mEdge == door);
            wants22 = wants22 || std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Switch(22), 0}) != a.mPre.end() ||
                      std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Switch(22), 1}) != a.mPre.end();
        }
        EXPECT_EQ(fromDoor, saves) << domain.Text();
        EXPECT_EQ(wants22, !saves) << domain.Text();
    }
}

TEST(BotDomain, SavingMudokonsAeAGreeterBehindASlamDoorIsLuredOntoAUxb)
{
    // Necrum's path 5: the Greeter of 2375 behind the slam door of 2450 (sw25), the UXB of 2487 off. Saving them, the UXB
    // is armed from the cell away from the Greeter while the door is shut, and the rescue at the portal on the Greeter's
    // floor wants it dead; not without saves.
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(0, 200, 700, 200, 0));
    NavFeature gate = Feature(FeatureKind::eBarrier, 300, 180, 324, 204);
    gate.mSolid = true;
    gate.mStartClosed = true;
    gate.mSwitch = 25;
    in.mFeatures.push_back(gate);
    NavGraph g;
    g.Build(in);
    for (const bool saves : {false, true})
    {
        World world;
        Entity uxb = MakeEntity(EntityKind::eUxb, 4000, 350, 180, 374, 204);
        uxb.mSwitch = World::HazardSwitch(uxb.mId);
        uxb.mGone = true;
        world.mEntities.push_back(uxb);
        world.mEntities.push_back(MakeEntity(EntityKind::eGreeter, 4001, 200, 180, 224, 204));
        Entity portal = MakeEntity(EntityKind::eBirdPortal, 4002, 100, 180, 124, 204);
        portal.mRescuePortal = true;
        world.mEntities.push_back(portal);
        Entity mud = MakeEntity(EntityKind::eMudokon, 4003, 50, 180, 74, 204);
        world.mEntities.push_back(mud);
        const Domain domain = Domain::Build(g, world, g.NodeAt(612, 200, false), nullptr, false, saves);
        bool armed = false;
        bool rescueWantsIt = false;
        for (const Goap::Action& a : domain.mActions)
        {
            const DomainStep& step = domain.mSteps[a.mTag];
            if (step.mKind == StepKind::eDisarm && step.mOther == 2)
            {
                armed = true;
                EXPECT_EQ(g.Nodes()[step.mEdge].mX, 387) << a.mName;
                EXPECT_NE(std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Switch(25), 0}), a.mPre.end()) << a.mName;
            }
            if (step.mKind == StepKind::eRescue)
            {
                rescueWantsIt = rescueWantsIt || std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Mud(4001), 2}) != a.mPre.end();
            }
        }
        EXPECT_EQ(armed, saves) << domain.Text();
        EXPECT_EQ(rescueWantsIt, saves) << domain.Text();
    }
}

TEST(BotNecrum, ARunningJumpPastAWellOntoALowerFloor)
{
    // As measured in Necrum's path 2, Secret 11: from a stand at 2037,1640 (run a frame, then the hop) or 2012 (four
    // frames) he is down at 2187,1700, past the well of 2150..2174 that the hop off the end at 2062 comes down in
    NavInput in;
    in.mSaves = true;
    in.mLines.push_back(Line(1975, 1640, 2075, 1640, 0));
    in.mLines.push_back(Line(2150, 1700, 2250, 1700, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eWellLocal, 2150, 1690, 2174, 1700));
    NavGraph g;
    g.Build(in);
    const s32 land = g.NodeAt(2187, 1700, false);
    ASSERT_GE(land, 0);
    const NavEdge* fromTwo = FindEdge(g, g.NodeAt(2012, 1640, false), land, EdgeKind::eRunJump);
    ASSERT_NE(fromTwo, nullptr) << g.Text();
    EXPECT_EQ(fromTwo->mX, 2062);
    EXPECT_FALSE(fromTwo->mLeft);
    EXPECT_NE(FindEdge(g, g.NodeAt(2037, 1640, false), land, EdgeKind::eRunJump), nullptr);

    // Only for a run that saves Mudokons: the others' graphs are as they were
    in.mSaves = false;
    g.Build(in);
    EXPECT_EQ(FindEdge(g, g.NodeAt(2012, 1640, false), g.NodeAt(2187, 1700, false), EdgeKind::eRunJump), nullptr);

    // Nor for a well that is not on the way down: the Mudomo vault's path 11, the running jumps off 1762 and 1787,420 for a
    // well a screen away
    in.mSaves = true;
    in.mFeatures.back() = Feature(FeatureKind::eWellLocal, 2400, 1690, 2424, 1700);
    g.Build(in);
    EXPECT_EQ(FindEdge(g, g.NodeAt(2012, 1640, false), g.NodeAt(2187, 1700, false), EdgeKind::eRunJump), nullptr);
}

TEST(BotNecrum, ThrownIntoATallWallHeComesDownThisSideOfItButNotForTheSideOfHisOwnLedge)
{
    // Necrum's path 2, Secret 11: well #8000 at 1211,1780 aimed at 1161,1580, past the wall at 1150 that reaches up to
    // 1540: measured, he lands at 1162,1660 on this side of it
    NavInput in;
    in.mSaves = true;
    in.mLines.push_back(Line(1100, 1660, 1175, 1660, 0));
    in.mLines.push_back(Line(1150, 1540, 1150, 1820, 1));
    in.mLines.push_back(Line(1175, 1660, 1175, 1820, 1));
    in.mLines.push_back(Line(1125, 1780, 1325, 1780, 0));
    NavFeature well = Feature(FeatureKind::eWellLocal, 1199, 1758, 1223, 1782);
    well.mC = 1161;
    well.mD = 1580;
    in.mFeatures.push_back(well);
    NavGraph g;
    g.Build(in);
    const s32 at = g.NodeAt(1212, 1780, false);
    ASSERT_GE(at, 0);
    EXPECT_NE(FindWellEdge(g, at, g.NodeAt(1162, 1660, false)), nullptr) << g.Text();

    // The Mudomo vault's path 11: well #1001 at 1812,360 on a ledge whose side at 1775 goes down to 500, aimed at 1712,390.
    // He flies up and over that side: it is no wall he flies into, and he is not put under the ledge at 1787,480.
    NavInput p11;
    p11.mSaves = true;
    p11.mLines.push_back(Line(1625, 320, 1725, 320, 0));
    p11.mLines.push_back(Line(325, 480, 1925, 480, 0));
    p11.mLines.push_back(Line(1725, 420, 1925, 420, 0));
    p11.mLines.push_back(Line(1750, 420, 1750, 520, 2));
    p11.mLines.push_back(Line(1750, 360, 1850, 360, 0));
    p11.mLines.push_back(Line(1775, 360, 1775, 500, 2));
    NavFeature w1001 = Feature(FeatureKind::eWellLocal, 1800, 337, 1824, 361);
    w1001.mC = 1712;
    w1001.mD = 390;
    p11.mFeatures.push_back(w1001);
    NavGraph g11;
    g11.Build(p11);
    const s32 from = g11.NodeAt(1812, 360, false);
    ASSERT_GE(from, 0);
    s32 wells = 0;
    for (const NavEdge& e : g11.Edges())
    {
        if (e.mFrom == from && e.mWell >= 0)
        {
            wells++;
            EXPECT_LT(g11.Nodes()[e.mTo].mX, 1750) << g11.Text();
        }
    }
    EXPECT_GT(wells, 0) << g11.Text();
}

TEST(BotNecrum, ARollOutFromUnderALowCeilingIntoARunningJumpCatchesALedge)
{
    // As measured in Necrum's path 2, Secret 11, "Roll while holding run and jump and pull up to the next ledge at the
    // right side": crouched at 1687,1780 under the ceiling of 1740, the roll right comes up into a run at 1774, he is off
    // at 1793 and up on 1812,1720 by the hoist of 1800..1824
    NavInput in;
    in.mSaves = true;
    in.mLines.push_back(Line(1375, 1780, 2250, 1780, 0));
    in.mLines.push_back(Line(1450, 1740, 1750, 1740, 3));
    in.mLines.push_back(Line(1800, 1720, 1875, 1720, 0));
    NavFeature hoist = Feature(FeatureKind::eHoist, 1800, 1720, 1824, 1781);
    hoist.mDir = 1;
    in.mFeatures.push_back(hoist);
    NavGraph g;
    g.Build(in);
    const s32 from = g.NodeAt(1687, 1780, false);
    const s32 to = g.NodeAt(1812, 1720, false);
    ASSERT_GE(from, 0);
    ASSERT_GE(to, 0);
    ASSERT_TRUE(g.Nodes()[from].mLow);
    const NavEdge* jump = FindEdge(g, from, to, EdgeKind::eRunJump);
    ASSERT_NE(jump, nullptr) << g.Text();
    EXPECT_FALSE(jump->mLeft);
    // (taken off from the first cell out from under the ceiling)
    EXPECT_FALSE(g.Nodes()[g.NodeAt(jump->mX, 1780, false)].mLow);

    // Not to a ledge grabbed facing the other way
    in.mFeatures[0].mDir = 0;
    g.Build(in);
    EXPECT_EQ(FindEdge(g, g.NodeAt(1687, 1780, false), g.NodeAt(1812, 1720, false), EdgeKind::eRunJump), nullptr);

    // Only for a run that saves Mudokons
    in.mFeatures[0].mDir = 1;
    in.mSaves = false;
    g.Build(in);
    EXPECT_EQ(FindEdge(g, g.NodeAt(1687, 1780, false), g.NodeAt(1812, 1720, false), EdgeKind::eRunJump), nullptr);
}

TEST(BotNecrum, OutOfACoverFromBackgroundSligsTheCrossingIntoACoverIsKept)
{
    // Necrum's path 2, Secret 11, "jump down to the tall pipe": from 1162,1660 in a cover, the drop to 1187,1780 comes down
    // in the open and the hop to 1262,1780 in the pipe's cover. With a Slig in the background on that screen the hop is the
    // crossing kept.
    NavInput in;
    in.mSaves = true;
    in.mLines.push_back(Line(1100, 1660, 1175, 1660, 0));
    in.mLines.push_back(Line(1150, 1540, 1150, 1820, 1));
    in.mLines.push_back(Line(1175, 1660, 1175, 1820, 1));
    in.mLines.push_back(Line(1125, 1780, 1325, 1780, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eZCover, 1125, 1560, 1200, 1680));
    in.mFeatures.push_back(Feature(FeatureKind::eZCover, 1225, 1680, 1290, 1799));
    NavGraph g;
    g.Build(in);
    const s32 top = g.NodeAt(1162, 1660, false);
    const s32 open = g.NodeAt(1187, 1780, false);
    const s32 pipe = g.NodeAt(1262, 1780, false);
    ASSERT_GE(top, 0);
    ASSERT_GE(open, 0);
    ASSERT_GE(pipe, 0);
    ASSERT_TRUE(g.Nodes()[top].mZCover);
    ASSERT_FALSE(g.Nodes()[open].mZCover);
    ASSERT_TRUE(g.Nodes()[pipe].mZCover);
    ASSERT_TRUE(HasEdge(g, top, open, EdgeKind::eFall)) << g.Text();
    ASSERT_TRUE(HasEdge(g, top, pipe, EdgeKind::eHop)) << g.Text();

    World world;
    EXPECT_FALSE(Domain::BackgroundShooters(g, world, open));
    SligAt slig;
    slig.mX = 1300;
    slig.mY = 1690;
    slig.mZShoot = true;
    world.mSligs.push_back(slig);
    EXPECT_TRUE(Domain::BackgroundShooters(g, world, open));

    const Domain d = Domain::Build(g, world, top, nullptr, false, true);
    s32 down = 0;
    for (const Goap::Action& a : d.mActions)
    {
        const DomainStep& step = d.mSteps[a.mTag];
        if (step.mKind != StepKind::eCross)
        {
            continue;
        }
        const NavEdge& e = g.Edges()[step.mEdge];
        if (e.mFrom == top && d.mRegions[e.mTo] == d.mRegions[pipe])
        {
            down++;
            EXPECT_EQ(e.mTo, pipe) << a.mName;
        }
    }
    EXPECT_EQ(down, 1);
}

// Brewery path 20 (Zulag 13), the floor of 1260 as its data has it: the slam doors of 2362 (switch 115) and 2462 (switch
// 150), and the foot switches that flip them, at 2312 (150), 2412 (115) and 2512 (150)
static void Zulag13Doors(NavInput& in, World& world)
{
    in.mIsAe = true;
    in.mLines.push_back(Line(2212, 1260, 2812, 1260, 0));
    const s32 doorX[2] = {2350, 2450};
    const s32 doorSw[2] = {115, 150};
    for (s32 i = 0; i < 2; i++)
    {
        NavFeature door = Feature(FeatureKind::eBarrier, doorX[i], 1260, doorX[i] + 24, 1284);
        door.mSwitch = doorSw[i];
        door.mSolid = true;
        in.mFeatures.push_back(door);
    }
    const s32 plateX[3] = {2300, 2400, 2500};
    const s32 plateSw[3] = {150, 115, 150};
    for (s32 i = 0; i < 3; i++)
    {
        Entity plate = MakeEntity(EntityKind::eFootSwitch, 7000 + static_cast<u32>(i), plateX[i], 1240, plateX[i] + 24, 1264);
        plate.mSwitch = plateSw[i];
        plate.mOp = 2;
        world.mEntities.push_back(plate);
        NavFeature feature = Feature(FeatureKind::ePlate, plateX[i], 1240, plateX[i] + 24, 1264);
        feature.mSwitch = plateSw[i];
        in.mFeatures.push_back(feature);
    }
}

TEST(BotTasks, AShutAwayMudokonIsFreedByATripOverNoOtherFootSwitch)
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

TEST(BotDomain, Zulag1sLiftIsBroughtBeforeAGlukkonIsCalledInInAeSaveAll)
{
    // Zulag 1 (the Brewery's path 1): "With Abe, bring the lift back down, climb back up via the yellow ledges to the left, and
    // summon another Glukkon." Its bringing needs the summoning switch (153) off; elsewhere, and in the other runs, as before.
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(0, 100, 100, 100, 0));
    in.mLines.push_back(Line(0, 300, 100, 300, 0));
    NavFeature top = Feature(FeatureKind::eLiftStop, 100, 100, 176, 124);
    top.mSwitch = 160;
    in.mFeatures.push_back(top);
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 100, 300, 176, 324));
    World world;
    world.mBrewery = true;
    world.mSwitches[160] = 1;
    world.mLifts.push_back({104, 172, 300});
    world.mGlukkonSpawn.push_back({153, 50, 300, false});
    const auto needsOff = [&](bool saves, s32 path)
    {
        in.mSaves = saves;
        in.mPath = path;
        NavGraph g;
        g.Build(in);
        const Domain d = Domain::Build(g, world, g.NodeAt(12, 300, false), nullptr, false, saves);
        s32 brings = 0;
        s32 off = 0;
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.rfind("Bring the lift", 0) == 0)
            {
                brings++;
                off += std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Switch(153), 0}) != a.mPre.end() ? 1 : 0;
            }
        }
        EXPECT_GE(brings, 1);
        return brings == off ? 1 : off == 0 ? 0 : -1;
    };
    EXPECT_EQ(needsOff(true, 1), 1);
    EXPECT_EQ(needsOff(true, 2), 0);
}

// AE, saving them, the Brewery's path 5 (Zulag 6): the five whose way wants switch 36 off to walk past its wall and on to drop
// through its trap doors. Led as far as the doors (the opening value left out), then dropped by the lever (TrapGathers).
TEST(BotDomain, ZulagSixsTrapDropIsSplitAtTheDoors)
{
    const std::vector<Goap::Fact> both{{Key::kRegion, 2}, {Key::Mud(1001), 0}, {Key::Switch(31), 1}, {Key::Switch(36), 0}, {Key::Switch(36), 1}};
    std::vector<Goap::Fact> lead;
    ASSERT_TRUE(Domain::TrapDropSplit(both, 36, 1, 0, lead));
    EXPECT_EQ(lead.size(), 4u);
    EXPECT_EQ(std::find(lead.begin(), lead.end(), Goap::Fact{Key::Switch(36), 1}), lead.end());
    EXPECT_NE(std::find(lead.begin(), lead.end(), Goap::Fact{Key::Switch(36), 0}), lead.end());
    EXPECT_NE(std::find(lead.begin(), lead.end(), Goap::Fact{Key::Switch(31), 1}), lead.end());
    // (the wall's value taken out of the rescue's wants by the open door's, as once #9000 is saved: put back for the lead)
    const std::vector<Goap::Fact> openOnly{{Key::kRegion, 2}, {Key::Switch(31), 1}, {Key::Switch(36), 1}};
    ASSERT_TRUE(Domain::TrapDropSplit(openOnly, 36, 1, 0, lead));
    EXPECT_EQ(lead.size(), 3u);
    EXPECT_EQ(std::find(lead.begin(), lead.end(), Goap::Fact{Key::Switch(36), 1}), lead.end());
    EXPECT_NE(std::find(lead.begin(), lead.end(), Goap::Fact{Key::Switch(36), 0}), lead.end());
    // (a door that opens on 0 the other way round)
    ASSERT_TRUE(Domain::TrapDropSplit(both, 36, 0, 1, lead));
    EXPECT_EQ(std::find(lead.begin(), lead.end(), Goap::Fact{Key::Switch(36), 0}), lead.end());
    // Not a way with no wall that wants the other value, nor a rescue that doesn't want the door open
    EXPECT_FALSE(Domain::TrapDropSplit(both, 36, 1, 1, lead));
    const std::vector<Goap::Fact> shutOnly{{Key::kRegion, 2}, {Key::Switch(36), 0}, {Key::Switch(31), 1}};
    EXPECT_FALSE(Domain::TrapDropSplit(shutOnly, 36, 1, 0, lead));
}

// The Brewery's path 5: Slig#5003's floor over the floor of Lever sw37, whose wall only flashes on (a zone over the lever's
// floor puts 37 off again), and a wall of 36 the Slig's beat never reaches. Saving them there, the Slig is zapped by pulls of
// that lever timed to it (eZapPulse), and no wait for a wall is planned; elsewhere as before.
TEST(BotDomain, ZulagSixsSligIsZappedByPullsOfTheFlashingLeverOnly)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    in.mLines.push_back(Line(0, 200, 400, 200, 0));
    NavFeature wall = Feature(FeatureKind::eBarrier, 300, 80, 324, 104);
    wall.mSwitch = 37;
    wall.mBeam = true;
    in.mFeatures.push_back(wall);
    NavFeature far = Feature(FeatureKind::eBarrier, 50, 80, 74, 104);
    far.mSwitch = 36;
    far.mBeam = true;
    in.mFeatures.push_back(far);
    NavFeature zone = Feature(FeatureKind::eSwitchZone, 0, 180, 400, 210);
    zone.mSwitch = 37;
    zone.mA = 1;
    in.mFeatures.push_back(zone);
    in.mIsAe = true;
    in.mSaves = true;
    in.mPath = 5;
    World world;
    world.mBrewery = true;
    world.mEntities.push_back(MakeEntity(EntityKind::eLever, 1, 100, 180, 174, 204));
    world.mEntities.back().mSwitch = 37;
    world.mEntities.back().mOp = 1;
    world.mEntities.push_back(MakeEntity(EntityKind::eLever, 3, 250, 180, 324, 204));
    world.mEntities.back().mSwitch = 36;
    world.mEntities.back().mOp = 2;
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 2, 200, 76, 224, 100));
    const auto found = [&world](const NavInput& input, const std::string& prefix, const Goap::Action** out)
    {
        NavGraph g;
        g.Build(input);
        static Domain d;
        d = Domain::Build(g, world, g.NodeAt(12, 200, false), nullptr, false, true);
        s32 n = 0;
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.rfind(prefix, 0) == 0)
            {
                n++;
                if (out)
                {
                    *out = &a;
                }
            }
        }
        return n;
    };
    {
        NavGraph g;
        g.Build(in);
        EXPECT_EQ(Domain::FlashLever(g, world, 37), 1u);
        EXPECT_EQ(Domain::FlashLever(g, world, 36), 0u);
    }
    const Goap::Action* pulse = nullptr;
    EXPECT_EQ(found(in, "Pulse Lever#1 sw37 to zap Slig#2", &pulse), 1);
    ASSERT_NE(pulse, nullptr);
    EXPECT_NE(std::find(pulse->mPre.begin(), pulse->mPre.end(), Goap::Fact{Key::Mud(2), 0}), pulse->mPre.end());
    EXPECT_EQ(pulse->mPre.size(), 2u);
    EXPECT_EQ(pulse->mPre[0].mKey, Key::kRegion);
    EXPECT_NE(std::find(pulse->mEffects.begin(), pulse->mEffects.end(), Goap::Fact{Key::Mud(2), 2}), pulse->mEffects.end());
    EXPECT_EQ(found(in, "ElectricWall sw", nullptr), 0);
    // (elsewhere: the waits as before, no pulses)
    NavInput other = in;
    other.mPath = 4;
    EXPECT_EQ(found(other, "Pulse Lever#", nullptr), 0);
    EXPECT_EQ(found(other, "ElectricWall sw37 gets Slig#2", nullptr), 1);
    // The pull is timed so that the wall is on as the Slig walks through it
    EXPECT_TRUE(ZapPulseTask::PullNow(1300, false, true, 1350, 14));
    EXPECT_FALSE(ZapPulseTask::PullNow(1200, false, true, 1350, 14));
    EXPECT_FALSE(ZapPulseTask::PullNow(1300, true, true, 1350, 14));
    EXPECT_TRUE(ZapPulseTask::PullNow(1395, true, true, 1350, 14));
    EXPECT_TRUE(ZapPulseTask::PullNow(1355, true, false, 1350, 14));
}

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

TEST(BotDomain, BreweryZulagFoursGreeterOffThePortalsScreenIsNotWaitedFor)
{
    // Greeter#1008 at 662 on its own screen, portal #3004 at 962: #4005 at 1262 isn't waited on it, #1005 at 437 is
    EXPECT_TRUE(Domain::GreeterOffTheWay(662, 1262, 962, false));
    EXPECT_FALSE(Domain::GreeterOffTheWay(662, 437, 962, false));
    // On the portal's screen: always
    EXPECT_FALSE(Domain::GreeterOffTheWay(837, 1262, 962, true));
    EXPECT_FALSE(Domain::GreeterOffTheWay(1100, 1262, 962, false));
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

TEST(BotDomain, BreweryZulagFoursGreeterInTheGasIsShotBeforeItsLever)
{
    // Greeter#1008 (650..674,444) in the gas of sw202 (425..753, 340..442); #3005 at 837 not in the gas of sw203 (1124..1452)
    EXPECT_TRUE(Domain::GreeterInGas(662, 444, 425, 753, 340, 442));
    EXPECT_FALSE(Domain::GreeterInGas(837, 444, 1124, 1452, 341, 443));
    EXPECT_FALSE(Domain::GreeterInGas(662, 720, 425, 753, 340, 442));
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

TEST(BotTasks, TheMudokonsUnderHimAreLetThroughEachPairOfZulag13sDoors)
{
    using Act = GateShepherdTask::Act;
    const std::vector<GateShepherdTask::Gate>& gates = GateShepherdTask::Zulag13();
    ASSERT_EQ(gates.size(), 4u);
    const GateShepherdTask::Gate& first = gates[0];
    const GateShepherdTask::Gate& last = gates[1];
    const GateShepherdTask::Gate& start = gates[2];
    const GateShepherdTask::Gate& second = gates[3];
    // (962 open at 147 = 0, on its own, his plate for it the one of 1012 past it: two shut out at 937 by those before them over
    // their plate of 912 (nec/c67_full): opened again; open, waited for; all past it, those far on included: done)
    EXPECT_EQ(GateShepherdTask::Decide(second, {937, 937, 1037, 1062, 1087}, 1, 0), Act::eFlip1);
    EXPECT_EQ(GateShepherdTask::Decide(second, {937, 937, 1037}, 0, 0), Act::eWait);
    EXPECT_EQ(GateShepherdTask::Decide(second, {962, 1037}, 1, 0), Act::eWait);
    EXPECT_EQ(GateShepherdTask::Decide(second, {1037, 1062, 1487}, 1, 0), Act::eDone);
    // (862 open at 146 = 1, his plate for it between his doors: only that door is his here. Shut on one at 837 by those
    // before it over their plate of 812: opened again; open, those still coming are waited for; all past it: done, with
    // 962 shut on them or not)
    EXPECT_EQ(GateShepherdTask::Decide(start, {837, 937, 937}, 0, 1), Act::eFlip1);
    EXPECT_EQ(GateShepherdTask::Decide(start, {462, 912}, 1, 0), Act::eWait);
    EXPECT_EQ(GateShepherdTask::Decide(start, {862, 937}, 0, 1), Act::eWait);
    EXPECT_EQ(GateShepherdTask::Decide(start, {912, 937, 937}, 0, 1), Act::eDone);
    EXPECT_EQ(GateShepherdTask::Decide(start, {937}, 1, 1), Act::eDone);
    EXPECT_EQ(GateShepherdTask::Decide(start, {300, 1037}, 0, 1), Act::eDone);
    // (one past 1712 on the far side of their plate of 1762 there, the others between the doors: he goes over to 1712 for it
    // to stop on the plate. Not with one on it or short of it, nor with one still before 1612)
    EXPECT_TRUE(GateShepherdTask::Lures(first, {1687, 1687, 1787}));
    EXPECT_FALSE(GateShepherdTask::Lures(first, {1687, 1687, 1762}));
    EXPECT_FALSE(GateShepherdTask::Lures(first, {1687, 1737}));
    EXPECT_FALSE(GateShepherdTask::Lures(first, {1587, 1687, 1837}));
    EXPECT_FALSE(GateShepherdTask::Lures(first, {1687, 1962}));
    EXPECT_FALSE(GateShepherdTask::Lures(last, {2412, 2600}));
    // (1612 open at 149 = 0, 1712 at 148 = 1)
    EXPECT_EQ(GateShepherdTask::Decide(first, {1587, 1587, 1562}, 1, 0), Act::eFlip1);
    EXPECT_EQ(GateShepherdTask::Decide(first, {1587, 1662}, 1, 1), Act::eFlip1);
    EXPECT_EQ(GateShepherdTask::Decide(first, {1662, 1687}, 0, 0), Act::eTrip2);
    // (his way to his plate of 1662 is through his door of 1712, open at 149 = 0 as theirs of 1612 is: that first)
    EXPECT_EQ(GateShepherdTask::Decide(first, {1662, 1687}, 1, 0), Act::eFlip1);
    EXPECT_EQ(GateShepherdTask::Decide(first, {1662, 1687}, 0, 1), Act::eWait);
    // (those before the first door with it open stand there, the second shut on those between: the second)
    EXPECT_EQ(GateShepherdTask::Decide(first, {1587, 1662}, 0, 0), Act::eTrip2);
    // (one in a door: on its way)
    EXPECT_EQ(GateShepherdTask::Decide(first, {1612, 1662}, 1, 0), Act::eWait);
    // (none behind either door: the ones past the second, or before the gate's first x, are not its)
    EXPECT_EQ(GateShepherdTask::Decide(first, {}, 1, 0), Act::eDone);
    EXPECT_EQ(GateShepherdTask::Decide(first, {1762, 987}, 1, 0), Act::eDone);
    // (2362 open at 115 = 0, 2462 at 150 = 1)
    EXPECT_EQ(GateShepherdTask::Decide(last, {2337, 2312}, 1, 0), Act::eFlip1);
    EXPECT_EQ(GateShepherdTask::Decide(last, {2412, 2437}, 1, 0), Act::eHold2);
    EXPECT_EQ(GateShepherdTask::Decide(last, {2412}, 1, 1), Act::eWait);
    EXPECT_EQ(GateShepherdTask::Decide(last, {2343, 2412}, 0, 0), Act::eHold2);
    EXPECT_EQ(GateShepherdTask::Decide(last, {2537}, 1, 0), Act::eDone);

    World world;
    Entity mud = MakeEntity(EntityKind::eMudokon, 1, 1675, 1236, 1699, 1260);
    mud.mLive = true;
    mud.mLiveX = 1687;
    mud.mLiveY = 1260;
    world.mEntities.push_back(mud);
    mud.mId = 2;
    mud.mLiveX = 2343;
    world.mEntities.push_back(mud);
    mud.mId = 3;
    mud.mLiveX = 2537;
    world.mEntities.push_back(mud);
    mud.mId = 4;
    mud.mLiveX = 2412;
    mud.mGone = true;
    world.mEntities.push_back(mud);
    EXPECT_EQ(GateShepherdTask::MudsOf(first, world), std::vector<s32>({1687}));
    EXPECT_EQ(GateShepherdTask::MudsOf(last, world), std::vector<s32>({2343}));

    // His trip from 1787 to his plate of 1662 (148) between his doors of 1612 (open at 148 = 1) and 1712 (open at 149 =
    // 0), and back: over no other plate (his 1762 is 149, which would shut the door of 1712 behind him)
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(1450, 1140, 1950, 1140, 0));
    const s32 doorX[2] = {1600, 1700};
    const s32 doorSw[2] = {148, 149};
    const bool closed[2] = {true, false};
    for (s32 i = 0; i < 2; i++)
    {
        NavFeature door = Feature(FeatureKind::eBarrier, doorX[i], 1120, doorX[i] + 24, 1144);
        door.mSwitch = doorSw[i];
        door.mSolid = true;
        door.mStartClosed = closed[i];
        in.mFeatures.push_back(door);
    }
    const s32 plateX[3] = {1550, 1650, 1750};
    const s32 plateSw[3] = {149, 148, 149};
    World top;
    for (s32 i = 0; i < 3; i++)
    {
        Entity plate = MakeEntity(EntityKind::eFootSwitch, 5000 + static_cast<u32>(i), plateX[i], 1120, plateX[i] + 24, 1144);
        plate.mSwitch = plateSw[i];
        plate.mOp = 2;
        top.mEntities.push_back(plate);
        NavFeature feature = Feature(FeatureKind::ePlate, plateX[i], 1120, plateX[i] + 24, 1144);
        feature.mSwitch = plateSw[i];
        in.mFeatures.push_back(feature);
    }
    NavGraph g;
    g.Build(in);
    top.mSwitches[148] = 0;
    top.mSwitches[149] = 0;
    const s32 from = g.NodeAt(first.mStand1X, 1140, false, 10);
    const s32 plate = g.NodeAt(first.mPlate2X, 1140, false, 10);
    ASSERT_GE(from, 0);
    ASSERT_GE(plate, 0);
    std::map<s32, s32> state;
    std::vector<std::array<s32, 3>> steps;
    ASSERT_TRUE(GoToTask::PlateTrip(g, top, from, plate, top.mEntities[1], state, steps)) << g.Text();
    EXPECT_EQ(state.count(149), 0u);
    ASSERT_EQ(state.count(148), 1u);
    EXPECT_EQ(state[148], first.mOpen2);
    // (not from on his plate of 1762: the way back would end on it. GateShepherdTask steps off it first.)
    state.clear();
    steps.clear();
    EXPECT_FALSE(GoToTask::PlateTrip(g, top, g.NodeAt(first.mPlate1X, 1140, false, 10), plate, top.mEntities[1], state, steps));
}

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
TEST(BotDomain, AFallOntoAGreetersFloorBesideAHoistIsKnown)
{
    const auto build = [](bool hoist, NavGraph& g)
    {
        NavInput in;
        in.mIsAe = true;
        in.mLines.push_back(Line(0, 100, 124, 100, 0));
        in.mLines.push_back(Line(0, 220, 360, 220, 0));
        if (hoist)
        {
            in.mFeatures.push_back(Feature(FeatureKind::eHoist, 100, 100, 124, 215));
        }
        g.Build(in);
    };
    const auto fall = [](const NavGraph& g) -> const NavEdge*
    {
        for (const NavEdge& e : g.Edges())
        {
            if (e.mKind == EdgeKind::eFall && g.Nodes()[e.mFrom].mY == 100 && g.Nodes()[e.mTo].mY == 220)
            {
                return &e;
            }
        }
        return nullptr;
    };
    const auto world = [](s32 x)
    {
        World w;
        Entity g = MakeEntity(EntityKind::eGreeter, 4000, x - 10, 190, x + 10, 220);
        g.mLive = true;
        g.mLiveX = x;
        g.mLiveY = 219;
        w.mEntities.push_back(g);
        return w;
    };
    NavGraph withHoist;
    build(true, withHoist);
    const NavEdge* e = fall(withHoist);
    ASSERT_NE(e, nullptr);
    const s32 landX = withHoist.Nodes()[e->mTo].mX;
    EXPECT_TRUE(Domain::FallOntoGreeters(withHoist, world(landX + 40), *e));
    EXPECT_FALSE(Domain::FallOntoGreeters(withHoist, World(), *e));
    NavGraph noHoist;
    build(false, noHoist);
    const NavEdge* e2 = fall(noHoist);
    ASSERT_NE(e2, nullptr);
    EXPECT_FALSE(Domain::FallOntoGreeters(noHoist, world(landX + 40), *e2));
}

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

// Zulag 8's pen of switch 22, cut down: its lever (875..952) between the pen's walls at 850 and 975. Saving them in the
// Brewery's path 3, a flying Slig pulls it from 22 to its left or 20 to its right (it finds the lever 25..50 ahead and goes to
// it by itself), which leaves room for its side and its run in; anywhere else from the usual 46.
TEST(BotFlierTargets, ALeverInAPenIsPulledFromNearerInOnTheBrewerysPath3)
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = true;
    in.mLines.push_back(Line(825, 620, 976, 620, 0));
    in.mLines.push_back(Line(850, 460, 850, 620, 1));
    in.mLines.push_back(Line(975, 360, 975, 640, 2));
    const Entity lever = MakeEntity(EntityKind::eLever, 2006, 875, 600, 952, 624);
    for (const s32 path : {2, 3})
    {
        for (const bool brewery : {false, true})
        {
            in.mPath = path;
            World world;
            world.mBrewery = brewery;
            const bool pen = path == 3 && brewery;
            const FlierFlight::Shot left = Domain::FlierLeverPull(in, world, lever, false);
            const FlierFlight::Shot right = Domain::FlierLeverPull(in, world, lever, true);
            EXPECT_EQ(left.mX, pen ? 891 : 867);
            EXPECT_EQ(right.mX, pen ? 933 : 959);
            EXPECT_EQ(left.mWaitX, left.mX);
            EXPECT_EQ(left.mY, 597);
            EXPECT_FALSE(left.mFaceLeft);
            EXPECT_TRUE(right.mFaceLeft);
        }
    }
    // (a lever with a wall on one side only: from that side nearer in, from the other as ever)
    in.mPath = 3;
    in.mLines.pop_back();
    World world;
    world.mBrewery = true;
    EXPECT_EQ(Domain::FlierLeverPull(in, world, lever, true).mX, 959);
    EXPECT_EQ(Domain::FlierLeverPull(in, world, lever, false).mX, 891);
    // (Zulag 8's lever of 27 at 2963, 88 from the wall at 2875: the run in from 46 would be 3 into the flying Slig's side of it)
    NavInput box;
    box.mIsAe = true;
    box.mSaves = true;
    box.mPath = 3;
    box.mLines.push_back(Line(2875, 620, 2875, 760, 1));
    const Entity lever27 = MakeEntity(EntityKind::eLever, 11003, 2925, 700, 3002, 724);
    EXPECT_EQ(Domain::FlierLeverPull(box, world, lever27, false).mX, 2941);
    box.mLines[0] = Line(2865, 620, 2865, 760, 1);
    EXPECT_EQ(Domain::FlierLeverPull(box, world, lever27, false).mX, 2917);
}

// Zulag 2's Lever#2002 (1600..1676 at 860), cut down: walls 38 to its left and 14 to its right. Saving them in the Brewery's
// Zulag 2, a flying Slig pulls it from the near side of the wall it can't go through, 30 past it; from its left as for path 3.
// Elsewhere, from the usual 46, which on its left the wall held it short of (z2/runs/r26_s1).
TEST(BotFlierTargets, ALeverWalledInOnZulag2IsPulledFromPastTheWall)
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = true;
    in.mPath = 2;
    in.mLines.push_back(Line(1600, 700, 1600, 900, 1));
    in.mLines.push_back(Line(1652, 700, 1652, 900, 2));
    const Entity lever = MakeEntity(EntityKind::eLever, 2002, 1600, 840, 1676, 864);
    World world;
    world.mBrewery = true;
    EXPECT_EQ(Domain::FlierLeverPull(in, world, lever, false).mX, 1592);
    EXPECT_EQ(Domain::FlierLeverPull(in, world, lever, true).mX, 1684);
    in.mZulag2 = true;
    const FlierFlight::Shot left = Domain::FlierLeverPull(in, world, lever, false);
    const FlierFlight::Shot right = Domain::FlierLeverPull(in, world, lever, true);
    EXPECT_EQ(left.mX, 1616);
    EXPECT_EQ(right.mX, 1682);
    EXPECT_EQ(right.mWaitX, 1682);
    EXPECT_TRUE(right.mFaceLeft);
    world.mBrewery = false;
    EXPECT_EQ(Domain::FlierLeverPull(in, world, lever, true).mX, 1684);
}

// A place to throw from within 16 of the side of its screen that the flying Slig comes from (Zulag 2: Mine#4002 at 1987
// from 1879, 4 into the screen of 1875..2250, from the spawner at 1825, z2/runs/r28_s1); from the other side, or within
// its screen, not
TEST(BotFlierTargets, APlaceToThrowFromJustInAtTheSideComeFromIsKnown)
{
    EXPECT_TRUE(Domain::AtScreenEdge(1879, 1825, 375));
    EXPECT_FALSE(Domain::AtScreenEdge(1879, 2100, 375));
    EXPECT_FALSE(Domain::AtScreenEdge(1879, 2400, 375));
    EXPECT_FALSE(Domain::AtScreenEdge(1891, 1585, 375));
    EXPECT_FALSE(Domain::AtScreenEdge(2245, 1585, 375));
    EXPECT_TRUE(Domain::AtScreenEdge(2245, 2400, 375));
}

// Zulag 2's mine row, cut down: the floor of 1800..1975 at 1140 over the mines' floor of 1240. A flying Slig that threw from
// 60 over the mines has room to rise out of their blast past the end of that floor, not under it (z2/runs/t32)
TEST(BotFlierTargets, AFlyingSligHasRoomToRiseOutOfAMinesBlastOnlyWhereNothingIsOverIt)
{
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(1600, 1240, 2400, 1240, 0));
    in.mLines.push_back(Line(1800, 1140, 1975, 1140, 0));
    in.mLines.push_back(Line(1975, 1020, 1975, 1140, 1));
    EXPECT_FALSE(Domain::FlierRoomAbove(in, false, 1895, 1180));
    EXPECT_FALSE(Domain::FlierRoomAbove(in, false, 1990, 1180));
    EXPECT_TRUE(Domain::FlierRoomAbove(in, false, 2095, 1180));
    EXPECT_TRUE(Domain::FlierRoomAbove(in, false, 2245, 1180));
}

// Zulag 8's gate of switch 27, cut down: a slam door across the bottom screen of FlierColumn between the spawner and a place
// to the right of it. The switch that opens it is one an action sets: that is a gate something here opens, and the way to
// the place is had with it open, wanting that switch and no other.
TEST(BotFlierTargets, AFlyingSligsWayPastAGateSomethingOpensWantsThatGatesSwitch)
{
    NavInput in = FlierColumn();
    NavFeature door = Feature(FeatureKind::eBarrier, 280, 0, 304, 700);
    door.mSwitch = 27;
    door.mStartClosed = true;
    in.mFeatures.push_back(door);
    World world;
    Goap::Action pull;
    pull.mEffects.push_back({Key::Switch(27), 1});
    Goap::Action other;
    other.mEffects.push_back({Key::Switch(28), 1});
    EXPECT_TRUE(Domain::FlierOpens(in, world, false, {other}).empty());
    const std::map<s32, s32> opens = Domain::FlierOpens(in, world, false, {pull, other});
    ASSERT_EQ(opens.size(), 1u);
    EXPECT_EQ(opens.at(27), 1);
    // (open already: nothing)
    world.mSwitches[27] = 1;
    EXPECT_TRUE(Domain::FlierOpens(in, world, false, {pull}).empty());
    world.mSwitches[27] = 0;
    std::vector<std::pair<s32, s32>> corners;
    const std::vector<NavLine> shut = FartFlight::Gates(in, false, &world);
    EXPECT_FALSE(Domain::FlierWay(in, false, 200, 612, 340, 650, &shut, corners, &world));
    std::map<s32, s32> set{{27, 1}, {28, 1}};
    EXPECT_TRUE(Domain::FlierOpensWayTo(in, world, false, 200, 612, {{340, 650}}, set));
    ASSERT_EQ(set.size(), 1u);
    EXPECT_EQ(set.at(27), 1);
    std::map<s32, s32> none{{28, 1}};
    EXPECT_FALSE(Domain::FlierOpensWayTo(in, world, false, 200, 612, {{340, 650}}, none));
    EXPECT_TRUE(none.empty());
}

// Zulag 8's Slogs, let out on the bottom floor (720) as he goes: those within 80 of each other are one stretch, at their
// middle; one upstairs is none of them.
TEST(BotFlierTargets, TheSlogsOfTheBottomFloorAreStretchesForAFlyingSligToThrowAt)
{
    World world;
    for (const s32 x : {2525, 1816, 1059, 1800})
    {
        SlogAt slog;
        slog.mX = x;
        slog.mY = 719;
        world.mSlogs.push_back(slog);
    }
    SlogAt up;
    up.mX = 1450;
    up.mY = 460;
    world.mSlogs.push_back(up);
    const std::vector<std::pair<s32, s32>> stretches = Domain::PenSlogs(world);
    ASSERT_EQ(stretches.size(), 3u);
    EXPECT_EQ(stretches[0], std::make_pair(1059, 719));
    EXPECT_EQ(stretches[1], std::make_pair(1808, 719));
    EXPECT_EQ(stretches[2], std::make_pair(2525, 719));
    EXPECT_TRUE(Domain::PenSlogs(World{}).empty());
}

// Zulag 8's pens, cut down: three Mudokons on the trap doors of switches 42, 40 and 28, each rescued from the floor once its
// trap door is open ("dropped through its trap door first"), and a flying Slig's pulls that open 42 and 40 but not 28. The two
// are led to the portal together, the one furthest right first and the one nearest the portal leading, after the Slogs of
// the floor are got; every rescue of the three one at a time is left out, and so is a Mudokon's pull of a lever.
TEST(BotDomain, TheMudokonsDroppedFromThePensAreLedToThePortalTogether)
{
    Domain d;
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 2007, 950, 600, 974, 624));
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 3003, 1375, 600, 1399, 624));
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 5002, 2125, 600, 2149, 624));
    SlogAt slog;
    slog.mX = 1059;
    slog.mY = 719;
    world.mSlogs.push_back(slog);
    // (and a Sloggie past them all, by the ledge he comes down from: got first as well)
    slog.mX = 2525;
    world.mSlogs.push_back(slog);
    const auto action = [&d](const std::string& name, StepKind kind, u32 entity, std::vector<Goap::Fact> pre, std::vector<Goap::Fact> effects)
    {
        DomainStep step;
        step.mKind = kind;
        step.mEntity = entity;
        step.mOther = 1003;
        Goap::Action a;
        a.mName = name;
        a.mPre = std::move(pre);
        a.mEffects = std::move(effects);
        a.mTag = static_cast<s32>(d.mSteps.size());
        d.mSteps.push_back(step);
        d.mActions.push_back(a);
    };
    action("Rescue Mudokon#2007 via BirdPortal#1003, dropped through its trap door first", StepKind::eRescue, 2007, {{Key::kRegion, 2}, {Key::Switch(42), 1}}, {{Key::Mud(2007), 1}, {Key::Switch(5), 1}});
    action("Rescue Mudokon#3003 via BirdPortal#1003, dropped through its trap door first", StepKind::eRescue, 3003, {{Key::kRegion, 6}, {Key::Switch(40), 1}, {Key::Switch(42), 1}}, {{Key::Mud(3003), 1}, {Key::Switch(5), 1}});
    action("Rescue Mudokon#5002 via BirdPortal#1003, dropped through its trap door first", StepKind::eRescue, 5002, {{Key::kRegion, 10}, {Key::Switch(28), 1}}, {{Key::Mud(5002), 1}});
    action("Rescue Mudokon#2007 via BirdPortal#1003", StepKind::eRescue, 2007, {{Key::kRegion, 47}}, {{Key::Mud(2007), 1}});
    action("Have the flying Slig of FlierSpawner#11006 pull Lever#2006 sw22 on", StepKind::eFlierPull, 11006, {{Key::kRegion, 13}}, {{Key::Switch(22), 1}, {Key::Switch(42), 1}});
    action("Have the flying Slig of FlierSpawner#11006 pull Lever#3002 sw21 on", StepKind::eFlierPull, 11006, {{Key::kRegion, 13}}, {{Key::Switch(21), 1}, {Key::Switch(40), 1}});
    action("Use Lever#5001 sw19 on", StepKind::eUse, 5001, {{Key::kRegion, 22}}, {{Key::Switch(28), 1}});
    action("Have Mudokon#3003 work Lever#3002 sw21 from 1337,720", StepKind::eUse, 3003, {{Key::kRegion, 6}}, {{Key::Switch(21), 1}});
    // (and one dropped already, on the floor under its pen: led with them)
    Entity dropped = MakeEntity(EntityKind::eMudokon, 4007, 1700, 600, 1724, 624);
    dropped.mLive = true;
    dropped.mLiveX = 1712;
    dropped.mLiveY = 720;
    world.mEntities.push_back(dropped);
    action("Rescue Mudokon#4007 via BirdPortal#1003", StepKind::eRescue, 4007, {{Key::kRegion, 6}}, {{Key::Mud(4007), 1}});
    Domain::PenGroup group;
    ASSERT_TRUE(Domain::PenDrops(d, world, group));
    ASSERT_EQ(group.mMuds, (std::vector<u32>{4007, 3003, 2007}));
    EXPECT_EQ(group.mLead, 2007u);
    EXPECT_EQ(group.mPortal, 1003u);
    const auto has = [](const std::vector<Goap::Fact>& facts, const Goap::Fact& f) { return std::find(facts.begin(), facts.end(), f) != facts.end(); };
    // (from where the one furthest right is had, with its trap door and the other's open, and the Slogs burst over)
    EXPECT_TRUE(has(group.mPre, {Key::kRegion, 6}));
    EXPECT_FALSE(has(group.mPre, {Key::kRegion, 2}));
    EXPECT_TRUE(has(group.mPre, {Key::Switch(40), 1}));
    EXPECT_TRUE(has(group.mPre, {Key::Switch(42), 1}));
    EXPECT_TRUE(has(group.mPre, {Key::PenSlogs(0), 1}));
    EXPECT_TRUE(has(group.mPre, {Key::PenSlogs(1), 1}));
    EXPECT_TRUE(has(group.mGives, {Key::Mud(2007), 1}));
    EXPECT_TRUE(has(group.mGives, {Key::Mud(3003), 1}));
    EXPECT_TRUE(has(group.mGives, {Key::Mud(4007), 1}));
    EXPECT_FALSE(has(group.mGives, {Key::Mud(5002), 1}));
    for (const Goap::Action& a : d.mActions)
    {
        const bool out = d.mSteps[a.mTag].mKind == StepKind::eRescue || a.mName.rfind("Have Mudokon#", 0) == 0;
        EXPECT_EQ(has(a.mPre, {Key::Switch(255), 7}), out) << a.mName;
    }
    // (with only one to be had: no group, and its own rescue once the Slogs are burst)
    Domain one;
    one.mSteps = d.mSteps;
    one.mActions = {d.mActions[0], d.mActions[4]};
    one.mActions[0].mPre.pop_back();
    EXPECT_FALSE(Domain::PenDrops(one, world, group));
    EXPECT_FALSE(has(one.mActions[0].mPre, {Key::Switch(255), 7}));
    EXPECT_TRUE(has(one.mActions[0].mPre, {Key::PenSlogs(0), 1}));
}

// Zulag 8's floor under the pens, cut down: the Slogs of 1059 (two) on the floor of 720 are a flying Slig's grenade targets as
// mines are, thrown at from over that floor; the Slogs of 1808 and one on the upper floor are not. Saving them in the
// Brewery's path 3, the levers on the floor of 620 between 850 and 2150 are the pens' (pulled once those Slogs are got).
TEST(BotFlierTargets, TheSlogsUnderThePensAreThrownAtAsMinesAre)
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = true;
    in.mPath = 3;
    in.mLines.push_back(Line(975, 720, 1300, 720, 0));
    in.mLines.push_back(Line(1500, 720, 2000, 720, 0));
    World world;
    world.mBrewery = true;
    for (const auto& [x, y] : std::vector<std::pair<s32, s32>>{{1059, 719}, {1090, 719}, {1808, 719}, {1050, 460}})
    {
        SlogAt slog;
        slog.mX = x;
        slog.mY = y;
        world.mSlogs.push_back(slog);
    }
    const std::vector<Domain::FlierTarget> targets = Domain::SlogTargets(in, world, 1059, 719);
    ASSERT_EQ(targets.size(), 2u);
    for (const Domain::FlierTarget& t : targets)
    {
        EXPECT_GE(t.mSlig, Domain::kSlogTarget);
        EXPECT_TRUE(t.mMine);
        EXPECT_EQ(t.mFloorY, 720);
        EXPECT_FALSE(t.mShots.empty());
    }
    EXPECT_NE(targets[0].mSlig, targets[1].mSlig);
    EXPECT_EQ(targets[0].mX, 1059);
    EXPECT_EQ(Domain::SlogTargets(in, world, 1808, 719).size(), 1u);
    EXPECT_TRUE(Domain::SlogTargets(in, world, 1400, 719).empty());
    // (none with a Mudokon in the blast: one dropped from the pen of 20 at 1712)
    Entity mud = MakeEntity(EntityKind::eMudokon, 4007, 1700, 600, 1724, 624);
    mud.mLive = true;
    mud.mLiveX = 1712;
    mud.mLiveY = 720;
    world.mEntities.push_back(mud);
    EXPECT_TRUE(Domain::SlogTargets(in, world, 1808, 719).empty());
    EXPECT_EQ(Domain::SlogTargets(in, world, 1059, 719).size(), 2u);
    // (the pens' levers)
    const Entity pen = MakeEntity(EntityKind::eLever, 2006, 875, 580, 952, 620);
    const Entity corridor = MakeEntity(EntityKind::eLever, 8001, 1150, 420, 1226, 460);
    EXPECT_TRUE(Domain::IsPenLever(in, world, pen));
    EXPECT_FALSE(Domain::IsPenLever(in, world, corridor));
    in.mPath = 2;
    EXPECT_FALSE(Domain::IsPenLever(in, world, pen));
    in.mPath = 3;
    in.mSaves = false;
    EXPECT_FALSE(Domain::IsPenLever(in, world, pen));
}

// Zulag 8's way to the last pen, some 4,300 from the spawner: saving them in the Brewery's path 3 a flying Slig's way is looked
// for as far as 5,500; elsewhere as far as 4,000.
TEST(BotFlierTargets, AFlyingSligsWayGoesFurtherOnTheBrewerysPath3)
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = true;
    // (in pieces, so that every screen along it is one of the path's)
    for (s32 x = 0; x < 5000; x += 250)
    {
        in.mLines.push_back(Line(x, 700, x + 250, 700, 0));
    }
    for (const s32 path : {2, 3})
    {
        in.mPath = path;
        World world;
        world.mBrewery = true;
        std::vector<std::pair<s32, s32>> corners;
        EXPECT_TRUE(Domain::FlierWay(in, false, 4800, 600, 1000, 600, nullptr, corners, &world));
        EXPECT_EQ(Domain::FlierWay(in, false, 4800, 600, 100, 600, nullptr, corners, &world), path == 3);
    }
}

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

// The Brewery's path 15, Secret 27: a way along a floor of walking Sligs is seen only when one of them can be on his
// screen facing him while he is out of the shadows, whatever the lengths of its pauses from their least up
// A Slig's pause at the end of its beat is no longer than the longest the map gives it (Slig::PauseALittle): stood at its
// right end facing him as he comes onto its screen later, it has turned and walked off by then; with no longest known it
// may still be standing there.
TEST(BotTasks, AFloorLegKnowsTheLongestPauseOfASlig)
{
    const auto camOf = [](s32 x) { return x / 375; };
    GoToTask::FloorSlig f;
    f.mSlig.mX = 1250;
    f.mSlig.mY = 460;
    f.mSlig.mFacingLeft = false;
    f.mSlig.mMotion = 0;
    f.mSlig.mPauseLeftNow = 5;
    f.mSlig.mPauseLeft = 10;
    f.mSlig.mPauseRight = 10;
    f.mLeftEnd = f.mLeftSoon = 300;
    f.mRightEnd = f.mRightSoon = 1250;
    GoToTask::FloorLeg leg;
    leg.mFromX = 1700;
    leg.mToX = 1400;
    EXPECT_GE(GoToTask::FloorLegSeen({f}, leg, camOf), 0);
    f.mSlig.mPauseLeftMax = 20;
    f.mSlig.mPauseRightMax = 20;
    EXPECT_EQ(GoToTask::FloorLegSeen({f}, leg, camOf), -1);
}

// The Brewery's path 15, Secret 27: a run is heard by a Slig of his screen with its back to him, a sneak is not
TEST(BotTasks, AFloorLegAtARunIsHeardOnTheSligsScreen)
{
    const auto camOf = [](s32 x) { return x / 375; };
    GoToTask::FloorSlig f;
    f.mSlig.mX = 1300;
    f.mSlig.mY = 460;
    f.mSlig.mFacingLeft = true;
    f.mSlig.mMotion = 2;
    f.mSlig.mPauseLeft = 30;
    f.mSlig.mPauseRight = 30;
    f.mSlig.mPauseLeftMax = 30;
    f.mSlig.mPauseRightMax = 30;
    f.mLeftEnd = f.mLeftSoon = 300;
    f.mRightEnd = f.mRightSoon = 1420;
    GoToTask::FloorLeg leg;
    leg.mFromX = 1480;
    leg.mToX = 1400;
    EXPECT_EQ(GoToTask::FloorLegSeen({f}, leg, camOf), -1);
    leg.mNoisy = true;
    leg.mSpeed100 = 625;
    EXPECT_GE(GoToTask::FloorLegSeen({f}, leg, camOf), 0);
    // (off its screen, unheard)
    GoToTask::FloorLeg far;
    far.mFromX = 2000;
    far.mToX = 1550;
    far.mNoisy = true;
    far.mSpeed100 = 625;
    EXPECT_EQ(GoToTask::FloorLegSeen({f}, far, camOf), -1);
}

TEST(BotTasks, AFloorLegIsSeenOnlyWhenASligCanFaceHimOnHisScreen)
{
    const auto camOf = [](s32 x) { return x / 375; };
    const auto slig = [](s32 x, bool left, s32 motion, s32 pauseNow)
    {
        GoToTask::FloorSlig f;
        f.mSlig.mX = x;
        f.mSlig.mY = 460;
        f.mSlig.mFacingLeft = left;
        f.mSlig.mMotion = motion;
        f.mSlig.mPauseLeftNow = pauseNow;
        f.mSlig.mPauseLeft = 30;
        f.mSlig.mPauseRight = 30;
        f.mLeftEnd = f.mLeftSoon = 537;
        f.mRightEnd = f.mRightSoon = 887;
        return f;
    };
    GoToTask::FloorLeg on;
    on.mFromX = 862;
    on.mToX = 1237;
    // (walking away from him to its left end: it turns and is back on his screen after he is off it)
    EXPECT_EQ(GoToTask::FloorLegSeen({slig(600, true, 2, 0)}, on, camOf), -1);
    // (walking his way: on his screen, facing him, before he is off it)
    EXPECT_GE(GoToTask::FloorLegSeen({slig(600, false, 2, 0)}, on, camOf), 0);
    GoToTask::FloorLeg in;
    in.mFromX = 537;
    in.mToX = 862;
    // (stood at its right end facing on, its pause long enough: his back to him all the way; ready to turn: seen)
    EXPECT_EQ(GoToTask::FloorLegSeen({slig(887, false, 0, 200)}, in, camOf), -1);
    EXPECT_GE(GoToTask::FloorLegSeen({slig(887, false, 0, 0)}, in, camOf), 0);
    // (in the shadow he gets to he is not seen; at the end of the floor in the open he is)
    GoToTask::FloorLeg stay = in;
    EXPECT_EQ(GoToTask::FloorLegSeen({slig(887, false, 0, 150)}, stay, camOf), -1);
    stay.mAfter = 400;
    EXPECT_GE(GoToTask::FloorLegSeen({slig(887, false, 0, 150)}, stay, camOf), 0);
    // (one not seen yet, where the map starts it: there once he is on its screen, walking off the way it faces: not
    // there at all while he stays off it; back from the end of its beat after he is in the shadow, or on him if he stays
    // out)
    GoToTask::FloorSlig unseen = slig(1040, false, 0, 0);
    unseen.mUnseen = true;
    unseen.mLeftEnd = 537;
    unseen.mLeftSoon = 890;
    unseen.mRightSoon = 1190;
    unseen.mRightEnd = 1640;
    GoToTask::FloorLeg near;
    near.mFromX = 400;
    near.mToX = 537;
    near.mAfter = 400;
    EXPECT_EQ(GoToTask::FloorLegSeen({unseen}, near, camOf), -1);
    near.mFromX = 700;
    near.mToX = 862;
    near.mAfter = 0;
    EXPECT_EQ(GoToTask::FloorLegSeen({unseen}, near, camOf), -1);
    near.mAfter = 200;
    EXPECT_GE(GoToTask::FloorLegSeen({unseen}, near, camOf), 0);
    // (where it stops at the end of its beat is anywhere from mRightSoon to mRightEnd: stood at 862 as he leaves 537 for
    // the shadow there, one that walks on to 887 still has its back to him when he gets there; one that may stop at 840
    // can turn before)
    GoToTask::FloorSlig early = slig(560, false, 2, 0);
    early.mSlig.mPauseRight = 25;
    EXPECT_EQ(GoToTask::FloorLegSeen({early}, in, camOf), -1);
    early.mRightSoon = 780;
    EXPECT_GE(GoToTask::FloorLegSeen({early}, in, camOf), 0);
}

// AE, saving them, the Brewery's Zulag 7: #11000 from 887,720 under Drill#11003 (899..921, its bottom 641 up to 722 down,
// a frame a pixel) to the lift's stop of 962, told now: off some 54 frames on, clear only with the drill up over its head
// the while its middle is within 3 of the drill
static SweepAt Zulag7Drill(s32 bottom, s32 phase)
{
    SweepAt s;
    s.mId = 11003;
    s.mVertical = true;
    s.mSign = 1;
    s.mX1 = 899;
    s.mX2 = 921;
    s.mY1 = bottom - 4;
    s.mY2 = bottom;
    s.mOffset = (bottom - 641) * 256;
    s.mTravel = 81 * 256;
    s.mSpeed = 256;
    s.mPhase = phase;
    return s;
}

TEST(BotBlind, AWalkUnderZulag7sDrillIsTimedForWhenTheMudokonGetsThere)
{
    // Going up from 710: clear of its head from 51 frames on until 88, the walk through by then
    EXPECT_TRUE(RescueTask::BlindWalkClearOfSweep(Zulag7Drill(710, 1), 887, 720, 962));
    // From 700: back down to its head as it may still be under it
    EXPECT_FALSE(RescueTask::BlindWalkClearOfSweep(Zulag7Drill(700, 1), 887, 720, 962));
    // At the top, on its way down; and at the bottom
    EXPECT_FALSE(RescueTask::BlindWalkClearOfSweep(Zulag7Drill(641, 2), 887, 720, 962));
    EXPECT_FALSE(RescueTask::BlindWalkClearOfSweep(Zulag7Drill(722, 1), 887, 720, 962));
    // Far from it: no matter
    SweepAt away = Zulag7Drill(641, 2);
    away.mX1 += 400;
    away.mX2 += 400;
    EXPECT_TRUE(RescueTask::BlindWalkClearOfSweep(away, 887, 720, 962));
    // The other way, from 962 back to 887: under it later (36 to go, not 7), so told with it lower
    EXPECT_FALSE(RescueTask::BlindWalkClearOfSweep(Zulag7Drill(710, 1), 962, 720, 887));
    EXPECT_TRUE(RescueTask::BlindWalkClearOfSweep(Zulag7Drill(716, 1), 962, 720, 887));
}

// AE, saving them, the Brewery's Zulag 7: a blind Mudokon whose lead down to the Slogs' floors failed twice is taken out of
// the escort of the others, which is had without it (p6/r10: all three given up)
TEST(BotBlind, ABlindMudokonsLeadFailedTwiceIsNoPartOfTheEscort)
{
    Domain d;
    const auto step = [&d](StepKind kind, u32 entity, std::vector<u32> group)
    {
        DomainStep s;
        s.mKind = kind;
        s.mEntity = entity;
        s.mGroup = std::move(group);
        d.mSteps.push_back(s);
        return static_cast<s32>(d.mSteps.size()) - 1;
    };
    Goap::Action lead11000;
    lead11000.mName = "Lead Mudokon#11000 to the lift at 1337,460 down to the Slogs' floors";
    lead11000.mTag = step(StepKind::eLeadOff, 11000, {});
    lead11000.mEffects = {{Key::LedDown(11000), 1}};
    Goap::Action lead1000;
    lead1000.mName = "Lead Mudokon#1000 to the lift at 1337,460 down to the Slogs' floors";
    lead1000.mTag = step(StepKind::eLeadOff, 1000, {});
    Goap::Action escort;
    escort.mName = "Lead the blind Mudokons #1000 #11000 from the lift at 1337,460 down over the Slogs' floors to BirdPortal#10001";
    escort.mTag = step(StepKind::eBlindEscort, 10001, {1000, 11000});
    escort.mPre = {{Key::LedDown(1000), 1}, {Key::Mud(1000), 0}, {Key::LedDown(11000), 1}, {Key::Mud(11000), 0}};
    escort.mEffects = {{Key::Mud(1000), 1}, {Key::Mud(11000), 1}};
    d.mActions = {lead11000, lead1000, escort};

    // Once: as it was
    std::map<std::string, s32> failed{{lead11000.mName, 1}};
    Domain::DropFailedFromEscorts(d, failed);
    EXPECT_EQ(d.mSteps[escort.mTag].mGroup.size(), 2u);
    EXPECT_EQ(d.mActions[2].mPre.size(), 4u);

    failed[lead11000.mName] = 2;
    Domain::DropFailedFromEscorts(d, failed);
    ASSERT_EQ(d.mActions.size(), 3u);
    EXPECT_EQ(d.mSteps[escort.mTag].mGroup, std::vector<u32>{1000});
    const std::vector<Goap::Fact> pre{{Key::LedDown(1000), 1}, {Key::Mud(1000), 0}};
    const std::vector<Goap::Fact> gives{{Key::Mud(1000), 1}};
    EXPECT_EQ(d.mActions[2].mPre, pre);
    EXPECT_EQ(d.mActions[2].mEffects, gives);

    // All of its group gone: no escort
    failed[lead1000.mName] = 2;
    Domain::DropFailedFromEscorts(d, failed);
    EXPECT_EQ(d.mActions.size(), 2u);
}

// Zulag 2, cut down: an electric wall of switch 8 on his floor inside the zone of an invisible switch that toggles 8 over
// and over while he is in it (InvisibleSwitch::VUpdate), so the wall is on and off by turns. Saving them in the Brewery, the
// way through it waits on nothing (the GoToTask times it) and a flying Slig's way is not kept from it (FlierBombTask
// waits for it to go off); elsewhere, or not saving them, it is a wall that switch 8 shuts as ever.
TEST(BotDomain, AnElectricWallAZoneTurnsOnAndOffIsCrossedWithNoSwitchInTheBrewery)
{
    for (const bool brewery : {false, true})
    {
        for (const bool saves : {false, true})
        {
            NavInput in;
            in.mIsAe = true;
            in.mSaves = saves;
            in.mZulag2 = brewery;
            in.mLines.push_back(Line(0, 100, 400, 100, 0));
            NavFeature wall = Feature(FeatureKind::eBarrier, 200, 80, 224, 104);
            wall.mSwitch = 8;
            wall.mBeam = true;
            wall.mStartClosed = true;
            in.mFeatures.push_back(wall);
            NavFeature zone = Feature(FeatureKind::eSwitchZone, 0, 20, 400, 150);
            zone.mSwitch = 8;
            zone.mA = 2;
            zone.mAnyScale = true;
            in.mFeatures.push_back(zone);
            NavGraph g;
            g.Build(in);
            const bool cycled = brewery && saves;
            EXPECT_EQ(Domain::ZoneCycled(g, 8, 212, 100), cycled);
            World world;
            const Domain domain = Domain::Build(g, world, g.NodeAt(37, 100, false), nullptr, false, saves);
            bool wants8 = false;
            for (const Goap::Action& a : domain.mActions)
            {
                wants8 = wants8 || std::find_if(a.mPre.begin(), a.mPre.end(), [](const Goap::Fact& f) { return f.mKey == Key::Switch(8); }) != a.mPre.end();
            }
            EXPECT_EQ(wants8, !cycled) << domain.Text();
            // (the flying Slig's gates: the wall, shut now, only where it is not on and off by turns)
            EXPECT_EQ(Domain::FlierGates(g.Input(), false, &world).size(), cycled ? 0u : 1u);
            EXPECT_EQ(FartFlight::Gates(in, false, &world).size(), 1u);
        }
    }
}

// Zulag 2's pair, cut down: two Mudokons on a trap door (switch 7) on a ledge that only a floor he can't get to leads onto.
// In the Brewery, saving them, each is rescued from the floor under the trap door, once it is open; not elsewhere.
TEST(BotDomain, AMudokonOnATrapDoorOfALedgeOutOfHisReachIsRescuedFromUnderItInTheBrewery)
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = true;
    in.mZulag2 = true;
    // His floor, the Mudokon's ledge 100 over it, and the floor 80 over the ledge that drops onto it
    // (the trap door at 125..175 is the ledge's floor there, as GameView has it)
    in.mLines.push_back(Line(0, 200, 400, 200, 0));
    in.mLines.push_back(Line(75, 100, 125, 100, 0));
    in.mLines.push_back(Line(175, 100, 250, 100, 0));
    in.mLines.push_back(Line(225, 20, 400, 20, 0));
    NavFeature trap = Feature(FeatureKind::eTrapDoor, 125, 100, 175, 120);
    trap.mSwitch = 7;
    trap.mStartClosed = true;
    in.mFeatures.push_back(trap);
    NavGraph g;
    g.Build(in);
    const s32 abe = g.NodeAt(337, 200, false);
    ASSERT_GE(abe, 0);
    for (const bool brewery : {false, true})
    {
        World world;
        world.mBrewery = brewery;
        world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 10, 138, 80, 162, 104));
        Entity portal = MakeEntity(EntityKind::eBirdPortal, 20, 325, 180, 349, 204);
        portal.mRescuePortal = true;
        world.mEntities.push_back(portal);
        const Domain domain = Domain::Build(g, world, abe, nullptr, false, true);
        bool fromBelow = false;
        bool open = false;
        for (const Goap::Action& a : domain.mActions)
        {
            // (not the chant from the portal's screen, which is had from anywhere on it)
            if (domain.mSteps[a.mTag].mKind != StepKind::eRescue || domain.mSteps[a.mTag].mEntity != 10u || a.mName.find("by a chant") != std::string::npos)
            {
                continue;
            }
            fromBelow = fromBelow || std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::kRegion, domain.mRegions[abe] + 1}) != a.mPre.end();
            open = open || std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Switch(7), 1}) != a.mPre.end();
        }
        EXPECT_EQ(fromBelow, brewery) << domain.Text();
        EXPECT_TRUE(open) << domain.Text();
    }
}

// Zulag 2's lever of switch 4, cut down: a lever on no floor of his, out in the air, that a spawner's flying Slig flies to.
// In the Brewery, saving them, the flying Slig pulls it for him; not elsewhere.
TEST(BotFlierTargets, ALeverOnNoFloorOfHisIsPulledByAFlyingSligInTheBrewery)
{
    NavGraph g;
    NavInput column = FlierColumn();
    column.mZulag2 = true;
    g.Build(column);
    for (const bool brewery : {false, true})
    {
        World world;
        world.mBrewery = brewery;
        world.mEntities.push_back(MakeEntity(EntityKind::eFlierSpawner, 2001, 188, 600, 212, 624));
        Entity lever = MakeEntity(EntityKind::eLever, 5, 300, 236, 376, 260);
        lever.mSwitch = 9;
        world.mEntities.push_back(lever);
        const Domain domain = Domain::Build(g, world, g.NodeAt(12, 700, false), nullptr, false, true);
        bool pulled = false;
        bool own = false;
        for (const Goap::Action& a : domain.mActions)
        {
            const DomainStep& step = domain.mSteps[a.mTag];
            own = own || (step.mKind == StepKind::eUse && step.mEntity == 5u);
            if (step.mKind == StepKind::eFlierPull && step.mEntity == 2001u && step.mOther == 5u)
            {
                pulled = true;
                EXPECT_NE(std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Switch(9), 1}), a.mEffects.end());
                EXPECT_NE(std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Switch(9), 0}), a.mPre.end());
            }
        }
        EXPECT_FALSE(own);
        EXPECT_EQ(pulled, brewery) << domain.Text();
    }
}

// Zulag 2's rows of mines, cut down: two mines 25 apart on the ledge. A grenade's blast at one sets off the other
// (AirExplosion, Mine::VTakeDamage): in the Brewery, saving them, the flying Slig's bombing of either gives both.
TEST(BotFlierTargets, AFlyingSligsGrenadeAtAMineSetsOffTheMineByItInTheBrewery)
{
    NavGraph g;
    NavInput column = FlierColumn();
    column.mZulag2 = true;
    g.Build(column);
    for (const bool brewery : {false, true})
    {
        World world;
        world.mBrewery = brewery;
        world.mEntities.push_back(MakeEntity(EntityKind::eFlierSpawner, 2001, 188, 600, 212, 624));
        world.mEntities.push_back(MakeEntity(EntityKind::eMine, 4000, 100, 420, 124, 444));
        world.mEntities.push_back(MakeEntity(EntityKind::eMine, 4001, 125, 420, 149, 444));
        // (the second none to be thrown at itself: what it gives is the first's blast only)
        world.mNoBomb.insert(4001);
        const Domain domain = Domain::Build(g, world, g.NodeAt(12, 700, false), nullptr, false, true);
        bool bombs = false;
        bool both = false;
        for (const Goap::Action& a : domain.mActions)
        {
            if (domain.mSteps[a.mTag].mKind != StepKind::eFlierBomb)
            {
                continue;
            }
            const auto gives = [&a](u32 id) { return std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Switch(World::HazardSwitch(id)), 1}) != a.mEffects.end(); };
            bombs = bombs || gives(4000) || gives(4001);
            both = both || (gives(4000) && gives(4001));
        }
        EXPECT_TRUE(bombs) << domain.Text();
        EXPECT_EQ(both, brewery) << domain.Text();
    }
}

// Zulag 2's row of three mines, cut down: of the running jumps back over it, the one that runs onto a mine first waits on
// that mine and another clears it. In the Brewery, saving them, both are kept, so the way back waits on no mine.
TEST(BotDomain, AWayOverMinesThatWaitsOnNoneIsKeptBesideOneThatDoesInTheBrewery)
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = true;
    in.mZulag2 = true;
    in.mLines.push_back(Line(0, 100, 800, 100, 0));
    World world;
    world.mBrewery = true;
    for (s32 i = 0; i < 3; i++)
    {
        NavFeature mine = Feature(FeatureKind::eHazard, 400 + i * 25, 80, 424 + i * 25, 104);
        mine.mSwitch = World::HazardSwitch(2000 + i);
        in.mFeatures.push_back(mine);
        Entity m = MakeEntity(EntityKind::eMine, 2000 + i, 400 + i * 25, 80, 424 + i * 25, 104);
        m.mSwitch = World::HazardSwitch(m.mId);
        world.mEntities.push_back(m);
    }
    NavGraph g;
    g.Build(in);
    const s32 abe = g.NodeAt(712, 100, false);
    ASSERT_GE(abe, 0);
    const Domain domain = Domain::Build(g, world, abe, nullptr, false, true);
    const s32 left = domain.mRegions[g.NodeAt(212, 100, false)] + 1;
    const s32 right = domain.mRegions[abe] + 1;
    bool clean = false;
    for (const Goap::Action& a : domain.mActions)
    {
        if (domain.mSteps[a.mTag].mKind == StepKind::eCross && a.mPre.size() == 1 && a.mPre[0] == Goap::Fact{Key::kRegion, right} &&
            std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::kRegion, left}) != a.mEffects.end())
        {
            clean = true;
        }
    }
    EXPECT_TRUE(clean) << domain.Text();
}

// Zulag 2's take-over place, cut down: a spawner at the left end of a track three screens long, a shadow on its own screen
// and two further along. Saving them in Zulag 2, its flying Slig is taken over from the hidden cell furthest from it
// sideways, off its screen ("run left from the flying Sligs ... possess a flying Slig from safety here"); elsewhere from the
// first hidden cell, the one on its screen.
TEST(BotFlierTargets, AFlyingSligIsTakenOverFromTheFurthestShadowInZulag2)
{
    for (const bool zulag2 : {false, true})
    {
        NavInput in;
        in.mIsAe = true;
        in.mSaves = true;
        in.mZulag2 = zulag2;
        in.mLines.push_back(Line(0, 200, 1100, 200, 0));
        in.mLines.push_back(Line(100, 100, 800, 100, 8));
        in.mFeatures.push_back(Feature(FeatureKind::eInvisibleZone, 25, 100, 150, 210));
        in.mFeatures.push_back(Feature(FeatureKind::eInvisibleZone, 450, 100, 600, 210));
        in.mFeatures.push_back(Feature(FeatureKind::eInvisibleZone, 800, 100, 950, 210));
        NavGraph g;
        g.Build(in);
        World world;
        const Entity spawner = MakeEntity(EntityKind::eFlierSpawner, 7002, 88, 88, 112, 112);
        world.mEntities.push_back(spawner);
        const std::vector<u8> reach(g.Nodes().size(), 1);
        const s32 spot = Domain::FlierSpot(g, world, spawner, reach);
        ASSERT_GE(spot, 0);
        EXPECT_TRUE(g.Nodes()[spot].mHidden);
        if (zulag2)
        {
            EXPECT_EQ(g.Nodes()[spot].mX, 912);
        }
        else
        {
            EXPECT_EQ(g.CameraOf(g.Nodes()[spot].mX, 195), 0);
        }
    }
}

// Zulag 2's spawners of switch 6, cut down: the timer turns 6 on and off again, and the flying Slig it let out is about.
// Saving them in Zulag 2, the spawner is not written off while that one is out: it is still the one to take over.
TEST(BotFlierTargets, ASpawnerTurnedOffAgainWithItsFlyingSligOutIsStillUsedInZulag2)
{
    NavGraph g;
    NavInput column = FlierColumn();
    column.mZulag2 = true;
    g.Build(column);
    for (const bool out : {false, true})
    {
        World world;
        world.mBrewery = true;
        Entity spawner = MakeEntity(EntityKind::eFlierSpawner, 2001, 188, 600, 212, 624);
        spawner.mSwitch = 6;
        world.mEntities.push_back(spawner);
        Entity lever = MakeEntity(EntityKind::eLever, 5, 300, 236, 376, 260);
        lever.mSwitch = 9;
        world.mEntities.push_back(lever);
        if (out)
        {
            FlierAt f;
            f.mX = 200;
            f.mY = 500;
            world.mFliers.push_back(f);
        }
        const Domain domain = Domain::Build(g, world, g.NodeAt(12, 700, false), nullptr, false, true);
        bool pulled = false;
        for (const Goap::Action& a : domain.mActions)
        {
            pulled = pulled || (domain.mSteps[a.mTag].mKind == StepKind::eFlierPull && domain.mSteps[a.mTag].mEntity == 2001u);
        }
        EXPECT_EQ(pulled, out) << domain.Text();
    }
}

// Zulag 2's last two rows of mines, cut down: the floor at 1240 with mines at 1975..2024 and 2100..2149. Saving them in
// Zulag 2 there are running jumps left over both at a run, 2237 to 2062 (off at 2162) and 2062 to 1937 (off at 2037);
// not elsewhere.
TEST(BotDomain, Zulag2HasRunningJumpsOverItsLastTwoRowsOfMines)
{
    for (const bool zulag2 : {false, true})
    {
        NavInput in;
        in.mIsAe = true;
        in.mSaves = true;
        in.mZulag2 = zulag2;
        in.mLines.push_back(Line(1600, 1240, 2600, 1240, 0));
        for (const s32 x : {1975, 2000, 2100, 2125})
        {
            NavFeature mine = Feature(FeatureKind::eHazard, x, 1220, x + 24, 1244);
            mine.mSwitch = World::HazardSwitch(static_cast<u32>(x));
            in.mFeatures.push_back(mine);
        }
        NavGraph g;
        g.Build(in);
        const auto has = [&g](s32 fromX, s32 toX, s32 takeoff)
        {
            for (const NavEdge& e : g.Edges())
            {
                if (e.mKind == EdgeKind::eRunJump && g.Nodes()[e.mFrom].mX == fromX && g.Nodes()[e.mTo].mX == toX && e.mX == takeoff)
                {
                    return true;
                }
            }
            return false;
        };
        EXPECT_EQ(has(2237, 2062, 2162), zulag2);
        EXPECT_EQ(has(2062, 1937, 2037), zulag2);
    }
}

// Where a flying Slig's grenade thrown right from its point (bx, by) at speed100 first comes down on a floor at floorY, or
// hits the underside or side of a block (blockX1..blockX2, blockTop..blockBottom): false if it hits the block
static bool GrenadeDownBy(s32 bx, s32 by, s32 speed100, s32 blockX1, s32 blockX2, s32 blockTop, s32 blockBottom, s32 floorY, s32& downX)
{
    for (s32 t = 1; t < 100; t++)
    {
        s32 gx = 0;
        s32 gy = 0;
        Bot::FlierFlight::GrenadeAt(bx, by, false, t, speed100, gx, gy);
        if (gx >= blockX1 && gx <= blockX2 && gy >= blockTop && gy <= blockBottom)
        {
            return false;
        }
        if (gy >= floorY)
        {
            downX = gx;
            return true;
        }
    }
    return false;
}

// (AE, the Barracks' path 14, Secret 20: the moving bombs of sw75 and sw76 parked at the ends of their tracks, 1348,464 and
// 1673,459, are each blown up by a grenade from under a block, so that Abe can walk the floor under them. Measured, i15_s2: a
// grenade leaves 5 over the flown point, so from 1571,397 it hit the side of the block of 1625..1675,380..400.)
TEST(BotFlierFlight, Secret20ParkedBombGrenadesComeDownByThemAtAnySpeed)
{
    s32 downX = 0;
    EXPECT_FALSE(GrenadeDownBy(1571, 397, 570, 1625, 1675, 380, 400, 480, downX));
    for (s32 speed = 500; speed <= 640; speed += 10)
    {
        // sw76's from 1565,416: under the block, down within 40 of it, and 85 or more off the flying Slig
        ASSERT_TRUE(GrenadeDownBy(1565, 416, speed, 1625, 1675, 380, 400, 480, downX)) << speed;
        EXPECT_LE(std::abs(downX - 1673), 40) << speed;
        EXPECT_GE(downX - 1565, 85) << speed;
        // sw75's from 1225,395: under the foot of the block of 1325..1350,340..420
        ASSERT_TRUE(GrenadeDownBy(1225, 395, speed, 1325, 1350, 340, 420, 480, downX)) << speed;
        EXPECT_LE(std::abs(downX - 1348), 40) << speed;
        EXPECT_GE(downX - 1225, 85) << speed;
    }
}

// (AE, saving them, the Brewery's Zulag 2: #2004 at 1837,1140 on the floor of 1800..1975, talked to from 3 to 5 half cells
// off: the only such cell, 1887, is past the screen's edge at 1875, so any screen will do; at 1812 1862 is on its screen)
TEST(BotTasks, AMudokonIsTalkedToFromTheNextScreenWhenItsOwnHasNoPlace)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(1800, 1140, 1975, 1140, 0));
    Bot::NavGraph nav;
    nav.Build(in);
    const s32 at1837 = nav.NodeAt(1837, 1140, false);
    const s32 at1812 = nav.NodeAt(1812, 1140, false);
    ASSERT_GE(at1837, 0);
    ASSERT_GE(at1812, 0);
    EXPECT_EQ(Bot::GoToTask::TalkCamera(nav, at1837, 3, 5, 0, -1), -1);
    EXPECT_EQ(Bot::GoToTask::TalkCamera(nav, at1812, 3, 5, 0, -1), nav.CameraOf(1812, 1135));
}

// AO save_all: the count a level's way out sets (KillUnsavedMuds) is not a Mudokon's death
TEST(BotDomain, AnAoLevelsWayOutWritingOffTheOnesLeftIsNoMudokonsDeath)
{
    // the Stock Yards' path 6: 28 to kill less the rescued
    EXPECT_TRUE(Domain::AoWrittenOff(28, 2, 0, 26));
    EXPECT_TRUE(Domain::AoWrittenOff(28, 27, 0, 1));
    // one more after that is a death; so is one in a path without the TLV; all saved is nothing
    EXPECT_FALSE(Domain::AoWrittenOff(28, 2, 26, 27));
    EXPECT_FALSE(Domain::AoWrittenOff(0, 2, 0, 26));
    EXPECT_FALSE(Domain::AoWrittenOff(28, 2, 0, 1));
    EXPECT_FALSE(Domain::AoWrittenOff(28, 28, 0, 0));
}

TEST(BotLevel, ARewindTakesBackTheLevelsComeIntoSince)
{
    std::set<s32> been{1, 5, 7}; // 1: from the profile (no frame), 5 at f=100, 7 at f=900
    std::map<s32, u32> at{{5, 100}, {7, 900}};
    ::Bot::Bot::ForgetLevelsSince(been, at, 500);
    EXPECT_EQ(been, (std::set<s32>{1, 5}));
    EXPECT_EQ(at.count(7), 0u);
    // and the way into it is a way out of the level again
    PathSummary a;
    a.mPath = 20;
    a.mExits = {{5, 19}, {7, 6}};
    PathSummary b;
    b.mPath = 19;
    b.mExits = {{5, 20}};
    LevelGraph g;
    g.Build(5, {a, b}, been);
    EXPECT_EQ(g.Distance(20), 0);
    EXPECT_EQ(g.Distance(19), 1);
    // (with 7 still "been in" path 20 had no way out: the stuck)
    LevelGraph stale;
    stale.Build(5, {a, b}, std::set<s32>{1, 5, 7});
    EXPECT_EQ(stale.Distance(20), -1);
}

TEST(BotLevel, ABlankSaveKeepsTheLevelsBeenIn)
{
    ::Bot::BotMemory now;
    now.mLevelsBeen = {1, 2, 3};
    now.mLevelBeenAt = {{2, 100}, {3, 900}};
    ::Bot::BotMemory put;
    ::Bot::Bot::KeepLevelsBeen(put, now, false);
    EXPECT_EQ(put.mLevelsBeen, (std::set<s32>{1, 2, 3}));
    EXPECT_EQ(put.mLevelBeenAt, now.mLevelBeenAt);
    ::Bot::Bot::ForgetLevelsSince(put.mLevelsBeen, put.mLevelBeenAt, 500);
    EXPECT_EQ(put.mLevelsBeen, (std::set<s32>{1, 2}));
    PathSummary a;
    a.mPath = 20;
    a.mExits = {{1, 11}, {3, 8}};
    LevelGraph g;
    g.Build(3, {a}, put.mLevelsBeen);
    EXPECT_EQ(g.Distance(20), -1);
    LevelGraph open;
    open.Build(3, {a}, std::set<s32>{2, 3});
    EXPECT_EQ(open.Distance(20), 0);
    // (a save with memory wins)
    ::Bot::BotMemory put2;
    put2.mLevelsBeen = {1};
    ::Bot::Bot::KeepLevelsBeen(put2, now, true);
    EXPECT_EQ(put2.mLevelsBeen, (std::set<s32>{1}));
    EXPECT_TRUE(put2.mLevelBeenAt.empty());
}

// AO save_all: a Slig's beat turns at the left edge of its right bound
TEST(BotDomain, AnAoSligsBeatEndsShortOfItsRightBoundsLeftEdge)
{
    // RuptureFarms' path 16: bounds 6377..6401 and 6597..6621 (it turns at 6584); the other's 6574..6598 and 6748..6772
    Entity left = MakeEntity(EntityKind::eSlig, 7012, 6499, 294, 6523, 318);
    left.mBeatMin = 6377;
    left.mBeatMax = 6621;
    left.mBeatTurnMax = 6597;
    Entity right = MakeEntity(EntityKind::eSlig, 7011, 6699, 293, 6722, 317);
    right.mBeatMin = 6574;
    right.mBeatMax = 6772;
    right.mBeatTurnMax = 6748;
    // the trap door, two cells from 6598 (and as its TLV has it, 6623..6647)
    EXPECT_FALSE(Domain::AoBeatReaches(left, 6598, 6648));
    EXPECT_FALSE(Domain::AoBeatReaches(left, 6623, 6647));
    EXPECT_TRUE(Domain::AoBeatReaches(right, 6598, 6648));
    // a door left of its left bound's left edge: no
    EXPECT_FALSE(Domain::AoBeatReaches(right, 6500, 6570));
    // bounds not known: as before
    left.mBeatTurnMax = 0;
    EXPECT_TRUE(Domain::AoBeatReaches(left, 6598, 6648));
}

TEST(BotTasks, AnAoTrapDoorsLeverIsTimedByItsOwnSligOnly)
{
    EXPECT_TRUE(Bot::SligDropTask::Tracks(7011, 7011, true));
    EXPECT_FALSE(Bot::SligDropTask::Tracks(7012, 7011, true));
    EXPECT_TRUE(Bot::SligDropTask::Tracks(0, 7011, true));
    // AE and `any`: every Slig of the door's floor, as before
    EXPECT_TRUE(Bot::SligDropTask::Tracks(7012, 7011, false));
}

// AO save_all: the Mudokon's own way is wanted open where Abe has a way round
TEST(BotDomain, AnAoRescueWantsTheMudokonsOwnWayOpenWhereAbeHasAWayRound)
{
    // A floor with an electric wall on it (switch 26, on), and a ledge over it with a hoist at each end
    NavInput in = AoInput();
    in.mSaves = true;
    in.mLines.push_back(Line(0, 195, 1000, 195, 0));
    in.mLines.push_back(Line(240, 100, 615, 100, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 250, 100, 274, 195));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 560, 100, 584, 195));
    // (AO's cells lie between 240 and 615 of each camera)
    NavFeature wall = Feature(FeatureKind::eBarrier, 400, 175, 424, 195);
    wall.mSwitch = 26;
    wall.mStartClosed = true;
    wall.mBeam = true;
    in.mFeatures.push_back(wall);
    NavGraph g;
    g.Build(in);
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 1002, 500, 171, 524, 195));
    Entity portal = MakeEntity(EntityKind::eBirdPortal, 1003, 290, 171, 314, 195);
    portal.mRescuePortal = true;
    world.mEntities.push_back(portal);
    const auto rescuePre = [&world](const NavGraph& nav, bool saves)
    {
        const Domain d = Domain::Build(nav, world, nav.NodeAt(512, 195, false), nullptr, false, saves);
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.rfind("Rescue Mudokon#1002 via", 0) == 0)
            {
                return a.mPre;
            }
        }
        return std::vector<Goap::Fact>{};
    };
    const Domain d = Domain::Build(g, world, g.NodeAt(512, 195, false), nullptr, false, true);
    ASSERT_GE(g.NodeAt(512, 195, false), 0) << g.Text();
    ASSERT_GE(g.NodeAt(302, 195, false), 0);
    ASSERT_EQ(d.mRegions[g.NodeAt(512, 195, false)], d.mRegions[g.NodeAt(302, 195, false)]) << g.Text();
    const std::vector<Goap::Fact> pre = rescuePre(g, true);
    if (pre.empty())
    {
        std::string names;
        for (const Goap::Action& a : d.mActions)
        {
            names += a.mName + "\n";
        }
        ADD_FAILURE() << names << g.Text();
    }
    ASSERT_FALSE(pre.empty());
    EXPECT_NE(std::find(pre.begin(), pre.end(), Goap::Fact{Key::Switch(26), 1}), pre.end());
    // AO `any`, and AE: as before, nothing wanted of the wall
    const std::vector<Goap::Fact> any = rescuePre(g, false);
    EXPECT_EQ(std::find(any.begin(), any.end(), Goap::Fact{Key::Switch(26), 1}), any.end());
    NavInput ae = in;
    ae.mIsAe = true;
    NavGraph gae;
    gae.Build(ae);
    const std::vector<Goap::Fact> aePre = rescuePre(gae, true);
    EXPECT_EQ(std::find(aePre.begin(), aePre.end(), Goap::Fact{Key::Switch(26), 1}), aePre.end());
}

// AO save_all, RuptureFarms' path 18: one hello is answered by one Mudokon, none while another is alerted and only the
// nearest to Abe (Mudokon::IAmNearestToAbe)
static Entity AoTalkMud(u32 id, s32 x)
{
    Entity e = MakeEntity(EntityKind::eMudokon, id, x - 12, 290, x + 12, 314);
    e.mLive = true;
    e.mLiveX = x;
    e.mLiveY = 314;
    return e;
}

TEST(BotAoTalk, AHelloIsBlockedByAnAlertedMudokon)
{
    World world;
    world.mEntities.push_back(AoTalkMud(6013, 7483));
    world.mEntities.push_back(AoTalkMud(6014, 7558));
    world.mEntities[1].mAlerted = true;
    bool alerted = false;
    // 7433 is the nearest to 6013, and it is blocked all the same
    EXPECT_EQ(::Bot::RecruitTask::AoHelloBlocker(world, 7433, 314, 6013, &alerted), 6014u);
    EXPECT_TRUE(alerted);
    world.mEntities[1].mAlerted = false;
    EXPECT_EQ(::Bot::RecruitTask::AoHelloBlocker(world, 7433, 314, 6013, &alerted), 0u);
    EXPECT_FALSE(alerted);
}

TEST(BotAoTalk, AHelloGoesToTheNearestMudokonOnly)
{
    World world;
    world.mEntities.push_back(AoTalkMud(6013, 7483));
    world.mEntities.push_back(AoTalkMud(6014, 7558));
    bool alerted = true;
    EXPECT_EQ(::Bot::RecruitTask::AoHelloBlocker(world, 7533, 314, 6013, &alerted), 6014u);
    EXPECT_FALSE(alerted);
    EXPECT_EQ(::Bot::RecruitTask::AoHelloBlocker(world, 7433, 314, 6013), 0u);
    // As near: both pass the game's test, and the first updated answers: blocked
    World tie;
    tie.mEntities.push_back(AoTalkMud(6013, 7483));
    tie.mEntities.push_back(AoTalkMud(6014, 7559));
    EXPECT_EQ(::Bot::RecruitTask::AoHelloBlocker(tie, 7521, 314, 6013), 6014u);
    // The nearer one dead or gone
    world.mEntities[1].mLive = false;
    EXPECT_EQ(::Bot::RecruitTask::AoHelloBlocker(world, 7533, 314, 6013), 0u);
    world.mEntities[1].mLive = true;
    world.mEntities[1].mGone = true;
    EXPECT_EQ(::Bot::RecruitTask::AoHelloBlocker(world, 7533, 314, 6013), 0u);
    world.mEntities[1].mGone = false;
    // A ring or lift Mudokon at 25
    World::ListenerAt l;
    l.mX = 7508;
    l.mY = 314;
    world.mEntities.pop_back();
    world.mListeners.push_back(l);
    EXPECT_EQ(::Bot::RecruitTask::AoHelloBlocker(world, 7533, 314, 6013), ::Bot::RecruitTask::kAoListener);
}

TEST(BotAoTalk, AoDistanceIsTheGamesMathDistance)
{
    EXPECT_EQ(::Bot::RecruitTask::AoDistance(0, 0, 50, 0), 50);
    EXPECT_EQ(::Bot::RecruitTask::AoDistance(0, 0, 50, 20), 60);
    EXPECT_EQ(::Bot::RecruitTask::AoDistance(0, 0, 20, 50), 60);
    EXPECT_EQ(::Bot::RecruitTask::AoDistance(0, 0, 30, 30), 45);
}

TEST(BotAoSaves, AMudokonOnItsPortalsFloorRunsToItAlone)
{
    EXPECT_TRUE(Domain::AoRunsToPortalAlone(4436, 346, 4700, 346));
    EXPECT_FALSE(Domain::AoRunsToPortalAlone(4436, 346, 4436 + 640, 346));
    EXPECT_FALSE(Domain::AoRunsToPortalAlone(4436, 346, 4700, 356));
    EXPECT_TRUE(Domain::AoRunsToPortalAlone(4436, 346, 4700, 355));
}

// AO save_all, Stock Yards' path 6: a Mudokon on a floor he can't get to, working on its portal's floor, runs to the portal by
// itself when it opens: chanted for from the cell of his own floor nearest to him
TEST(BotAoSaves, AMudokonHeCantGetToIsChantedForFromHisSideInAo)
{
    std::string seen;
    const auto chants = [&seen](bool isAe, s32 mudY, s32& spotX, s32& abeX)
    {
        seen.clear();
        NavInput in;
        in.mIsAe = isAe;
        in.mSaves = true;
        in.mCamW = 640;
        in.mCamH = 240;
        in.mLines.push_back(Line(250, 200, 330, 200, 0));
        in.mLines.push_back(Line(520, 100, 615, 100, 0));
        NavGraph g;
        g.Build(in);
        World world;
        world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 1007, 538, mudY - 20, 562, mudY));
        Entity portal = MakeEntity(EntityKind::eBirdPortal, 1011, 580, 80, 604, 100);
        portal.mRescuePortal = true;
        world.mEntities.push_back(portal);
        const s32 abe = g.NodeAt(262, 200, false);
        EXPECT_GE(abe, 0);
        abeX = abe >= 0 ? g.Nodes()[abe].mX : 0;
        const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
        bool found = false;
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.find("Rescue Mudokon#1007") == 0)
            {
                seen += "(action " + a.mName + ") ";
            }
            if (a.mName.find("Rescue Mudokon#1007") == 0 && a.mName.find(" by a chant from ") != std::string::npos)
            {
                found = true;
                spotX = g.Nodes()[d.mSteps[a.mTag].mEdge].mX;
                EXPECT_EQ(d.mRegions[d.mSteps[a.mTag].mEdge], d.mRegions[abe]);
                EXPECT_EQ(a.mPre[0].mKey, Key::kRegion);
            }
        }
        return found;
    };
    s32 spotX = 0;
    s32 abeX = 0;
    ASSERT_TRUE(chants(false, 100, spotX, abeX)) << seen;
    // The cell nearest to Abe, not to the portal
    EXPECT_EQ(spotX, abeX);
    // Not for one off its portal's floor
    EXPECT_FALSE(chants(false, 85, spotX, abeX));
    // AE as before: the cell nearest to the portal
    ASSERT_TRUE(chants(true, 100, spotX, abeX)) << seen;
    EXPECT_GT(spotX, abeX);
}

TEST(BotAoSaves, AMudokonThatDiesFourTimesWithHimElsewhereIsLost)
{
    EXPECT_FALSE(::Bot::Bot::AoMudDeathIsFate(3));
    EXPECT_TRUE(::Bot::Bot::AoMudDeathIsFate(4));
}

// AO save_all, RuptureFarms' path 15: a claw on the portal's screen zaps the chant: the rescue wants it blown up first
TEST(BotAoSaves, ARescueUnderALiveClawWantsTheClawGoneFirst)
{
    // 1: every Rescue action has the fact, 0: none has, -1: no rescue action at all
    const auto wantsClawGone = [](bool isAe, bool clawGone, bool otherScreen) -> int
    {
        NavInput in;
        in.mIsAe = isAe;
        in.mSaves = true;
        in.mCamW = 640;
        in.mCamH = 240;
        in.mLines.push_back(Line(250, 200, 330, 200, 0));
        in.mLines.push_back(Line(520, 100, 615, 100, 0));
        NavGraph g;
        g.Build(in);
        World world;
        world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 1007, 538, 80, 562, 100));
        Entity portal = MakeEntity(EntityKind::eBirdPortal, 1011, 580, 80, 604, 100);
        portal.mRescuePortal = true;
        world.mEntities.push_back(portal);
        Entity claw = MakeEntity(EntityKind::eSecurityOrb, 1020, otherScreen ? 700 : 300, 20, otherScreen ? 724 : 324, 44);
        claw.mGone = clawGone;
        world.mEntities.push_back(claw);
        const s32 abe = g.NodeAt(262, 200, false);
        EXPECT_GE(abe, 0);
        const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
        const Goap::Fact blown{Key::Switch(World::HazardSwitch(1020)), 1};
        int with = 0;
        int without = 0;
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.find("Rescue Mudokon#1007") == 0)
            {
                (std::find(a.mPre.begin(), a.mPre.end(), blown) != a.mPre.end() ? with : without)++;
            }
        }
        return with + without == 0 ? -1 : (without == 0 ? 1 : (with == 0 ? 0 : 2));
    };
    EXPECT_EQ(wantsClawGone(false, false, false), 1);
    EXPECT_EQ(wantsClawGone(false, true, false), 0);
    EXPECT_EQ(wantsClawGone(false, false, true), 0);
    EXPECT_EQ(wantsClawGone(true, false, false), 0);
}

// AO save_all, Stock Yards' path 1: a Slig is lured off its screen under a claw only if it stays on that screen's side of its
// beat, and not from a ledge another Slig walks
static int CountLureActions(bool isAe, bool saves, s32 beatMin, s32 beatMax, bool otherOnLedge, bool otherGone)
{
    NavInput in;
    in.mIsAe = isAe;
    in.mSaves = saves;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(2600, 316, 3600, 316, 0));
    in.mLines.push_back(Line(3500, 220, 4600, 220, 0));
    NavGraph g;
    g.Build(in);
    World world;
    Entity slig = MakeEntity(EntityKind::eSlig, 3007, 3439, 296, 3463, 316);
    slig.mBeatMin = beatMin;
    slig.mBeatMax = beatMax;
    world.mEntities.push_back(slig);
    world.mEntities.push_back(MakeEntity(EntityKind::eSecurityOrb, 3020, 3388, 168, 3412, 192));
    if (otherOnLedge)
    {
        Entity other = MakeEntity(EntityKind::eSlig, 2006, 4470, 200, 4494, 220);
        other.mBeatMin = 3536;
        other.mBeatMax = 4538;
        other.mGone = otherGone;
        world.mEntities.push_back(other);
    }
    const s32 abe = g.NodeAt(3330, 316, false);
    EXPECT_GE(abe, 0);
    const Domain d = Domain::Build(g, world, abe, nullptr, false, saves);
    int lures = 0;
    for (const Goap::Action& a : d.mActions)
    {
        lures += a.mName.rfind("Lure Slig#", 0) == 0 ? 1 : 0;
    }
    return lures;
}

TEST(BotAoSaves, ASligWhoseBeatLeavesTheClawsScreenIsNotLured)
{
    EXPECT_GE(CountLureActions(false, true, 3100, 3582, false, false), 1);
    EXPECT_EQ(CountLureActions(false, true, 2630, 3582, false, false), 0);
    EXPECT_GE(CountLureActions(false, false, 2630, 3582, false, false), 1);
    EXPECT_EQ(CountLureActions(true, true, 3100, 3582, false, false), 0);
    EXPECT_EQ(CountLureActions(true, true, 2630, 3582, false, false), 0);
}

TEST(BotAoSaves, NoLureFromALedgeAnotherSligWalks)
{
    EXPECT_GE(CountLureActions(false, true, 3100, 3582, false, false), 1);
    EXPECT_EQ(CountLureActions(false, true, 3100, 3582, true, false), 0);
    EXPECT_GE(CountLureActions(false, false, 3100, 3582, true, false), 1);
    EXPECT_GE(CountLureActions(false, true, 3100, 3582, true, true), 1);
}

// AO save_all, Stock Yards' path 1, Secret Area B: a pair is not taken over from a cell level with the one that shoots, with
// no wall between
static std::vector<s32> TakeOverCellYs(bool saves, bool wall)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = saves;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(300, 400, 400, 400, 0));
    in.mLines.push_back(Line(480, 400, 615, 400, 0));
    in.mLines.push_back(Line(250, 300, 615, 300, 0));
    if (wall)
    {
        in.mLines.push_back(Line(440, 340, 440, 400, 1));
    }
    NavGraph g;
    g.Build(in);
    World world;
    Entity a = MakeEntity(EntityKind::eSlig, 8006, 500, 280, 524, 300);
    a.mBeatMin = 250;
    a.mBeatMax = 615;
    world.mEntities.push_back(a);
    Entity b = MakeEntity(EntityKind::eSlig, 8007, 560, 380, 584, 400);
    b.mBeatMin = 480;
    b.mBeatMax = 615;
    world.mEntities.push_back(b);
    world.mEntities.push_back(MakeEntity(EntityKind::eSecurityOrb, 8020, 300, 100, 324, 124));
    const s32 abe = g.NodeAt(310, 400, false);
    EXPECT_GE(abe, 0);
    const Domain d = Domain::Build(g, world, abe, nullptr, false, saves);
    std::vector<s32> ys;
    for (const Goap::Action& act : d.mActions)
    {
        const std::string prefix = "Take over Slig#8006 for Slig#8007 to shoot, then that one, from ";
        if (act.mName.rfind(prefix, 0) == 0)
        {
            ys.push_back(std::stoi(act.mName.substr(act.mName.rfind(',') + 1)));
        }
    }
    return ys;
}

TEST(BotAoSaves, APairIsNotTakenOverFromACellLevelWithTheOneThatShoots)
{
    const auto at400 = [](const std::vector<s32>& ys)
    {
        return std::count(ys.begin(), ys.end(), 400);
    };
    EXPECT_EQ(at400(TakeOverCellYs(true, false)), 0);
    EXPECT_GE(at400(TakeOverCellYs(false, false)), 1);
    EXPECT_GE(at400(TakeOverCellYs(true, true)), 1);
}

// AO save_all, RuptureFarms' path 15: what failed four times from one spot is not gone back to from another floor, nor
// under the name of the next cell, until something in the world changes
TEST(BotAoSaves, WhatFailsFourTimesFromOneSpotIsLeftUntilSomethingChanges)
{
    using B = ::Bot::Bot;
    EXPECT_EQ(Domain::FailKey("Rescue Mudokon#18001 via BirdPortal#18002 by a chant from 6709,1174"),
              Domain::FailKey("Rescue Mudokon#18001 via BirdPortal#18002 by a chant from 6684,1174"));
    EXPECT_EQ(Domain::FailKey("Use Lever#4000 sw3 on"), "Use Lever#4000 sw3 on");
    B::SpotFail f;
    B::NoteSpotFail(f, 6709, 1174, 7);
    B::NoteSpotFail(f, 6709, 1174, 7);
    B::NoteSpotFail(f, 6684, 1174, 7);
    EXPECT_FALSE(B::SpotBanned(f, 7));
    B::NoteSpotFail(f, 6684, 1174, 7);
    EXPECT_TRUE(B::SpotBanned(f, 7));
    EXPECT_FALSE(B::SpotBanned(f, 8));
    B::NoteSpotFail(f, 6684, 1174, 8);
    EXPECT_EQ(f.mCount, 1);
    B::SpotFail g;
    for (int i = 0; i < 4; i++)
    {
        B::NoteSpotFail(g, i * 500, 1174, 7);
    }
    EXPECT_FALSE(B::SpotBanned(g, 7));
}

TEST(BotAoSaves, ForgivingWhatFailedIsSpentAfterFourTimesAtOneSpotWithNothingChanged)
{
    using B = ::Bot::Bot;
    B::SpotFail f;
    for (s32 i = 0; i < B::kSpotFails; i++)
    {
        EXPECT_TRUE(B::ForgiveAgain(f, 6509, 314, 7));
    }
    EXPECT_FALSE(B::ForgiveAgain(f, 6509, 314, 7));
    EXPECT_FALSE(B::ForgiveAgain(f, 6484, 314, 7)); // (about the same spot)
    EXPECT_TRUE(B::ForgiveAgain(f, 6509, 314, 8));  // (a switch set, a thing gone: a new count)
    B::SpotFail g;
    for (s32 i = 0; i < 10; i++)
    {
        EXPECT_TRUE(B::ForgiveAgain(g, i * 500, 314, 7)); // (from somewhere else each time)
    }
}

// ---- Kept grenade flights and the switch zones over him ----

static void ExpectSameFlight(const ThrowArc::Flight& a, const ThrowArc::Flight& b)
{
    ASSERT_EQ(a.mPoints.size(), b.mPoints.size());
    for (std::size_t i = 0; i < a.mPoints.size(); i++)
    {
        EXPECT_EQ(a.mPoints[i].mX, b.mPoints[i].mX);
        EXPECT_EQ(a.mPoints[i].mY, b.mPoints[i].mY);
    }
    EXPECT_EQ(a.mHit, b.mHit);
    EXPECT_EQ(a.mSure, b.mSure);
    EXPECT_EQ(a.mUnder, b.mUnder);
}

TEST(BotThrowArc, AKeptGrenadeFlightIsTheOneWorkedOut)
{
    for (const bool ae : {true, false})
    {
        NavInput in = BoomRooms();
        in.mIsAe = ae;
        NavGraph nav;
        nav.Build(in);
        const ThrowArc::Box orb{451, 1099, 475, 1123};
        const ThrowArc::Box other{500, 1150, 530, 1180};
        const std::vector<ThrowArc::Box> none;
        const std::vector<ThrowArc::Box> one{orb};
        const std::vector<ThrowArc::Box> two{orb, other};
        const std::vector<ThrowArc::Box> swapped{other, orb};
        const std::vector<const std::vector<ThrowArc::Box>*> offs{nullptr, &none, &one, &two, &swapped};
        for (s32 pass = 0; pass < 2; pass++)
        {
            for (s32 x0 = 37; x0 <= 687; x0 += 25)
            {
                for (s32 dx = -2; dx <= 2; dx += 2)
                {
                    for (const bool left : {false, true})
                    {
                        for (s32 k = 0; k < 4; k++)
                        {
                            for (const s32 fuse : {static_cast<s32>(ThrowArc::kFuse), 40})
                            {
                                for (const std::vector<ThrowArc::Box>* off : offs)
                                {
                                    const bool half = (x0 / 25) % 2 == 0;
                                    const auto kind = static_cast<ThrowSpot::Kind>(k);
                                    const ThrowArc::Flight own = ThrowArc::Grenade(nav.Input(), x0 + dx, 1240, half, left, kind, fuse, off, ae);
                                    ExpectSameFlight(ThrowArc::Grenade(nav, x0 + dx, 1240, half, left, kind, fuse, off, ae), own);
                                    ExpectSameFlight(ThrowArc::Grenade(nav, x0 + dx, 1240, half, left, kind, fuse, off, ae), own);
                                }
                            }
                        }
                    }
                }
            }
            if (pass == 0)
            {
                nav.DropGrenades();
            }
        }
    }
}

static void ExpectSameGrenadeTargets(const std::vector<Domain::GrenadeTarget>& a, const std::vector<Domain::GrenadeTarget>& b)
{
    ASSERT_EQ(a.size(), b.size());
    for (std::size_t i = 0; i < a.size(); i++)
    {
        EXPECT_EQ(a[i].mSlig, b[i].mSlig);
        EXPECT_EQ(a[i].mFloorY, b[i].mFloorY);
        EXPECT_EQ(a[i].mX1, b[i].mX1);
        EXPECT_EQ(a[i].mX2, b[i].mX2);
        EXPECT_EQ(a[i].mLineX1, b[i].mLineX1);
        EXPECT_EQ(a[i].mLineX2, b[i].mLineX2);
        ASSERT_EQ(a[i].mShots.size(), b[i].mShots.size());
        for (std::size_t j = 0; j < a[i].mShots.size(); j++)
        {
            const Domain::GrenadeShot& s = a[i].mShots[j];
            const Domain::GrenadeShot& t = b[i].mShots[j];
            EXPECT_EQ(s.mX, t.mX);
            EXPECT_EQ(s.mY, t.mY);
            EXPECT_EQ(s.mFaceLeft, t.mFaceLeft);
            EXPECT_EQ(s.mKind, t.mKind);
            EXPECT_EQ(s.mLandX, t.mLandX);
            EXPECT_EQ(s.mHidden, t.mHidden);
            EXPECT_EQ(s.mOffScreen, t.mOffScreen);
        }
    }
}

static void ExpectSameOrbTargets(const std::vector<Domain::OrbTarget>& a, const std::vector<Domain::OrbTarget>& b)
{
    ASSERT_EQ(a.size(), b.size());
    for (std::size_t i = 0; i < a.size(); i++)
    {
        EXPECT_EQ(a[i].mOrb, b[i].mOrb);
        EXPECT_EQ(a[i].mBomb, b[i].mBomb);
        EXPECT_EQ(a[i].mBombX, b[i].mBombX);
        EXPECT_EQ(a[i].mBombY, b[i].mBombY);
        ASSERT_EQ(a[i].mShots.size(), b[i].mShots.size());
        for (std::size_t j = 0; j < a[i].mShots.size(); j++)
        {
            const Domain::OrbShot& s = a[i].mShots[j];
            const Domain::OrbShot& t = b[i].mShots[j];
            EXPECT_EQ(s.mX, t.mX);
            EXPECT_EQ(s.mY, t.mY);
            EXPECT_EQ(s.mFaceLeft, t.mFaceLeft);
            EXPECT_EQ(s.mKind, t.mKind);
            EXPECT_EQ(s.mHold, t.mHold);
            EXPECT_EQ(s.mAtX, t.mAtX);
            EXPECT_EQ(s.mAtY, t.mAtY);
            EXPECT_EQ(s.mHidden, t.mHidden);
        }
    }
}

TEST(BotGrenadeTargets, TheTargetsWithKeptFlightsAreTheSame)
{
    World orbGone = BoomRoomsWorld();
    orbGone.mEntities[4].mGone = true;
    World sligGone = BoomRoomsWorld();
    sligGone.mEntities[1].mGone = true;
    const std::vector<World> worlds{BoomRoomsWorld(), orbGone, sligGone};
    for (const bool ae : {true, false})
    {
        NavInput in = BoomRooms();
        in.mIsAe = ae;
        NavGraph nav;
        nav.Build(in);
        for (const World& world : worlds)
        {
            const std::vector<Domain::GrenadeTarget> own = Domain::GrenadeTargets(nav.Input(), world);
            ExpectSameGrenadeTargets(Domain::GrenadeTargets(nav.Input(), world, &nav), own);
            ExpectSameGrenadeTargets(Domain::GrenadeTargets(nav.Input(), world, &nav), own);
            const std::vector<Domain::OrbTarget> ownOrbs = Domain::OrbTargets(nav.Input(), world);
            ExpectSameOrbTargets(Domain::OrbTargets(nav.Input(), world, &nav), ownOrbs);
            ExpectSameOrbTargets(Domain::OrbTargets(nav.Input(), world, &nav), ownOrbs);
        }
    }
}

TEST(BotZoneCycled, NoZoneOverHimNoCycle)
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = true;
    in.mLines.push_back(Line(0, 100, 225, 100, 0));
    in.mLines.push_back(Line(250, 100, 400, 100, 0));
    in.mLines.push_back(Line(0, 200, 400, 200, 0));
    NavFeature trap = Feature(FeatureKind::eTrapDoor, 225, 100, 250, 120);
    trap.mSwitch = 22;
    trap.mStartClosed = true;
    in.mFeatures.push_back(trap);
    NavFeature zone = Feature(FeatureKind::eSwitchZone, 0, 20, 400, 212);
    zone.mSwitch = 22;
    zone.mA = 2;
    in.mFeatures.push_back(zone);
    NavFeature zone2 = Feature(FeatureKind::eSwitchZone, 100, 90, 150, 110);
    zone2.mSwitch = 9;
    zone2.mA = 2;
    in.mFeatures.push_back(zone2);
    NavFeature zone3 = Feature(FeatureKind::eSwitchZone, 100, 90, 150, 110);
    zone3.mSwitch = 30;
    zone3.mA = 1;
    in.mFeatures.push_back(zone3);
    NavGraph g;
    g.Build(in);
    bool any = false;
    for (s32 x = -20; x <= 430; x += 10)
    {
        for (s32 y = 0; y <= 260; y += 10)
        {
            const std::array<bool, 256> over = ::Bot::Bot::ZonesOver(in, x, y);
            for (s32 sw = 2; sw < 256; sw++)
            {
                if (Domain::ZoneCycled(g, sw, x, y))
                {
                    any = true;
                    EXPECT_TRUE(over[static_cast<std::size_t>(sw)]);
                }
            }
        }
    }
    EXPECT_TRUE(any);
}

// AO save_all, RuptureFarms' path 15: a Mudokon on a one-cell trap door has no cell of its own line to be told from
static NavInput TrapDoorFloor()
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(7408, 313, 7645, 313, 0));
    in.mLines.push_back(Line(7669, 313, 7808, 313, 0));
    NavFeature trap = Feature(FeatureKind::eTrapDoor, 7645, 313, 7669, 333);
    trap.mSwitch = 4;
    trap.mStartClosed = true;
    in.mFeatures.push_back(trap);
    return in;
}

TEST(BotAoSaves, AMudokonOnATrapDoorHasNoCellOfItsOwnLineBesideIt)
{
    NavGraph g;
    g.Build(TrapDoorFloor());
    const s32 on = g.NodeAt(7658, 313, false);
    const s32 beside = g.NodeAt(7633, 313, false);
    ASSERT_GE(on, 0);
    ASSERT_GE(beside, 0);
    EXPECT_GE(g.Nodes()[on].mTrapDoor, 0);
    EXPECT_NE(g.Nodes()[on].mLine, g.Nodes()[beside].mLine);
}

TEST(BotAoSaves, AMudokonOnATrapDoorIsToldFromTheFloorBesideIt)
{
    NavGraph g;
    g.Build(TrapDoorFloor());
    const s32 on = g.NodeAt(7658, 313, false);
    const s32 beside = g.NodeAt(7633, 313, false);
    ASSERT_GE(on, 0);
    ASSERT_GE(beside, 0);
    const s32 withAlt = GoToTask::TalkCamera(g, on, 1, 5, 0, g.Nodes()[beside].mLine);
    const s32 without = GoToTask::TalkCamera(g, on, 1, 5, 0, -1);
    EXPECT_GE(withAlt, 0);
    EXPECT_NE(withAlt, without);
}

// AO save_all, RuptureFarms' path 15: no trap door is opened under a Mudokon not yet saved
static int SwitchActionsWithoutTheMudokonSaved(bool isAe, bool saves, s32 mudX, int* total)
{
    NavInput in = TrapDoorFloor();
    in.mIsAe = isAe;
    in.mSaves = saves;
    NavGraph g;
    g.Build(in);
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 5004, mudX, 300, mudX + 24, 320));
    Entity lever = MakeEntity(EntityKind::eLever, 5002, 7548, 293, 7623, 313);
    lever.mSwitch = 4;
    world.mEntities.push_back(lever);
    Entity portal = MakeEntity(EntityKind::eBirdPortal, 5010, 7770, 293, 7794, 313);
    portal.mRescuePortal = true;
    world.mEntities.push_back(portal);
    const s32 abe = g.NodeAt(7433, 313, false);
    EXPECT_GE(abe, 0);
    const Domain d = Domain::Build(g, world, abe, nullptr, false, saves);
    const Goap::Fact saved{Key::Mud(5004), 1};
    int sets = 0;
    int without = 0;
    for (const Goap::Action& a : d.mActions)
    {
        const StepKind kind = d.mSteps[a.mTag].mKind;
        bool setsIt = false;
        for (const Goap::Fact& f : a.mEffects)
        {
            setsIt = setsIt || f.mKey == Key::Switch(4);
        }
        if (setsIt && kind != StepKind::eRescue && kind != StepKind::eCross)
        {
            sets++;
            without += std::find(a.mPre.begin(), a.mPre.end(), saved) == a.mPre.end() ? 1 : 0;
        }
    }
    *total = sets;
    return without;
}

TEST(BotAoSaves, NoTrapDoorIsOpenedUnderAMudokonNotYetSaved)
{
    int sets = 0;
    EXPECT_EQ(SwitchActionsWithoutTheMudokonSaved(false, true, 7646, &sets), 0);
    EXPECT_GT(sets, 0);
    EXPECT_GT(SwitchActionsWithoutTheMudokonSaved(false, true, 7700, &sets), 0);
    EXPECT_GT(SwitchActionsWithoutTheMudokonSaved(true, true, 7646, &sets), 0);
    EXPECT_GT(SwitchActionsWithoutTheMudokonSaved(false, false, 7646, &sets), 0);
}

// AO save_all, RuptureFarms' path 15: a rescue whose way goes by a Slig that can be killed wants it dead first
struct SligOfItsWay
{
    int dead = 0;
    int plain = 0;
    s32 plainCost = 0;
    bool deadHasFact = false;
    bool takeOver = false;
};

static SligOfItsWay RescueBySligOfItsWay(bool isAe, bool saves, bool ledge, bool gone, s32 shift)
{
    NavInput in;
    in.mIsAe = isAe;
    in.mSaves = saves;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(260, 316, 640, 316, 0));
    if (ledge)
    {
        in.mLines.push_back(Line(300, 216, 400, 216, 0));
    }
    NavGraph g;
    g.Build(in);
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 1007, 300, 296, 324, 316));
    Entity portal = MakeEntity(EntityKind::eBirdPortal, 1011, 600, 296, 624, 316);
    portal.mRescuePortal = true;
    world.mEntities.push_back(portal);
    Entity slig = MakeEntity(EntityKind::eSlig, 1020, 480 + shift, 296, 504 + shift, 316);
    slig.mState = 1;
    slig.mBeatMin = 470 + shift;
    slig.mBeatMax = 520 + shift;
    slig.mGone = gone;
    world.mEntities.push_back(slig);
    const s32 abe = ledge ? g.NodeAt(350, 216, false) : g.NodeAt(262, 316, false);
    EXPECT_GE(abe, 0);
    const Domain d = Domain::Build(g, world, abe, nullptr, false, saves);
    SligOfItsWay r;
    for (const Goap::Action& a : d.mActions)
    {
        r.takeOver = r.takeOver || a.mName.rfind("Take over Slig#1020", 0) == 0;
        if (a.mName.rfind("Rescue Mudokon#1007", 0) != 0)
        {
            continue;
        }
        if (a.mName.find(" dead first") != std::string::npos)
        {
            r.dead++;
            r.deadHasFact = std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Mud(1020), 2}) != a.mPre.end();
        }
        else
        {
            r.plain++;
            r.plainCost = a.mCost;
        }
    }
    return r;
}

TEST(BotAoSaves, ARescueByASligOfItsWayWantsItDeadFirst)
{
    const SligOfItsWay gone = RescueBySligOfItsWay(false, true, true, true, 0);
    EXPECT_EQ(gone.dead, 0);
    ASSERT_GE(gone.plain, 1);
    const SligOfItsWay with = RescueBySligOfItsWay(false, true, true, false, 0);
    EXPECT_TRUE(with.takeOver);
    EXPECT_GE(with.dead, 1);
    EXPECT_TRUE(with.deadHasFact);
    EXPECT_GE(with.plain, 1);
    EXPECT_EQ(with.plainCost, gone.plainCost + 3000);
    // not a Slig of another screen
    EXPECT_EQ(RescueBySligOfItsWay(false, true, true, false, 1024).dead, 0);
    // not AE, not when not saving
    EXPECT_EQ(RescueBySligOfItsWay(true, true, true, false, 0).dead, 0);
    EXPECT_EQ(RescueBySligOfItsWay(false, false, true, false, 0).dead, 0);
}

TEST(BotAoSaves, ARescueByASligNothingKillsStaysAsItWas)
{
    const SligOfItsWay without = RescueBySligOfItsWay(false, true, false, false, 0);
    const SligOfItsWay gone = RescueBySligOfItsWay(false, true, false, true, 0);
    EXPECT_FALSE(without.takeOver);
    EXPECT_EQ(without.dead, 0);
    EXPECT_EQ(without.plainCost, gone.plainCost);
}

// AO save_all, RuptureFarms' path 18: a Slig that chases is lured under what a lever drops
struct LureOptions
{
    bool isAe = false;
    bool saves = true;
    s32 chase = 1;
    s32 wait = 30;
    s32 state = 0;
    bool zone = true;
    s32 leverX = 7497;
    bool dropGone = false;
    bool switchOn = false;
    s32 beatMin = 8545;
    bool rescue = false;
};

static Domain BuildLureDomain(const LureOptions& o)
{
    NavInput in;
    in.mIsAe = o.isAe;
    in.mSaves = o.saves;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(7408, 314, 8832, 314, 0));
    if (o.zone)
    {
        in.mFeatures.push_back(Feature(FeatureKind::eInvisibleZone, 7424, 206, 7546, 331));
    }
    NavGraph g;
    g.Build(in);
    World world;
    Entity slig = MakeEntity(EntityKind::eSlig, 7000, 8570, 294, 8594, 314);
    slig.mBeatMin = o.beatMin;
    slig.mBeatMax = 8593;
    slig.mInputs[1] = o.chase;
    slig.mInputs[3] = o.wait;
    slig.mState = o.state;
    world.mEntities.push_back(slig);
    Entity dropper = MakeEntity(EntityKind::eDropper, 6000, 7719, 96, 7743, 120);
    dropper.mSwitch = 40;
    dropper.mGone = o.dropGone;
    world.mEntities.push_back(dropper);
    Entity lever = MakeEntity(EntityKind::eLever, 6001, o.leverX, 314, o.leverX + 76, 338);
    lever.mSwitch = 40;
    world.mEntities.push_back(lever);
    if (o.switchOn)
    {
        world.mSwitches[40] = 1;
    }
    if (o.rescue)
    {
        world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 7017, 8619, 294, 8643, 314));
        Entity portal = MakeEntity(EntityKind::eBirdPortal, 7019, 8770, 294, 8794, 314);
        portal.mRescuePortal = true;
        world.mEntities.push_back(portal);
    }
    const s32 abe = g.NodeAt(7608, 314, false);
    EXPECT_GE(abe, 0);
    return Domain::Build(g, world, abe, nullptr, false, o.saves);
}

static int CountLuresUnder(const Domain& d, const NavGraph* g = nullptr)
{
    (void)g;
    int n = 0;
    for (const Goap::Action& a : d.mActions)
    {
        n += a.mName.rfind("Lure Slig#7000 under Dropper#6000", 0) == 0 ? 1 : 0;
    }
    return n;
}

TEST(BotAoSaves, ASligThatChasesIsLuredUnderWhatALeverDrops)
{
    const Domain d = BuildLureDomain(LureOptions());
    ASSERT_EQ(CountLuresUnder(d), 1);
    for (const Goap::Action& a : d.mActions)
    {
        if (a.mName.rfind("Lure Slig#7000 under Dropper#6000", 0) == 0)
        {
            const DomainStep& step = d.mSteps[a.mTag];
            EXPECT_EQ(step.mKind, StepKind::eLureSlig);
            EXPECT_EQ(step.mLever2, 6002u);
            EXPECT_NE(std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Mud(7000), 2}), a.mEffects.end());
            ASSERT_GE(step.mTarget, 1u);
        }
    }
    LureOptions o;
    o.chase = 0;
    EXPECT_EQ(CountLuresUnder(BuildLureDomain(o)), 0);
    o = LureOptions();
    o.wait = 0;
    EXPECT_EQ(CountLuresUnder(BuildLureDomain(o)), 0);
    o = LureOptions();
    o.state = 1;
    EXPECT_EQ(CountLuresUnder(BuildLureDomain(o)), 0);
    o = LureOptions();
    o.zone = false;
    EXPECT_EQ(CountLuresUnder(BuildLureDomain(o)), 0);
    o = LureOptions();
    o.leverX = 7797;
    EXPECT_EQ(CountLuresUnder(BuildLureDomain(o)), 0);
    o = LureOptions();
    o.dropGone = true;
    EXPECT_EQ(CountLuresUnder(BuildLureDomain(o)), 0);
    o = LureOptions();
    o.switchOn = true;
    EXPECT_EQ(CountLuresUnder(BuildLureDomain(o)), 0);
    o = LureOptions();
    o.isAe = true;
    EXPECT_EQ(CountLuresUnder(BuildLureDomain(o)), 0);
    o = LureOptions();
    o.saves = false;
    EXPECT_EQ(CountLuresUnder(BuildLureDomain(o)), 0);
}

TEST(BotAoSaves, ASligWhoseBeatGoesUnderTheThingIsNotLuredThere)
{
    LureOptions o;
    o.beatMin = 7700;
    EXPECT_EQ(CountLuresUnder(BuildLureDomain(o)), 0);
}

TEST(BotAoSaves, ALuredSligIsDeadBeforeTheRescuesItsWayGoesBy)
{
    LureOptions o;
    o.rescue = true;
    const Domain d = BuildLureDomain(o);
    int dead = 0;
    for (const Goap::Action& a : d.mActions)
    {
        if (a.mName.rfind("Rescue Mudokon#7017", 0) == 0 && a.mName.find(" dead first") != std::string::npos)
        {
            dead++;
            EXPECT_NE(std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Mud(7000), 2}), a.mPre.end());
        }
    }
    EXPECT_GE(dead, 1);
}

// AO save_all, RuptureFarms' path 15: a lever and the way through the self-closing trap door it opens are one hurried step
static void CountTimedDoor(bool isAe, bool saves, int* joined, int* plain)
{
    NavInput in;
    in.mIsAe = isAe;
    in.mSaves = saves;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(8432, 316, 8632, 316, 0));
    in.mLines.push_back(Line(8682, 316, 8832, 316, 0));
    in.mLines.push_back(Line(8600, 794, 8700, 794, 0));
    NavFeature trap = Feature(FeatureKind::eTrapDoor, 8646, 316, 8670, 336);
    trap.mSwitch = 5;
    trap.mStartClosed = true;
    trap.mB = 20;
    in.mFeatures.push_back(trap);
    NavGraph g;
    g.Build(in);
    World world;
    Entity ring = MakeEntity(EntityKind::ePullRing, 6000, 8522, 296, 8546, 316);
    ring.mSwitch = 5;
    world.mEntities.push_back(ring);
    const s32 abe = g.NodeAt(8445, 316, false);
    EXPECT_GE(abe, 0);
    const Domain d = Domain::Build(g, world, abe, nullptr, false, saves);
    *joined = 0;
    *plain = 0;
    for (const Goap::Action& a : d.mActions)
    {
        *joined += a.mName.find(" and at once Cross fall") != std::string::npos && d.mSteps[a.mTag].mKind == StepKind::eTimedDoor ? 1 : 0;
        *plain += a.mName.rfind("Cross fall", 0) == 0 ? 1 : 0;
    }
}

TEST(BotAoSaves, ALeverAndItsSelfClosingTrapDoorAreOneStepInAo)
{
    int joined = 0;
    int plain = 0;
    CountTimedDoor(false, true, &joined, &plain);
    EXPECT_GE(joined, 1);
    EXPECT_GE(plain, 1);
    CountTimedDoor(true, true, &joined, &plain);
    EXPECT_GE(joined, 1);
    EXPECT_EQ(plain, 0);
    CountTimedDoor(false, false, &joined, &plain);
    EXPECT_EQ(joined, 0);
}

TEST(BotFlierSpawner, ASpawnerOffAfterALossIsWaitedForAsLongWithNoFlyingSligAboutAsWithAnother)
{
    // saving them: none about 400, as with another about that is the only one it waits on; not saving: none about 90
    ASSERT_EQ(::Bot::FlierBombTask::SpawnerOffWait(true, false, false), 400);
    ASSERT_EQ(::Bot::FlierBombTask::SpawnerOffWait(false, false, false), 90);
    ASSERT_EQ(::Bot::FlierBombTask::SpawnerOffWait(true, true, true), 400);
    ASSERT_EQ(::Bot::FlierBombTask::SpawnerOffWait(true, true, false), -1);
    ASSERT_EQ(::Bot::FlierBombTask::SpawnerOffWait(false, true, false), -1);
}

TEST(BotFlierSpawner, TheFoeFireRulesAreForALeverErrandOnly)
{
    ASSERT_TRUE(::Bot::FlierBombTask::FireRulesApply(true, false));
    ASSERT_FALSE(::Bot::FlierBombTask::FireRulesApply(false, true));
    ASSERT_FALSE(::Bot::FlierBombTask::FireRulesApply(false, false));
    ASSERT_FALSE(::Bot::FlierBombTask::FireRulesApply(true, true));
}

TEST(BotFlierSpawner, AFlyingSligIsKeptOnlyForThePlansVeryNextStep)
{
    const std::vector<std::string> far = {"Open SligLock#9002 sw181 with the flying Slig of FlierSpawner#9001", "Cross walk 1237,980->1262,980",
                                          "Bomb Sligs #4006 with the flying Slig of FlierSpawner#9001 from 1137,980"};
    ASSERT_FALSE(::Bot::Bot::PlanNextNames(far, "FlierSpawner#9001 "));
    const std::vector<std::string> next = {"Have the flying Slig of FlierSpawner#11006 pull Lever#7001 sw23 on",
                                           "Have the flying Slig of FlierSpawner#11006 throw at the Slogs at 1059,719"};
    ASSERT_TRUE(::Bot::Bot::PlanNextNames(next, "FlierSpawner#11006 "));
    ASSERT_FALSE(::Bot::Bot::PlanNextNames(next, "FlierSpawner#9007 "));
    ASSERT_FALSE(::Bot::Bot::PlanNextNames({"Cross walk"}, "FlierSpawner#11006 "));
}

TEST(BotFlierSpawner, AFlyingSligStillHeldWithNoStepLeftForItIsBurstBeforeHisOwnSteps)
{
    const std::vector<std::string> own = {"Cross walk 1237,980->1262,980", "Exit 1012,620"};
    ASSERT_TRUE(::Bot::Bot::FlierLeftOver(true, "go to", own));
    ASSERT_FALSE(::Bot::Bot::FlierLeftOver(false, "go to", own));
    ASSERT_FALSE(::Bot::Bot::FlierLeftOver(true, "Open SligLock#9002 with the flying Slig of #9001", own));
    const std::vector<std::string> later = {"Cross walk 1237,980->1262,980", "Bomb Sligs #4006 with the flying Slig of FlierSpawner#9001"};
    ASSERT_FALSE(::Bot::Bot::FlierLeftOver(true, "go to", later));
}

TEST(BotKillAll, ABlindMudokonIsKilledWhereItStandsBeforeAnyChantForIt)
{
    ASSERT_TRUE(::Bot::RescueTask::KillBeforeChant(true, 0, true, true, false));
    ASSERT_FALSE(::Bot::RescueTask::KillBeforeChant(false, 0, true, true, false));
    ASSERT_FALSE(::Bot::RescueTask::KillBeforeChant(true, 2, true, true, false));
    ASSERT_FALSE(::Bot::RescueTask::KillBeforeChant(true, 0, false, true, false));
    ASSERT_FALSE(::Bot::RescueTask::KillBeforeChant(true, 0, true, false, false));
    ASSERT_FALSE(::Bot::RescueTask::KillBeforeChant(true, 0, true, true, true));
}

TEST(BotKillAll, AKillWaitsWhileASadHandStillWantedOnItsScreenWouldHearTheDeath)
{
    ASSERT_TRUE(::Bot::Bot::KillWaitsForHand(true, false, true, true, 15, 15));
    ASSERT_FALSE(::Bot::Bot::KillWaitsForHand(false, false, true, true, 15, 15));
    ASSERT_FALSE(::Bot::Bot::KillWaitsForHand(true, true, true, true, 15, 15));
    ASSERT_FALSE(::Bot::Bot::KillWaitsForHand(true, false, false, true, 15, 15));
    ASSERT_FALSE(::Bot::Bot::KillWaitsForHand(true, false, true, false, 15, 15));
    ASSERT_FALSE(::Bot::Bot::KillWaitsForHand(true, false, true, true, 15, 14));
    ASSERT_FALSE(::Bot::Bot::KillWaitsForHand(true, false, true, true, -1, -1));
}

TEST(BotKillAll, AHandOfTheWheelsIsWantedAsItIsUntilTheirSwitchIsOn)
{
    const u32 here = Key::kRegion;
    std::vector<Goap::Action> actions;
    actions.push_back({"Work together", {{here, 1}, {Key::Mud(1), 0}, {Key::Mud(2), 0}}, {{Key::Switch(165), 1}}, 100});
    for (u32 id = 1; id <= 3; id++)
    {
        actions.push_back({"Kill " + std::to_string(id), {{here, 1}, {Key::Mud(id), 0}}, {{Key::Mud(id), 2}}, 50});
    }
    Goap::State start;
    start.Set(here, 1);
    EXPECT_TRUE(Domain::WantedAsItIs(start, {Key::Mud(1), 2}, actions, true));
    EXPECT_TRUE(Domain::WantedAsItIs(start, {Key::Mud(2), 2}, actions, true));
    EXPECT_FALSE(Domain::WantedAsItIs(start, {Key::Mud(3), 2}, actions, true));
    start.Set(Key::Switch(165), 1);
    actions.erase(actions.begin());
    for (u32 id = 1; id <= 3; id++)
    {
        EXPECT_FALSE(Domain::WantedAsItIs(start, {Key::Mud(id), 2}, actions, true));
    }
}

TEST(BotFlierFlight, AGrenadeIsThrownFromWhereverItComesDownByItsTargetNotOnlyFromTheSpotSteeredTo)
{
    // The bomb parked at 1673,459, thrown at from 1565,416: from the rest 11 right of that spot it comes down within 20,20
    ASSERT_TRUE(::Bot::FlierFlight::GrenadeComesDownBy(1576, 419, false, 18, 1673, 459, 20, 20));
    // and from 60 further right it does not
    ASSERT_FALSE(::Bot::FlierFlight::GrenadeComesDownBy(1636, 419, false, 18, 1673, 459, 20, 20));
}

TEST(BotFlierCover, AHopFromCoverToCoverThatLostTheFlyingSligIsNotFlownAgainButTheOtherWayIs)
{
    const std::vector< ::Bot::FlierLostHop> lost{{1621, 1431, 1772, 1437}};
    ASSERT_TRUE(::Bot::Bot::HopWasLost(lost, 1621, 1431, 1772, 1437));
    ASSERT_TRUE(::Bot::Bot::HopWasLost(lost, 1640, 1440, 1760, 1430));
    ASSERT_FALSE(::Bot::Bot::HopWasLost(lost, 1772, 1437, 1621, 1431));
    ASSERT_FALSE(::Bot::Bot::HopWasLost(lost, 1621, 1431, 1900, 1437));
    ASSERT_FALSE(::Bot::Bot::HopWasLost({}, 1621, 1431, 1772, 1437));
}

TEST(BotFlierFlight, AGrenadeThatPassesThroughAnOrbIsThrownAtItFromBesideNotFromUnderIt)
{
    // The orb at 1091,1040: from 91 left of it and 40 over it, facing it, a grenade passes through it
    ASSERT_TRUE(::Bot::FlierFlight::GrenadeMeets(1000, 1000, false, 25, 1091, 1040, 8));
    // facing away from it it does not
    ASSERT_FALSE(::Bot::FlierFlight::GrenadeMeets(1000, 1000, true, 25, 1091, 1040, 8));
    // nor from 30 straight under it
    ASSERT_FALSE(::Bot::FlierFlight::GrenadeMeets(1091, 1070, false, 25, 1091, 1040, 8));
    ASSERT_FALSE(::Bot::FlierFlight::GrenadeMeets(1091, 1070, true, 25, 1091, 1040, 8));
}

TEST(BotReflex, AWiredMudokonInTheNextCellWithNoEdgeToItIsNotGoneFor)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 100, 100, 0));
    in.mLines.push_back(Line(200, 100, 300, 100, 0));
    NavGraph g;
    g.Build(in);
    const s32 cell = NavGraph::GridStep(false);
    const s32 a = g.NodeAt(12, 100, false);
    ASSERT_GE(a, 0);
    const NavGraph::EdgeCost none = nullptr;
    // Joined by the walk: the Mudokon one cell along is in reach
    EXPECT_TRUE(::Bot::Bot::WiredInReach(g, a, 12 + cell, 100, false, none));
    // Joined by no edge (a cell of the same floor with the walk between cut): its own cell is the one that counts
    const NavGraph::EdgeCost cut = [&](const NavEdge& e)
    {
        const NavNode& from = g.Nodes()[e.mFrom];
        const NavNode& to = g.Nodes()[e.mTo];
        return (from.mX <= 12) != (to.mX <= 12) ? -1 : e.mCost;
    };
    EXPECT_FALSE(::Bot::Bot::WiredInReach(g, a, 12 + cell, 100, false, cut));
    EXPECT_FALSE(::Bot::Bot::WiredInReach(g, a, 12 + 2 * cell, 100, false, cut));
}

TEST(BotTries, NothingToDoWithNoTaskAndNoPlanIsStuckAtOnceNotTriedAtOtherTimings)
{
    EXPECT_FALSE(::Bot::Bot::TryLadderHelps(true, false, "no_plan: Leave the path"));
    EXPECT_TRUE(::Bot::Bot::TryLadderHelps(true, true, "no_plan: Leave the path"));
    EXPECT_TRUE(::Bot::Bot::TryLadderHelps(true, false, "something else"));
    EXPECT_TRUE(::Bot::Bot::TryLadderHelps(false, false, "no_plan: Leave the path"));
}

TEST(BotTries, AnActionThatFailedTwiceTheSameWayFromTheSameCellIsStuckNotPlannedAgain)
{
    EXPECT_FALSE(::Bot::Bot::SameFailureAgain(0));
    EXPECT_FALSE(::Bot::Bot::SameFailureAgain(1));
    EXPECT_TRUE(::Bot::Bot::SameFailureAgain(2));
    EXPECT_TRUE(::Bot::Bot::SameFailureAgain(3));
}

TEST(BotFlierCover, WithItsHopsCutTheFlyingSligWaitsInCoverRatherThanFlyOnInTheOpen)
{
    // Hops cut and saving them: it waits in cover, and leaves after the 3000 frames, or at once with the margin of a lost hop
    EXPECT_FALSE(::Bot::FlierBombTask::LeavesCoverWithNoPlan(true, true, 0));
    EXPECT_FALSE(::Bot::FlierBombTask::LeavesCoverWithNoPlan(true, true, 2999));
    EXPECT_TRUE(::Bot::FlierBombTask::LeavesCoverWithNoPlan(true, true, 3000));
    EXPECT_TRUE(::Bot::FlierBombTask::LeavesCoverWithNoPlan(true, true, 0, true));
    // No hop cut, or not saving them: as it was
    EXPECT_TRUE(::Bot::FlierBombTask::LeavesCoverWithNoPlan(true, false, 0));
    EXPECT_TRUE(::Bot::FlierBombTask::LeavesCoverWithNoPlan(false, true, 0));
}

TEST(BotFlierCover, TheWaitInCoverWithHopsCutIsWaitedOnceNotBegunAgainWhenItEnds)
{
    s32 held = 0;
    s32 waited = 0;
    for (s32 i = 0; i < 4000; i++)
    {
        const bool waits = ::Bot::FlierBombTask::NoPlanWaitStep(true, true, held);
        if (i < 3000)
        {
            EXPECT_TRUE(waits) << i;
        }
        else
        {
            EXPECT_FALSE(waits) << i;
        }
        waited += waits ? 1 : 0;
    }
    EXPECT_EQ(3000, waited);
    held = 0;
    EXPECT_FALSE(::Bot::FlierBombTask::NoPlanWaitStep(true, false, held));
    EXPECT_EQ(0, held);
    EXPECT_FALSE(::Bot::FlierBombTask::NoPlanWaitStep(false, true, held));
    EXPECT_EQ(0, held);
}

TEST(BotFlierFlight, ThePlaceAGrenadeIsThrownAtAnOrbFromFacesTheOrb)
{
    for (s32 first : {-1, 1})
    {
        s32 x = 0;
        s32 y = 0;
        bool left = false;
        ASSERT_TRUE(::Bot::FlierFlight::OrbThrowPlace(1275, 1360, first, [](s32, s32) { return true; }, x, y, left));
        EXPECT_EQ(x > 1275, left);
        EXPECT_TRUE(::Bot::FlierFlight::GrenadeMeets(x, y, left, 25, 1275, 1360, 8));
        EXPECT_FALSE(::Bot::FlierFlight::OrbThrowPlace(1275, 1360, first, [](s32, s32) { return false; }, x, y, left));
    }
}

// ---- aosa h8: the Stock Yards' low shadow, Rupture Farms' path 16 and 15 ----

namespace Bot {
// Sets a bot up by hand, with no game behind it, to drive one task a step at a time
struct BotTestAccess
{
    static void Set(::Bot::Bot& bot, const NavInput& in, bool saves, s32 x, s32 y)
    {
        bot.mIsAe = in.mIsAe;
        bot.mProfile.mEnding = saves ? Ending::eSaveAll : Ending::eAny;
        PathKnowledge know;
        know.mNav.Build(in);
        const auto it = bot.mKnowledge.emplace(std::make_pair(0, 0), std::move(know)).first;
        bot.mKnow = &it->second;
        Put(bot, x, y);
    }
    static void Put(::Bot::Bot& bot, s32 x, s32 y)
    {
        AbeState& abe = bot.mAbe;
        abe.mValid = true;
        abe.mX = x;
        abe.mY = y;
        abe.mMove = Move::eIdle;
        abe.mOnGround = true;
        abe.mTransition = false;
        abe.mFrame += 2;
    }
    static World& TheWorld(::Bot::Bot& bot)
    {
        return bot.mWorld;
    }
    static BombCycle& Bombs(::Bot::Bot& bot)
    {
        return bot.mBombCycle;
    }
    static bool MineNearSave(const ::Bot::Bot& bot)
    {
        return bot.MineNearSave();
    }
    static void FaceLeft(::Bot::Bot& bot, bool left)
    {
        bot.mAbe.mFacingLeft = left;
    }
    static s32 LegEnd(const BeatWayTask& task)
    {
        return task.mLegEnd;
    }
    static bool Resting(const BeatWayTask& task)
    {
        return task.mLowRest;
    }
    static void BanWayIn(::Bot::Bot& bot, const std::string& why, s32 rewinds)
    {
        bot.mStuckRewinds[bot.mAbe.mLevel * 1000 + bot.mAbe.mPath] = rewinds;
        bot.BanTheWayIn(why);
    }
    static bool MineBlockThenForgive(::Bot::Bot& bot, s32 edge, u32 bomb, bool* blockedAfter)
    {
        bot.mKnow->mMineBlocked[edge] = {bomb};
        const bool forgiven = bot.ForgiveMineBlocks();
        *blockedAfter = bot.mKnow->mMineBlocked.count(edge) != 0;
        return forgiven;
    }
    static bool Banned(const ::Bot::Bot& bot, s32 edge)
    {
        return bot.mKnow && bot.mKnow->mBannedEdges.count(edge) != 0;
    }
    static s32 LastOneWay(const ::Bot::Bot& bot)
    {
        return bot.mLastOneWay.second;
    }
    static void SetSligs(::Bot::Bot& bot, const std::vector<SligAt>& sligs)
    {
        bot.mWorld.mSligs = sligs;
    }
    static s32 PutStuckCountsBack(::Bot::Bot& bot, s32 killed, s32 rescued, s32 lastKilled)
    {
        ::Bot::Bot::Saved saved;
        saved.mKilled = killed;
        saved.mRescued = rescued;
        bot.mLastKilled = lastKilled;
        bot.PutStuckCountsBack(saved);
        return bot.mLastKilled;
    }
    static void GiveUpUnsavedAndPutBack(::Bot::Bot& bot, s32 key)
    {
        bot.GiveUpUnsaved(key);
        ::Bot::Bot::Saved saved;
        bot.PutMemoryBack(saved);
    }
    static void NoteStuckOpeners(::Bot::Bot& bot, s32 key, const Domain& domain)
    {
        ::Bot::Bot::NoteStuckOpeners(bot.mStuckOpeners[key], domain);
    }
    static std::set<std::pair<u32, s32>> StuckOpeners(::Bot::Bot& bot, s32 key)
    {
        return bot.mStuckOpeners[key];
    }
    static void StuckGoalsAgain(::Bot::Bot& bot, const Domain& domain)
    {
        bot.StuckGoalsAgain(domain);
    }
    static bool GivenUp(const ::Bot::Bot& bot, s32 key, u32 id)
    {
        return bot.mGoalsGivenUp.count({key, "Save Mudokon#" + std::to_string(id)}) != 0;
    }
    static Goap::Plan PlanWithWayOut(const Goap::State& start, const std::vector<Goap::Fact>& facts, const std::vector<Goap::Action>& actions, bool outAfterGoal = true)
    {
        return ::Bot::Bot::PlanWithWayOut(start, facts, actions, outAfterGoal);
    }
    static bool RuleOut(::Bot::Bot& bot, const std::string& action, bool withTask, bool withSave)
    {
        if (withTask && !bot.mTask)
        {
            bot.mTask = std::make_unique<PickUpTask>(0);
        }
        if (withSave && bot.mCheckpoints.empty())
        {
            bot.mCheckpoints.emplace_back();
        }
        bot.mTaskAction = action;
        return bot.RuleOutTheDeadlyAction();
    }
    static bool RuledOut(const ::Bot::Bot& bot, const std::string& action)
    {
        return bot.mRuledOut.count({bot.mAbe.mLevel * 1000 + bot.mAbe.mPath, action}) != 0;
    }
    static s32 FailedCount(const ::Bot::Bot& bot, const std::string& action)
    {
        const auto it = bot.mFailedActions.find(action);
        return it == bot.mFailedActions.end() ? 0 : it->second;
    }
    static Goap::Plan PlanSparing(const Goap::State& start, const std::vector<Goap::Fact>& facts, const std::vector<Goap::Action>& actions, const Goap::Plan& plan,
                                  const std::vector<std::vector<Goap::Fact>>& others, const std::set<u32>& sligKeys)
    {
        return ::Bot::Bot::PlanSparingWantedSligs(start, facts, actions, plan, others, sligKeys, nullptr);
    }
    static s32 PathEntryLimit(bool ae, bool saves)
    {
        return ::Bot::Bot::PathEntryLimit(ae, saves);
    }
    static bool GoalsPingPong(const std::vector<::Bot::GoalStart>& starts)
    {
        return ::Bot::Bot::GoalsPingPong(starts);
    }
    static std::string GoalToHold(const std::string& other, const std::string& current)
    {
        return ::Bot::Bot::GoalToHold(other, current);
    }
    // (two things left in path 12005, one in 12013: how many go with path 12005, and how many are left after)
    static std::pair<s32, std::size_t> ForgetSpotFails()
    {
        std::map<std::pair<s32, std::string>, ::Bot::Bot::SpotFail> fails;
        fails[{12005, "Cross runjump 415,693->565,694"}].mCount = 4;
        fails[{12005, "Burst a grenade by the moving bomb #1006 from 287,693"}].mCount = 4;
        fails[{12013, "Rescue Mudokon#7002 via BirdPortal#7001"}].mCount = 4;
        const s32 gone = ::Bot::Bot::ForgetSpotFailsOf(fails, 12005);
        return {gone, fails.size()};
    }
    static bool FleeTurnsGiveUp(bool ae, const std::string& action, s32 turns, s32 failed)
    {
        return ::Bot::Bot::FleeTurnsGiveUp(ae, action, turns, failed);
    }
    static std::string TimedPullMissed(const std::string& task, const std::string& why)
    {
        return ::Bot::Bot::TimedPullMissed(task, why);
    }
    static bool TimedPullOf(const std::string& action, const std::string& thing)
    {
        return ::Bot::Bot::TimedPullOf(action, thing);
    }
    static std::string TimedPullThing(const std::string& task)
    {
        return ::Bot::Bot::TimedPullThing(task);
    }
    static bool TimedThroughDeadEnd(bool ae, bool saves, s32 key, const std::tuple<s32, std::string, s32>& through, s32 abeY, const std::string& why)
    {
        return ::Bot::Bot::TimedThroughDeadEnd(ae, saves, key, through, abeY, why);
    }
    static bool KeepsPathsBeenOverABlankSave(bool saves, bool hasMemory)
    {
        return ::Bot::Bot::KeepsPathsBeenOverABlankSave(saves, hasMemory);
    }
    static bool ReentryForgivesMineBlocks(bool ae, bool saves, s32 times)
    {
        return ::Bot::Bot::ReentryForgivesMineBlocks(ae, saves, times);
    }
    static bool MovingBombsFirstFor(bool ae, const std::string& goal)
    {
        return ::Bot::Bot::MovingBombsFirstFor(ae, goal);
    }
    static bool GivenByAnother(const std::vector<Goap::Action>& actions, const Goap::Action& a)
    {
        return ::Bot::Bot::GivenByAnother(actions, a);
    }
    static bool SaveGoalSkipped(const ::Bot::Bot& bot, const Entity& e)
    {
        return bot.SaveGoalSkipped(e);
    }
    static void GiveUpGoal(::Bot::Bot& bot, u32 id)
    {
        bot.mGoalsGivenUp.insert({bot.mAbe.mLevel * 1000 + bot.mAbe.mPath, "Save Mudokon#" + std::to_string(id)});
    }
    static u64 PathEntrySeen(const ::Bot::Bot& bot)
    {
        return bot.PathEntrySeen();
    }
    static std::string CantBeHadDiag(::Bot::Bot& bot, const std::string& goal)
    {
        const Domain domain;
        bot.CantBeHadDiag(goal, {}, domain);
        bot.CantBeHadDiag(goal, {}, domain);
        return bot.LogText();
    }
    static bool TripOnTheWay(const LevelGraph& level, s32 path, s32 entryPath)
    {
        return ::Bot::Bot::TripOnTheWay(level, path, entryPath);
    }
    static void NoteSligTurn(s32& bits, SligAt& slig)
    {
        ::Bot::Bot::NoteSligTurn(bits, slig);
    }
    static void NoteSligTurned(::Bot::Bot& bot, s32 path, u32 id)
    {
        bot.mSligsTurn[{path, id}] = 3;
    }
    static bool SligNoted(const ::Bot::Bot& bot, s32 path, u32 id)
    {
        return bot.mSligsTurn.count({path, id}) != 0;
    }
    static bool ErrandOpenHere(const NavGraph& nav, const World& world, s32 errand, s32 level, const std::set<s32>& givenUp, bool saves)
    {
        return ::Bot::Bot::ErrandOpenHere(nav, world, errand, level, givenUp, saves);
    }
    static void GaveUpLooking(::Bot::Bot& bot, s32 key, s32 x, s32 y)
    {
        bot.mLookGivenUp.insert(key);
        bot.mLookGaveUpAt.insert({key, x / 25, y / 20});
    }
    static bool TakeLookBack(::Bot::Bot& bot, s32 key, s32 x, s32 y)
    {
        return bot.TakeLookBack(key, x, y);
    }
    static bool LooksGivenUp(const ::Bot::Bot& bot, s32 key)
    {
        return bot.mLookGivenUp.count(key) != 0;
    }
    static void PutBlankMemoryBack(::Bot::Bot& bot)
    {
        ::Bot::Bot::Saved saved;
        bot.PutMemoryBack(saved);
    }
};
} // namespace Bot

static s32 NodeNear(const NavGraph& g, s32 x, s32 y)
{
    s32 best = -1;
    for (std::size_t n = 0; n < g.Nodes().size(); n++)
    {
        const NavNode& c = g.Nodes()[n];
        if (!c.mRide && !c.mHalf && std::abs(c.mY - y) <= 5 && (best < 0 || std::abs(c.mX - x) < std::abs(g.Nodes()[best].mX - x)))
        {
            best = static_cast<s32>(n);
        }
    }
    return best;
}

// AO, a ring Mudokon on a floor a moving bomb goes over (Scrabania's path 9): once it listens it waits for the code as long as
// it takes, but between two words of it it hears for 60 frames only. The code is begun only where the mine leaves time for
// all of it and for getting out of the way after, and once begun it is said through. Saves are not taken there with the
// mine about to come.
TEST(BotMines, ARingMudokonsCodeIsBegunOnlyWhereTheMineLeavesTimeForAllOfIt)
{
    NavInput in = AoInput();
    in.mLines.push_back(Line(280, 460, 300, 460, 0));
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, in, true, 290, 460);
    const s32 at = NodeNear(bot.Nav(), 290, 460);
    ASSERT_GE(at, 0);
    BotTestAccess::Put(bot, bot.Nav().Nodes()[at].mX, bot.Nav().Nodes()[at].mY);
    World& world = BotTestAccess::TheWorld(bot);
    Entity mud;
    mud.mKind = EntityKind::eRingMud;
    mud.mId = 4009;
    mud.mX1 = 300;
    mud.mX2 = 310;
    mud.mY2 = 460;
    world.mEntities.push_back(mud);
    World::ListenerAt listener;
    listener.mX = 305;
    listener.mY = 460;
    // (it faces left, at him: he faces right, at it)
    listener.mFacingLeft = true;
    listener.mListens = true;
    listener.mSay = {0x100, 0x200, 0x400};
    world.mListeners.push_back(listener);
    // A mine round a box 280 wide and 200 high whose foot is his floor: some 140 frames a lap, over him for some 8 of them
    TestMine mine;
    mine.mXs = {150, 430, 430, 150, 150};
    mine.mYs = {460, 460, 260, 260, 460};
    BombCycle& bombs = BotTestAccess::Bombs(bot);
    u32 frame = 0;
    const auto step = [&]()
    {
        mine.Step();
        bombs.Observe(++frame, 0, {mine.Seen(7)});
    };
    for (s32 i = 0; i < 400; i++)
    {
        step();
    }
    ASSERT_TRUE(bombs.Known(7));
    const BombCycle& cycle = bombs;
    const auto clear = [&]()
    {
        return GoToTask::MinesClearFor(bot.Nav(), cycle, at, 0, 300);
    };
    // Three words: 57 frames of them and 60 over
    const s32 need = 3 * 19 + 60;
    const auto word = [](const TaskStep& s) -> u32
    {
        return s.mKind == TaskStep::Kind::ePrim && s.mPrim.mKind == Prim::Kind::eWait ? s.mPrim.mBits : 0u;
    };
    RingMudTask task(4009, at);
    // Not begun while the mine is to come within that, though it leaves time for a word or two (before, a word at a time)
    // (from just after it has gone by: the time it leaves him then, down to the next time it comes)
    for (s32 i = 0; i < 300 && !(clear() > need); i++)
    {
        step();
    }
    for (s32 i = 0; i < 300 && clear() > need; i++)
    {
        step();
    }
    ASSERT_LE(clear(), need);
    s32 tried = 0;
    s32 savesNear = 0;
    for (s32 i = 0; i < 300 && !(clear() > need); i++)
    {
        if (clear() > 50)
        {
            EXPECT_EQ(word(task.Next(bot, "")), 0u) << clear();
            tried++;
        }
        savesNear += clear() <= ::Bot::Bot::kMineSaveClear && BotTestAccess::MineNearSave(bot) ? 1 : 0;
        step();
    }
    EXPECT_GT(tried, 20);
    EXPECT_GT(savesNear, 0);
    // Begun once it leaves the time for all of it, and said through, a word each 19 frames, whatever the mine
    ASSERT_GT(clear(), need);
    EXPECT_FALSE(BotTestAccess::MineNearSave(bot));
    EXPECT_EQ(word(task.Next(bot, "")), 0x100u);
    for (s32 i = 0; i < 19; i++)
    {
        step();
    }
    EXPECT_EQ(word(task.Next(bot, "")), 0x200u);
    for (s32 i = 0; i < 19; i++)
    {
        step();
    }
    EXPECT_EQ(word(task.Next(bot, "")), 0x400u);
    // It gave up on that and wants his hello again (given, as 60 of his waits have gone by): the code from the start once it
    // listens again, timed afresh. (Before, what he had said was taken for said, and the code never given again.)
    task.Next(bot, "");
    world.mListeners[0].mListens = false;
    world.mListeners[0].mWantsHello = true;
    task.Next(bot, "");
    world.mListeners[0].mWantsHello = false;
    world.mListeners[0].mListens = true;
    for (s32 i = 0; i < 300 && !(clear() > need); i++)
    {
        step();
    }
    ASSERT_GT(clear(), need);
    EXPECT_EQ(word(task.Next(bot, "")), 0x100u);
}

// A floor of AO's one screen with a zone over part of it, zoneTop being the top of the zone (the floor is at 100)
static NavInput LowShadowFloor(s32 zoneTop, bool saves)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = saves;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 100, 615, 100, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eInvisibleZone, 380, zoneTop, 470, 104));
    return in;
}

TEST(BotNav, AShadowLowerThanHeStandsHidesHimOnlyCrouchedInARunThatSavesThemInAo)
{
    {
        // 48 over the floor: stood he is 52 high, crouched 34
        NavGraph g;
        g.Build(LowShadowFloor(52, true));
        const s32 n = NodeNear(g, 437, 100);
        ASSERT_GE(n, 0) << g.Text();
        ASSERT_GE(g.Nodes()[n].mX, 405) << g.Text();
        ASSERT_LE(g.Nodes()[n].mX, 445) << g.Text();
        EXPECT_FALSE(g.Nodes()[n].mHidden);
        EXPECT_FALSE(g.Nodes()[n].mHiddenStill);
        EXPECT_TRUE(g.Nodes()[n].mHiddenLow);
    }
    {
        // 55 over it: all of him stood
        NavGraph g;
        g.Build(LowShadowFloor(45, true));
        const s32 n = NodeNear(g, 437, 100);
        ASSERT_GE(n, 0);
        EXPECT_TRUE(g.Nodes()[n].mHidden);
        EXPECT_FALSE(g.Nodes()[n].mHiddenLow);
    }
    {
        // not saving them: as it was, the 40
        NavGraph g;
        g.Build(LowShadowFloor(52, false));
        const s32 n = NodeNear(g, 437, 100);
        ASSERT_GE(n, 0);
        EXPECT_TRUE(g.Nodes()[n].mHidden);
        EXPECT_FALSE(g.Nodes()[n].mHiddenLow);
    }
    {
        // AE, saving them: as it was
        NavInput in = LowShadowFloor(52, true);
        in.mIsAe = true;
        NavGraph g;
        g.Build(in);
        const s32 n = NodeNear(g, 437, 100);
        ASSERT_GE(n, 0);
        EXPECT_TRUE(g.Nodes()[n].mHidden);
        EXPECT_FALSE(g.Nodes()[n].mHiddenLow);
    }
}

// What a rest in the shadow does: Abe from 587 to the floor's far end past a Slig walking its beat to the left of him
static bool RestsCrouched(s32 zoneTop, bool saves, bool* started)
{
    ::Bot::Bot bot;
    const NavInput in = LowShadowFloor(zoneTop, saves);
    BotTestAccess::Set(bot, in, saves, 587, 100);
    {
        const NavNode& at = bot.Nav().Nodes()[NodeNear(bot.Nav(), 587, 100)];
        BotTestAccess::Put(bot, at.mX, at.mY);
    }
    SligAt slig;
    slig.mX = 330;
    slig.mY = 100;
    slig.mFacingLeft = true;
    slig.mMotion = 1;
    slig.mBeatMin = 270;
    slig.mBeatMax = 600;
    // (it stands long at the end of its beat, facing away: the time to get to the shadow and crouch there)
    slig.mPauseLeft = 300;
    slig.mPauseRight = 300;
    slig.mId = 0;
    BotTestAccess::TheWorld(bot).mSligs.push_back(slig);
    const NavGraph& nav = bot.Nav();
    BeatWayTask task("the far end", NodeNear(nav, 262, 100));
    s32 steps = 0;
    TaskStep step = task.Next(bot, "");
    while (step.mKind == TaskStep::Kind::ePrim && BotTestAccess::LegEnd(task) < 0 && steps++ < 10)
    {
        step = task.Next(bot, "");
    }
    *started = BotTestAccess::LegEnd(task) >= 0;
    if (!*started)
    {
        return false;
    }
    // He is at the end of the stretch: what comes next
    const NavNode& end = nav.Nodes()[BotTestAccess::LegEnd(task)];
    BotTestAccess::Put(bot, end.mX, end.mY);
    for (s32 i = 0; i < 8; i++)
    {
        step = task.Next(bot, "");
        if (step.mKind == TaskStep::Kind::ePrim && step.mPrim.mKind == Prim::Kind::ePress && step.mPrim.mBits == static_cast<u32>(Btn::eDown))
        {
            return true;
        }
        if (step.mKind != TaskStep::Kind::ePrim)
        {
            break;
        }
        BotTestAccess::Put(bot, end.mX, end.mY);
    }
    return false;
}

TEST(BotBeatWay, ALowShadowOnASligsBeatIsRestedInCrouchedAndLeftBehindItsBack)
{
    bool started = false;
    // 48 over the floor, saving them in AO: the stretch ends in the zone and he crouches there
    EXPECT_TRUE(RestsCrouched(52, true, &started));
    EXPECT_TRUE(started);
    // 55 over it, stood cover: no crouch
    started = false;
    EXPECT_FALSE(RestsCrouched(45, true, &started));
    EXPECT_TRUE(started);
    // not saving them: today's steps
    started = false;
    EXPECT_FALSE(RestsCrouched(52, false, &started));
}

TEST(BotAoSneak, ALegThatEndsOnTheLedgeOverASleepingSligInItsWakeDistanceIsSneaked)
{
    for (const s32 wake : {0, 150})
    {
        ::Bot::Bot bot;
        NavInput in;
        in.mIsAe = false;
        in.mSaves = true;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(240, 215, 1639, 215, 0));
        in.mLines.push_back(Line(1264, 315, 1639, 315, 0));
        BotTestAccess::Set(bot, in, true, 1290, 215);
        SligAt slig;
        slig.mX = 1535;
        slig.mY = 318;
        slig.mAsleep = true;
        slig.mSeen = false;
        slig.mWake = wake;
        BotTestAccess::TheWorld(bot).mSligs.push_back(slig);
        const NavGraph& nav = bot.Nav();
        const s32 from = NodeNear(nav, 1290, 215);
        const s32 to = NodeNear(nav, 1434, 215);
        ASSERT_GE(from, 0) << nav.Text();
        ASSERT_GE(to, 0);
        ASSERT_NE(from, to);
        BotTestAccess::Put(bot, nav.Nodes()[from].mX, nav.Nodes()[from].mY);
        GoToTask task("to the ledge", [to](s32 n)
                      { return n == to; });
        s32 moves = 0;
        for (s32 i = 0; i < 6; i++)
        {
            const TaskStep step = task.Next(bot, "");
            if (step.mKind != TaskStep::Kind::ePrim)
            {
                break;
            }
            if (step.mPrim.mKind == Prim::Kind::eMoveTo)
            {
                moves++;
                EXPECT_EQ(step.mPrim.mGait, Gait::eSneak) << "wake " << wake << " to " << step.mPrim.mX;
            }
        }
        EXPECT_GT(moves, 0) << "wake " << wake;
    }
}

// (AO, saving them: one that follows him and stands by him goes back to its work after 150 frames stood. The Rupture Farms
// return's path 18: waited at 6709 for the saw of 6667..6693, #7012 at 6734 stopped following and was talked to anew from
// under it, three deaths. Waiting for a drill leading one, he says hello now and then, which it answers and so stays.)
static s32 FirstHelloWaitingForADrill(bool following, s32* hellos)
{
    ::Bot::Bot bot;
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(0, 100, 800, 100, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eSweep, 400, 20, 424, 104));
    BotTestAccess::Set(bot, in, true, 437, 100);
    World& world = BotTestAccess::TheWorld(bot);
    // (a stroke too short to walk under at any time: never clear for the walk he leads it on)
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
    world.mEntities.push_back(MakeEntity(EntityKind::eDrill, 9, 400, 20, 424, 104));
    Entity mud = MakeEntity(EntityKind::eMudokon, 7012, 452, 50, 472, 100);
    mud.mLive = true;
    mud.mLiveX = 462;
    mud.mLiveY = 100;
    mud.mFollowing = following;
    world.mEntities.push_back(mud);
    const NavGraph& nav = bot.Nav();
    const s32 to = NodeNear(nav, 337, 100);
    GoToTask task("to the portal", [to](s32 n)
                  { return n == to; });
    task.SetLeading(true);
    s32 first = -1;
    *hellos = 0;
    for (s32 frame = 0; frame < 600; frame += 2)
    {
        BotTestAccess::Put(bot, 437, 100);
        const TaskStep step = task.Next(bot, "");
        if (step.mKind != TaskStep::Kind::ePrim)
        {
            break;
        }
        if (following)
        {
            EXPECT_NE(step.mPrim.mKind, Prim::Kind::eMoveTo) << "frame " << frame;
        }
        if (step.mPrim.mKind == Prim::Kind::ePress && step.mPrim.mBits == bot.SpeakHello())
        {
            first = first < 0 ? frame : first;
            (*hellos)++;
        }
    }
    return first;
}

TEST(BotAoSaves, WaitingForADrillLeadingOneTheFollowerIsGreetedBeforeItStands150Frames)
{
    s32 hellos = 0;
    const s32 first = FirstHelloWaitingForADrill(true, &hellos);
    EXPECT_GE(first, 90);
    EXPECT_LT(first, 150);
    EXPECT_GE(hellos, 4);
    // No one following: nothing said
    EXPECT_LT(FirstHelloWaitingForADrill(false, &hellos), 0);
    EXPECT_EQ(hellos, 0);
}

TEST(BotAoSaves, LeadingOneUnderAMeatSawOneCellWideIsAtARunWhileItRests)
{
    // (the Rupture Farms return's path 18: the saw of 6667..6693 rests 3 to 25 frames between strokes, and a walk with #7012
    // a cell behind him never fitted. "Run through the grinder when it's at the top")
    ::Bot::Bot bot;
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(0, 100, 800, 100, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eSweep, 402, 41, 426, 130));
    BotTestAccess::Set(bot, in, true, 437, 100);
    World& world = BotTestAccess::TheWorld(bot);
    SweepAt saw;
    saw.mId = 9;
    saw.mVertical = true;
    saw.mSign = -1;
    saw.mTravel = 65 * 256;
    saw.mOffset = 65 * 256;
    saw.mSpeed = 8 * 256;
    saw.mPhase = 0;
    saw.mPause = 40;
    saw.mRest = 3;
    saw.mWillStart = true;
    saw.mX1 = 396;
    saw.mX2 = 422;
    saw.mY1 = 11;
    saw.mY2 = 35;
    saw.mByMiddle = true;
    world.mSweeps.push_back(saw);
    world.mEntities.push_back(MakeEntity(EntityKind::eDrill, 9, 402, 41, 426, 130));
    Entity mud = MakeEntity(EntityKind::eMudokon, 7012, 452, 50, 472, 100);
    mud.mLive = true;
    mud.mLiveX = 462;
    mud.mLiveY = 100;
    mud.mFollowing = true;
    world.mEntities.push_back(mud);
    const NavGraph& nav = bot.Nav();
    const s32 to = NodeNear(nav, 237, 100);
    GoToTask task("to the portal", [to](s32 n)
                  { return n == to; });
    task.SetLeading(true);
    const TaskStep step = task.Next(bot, "");
    ASSERT_EQ(step.mKind, TaskStep::Kind::ePrim);
    ASSERT_EQ(step.mPrim.mKind, Prim::Kind::eMoveTo) << step.mPrim.Text();
    EXPECT_EQ(step.mPrim.mGait, Gait::eRun) << step.mPrim.Text();
    EXPECT_LT(step.mPrim.mX, 380);
}

// AO, saving them: a hello is never said from under a meat saw at work, as AE's from under a drill: he goes to a cell clear
// of it (RuptureFarms' path 18: #5012 at 6634 told from 6684, under the saw of 6666..6691, ground up three times)
static TaskStep AoHelloUnderASaw(bool saves, s32 abeX)
{
    ::Bot::Bot bot;
    NavInput in;
    in.mIsAe = false;
    in.mSaves = saves;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(0, 100, 800, 100, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eSweep, 402, 41, 426, 130));
    BotTestAccess::Set(bot, in, saves, abeX, 100);
    World& world = BotTestAccess::TheWorld(bot);
    // (at work all the time: down and up with no rest)
    SweepAt saw;
    saw.mId = 9;
    saw.mVertical = true;
    saw.mSign = -1;
    saw.mTravel = 65 * 256;
    saw.mOffset = 30 * 256;
    saw.mSpeed = 6 * 256;
    saw.mPhase = 1;
    saw.mWillStart = true;
    saw.mX1 = 396;
    saw.mX2 = 422;
    saw.mY1 = 41;
    saw.mY2 = 65;
    saw.mByMiddle = true;
    world.mSweeps.push_back(saw);
    world.mEntities.push_back(MakeEntity(EntityKind::eDrill, 9, 402, 41, 426, 130));
    Entity mud = MakeEntity(EntityKind::eMudokon, 5012, 352, 50, 372, 100);
    mud.mLive = true;
    mud.mLiveX = 362;
    mud.mLiveY = 100;
    mud.mLiveFacingLeft = false;
    mud.mState = 100;
    world.mEntities.push_back(mud);
    BotTestAccess::Put(bot, abeX, 100);
    BotTestAccess::FaceLeft(bot, true);
    RecruitTask task(5012);
    return task.Next(bot, "");
}

TEST(BotAoSaves, AHelloIsNotSaidFromUnderAMeatSawAtWork)
{
    // Two cells off it, under the saw: he moves off to talk
    const TaskStep under = AoHelloUnderASaw(true, 412);
    ASSERT_EQ(under.mKind, TaskStep::Kind::ePrim);
    EXPECT_NE(under.mPrim.mKind, Prim::Kind::ePress) << under.mPrim.Text();
    // Two cells off it on the other side, clear of the saw: hello from there
    const TaskStep clear = AoHelloUnderASaw(true, 312);
    ASSERT_EQ(clear.mKind, TaskStep::Kind::ePrim);
    bool talks = clear.mPrim.mKind == Prim::Kind::ePress || clear.mPrim.mKind == Prim::Kind::eFace;
    EXPECT_TRUE(talks) << clear.mPrim.Text();
}

TEST(BotAoSaves, ANoLeverAndHopOverATrapDoorThatIsAFloorWhileShut)
{
    // A ledge in two parts with a trap door between them (switch 27, shut again after a while), a lever on the near part, a floor
    // under the whole of it: the far part's end is a way down with no lever, the door as it stands being a floor
    std::string report;
    const auto hasAtOnce = [&report](bool wayRound, bool saves)
    {
        NavInput in;
        in.mIsAe = false;
        in.mSaves = saves;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(240, 100, 360, 100, 0));
        in.mLines.push_back(Line(420, 100, 520, 100, 0));
        in.mLines.push_back(wayRound ? Line(240, 200, 615, 200, 0) : Line(360, 200, 420, 200, 0));
        NavFeature trap = Feature(FeatureKind::eTrapDoor, 360, 100, 420, 120);
        trap.mSwitch = 27;
        trap.mB = 50;
        trap.mStartClosed = true;
        in.mFeatures.push_back(trap);
        NavGraph g;
        g.Build(in);
        World world;
        Entity lever = MakeEntity(EntityKind::eLever, 7002, 250, 80, 324, 104);
        lever.mSwitch = 27;
        lever.mOp = 2;
        world.mEntities.push_back(lever);
        const Domain d = Domain::Build(g, world, NodeNear(g, 262, 100), nullptr, false, saves);
        bool atOnce = false;
        for (const Goap::Action& a : d.mActions)
        {
            atOnce = atOnce || a.mName.find("and at once") != std::string::npos;
        }
        report = g.Text() + d.Text();
        return atOnce;
    };
    // Where the way down by the far part's end needs no lever: no hurried lever and drop
    EXPECT_FALSE(hasAtOnce(true, true));
    // The trap door over the only way down: it is there
    EXPECT_TRUE(hasAtOnce(false, true)) << report;
}

TEST(BotAoSaves, AWayHeIsTurnedBackOnSixTimesBetweenTwoCellsFailsInsteadOfFourHundredSteps)
{
    GoToTask task("to nowhere", [](s32)
                  { return false; });
    // A, B, A, B ...: the sixth return is the eighth cell
    s32 first = -1;
    for (s32 i = 0; i < 20 && first < 0; i++)
    {
        if (task.TurnedBack(i % 2 == 0 ? 5 : 9))
        {
            first = i;
        }
    }
    EXPECT_EQ(first, 7);
    EXPECT_EQ(task.TurnPrev(), 5);
    EXPECT_EQ(task.TurnCell(), 9);
    // A third cell in between: not a turning back
    GoToTask other("to nowhere", [](s32)
                   { return false; });
    for (s32 i = 0; i < 40; i++)
    {
        const s32 cell = i % 3 == 0 ? 5 : (i % 3 == 1 ? 9 : 12);
        EXPECT_FALSE(other.TurnedBack(cell));
    }
    // Standing at the same cell, nothing
    GoToTask still("to nowhere", [](s32)
                   { return false; });
    for (s32 i = 0; i < 40; i++)
    {
        EXPECT_FALSE(still.TurnedBack(5));
    }
}

// Abe set down at 262 and 587 in turn on a floor, whatever the task asks: how many steps until one that fails for turning back
static s32 StepsToTurnBackFailure(bool ae, bool saves)
{
    ::Bot::Bot bot;
    NavInput in = LowShadowFloor(0, saves);
    in.mIsAe = ae;
    in.mFeatures.clear();
    BotTestAccess::Set(bot, in, saves, 262, 100);
    const NavGraph& nav = bot.Nav();
    const s32 a = NodeNear(nav, 262, 100);
    const s32 b = NodeNear(nav, 587, 100);
    const s32 goal = NodeNear(nav, 437, 100);
    GoToTask task("to the middle", [goal](s32 n)
                  { return n == goal; });
    for (s32 i = 0; i < 40; i++)
    {
        const NavNode& at = nav.Nodes()[i % 2 == 0 ? a : b];
        BotTestAccess::Put(bot, at.mX, at.mY);
        const TaskStep step = task.Next(bot, "");
        if (step.mKind == TaskStep::Kind::eFailed && step.mWhy.find("turned back") != std::string::npos)
        {
            return i;
        }
    }
    return -1;
}

TEST(BotAoSaves, ATurnedBackWalkGivesUpInAoSavingThemOnly)
{
    const s32 ao = StepsToTurnBackFailure(false, true);
    EXPECT_GE(ao, 0);
    EXPECT_LE(ao, 40);
    EXPECT_EQ(StepsToTurnBackFailure(true, true), -1);
    EXPECT_EQ(StepsToTurnBackFailure(false, false), -1);
}

TEST(BotAoLead, LeadingOntoALiftHeRidesOnlyWithTheFollowersOnItsPlatform)
{
    NavGraph g;
    g.Build(WheelsOverALift());
    const s32 stop = NodeNear(g, 337, 100);
    ASSERT_GE(stop, 0);
    ASSERT_GE(g.Nodes()[stop].mLiftStop, 0) << g.Text();
    AbeState abe;
    abe.mX = g.Nodes()[stop].mX;
    abe.mY = g.Nodes()[stop].mY;
    World world;
    Entity follower = MakeEntity(EntityKind::eMudokon, 5004, 250, 76, 274, 100);
    follower.mLive = true;
    follower.mFollowing = true;
    follower.mLiveX = 250;
    follower.mLiveY = 100;
    world.mEntities.push_back(follower);
    // Two cells behind him, off the platform of 300..375: waited for
    EXPECT_TRUE(GoToTask::LeadLiftWaits(g, world, abe, stop));
    // On it: ridden
    world.mEntities[0].mLiveX = 320;
    EXPECT_FALSE(GoToTask::LeadLiftWaits(g, world, abe, stop));
    // One not following, one on another floor, one far off, none at all: nothing to wait for
    world.mEntities[0].mLiveX = 250;
    world.mEntities[0].mFollowing = false;
    EXPECT_FALSE(GoToTask::LeadLiftWaits(g, world, abe, stop));
    world.mEntities[0].mFollowing = true;
    world.mEntities[0].mLiveY = 300;
    EXPECT_FALSE(GoToTask::LeadLiftWaits(g, world, abe, stop));
    world.mEntities[0].mLiveY = 100;
    world.mEntities[0].mLiveX = 50;
    EXPECT_FALSE(GoToTask::LeadLiftWaits(g, world, abe, stop));
    world.mEntities.clear();
    EXPECT_FALSE(GoToTask::LeadLiftWaits(g, world, abe, stop));
}

// AO save_all, the Stock Yards' path 2: the one-way step taken last (here a drop with no way back) is kept ruled out from the third
// stuck with no plan, in AO runs that save them only
static s32 DropEdgeOf(const NavGraph& g)
{
    for (std::size_t i = 0; i < g.Edges().size(); i++)
    {
        if (g.Edges()[i].mKind == EdgeKind::eFall)
        {
            return static_cast<s32>(i);
        }
    }
    return -1;
}

static bool OneWayBanned(bool ae, bool saves, const std::string& why, s32 rewinds)
{
    ::Bot::Bot bot;
    NavInput in;
    in.mIsAe = ae;
    in.mSaves = saves;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 100, 400, 100, 0));
    in.mLines.push_back(Line(240, 180, 615, 180, 0));
    BotTestAccess::Set(bot, in, saves, 300, 100);
    const s32 drop = DropEdgeOf(bot.Nav());
    if (drop < 0)
    {
        std::cerr << bot.Nav().Text() << std::endl;
    }
    EXPECT_GE(drop, 0);
    bot.SetCurrentEdge(drop);
    if (!ae && saves)
    {
        EXPECT_EQ(BotTestAccess::LastOneWay(bot), drop);
    }
    else
    {
        EXPECT_EQ(BotTestAccess::LastOneWay(bot), -1);
    }
    BotTestAccess::BanWayIn(bot, why, rewinds);
    return BotTestAccess::Banned(bot, drop);
}

TEST(BotAoSaves, AOneWayStepThatLedToNoPlanIsBannedAfterTheRewindToThePathsStart)
{
    EXPECT_TRUE(OneWayBanned(false, true, "no_plan: Leave the path", 3));
    EXPECT_TRUE(OneWayBanned(false, true, "no_plan: Leave the path", 7));
    // not before the path's first save is where the rewind goes, nor for another kind of stuck
    EXPECT_FALSE(OneWayBanned(false, true, "no_plan: Leave the path", 2));
    EXPECT_FALSE(OneWayBanned(false, true, "too many steps", 3));
}

TEST(BotAoSaves, NoOneWayStepIsBannedInAeNorWithoutSavingThem)
{
    EXPECT_FALSE(OneWayBanned(true, true, "no_plan: Leave the path", 3));
    EXPECT_FALSE(OneWayBanned(false, false, "no_plan: Leave the path", 3));
}

// AO save_all, the Stock Yards' path 2, Secret Area C: Slig#9003 penned on its floor by an enemy stopper, he in a shadow of that floor
static std::vector<std::string> PennedSligActions(bool ae, bool saves, s32 panic, bool stopper, s32 stopDir, bool zoneOn)
{
    NavInput in;
    in.mIsAe = ae;
    in.mSaves = saves;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 214, 615, 214, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eInvisibleZone, zoneOn ? 320 : 540, 119, zoneOn ? 425 : 600, 244));
    NavGraph g;
    g.Build(in);
    World world;
    if (stopper)
    {
        world.mEnemyStoppers.push_back({366, 439, 220, stopDir, 0});
    }
    Entity slig = MakeEntity(EntityKind::eSlig, 9003, 488, 174, 512, 214);
    slig.mBeatMin = 240;
    slig.mBeatMax = 570;
    slig.mInputs[Domain::kSligPanicTimeout] = panic;
    world.mEntities.push_back(slig);
    const s32 abe = g.NodeAt(350, 214, false);
    EXPECT_GE(abe, 0);
    const Domain d = Domain::Build(g, world, abe, nullptr, false, saves);
    std::vector<std::string> names;
    for (const Goap::Action& act : d.mActions)
    {
        names.push_back(act.mName);
    }
    return names;
}

static bool HasHiddenOnItsFloor(const std::vector<std::string>& names)
{
    for (const std::string& n : names)
    {
        if (n.rfind("Take over Slig#9003 and burst it from ", 0) == 0 && n.find(", hidden on its floor") != std::string::npos)
        {
            return true;
        }
    }
    return false;
}

TEST(BotAoSaves, APennedSligIsTakenOverFromAShadowOnItsOwnFloorPastItsStopper)
{
    const std::vector<std::string> base = PennedSligActions(false, true, 300, true, 0, true);
    ASSERT_TRUE(HasHiddenOnItsFloor(base));
    s32 cells = 0;
    for (const std::string& n : base)
    {
        cells += n.find("hidden on its floor") != std::string::npos ? 1 : 0;
    }
    EXPECT_EQ(cells, 1);
    EXPECT_FALSE(HasHiddenOnItsFloor(PennedSligActions(false, true, 10, true, 0, true)));
    EXPECT_FALSE(HasHiddenOnItsFloor(PennedSligActions(false, true, 300, false, 0, true)));
    EXPECT_FALSE(HasHiddenOnItsFloor(PennedSligActions(false, true, 300, true, 1, true)));
    EXPECT_FALSE(HasHiddenOnItsFloor(PennedSligActions(false, true, 300, true, 0, false)));
    EXPECT_FALSE(HasHiddenOnItsFloor(PennedSligActions(true, true, 300, true, 0, true)));
    EXPECT_FALSE(HasHiddenOnItsFloor(PennedSligActions(false, false, 300, true, 0, true)));
    // the two no-change cases: the same actions as without the stopper, which is what AE and a run not saving them had
    EXPECT_EQ(PennedSligActions(true, true, 300, true, 0, true), PennedSligActions(true, true, 300, false, 0, true));
    EXPECT_EQ(PennedSligActions(false, false, 300, true, 0, true), PennedSligActions(false, false, 300, false, 0, true));
}

TEST(BotAoSaves, TheChantFromHisShadowOnASligsFloorWaitsForItsBack)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 214, 615, 214, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eInvisibleZone, 320, 119, 425, 244));
    for (const bool faceHim : {true, false})
    {
        ::Bot::Bot bot;
        BotTestAccess::Set(bot, in, true, 375, 214);
        BotTestAccess::TheWorld(bot).mEntities.push_back(MakeEntity(EntityKind::eSlig, 9003, 488, 174, 512, 214));
        SligAt s;
        s.mX = 500;
        s.mY = 214;
        s.mId = 9003;
        s.mFacingLeft = faceHim;
        BotTestAccess::SetSligs(bot, {s});
        std::unique_ptr<ClearSligTask> task = ClearSligTask::Ambush();
        task->Taking(9003);
        task->OwnFloor(true);
        bool chanted = false;
        for (s32 i = 0; i < 10; i++)
        {
            const TaskStep step = task->Next(bot, "");
            ASSERT_EQ(step.mKind, TaskStep::Kind::ePrim);
            chanted = chanted || (step.mPrim.mBits & static_cast<u32>(Btn::eChant)) != 0;
        }
        // (a Slig seen only with its back turned is waited for as well: its next turn away is the moment, h10)
        EXPECT_FALSE(chanted);
    }
}

// AO save_all, the Stock Yards' path 2, Secret Area C in small: a penned Slig on the top floor, a ledge a fall below its end, a
// hoist down at the ledge's left end between it and a pillar onto a lower ledge, and the floor with a pair of Sligs and a
// Mudokon between them under it
static NavInput SecretAreaCInSmall(bool ae, bool saves)
{
    NavInput in;
    in.mIsAe = ae;
    in.mSaves = saves;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mSligsPullLevers = true;
    in.mFallForgive = ae ? 0 : 240;
    in.mLines.push_back(Line(240, 214, 480, 214, 0));
    in.mLines.push_back(Line(465, 317, 590, 317, 0));
    in.mLines.push_back(Line(440, 221, 440, 713, 1));
    in.mLines.push_back(Line(415, 221, 415, 713, 1));
    in.mLines.push_back(Line(445, 694, 515, 694, 0));
    in.mLines.push_back(Line(240, 796, 600, 796, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 465, 317, 489, 690));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 445, 694, 469, 790));
    return in;
}

static std::string ShootActionOf(const std::vector<std::string>& names)
{
    for (const std::string& n : names)
    {
        if (n.rfind("Take over Slig#9003 from ", 0) == 0 && n.find(" and shoot Slig#") != std::string::npos)
        {
            return n;
        }
    }
    return "";
}

static std::vector<std::string> SecretAreaCActions(bool ae, bool saves, bool bShoots)
{
    NavGraph g;
    g.Build(SecretAreaCInSmall(ae, saves));
    World world;
    Entity a = MakeEntity(EntityKind::eSlig, 9003, 288, 174, 312, 214);
    a.mBeatMin = 240;
    a.mBeatMax = 480;
    world.mEntities.push_back(a);
    Entity b = MakeEntity(EntityKind::eSlig, 8009, 286, 756, 310, 796);
    b.mBeatMin = 260;
    b.mBeatMax = 400;
    b.mInputs[Domain::kSligShootsPossessed] = bShoots ? 1 : 0;
    world.mEntities.push_back(b);
    Entity c = MakeEntity(EntityKind::eSlig, 8010, 361, 756, 385, 796);
    c.mBeatMin = 330;
    c.mBeatMax = 440;
    world.mEntities.push_back(c);
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 8011, 386, 756, 410, 796));
    const s32 abe = g.NodeAt(540, 317, false);
    EXPECT_GE(abe, 0);
    const Domain d = Domain::Build(g, world, abe, nullptr, false, saves);
    std::vector<std::string> names;
    for (const Goap::Action& act : d.mActions)
    {
        names.push_back(act.mName);
    }
    if (!ae && saves && !bShoots && ShootActionOf(names).empty())
    {
        std::cerr << g.Text() << std::endl;
        for (const std::string& n : names)
        {
            std::cerr << "ACTION " << n << std::endl;
        }
    }
    return names;
}

static std::string ShootAction(const std::vector<std::string>& names)
{
    return ShootActionOf(names);
}

TEST(BotAoSaves, ASligTakenOverGoesDownOffALedgesEndWhereHeHoistsDownAndShootsBothOfTheFloorBelow)
{
    const std::vector<std::string> names = SecretAreaCActions(false, true, false);
    const std::string shoot = ShootAction(names);
    ASSERT_FALSE(shoot.empty());
    EXPECT_NE(shoot.find(" and shoot Slig#8009 and Slig#8010 with it"), std::string::npos) << shoot;
    // one of them fires at a Slig taken over: the one-target action as before
    const std::string one = ShootAction(SecretAreaCActions(false, true, true));
    EXPECT_EQ(one.find(" and Slig#"), std::string::npos) << one;
    // no change for AE and for a run not saving them
    for (const bool ae : {true, false})
    {
        const std::string other = ShootAction(SecretAreaCActions(ae, ae, false));
        EXPECT_EQ(other.find(" and Slig#"), std::string::npos) << other;
        EXPECT_EQ(SecretAreaCActions(ae, ae, false), SecretAreaCActions(ae, ae, true));
    }
}

TEST(BotTasks, ASligWalksOffTheLedgesEndOfAHoistDownAndComesDownItsFloor)
{
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, SecretAreaCInSmall(false, true), true, 540, 317);
    World& world = BotTestAccess::TheWorld(bot);
    Entity b = MakeEntity(EntityKind::eSlig, 8009, 286, 756, 310, 796);
    world.mEntities.push_back(b);
    SligAt me;
    me.mX = 465;
    me.mY = 317;
    me.mPossessed = true;
    me.mFacingLeft = true;
    SligAt target;
    target.mX = 298;
    target.mY = 796;
    target.mId = 8009;
    BotTestAccess::SetSligs(bot, {me, target});
    std::unique_ptr<ClearSligTask> task = ClearSligTask::Ambush();
    task->ShootFirst(8009 + 1);
    // in the Slig first, then its walk: left held off the end where the hoist is, until it is down
    bool leftHeld = false;
    for (s32 i = 0; i < 6 && !leftHeld; i++)
    {
        const TaskStep step = task->Next(bot, "");
        leftHeld = step.mKind == TaskStep::Kind::ePrim && (step.mPrim.mBits & static_cast<u32>(Btn::eLeft)) != 0;
    }
    EXPECT_TRUE(leftHeld);
    if (!leftHeld)
    {
        std::cerr << bot.Nav().Text() << std::endl;
    }
}

// ---- Cleanup batch 1, sub-batch B: rare situations, no level gate ----

TEST(BotTasks, NoGameSpeakFromUnderALowCeiling)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 700, 100, 0));
    // A ceiling 40 over the floor from 300 to 420, walls down to it on both sides
    in.mLines.push_back(Line(300, 60, 420, 60, 3));
    in.mLines.push_back(Line(300, 0, 300, 60, 2));
    in.mLines.push_back(Line(420, 0, 420, 60, 1));
    NavGraph g;
    g.Build(in);
    const s32 low = g.NodeAt(337, 100, false);
    const s32 stand = g.NodeAt(512, 100, false);
    ASSERT_GE(low, 0);
    ASSERT_GE(stand, 0);
    ASSERT_TRUE(g.Nodes()[low].mLow);
    ASSERT_FALSE(g.Nodes()[stand].mLow);
    EXPECT_TRUE(RecruitTask::CantSpeakAt(g, low));
    EXPECT_FALSE(RecruitTask::CantSpeakAt(g, stand));
    EXPECT_FALSE(RecruitTask::CantSpeakAt(g, -1));
    // A cell to talk from that he can stand up in, in range of the Mudokon at 337 on its floor: 262 is; none is when all is low
    const s32 floorLine = g.Nodes()[low].mLine;
    EXPECT_TRUE(GoToTask::StandCellBy(g, floorLine, 337, 0, 8, 12, 0, -1));
    EXPECT_FALSE(GoToTask::StandCellBy(g, floorLine, 337, 0, 4, 12, 1, -1));
    EXPECT_FALSE(GoToTask::StandCellBy(g, floorLine + 7, 337, 0, 8, 12, 0, -1));
}

TEST(BotTasks, AnAngryWorkersLeverTrapDoorsAreFoundByItsLever)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 900, 100, 0));
    const auto door = [](s32 sw, s32 x1, s32 x2)
    {
        NavFeature f = Feature(FeatureKind::eTrapDoor, x1, 96, x2, 104);
        f.mSwitch = sw;
        return f;
    };
    // The lever of switch 166 centred at 312, its worker at 312,100
    in.mFeatures.push_back(door(167, 450, 500));
    in.mFeatures.push_back(door(166, 400, 420));
    in.mFeatures.push_back(door(168, 602, 622));
    in.mFeatures.push_back(door(169, 602, 624));
    in.mFeatures.push_back(door(1, 330, 350));
    NavGraph g;
    g.Build(in);
    World world;
    Entity lever = MakeEntity(EntityKind::eLever, 4000, 300, 80, 324, 100);
    lever.mSwitch = 166;
    world.mEntities.push_back(lever);
    ASSERT_EQ(lever.CentreX(), 312);
    const auto doors = RecruitTask::WorkerTrapDoors(g, world, 312, 100);
    std::vector<s32> switches;
    for (const auto& d : doors)
    {
        EXPECT_EQ(d.first, 166);
        switches.push_back(d.second->mSwitch);
    }
    // the door of 167, and the one 300 off (168); not its own switch, 301 off, or switch 1
    EXPECT_EQ(switches, (std::vector<s32>{167, 168}));
    // Not a worker away from its lever
    EXPECT_TRUE(RecruitTask::WorkerTrapDoors(g, world, 312 + 60, 100).empty());
    EXPECT_TRUE(RecruitTask::WorkerTrapDoors(g, world, 312, 100 + 40).empty());
}

TEST(BotTasks, WithNoCellLevelWithAPortalOneOnAnotherFloorOfItsScreenIsOutOfItsDovesReach)
{
    NavInput in;
    in.mIsAe = true;
    in.mCamW = 640;
    in.mCamH = 240;
    in.mLines.push_back(Line(0, 200, 600, 200, 0));
    in.mLines.push_back(Line(0, 100, 600, 100, 0));
    NavGraph g;
    g.Build(in);
    World w;
    // The portal at 300,200 (left of its doves): on its own floor a cell within 79 is no spot, one beyond is
    const s32 cam = g.CameraOf(312, 195);
    const s32 near = g.NodeAt(312, 200, false);
    const s32 far = g.NodeAt(387, 200, false);
    const s32 above = g.NodeAt(312, 100, false);
    ASSERT_GE(near, 0);
    ASSERT_GE(far, 0);
    ASSERT_GE(above, 0);
    EXPECT_FALSE(GoToTask::DovesSpotAny(g, w, near, cam, 300, 200, 1, 79));
    EXPECT_TRUE(GoToTask::DovesSpotAny(g, w, far, cam, 300, 200, 1, 79));
    // On another floor of the screen, over the portal: a spot
    EXPECT_TRUE(GoToTask::DovesSpotAny(g, w, above, cam, 300, 200, 1, 79));
    // Not on another screen
    EXPECT_FALSE(GoToTask::DovesSpotAny(g, w, far, cam + 1, 300, 200, 1, 79));
}

TEST(BotTasks, ASlogPennedBehindADoorThatStaysShutIsNoSlogOfTheFloor)
{
    NavInput in;
    NavFeature door = Feature(FeatureKind::eBarrier, 150, 60, 170, 100);
    door.mSolid = true;
    door.mSwitch = 5;
    door.mStartClosed = true;
    in.mFeatures.push_back(door);
    World world;
    world.mSwitches[5] = 0;
    // Slog at 50, Abe's cell at 250,100, the door at 160 between: shut, not cycling, still for 600 frames
    EXPECT_TRUE(SlogRingTask::PennedBehind(in, world, door, 50, 250, 100, false, false, 600));
    EXPECT_FALSE(SlogRingTask::PennedBehind(in, world, door, 50, 250, 100, false, false, 599));
    EXPECT_FALSE(SlogRingTask::PennedBehind(in, world, door, 50, 250, 100, false, true, 600));
    // Open, or the door not between them
    world.mSwitches[5] = 1;
    EXPECT_FALSE(SlogRingTask::PennedBehind(in, world, door, 50, 250, 100, false, false, 600));
    world.mSwitches[5] = 0;
    EXPECT_FALSE(SlogRingTask::PennedBehind(in, world, door, 200, 250, 100, false, false, 600));
}

TEST(BotTasks, ASlogBehindAShutSlamDoorIsNoThreat)
{
    NavInput in;
    in.mIsAe = true;
    NavFeature door = Feature(FeatureKind::eBarrier, 150, 60, 170, 100);
    door.mSolid = true;
    door.mSwitch = 5;
    door.mStartClosed = true;
    in.mFeatures.push_back(door);
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    NavGraph g;
    g.Build(in);
    World world;
    world.mBrewery = false;
    world.mSwitches[5] = 0;
    EXPECT_TRUE(Domain::ShutBetween(g, world, 50, 250, 100, false));
    EXPECT_TRUE(Domain::ShutBetween(g, world, 250, 50, 100, false));
    // opened, the other scale, not between, a beam
    world.mSwitches[5] = 1;
    EXPECT_FALSE(Domain::ShutBetween(g, world, 50, 250, 100, false));
    world.mSwitches[5] = 0;
    EXPECT_FALSE(Domain::ShutBetween(g, world, 50, 250, 100, true));
    EXPECT_FALSE(Domain::ShutBetween(g, world, 200, 250, 100, false));
    NavInput beam = in;
    beam.mFeatures[0].mBeam = true;
    NavGraph gb;
    gb.Build(beam);
    EXPECT_FALSE(Domain::ShutBetween(gb, world, 50, 250, 100, false));
}

TEST(BotDomain, AGreeterInTheGasIsDeadBeforeItsLeverInAnyPath)
{
    // The same plan in Zulag 4's path 18 and any other path of the Brewery: no rule depends on the path
    const auto build = [](s32 path)
    {
        NavInput in;
        in.mIsAe = true;
        in.mSaves = true;
        in.mPath = path;
        in.mLines.push_back(Line(0, 444, 900, 444, 0));
        World world;
        world.mBrewery = true;
        Entity gas = MakeEntity(EntityKind::eLaughingGas, 2000, 425, 340, 753, 442);
        gas.mSwitch = 202;
        world.mEntities.push_back(gas);
        Entity lever = MakeEntity(EntityKind::eLever, 1001, 100, 420, 124, 444);
        lever.mSwitch = 202;
        lever.mOp = 2;
        world.mEntities.push_back(lever);
        Entity mud = MakeEntity(EntityKind::eMudokon, 1005, 500, 420, 524, 440);
        world.mEntities.push_back(mud);
        world.mEntities.push_back(MakeEntity(EntityKind::eGreeter, 1008, 650, 420, 674, 444));
        NavGraph g;
        g.Build(in);
        const Domain d = Domain::Build(g, world, g.NodeAt(12, 444, false), nullptr, false, true);
        return d.Text();
    };
    EXPECT_EQ(build(18), build(4));
}

TEST(BotTasks, CrouchedUnderAFlyingMineAtALedgesEndHeRollsOffIt)
{
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(0, 100, 200, 100, 0));
    in.mLines.push_back(Line(200, 200, 500, 200, 0));
    NavGraph g;
    g.Build(in);
    const BombCycle none;
    // Any fall off the ledge that lands within a grid step across: rolled off it; a fall that lands further off, not
    const s32 end = g.NodeAt(187, 100, false);
    ASSERT_GE(end, 0);
    s32 near = 0;
    for (const NavEdge& e : g.Edges())
    {
        if (e.mKind == EdgeKind::eFall && g.Nodes()[e.mFrom].mY == 100)
        {
            const bool short_ = std::abs(g.Nodes()[e.mTo].mX - g.Nodes()[e.mFrom].mX) <= NavGraph::GridStep(false);
            near += short_ ? 1 : 0;
            // no mine about: the roll is clear
            EXPECT_EQ(GoToTask::RollsOffUnderMines(g, none, e.mFrom, e), short_);
            // not from another cell
            EXPECT_FALSE(GoToTask::RollsOffUnderMines(g, none, e.mFrom == end ? g.NodeAt(162, 100, false) : end, e));
        }
        if (e.mKind == EdgeKind::eWalk && g.Nodes()[e.mFrom].mY == 100)
        {
            EXPECT_FALSE(GoToTask::RollsOffUnderMines(g, none, e.mFrom, e));
        }
    }
    EXPECT_GE(near, 1) << g.Text();
}

TEST(BotFlierFlight, AFlyingSligThatHangsStillIsThrownAtFromWhereTheGrenadeMeetsIt)
{
    const auto always = [](s32, s32) { return true; };
    const auto never = [](s32, s32) { return false; };
    for (s32 side : {-1, 1})
    {
        s32 x = 0;
        s32 y = 0;
        ASSERT_TRUE(::Bot::FlierFlight::FoeThrowPlace(2390, 335, side > 0, side, 80, always, x, y));
        EXPECT_GE(std::abs(x - 2390), 80);
        EXPECT_EQ((x - 2390) < 0, side < 0);
        bool met = false;
        for (s32 t = 3; t <= 18; t++)
        {
            s32 gx = 0;
            s32 gy = 0;
            ::Bot::FlierFlight::GrenadeAt(x, y, side > 0, t, gx, gy);
            met = met || (std::abs(gx - 2390) <= 12 && gy >= 335 - 18 && gy <= 335 + 4);
        }
        EXPECT_TRUE(met);
        EXPECT_FALSE(::Bot::FlierFlight::FoeThrowPlace(2390, 335, side > 0, side, 80, never, x, y));
    }
    // 118 off at 2272,328: no frame of the grenade meets it (why it was never thrown there)
    for (s32 t = 3; t <= 18; t++)
    {
        s32 gx = 0;
        s32 gy = 0;
        ::Bot::FlierFlight::GrenadeAt(2272, 328, false, t, gx, gy);
        EXPECT_FALSE(std::abs(gx - 2390) <= 12 && gy >= 335 - 18 && gy <= 335 + 4) << t;
    }
}

TEST(BotFlierFoe, AFoeIsHangingAfterNinetyFramesInOnePlace)
{
    EXPECT_FALSE(::Bot::FlierBombTask::FoeHangs(89));
    EXPECT_TRUE(::Bot::FlierBombTask::FoeHangs(90));
}

TEST(BotLossRewind, AFlyingSligLostWithItsSpawnerOffIsRewoundOnlyWhenItCostsMudokons)
{
    ASSERT_TRUE(::Bot::Bot::LossCostsMudokons(0, 5, 0, 8));
    ASSERT_FALSE(::Bot::Bot::LossCostsMudokons(2, 2, 0, 8));
    ASSERT_FALSE(::Bot::Bot::LossCostsMudokons(0, 5, 8, 8));
}

TEST(BotFlierFlight, FlierFlight_FoeThrowPlace_NotInFrontAtItsHeight)
{
    const auto always = [](s32, s32) { return true; };
    s32 x = 0;
    s32 y = 0;
    // foe at 2388,327 facing left, a place free to fly to anywhere: right of it (behind), or left from above its line and 100 off
    ASSERT_TRUE(::Bot::FlierFlight::FoeThrowPlace(2388, 327, true, -1, 80, always, x, y));
    EXPECT_LE(y, 327 - 40);
    EXPECT_GE(2388 - x, 100);
    ASSERT_TRUE(::Bot::FlierFlight::FoeThrowPlace(2388, 327, true, 1, 80, always, x, y));
    EXPECT_GT(x, 2388);
    // only places on its side at its height or under 100 off: none
    const auto atItsHeight = [](s32 tx, s32 ty) { return tx < 2388 && ty > 327 - 40; };
    EXPECT_FALSE(::Bot::FlierFlight::FoeThrowPlace(2388, 327, true, -1, 80, atItsHeight, x, y));
}

TEST(BotLossRewind, Bot_LossRewind_SameKillFrameGoesFurtherBack)
{
    const std::vector<s32> saves = {100, 400, 700, 1000};
    // the kill at 1010: the save at 1000 is under 20 before it, so 700
    EXPECT_EQ(::Bot::Bot::LossRewindTarget(saves, 1010, 0), 2);
    // the same frame again: one further back, and again, down to the first
    EXPECT_EQ(::Bot::Bot::LossRewindTarget(saves, 1010, 1), 1);
    EXPECT_EQ(::Bot::Bot::LossRewindTarget(saves, 1010, 2), 0);
    EXPECT_EQ(::Bot::Bot::LossRewindTarget(saves, 1010, 9), 0);
    EXPECT_EQ(::Bot::Bot::LossRewindTarget(saves, 50, 0), -1);
}

TEST(BotLossRewind, Bot_LossRewind_GoesBackToBeforeTheTaskBegan)
{
    const std::vector<s32> saves = {100, 400, 700, 1000};
    // the kill at 1010, the task began at 650: the save at 400, not 700
    EXPECT_EQ(::Bot::Bot::LossRewindTarget(saves, 1010, 0, 650), 1);
    EXPECT_EQ(::Bot::Bot::LossRewindTarget(saves, 1010, 1, 650), 0);
    // none that early: the first
    EXPECT_EQ(::Bot::Bot::LossRewindTarget(saves, 1010, 0, 50), 0);
    // not asked for: as it was
    EXPECT_EQ(::Bot::Bot::LossRewindTarget(saves, 1010, 0, 0), 2);
}

TEST(BotLossRewind, Bot_FliersGone_NotedWhenNoneWasHis)
{
    // some -> none at f=500
    EXPECT_EQ(::Bot::Bot::FliersGoneAt(0, true, false, false, 500), 500u);
    // one possessed: none gone
    EXPECT_EQ(::Bot::Bot::FliersGoneAt(0, true, false, true, 500), 0u);
    // none -> none keeps it
    EXPECT_EQ(::Bot::Bot::FliersGoneAt(500, false, false, false, 600), 500u);
    // one about again: cleared
    EXPECT_EQ(::Bot::Bot::FliersGoneAt(500, false, true, false, 600), 0u);
}

TEST(BotLossRewind, LossRewindsAreCountedByPathWhenSavingMudokons)
{
    ASSERT_EQ(::Bot::Bot::LossRewindKey(false, 5, 12), 0);
    ASSERT_EQ(::Bot::Bot::LossRewindKey(true, 5, 12), 5012);
    ASSERT_NE(::Bot::Bot::LossRewindKey(true, 5, 12), ::Bot::Bot::LossRewindKey(true, 5, 13));
}

TEST(BotBlindLead, ADropRefusedForTheSlogIsAskedAgainNotFailed)
{
    EXPECT_TRUE(::Bot::BlindEscortTask::DropIsRetried(0));
    EXPECT_TRUE(::Bot::BlindEscortTask::DropIsRetried(39));
    EXPECT_FALSE(::Bot::BlindEscortTask::DropIsRetried(40));
}

TEST(BotCheckpoint, NoCheckpointIsTakenWhileATaskHoldsThem)
{
    EXPECT_TRUE(::Bot::Bot::CheckpointsHeld(100, 102));
    EXPECT_TRUE(::Bot::Bot::CheckpointsHeld(102, 102));
    EXPECT_FALSE(::Bot::Bot::CheckpointsHeld(103, 102));
    EXPECT_FALSE(::Bot::Bot::CheckpointsHeld(0, 0));
    EXPECT_FALSE(::Bot::Bot::CheckpointsHeld(100, 0));
}

TEST(BotFloorLeg, ALegToACellHeStandsAtIsSeenForAsLongAsHeStandsThere)
{
    EXPECT_EQ(GoToTask::FloorLegAfter(40, 0), 40);
    EXPECT_EQ(GoToTask::FloorLegAfter(40, 150), 150);
    const auto camOf = [](s32 x) { return x / 375; };
    // (one walking right along 1205..1420, still on the screen before as he gets to the cell)
    GoToTask::FloorSlig f;
    f.mSlig.mX = 930;
    f.mSlig.mY = 460;
    f.mSlig.mFacingLeft = false;
    f.mSlig.mMotion = 2;
    f.mSlig.mPauseLeft = 30;
    f.mSlig.mPauseRight = 30;
    f.mSlig.mPauseLeftMax = 30;
    f.mSlig.mPauseRightMax = 30;
    f.mLeftEnd = f.mLeftSoon = 1205;
    f.mRightEnd = f.mRightSoon = 1420;
    GoToTask::FloorLeg leg;
    leg.mFromX = 1387;
    leg.mToX = 1337;
    leg.mAfter = 40;
    EXPECT_LT(GoToTask::FloorLegSeen({f}, leg, camOf), 0);
    leg.mAfter = GoToTask::FloorLegAfter(40, 150);
    EXPECT_GE(GoToTask::FloorLegSeen({f}, leg, camOf), 0);
}

TEST(BotFlierCover, AHopLostOnceIsFlownAgainWithMoreMarginAndCutOnlyAtTheThirdLoss)
{
    std::vector< ::Bot::FlierLostHop> lost;
    EXPECT_EQ(::Bot::Bot::HopLostCount(lost, 1621, 1431, 1772, 1437, 70), 0);
    lost.push_back(::Bot::FlierLostHop{1621, 1431, 1772, 1437});
    EXPECT_EQ(::Bot::Bot::HopLostCount(lost, 1621, 1431, 1772, 1437, 70), 1);
    lost.push_back(::Bot::FlierLostHop{1640, 1440, 1760, 1430});
    lost.push_back(::Bot::FlierLostHop{1621, 1431, 1772, 1437});
    EXPECT_EQ(::Bot::Bot::HopLostCount(lost, 1621, 1431, 1772, 1437, 70), 3);
    // (the other way, and one 71 off)
    EXPECT_EQ(::Bot::Bot::HopLostCount(lost, 1772, 1437, 1621, 1431, 70), 0);
    EXPECT_EQ(::Bot::Bot::HopLostCount(lost, 1640 + 71, 1431, 1772, 1437, 70), 0);
    EXPECT_EQ(::Bot::FlierBombTask::HopMargin(63, 0), 63);
    EXPECT_EQ(::Bot::FlierBombTask::HopMargin(63, 2), 123);
}

// ---- aosa h10: the Stock Yards' path 2 after h9 ----

static bool PressesBtn(const TaskStep& step, u32 btn)
{
    return step.mKind == TaskStep::Kind::ePrim && (step.mPrim.mBits & btn) != 0;
}

// AO save_all: a Slig taken over at 560 facing left, the Slig to shoot at 298, two Mudokons of the job between them (486 and 380)
static void LookOutRun(bool saves, bool mudokons, bool* spoke, bool* threwStanding, s32* throwsDucked, bool* threwLate)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = saves;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 796, 600, 796, 0));
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, in, saves, 540, 796);
    World& world = BotTestAccess::TheWorld(bot);
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 8009, 286, 756, 310, 796));
    for (const s32 x : {486, 380})
    {
        Entity m = MakeEntity(EntityKind::eMudokon, 8011 + static_cast<u32>(x), x - 12, 736, x + 12, 796);
        m.mLive = true;
        m.mLiveX = x;
        m.mLiveY = 796;
        m.mLiveTop = 738;
        if (mudokons)
        {
            world.mEntities.push_back(m);
        }
    }
    SligAt me;
    me.mX = 560;
    me.mY = 796;
    me.mPossessed = true;
    me.mFacingLeft = true;
    SligAt target;
    target.mX = 298;
    target.mY = 796;
    target.mId = 8009;
    BotTestAccess::SetSligs(bot, {me, target});
    std::unique_ptr<ClearSligTask> task = ClearSligTask::Ambush();
    task->ShootFirst(8009 + 1);
    *spoke = false;
    *threwStanding = false;
    *throwsDucked = 0;
    *threwLate = false;
    s32 spokeAt = 0;
    for (s32 i = 0; i < 160; i++)
    {
        BotTestAccess::Put(bot, 540, 796);
        const TaskStep step = task->Next(bot, "");
        const s32 now = static_cast<s32>(bot.Abe().mFrame);
        if (PressesBtn(step, Btn::eSpeak7))
        {
            if (*spoke)
            {
                break;
            }
            *spoke = true;
            spokeAt = now;
            // (down when they hear it)
            for (Entity& e : world.mEntities)
            {
                e.mLiveTop = e.mKind == EntityKind::eMudokon ? 795 : e.mLiveTop;
            }
        }
        else if (PressesBtn(step, Btn::eThrow))
        {
            if (!*spoke && mudokons && saves)
            {
                *threwStanding = true;
            }
            else if (*spoke && now >= spokeAt + 45)
            {
                *threwLate = true;
            }
            (*throwsDucked)++;
        }
        if (!mudokons || !saves)
        {
            // (fired at once, nothing to wait for)
            if (PressesBtn(step, Btn::eThrow))
            {
                break;
            }
        }
    }
}

TEST(BotAoSaves, ASligTakenOverSaysLookOutAndFiresOnlyWhileTheMudokonsInItsLineAreDown)
{
    bool spoke = false;
    bool standing = false;
    bool late = false;
    s32 ducked = 0;
    LookOutRun(true, true, &spoke, &standing, &ducked, &late);
    EXPECT_TRUE(spoke);
    EXPECT_FALSE(standing);
    EXPECT_FALSE(late);
    EXPECT_GT(ducked, 0);
    // no Mudokon in the line: fired at once
    LookOutRun(true, false, &spoke, &standing, &ducked, &late);
    EXPECT_FALSE(spoke);
    EXPECT_GT(ducked, 0);
    // not saving them: as it was, fired at once
    LookOutRun(false, true, &spoke, &standing, &ducked, &late);
    EXPECT_FALSE(spoke);
    EXPECT_GT(ducked, 0);
}

TEST(BotAoSaves, AMudokonShotByTheSligHeIsInIsNotBookedAsFate)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 796, 600, 796, 0));
    NavGraph g;
    g.Build(in);
    World world;
    const Entity mud = MakeEntity(EntityKind::eMudokon, 8011, 374, 736, 398, 796);
    SligAt slig;
    slig.mX = 560;
    slig.mY = 796;
    slig.mPossessed = true;
    world.mSligs.push_back(slig);
    EXPECT_TRUE(::Bot::Bot::SligHeIsInSees(world, g, mud));
    world.mSligs[0].mPossessed = false;
    EXPECT_FALSE(::Bot::Bot::SligHeIsInSees(world, g, mud));
    // (on another screen)
    world.mSligs[0].mPossessed = true;
    world.mSligs[0].mX = 1500;
    EXPECT_FALSE(::Bot::Bot::SligHeIsInSees(world, g, mud));
}

// AO save_all, the Stock Yards' path 2 in small: Abe on the top floor with Slig#9003 on it between him and the ledge of 317
static std::vector<std::string> ChantSpotsFrom(bool saves, s32 abeX, s32 abeY)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = saves;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mFallForgive = 240;
    in.mLines.push_back(Line(240, 214, 480, 214, 0));
    in.mLines.push_back(Line(465, 317, 590, 317, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 465, 214, 489, 313));
    NavGraph g;
    g.Build(in);
    World world;
    Entity slig = MakeEntity(EntityKind::eSlig, 9003, 388, 174, 412, 214);
    slig.mBeatMin = 330;
    slig.mBeatMax = 450;
    world.mEntities.push_back(slig);
    const s32 abe = g.NodeAt(abeX, abeY, false);
    EXPECT_GE(abe, 0);
    const Domain d = Domain::Build(g, world, abe, nullptr, false, saves);
    std::vector<std::string> names;
    for (const Goap::Action& act : d.mActions)
    {
        if (act.mName.rfind("Take over Slig#9003", 0) == 0)
        {
            names.push_back(act.mName);
        }
    }
    return names;
}

static bool HasSpotOnLedge(const std::vector<std::string>& names)
{
    for (const std::string& n : names)
    {
        if (n.find(",317") != std::string::npos)
        {
            return true;
        }
    }
    return false;
}

TEST(BotAoSaves, NoChantSpotReachedOnlyThroughTheSligsOwnBeat)
{
    // from the left end of the top floor the ledge past the Slig's beat is only got to through it
    const std::vector<std::string> shut = ChantSpotsFrom(true, 262, 214);
    EXPECT_FALSE(HasSpotOnLedge(shut));
    // from the ledge it is his own
    EXPECT_TRUE(HasSpotOnLedge(ChantSpotsFrom(true, 540, 317)));
    // not saving them: the list as it was
    EXPECT_TRUE(HasSpotOnLedge(ChantSpotsFrom(false, 262, 214)));
}

TEST(BotAoSaves, TheChantOnASligsFloorWaitsForATurnSeen)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 214, 615, 214, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eInvisibleZone, 320, 119, 425, 244));
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, in, true, 375, 214);
    BotTestAccess::TheWorld(bot).mEntities.push_back(MakeEntity(EntityKind::eSlig, 9003, 488, 174, 512, 214));
    SligAt s;
    s.mX = 500;
    s.mY = 214;
    s.mId = 9003;
    std::unique_ptr<ClearSligTask> task = ClearSligTask::Ambush();
    task->Taking(9003);
    task->OwnFloor(true);
    // (Abe is left of it: facing left is facing him)
    const bool faces[] = {false, false, true, true, false};
    for (s32 i = 0; i < 5; i++)
    {
        s.mFacingLeft = faces[i];
        BotTestAccess::SetSligs(bot, {s});
        const TaskStep step = task->Next(bot, "");
        ASSERT_EQ(step.mKind, TaskStep::Kind::ePrim);
        // the chant begins on the call it faces away after it was seen facing him, and on no other
        EXPECT_EQ(PressesBtn(step, Btn::eChant), i == 4) << i;
    }
}

TEST(BotAoSaves, AStuckRewindBooksNoMudokonDeath)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 100, 600, 100, 0));
    {
        ::Bot::Bot bot;
        BotTestAccess::Set(bot, in, true, 300, 100);
        EXPECT_EQ(BotTestAccess::PutStuckCountsBack(bot, 25, 4, 27), 25);
    }
    {
        // AE, and a run not saving them: as it was
        NavInput ae = in;
        ae.mIsAe = true;
        ::Bot::Bot bot;
        BotTestAccess::Set(bot, ae, true, 300, 100);
        EXPECT_EQ(BotTestAccess::PutStuckCountsBack(bot, 25, 4, 27), 27);
        ::Bot::Bot bot2;
        BotTestAccess::Set(bot2, in, false, 300, 100);
        EXPECT_EQ(BotTestAccess::PutStuckCountsBack(bot2, 25, 4, 27), 27);
    }
}

TEST(BotAoSaves, ABirdPortalWithItsDovesGoneIsToldFromOneWaitingOrOpen)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 100, 600, 100, 0));
    in.mFeatures.push_back(Feature(FeatureKind::ePortal, 390, 40, 430, 100));
    NavGraph g;
    g.Build(in);
    const NavFeature& portal = in.mFeatures[0];
    AbeState abe;
    abe.mX = 300;
    abe.mY = 100;
    World world;
    EXPECT_TRUE(GoToTask::DovesGone(world, g, portal, abe));
    // waiting, or opening: not gone
    RockAt idle;
    idle.mX = 410;
    idle.mY = 100;
    world.mAoPortalsIdle.push_back(idle);
    EXPECT_FALSE(GoToTask::DovesGone(world, g, portal, abe));
    world.mAoPortalsIdle.clear();
    // open: not gone
    RockAt open;
    open.mX = 410;
    open.mY = 100;
    world.mPortalsOpen.push_back(open);
    EXPECT_FALSE(GoToTask::DovesGone(world, g, portal, abe));
    world.mPortalsOpen.clear();
    // not on its screen: not known
    abe.mX = 1500;
    EXPECT_FALSE(GoToTask::DovesGone(world, g, portal, abe));
    abe.mX = 300;
    // AE: as it was
    NavInput ae = in;
    ae.mIsAe = true;
    NavGraph ga;
    ga.Build(ae);
    EXPECT_FALSE(GoToTask::DovesGone(world, ga, portal, abe));
}

// A Mudokon chanted for from a ledge over its portal (RuptureFarms' path 15, Secret Area C): the grenade that burst the claw
// on that screen scared the portal's doves off, and no chant opens it until its screen is come back to
TEST(BotAoSaves, AChantForAMudokonWhosePortalLostItsDovesGoesOffTheScreenFirst)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 100, 600, 100, 0));
    in.mLines.push_back(Line(240, 200, 600, 200, 0));
    NavGraph g;
    g.Build(in);
    const Entity portal = MakeEntity(EntityKind::eBirdPortal, 18002, 398, 176, 422, 200);
    AbeState abe;
    abe.mX = 384;
    abe.mY = 100;
    World world;
    // gone: neither waiting nor open
    EXPECT_TRUE(RescueTask::ChantPortalGone(world, g, portal, abe));
    // waiting for the chant
    RockAt idle;
    idle.mX = 410;
    idle.mY = 196;
    world.mAoPortalsIdle.push_back(idle);
    EXPECT_FALSE(RescueTask::ChantPortalGone(world, g, portal, abe));
    world.mAoPortalsIdle.clear();
    // open
    RockAt open;
    open.mX = 410;
    open.mY = 160;
    world.mPortalsOpen.push_back(open);
    EXPECT_FALSE(RescueTask::ChantPortalGone(world, g, portal, abe));
    world.mPortalsOpen.clear();
    // off its screen: not known
    abe.mX = 1500;
    EXPECT_FALSE(RescueTask::ChantPortalGone(world, g, portal, abe));
    abe.mX = 384;
    // AE: as it was
    NavInput ae = in;
    ae.mIsAe = true;
    NavGraph ga;
    ga.Build(ae);
    EXPECT_FALSE(RescueTask::ChantPortalGone(world, ga, portal, abe));
}

TEST(BotAoSaves, StuckWithNoPlanGivesUpTheMudokonsNotYetSavedAndGoesBackToThePathsFirstSave)
{
    EXPECT_EQ(::Bot::Bot::StuckBackAt(false, true, "no_plan: Leave the path"), 1);
    EXPECT_EQ(::Bot::Bot::StuckBackAt(false, true, "action_failed"), 3);
    EXPECT_EQ(::Bot::Bot::StuckBackAt(true, true, "no_plan: Leave the path"), 3);
    EXPECT_EQ(::Bot::Bot::StuckBackAt(false, false, "no_plan: Leave the path"), 3);
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 100, 600, 100, 0));
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, in, true, 300, 100);
    World& world = BotTestAccess::TheWorld(bot);
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 9006, 300, 60, 324, 100));
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 10007, 330, 60, 354, 100));
    Entity gone = MakeEntity(EntityKind::eMudokon, 8011, 360, 60, 384, 100);
    gone.mGone = true;
    world.mEntities.push_back(gone);
    BotTestAccess::GiveUpUnsavedAndPutBack(bot, 0);
    EXPECT_TRUE(BotTestAccess::GivenUp(bot, 0, 9006));
    EXPECT_TRUE(BotTestAccess::GivenUp(bot, 0, 10007));
    EXPECT_FALSE(BotTestAccess::GivenUp(bot, 0, 8011));
}

// AO save_all: what a stuck with no plan gave up on is a goal again once a switch holds that shut the way on there (an action at
// the edge of his reach needed it: the roll the lever sw84 opens), not for any other switch (a lever on his own way out, behind
// a one-way portal with nothing at the edge), and stands while he only gets back into the same dead end
TEST(BotAoSaves, AStuckGiveUpIsLiftedOnceASwitchThatShutTheWayOnThereHolds)
{
    // stuck in region 1: the roll to region 2 wants sw84, the walk to region 3 is open, the lever of sw21 is in region 3
    Domain stuck;
    stuck.mStart.Set(Key::kRegion, 1);
    stuck.mActions.push_back({"Cross roll", {{Key::kRegion, 1}, {Key::Switch(84), 1}}, {{Key::kRegion, 2}}});
    stuck.mActions.push_back({"Cross walk", {{Key::kRegion, 1}}, {{Key::kRegion, 3}}});
    stuck.mActions.push_back({"Use Lever sw21 on", {{Key::kRegion, 3}, {Key::Switch(21), 0}}, {{Key::Switch(21), 1}}});
    stuck.mActions.push_back({"Rescue Mudokon#3006", {{Key::kRegion, 2}, {Key::Mud(3006), 0}}, {{Key::Mud(3006), 1}}});
    // and a stuck behind a one-way portal: nothing at the edge of his reach
    Domain portal;
    portal.mStart.Set(Key::kRegion, 24);
    portal.mActions.push_back({"Rescue Mudokon#10002", {{Key::kRegion, 24}, {Key::Mud(10002), 0}}, {{Key::Mud(10002), 1}}});
    portal.mActions.push_back({"Use Lever sw21 on", {{Key::kRegion, 2}, {Key::Switch(21), 0}}, {{Key::Switch(21), 1}}});
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 100, 600, 100, 0));
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, in, true, 300, 100);
    World& world = BotTestAccess::TheWorld(bot);
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 3006, 300, 60, 324, 100));
    BotTestAccess::NoteStuckOpeners(bot, 0, stuck);
    EXPECT_EQ(BotTestAccess::StuckOpeners(bot, 0), (std::set<std::pair<u32, s32>>{{Key::Switch(84), 1}}));
    BotTestAccess::GiveUpUnsavedAndPutBack(bot, 0);
    // back at the path's first save: given up
    Domain now = stuck;
    BotTestAccess::StuckGoalsAgain(bot, now);
    EXPECT_TRUE(BotTestAccess::GivenUp(bot, 0, 3006));
    // the lever on his way, sw21, on: still given up
    now.mStart.Set(Key::Switch(21), 1);
    BotTestAccess::StuckGoalsAgain(bot, now);
    EXPECT_TRUE(BotTestAccess::GivenUp(bot, 0, 3006));
    // sw84 on: a goal again
    now.mStart.Set(Key::Switch(84), 1);
    BotTestAccess::StuckGoalsAgain(bot, now);
    EXPECT_FALSE(BotTestAccess::GivenUp(bot, 0, 3006));
    // stuck with no plan with sw84 on as well: given up for good, also after a rewind that puts the memory back
    Domain again = stuck;
    again.mStart.Set(Key::Switch(84), 1);
    again.mActions[0].mPre[1] = {Key::Switch(80), 1};
    BotTestAccess::NoteStuckOpeners(bot, 0, again);
    EXPECT_EQ(BotTestAccess::StuckOpeners(bot, 0), (std::set<std::pair<u32, s32>>{{Key::Switch(80), 1}}));
    BotTestAccess::GiveUpUnsavedAndPutBack(bot, 0);
    BotTestAccess::StuckGoalsAgain(bot, now);
    EXPECT_TRUE(BotTestAccess::GivenUp(bot, 0, 3006));
    // behind the one-way portal: no switch lifts it
    ::Bot::Bot inPortal;
    BotTestAccess::Set(inPortal, in, true, 300, 100);
    BotTestAccess::TheWorld(inPortal).mEntities.push_back(MakeEntity(EntityKind::eMudokon, 10002, 300, 60, 324, 100));
    BotTestAccess::NoteStuckOpeners(inPortal, 0, portal);
    EXPECT_TRUE(BotTestAccess::StuckOpeners(inPortal, 0).empty());
    BotTestAccess::GiveUpUnsavedAndPutBack(inPortal, 0);
    Domain out = portal;
    out.mStart.Set(Key::kRegion, 2);
    out.mStart.Set(Key::Switch(21), 1);
    out.mStart.Set(Key::Switch(207), 1);
    BotTestAccess::StuckGoalsAgain(inPortal, out);
    EXPECT_TRUE(BotTestAccess::GivenUp(inPortal, 0, 10002));
    // AE: as it was (no stuck give-ups to lift)
    NavInput ae = in;
    ae.mIsAe = true;
    ::Bot::Bot aeBot;
    BotTestAccess::Set(aeBot, ae, true, 300, 100);
    BotTestAccess::GiveUpGoal(aeBot, 3006);
    BotTestAccess::NoteStuckOpeners(aeBot, 0, stuck);
    BotTestAccess::StuckGoalsAgain(aeBot, now);
    EXPECT_TRUE(BotTestAccess::GivenUp(aeBot, 0, 3006));
}

// AO save_all: a Mudokon given up on in a path is not a goal again; AE and `any` as they were
TEST(BotAoSaves, AMudokonGivenUpAfterAStuckIsNotAGoalAgain)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 100, 600, 100, 0));
    const Entity given = MakeEntity(EntityKind::eMudokon, 9006, 300, 60, 324, 100);
    const Entity other = MakeEntity(EntityKind::eMudokon, 10007, 330, 60, 354, 100);
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, in, true, 300, 100);
    BotTestAccess::GiveUpGoal(bot, 9006);
    EXPECT_TRUE(BotTestAccess::SaveGoalSkipped(bot, given));
    EXPECT_FALSE(BotTestAccess::SaveGoalSkipped(bot, other));
    ::Bot::Bot any;
    BotTestAccess::Set(any, in, false, 300, 100);
    BotTestAccess::GiveUpGoal(any, 9006);
    EXPECT_FALSE(BotTestAccess::SaveGoalSkipped(any, given));
    NavInput ae = in;
    ae.mIsAe = true;
    ::Bot::Bot aeBot;
    BotTestAccess::Set(aeBot, ae, true, 300, 100);
    BotTestAccess::GiveUpGoal(aeBot, 9006);
    EXPECT_TRUE(BotTestAccess::SaveGoalSkipped(aeBot, given));
}

// AO save_all: into a hub again with one more rescued is a change, not back and forth; with nothing risen it is the same
TEST(BotAoSaves, IntoAHubAgainAfterARescueIsNotBackAndForth)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 100, 600, 100, 0));
    const auto seen = [&in](bool saves, s32 rescued, s32 killed)
    {
        ::Bot::Bot bot;
        BotTestAccess::Set(bot, in, saves, 300, 100);
        BotTestAccess::TheWorld(bot).mRescued = rescued;
        BotTestAccess::TheWorld(bot).mKilled = killed;
        return BotTestAccess::PathEntrySeen(bot);
    };
    EXPECT_EQ(seen(true, 1, 0), seen(true, 1, 0));
    EXPECT_NE(seen(true, 1, 0), seen(true, 2, 0));
    EXPECT_NE(seen(true, 1, 0), seen(true, 1, 1));
    // `any`: as today
    EXPECT_EQ(seen(false, 1, 0), seen(false, 2, 1));
}

// AO save_all: a Mudokon that can't be had says what its rescue needs, once
TEST(BotAoSaves, ACantBeHadMudokonLogsWhatItsRescueNeeds)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 100, 600, 100, 0));
    {
        ::Bot::Bot bot;
        BotTestAccess::Set(bot, in, true, 300, 100);
        const std::string log = BotTestAccess::CantBeHadDiag(bot, "Save Mudokon#4002");
        EXPECT_NE(log.find("(diag) no usable action rescues Mudokon#4002"), std::string::npos) << log;
        EXPECT_EQ(log.find("(diag)"), log.rfind("(diag)")) << log;
    }
    {
        ::Bot::Bot bot;
        BotTestAccess::Set(bot, in, false, 300, 100);
        EXPECT_EQ(BotTestAccess::CantBeHadDiag(bot, "Save Mudokon#4002").find("(diag)"), std::string::npos);
    }
}

// AO save_all: a rescue whose cheapest plan leaves no way out is planned with the way out in its goal: what the way out
// needs is done on the way
TEST(BotAoSaves, ARescueWithNoWayOutAfterIsPlannedWithTheWayOutInAo)
{
    // The cheap rescue shuts the gate the way out goes through; the dear one, after the lever, leaves it open
    const u32 kMud = 100;
    const u32 kGate = 101;
    const std::vector<Goap::Action> actions = {
        Act("rescue by the short way", {}, {{kMud, 1}, {kGate, 0}}, 10),
        Act("pull lever", {}, {{5, 1}}, 5),
        Act("rescue after the lever", {{5, 1}}, {{kMud, 1}}, 20),
        Act("exit", {{kGate, 1}}, {{Key::kExited, 1}}, 1),
    };
    Goap::State start;
    start.Set(kGate, 1);
    const Goap::Plan plain = Goap::Planner::Find(start, {{kMud, 1}}, actions);
    ASSERT_TRUE(plain.mFound);
    EXPECT_FALSE(Goap::Planner::Find(Goap::Planner::Apply(start, plain, actions), {{Key::kExited, 1}}, actions).mFound);
    const Goap::Plan with = BotTestAccess::PlanWithWayOut(start, {{kMud, 1}}, actions);
    ASSERT_TRUE(with.mFound);
    EXPECT_EQ(with.mSteps.size(), 2u);
    EXPECT_TRUE(Goap::Planner::Find(Goap::Planner::Apply(start, with, actions), {{Key::kExited, 1}}, actions).mFound);
    // No way out whatever is done: not a plan
    const std::vector<Goap::Action> none = {Act("rescue", {}, {{kMud, 1}, {kGate, 0}}, 10), Act("exit", {{kGate, 2}}, {{Key::kExited, 1}}, 1)};
    EXPECT_FALSE(BotTestAccess::PlanWithWayOut(start, {{kMud, 1}}, none).mFound);
}

// And the way out comes after the rescue in that plan: leaving first is no way out after it
TEST(BotAoSaves, TheWayOutPlannedWithARescueIsNotTakenBeforeIt)
{
    const u32 kMud = 100;
    const u32 kGate = 101;
    // The rescue shuts the gate the only exit needs: leaving first and "rescuing" after is the one plan that has both facts
    const std::vector<Goap::Action> actions = {
        Act("rescue", {}, {{kMud, 1}, {kGate, 0}}, 10),
        Act("exit", {{kGate, 1}}, {{Key::kExited, 1}}, 1),
    };
    Goap::State start;
    start.Set(kGate, 1);
    const Goap::Plan naive = Goap::Planner::Find(start, {{kMud, 1}, {Key::kExited, 1}}, actions);
    ASSERT_TRUE(naive.mFound);
    EXPECT_EQ(actions[static_cast<std::size_t>(naive.mSteps[0])].mName, "exit");
    EXPECT_FALSE(BotTestAccess::PlanWithWayOut(start, {{kMud, 1}}, actions).mFound);
    // With a lever that opens the gate again, the plan is the rescue, and the lever and the exit are for after
    std::vector<Goap::Action> more = actions;
    more.push_back(Act("open the gate again", {{kMud, 1}}, {{kGate, 1}}, 5));
    const Goap::Plan with = BotTestAccess::PlanWithWayOut(start, {{kMud, 1}}, more);
    ASSERT_TRUE(with.mFound);
    ASSERT_EQ(with.mSteps.size(), 1u);
    EXPECT_EQ(more[static_cast<std::size_t>(with.mSteps[0])].mName, "rescue");
}

// AE keeps the way out as it was planned before: the exits are not tied to the goal, so the plan that has both is taken whole
TEST(BotSaves, AeWayOutWithARescueKeepsTheExitsAsTheyAre)
{
    const u32 kMud = 100;
    const u32 kGate = 101;
    const std::vector<Goap::Action> actions = {
        Act("rescue", {}, {{kMud, 1}, {kGate, 0}}, 10),
        Act("exit", {{kGate, 1}}, {{Key::kExited, 1}}, 1),
    };
    Goap::State start;
    start.Set(kGate, 1);
    EXPECT_FALSE(BotTestAccess::PlanWithWayOut(start, {{kMud, 1}}, actions, true).mFound);
    const Goap::Plan ae = BotTestAccess::PlanWithWayOut(start, {{kMud, 1}}, actions, false);
    ASSERT_TRUE(ae.mFound);
    EXPECT_EQ(actions[static_cast<std::size_t>(ae.mSteps[0])].mName, "exit");
}

// AO save_all: down in front of a Slig that faces the landing is waited for; one that never turned in the wait is no plain
// way down any more: only with it dead, taken over from above
TEST(BotAoSaves, ASligThatNeverTurnsFromTheLandingIsTakenOverFromAbove)
{
    // The ways down onto the lower floor: plain (no Slig dead in its needs) and with the Slig dead
    const auto ways = [](bool isAe, bool neverTurns, s32& plain, s32& dead)
    {
        NavInput in;
        in.mIsAe = isAe;
        in.mSaves = true;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(240, 100, 400, 100, 0));
        in.mLines.push_back(Line(240, 200, 610, 200, 0));
        NavGraph g;
        g.Build(in);
        World world;
        world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 7000, 540, 160, 565, 200));
        SligAt slig;
        slig.mId = 7000;
        slig.mX = 552;
        slig.mY = 200;
        slig.mFacingLeft = true;
        world.mSligs.push_back(slig);
        if (neverTurns)
        {
            world.mSligNeverTurns.insert(7000);
        }
        const s32 abe = g.NodeAt(300, 100, false);
        EXPECT_GE(abe, 0);
        const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
        plain = 0;
        dead = 0;
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.find("Cross fall") != 0)
            {
                continue;
            }
            const bool needsDead = std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Mud(7000), 2}) != a.mPre.end();
            (needsDead ? dead : plain)++;
        }
    };
    s32 plain = 0;
    s32 dead = 0;
    ways(false, false, plain, dead);
    EXPECT_GT(plain, 0);
    ways(false, true, plain, dead);
    EXPECT_EQ(plain, 0);
    EXPECT_GT(dead, 0);
    // AE: as it was
    ways(true, true, plain, dead);
    EXPECT_GT(plain, 0);
}

// ... and whichever way it looks at the moment: it turns now and then
TEST(BotAoSaves, ASligThatNeverTurnsIsTakenToFaceTheLandingWhicheverWayItLooks)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 100, 400, 100, 0));
    in.mLines.push_back(Line(240, 200, 610, 200, 0));
    NavGraph g;
    g.Build(in);
    World world;
    SligAt slig;
    slig.mId = 7000;
    slig.mX = 552;
    slig.mY = 200;
    slig.mFacingLeft = false;
    world.mSligs.push_back(slig);
    const s32 from = g.NodeAt(380, 100, false);
    ASSERT_GE(from, 0);
    bool onceFacing = false;
    bool neverFacing = false;
    for (const NavEdge& e : g.Edges())
    {
        if (e.mFrom != from || e.mKind != EdgeKind::eFall)
        {
            continue;
        }
        onceFacing = onceFacing || Domain::LandsBySlig(g, world, e);
    }
    world.mSligNeverTurns.insert(7000);
    for (const NavEdge& e : g.Edges())
    {
        if (e.mFrom == from && e.mKind == EdgeKind::eFall)
        {
            neverFacing = neverFacing || Domain::LandsBySlig(g, world, e);
        }
    }
    EXPECT_FALSE(onceFacing);
    EXPECT_TRUE(neverFacing);
}

// AO save_all: a half scale portal that lets him out at full scale on a floor of its path's screens is a way through, not a way out
TEST(BotAoSaves, HalfScalePortalWithFullScaleExitIsAWayThroughInAo)
{
    const auto build = [](bool isAe, bool saves, NavGraph& g)
    {
        NavInput in;
        in.mIsAe = isAe;
        in.mSaves = saves;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(250, 100, 420, 100, 4));
        in.mLines.push_back(Line(1300, 100, 1500, 100, 0));
        NavFeature portal = Feature(FeatureKind::ePortal, 400, 70, 414, 100);
        portal.mDir = 0;
        portal.mHalf = true;
        portal.mSwitch = 1;
        portal.mCamera = 0;
        portal.mDestCamera = 1;
        in.mFeatures.push_back(portal);
        NavFeature out = Feature(FeatureKind::ePortalExit, 1350, 60, 1375, 100);
        out.mCamera = 1;
        in.mFeatures.push_back(out);
        g.Build(in);
    };
    // Saving them: an edge through the portal onto the exit's floor, and no way out of the path
    NavGraph g;
    build(false, true, g);
    const s32 to = g.NodeAt(1362, 100, false);
    ASSERT_GE(to, 0);
    bool through = false;
    for (std::size_t n = 0; n < g.Nodes().size(); n++)
    {
        through = through || FindEdge(g, static_cast<s32>(n), to, EdgeKind::ePortal) != nullptr;
    }
    EXPECT_TRUE(through);
    EXPECT_TRUE(g.Exits().empty());
    // `any`: no edge, a way out as before
    NavGraph any;
    build(false, false, any);
    const s32 anyTo = any.NodeAt(1362, 100, false);
    bool anyThrough = false;
    for (std::size_t n = 0; n < any.Nodes().size() && anyTo >= 0; n++)
    {
        anyThrough = anyThrough || FindEdge(any, static_cast<s32>(n), anyTo, EdgeKind::ePortal) != nullptr;
    }
    EXPECT_FALSE(anyThrough);
    EXPECT_FALSE(any.Exits().empty());
}

// AO save_all: what he died at in every try, sweeps and all, is ruled out in the path for good, once
TEST(BotAoSaves, DeadAtEveryMomentRulesTheActionOut)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 100, 600, 100, 0));
    const std::string action = "Lure Slig#3004 off its screen from 1514,1176";
    {
        ::Bot::Bot bot;
        BotTestAccess::Set(bot, in, true, 300, 100);
        // With no task or no save to go back to: nothing to rule out, the end as before
        ::Bot::Bot noTask;
        BotTestAccess::Set(noTask, in, true, 300, 100);
        EXPECT_FALSE(BotTestAccess::RuleOut(noTask, action, false, true));
        ::Bot::Bot noSave;
        BotTestAccess::Set(noSave, in, true, 300, 100);
        EXPECT_FALSE(BotTestAccess::RuleOut(noSave, action, true, false));
        EXPECT_FALSE(BotTestAccess::RuledOut(noSave, action));
        EXPECT_TRUE(BotTestAccess::RuleOut(bot, action, true, true));
        EXPECT_TRUE(BotTestAccess::RuledOut(bot, action));
        EXPECT_EQ(BotTestAccess::FailedCount(bot, action), 2);
        // Once: the second time it is out already, and that is the end
        EXPECT_FALSE(BotTestAccess::RuleOut(bot, action, true, true));
    }
    {
        // `any` and AE keep the old end
        ::Bot::Bot any;
        BotTestAccess::Set(any, in, false, 300, 100);
        EXPECT_FALSE(BotTestAccess::RuleOut(any, action, true, true));
        NavInput ae = in;
        ae.mIsAe = true;
        ::Bot::Bot aeBot;
        BotTestAccess::Set(aeBot, ae, true, 300, 100);
        EXPECT_FALSE(BotTestAccess::RuleOut(aeBot, action, true, true));
    }
}

// AO save_all: an action left alone for failing from one spot is gone for anyway when it is the only one that gives what it gives
TEST(BotAoSaves, TheOnlyWayToAnErrandIsGoneForAnyway)
{
    const u32 kSwitch = 207;
    const Goap::Action lever = Act("Use Lever#1005 sw207 on", {{Key::kRegion, 11}}, {{Key::Switch(static_cast<s32>(kSwitch)), 1}});
    const Goap::Action other = Act("Open the door by a Slig", {{Key::kRegion, 3}}, {{Key::Switch(static_cast<s32>(kSwitch)), 1}});
    const Goap::Action unrelated = Act("Cross a floor", {{Key::kRegion, 3}}, {{Key::kRegion, 4}});
    // The only giver: not given by another, so it is gone for once more
    EXPECT_FALSE(BotTestAccess::GivenByAnother({lever, unrelated}, lever));
    // With another giver of the same switch: left to that one
    EXPECT_TRUE(BotTestAccess::GivenByAnother({lever, other, unrelated}, lever));
    // A move between regions alone is no giver
    EXPECT_FALSE(BotTestAccess::GivenByAnother({unrelated}, lever));
}

// ---- AO save_all: the helpers of rounds 2 to 4 ----

// T3a, S: a lure runs off as the Slig comes to a stop at the end of its walk away from the way he runs: not when it has stood there a
// while (it is about to turn), and the end is the one it was seen to turn at, which a woken Slig's may be well short of its beat's
TEST(BotAoSaves, LureNotDroppedBesideTheSligsTurningEnd)
{
    // He runs left; the Slig faces right, away; beat 1289..1539, seen to walk all of it
    EXPECT_TRUE(LureSligTask::ClearToRunOff(true, true, 1539, 1289, 1539, 1289, 1539, 2));
    // Stood there a while: about to turn round
    EXPECT_FALSE(LureSligTask::ClearToRunOff(true, true, 1539, 1289, 1539, 1289, 1539, 40));
    // Not at that end: stood facing right at the other one it has just turned to face the landing
    EXPECT_FALSE(LureSligTask::ClearToRunOff(true, true, 1289, 1289, 1539, 1289, 1539, 2));
    EXPECT_FALSE(LureSligTask::ClearToRunOff(true, true, 1430, 1289, 1539, 1289, 1539, 2));
    // A woken Slig that walks 4386..4436 of a beat of 4373..4471: the end it turns at
    EXPECT_TRUE(LureSligTask::ClearToRunOff(true, true, 4436, 4373, 4471, 4386, 4436, 0));
    EXPECT_FALSE(LureSligTask::ClearToRunOff(true, true, 4386, 4373, 4471, 4386, 4436, 0));
    // Not seen to walk yet: no moment, but for one with no beat at all
    EXPECT_FALSE(LureSligTask::ClearToRunOff(true, true, 4436, 4373, 4471, 4436, 4436, 0));
    EXPECT_TRUE(LureSligTask::ClearToRunOff(true, true, 1500, 0, 0, 1500, 1500, 0));
    // The other way
    EXPECT_TRUE(LureSligTask::ClearToRunOff(true, false, 1289, 1289, 1539, 1289, 1539, 4));
    EXPECT_FALSE(LureSligTask::ClearToRunOff(true, false, 1539, 1289, 1539, 1289, 1539, 4));
    // `any` and AE keep the end-of-beat rule, whatever was seen
    EXPECT_TRUE(LureSligTask::ClearToRunOff(false, true, 1539, 1289, 1539));
    EXPECT_FALSE(LureSligTask::ClearToRunOff(false, true, 1400, 1289, 1539));
    EXPECT_FALSE(LureSligTask::ClearToRunOff(false, true, 4436, 4373, 4471, 4386, 4436, 0));
    EXPECT_TRUE(LureSligTask::ClearToRunOff(false, true, 1500, 0, 0));
}

// S: the Slig lured comes after him late: it is drawn off once it is seen off its screen, on his floor, behind him
// L2: the follower that stops off the lift's end is brought on from the platform's far end, in AO anywhere
TEST(BotAoSaves, AFollowerOffTheLiftsEndIsCalledOnFromItsFarEnd)
{
    EXPECT_TRUE(GoToTask::StepsToTheLiftsFarEnd(false, true, false));
    EXPECT_FALSE(GoToTask::StepsToTheLiftsFarEnd(false, false, false));
    // AE as before: the Barracks and the Brewery only
    EXPECT_FALSE(GoToTask::StepsToTheLiftsFarEnd(true, true, false));
    EXPECT_TRUE(GoToTask::StepsToTheLiftsFarEnd(true, true, true));
    // RuptureFarms' path 15: the lift of 9670..9744,313, the follower stopped at 9656: from 9730 its stop two cells off is 9680
    LiftAt lift;
    lift.mX1 = 9670;
    lift.mX2 = 9744;
    lift.mY = 313;
    Entity mud;
    mud.mKind = EntityKind::eMudokon;
    mud.mLive = true;
    mud.mFollowing = true;
    mud.mLiveX = 9656;
    mud.mLiveY = 313;
    EXPECT_EQ(GoToTask::OffLiftFarEnd(mud, lift, false), 9730);
    mud.mLiveX = 9681;
    EXPECT_EQ(GoToTask::OffLiftFarEnd(mud, lift, false), 0);
}

// K6: a path come into a third time with nothing changed has the ways its flying mines left no time for tried again
TEST(BotAoSaves, AThirdEntryTriesTheWaysTheFlyingMinesShutAgain)
{
    EXPECT_FALSE(BotTestAccess::ReentryForgivesMineBlocks(false, true, 2));
    EXPECT_TRUE(BotTestAccess::ReentryForgivesMineBlocks(false, true, 3));
    // Before the 4th entry, which is the end
    EXPECT_LT(3, BotTestAccess::PathEntryLimit(false, true));
    EXPECT_FALSE(BotTestAccess::ReentryForgivesMineBlocks(true, true, 3));
    EXPECT_FALSE(BotTestAccess::ReentryForgivesMineBlocks(false, false, 3));
}

// AO: the moving bombs a grenade can get are blown up first before a rescue too, not only before the door's errand (the
// Rupture Farms return's path 5: Mudokon#2010 is over the gap a moving bomb flies in, and the jumps timed past it killed him)
TEST(BotAoSaves, TheMovingBombsAreBlownUpFirstBeforeARescueToo)
{
    EXPECT_TRUE(BotTestAccess::MovingBombsFirstFor(false, "Save Mudokon#2010"));
    EXPECT_TRUE(BotTestAccess::MovingBombsFirstFor(false, "Set switch 138 for a door of another path"));
    EXPECT_FALSE(BotTestAccess::MovingBombsFirstFor(false, "Leave the path"));
    EXPECT_FALSE(BotTestAccess::MovingBombsFirstFor(true, "Save Mudokon#2010"));
}

// K8: put back to a save with a blank memory, the paths he has been in are still known as been in (AO as AE)
TEST(BotAoSaves, ThePathsBeenInAreKeptOverASaveWithABlankMemory)
{
    EXPECT_TRUE(BotTestAccess::KeepsPathsBeenOverABlankSave(true, false));
    // A save that holds its own memory puts that back
    EXPECT_FALSE(BotTestAccess::KeepsPathsBeenOverABlankSave(true, true));
    EXPECT_FALSE(BotTestAccess::KeepsPathsBeenOverABlankSave(false, false));
}

// K6b: a third entry with nothing changed lets go of what was "left until something does" in that path, and only there
TEST(BotAoSaves, AThirdEntryTriesWhatWasLeftUntilSomethingChanges)
{
    const std::pair<s32, std::size_t> r = BotTestAccess::ForgetSpotFails();
    EXPECT_EQ(r.first, 2);
    EXPECT_EQ(r.second, 1u);
    EXPECT_TRUE(BotTestAccess::ReentryForgivesMineBlocks(false, true, 3));
}

// A step of a plan the reflex off a floor (a Slig's, a Slog's) turned him back from three times in a path is given up, whether
// the run off began between steps or on the way (Bot::NoteFleeTurn): uncounted on the way, the Rupture Farms return's path 2
// went down a hoist onto an awake Slog's floor and back up for 200,000 frames
TEST(BotAoSaves, AStepTheFleeTurnsHimBackFromThreeTimesIsGivenUp)
{
    EXPECT_FALSE(BotTestAccess::FleeTurnsGiveUp(false, "Cross walk 2363,316->2338,316", 2, 0));
    EXPECT_TRUE(BotTestAccess::FleeTurnsGiveUp(false, "Cross walk 2363,316->2338,316", 3, 0));
    // allowed again after a "trying again what failed before", it is given up again at the next turn
    EXPECT_TRUE(BotTestAccess::FleeTurnsGiveUp(false, "Cross walk 2363,316->2338,316", 4, 0));
    // not twice over, not with no step, not in AE
    EXPECT_FALSE(BotTestAccess::FleeTurnsGiveUp(false, "Cross walk 2363,316->2338,316", 4, 2));
    EXPECT_FALSE(BotTestAccess::FleeTurnsGiveUp(false, "", 5, 0));
    EXPECT_FALSE(BotTestAccess::FleeTurnsGiveUp(true, "Cross walk 2363,316->2338,316", 5, 0));
}

// T3: a pull and through at once whose door is shut again before he is there is given up in that path, every way through it
TEST(BotAoSaves, ATimedPullThatMissesTwiceIsGivenUpInItsPath)
{
    EXPECT_EQ(BotTestAccess::TimedPullMissed("Use #6000 and through at once", "no route from 9806,313 (refused: ...)"), "#6000");
    // Another failure of it, and another task, are not a miss
    EXPECT_EQ(BotTestAccess::TimedPullMissed("Use #6000 and through at once", "a Slig watches"), "");
    EXPECT_EQ(BotTestAccess::TimedPullMissed("Use #6000", "no route from 9806,313"), "");
    // Every action that pulls it and goes through at once, whichever cell it falls from; not the plain pull, nor another thing's
    EXPECT_TRUE(BotTestAccess::TimedPullOf("Use PullRing#6000 sw5 on and at once Cross fall 8632,316->8657,794", "#6000"));
    EXPECT_TRUE(BotTestAccess::TimedPullOf("Use PullRing#6000 sw5 off and at once Cross walk 8632,316->8657,316", "#6000"));
    EXPECT_FALSE(BotTestAccess::TimedPullOf("Use PullRing#6000 sw5 on", "#6000"));
    EXPECT_FALSE(BotTestAccess::TimedPullOf("Use Lever#3002 sw15 on and at once Cross fall 3537,313->3537,695", "#6000"));
    EXPECT_FALSE(BotTestAccess::TimedPullOf("Use Lever#3002 sw15 on and at once Cross fall 6000,313->6000,695", "#600"));
}

// K7: two goals that undo each other with nothing changed are put in order, the Mudokon's held back
TEST(BotAoSaves, TwoGoalsThatUndoEachOtherArePutInOrder)
{
    const auto at = [](const char* goal, s32 node, u64 seen)
    {
        ::Bot::GoalStart s;
        s.mGoal = goal;
        s.mNode = node;
        s.mSeen = seen;
        return s;
    };
    std::vector<::Bot::GoalStart> starts;
    for (s32 k = 0; k < 3; k++)
    {
        starts.push_back(at("Save Mudokon#18001", 10, 7));
        EXPECT_FALSE(BotTestAccess::GoalsPingPong(starts));
        starts.push_back(at("Stock up on grenades before leaving", 20, 7));
        EXPECT_EQ(BotTestAccess::GoalsPingPong(starts), k == 2);
    }
    // Something changed in between (a rock taken, a Mudokon saved): not it
    starts[3].mSeen = 8;
    EXPECT_FALSE(BotTestAccess::GoalsPingPong(starts));
    starts[3].mSeen = 7;
    // Set out on from another cell: not it
    starts[2].mNode = 11;
    EXPECT_FALSE(BotTestAccess::GoalsPingPong(starts));
    // The Mudokon's goal is the one held back, whichever came last; two that are not Mudokons' are left
    EXPECT_EQ(BotTestAccess::GoalToHold("Save Mudokon#18001", "Stock up on grenades before leaving"), "Save Mudokon#18001");
    EXPECT_EQ(BotTestAccess::GoalToHold("Leave the path", "Save Mudokon#18001"), "Save Mudokon#18001");
    EXPECT_EQ(BotTestAccess::GoalToHold("Save Mudokon#1", "Save Mudokon#2"), "Save Mudokon#1");
    EXPECT_EQ(BotTestAccess::GoalToHold("Leave the path", "Stock up on grenades before leaving"), "");
}

// S2: a Slig that stands with its back to him is turned with a word
TEST(BotAoSaves, ASligStandingWithItsBackToHimIsHailed)
{
    // RuptureFarms' path 18: the Slig at 8582 faces right, he is at 8457
    EXPECT_TRUE(LureSligTask::BackTurnedToHim(8582, false, 0, 8457));
    // Facing him, or walking away, it is not hailed
    EXPECT_FALSE(LureSligTask::BackTurnedToHim(8582, true, 0, 8457));
    EXPECT_FALSE(LureSligTask::BackTurnedToHim(8582, false, 1, 8457));
    // He is to its right
    EXPECT_TRUE(LureSligTask::BackTurnedToHim(8582, true, 0, 8700));
    EXPECT_FALSE(LureSligTask::BackTurnedToHim(8582, false, 0, 8700));
    // Hailed, it is waited for through its turn, 600 frames at most; one never hailed that faces him is not
    EXPECT_TRUE(LureSligTask::HailedOrToHail(0, true));
    EXPECT_TRUE(LureSligTask::HailedOrToHail(8, false));
    EXPECT_FALSE(LureSligTask::HailedOrToHail(0, false));
    EXPECT_FALSE(LureSligTask::HailedOrToHail(600, true));
}

// S2: the cell to be seen from is the end of a walk that joins two screens: a cell beside it on its floor does
TEST(BotAoSaves, TheLureIsBegunBesideTheEndOfAWalkThatJoinsTwoScreens)
{
    // The walk 7783 -> 8432 sets him down at 8457
    EXPECT_TRUE(LureSligTask::BesideAJoinsEnd(8432, 316, 7783, 8457, 314));
    // The end itself is the plain goal, and cells further in are not it
    EXPECT_FALSE(LureSligTask::BesideAJoinsEnd(8432, 316, 7783, 8432, 316));
    EXPECT_FALSE(LureSligTask::BesideAJoinsEnd(8432, 316, 7783, 8507, 314));
    // Another floor
    EXPECT_FALSE(LureSligTask::BesideAJoinsEnd(8432, 316, 7783, 8457, 214));
    // Screens side by side: only the cell itself
    EXPECT_FALSE(LureSligTask::BesideAJoinsEnd(8432, 316, 8407, 8457, 316));
}

TEST(BotAoSaves, TheLuredSligIsDrawnOffOnceItIsSeenOffItsScreenBehindHim)
{
    // He ran left off screen 4 and stands a screen on at 2663,316; the Slig at 3392,317 on screen 3
    EXPECT_TRUE(LureSligTask::CameAfter(true, 4, 3, 3392, 317, 2663, 316));
    // Still on its own screen
    EXPECT_FALSE(LureSligTask::CameAfter(true, 4, 4, 4411, 316, 2663, 316));
    // Another Slig ahead of him, and one on another floor, are not it
    EXPECT_FALSE(LureSligTask::CameAfter(true, 4, 2, 2413, 316, 2663, 316));
    EXPECT_FALSE(LureSligTask::CameAfter(true, 4, 3, 3392, 214, 2663, 316));
    // Run off to the right
    EXPECT_TRUE(LureSligTask::CameAfter(false, 4, 5, 5200, 316, 5600, 316));
    EXPECT_FALSE(LureSligTask::CameAfter(false, 4, 5, 5700, 316, 5600, 316));
}

// S6a: the Scrab is 80 to 220 behind the landing, on its floor, at its scale
TEST(BotAoSaves, ScrabFightTakesTheWayDownTheScrabIsBehind)
{
    EXPECT_TRUE(ScrabFightTask::BehindTheWay(6609, 796, 6529, 796, true, 1));
    EXPECT_TRUE(ScrabFightTask::BehindTheWay(6609, 796, 6389, 796, true, 1));
    EXPECT_FALSE(ScrabFightTask::BehindTheWay(6609, 796, 6530, 796, true, 1));
    EXPECT_FALSE(ScrabFightTask::BehindTheWay(6609, 796, 6388, 796, true, 1));
    // Ahead of it, and on another floor
    EXPECT_FALSE(ScrabFightTask::BehindTheWay(6609, 796, 6700, 796, true, 1));
    EXPECT_FALSE(ScrabFightTask::BehindTheWay(6609, 796, 6529, 690, true, 1));
    // Running left, the Scrab to the right of the landing
    EXPECT_TRUE(ScrabFightTask::BehindTheWay(6509, 796, 6600, 796, false, 1));
    // Half scale doubles what it is behind
    EXPECT_FALSE(ScrabFightTask::BehindTheWay(6609, 796, 6489, 796, true, 2));
    EXPECT_TRUE(ScrabFightTask::BehindTheWay(6609, 796, 6559, 796, true, 2));
}

// S6b2: the cells of a portal's screen that don't scare its doves: none on a floor all within 75 of it, the floors above and below are in
TEST(BotAoSaves, LedToThePortalsFarSideWhenTheNearSideIsShort)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(518, 213, 774, 213, 0));
    in.mLines.push_back(Line(250, 320, 610, 320, 0));
    NavGraph g;
    g.Build(in);
    // The portal's left edge at 576, on the upper floor
    const std::vector<s32> cells = Domain::AoChantCells(g, 576, 588, 213, false);
    ASSERT_FALSE(cells.empty());
    for (const s32 c : cells)
    {
        EXPECT_GE(std::abs(g.Nodes()[static_cast<std::size_t>(c)].mY - 213), 30);
    }
    // A long floor: cells 75 or more off on both sides
    NavInput wide = in;
    wide.mLines.clear();
    wide.mLines.push_back(Line(250, 213, 610, 213, 0));
    NavGraph w;
    w.Build(wide);
    bool left = false;
    for (const s32 c : Domain::AoChantCells(w, 420, 432, 213, false))
    {
        left = left || w.Nodes()[static_cast<std::size_t>(c)].mX <= 345;
        EXPECT_GE(std::abs(w.Nodes()[static_cast<std::size_t>(c)].mX - 420), 75);
    }
    EXPECT_TRUE(left);
}

// T3b: a cell in the open under a background Slig that shoots is no cell to lure from; a cover cell or no such Slig is
TEST(BotAoSaves, LureCellNotInTheOpenToBackgroundSligs)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(250, 213, 610, 213, 0));
    NavGraph g;
    g.Build(in);
    const s32 node = g.NodeAt(400, 213, false);
    ASSERT_GE(node, 0);
    World world;
    EXPECT_TRUE(Domain::LureCellOk(g, world, node, true));
    SligAt shooter;
    shooter.mX = 500;
    shooter.mY = 250;
    shooter.mZShoot = true;
    world.mSligs.push_back(shooter);
    EXPECT_FALSE(Domain::LureCellOk(g, world, node, true));
    // `any`: as before
    EXPECT_TRUE(Domain::LureCellOk(g, world, node, false));
    // One asleep shoots nobody
    world.mSligs[0].mAsleep = true;
    EXPECT_TRUE(Domain::LureCellOk(g, world, node, true));
}

// N1: the cell a hello is said from, where its Mudokon is the nearest, is a cell of the graph and can be gone to
TEST(BotAoSaves, TheHelloCellWhereItIsTheNearestIsACellHeCanGoTo)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(250, 200, 610, 200, 0));
    NavGraph g;
    g.Build(in);
    World world;
    world.mEntities.push_back(AoTalkMud(5002, 400));
    world.mEntities.push_back(AoTalkMud(5019, 450));
    for (Entity& e : world.mEntities)
    {
        e.mLiveY = 200;
    }
    const s32 mudNode = g.NodeAt(400, 200, false);
    ASSERT_GE(mudNode, 0);
    // two cells off on the far side from the other one
    const s32 n = ::Bot::RecruitTask::AoHelloCell(g, world, mudNode, 5002, 400, 200, 0, -1, 4);
    ASSERT_GE(n, 0);
    EXPECT_LT(g.Nodes()[n].mX, 400);
    EXPECT_GE(g.Nodes()[n].mX, 325);
    std::vector<s32> way;
    EXPECT_TRUE(g.FindPath(mudNode, [n](s32 c) { return c == n; }, [&g](const NavEdge& e) -> s32 { return e.mKind == EdgeKind::eWalk ? e.mCost : -1; }, way));
    // the near side, where 5019 is the nearest: none
    EXPECT_LT(::Bot::RecruitTask::AoHelloCell(g, world, mudNode, 5002, 400, 200, 0, 1, 4), 0);
}

// The Rupture Farms return's path 9: the hello to #5000 of 3537 from 3587, the only side where it is the nearest, was 64 from
// the left edge of portal 5003 and scared its doves off each time. A hello cell is never one that scares a portal's doves.
TEST(BotAoSaves, TheHelloCellScaresNoBirdPortalsDoves)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(250, 200, 610, 200, 0));
    NavGraph g;
    g.Build(in);
    World world;
    world.mEntities.push_back(AoTalkMud(5002, 400));
    world.mEntities[0].mLiveY = 200;
    const s32 mudNode = g.NodeAt(400, 200, false);
    ASSERT_GE(mudNode, 0);
    const s32 n = ::Bot::RecruitTask::AoHelloCell(g, world, mudNode, 5002, 400, 200, 0, 1, 4);
    ASSERT_GE(n, 0);
    // a portal whose left edge is within 75 of that cell: not that one
    Entity portal = MakeEntity(EntityKind::eBirdPortal, 5003, g.Nodes()[n].mX + 64, 150, g.Nodes()[n].mX + 88, 200);
    world.mEntities.push_back(portal);
    EXPECT_LT(::Bot::RecruitTask::AoHelloCell(g, world, mudNode, 5002, 400, 200, 0, 1, 4), 0);
    // (the other side, far from it, is as before)
    EXPECT_GE(::Bot::RecruitTask::AoHelloCell(g, world, mudNode, 5002, 400, 200, 0, -1, 4), 0);
    // one gone, or of the other scale, is nothing to it
    world.mEntities[1].mGone = true;
    EXPECT_EQ(::Bot::RecruitTask::AoHelloCell(g, world, mudNode, 5002, 400, 200, 0, 1, 4), n);
    world.mEntities[1].mGone = false;
    world.mEntities[1].mHalf = true;
    EXPECT_EQ(::Bot::RecruitTask::AoHelloCell(g, world, mudNode, 5002, 400, 200, 0, 1, 4), n);
}

// A Slig in the background whose laps are not all as long has no period: how long it can't look his way is told from where it
// is on its beat, its back to him, and the most it was seen to walk a frame
TEST(BotAoSaves, ASligWithNoPeriodIsTimedByItsBackAndItsBeatsEnd)
{
    SligCycle cycle;
    u32 frame = 1;
    s32 x = 1490;
    bool left = true;
    const auto watch = [&cycle, &frame](s32 at, bool facingLeft, bool blind)
    {
        SligCycle::Seen s;
        s.mX = at;
        s.mFacingLeft = facingLeft;
        s.mBlind = blind;
        s.mMotion = blind ? 5 : 2;
        cycle.Observe(frame++, 7, {s});
    };
    // Seen only going one way: nothing known of its beat
    for (s32 k = 0; k < 20; k++)
    {
        x -= 2;
        watch(x, left, false);
    }
    EXPECT_EQ(cycle.AwayFor(1539), 0);
    // Three laps of 1308..1490 at 2 a frame, the wait at each end a frame longer every time
    for (s32 lap = 0; lap < 3; lap++)
    {
        for (; x > 1308; x -= 2)
        {
            watch(x, true, false);
        }
        for (s32 k = 0; k < 10 + lap; k++)
        {
            watch(x, k < 5, k >= 5);
        }
        for (; x < 1490; x += 2)
        {
            watch(x, false, false);
        }
        for (s32 k = 0; k < 10 + lap; k++)
        {
            watch(x, k >= 5, k >= 5);
        }
    }
    EXPECT_FALSE(cycle.Known());
    // Turning at 1490: nothing
    EXPECT_EQ(cycle.AwayFor(1539), 0);
    // On its way left from 1490: 1539 is behind it for as long as it takes to 1308
    for (x = 1490; x > 1450; x -= 2)
    {
        watch(x, true, false);
    }
    EXPECT_EQ(cycle.AwayFor(1539), (1452 - 1308) / 2);
    // and a place it walks towards is looked at now
    EXPECT_EQ(cycle.AwayFor(1320), 0);
    // Not wary, it is taken to stay as it is for good; wary, to look at 1539 from when it can have turned at 1308
    EXPECT_EQ(cycle.SeenBy(1539, 200), 0u);
    cycle.SetWary(true);
    ASSERT_GE(cycle.Watched(), s32{SligCycle::kWaryWatched});
    EXPECT_EQ(cycle.SeenBy(1539, 60), 0u);
    EXPECT_EQ(cycle.SeenBy(1539, 80), 1u);
    EXPECT_EQ(cycle.SeenBy(1320, 5), 1u);
}

// N1: nor is it a cell under a drill, or under a ceiling too low to stand under: he can't stand up and talk there
TEST(BotAoSaves, TheHelloCellIsNotOneUnderADrill)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(250, 200, 610, 200, 0));
    NavGraph g;
    g.Build(in);
    World world;
    world.mEntities.push_back(AoTalkMud(5011, 400));
    world.mEntities.push_back(AoTalkMud(5012, 500));
    for (Entity& e : world.mEntities)
    {
        e.mLiveY = 200;
    }
    const s32 mudNode = g.NodeAt(400, 200, false);
    ASSERT_GE(mudNode, 0);
    // two cells off on the far side from the other one, as before
    const s32 free = ::Bot::RecruitTask::AoHelloCell(g, world, mudNode, 5011, 400, 200, 0, -1, 4);
    ASSERT_GE(free, 0);
    // a drill at work over that cell: not from there
    world.mEntities.push_back(MakeEntity(EntityKind::eDrill, 77, g.Nodes()[free].mX - 12, 110, g.Nodes()[free].mX + 12, 190));
    SweepAt drill;
    drill.mId = 77;
    drill.mPhase = 1;
    world.mSweeps.push_back(drill);
    ASSERT_NE(world.SweepOver(g.Nodes()[free].mX, 200, false), nullptr);
    EXPECT_LT(::Bot::RecruitTask::AoHelloCell(g, world, mudNode, 5011, 400, 200, 0, -1, 4), 0);
    // a cell and a half off instead, out from under it
    const s32 nearer = ::Bot::RecruitTask::AoHelloCell(g, world, mudNode, 5011, 400, 200, 0, -1, 3);
    if (nearer >= 0)
    {
        EXPECT_EQ(world.SweepOver(g.Nodes()[nearer].mX, 200, false), nullptr);
    }
}

// L1: a ledge over a floor, the ledge's end at its left: the edges a follower steps off it by, when told "Follow me" again there
static NavGraph AoLedgeOver(s32 ledgeY, s32 floorY)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(450, ledgeY, 610, ledgeY, 0));
    in.mLines.push_back(Line(250, floorY, 610, floorY, 0));
    NavGraph g;
    g.Build(in);
    return g;
}

// A ledge at 100 that ends at a hoist's cell, 362, over a floor at 200 that ends at floorEnd; wallAt != 0: a wall there
static NavGraph AoLedgeEndHoist(s32 floorEnd, s32 wallAt)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(250, 100, 374, 100, 0));
    in.mLines.push_back(Line(250, 200, floorEnd, 200, 0));
    if (wallAt != 0)
    {
        in.mLines.push_back(Line(wallAt, 60, wallAt, 200, 1));
    }
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 350, 100, 374, 195));
    NavGraph g;
    g.Build(in);
    return g;
}

static s32 HoistDownAtAnEnd(const NavGraph& g)
{
    for (std::size_t i = 0; i < g.Edges().size(); i++)
    {
        if (g.Edges()[i].mKind == EdgeKind::eHoistDown && NavGraph::FloorEndsBy(g, g.Edges()[i].mFrom) > 0)
        {
            return static_cast<s32>(i);
        }
    }
    return -1;
}

// S3: a Mudokon at its work under a thing that is dropped on a Slig is found, to be called off it before the lure
TEST(BotAoSaves, TheMudokonUnderADropperIsFoundBeforeTheDrop)
{
    World world;
    // RuptureFarms' path 18: #6014 at 7698..7722,315, the barrel of 7731; #6013 at 7483 is clear of it
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 6014, 7698, 295, 7722, 315));
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 6013, 7471, 295, 7495, 315));
    const std::vector<u32> under = Domain::MudokonsUnderTheDrop(world, 7731, 314, false);
    ASSERT_EQ(under.size(), 1u);
    EXPECT_EQ(under[0], 6014u);
    // Another floor, another scale: none
    EXPECT_TRUE(Domain::MudokonsUnderTheDrop(world, 7731, 214, false).empty());
    EXPECT_TRUE(Domain::MudokonsUnderTheDrop(world, 7731, 314, true).empty());
    // Gone (saved): none
    world.mEntities[0].mGone = true;
    EXPECT_TRUE(Domain::MudokonsUnderTheDrop(world, 7731, 314, false).empty());
    // Called off it: told to wait once it stands two cells from him at the lever of 7508, not while it walks or is under the thing
    EXPECT_TRUE(ClearTheDropTask::ParkedClear(7558, 315, false, 7731, 314));
    EXPECT_FALSE(ClearTheDropTask::ParkedClear(7620, 315, true, 7731, 314));
    EXPECT_FALSE(ClearTheDropTask::ParkedClear(7708, 315, false, 7731, 314));
}

// A Mudokon on a ledge with a Slog asleep on the floor under it: that Slog is what its rescue wants dead first
TEST(BotAoSaves, TheSlogAsleepUnderAMudokonsLedgeIsFoundForItsRescue)
{
    World world;
    world.mAoSlogsAsleep.push_back(MakeEntity(EntityKind::eSlog, 2003, 1393, 295, 1417, 315));
    // under the ledge of 215, a cell or two along: that one
    const std::vector<u32> under = Domain::AoSleepersUnder(world, 1339, 215, false, 1024);
    ASSERT_EQ(under.size(), 1u);
    EXPECT_EQ(under[0], 2003u);
    // on its own floor, not under a ledge: none (the plain rescue's own care)
    EXPECT_TRUE(Domain::AoSleepersUnder(world, 1339, 315, false, 1024).empty());
    // two floors up, far along the floor, or on the next screen: none
    EXPECT_TRUE(Domain::AoSleepersUnder(world, 1339, 100, false, 1024).empty());
    EXPECT_TRUE(Domain::AoSleepersUnder(world, 1700, 215, false, 1024).empty());
    EXPECT_TRUE(Domain::AoSleepersUnder(world, 1000, 215, false, 1024).empty());
    // gone: none
    world.mAoSlogsAsleep[0].mGone = true;
    EXPECT_TRUE(Domain::AoSleepersUnder(world, 1339, 215, false, 1024).empty());
}

// With the ring's power a chant by a portal blows the screen's bombs: mines by the Mudokon and its portal make its rescue one without the ring
TEST(BotAoSaves, MinesByAPortalMakeTheRescueOneWithoutTheRing)
{
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eMine, 1006, 1490, 306, 1514, 316));
    world.mEntities[0].mSwitch = World::HazardSwitch(1006);
    // the Mudokon of 1443 and the portal of 1315, the mine 59 from the Mudokon
    EXPECT_TRUE(Domain::BombsByTheChant(world, 1443, 319, false, 1315));
    // a mine well past the Mudokon, on another floor or of the other size: none
    EXPECT_FALSE(Domain::BombsByTheChant(world, 1343, 319, false, 1215));
    EXPECT_FALSE(Domain::BombsByTheChant(world, 1443, 215, false, 1315));
    EXPECT_FALSE(Domain::BombsByTheChant(world, 1443, 319, true, 1315));
    // by where the chant is made from, the Mudokon far on the other side: found
    EXPECT_TRUE(Domain::BombsByTheChant(world, 2000, 319, false, 1650));
    // gone: none
    world.mEntities[0].mGone = true;
    EXPECT_FALSE(Domain::BombsByTheChant(world, 1443, 319, false, 1315));
}

// A Slig taken over that has no way on to the one it is to shoot gives that up after a few steps, not after the 3000 frames
TEST(BotAoSaves, ASligWithNoWayOnToTheOneToShootGivesItUpSoon)
{
    EXPECT_FALSE(ClearSligTask::NoWayOnIsTheEnd(2));
    EXPECT_FALSE(ClearSligTask::NoWayOnIsTheEnd(150));
    EXPECT_TRUE(ClearSligTask::NoWayOnIsTheEnd(152));
}

// A Slig taken over is walked off a ledge's end where a hoist goes down only where it comes down on the hoist's floor: it
// lands two cells out, so that floor goes on that far, or a wall stops it
TEST(BotAoSaves, ASligIsNotWalkedOffALedgesEndPastTheFloorBelow)
{
    // the floor below ends under the hoist: it would come down past it
    const NavGraph past = AoLedgeEndHoist(374, 0);
    const s32 a = HoistDownAtAnEnd(past);
    ASSERT_GE(a, 0);
    EXPECT_FALSE(Domain::SligLandsOffLedgeEnd(past, past.Edges()[a]));
    World world;
    EXPECT_LT(Domain::SligWays(past, world, false)(past.Edges()[a]), 0);
    // the floor goes on: it lands on it
    const NavGraph on = AoLedgeEndHoist(500, 0);
    const s32 b = HoistDownAtAnEnd(on);
    ASSERT_GE(b, 0);
    EXPECT_TRUE(Domain::SligLandsOffLedgeEnd(on, on.Edges()[b]));
    EXPECT_GE(Domain::SligWays(on, world, false)(on.Edges()[b]), 0);
    // or a wall a cell out stops it over the floor's end
    const NavGraph walled = AoLedgeEndHoist(374, 395);
    const s32 c = HoistDownAtAnEnd(walled);
    ASSERT_GE(c, 0);
    EXPECT_TRUE(Domain::SligLandsOffLedgeEnd(walled, walled.Edges()[c]));
    // a walk is no such edge
    for (const NavEdge& w : on.Edges())
    {
        if (w.mKind == EdgeKind::eWalk)
        {
            EXPECT_FALSE(Domain::SligLandsOffLedgeEnd(on, w));
        }
    }
}

TEST(BotAoSaves, AFollowerIsCalledOffALedgesEnd)
{
    const NavGraph g = AoLedgeOver(214, 317);
    const s32 floor = g.NodeAt(300, 317, false);
    ASSERT_GE(floor, 0);
    // the follower stands on the ledge; the floor under it is where it lands
    const s32 edge = Domain::AoStepOffEdge(g, 487, 214, false, g.Nodes()[floor].mLine);
    ASSERT_GE(edge, 0);
    const NavEdge& e = g.Edges()[edge];
    EXPECT_TRUE(Domain::AoFollowerStepsOff(g, e));
    const NavNode& from = g.Nodes()[e.mFrom];
    EXPECT_EQ(from.mY, 214);
    // from the ledge's last cell
    EXPECT_LT(g.NodeAt(from.mX - 25, 214, false, 8), 0);
    // called from the floor below, two to four cells on past where it lands, away from the ledge
    const s32 call = Domain::AoCallDownCell(g, e);
    ASSERT_GE(call, 0);
    EXPECT_EQ(g.Nodes()[call].mY, 317);
    EXPECT_LE(g.Nodes()[call].mX, from.mX - 25 - 2 * 25 + 8);
    EXPECT_GE(g.Nodes()[call].mX, from.mX - 25 - 4 * 25 - 8);
    // no walk between the two floors is such an edge
    for (const NavEdge& w : g.Edges())
    {
        if (w.mKind == EdgeKind::eWalk || w.mKind == EdgeKind::eHoistUp)
        {
            EXPECT_FALSE(Domain::AoFollowerStepsOff(g, w));
            EXPECT_LT(Domain::AoCallDownCell(g, w), 0);
        }
    }
}

TEST(BotAoSaves, AFollowerIsNotCalledOffADropOf180)
{
    // 180 down it does not live through (AO Mudokon's fall)
    const NavGraph g = AoLedgeOver(137, 317);
    const s32 floor = g.NodeAt(300, 317, false);
    ASSERT_GE(floor, 0);
    EXPECT_LT(Domain::AoStepOffEdge(g, 487, 137, false, g.Nodes()[floor].mLine), 0);
    for (const NavEdge& e : g.Edges())
    {
        EXPECT_FALSE(Domain::AoFollowerStepsOff(g, e));
    }
}

TEST(BotAoSaves, AFollowerIsNotCalledOffWhereItsFloorGoesOn)
{
    // one on the floor below has no edge down; nor is there one onto a floor that is not under the ledge's end
    const NavGraph g = AoLedgeOver(214, 317);
    const s32 ledge = g.NodeAt(500, 214, false);
    ASSERT_GE(ledge, 0);
    EXPECT_LT(Domain::AoStepOffEdge(g, 300, 317, false, g.Nodes()[ledge].mLine), 0);
    EXPECT_LT(Domain::AoStepOffEdge(g, 487, 214, false, g.Nodes()[ledge].mLine), 0);
}

// A ledge at 400 that ends at 400, a piece of floor level with it across a gap at 460..560, and a floor 379 down, a screen down
static NavGraph AoLedgeOverTheNextScreen()
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mFallForgive = 240;
    in.mLines.push_back(Line(250, 400, 400, 400, 0));
    in.mLines.push_back(Line(460, 400, 560, 400, 0));
    in.mLines.push_back(Line(250, 779, 610, 779, 0));
    NavGraph g;
    g.Build(in);
    return g;
}

TEST(BotAoSaves, AFollowerLivesALongFallWithTheGames240Forgiven)
{
    // AO Mudokon's Motion_51_Fall: 240 of a longer fall forgiven once, dead from 180 (scaled) of what is left
    EXPECT_TRUE(Domain::AoMudLivesDrop(179, false));
    EXPECT_FALSE(Domain::AoMudLivesDrop(180, false));
    EXPECT_FALSE(Domain::AoMudLivesDrop(240, false));
    EXPECT_TRUE(Domain::AoMudLivesDrop(241, false));
    EXPECT_TRUE(Domain::AoMudLivesDrop(379, false));
    EXPECT_TRUE(Domain::AoMudLivesDrop(419, false));
    EXPECT_FALSE(Domain::AoMudLivesDrop(420, false));
    EXPECT_TRUE(Domain::AoMudLivesDrop(89, true));
    EXPECT_FALSE(Domain::AoMudLivesDrop(90, true));
    EXPECT_TRUE(Domain::AoMudLivesDrop(329, true));
    EXPECT_FALSE(Domain::AoMudLivesDrop(330, true));
}

TEST(BotAoSaves, AFollowerIsCalledOffADropOntoTheNextScreenFromItsOwnScreen)
{
    const NavGraph g = AoLedgeOverTheNextScreen();
    const s32 mud = g.NodeAt(300, 400, false, 12);
    const s32 portal = g.NodeAt(587, 779, false, 12);
    ASSERT_GE(mud, 0);
    ASSERT_GE(portal, 0);
    // its way: off the ledge's right end and down onto the next screen, where it would never hear him
    const s32 edge = Domain::AoScreenDropEdge(g, mud, portal);
    ASSERT_GE(edge, 0);
    const NavEdge& e = g.Edges()[edge];
    const NavNode& end = g.Nodes()[e.mFrom];
    const NavNode& land = g.Nodes()[e.mTo];
    EXPECT_EQ(end.mLine, g.Nodes()[mud].mLine);
    EXPECT_EQ(land.mY, 779);
    EXPECT_GE(end.mX, 375);
    EXPECT_TRUE(Domain::AoFollowerStepsOff(g, e));
    EXPECT_NE(g.CameraOf(end.mX, end.mY - 5), g.CameraOf(land.mX, land.mY - 5));
    // called from the ledge's own screen, past its end the way it steps off: the floor across the gap, not the one below
    const s32 call = Domain::AoScreenDropCallCell(g, e, nullptr);
    ASSERT_GE(call, 0);
    EXPECT_EQ(g.Nodes()[call].mY, 400);
    EXPECT_GE(g.Nodes()[call].mX, 460);
    EXPECT_GE(g.Nodes()[call].mX - end.mX, 25);
    // the nearest he can get to; none if he can get to none of them (the floor below is on the other screen)
    const s32 further = Domain::AoScreenDropCallCell(g, e, [&g, call](s32 n) { return n != call; });
    ASSERT_GE(further, 0);
    EXPECT_GT(g.Nodes()[further].mX, g.Nodes()[call].mX);
    EXPECT_LT(Domain::AoScreenDropCallCell(g, e, [&g](s32 n) { return g.Nodes()[n].mY > 700; }), 0);
    // one already on the floor below has no such edge
    EXPECT_LT(Domain::AoScreenDropEdge(g, g.NodeAt(300, 779, false, 12), portal), 0);
}

// A ledge at 400 ending at 400 with nothing past it on its screen, a floor 379 down on the next screen
TEST(BotAoSaves, AFollowerIsCalledOffADropOntoTheNextScreenFromTheEndFacedBack)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mFallForgive = 240;
    in.mLines.push_back(Line(250, 400, 400, 400, 0));
    in.mLines.push_back(Line(250, 779, 610, 779, 0));
    NavGraph g;
    g.Build(in);
    const s32 mud = g.NodeAt(300, 400, false, 12);
    const s32 portal = g.NodeAt(587, 779, false, 12);
    ASSERT_GE(mud, 0);
    ASSERT_GE(portal, 0);
    const s32 edge = Domain::AoScreenDropEdge(g, mud, portal);
    ASSERT_GE(edge, 0);
    // "hang from the ledge, climb back up and say follow me": from the end itself (he faces back at it there)
    EXPECT_EQ(Domain::AoScreenDropCallCell(g, g.Edges()[edge], nullptr), g.Edges()[edge].mFrom);
    // not if he can't get to it
    EXPECT_LT(Domain::AoScreenDropCallCell(g, g.Edges()[edge], [](s32) { return false; }), 0);
}

TEST(BotAoSaves, ADropOnItsOwnScreenIsNoScreenDrop)
{
    // over a floor on the same screen it is called down from below as before (GoToTask): no screen drop
    const NavGraph g = AoLedgeOver(214, 317);
    const s32 mud = g.NodeAt(550, 214, false, 12);
    const s32 floor = g.NodeAt(300, 317, false, 12);
    ASSERT_GE(mud, 0);
    ASSERT_GE(floor, 0);
    EXPECT_LT(Domain::AoScreenDropEdge(g, mud, floor), 0);
}

// S6b2: a short floor with the portal on it, a ledge level with it across a gap, a floor below
static NavGraph AoShortPortalFloor()
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(518, 213, 610, 213, 0));
    in.mLines.push_back(Line(250, 213, 398, 213, 0));
    in.mLines.push_back(Line(250, 320, 610, 320, 0));
    NavGraph g;
    g.Build(in);
    return g;
}

TEST(BotAoSaves, AoFollowerStopsAtTheLinesEnd)
{
    const NavGraph g = AoShortPortalFloor();
    const s32 mud = g.NodeAt(600, 213, false, 12);
    ASSERT_GE(mud, 0);
    // him across the gap at 390: it walks toward his x to the end of its floor, and no further
    const s32 stop = Domain::AoFollowerStop(g, mud, 390);
    ASSERT_GE(stop, 0);
    EXPECT_EQ(g.Nodes()[stop].mLine, g.Nodes()[mud].mLine);
    EXPECT_LE(g.Nodes()[stop].mX, 545);
    EXPECT_LT(g.NodeAt(g.Nodes()[stop].mX - 25, 213, false, 8), 0);
    // him on the floor below, wherever: his floor is nothing to it
    EXPECT_EQ(Domain::AoFollowerStop(g, mud, 300), stop);
}

TEST(BotAoSaves, AoFollowerStopsTwoCellsFromHim)
{
    const NavGraph g = AoShortPortalFloor();
    const s32 mud = g.NodeAt(300, 320, false, 12);
    ASSERT_GE(mud, 0);
    // two cells off already: it stays
    EXPECT_EQ(Domain::AoFollowerStop(g, mud, g.Nodes()[mud].mX + 50), mud);
    // further: up to two cells from his x
    const s32 stop = Domain::AoFollowerStop(g, mud, g.Nodes()[mud].mX + 200);
    EXPECT_EQ(g.Nodes()[stop].mX, g.Nodes()[mud].mX + 150);
}

TEST(BotAoSaves, LedAlongItsFloorAndChantedForFromAcrossTheGapOrTheFloorBelow)
{
    const NavGraph g = AoShortPortalFloor();
    const s32 mud = g.NodeAt(600, 213, false, 12);
    ASSERT_GE(mud, 0);
    // the portal's left edge at 576: every cell of its floor is within 75 of it
    const s32 level = Domain::AoLeadByX(g, mud, 576, 588, 213, false, nullptr);
    ASSERT_GE(level, 0);
    // level with the portal first: the ledge across the gap
    EXPECT_EQ(g.Nodes()[level].mY, 213);
    EXPECT_LE(g.Nodes()[level].mX, 400);
    EXPECT_FALSE(Domain::AoDovesScared(g.Nodes()[level].mX, g.Nodes()[level].mY, 576, 213, false));
    // with no way of his onto the ledge: from the floor below
    const s32 below = Domain::AoLeadByX(g, mud, 576, 588, 213, false, [&g](s32 n) { return g.Nodes()[n].mY > 300; });
    ASSERT_GE(below, 0);
    EXPECT_EQ(g.Nodes()[below].mY, 320);
    // with no way of his to any: none
    EXPECT_LT(Domain::AoLeadByX(g, mud, 576, 588, 213, false, [](s32) { return false; }), 0);
    // nor for one whose floor is not the portal's: it never comes onto it
    const s32 other = g.NodeAt(300, 320, false, 12);
    ASSERT_GE(other, 0);
    EXPECT_LT(Domain::AoLeadByX(g, other, 576, 588, 213, false, nullptr), 0);
}

// AO: the plain lead (to a clear cell of the portal's own floor) only when he can get to that cell; else the lead by x along the
// Mudokon's floor, chanted for from under it (the Paramonian Temple's path 2, Secret A: the portal's ledge is out of his reach)
TEST(BotAoSaves, APortalFloorHeCantGetOntoIsLedToByX)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(7642, 213, 7963, 213, 0));
    in.mLines.push_back(Line(7647, 58, 7647, 245, 1));
    in.mLines.push_back(Line(7325, 313, 8025, 313, 0));
    in.mLines.push_back(Line(8311, 210, 8604, 210, 0));
    in.mLines.push_back(Line(8596, 62, 8596, 288, 1));
    NavGraph g;
    g.Build(in);
    const s32 mud = g.NodeAt(8507, 210, false, 30);
    ASSERT_GE(mud, 0);
    // he can get anywhere: the portal's floor will do
    EXPECT_LT(Domain::AoLeadByX(g, mud, 7672, 7684, 231, false, nullptr), 0);
    // only onto his floor of 313: chanted for from there
    const s32 by = Domain::AoLeadByX(g, mud, 7672, 7684, 231, false, [&g](s32 c) { return g.Nodes()[static_cast<std::size_t>(c)].mY > 300; });
    ASSERT_GE(by, 0);
    EXPECT_EQ(g.Nodes()[static_cast<std::size_t>(by)].mY, 313);
}

// AO: a Mudokon runs to its portal alone within 10 of the floor under the portal (the game's mHitY), not of the TLV's bottom
TEST(BotAoSaves, APortalsFloorIsTheFloorUnderIt)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(7642, 213, 7963, 213, 0));
    NavGraph g;
    g.Build(in);
    EXPECT_EQ(Domain::AoPortalFloorY(g, 7684, 231, false), 213);
    EXPECT_TRUE(Domain::AoRunsToPortalAlone(7733, 213, 7684, Domain::AoPortalFloorY(g, 7684, 231, false)));
    // no floor under it: its bottom
    EXPECT_EQ(Domain::AoPortalFloorY(g, 7300, 231, false), 231);
}

TEST(BotAoSaves, APortalWithRoomOnItsFloorIsLedToAsBefore)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(250, 213, 610, 213, 0));
    in.mLines.push_back(Line(250, 320, 610, 320, 0));
    NavGraph g;
    g.Build(in);
    const s32 mud = g.NodeAt(300, 213, false, 12);
    ASSERT_GE(mud, 0);
    EXPECT_LT(Domain::AoLeadByX(g, mud, 576, 588, 213, false, nullptr), 0);
}

// N1's stuck (the Stock Yards' path 6): a way the flying mines left no time for is a way again when there is no plan at all, in AO saving them
TEST(BotAoSaves, AWayTheFlyingMinesLeftNoTimeForIsTriedAgainWhenThereIsNoPlan)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(250, 236, 610, 236, 0));
    {
        ::Bot::Bot bot;
        BotTestAccess::Set(bot, in, true, 486, 236);
        bool after = true;
        EXPECT_TRUE(BotTestAccess::MineBlockThenForgive(bot, 0, 4360, &after));
        EXPECT_FALSE(after);
        // nothing blocked: nothing forgiven
        ::Bot::Bot none;
        BotTestAccess::Set(none, in, true, 486, 236);
        EXPECT_FALSE(none.ForgiveMineBlocks());
    }
    // `any`, and AE: as before
    {
        ::Bot::Bot bot;
        BotTestAccess::Set(bot, in, false, 486, 236);
        bool after = false;
        EXPECT_FALSE(BotTestAccess::MineBlockThenForgive(bot, 0, 4360, &after));
        EXPECT_TRUE(after);
        NavInput ae = in;
        ae.mIsAe = true;
        ::Bot::Bot aeBot;
        BotTestAccess::Set(aeBot, ae, true, 486, 236);
        after = false;
        EXPECT_FALSE(BotTestAccess::MineBlockThenForgive(aeBot, 0, 4360, &after));
        EXPECT_TRUE(after);
    }
}

// K4b: the plan compared with the one in hand spares the Sligs another goal needs as they are, too
TEST(BotAoSaves, TheCheaperPlanDoesNotKillTheSparedSlig)
{
    const u32 slig = Key::Mud(5004);
    const Goap::Fact sw12{Key::Switch(12), 1};
    const std::vector<Goap::Action> actions = {
        Act("grenade", {{Key::kRegion, 1}}, {{slig, 2}}, 10),
        Act("take over and pull", {{Key::kRegion, 1}, {slig, 0}}, {{slig, 2}, sw12}, 500),
        Act("rescue", {{slig, 2}}, {{Key::Mud(5002), 1}}, 20),
    };
    Goap::State start;
    start.Set(Key::kRegion, 1);
    const Goap::Fact saved{Key::Mud(5002), 1};
    const Goap::Plan fresh = Goap::Planner::Find(start, {saved}, actions);
    ASSERT_TRUE(fresh.mFound);
    const Goap::Plan spared = BotTestAccess::PlanSparing(start, {saved}, actions, fresh, {{sw12}}, {slig});
    ASSERT_TRUE(spared.mFound);
    ASSERT_EQ(spared.mSteps.size(), 2u);
    EXPECT_EQ(actions[static_cast<std::size_t>(spared.mSteps[0])].mName, "take over and pull");
}

// K5: how many entries with nothing changed are the end
TEST(BotAoSaves, BackAndForthWithNothingToTryAgainEndsAtOnce)
{
    EXPECT_EQ(BotTestAccess::PathEntryLimit(false, true), 4);
    EXPECT_EQ(BotTestAccess::PathEntryLimit(true, true), 6);
    EXPECT_EQ(BotTestAccess::PathEntryLimit(false, false), 6);
}

// K1: a rescue whose way to its portal goes through a kennel's zone needs the kennel's switch first
TEST(BotAoSaves, ARescueNeedsTheSwitchesOfItsLeadWay)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(250, 200, 610, 200, 0));
    NavFeature zone = Feature(FeatureKind::eDanger, 400, 160, 450, 210);
    zone.mA = 1;
    zone.mSwitch = World::KennelSwitch(0);
    in.mFeatures.push_back(zone);
    NavFeature portal = Feature(FeatureKind::ePortal, 560, 170, 584, 200);
    portal.mSwitch = 1;
    in.mFeatures.push_back(portal);
    NavGraph g;
    g.Build(in);
    World world;
    world.mSlogSpawners.push_back(std::array<s32, 4>{425, 200, 88, 3});
    const Entity mud = MakeEntity(EntityKind::eMudokon, 5002, 280, 160, 304, 200);
    Entity bp = MakeEntity(EntityKind::eBirdPortal, 4000, 560, 170, 584, 200);
    bp.mRescuePortal = true;
    const std::vector<Goap::Fact> needs = Domain::LeadWayKennels(g, world, mud, bp);
    ASSERT_FALSE(needs.empty());
    EXPECT_EQ(needs[0].mKey, Key::Switch(World::KennelSwitch(0)));
    EXPECT_EQ(needs[0].mValue, 1);
    // With nothing in the way: none
    NavInput clear = in;
    clear.mFeatures.erase(clear.mFeatures.begin());
    NavGraph c;
    c.Build(clear);
    EXPECT_TRUE(Domain::LeadWayKennels(c, world, mud, bp).empty());
}

// K4: a Slig another goal's plan needs as it is is not killed by this goal's plan
TEST(BotAoSaves, ASligAnotherGoalTakesOverIsNotGrenadedFirst)
{
    const u32 slig = Key::Mud(5004);
    const Goap::Fact sw13{Key::Switch(13), 1};
    const Goap::Fact kennel{Key::Switch(800000), 1};
    const Goap::Fact saved{Key::Mud(5002), 1};
    // Goal A, the switch: by a grenade at the Slig and the lever, or dearer by the Slig taken over; goal B: the rescue, which needs the kennel
    // cleared, which only the Slig taken over does
    const std::vector<Goap::Action> actions = {
        Act("grenade", {{Key::kRegion, 1}}, {{slig, 2}}, 10),
        Act("lever", {{slig, 2}}, {sw13}, 5),
        Act("take over and pull", {{Key::kRegion, 1}, {slig, 0}}, {{slig, 2}, kennel, sw13}, 50),
        Act("rescue", {kennel}, {saved}, 20),
    };
    Goap::State start;
    start.Set(Key::kRegion, 1);
    const std::set<u32> keys{slig};
    const std::vector<std::vector<Goap::Fact>> others{{saved}, {sw13}};
    const Goap::Plan grenade = Goap::Planner::Find(start, {sw13}, actions);
    ASSERT_TRUE(grenade.mFound);
    ASSERT_EQ(grenade.mSteps.size(), 2u);
    EXPECT_EQ(actions[static_cast<std::size_t>(grenade.mSteps[0])].mName, "grenade");
    // Spared: the take-over plan
    const Goap::Plan spared = BotTestAccess::PlanSparing(start, {sw13}, actions, grenade, others, keys);
    ASSERT_TRUE(spared.mFound);
    ASSERT_EQ(spared.mSteps.size(), 1u);
    EXPECT_EQ(actions[static_cast<std::size_t>(spared.mSteps[0])].mName, "take over and pull");
    // Nothing else wants the Slig as it is: the grenade stays
    const Goap::Plan kept = BotTestAccess::PlanSparing(start, {sw13}, actions, grenade, {{sw13}}, keys);
    EXPECT_EQ(kept.mSteps, grenade.mSteps);
    // Not a Slig of the plan's kills: no change
    EXPECT_EQ(BotTestAccess::PlanSparing(start, {sw13}, actions, grenade, others, {}).mSteps, grenade.mSteps);
}

// K4c: nor is it burst by a take-over that gives the other goal nothing, when another take-over gives both
TEST(BotAoSaves, ASligAnotherGoalsLeverNeedsIsNotBurstForTheRescue)
{
    const u32 slig = Key::Mud(5004);
    const Goap::Fact sw12{Key::Switch(12), 1};
    const Goap::Fact saved{Key::Mud(5002), 1};
    // The rescue wants the Slig dead: by its burst, or dearer by the take-over that pulls the lever first, which only the Slig does
    const std::vector<Goap::Action> actions = {
        Act("Take over Slig#5004 and burst it", {{Key::kRegion, 1}, {slig, 0}}, {{slig, 2}}, 10),
        Act("Take over Slig#5004 and pull Lever#5001 sw12 with it", {{Key::kRegion, 1}, {slig, 0}}, {{slig, 2}, sw12}, 50),
        Act("rescue", {{slig, 2}}, {saved}, 20),
    };
    Goap::State start;
    start.Set(Key::kRegion, 1);
    const Goap::Plan burst = Goap::Planner::Find(start, {saved}, actions);
    ASSERT_TRUE(burst.mFound);
    EXPECT_EQ(actions[static_cast<std::size_t>(burst.mSteps[0])].mName, "Take over Slig#5004 and burst it");
    const Goap::Plan spared = BotTestAccess::PlanSparing(start, {saved}, actions, burst, {{saved}, {sw12}}, {slig});
    ASSERT_TRUE(spared.mFound);
    ASSERT_EQ(spared.mSteps.size(), 2u);
    EXPECT_EQ(actions[static_cast<std::size_t>(spared.mSteps[0])].mName, "Take over Slig#5004 and pull Lever#5001 sw12 with it");
    // No goal for the lever: the burst stays
    EXPECT_EQ(BotTestAccess::PlanSparing(start, {saved}, actions, burst, {{saved}}, {slig}).mSteps, burst.mSteps);
    // And with no take-over that pulls it, the burst stays too: the lever can't be had either way
    const std::vector<Goap::Action> fewer = {actions[0], actions[2]};
    const Goap::Plan only = Goap::Planner::Find(start, {saved}, fewer);
    EXPECT_EQ(BotTestAccess::PlanSparing(start, {saved}, fewer, only, {{saved}, {sw12}}, {slig}).mSteps, only.mSteps);
}

// K4d: a Slig taken over for one lever pulls a second one too, where it is the only way to the second and another goal wants it.
// The Rupture Farms return's path 8: Abe's pull of Lever#2007 (85) given up, Slig#4003 pulled it for Mudokon#2006's rescue, and
// Lever#3003 (46, the door of path 14), which only that Slig gets to, was out of reach after it: back and forth with path 4, b91.
TEST(BotAoSaves, ASligTakenOverForOneLeverPullsTheOneOnlyItGetsToAsWell)
{
    // (the domain: an AO Slig on a floor with two levers it can walk to, taken over from a ledge above)
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mSligsPullLevers = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 315, 615, 315, 0));
    in.mLines.push_back(Line(240, 200, 340, 200, 0));
    NavGraph g;
    g.Build(in);
    relive::Path_TLV none;
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 1, 288, 275, 312, 315));
    world.mTlvs.push_back(&none);
    Entity a = MakeEntity(EntityKind::eLever, 2, 415, 285, 490, 315);
    a.mSwitch = 85;
    world.mEntities.push_back(a);
    world.mTlvs.push_back(&none);
    Entity b = MakeEntity(EntityKind::eLever, 3, 515, 285, 590, 315);
    b.mSwitch = 46;
    world.mEntities.push_back(b);
    world.mTlvs.push_back(&none);
    const s32 abe = g.NodeAt(290, 200, false);
    ASSERT_GE(abe, 0) << g.Text();
    const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
    const Goap::Action* both = nullptr;
    const Goap::Action* one = nullptr;
    for (const Goap::Action& act : d.mActions)
    {
        if (act.mName.rfind("Take over Slig#1 ", 0) == 0 && act.mName.find(" and pull Lever#2 sw85 and then Lever#3 sw46 with it") != std::string::npos)
        {
            both = &act;
        }
        if (act.mName.rfind("Take over Slig#1 ", 0) == 0 && act.mName.find(" and pull Lever#2 sw85 with it") != std::string::npos)
        {
            one = &act;
        }
    }
    ASSERT_NE(one, nullptr) << d.Text();
    ASSERT_NE(both, nullptr) << d.Text();
    EXPECT_TRUE(HasFact(both->mEffects, Key::Switch(85), 1));
    EXPECT_TRUE(HasFact(both->mEffects, Key::Switch(46), 1));
    EXPECT_TRUE(HasFact(both->mEffects, Key::Mud(1), 2));
    EXPECT_EQ(d.mSteps[both->mTag].mLever2, 4u);
    // (had only to spare the Slig: never so in a plan's start)
    EXPECT_TRUE(HasFact(both->mPre, Key::kSparing, 1));
    EXPECT_FALSE(d.mStart.Has({Key::kSparing, 1}));
    // (dearer than the one pull: a goal that wants only the first lever plans that)
    EXPECT_GT(both->mCost, one->mCost);
    // AE: as before, none
    NavInput ae = in;
    ae.mIsAe = true;
    NavGraph aeG;
    aeG.Build(ae);
    const Domain ad = Domain::Build(aeG, world, aeG.NodeAt(290, 200, false), nullptr, false, true);
    for (const Goap::Action& act : ad.mActions)
    {
        EXPECT_EQ(act.mName.find(" and then Lever#3 sw46"), std::string::npos) << act.mName;
    }

    // The plans, as path 8 had them: the rescue wants sw85; Abe's pull of it is given up; the Slig's pull of it alone leaves sw46,
    // the door's errand, with no way. Spared: the Slig pulls both.
    const u32 slig = Key::Mud(4003);
    const Goap::Fact sw85{Key::Switch(85), 1};
    const Goap::Fact sw46{Key::Switch(46), 1};
    const Goap::Fact saved{Key::Mud(2006), 1};
    const std::vector<Goap::Action> actions = {
        Act("Take over Slig#4003 from 3337,315 and pull Lever#2007 sw85 with it", {{Key::kRegion, 1}, {slig, 0}}, {{slig, 2}, sw85}, 900),
        Act("Take over Slig#4003 from 3337,315 and pull Lever#3003 sw46 with it", {{Key::kRegion, 1}, {slig, 0}}, {{slig, 2}, sw46}, 900),
        Act("Take over Slig#4003 from 3337,315 and pull Lever#2007 sw85 and then Lever#3003 sw46 with it", {{Key::kRegion, 1}, {slig, 0}, {Key::kSparing, 1}}, {{slig, 2}, sw85, sw46}, both->mCost),
        Act("Rescue Mudokon#2006", {{Key::kRegion, 1}, sw85}, {saved}, 300),
    };
    Goap::State start;
    start.Set(Key::kRegion, 1);
    const Goap::Plan fresh = Goap::Planner::Find(start, {saved}, actions);
    ASSERT_TRUE(fresh.mFound);
    EXPECT_EQ(actions[static_cast<std::size_t>(fresh.mSteps[0])].mName, "Take over Slig#4003 from 3337,315 and pull Lever#2007 sw85 with it");
    const Goap::Plan spared = BotTestAccess::PlanSparing(start, {saved}, actions, fresh, {{saved}, {sw46}}, {slig});
    ASSERT_TRUE(spared.mFound);
    ASSERT_EQ(spared.mSteps.size(), 2u);
    EXPECT_EQ(actions[static_cast<std::size_t>(spared.mSteps[0])].mName, "Take over Slig#4003 from 3337,315 and pull Lever#2007 sw85 and then Lever#3003 sw46 with it");
    // (planned for both switches otherwise, it is not had: the two pulls are one Slig's, so no plan)
    EXPECT_FALSE(Goap::Planner::Find(start, {saved, sw46}, actions).mFound);
    // (and with Abe's own pull still there, and cheap: that, the Slig kept for the errand)
    std::vector<Goap::Action> withAbe = actions;
    withAbe.push_back(Act("Use Lever#2007 sw85 on", {{Key::kRegion, 1}}, {sw85}, 200));
    const Goap::Plan own = Goap::Planner::Find(start, {saved}, withAbe);
    ASSERT_TRUE(own.mFound);
    EXPECT_EQ(withAbe[static_cast<std::size_t>(own.mSteps[0])].mName, "Use Lever#2007 sw85 on");
}

// K4e: a Slig taken over for a lever sets a kennel going (its floor open after) only where its way to the lever goes over the
// kennel's switch, not wherever it could get to that. The Rupture Farms return's path 8: Slig#4003 of the upper floor walked down to
// Lever#2007 (85) on the lower one, the kennel of 81 on the upper one was never set going, and the plan had its floor open after.
TEST(BotAoSaves, AKennelIsSetGoingByASligTakenOverOnlyWhereItsWayToTheLeverGoesOverItsSwitch)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mSligsPullLevers = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mFallForgive = 240;
    // (the upper floor, its right end over the lower one, and the kennel's switch on it left of the Slig)
    in.mLines.push_back(Line(240, 213, 515, 213, 0));
    in.mLines.push_back(Line(240, 315, 615, 315, 0));
    NavFeature zone = Feature(FeatureKind::eSwitchZone, 290, 190, 340, 214);
    zone.mSwitch = 81;
    in.mFeatures.push_back(zone);
    NavGraph g;
    g.Build(in);
    relive::Path_TLV none;
    World world;
    world.mSlogSpawners.push_back(std::array<s32, 4>{250, 213, 81, 18});
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 1, 438, 173, 462, 213));
    world.mTlvs.push_back(&none);
    // (Lever#2 on the lower floor, Lever#3 on the upper one past the switch)
    Entity low = MakeEntity(EntityKind::eLever, 2, 515, 285, 590, 315);
    low.mSwitch = 85;
    world.mEntities.push_back(low);
    world.mTlvs.push_back(&none);
    Entity high = MakeEntity(EntityKind::eLever, 3, 240, 183, 315, 213);
    high.mSwitch = 46;
    world.mEntities.push_back(high);
    world.mTlvs.push_back(&none);
    const s32 abe = g.NodeAt(265, 315, false);
    ASSERT_GE(abe, 0) << g.Text();
    const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
    const auto find = [&d](const std::string& tail) -> const Goap::Action*
    {
        for (const Goap::Action& act : d.mActions)
        {
            if (act.mName.rfind("Take over Slig#1 from ", 0) == 0 && act.mName.size() >= tail.size() && act.mName.compare(act.mName.size() - tail.size(), tail.size(), tail) == 0)
            {
                return &act;
            }
        }
        return nullptr;
    };
    const Goap::Action* toLow = find(" and pull Lever#2 sw85 with it");
    const Goap::Action* toHigh = find(" and pull Lever#3 sw46 with it");
    ASSERT_NE(toLow, nullptr) << d.Text();
    ASSERT_NE(toHigh, nullptr) << d.Text();
    const s32 kennel = World::KennelSwitch(0);
    EXPECT_FALSE(HasFact(toLow->mEffects, Key::Switch(kennel), 1)) << toLow->mName;
    EXPECT_TRUE(HasFact(toHigh->mEffects, Key::Switch(kennel), 1)) << toHigh->mName;
    // (the walk itself: down to the lower floor and along it, the switch's cells not among them)
    std::vector<s32> cells;
    ASSERT_TRUE(Domain::LeverWalkOfSlig(g, world, d.mSteps[toLow->mTag], Domain::SligNode(g, world.mEntities[0]), cells));
    for (const s32 c : cells)
    {
        EXPECT_FALSE(g.Nodes()[c].mX >= 290 && g.Nodes()[c].mX <= 340 && g.Nodes()[c].mY < 260) << g.Nodes()[c].mX << "," << g.Nodes()[c].mY;
    }
    // (a burst with no lever: as before, none)
    DomainStep burst;
    burst.mKind = StepKind::eBurstSlig;
    burst.mEntity = 1;
    EXPECT_FALSE(Domain::LeverWalkOfSlig(g, world, burst, Domain::SligNode(g, world.mEntities[0]), cells));
}

// ---- Zulag 4's Sligs that turn where they stand ----

// Two floors at 339 and 309 with a hoist of 2180 between them and a way on along the upper one
static NavInput TimerSligHoists()
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(2100, 339, 2300, 339, 0));
    in.mLines.push_back(Line(2100, 309, 2300, 309, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 2168, 309, 2192, 334));
    return in;
}

// A Slig that turns where it stands: no beat, its pauses 80 and 80
static SligAt TimerSlig(s32 y, bool facingLeft, s32 idleLeft)
{
    SligAt slig = GuardAt(2206, y, facingLeft, 0);
    slig.mIdleLeftNow = idleLeft;
    slig.mPauseLeft = 80;
    slig.mPauseRight = 80;
    slig.mSeenToTurn = true;
    return slig;
}

TEST(BotGoTo, NextHoistRule_LeavesTimerSligsToTheTimedRule)
{
    // facing him, with its pause just begun: the next hoist's rule waits for a Slig that walks a beat, not for one that has none
    SligAt timer = TimerSlig(308, true, 100);
    EXPECT_TRUE(GoToTask::NextHoistSligClear(timer, 2180));
    SligAt beat = timer;
    beat.mBeatMin = 1900;
    beat.mBeatMax = 2500;
    EXPECT_FALSE(GoToTask::NextHoistSligClear(beat, 2180));
}

TEST(BotGoTo, NextHoistRule_SligThatWaitsForANoiseIsABeatSligsCase)
{
    SligAt timer = TimerSlig(308, true, 100);
    EXPECT_TRUE(GoToTask::NextHoistSligClear(timer, 2180));
    timer.mWaitsForNoise = true;
    EXPECT_FALSE(GoToTask::NextHoistSligClear(timer, 2180));
}

TEST(BotGoTo, TimedSligsClear_SligThatWaitsForANoiseIsNotWaitedFor)
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(0, 100, 25, 100, 0));
    in.mLines.push_back(Line(100, 100, 200, 100, 0));
    NavFeature ledge = Feature(FeatureKind::eEdge, 100, 100, 124, 124);
    ledge.mA = 1;
    ledge.mDir = 1;
    in.mFeatures.push_back(ledge);
    NavGraph g;
    g.Build(in);
    const s32 from = g.NodeAt(12, 100, false);
    const s32 to = g.NodeAt(112, 100, false);
    std::vector<s32> path;
    ASSERT_TRUE(g.FindPath(from, to, nullptr, path)) << g.Text();
    World world;
    SligAt slig = TimerSlig(100, false, 0);
    slig.mX = 150;
    world.mSligs = {slig};
    std::string why;
    EXPECT_FALSE(GoToTask::TimedSligsClear(world, g, from, path, why));
    world.mSligs[0].mWaitsForNoise = true;
    EXPECT_TRUE(GoToTask::TimedSligsClear(world, g, from, path, why)) << why;
}

TEST(Bot, NoteSligTurn_SeenBothWaysThenWaitingForANoise)
{
    SligAt slig;
    slig.mIdleLeftNow = 40;
    s32 bits = 0;
    slig.mFacingLeft = true;
    BotTestAccess::NoteSligTurn(bits, slig);
    EXPECT_FALSE(slig.mSeenToTurn);
    slig.mFacingLeft = false;
    BotTestAccess::NoteSligTurn(bits, slig);
    EXPECT_TRUE(slig.mSeenToTurn);
    slig.mWaitsForNoise = true;
    slig.mIdleLeftNow = 0;
    BotTestAccess::NoteSligTurn(bits, slig);
    EXPECT_EQ(bits, 0);
    EXPECT_FALSE(slig.mSeenToTurn);
    slig.mWaitsForNoise = false;
    slig.mIdleLeftNow = 40;
    BotTestAccess::NoteSligTurn(bits, slig);
    EXPECT_FALSE(slig.mSeenToTurn);
}

TEST(BotMemory, SligsSeenToTurnGoBackWithTheSave)
{
    ::Bot::Bot bot;
    BotTestAccess::NoteSligTurned(bot, 5001, 7);
    ASSERT_TRUE(BotTestAccess::SligNoted(bot, 5001, 7));
    BotTestAccess::PutBlankMemoryBack(bot);
    EXPECT_FALSE(BotTestAccess::SligNoted(bot, 5001, 7));
}

// ---- Barracks path 1 again: through the Slig that turns where it stands ----

// ---- and look-ahead's every frame ----

TEST(BotLookahead, EveryFrameIsTriedWhenTheCeilingIsShort)
{
    Lookahead::Stretch stretch;
    stretch.mWay = Lookahead::Way::eFine;
    stretch.mNext = Lookahead::Count();
    stretch.mCeiling = 20;
    s32 delay = Lookahead::NextWay(stretch, true);
    std::vector<s32> tried;
    while (delay >= 0)
    {
        tried.push_back(delay);
        delay = Lookahead::Failed(stretch, delay + 30, 1);
    }
    EXPECT_EQ(stretch.mWay, Lookahead::Way::eEvery);
    // every frame under the ceiling, but the ones the steps of eight tried
    const std::vector<s32> want = {1, 2, 3, 4, 5, 6, 7, 9, 10, 11, 12, 13, 14, 15, 17, 18, 19};
    EXPECT_EQ(tried, want);
    EXPECT_TRUE(Lookahead::Repeats(Lookahead::Way::eEvery));
}

TEST(BotLookahead, NoEveryFramePassWithALongCeiling)
{
    Lookahead::Stretch stretch;
    stretch.mWay = Lookahead::Way::eFine;
    stretch.mNext = Lookahead::Count();
    stretch.mCeiling = Lookahead::kEveryCeiling + 1;
    EXPECT_EQ(Lookahead::NextWay(stretch, true), -1);
    // and not asked for (not saving them): none either, however short
    Lookahead::Stretch other;
    other.mWay = Lookahead::Way::eFine;
    other.mNext = Lookahead::Count();
    other.mCeiling = 20;
    EXPECT_EQ(Lookahead::NextWay(other, false), -1);
    EXPECT_EQ(other.mWay, Lookahead::Way::eFine);
}

TEST(BotLookahead, TheEveryFramePassIsNotEndedByTriesThatFailAlike)
{
    for (const bool every : {false, true})
    {
        Lookahead::Stretch stretch;
        stretch.mWay = every ? Lookahead::Way::eEvery : Lookahead::Way::eFine;
        stretch.mNext = every ? 1 : Lookahead::kWindow / Lookahead::kCoarsest;
        stretch.mCeiling = Lookahead::kEveryCeiling;
        // each failing the same 5 frames after it began, in the same place
        s32 ended = -1;
        for (s32 i = 0; i < Lookahead::kAlike + 4; i++)
        {
            const s32 next = Lookahead::Failed(stretch, stretch.mDelay + 5, 3);
            if (next < 0)
            {
                ended = i;
                break;
            }
        }
        if (every)
        {
            EXPECT_EQ(ended, -1);
        }
        else
        {
            EXPECT_EQ(ended, Lookahead::kAlike - 1);
        }
    }
}

// ---- and the drop onto a Slig's beat ----

TEST(BotGoTo, HopDown_WaitsForTheSligToBeBehindTheWayOn)
{
    // goes right from a landing at 150: a Slig to the left of it that faces left, standing or walking, is behind him
    EXPECT_TRUE(GoToTask::SligBehindWayOn(GuardAt(100, 100, true, 1), 150, false));
    EXPECT_TRUE(GoToTask::SligBehindWayOn(GuardAt(100, 100, true, 0), 150, false));
    // one that faces him, in its turn, or on the way on: not
    EXPECT_FALSE(GoToTask::SligBehindWayOn(GuardAt(100, 100, false, 1), 150, false));
    EXPECT_FALSE(GoToTask::SligBehindWayOn(GuardAt(100, 100, true, 5), 150, false));
    EXPECT_FALSE(GoToTask::SligBehindWayOn(GuardAt(200, 100, false, 1), 150, false));
    EXPECT_FALSE(GoToTask::SligBehindWayOn(GuardAt(200, 100, true, 1), 150, false));
    // and the same going left
    EXPECT_TRUE(GoToTask::SligBehindWayOn(GuardAt(200, 100, false, 1), 150, true));
    EXPECT_FALSE(GoToTask::SligBehindWayOn(GuardAt(100, 100, false, 1), 150, true));
}

TEST(BotGoTo, HopDown_QuietAskedForIsWhatTheWayNeeds)
{
    EXPECT_EQ(GoToTask::HopQuietAsked(30), 40);
    EXPECT_EQ(GoToTask::HopQuietAsked(0), 10);
    EXPECT_EQ(GoToTask::HopQuietAsked(500), 120);
    // the frames seen: up to the shadow, or off the floor
    NavInput in;
    in.mIsAe = true;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    NavInput shaded = in;
    shaded.mFeatures.push_back(Feature(FeatureKind::eInvisibleZone, 150, 52, 250, 104));
    NavGraph open;
    open.Build(in);
    NavGraph shadow;
    shadow.Build(shaded);
    std::vector<s32> openPath;
    std::vector<s32> shadowPath;
    ASSERT_TRUE(open.FindPath(open.NodeAt(12, 100, false), open.NodeAt(387, 100, false), nullptr, openPath)) << open.Text();
    ASSERT_TRUE(shadow.FindPath(shadow.NodeAt(12, 100, false), shadow.NodeAt(387, 100, false), nullptr, shadowPath)) << shadow.Text();
    const s32 inTheOpen = GoToTask::FramesSeenFrom(open, openPath, 0, false, true);
    const s32 toTheShadow = GoToTask::FramesSeenFrom(shadow, shadowPath, 0, false, true);
    EXPECT_GT(inTheOpen, 0);
    EXPECT_GT(toTheShadow, 0);
    EXPECT_LT(toTheShadow, inTheOpen);
    EXPECT_LT(GoToTask::HopQuietAsked(toTheShadow), GoToTask::HopQuietAsked(inTheOpen) + 1);
}

TEST(BotGoTo, HopDown_AfterTheCountOutGoesAsTheSligLeavesTheLandingsScreen)
{
    // the Sligs of the floor just clear of the landing (the step before they were not): down
    EXPECT_TRUE(GoToTask::HopLateGo(true, 1));
    EXPECT_FALSE(GoToTask::HopLateGo(false, 0));
    // off the landing's screen and facing away from it (the Slig to its right faces right), or behind his way on
    EXPECT_TRUE(GoToTask::SligClearOfLanding(GuardAt(1600, 980, false, 0), false, 1412, true));
    EXPECT_FALSE(GoToTask::SligClearOfLanding(GuardAt(1600, 980, true, 0), false, 1412, true));
    EXPECT_TRUE(GoToTask::SligClearOfLanding(GuardAt(1500, 980, false, 1), true, 1412, false) == false);
    EXPECT_TRUE(GoToTask::SligClearOfLanding(GuardAt(1300, 980, true, 1), true, 1412, false));
}

TEST(BotGoTo, HopDown_AfterTheCountOutNotPartWayThroughAStand)
{
    // clear for a while already: not a moment to go at
    EXPECT_FALSE(GoToTask::HopLateGo(true, 300));
    EXPECT_FALSE(GoToTask::HopLateGo(true, 599));
}

TEST(BotGoTo, HopDown_AfterTheCountOutGoesWhenNoSligHasFacedItIn600)
{
    EXPECT_TRUE(GoToTask::HopLateGo(true, 600));
    EXPECT_FALSE(GoToTask::HopLateGo(false, 600));
}

TEST(BotGoTo, HopDown_FailsOnlyWithNoSuchMomentInAFurther600)
{
    EXPECT_FALSE(GoToTask::HopWaitFails(true, true, 1199));
    EXPECT_TRUE(GoToTask::HopWaitFails(true, true, 1200));
    // any: never fails, the drop is made when the waiting is spent as ever
    EXPECT_FALSE(GoToTask::HopWaitFails(false, true, 1200));
    EXPECT_FALSE(GoToTask::HopWaitFails(true, false, 1200));
}

TEST(BotFartBomb, AFailedWalkToThePerchIsSaidAndEndsTheTaskTheSecondTime)
{
    EXPECT_FALSE(FartBombTask::FailedWalkEnds(1));
    EXPECT_TRUE(FartBombTask::FailedWalkEnds(2));
}

TEST(BotDomain, NoFartFlownFromAnAwakeSligsFloorInTheOpen)
{
    NavNode open;
    open.mY = 980;
    EXPECT_TRUE(Domain::FartStandInItsSight(open, 980, true));
    // not on its screen, on another floor, or hidden
    EXPECT_FALSE(Domain::FartStandInItsSight(open, 980, false));
    EXPECT_FALSE(Domain::FartStandInItsSight(open, 880, true));
    NavNode shade = open;
    shade.mHidden = true;
    EXPECT_FALSE(Domain::FartStandInItsSight(shade, 980, true));
}

TEST(Bot, LookGivenUpIsTakenBackAtASaveSomewhereNew)
{
    ::Bot::Bot bot;
    NavInput in;
    in.mIsAe = true;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(1800, 1400, 2000, 1400, 0));
    BotTestAccess::Set(bot, in, true, 1987, 1400);
    // not given up: nothing to take back
    EXPECT_FALSE(BotTestAccess::TakeLookBack(bot, 0, 500, 300));
    BotTestAccess::GaveUpLooking(bot, 0, 1612, 1760);
    // a save where it was given up, or a cell of it: still given up
    EXPECT_FALSE(BotTestAccess::TakeLookBack(bot, 0, 1612, 1760));
    EXPECT_TRUE(BotTestAccess::LooksGivenUp(bot, 0));
    // somewhere new, or another path's: back
    EXPECT_FALSE(BotTestAccess::TakeLookBack(bot, 7, 1987, 1400));
    EXPECT_TRUE(BotTestAccess::TakeLookBack(bot, 0, 1987, 1400));
    EXPECT_FALSE(BotTestAccess::LooksGivenUp(bot, 0));
}

TEST(BotLevel, AnErrandNoExitHereLeadsToIsDropped)
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    NavFeature door = Feature(FeatureKind::eDoor, 300, 60, 330, 100);
    door.mDestLevel = 6;
    door.mDestPath = 7;
    in.mFeatures.push_back(door);
    in.mFeatures.push_back(ExpressWell(1, 1, -1));
    NavGraph nav;
    nav.Build(in);
    World world;
    const std::set<s32> none;
    EXPECT_TRUE(BotTestAccess::ErrandOpenHere(nav, world, 7, 6, none, true));
    // the well's off side leads nowhere with its switch always on: no errand to path 1 from here
    EXPECT_FALSE(BotTestAccess::ErrandOpenHere(nav, world, 1, 6, none, true));
    EXPECT_TRUE(BotTestAccess::ErrandOpenHere(nav, world, 1, 6, none, false));
}

TEST(BotGoTo, TimedSligsClear_FromTheHang)
{
    NavGraph g;
    g.Build(TimerSligHoists());
    const s32 top = g.NodeAt(2180, 309, false);
    const s32 on = g.NodeAt(2260, 309, false);
    ASSERT_GE(top, 0) << g.Text();
    ASSERT_GE(on, 0);
    ASSERT_NE(top, on);
    std::vector<s32> path;
    ASSERT_TRUE(g.FindPath(top, on, nullptr, path)) << g.Text();
    ASSERT_FALSE(path.empty());
    World world;
    // the lower one turned away 5 frames ago with 95 left, the upper one has its back to him with 95 left
    world.mSligs = {TimerSlig(338, false, 95), TimerSlig(308, false, 95)};
    std::string why;
    EXPECT_TRUE(GoToTask::TimedSligsClear(world, g, top, path, why)) << why;
    // the upper one with its back turned for 20 more frames only: it faces him before he is across
    world.mSligs[1] = TimerSlig(308, false, 20);
    EXPECT_FALSE(GoToTask::TimedSligsClear(world, g, top, path, why));
    EXPECT_FALSE(why.empty());
}

TEST(BotGoTo, TimedSligsClear_HopOntoTheSligsFloor)
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(0, 100, 25, 100, 0));
    in.mLines.push_back(Line(100, 100, 200, 100, 0));
    NavFeature ledge = Feature(FeatureKind::eEdge, 100, 100, 124, 124);
    ledge.mA = 1;
    ledge.mDir = 1;
    in.mFeatures.push_back(ledge);
    NavGraph g;
    g.Build(in);
    const s32 from = g.NodeAt(12, 100, false);
    const s32 to = g.NodeAt(112, 100, false);
    std::vector<s32> path;
    ASSERT_TRUE(g.FindPath(from, to, nullptr, path)) << g.Text();
    ASSERT_EQ(g.Edges()[path[0]].mKind, EdgeKind::eHop);
    World world;
    SligAt slig = TimerSlig(100, true, 0);
    slig.mX = 150;
    world.mSligs = {slig};
    std::string why;
    EXPECT_FALSE(GoToTask::TimedSligsClear(world, g, from, path, why));
    // with its back to him for a long time
    world.mSligs[0] = TimerSlig(100, false, 200);
    world.mSligs[0].mX = 150;
    EXPECT_TRUE(GoToTask::TimedSligsClear(world, g, from, path, why)) << why;
}

TEST(BotGoTo, TimedWaitSpent_FailsNotGoes)
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(0, 100, 25, 100, 0));
    in.mLines.push_back(Line(100, 100, 200, 100, 0));
    NavFeature ledge = Feature(FeatureKind::eEdge, 100, 100, 124, 124);
    ledge.mA = 1;
    ledge.mDir = 1;
    in.mFeatures.push_back(ledge);
    for (const bool saves : {true, false})
    {
        ::Bot::Bot bot;
        BotTestAccess::Set(bot, in, saves, 12, 100);
        SligAt slig = TimerSlig(100, true, 0);
        slig.mX = 150;
        BotTestAccess::SetSligs(bot, {slig});
        const NavGraph& nav = bot.Nav();
        const s32 to = NodeNear(nav, 112, 100);
        ASSERT_GE(to, 0);
        GoToTask task("over the gap", [to](s32 n)
                      { return n == to; });
        bool failed = false;
        s32 waits = 0;
        for (s32 i = 0; i < 4100 && !failed; i++)
        {
            const TaskStep step = task.Next(bot, "");
            failed = step.mKind == TaskStep::Kind::eFailed && step.mWhy.find("backs never came together") != std::string::npos;
            waits += step.mKind == TaskStep::Kind::ePrim && step.mPrim.mKind == Prim::Kind::eWait ? 1 : 0;
        }
        EXPECT_EQ(failed, saves);
        if (saves)
        {
            EXPECT_GT(waits, 3000);
        }
    }
}

TEST(BotLevel, GiveUpTrip_PathOnTheWayKeepsItsMudokons)
{
    // 1 -> 2 -> 3 -> another level, with 7 a dead end off 1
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
    // entered from 1: 2 is on the way and gone through again, 7 is a dead end
    EXPECT_TRUE(BotTestAccess::TripOnTheWay(level, 2, 1));
    EXPECT_FALSE(BotTestAccess::TripOnTheWay(level, 7, 1));
    // no entry known
    EXPECT_FALSE(BotTestAccess::TripOnTheWay(level, 2, -1));
}

TEST(BotGoTo, TimedSligsClear_NotAskedToLeaveTheSligsOwnFloor)
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(0, 100, 25, 100, 0));
    in.mLines.push_back(Line(100, 100, 200, 100, 0));
    NavFeature ledge = Feature(FeatureKind::eEdge, 100, 100, 124, 124);
    ledge.mA = 1;
    ledge.mDir = 1;
    in.mFeatures.push_back(ledge);
    for (const bool hurry : {true, false})
    {
        ::Bot::Bot bot;
        BotTestAccess::Set(bot, in, true, 12, 100);
        SligAt slig = TimerSlig(100, true, 0);
        slig.mX = 150;
        BotTestAccess::SetSligs(bot, {slig});
        const s32 to = NodeNear(bot.Nav(), 112, 100);
        ASSERT_GE(to, 0);
        GoToTask task("off the floor", [to](s32 n)
                      { return n == to; });
        task.SetHurry(hurry);
        const TaskStep step = task.Next(bot, "");
        ASSERT_EQ(step.mKind, TaskStep::Kind::ePrim);
        // a Slig awake next to him sends him off at once; not in a hurry he waits for its back
        EXPECT_EQ(step.mPrim.mKind == Prim::Kind::eWait, !hurry);
    }
}

TEST(BotGoTo, TimedSligsClear_ASligNeverSeenToTurnIsNotOnATimer)
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(0, 100, 25, 100, 0));
    in.mLines.push_back(Line(100, 100, 200, 100, 0));
    NavFeature ledge = Feature(FeatureKind::eEdge, 100, 100, 124, 124);
    ledge.mA = 1;
    ledge.mDir = 1;
    in.mFeatures.push_back(ledge);
    NavGraph g;
    g.Build(in);
    const s32 from = g.NodeAt(12, 100, false);
    std::vector<s32> path;
    ASSERT_TRUE(g.FindPath(from, g.NodeAt(112, 100, false), nullptr, path)) << g.Text();
    World world;
    // no beat, never seen to turn: no back to wait for, so there is no back to wait for
    SligAt still = TimerSlig(100, true, 0);
    still.mX = 150;
    still.mSeenToTurn = false;
    world.mSligs = {still};
    std::string why;
    EXPECT_TRUE(GoToTask::TimedSligsClear(world, g, from, path, why)) << why;
    // seen to turn it is on a timer, and facing him it is waited for
    world.mSligs[0].mSeenToTurn = true;
    EXPECT_FALSE(GoToTask::TimedSligsClear(world, g, from, path, why));
}

TEST(BotRewind, LiftsSeenAreAsTheSaveHadThem)
{
    // seen at 380 since, the save had it at 200: after the rewind the stop at 200 is where it is
    World world;
    world.mLiftsSeen.push_back({804, 872, 380});
    EXPECT_TRUE(world.LiftAtStop(804, 872, 380, false));
    const std::vector<LiftAt> saved = {{804, 872, 200}};
    world.mLiftsSeen = ::Bot::Bot::LiftsAfterRewind(saved);
    EXPECT_TRUE(world.LiftAtStop(804, 872, 200, false));
    EXPECT_FALSE(world.LiftAtStop(804, 872, 380, false));
}

TEST(BotRewind, ALiftNotInTheSaveIsAtItsStart)
{
    World world;
    world.mLiftsSeen.push_back({804, 872, 380});
    world.mLiftsSeen = ::Bot::Bot::LiftsAfterRewind({});
    EXPECT_TRUE(world.mLiftsSeen.empty());
    EXPECT_TRUE(world.LiftAtStop(804, 872, 200, true));
    EXPECT_FALSE(world.LiftAtStop(804, 872, 380, false));
}

TEST(BotGoTo, LedgeWaitEndsAfter1500AndGoesNotFails)
{
    EXPECT_TRUE(GoToTask::LedgeWaitOn(100, false, 9999));
    EXPECT_TRUE(GoToTask::LedgeWaitOn(100, true, 30));
    EXPECT_FALSE(GoToTask::LedgeWaitOn(100, true, 200));
    EXPECT_FALSE(GoToTask::LedgeWaitOn(1500, false, 10));
}

TEST(BotTasks, AFollowerBehindAShutDoorIsShutAwayInAnyLevel)
{
    NavInput in;
    World world;
    Zulag13Doors(in, world);
    world.mBrewery = false;
    world.mBarracks = false;
    NavGraph g;
    g.Build(in);
    const s32 a = g.NodeAt(2337, 1260, false, 10);
    const s32 b = g.NodeAt(2362, 1260, false, 10);
    s32 open = -1;
    for (const NavEdge& e : g.Edges())
    {
        s32 sw = 0;
        s32 value = 0;
        if (e.mKind == EdgeKind::eWalk && e.mFrom == a && e.mTo == b && g.Condition(e, &sw, &value))
        {
            open = value;
        }
    }
    ASSERT_GE(open, 0);
    world.mSwitches[150] = open;
    world.mSwitches[115] = 1 - open;
    Entity mud = MakeEntity(EntityKind::eMudokon, 1, 2300, 1236, 2324, 1260);
    mud.mLive = true;
    mud.mLiveX = 2312;
    mud.mLiveY = 1260;
    const s32 abe = g.NodeAt(2612, 1260, false, 10);
    ASSERT_GE(abe, 0);
    EXPECT_TRUE(GoToTask::ShutAway(g, world, mud, abe));
    world.mSwitches[115] = open;
    EXPECT_FALSE(GoToTask::ShutAway(g, world, mud, abe));
}

TEST(BotTasks, AShrykullPortalsCountIsReadFromItsTlv)
{
    World world;
    Entity worker = MakeEntity(EntityKind::eBirdPortal, 1, 100, 100, 200, 200);
    Entity shry = worker;
    shry.mShrykullCount = 5;
    Entity none = worker;
    none.mShrykullCount = 0;
    for (const bool brewery : {true, false})
    {
        world.mBrewery = brewery;
        EXPECT_FALSE(RescueTask::ShrykullGroup(world, nullptr));
        EXPECT_FALSE(RescueTask::ShrykullGroup(world, &worker));
        EXPECT_FALSE(RescueTask::ShrykullGroup(world, &none));
        EXPECT_TRUE(RescueTask::ShrykullGroup(world, &shry));
    }
}

TEST(BotTasks, TheStandForALeversPullIsClearOfTheMinesToo)
{
    EXPECT_EQ(GoToTask::LeverDwell(true, true, 50, false), 33);
    EXPECT_EQ(GoToTask::LeverDwell(true, false, 50, false), 0);
    EXPECT_EQ(GoToTask::LeverDwell(false, true, 10, true), 22);
    EXPECT_EQ(GoToTask::LeverDwell(false, false, 30, true), 34);
}

// AE, saving them: a Slog that goes along a floor of the next screen is a hazard for the Shrykull's zap in any level, with no
// rescue chanted before a planned zap (8.6, 8.7, 8.8)
TEST(BotDomain, WithAZapPlannedNoRescueChantComesFirstInAnyLevel)
{
    for (const bool brewery : {true, false})
    {
        NavInput in;
        in.mIsAe = true;
        in.mSaves = true;
        in.mZulag7 = brewery;
        in.mLines.push_back(Line(0, 100, 749, 100, 0));
        NavGraph g;
        g.Build(in);
        World world = Zulag7Slogs();
        world.mBrewery = brewery;
        world.mShrykull = true;
        world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 9, 600, 60, 624, 100));
        world.mEntities.push_back(MakeEntity(EntityKind::eBirdPortal, 10, 700, 20, 724, 100));
        const Domain d = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr, false, true);
        bool zap = false;
        for (const Goap::Action& a : d.mActions)
        {
            zap = zap || a.mName.rfind("Zap the screen", 0) == 0;
            if (a.mName.rfind("Rescue ", 0) == 0)
            {
                EXPECT_NE(std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::kShrykull, 0}), a.mPre.end()) << a.mName;
            }
        }
        EXPECT_TRUE(zap) << brewery;
    }
}

// (9.5) the Greeters and Slogs gone are dead from the start in any level
TEST(BotDomain, GasHazardsAreClearedBeforeItsLeverInAnyLevel)
{
    for (const bool brewery : {true, false})
    {
        NavInput in;
        in.mIsAe = true;
        in.mSaves = true;
        in.mLines.push_back(Line(0, 444, 900, 444, 0));
        World world;
        world.mBrewery = brewery;
        Entity gas = MakeEntity(EntityKind::eLaughingGas, 2000, 425, 340, 753, 442);
        gas.mSwitch = 202;
        world.mEntities.push_back(gas);
        Entity lever = MakeEntity(EntityKind::eLever, 1001, 100, 420, 124, 444);
        lever.mSwitch = 202;
        lever.mOp = 2;
        world.mEntities.push_back(lever);
        world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 1005, 500, 420, 524, 440));
        Entity slog = MakeEntity(EntityKind::eSlog, 1009, 600, 420, 624, 444);
        slog.mGone = true;
        world.mEntities.push_back(slog);
        NavGraph g;
        g.Build(in);
        const Domain d = Domain::Build(g, world, g.NodeAt(12, 444, false), nullptr, false, true);
        EXPECT_EQ(d.mStart.Get(Key::Mud(1009)), 2) << brewery;
    }
}

// (13.7) a ledge a step up, two cells off the end of his floor, is caught in any level
TEST(BotNav, ALedgeAStepUpTwoCellsOffIsCaughtInAnyLevel)
{
    const auto hops = [](bool barracks, bool saves, s32 fromX)
    {
        NavInput in;
        in.mIsAe = true;
        in.mSaves = saves;
        in.mBarracks = barracks;
        in.mLines.push_back(Line(0, 100, 380, 100, 0));
        in.mLines.push_back(Line(385, 60, 700, 60, 0));
        NavFeature ledge = Feature(FeatureKind::eEdge, 385, 60, 410, 84);
        ledge.mA = 1;
        ledge.mDir = 2;
        in.mFeatures.push_back(ledge);
        NavGraph g;
        g.Build(in);
        const s32 from = g.NodeAt(fromX, 100, false);
        EXPECT_GE(from, 0);
        for (const NavEdge& e : g.Edges())
        {
            if (e.mFrom == from && e.mKind == EdgeKind::eHop && g.Nodes()[e.mTo].mY < 100)
            {
                return true;
            }
        }
        return false;
    };
    for (const bool barracks : {true, false})
    {
        EXPECT_TRUE(hops(barracks, true, 337)) << barracks;
        EXPECT_FALSE(hops(barracks, false, 337)) << barracks;
    }
}

TEST(BotTasks, AFollowerIsToldAgainEvery250FramesOfAWait)
{
    s32 last = -1;
    EXPECT_FALSE(GoToTask::LeadTalkDue(1000, last));
    EXPECT_EQ(last, 1000);
    EXPECT_FALSE(GoToTask::LeadTalkDue(1249, last));
    EXPECT_EQ(last, 1000);
    EXPECT_TRUE(GoToTask::LeadTalkDue(1250, last));
    EXPECT_EQ(last, 1250);
    // Too long since: restarted
    EXPECT_FALSE(GoToTask::LeadTalkDue(1511, last));
    EXPECT_EQ(last, 1511);
    // Due but he cannot say it: not used up
    EXPECT_FALSE(GoToTask::LeadTalkDue(1761, last, false));
    EXPECT_EQ(last, 1511);
}

TEST(BotTasks, TwoFollowersOneStoppedAreToldAllOYa)
{
    World world;
    const auto mud = [&world](u32 id, s32 x, s32 y, bool following, bool half)
    {
        Entity e = MakeEntity(EntityKind::eMudokon, id, x - 12, y - 40, x + 12, y);
        e.mLive = true;
        e.mLiveX = x;
        e.mLiveY = y;
        e.mFollowing = following;
        e.mHalf = half;
        world.mEntities.push_back(e);
    };
    mud(1, 100, 200, true, false);
    mud(2, 300, 200, false, false);
    const std::vector<u32> both{1, 2};
    EXPECT_EQ(GoToTask::StoppedFollowerBy(world, both, 200, 200, false), 2u);
    EXPECT_EQ(GoToTask::StoppedFollowerBy(world, both, 501, 200, false), 0u);
    EXPECT_EQ(GoToTask::StoppedFollowerBy(world, both, 200, 231, false), 0u);
    EXPECT_EQ(GoToTask::StoppedFollowerBy(world, both, 200, 200, true), 0u);
    world.mEntities[1].mFollowing = true;
    EXPECT_EQ(GoToTask::StoppedFollowerBy(world, both, 200, 200, false), 0u);
}

TEST(BotTasks, ABlindListenerOnAnotherFloorOfTheScreenStopsTheFollowMe)
{
    NavInput in;
    // (a gap in the upper floor under Abe's x)
    in.mLines.push_back(Line(0, 100, 150, 100, 0));
    in.mLines.push_back(Line(250, 100, 370, 100, 0));
    in.mLines.push_back(Line(0, 200, 370, 200, 0));
    NavGraph g;
    g.Build(in);
    World world;
    const auto blind = [&world](u32 id, s32 x, s32 y)
    {
        Entity e = MakeEntity(EntityKind::eMudokon, id, x - 12, y - 40, x + 12, y);
        e.mBlind = true;
        e.mLive = true;
        e.mLiveX = x;
        e.mLiveY = y;
        e.mState = 400;
        world.mEntities.push_back(e);
    };
    blind(1, 62, 100);
    EXPECT_EQ(RecruitTask::BlindListenerOffFloor(g, world, 9, 312, 200), 1u);
    // The one talked to, one level with him, not listening, gone
    EXPECT_EQ(RecruitTask::BlindListenerOffFloor(g, world, 1, 312, 200), 0u);
    EXPECT_EQ(RecruitTask::BlindListenerOffFloor(g, world, 9, 312, 105), 0u);
    world.mEntities[0].mState = 200;
    EXPECT_EQ(RecruitTask::BlindListenerOffFloor(g, world, 9, 312, 200), 0u);
    world.mEntities[0].mState = 400;
    world.mEntities[0].mGone = true;
    EXPECT_EQ(RecruitTask::BlindListenerOffFloor(g, world, 9, 312, 200), 0u);
}

TEST(BotTasks, WithAFollowerOnTheLiftTheMinesAreKeptACellOffEitherSide)
{
    World world;
    Entity e = MakeEntity(EntityKind::eMudokon, 1, 188, 160, 212, 200);
    e.mLive = true;
    e.mLiveX = 200;
    e.mLiveY = 200;
    e.mFollowing = true;
    world.mEntities.push_back(e);
    EXPECT_TRUE(GoToTask::LedOnLift(world, 280, 220));
    EXPECT_FALSE(GoToTask::LedOnLift(world, 301, 200));
    EXPECT_FALSE(GoToTask::LedOnLift(world, 200, 231));
    world.mEntities[0].mFollowing = false;
    EXPECT_FALSE(GoToTask::LedOnLift(world, 200, 200));
}

TEST(BotTasks, ALyingBoneIsLeftOnlyForASlogNoShutDoorKeepsOff)
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = true;
    in.mZulag7 = false;
    in.mLines.push_back(Line(0, 100, 749, 100, 0));
    NavFeature door = Feature(FeatureKind::eBarrier, 360, 40, 370, 100);
    door.mSolid = true;
    door.mSwitch = 50;
    door.mStartClosed = true;
    NavGraph open;
    open.Build(in);
    in.mFeatures.push_back(door);
    NavGraph shut;
    shut.Build(in);
    World world;
    world.mSwitches[50] = 0;
    SlogAt slog;
    slog.mX = 300;
    slog.mY = 100;
    world.mSlogs.push_back(slog);
    EXPECT_TRUE(GetRocksTask::SlogBy(open, world, 446, 100, false));
    EXPECT_FALSE(GetRocksTask::SlogBy(shut, world, 446, 100, false));
    world.mSlogs[0].mAsleep = true;
    EXPECT_FALSE(GetRocksTask::SlogBy(open, world, 446, 100, false));
}

// AO, saving them: a Slig alone in the background that shoots into the foreground is taken over from a cell in the
// foreground's cover and burst ("chant and explode that tiny Slig in the background", RuptureFarms' path 18, the Slig of
// 375..505,236 over the cover of 186..317). Not one that doesn't shoot into the foreground, and not from out of the cover.
TEST(BotAoSaves, ALoneBackgroundSligThatShootsIntoTheForegroundIsBurstFromACover)
{
    const auto cells = [](bool zShoot, bool ae)
    {
        NavInput in;
        in.mIsAe = ae;
        in.mSaves = true;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(150, 315, 900, 315, 0));
        in.mFeatures.push_back(Feature(FeatureKind::eZCover, 186, 121, 317, 361));
        NavGraph g;
        g.Build(in);
        World world;
        Entity slig = MakeEntity(EntityKind::eSlig, 10005, 428, 216, 452, 236);
        slig.mHalf = true;
        world.mEntities.push_back(slig);
        SligAt live;
        live.mX = 440;
        live.mY = 236;
        live.mHalf = true;
        live.mZShoot = zShoot;
        world.mSligs.push_back(live);
        const Domain domain = Domain::Build(g, world, g.NodeAt(600, 315, false), nullptr, false, true);
        std::vector<s32> xs;
        const std::string prefix = "Take over Slig#10005 and burst it from ";
        for (const Goap::Action& a : domain.mActions)
        {
            if (a.mName.rfind(prefix, 0) == 0)
            {
                xs.push_back(std::atoi(a.mName.c_str() + prefix.size()));
            }
        }
        return xs;
    };
    const std::vector<s32> xs = cells(true, false);
    ASSERT_EQ(xs.size(), 1u);
    // (in the cover with his whole box, and in from the screen's edge)
    EXPECT_GE(xs[0], 256);
    EXPECT_LE(xs[0], 317 - 13);
    EXPECT_TRUE(cells(false, false).empty());
    // (AE: as before, the Barracks' chain alone)
    EXPECT_TRUE(cells(true, true).empty());
}

// A plan that sets the switch of a Slig spawner yet to let its Slig out lets it out (and is planned after the others); one
// whose spawner is out already, or that sets another switch, or only turns it off, does not
TEST(BotSaves, APlanThatSetsOffASligSpawnerLetsItsSligOut)
{
    World world;
    Entity spawner = MakeEntity(EntityKind::eSlig, 6006, 5252, 290, 5276, 313);
    spawner.mSwitch = 171;
    world.mEntities.push_back(spawner);
    std::vector<Goap::Action> actions(3);
    actions[0].mName = "Cross walk";
    actions[1].mName = "Rescue Mudokon#8005 via BirdPortal#8004";
    actions[1].mEffects = {{Key::Switch(171), 1}};
    actions[2].mName = "Use Lever";
    actions[2].mEffects = {{Key::Switch(40), 1}, {Key::Switch(171), 0}};
    Goap::Plan rescue;
    rescue.mFound = true;
    rescue.mSteps = {0, 1};
    Goap::Plan lever;
    lever.mFound = true;
    lever.mSteps = {0, 2};
    EXPECT_TRUE(::Bot::Bot::PlanLetsOutSligs(rescue, actions, world));
    EXPECT_FALSE(::Bot::Bot::PlanLetsOutSligs(lever, actions, world));
    world.mSwitches[171] = 1;
    EXPECT_FALSE(::Bot::Bot::PlanLetsOutSligs(rescue, actions, world));
}

// AO: walks that lead to a walk into a zone that lets out a Slig to take over are gone as that step (the zone may be set off
// on the way); not walks to a zone with no Slig to take, nor a plan that starts with the zone or has another step between
TEST(BotSaves, AnAoPlansWalksIntoAZoneThatLetsOutASligToTakeOverAreThatStep)
{
    NavInput in = AoInput();
    in.mLines.push_back(Line(0, 214, 800, 214, 0));
    NavGraph g;
    g.Build(in);
    s32 walk = -1;
    for (std::size_t e = 0; e < g.Edges().size() && walk < 0; e++)
    {
        walk = g.Edges()[e].mKind == EdgeKind::eWalk ? static_cast<s32>(e) : -1;
    }
    ASSERT_GE(walk, 0);
    Domain d;
    d.mSteps.resize(4);
    d.mSteps[0].mKind = StepKind::eCross;
    d.mSteps[0].mEdge = walk;
    d.mSteps[1].mKind = StepKind::eZone;
    d.mSteps[1].mOther = 200;
    d.mSteps[1].mTarget = 6006;
    d.mSteps[2].mKind = StepKind::eZone;
    d.mSteps[2].mOther = 201;
    d.mSteps[3].mKind = StepKind::eUse;
    std::vector<Goap::Action> actions(4);
    for (std::size_t i = 0; i < actions.size(); i++)
    {
        actions[i].mTag = static_cast<s32>(i);
    }
    Goap::Plan plan;
    plan.mFound = true;
    plan.mSteps = {0, 0, 1, 3};
    EXPECT_EQ(::Bot::Bot::ZoneTakeOverAfterWalks(plan, actions, d, g), 1);
    plan.mSteps = {0, 2, 3};
    EXPECT_EQ(::Bot::Bot::ZoneTakeOverAfterWalks(plan, actions, d, g), -1);
    plan.mSteps = {1, 3};
    EXPECT_EQ(::Bot::Bot::ZoneTakeOverAfterWalks(plan, actions, d, g), -1);
    plan.mSteps = {0, 3, 1};
    EXPECT_EQ(::Bot::Bot::ZoneTakeOverAfterWalks(plan, actions, d, g), -1);
}

// One whose step takes over the Slig it lets out and is rid of it does not let it out: the Rupture Farms return's path 15, the
// zone of 181 and Slig#5008, taken over from the ledge as it comes, put last behind a way past the two Sligs it was for
TEST(BotSaves, APlanThatTakesOverTheSligItLetsOutDoesNotLetItOut)
{
    World world;
    Entity spawner = MakeEntity(EntityKind::eSlig, 5008, 6351, 291, 6375, 315);
    spawner.mSwitch = 181;
    world.mEntities.push_back(spawner);
    std::vector<Goap::Action> actions(2);
    actions[0].mName = "Walk into the zone of switch 181 at 6434,214";
    actions[0].mEffects = {{Key::Switch(181), 1}};
    actions[1].mName = "Walk into the zone of switch 181 at 6434,214, take over Slig#5008 it lets out and shoot Slig#4003 with it";
    actions[1].mEffects = {{Key::Switch(181), 1}, {Key::Mud(5008), 2}, {Key::Mud(4003), 2}};
    Goap::Plan walk;
    walk.mFound = true;
    walk.mSteps = {0};
    Goap::Plan take;
    take.mFound = true;
    take.mSteps = {1};
    EXPECT_TRUE(::Bot::Bot::PlanLetsOutSligs(walk, actions, world));
    EXPECT_FALSE(::Bot::Bot::PlanLetsOutSligs(take, actions, world));
}

// AO: a Slig sliding to a stand moves on by its speed, less 2.125 each frame, until it has none (Slig::Motion_9_SlidingToStand)
TEST(BotAoSaves, ASligSlidingToAStandComesToRestPastWhereItIs)
{
    EXPECT_EQ(::Bot::LureSligTask::SlideStopX(7742, 0), 7742);
    EXPECT_EQ(::Bot::LureSligTask::SlideStopX(7742, -2), 7740);
    // 4 + 1.875 = 5.875
    EXPECT_EQ(::Bot::LureSligTask::SlideStopX(7742, -4), 7736);
    // 9 + 6.875 + 4.75 + 2.625 + 0.5 = 23.75
    EXPECT_EQ(::Bot::LureSligTask::SlideStopX(7742, -9), 7718);
    EXPECT_EQ(::Bot::LureSligTask::SlideStopX(100, 9), 124);
}

// RuptureFarms' path 16: the Slig to take over burst already, the one it was to shoot walked off his screen. Not listed in
// World::mSligs is not dead: the take-over with nobody to take over fails, it is not done, till the game has that Slig dead.
TEST(BotAoSaves, ASligToShootThatWalkedOffTheScreenIsNotShot)
{
    const auto run = [](bool gone, bool fleeched)
    {
        ::Bot::Bot bot;
        BotTestAccess::Set(bot, SecretAreaCInSmall(false, true), true, 300, 214);
        World& world = BotTestAccess::TheWorld(bot);
        Entity b = MakeEntity(EntityKind::eSlig, 6005, 2286, 756, 2310, 796);
        b.mGone = gone;
        world.mEntities.push_back(b);
        if (fleeched)
        {
            world.mFleechKilled.insert(6005);
        }
        BotTestAccess::SetSligs(bot, {});
        std::unique_ptr<ClearSligTask> task = ClearSligTask::Ambush();
        task->ShootFirst(6005 + 1);
        // (the Slig the plan takes over, burst already: gone, not listed)
        Entity a = MakeEntity(EntityKind::eSlig, 7012, 286, 274, 310, 314);
        a.mGone = true;
        world.mEntities.push_back(a);
        task->Taking(7012);
        TaskStep step = task->Next(bot, "");
        for (s32 i = 0; i < 60 && step.mKind == TaskStep::Kind::ePrim; i++)
        {
            BotTestAccess::Put(bot, 300, 214);
            step = task->Next(bot, "");
        }
        return step;
    };
    const TaskStep alive = run(false, false);
    EXPECT_EQ(alive.mKind, TaskStep::Kind::eFailed);
    EXPECT_NE(alive.mWhy.find("shot Slig#6005"), std::string::npos) << alive.mWhy;
    EXPECT_EQ(run(true, false).mKind, TaskStep::Kind::eDone);
    EXPECT_EQ(run(false, true).mKind, TaskStep::Kind::eDone);

    // and the same of the check the task makes once the Slig he was in is gone
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 6005, 2286, 756, 2310, 796));
    std::unique_ptr<ClearSligTask> task = ClearSligTask::Ambush();
    task->ShootFirst(6005 + 1);
    EXPECT_EQ(task->Undone(world, true), "shot Slig#6005");
    EXPECT_EQ(task->Undone(world, false), "");
    world.mEntities[0].mGone = true;
    EXPECT_EQ(task->Undone(world, true), "");
}

// RuptureFarms return's path 16: "Take over Slig#2001 and burst it" with #2001 alive and off his screen. Nobody to take over
// is not the take-over done: it fails till the game has that Slig dead (it was done every 150 frames to the frame cap, x5a).
TEST(BotAoSaves, ATakeOverOfASligOffHisScreenFailsNotDone)
{
    const auto run = [](bool gone, bool fleeched)
    {
        ::Bot::Bot bot;
        BotTestAccess::Set(bot, SecretAreaCInSmall(false, true), true, 300, 214);
        World& world = BotTestAccess::TheWorld(bot);
        Entity slig = MakeEntity(EntityKind::eSlig, 2001, 2286, 756, 2310, 796);
        slig.mGone = gone;
        world.mEntities.push_back(slig);
        if (fleeched)
        {
            world.mFleechKilled.insert(2001);
        }
        BotTestAccess::SetSligs(bot, {});
        std::unique_ptr<ClearSligTask> task = ClearSligTask::Ambush();
        task->Taking(2001);
        TaskStep step = task->Next(bot, "");
        for (s32 i = 0; i < 60 && step.mKind == TaskStep::Kind::ePrim; i++)
        {
            BotTestAccess::Put(bot, 300, 214);
            step = task->Next(bot, "");
        }
        return step;
    };
    const TaskStep alive = run(false, false);
    EXPECT_EQ(alive.mKind, TaskStep::Kind::eFailed);
    EXPECT_NE(alive.mWhy.find("Slig#2001 was never his"), std::string::npos) << alive.mWhy;
    EXPECT_EQ(run(true, false).mKind, TaskStep::Kind::eDone);
    EXPECT_EQ(run(false, true).mKind, TaskStep::Kind::eDone);
}

// AO's engine holds every self-closing trap door open 20 frames, whatever its TLV says; AE uses the TLV's (at least 1)
TEST(BotAoSaves, ASelfClosingTrapDoorIsReadAsOpenTwentyFramesInAo)
{
    EXPECT_EQ(GameView::TrapDoorOpenFrames(false, 0), 20);
    EXPECT_EQ(GameView::TrapDoorOpenFrames(false, 60), 20);
    EXPECT_EQ(GameView::TrapDoorOpenFrames(true, 0), 1);
    EXPECT_EQ(GameView::TrapDoorOpenFrames(true, 60), 60);
}

// AO: a ring pulled at 500 on a floor, and the crossing of the trap door it opens: faced and run the way that starts along
// that floor, a cell or more off (RuptureFarms' path 15: ring #6000 at 8532, its door's edge from 8632)
TEST(BotAoSaves, ARingIsPulledFacingTheTrapDoorItOpensAlongHisFloor)
{
    const NavGraph g = AoLedgeOver(214, 317);
    const s32 ring = g.NodeAt(400, 317, false, 12);
    ASSERT_GE(ring, 0);
    const auto edgeFrom = [&g](s32 x, s32 y)
    {
        const s32 n = g.NodeAt(x, y, false, 12);
        return n < 0 || g.Nodes()[n].mEdgeCount == 0 ? -1 : g.Nodes()[n].mFirstEdge;
    };
    const s32 right = edgeFrom(500, 317);
    const s32 left = edgeFrom(300, 317);
    const s32 here = edgeFrom(400, 317);
    const s32 above = edgeFrom(500, 214);
    ASSERT_GE(right, 0);
    ASSERT_GE(left, 0);
    ASSERT_GE(here, 0);
    ASSERT_GE(above, 0);
    EXPECT_EQ(TimedDoorTask::LandRunWay(g, ring, right), 1);
    EXPECT_EQ(TimedDoorTask::LandRunWay(g, ring, left), -1);
    // (from his own cell: no run to make; from another floor: not along his)
    EXPECT_EQ(TimedDoorTask::LandRunWay(g, ring, here), 0);
    EXPECT_EQ(TimedDoorTask::LandRunWay(g, ring, above), 0);
    EXPECT_EQ(TimedDoorTask::LandRunWay(g, -1, right), 0);
}

// AO, in a timed run: a hop down off a floor's end costs more than the run off it (the crouch and spring before he is off).
// RuptureFarms' path 16: the walk and hop off 3462,214 came down on the lever's trap door as it shut.
TEST(BotAoSaves, InATimedRunAHopDownOffAFloorIsSlowerThanTheRunOff)
{
    NavNode top;
    top.mX = 3462;
    top.mY = 214;
    NavNode down;
    down.mX = 3562;
    down.mY = 313;
    NavEdge hop;
    hop.mKind = EdgeKind::eHop;
    EXPECT_TRUE(::Bot::Bot::AoTimedHopSlow(false, true, hop, top, down));
    // (not out of a timed run, not in AE, not a hop along a floor, not a fall)
    EXPECT_FALSE(::Bot::Bot::AoTimedHopSlow(false, false, hop, top, down));
    EXPECT_FALSE(::Bot::Bot::AoTimedHopSlow(true, true, hop, top, down));
    EXPECT_FALSE(::Bot::Bot::AoTimedHopSlow(false, true, hop, top, top));
    NavEdge fall;
    fall.mKind = EdgeKind::eFall;
    EXPECT_FALSE(::Bot::Bot::AoTimedHopSlow(false, true, fall, top, down));
}

// AO: through a trap door at a run he comes down further out than the walk off its edge is drawn to (RuptureFarms' path 15:
// on the ledge of 694 at 8757 for the 8657,794 of the crossing): anywhere under the door counts as through, not far off along
TEST(BotAoSaves, ACellUnderTheTrapDoorPastWhereItsCrossingLandsIsThroughIt)
{
    // (the ledge of 400 ending at 400 over the floor of 779: its drop off the end stands for the door's crossing)
    const NavGraph g = AoLedgeOverTheNextScreen();
    const s32 edge = Domain::AoScreenDropEdge(g, g.NodeAt(300, 400, false, 12), g.NodeAt(587, 779, false, 12));
    ASSERT_GE(edge, 0);
    const NavNode& land = g.Nodes()[g.Edges()[edge].mTo];
    EXPECT_TRUE(TimedDoorTask::ThroughDoor(g, edge, g.Edges()[edge].mTo));
    // (come down three cells further out)
    const s32 further = g.NodeAt(land.mX + 75, 779, false, 12);
    ASSERT_GE(further, 0);
    EXPECT_TRUE(TimedDoorTask::ThroughDoor(g, edge, further));
    // (not on the door's own floor, not far off along the floor below)
    EXPECT_FALSE(TimedDoorTask::ThroughDoor(g, edge, g.Edges()[edge].mFrom));
    const s32 far = g.NodeAt(275, 779, false, 12);
    ASSERT_GE(land.mX - 275, 150);
    ASSERT_GE(far, 0);
    EXPECT_FALSE(TimedDoorTask::ThroughDoor(g, edge, far));
    EXPECT_FALSE(TimedDoorTask::ThroughDoor(g, -1, further));
}

// AO, saving them: stuck with no plan down where a timed trap door let him in (RuptureFarms' path 15, the ledge of 694 under the
// door of ring #6000, the Slig below awake): that door is a dead end, not gone through again in this path
TEST(BotAoSaves, StuckWithNoPlanUnderATimedTrapDoorMakesItADeadEnd)
{
    EXPECT_EQ(BotTestAccess::TimedPullThing("Use #6000 and through at once"), "#6000");
    EXPECT_EQ(BotTestAccess::TimedPullThing("Use #6000"), "");
    const std::tuple<s32, std::string, s32> through{2015, "#6000", 694};
    const std::string noPlan = "no_plan: Leave the path: the goal can't be reached from here";
    EXPECT_TRUE(BotTestAccess::TimedThroughDeadEnd(false, true, 2015, through, 694, noPlan));
    EXPECT_TRUE(BotTestAccess::TimedThroughDeadEnd(false, true, 2015, through, 794, noPlan));
    // (not back up above where he came down, not in another path, not stuck for another reason, not in AE or out of save_all)
    EXPECT_FALSE(BotTestAccess::TimedThroughDeadEnd(false, true, 2015, through, 316, noPlan));
    EXPECT_FALSE(BotTestAccess::TimedThroughDeadEnd(false, true, 2016, through, 694, noPlan));
    EXPECT_FALSE(BotTestAccess::TimedThroughDeadEnd(false, true, 2015, through, 694, "STUCK frames"));
    EXPECT_FALSE(BotTestAccess::TimedThroughDeadEnd(true, true, 2015, through, 694, noPlan));
    EXPECT_FALSE(BotTestAccess::TimedThroughDeadEnd(false, false, 2015, through, 694, noPlan));
    EXPECT_FALSE(BotTestAccess::TimedThroughDeadEnd(false, true, 2015, {-1, std::string(), 0}, 694, noPlan));
}

// AO, saving them: a Shrykull portal wanting 2 at one chant, the Rupture Farms return's path 16 (portal 8004, "lead 6002 down to
// 8005 so that both go through at one chant"). One floor over three screens: Mudokons at 300 and 1300, the portal at 2300 and a
// Slig at 2600 on its screen.
static World AoShrykullWorld(s32 count)
{
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 6002, 288, 171, 312, 195));
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 8005, 1288, 171, 1312, 195));
    Entity portal = MakeEntity(EntityKind::eBirdPortal, 8004, 2288, 171, 2312, 195);
    portal.mRescuePortal = true;
    portal.mShrykullCount = count;
    world.mEntities.push_back(portal);
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 6005, 2588, 171, 2612, 195));
    return world;
}

static NavGraph AoShrykullGraph()
{
    NavInput in = AoInput();
    in.mSaves = true;
    in.mLines.push_back(Line(0, 195, 3071, 195, 0));
    NavGraph g;
    g.Build(in);
    return g;
}

static const Goap::Action* FindAction(const Domain& d, const std::string& prefix)
{
    for (const Goap::Action& a : d.mActions)
    {
        if (a.mName.rfind(prefix, 0) == 0)
        {
            return &a;
        }
    }
    return nullptr;
}

static std::string ActionNames(const Domain& d)
{
    std::string names;
    for (const Goap::Action& a : d.mActions)
    {
        names += a.mName + "\n";
    }
    return names;
}

TEST(BotDomain, AnAoShrykullPortalsGroupIsLedInAtOneChantForThePower)
{
    const NavGraph g = AoShrykullGraph();
    const World world = AoShrykullWorld(2);
    const s32 abe = g.NodeAt(1412, 195, false);
    ASSERT_GE(abe, 0) << g.Text();
    const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
    // Each led to wait by it, and the other led in with it waiting there: both saved, and the power
    const Goap::Action* wait = FindAction(d, "Lead Mudokon#6002 to wait by BirdPortal#8004");
    ASSERT_NE(wait, nullptr) << ActionNames(d);
    EXPECT_NE(std::find(wait->mEffects.begin(), wait->mEffects.end(), Goap::Fact{Key::LedDown(6002), 1}), wait->mEffects.end());
    const Goap::Action* group = FindAction(d, "Rescue Mudokon#8005 via BirdPortal#8004 with the 1 waiting there");
    ASSERT_NE(group, nullptr) << ActionNames(d);
    EXPECT_NE(std::find(group->mPre.begin(), group->mPre.end(), Goap::Fact{Key::LedDown(6002), 1}), group->mPre.end());
    for (const Goap::Fact& f : {Goap::Fact{Key::Mud(6002), 1}, Goap::Fact{Key::Mud(8005), 1}, Goap::Fact{Key::kShrykull, 1}})
    {
        EXPECT_NE(std::find(group->mEffects.begin(), group->mEffects.end(), f), group->mEffects.end()) << f.mKey;
    }
    // One alone loses the power: dearer than the two together
    const Goap::Action* single = FindAction(d, "Rescue Mudokon#6002 via BirdPortal#8004");
    ASSERT_NE(single, nullptr);
    EXPECT_GE(single->mCost, Domain::kShrykullSingleDearer);
    const Goap::Plan plan = Goap::Planner::Find(d.mStart, {{Key::Mud(6002), 1}}, d.mActions);
    ASSERT_TRUE(plan.mFound) << plan.mMiss;
    bool viaGroup = false;
    for (const s32 i : plan.mSteps)
    {
        viaGroup = viaGroup || d.mActions[i].mName.find("waiting there, for the Shrykull") != std::string::npos;
    }
    EXPECT_TRUE(viaGroup);
}

TEST(BotDomain, AnAoShrykullPortalWithTooFewMudokonsLeftPlansNoGroup)
{
    const NavGraph g = AoShrykullGraph();
    const World world = AoShrykullWorld(3);
    const Domain d = Domain::Build(g, world, g.NodeAt(1412, 195, false), nullptr, false, true);
    EXPECT_EQ(FindAction(d, "Lead Mudokon#6002 to wait by"), nullptr);
    const Goap::Action* single = FindAction(d, "Rescue Mudokon#6002 via BirdPortal#8004");
    ASSERT_NE(single, nullptr) << ActionNames(d);
    EXPECT_LT(single->mCost, Domain::kShrykullSingleDearer);
    EXPECT_EQ(FindAction(d, "Zap the screen"), nullptr);
}

TEST(BotDomain, AnAoMudokonOnTheShrykullPortalsFloorRunsInWithTheOthers)
{
    // (Mudokon::FindBirdPortal: one on its floor within the display's width runs to it when it opens: no lead for it)
    const NavGraph g = AoShrykullGraph();
    World world = AoShrykullWorld(2);
    world.mEntities[0].mX1 = 1988;
    world.mEntities[0].mX2 = 2012;
    const Domain d = Domain::Build(g, world, g.NodeAt(1412, 195, false), nullptr, false, true);
    EXPECT_EQ(d.mStart.Get(Key::LedDown(6002)), 1);
    EXPECT_EQ(FindAction(d, "Lead Mudokon#6002 to wait by"), nullptr) << ActionNames(d);
    ASSERT_NE(FindAction(d, "Rescue Mudokon#8005 via BirdPortal#8004 with the 1 waiting there"), nullptr) << ActionNames(d);
}

TEST(BotDomain, AnAoShrykullZapKillsTheSligsOfAScreenAndChantsWaitForIt)
{
    const NavGraph g = AoShrykullGraph();
    const World world = AoShrykullWorld(2);
    const Domain d = Domain::Build(g, world, g.NodeAt(1412, 195, false), nullptr, false, true);
    // A screen of a Slig alone is zapped (AO Shrykull::CanKill), and the Slig is dead
    const Goap::Action* zap = FindAction(d, "Zap the screen");
    ASSERT_NE(zap, nullptr) << ActionNames(d);
    EXPECT_NE(std::find(zap->mEffects.begin(), zap->mEffects.end(), Goap::Fact{Key::Mud(6005), 2}), zap->mEffects.end());
    EXPECT_NE(std::find(zap->mEffects.begin(), zap->mEffects.end(), Goap::Fact{Key::kShrykull, 0}), zap->mEffects.end());
    // With the power a chant is the Shrykull's: the rescues wait for the zap
    for (const Goap::Action& a : d.mActions)
    {
        if (a.mName.rfind("Rescue ", 0) == 0)
        {
            EXPECT_NE(std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::kShrykull, 0}), a.mPre.end()) << a.mName;
        }
    }
    const Goap::Plan plan = Goap::Planner::Find(d.mStart, {{Key::Mud(6005), 2}}, d.mActions);
    EXPECT_TRUE(plan.mFound) << plan.mMiss;
    // (AO `any`: no group, no zap)
    const Domain any = Domain::Build(g, world, g.NodeAt(1412, 195, false), nullptr, false, false);
    EXPECT_EQ(FindAction(any, "Zap the screen"), nullptr);
    EXPECT_EQ(FindAction(any, "Lead Mudokon#6002 to wait by"), nullptr);
}

TEST(BotDomain, OnlyAPlainChantWaitsForTheShrykullsZap)
{
    EXPECT_TRUE(Domain::ShrykullChantWaits(StepKind::eRescue, "Rescue Mudokon#1 via BirdPortal#2"));
    EXPECT_TRUE(Domain::ShrykullChantWaits(StepKind::eSligLock, "Open SligLock#2003 sw29 with Slig#3008 called by Lever#3003"));
    EXPECT_TRUE(Domain::ShrykullChantWaits(StepKind::eUse, "Take over Slig#11006 from 2313,215 and pull Lever#7002 sw84 with it"));
    EXPECT_FALSE(Domain::ShrykullChantWaits(StepKind::eShrykull, "Zap the screen of 1,2 as the Shrykull from 3,4"));
    EXPECT_FALSE(Domain::ShrykullChantWaits(StepKind::eLeadOff, "Lead Mudokon#6002 to wait by BirdPortal#8004 for the Shrykull"));
    EXPECT_FALSE(Domain::ShrykullChantWaits(StepKind::eCross, "Cross walk 1,2->3,4"));
}

TEST(BotTasks, AnAoChantByAPortalWithAMudokonAtItsWorkByItIsThePortals)
{
    const NavGraph g = AoShrykullGraph();
    World world;
    Entity portal = MakeEntity(EntityKind::eBirdPortal, 3005, 2288, 171, 2312, 195);
    portal.mRescuePortal = true;
    world.mEntities.push_back(portal);
    Entity mud = MakeEntity(EntityKind::eMudokon, 3006, 2088, 171, 2112, 195);
    mud.mLive = true;
    mud.mLiveX = 2100;
    mud.mLiveY = 195;
    world.mEntities.push_back(mud);
    const s32 cam = g.CameraOf(2200, 190);
    // (off its screen it isn't made yet: taken as there)
    EXPECT_EQ(SligLockTask::AoChantTakenByPortal(g, world, 2200, 195, g.CameraOf(1200, 190)), &world.mEntities[0]);
    // (no doves: nothing to open)
    EXPECT_EQ(SligLockTask::AoChantTakenByPortal(g, world, 2200, 195, cam), nullptr);
    RockAt doves;
    doves.mX = 2288;
    doves.mY = 195;
    world.mAoPortalsIdle.push_back(doves);
    EXPECT_EQ(SligLockTask::AoChantTakenByPortal(g, world, 2200, 195, cam), &world.mEntities[0]);
    // (from another screen, or with the Mudokon off its floor, or saved)
    EXPECT_EQ(SligLockTask::AoChantTakenByPortal(g, world, 1200, 195, g.CameraOf(1200, 190)), nullptr);
    world.mEntities[1].mLiveY = 100;
    EXPECT_EQ(SligLockTask::AoChantTakenByPortal(g, world, 2200, 195, cam), nullptr);
    world.mEntities[1].mLiveY = 195;
    world.mEntities[1].mGone = true;
    EXPECT_EQ(SligLockTask::AoChantTakenByPortal(g, world, 2200, 195, cam), nullptr);
}

// AO, saving them: one of a Shrykull portal's group whose way to it is a lift ride is no member of it (the Rupture Farms
// return's path 7: led onto the lift for portal 10001, "the Mudokon keeps wandering off")
TEST(BotDomain, AnAoWayToAPortalOnlyByALiftNeedsTheLift)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 100, 100, 0));
    in.mLines.push_back(Line(0, 300, 100, 300, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 100, 100, 176, 124));
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 100, 300, 176, 324));
    NavGraph g;
    g.Build(in);
    const s32 bottom = g.NodeAt(37, 300, false);
    ASSERT_GE(bottom, 0) << g.Text();
    EXPECT_TRUE(Domain::AoWayNeedsLift(g, 37, 100, false, bottom));
    // (along its own floor: no lift)
    EXPECT_FALSE(Domain::AoWayNeedsLift(g, 87, 300, false, bottom));
    // (no way at all: not a lift's)
    EXPECT_FALSE(Domain::AoWayNeedsLift(g, 37, 900, false, bottom));
}

// A hoist that left him on the floor it starts from was not made: not learnt as going there (the Rupture Farms return's path 2,
// the hoist of 2488,794 up to the Slig lock's lever, learnt as going to 2538,794: no swap, and the called Slig shot him)
TEST(BotTasks, AHoistThatLeftHimOnItsOwnFloorIsNotLearnt)
{
    NavInput in = AoInput();
    in.mLines.push_back(Line(0, 195, 1000, 195, 0));
    in.mLines.push_back(Line(240, 100, 615, 100, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 250, 100, 274, 195));
    NavGraph g;
    g.Build(in);
    const NavEdge* up = nullptr;
    const NavEdge* walk = nullptr;
    for (const NavEdge& e : g.Edges())
    {
        up = !up && e.mKind == EdgeKind::eHoistUp ? &e : up;
        walk = !walk && e.mKind == EdgeKind::eWalk && g.Nodes()[e.mFrom].mY == 195 ? &e : walk;
    }
    ASSERT_NE(up, nullptr) << g.Text();
    ASSERT_NE(walk, nullptr);
    const s32 onFloor = g.NodeAt(g.Nodes()[up->mFrom].mX + 25, 195, false);
    const s32 onLedge = g.NodeAt(g.Nodes()[up->mTo].mX + 25, 100, false);
    ASSERT_GE(onFloor, 0) << g.Text();
    ASSERT_GE(onLedge, 0) << g.Text();
    EXPECT_FALSE(GoToTask::LearnsWhereLed(g, *up, onFloor));
    EXPECT_TRUE(GoToTask::LearnsWhereLed(g, *up, onLedge));
    EXPECT_TRUE(GoToTask::LearnsWhereLed(g, *walk, onFloor));
}

// AO: a moving bomb is a TimedMine to the game, which the Shrykull zaps (Shrykull::CanKill; the Rupture Farms return's path 2,
// #5005 by the mines on the way to 6001 and 6002)
TEST(BotDomain, AnAoShrykullZapTakesTheMovingBombsOfItsScreen)
{
    const NavGraph g = AoShrykullGraph();
    World world = AoShrykullWorld(2);
    Entity bomb = MakeEntity(EntityKind::eMovingBomb, 5005, 2688, 171, 2712, 195);
    bomb.mSwitch = 7005;
    world.mEntities.push_back(bomb);
    const Domain d = Domain::Build(g, world, g.NodeAt(1412, 195, false), nullptr, false, true);
    const Goap::Action* zap = FindAction(d, "Zap the screen");
    ASSERT_NE(zap, nullptr) << ActionNames(d);
    EXPECT_NE(std::find(zap->mEffects.begin(), zap->mEffects.end(), Goap::Fact{Key::Switch(7005), 1}), zap->mEffects.end());
}

// AO: a spawner's Slig not let out yet is not zapped (the Rupture Farms return's path 2, Slig#5006 of the alarm zone of 200:
// "A single Slig will arrive just after the blast")
TEST(BotDomain, AnAoShrykullZapDoesNotTakeASpawnersSligNotOutYet)
{
    const NavGraph g = AoShrykullGraph();
    World world = AoShrykullWorld(2);
    Entity spawner = MakeEntity(EntityKind::eSlig, 5006, 2488, 171, 2512, 195);
    spawner.mSwitch = 200;
    world.mEntities.push_back(spawner);
    EXPECT_TRUE(Domain::ShrykullSpawnerNotOut(world, world.mEntities.back()));
    const Domain d = Domain::Build(g, world, g.NodeAt(1412, 195, false), nullptr, false, true);
    const Goap::Action* zap = FindAction(d, "Zap the screen");
    ASSERT_NE(zap, nullptr) << ActionNames(d);
    EXPECT_EQ(std::find(zap->mEffects.begin(), zap->mEffects.end(), Goap::Fact{Key::Mud(5006), 2}), zap->mEffects.end());
    EXPECT_NE(std::find(zap->mEffects.begin(), zap->mEffects.end(), Goap::Fact{Key::Mud(6005), 2}), zap->mEffects.end());
    // (once out it is)
    world.mEntities.back().mLive = true;
    EXPECT_FALSE(Domain::ShrykullSpawnerNotOut(world, world.mEntities.back()));
}
