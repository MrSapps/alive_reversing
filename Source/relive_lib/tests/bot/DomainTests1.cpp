#include "../BotTestsShared.hpp"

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

// AE, saving them, the Brewery's Zulag 10: the Sligs to go after with the Slig taken over are those of the floors that
// Mudokons still to be saved are on, whose beats go over more than one screen (not one a spawner makes, nor one that
// stays on its screen, nor one of a floor with none or with a saved one only)
TEST(BotDomain, DISABLED_TheSligsByMudokonsAreTheOnesThatWalkOffTheirScreens)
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

TEST(BotDomain, DISABLED_ABarrierSplitsTheFloorIntoRegions)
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

TEST(BotDomain, DISABLED_PlansLeverThenDoorThenExit)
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

TEST(BotDomain, AnAoLiftIsWhereItWasLastRiddenToForTheMudokonsWayOntoItInSaveAll)
{
    // The Rupture Farms return's path 7: #5005 and #5006 to be led onto the lift's bottom stop at 1274 for the portal up at 814,
    // the plan "Bring the lift from 415,314 to 415,1274", then off it at the top, 390,314->365,314, and round to them from above:
    // the lift was at the top again, and led to the bottom stop they had no way on, "the Mudokon keeps wandering off", every try.
    // AO, saving them: the stop the lift is at is in the start (Key::LiftAt), a way off one of its stops puts it there and at none
    // of the others, and a way onto a stop from off it, his or a Mudokon's led to its portal, wants it there.
    NavInput in;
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
            EXPECT_TRUE(::Bot::Bot::PlanLiftStops(rescue, d.mActions, d, &graph, true).empty());
        }
    };
    check(true);
    // (the other runs as before)
    check(false);
}

// AE, saving them, the Brewery's path 9 (Zulag 11): sick pairs on the floors beside a lift no one calls, the way on from the
// lowest. A rescue of one pair takes the lift down for good: 2 of 6 saved every run. The pairs above are each cured with a
// ring, ridden down and left there (eSickGather), and he rides back up for the next ring; then all are led on together
// (eSickGroup). Elsewhere: as before.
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

TEST(BotDomain, DISABLED_ARescueOpensTheDoorItsSwitchIsOn)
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

TEST(BotDomain, DISABLED_SwitchLogicNeedsAllItsInputs)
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

// A ring giver in the path is what cures a sick Mudokon, in whatever level the data has one (no level flag in it)
TEST(BotDomain, ASickMudokonWithARingGiverInItsPathIsNotLeftOutInAnyLevel)
{
    for (const bool brewery : {true, false})
    {
        World world;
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
        Entity sick = MakeEntity(EntityKind::eMudokon, 4, 25, 80, 49, 100);
        sick.mSick = true;
        EXPECT_FALSE(world.RingGiverHere());
        EXPECT_TRUE(world.CantCure(sick));
        world.mHealing = true;
        EXPECT_FALSE(world.CantCure(sick));
    }
}

// AE save_all: a sick Mudokon hears nothing until a chant with the healing power cures it (Necrum's path 3 before the
// trials): it is no one of a wheel team and no rescue until he has that power, and the level counts it only then
// AE: wheels on a floor Abe can't get to, with Mudokons on the floor over it behind an electric wall, dropped onto
// theirs through a trap door his lever opens (the Mines' path 7)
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

TEST(BotDomain, DISABLED_KillsOnlyWhenAskedAndNotWhatTheWayOutNeeds)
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

TEST(BotDomain, DISABLED_OnlySwitchesSomethingWaitsForAreWorthTrying)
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

TEST(BotDomain, DISABLED_MinesInTheWayAreBlownUpWithRocksFromTheSack)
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

TEST(BotDomain, NoSackNoWayThroughTheMines)
{
    NavGraph g;
    g.Build(CorridorWithMines());
    const World world = WorldWithMines(false);
    const Domain domain = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr);
    EXPECT_FALSE(Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}}, domain.mActions).mFound);
}

TEST(BotDomain, DISABLED_RocksAreThrownFromOutOfTheBlast)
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

TEST(BotDomain, DISABLED_ASideTripIsWeighedByWhatIsInReachThere)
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

// (AE, saving them: a gate taken away once it opened (World::mGatesGone) stays open, so a lever that sets its switch back
// leaves it as it is. The Mudanchee hub's slam door #9017 (sw144) and Lever#9005, which sets 144 off.)
// (AE, saving them: a timer trigger follows the switch of a gate gone for good as the game has it, not as the gate
// counts it: the Mudanchee hub's Lever#9005, pulled already (sw144 off, gate #9017 gone at 1), stopped drills 151 it
// was then planned to stop again for good)
// (AE, saving them: the Mines' path 5, #10005 at 2937 led back behind the mine car of 2612 past the motion detector of
// 2825..2927: told from out of the beam, on its screen, as far from it as that goes)
// (AE, saving them: the Mines' path 4, the blind Mudokon of 562,2020 brought back up the lift of 400..476, which no
// switch brings down: Abe rides it to it)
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

TEST(BotDomain, DISABLED_APortalIsStoodByOnItsOwnSideOfAWall)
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

TEST(BotDomain, DISABLED_AnAoSligsBeatOverAScreensEdgeIsMeasuredAlongItsFloor)
{
    // AO's cameras are 1024 apart in the world and a floor's cells span 240..640 of each: a walk off 615 goes on at
    // 1264. The Rupture Farms return's path 14: the Slig of 490..1414 on the floor of the lever at 1539, its screen
    // 1024..2047. Walking left from 1380 it was back on the lever's screen some 240 frames on, where the world's x
    // said 629: shot as he came away from the lever, at 1552 each time.
    NavInput in;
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
    NavGraph ae;
    ae.Build(in);
    EXPECT_EQ(ae.AlongX(1539, false), 1539);
    EXPECT_EQ(Domain::FramesUntilSees(ae, slig, 1539, 999, 2072), slig.FramesUntilSees(1539, 999, 2072));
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

TEST(BotDomain, DISABLED_ALeverIsPulledFromTheSideThatIsNotTheCellADoorStandsIn)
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

TEST(BotDomain, DISABLED_ALeverWhoseTimerOpensATrapDoorUnderASligIsLeftAloneWhileTheSligIsThere)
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

// AO: a hop that comes down within a sleeping Slig's noise wake-up distance on its screen wakes it (Abe::Motion_30_HopMid's noise):
// it is a landing by a Slig, as by one awake that faces it. A walk off (a fall's landing makes no noise) and one further off than
// its distance do not. Rupture Farms' path 20, the hop off the lift's top onto 615,715 by Slig#3003 asleep at 590.
TEST(BotDomain, AnAoHopDownBySleepingSligWakesIt)
{
    NavInput in;
    in.mFallForgive = 240;
    in.mLines.push_back(Line(303, 212, 455, 212, 0));
    in.mLines.push_back(Line(553, 715, 746, 715, 0));
    in.mLines.push_back(Line(154, 1272, 455, 1272, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 455, 212, 530, 236));
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 455, 1272, 530, 1296));
    in.mFeatures.push_back(Feature(FeatureKind::eSoftLanding, 553, 702, 645, 726));
    in.mFeatures.back().mAnyScale = true;
    NavGraph g;
    g.Build(in);
    const NavEdge* hop = nullptr;
    for (const NavEdge& e : g.Edges())
    {
        hop = e.mKind == EdgeKind::eHop && g.Nodes()[e.mTo].mY == 715 ? &e : hop;
    }
    ASSERT_NE(hop, nullptr) << g.Text();
    relive::Path_Slig tlv;
    tlv.mNoiseWakeUpDistance = 13;
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 3003, 578, 691, 602, 715));
    world.mEntities.back().mState = 1;
    world.mTlvs.push_back(&tlv);
    std::vector<u32> ids;
    EXPECT_TRUE(Domain::LandsBySlig(g, world, *hop, &ids));
    ASSERT_EQ(ids.size(), 1u);
    EXPECT_EQ(ids[0], 3003u);
    // (further off than its distance)
    tlv.mNoiseWakeUpDistance = 0;
    EXPECT_FALSE(Domain::LandsBySlig(g, world, *hop));
    // (or a fall's landing)
    tlv.mNoiseWakeUpDistance = 13;
    NavEdge fall = *hop;
    fall.mKind = EdgeKind::eFall;
    EXPECT_FALSE(Domain::LandsBySlig(g, world, fall));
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

TEST(BotDomain, DISABLED_AUxbInTheWayIsTurnedOffFromTheCellBesideItAndIsFloorAfter)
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

TEST(BotDomain, DISABLED_ATimerTriggerTogglesItsOutputsAndALogicThatTogglesTurnsItsOutputBack)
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

TEST(BotDomain, ATasksDoorWithLeversForHubsSetsItsOwnSwitchWhenTheyAreAllOn)
{
    // The Barracks' path 14: a tasks door (its "all hubs on" a switch of the bot's own, 256 and up) whose own
    // switch is 218 and whose hubs are 208 and 210, each a lever's
    NavInput in;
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
