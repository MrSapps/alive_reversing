#include "../BotTestsShared.hpp"

TEST(BotNav, DISABLED_CellsSitOnTheGamesGrid)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 100, 100, 0));
    NavGraph ae;
    ae.Build(in);
    ASSERT_EQ(ae.Nodes().size(), 4u);
    EXPECT_EQ(ae.Nodes()[0].mX, 12);
    EXPECT_EQ(ae.Nodes()[3].mX, 87);
    in.mLines[0] = Line(240, 300, 340, 300, 0);
    NavGraph ao;
    ao.Build(in);
    ASSERT_FALSE(ao.Nodes().empty());
    EXPECT_EQ(ao.Nodes()[0].mX, 240);
    EXPECT_EQ(ao.Nodes()[1].mX, 265);
}

TEST(BotNav, DISABLED_WalksAlongAFloorAndFindsTheWay)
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

TEST(BotNav, DISABLED_AWallStopsAWalk)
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

TEST(BotNav, DISABLED_HopsOverAMineAndNeverStandsOnIt)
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

TEST(BotNav, DISABLED_FallsOnlyWhereItIsSurvivable)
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

TEST(BotNav, DISABLED_HoistsGoUpAndDown)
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

TEST(BotNav, DISABLED_DoorsLeadToTheirPartnerOrOutOfThePath)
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

TEST(BotNav, DISABLED_BannedEdgesAreRoutedAround)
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
TEST(BotNav, DISABLED_ADropOntoATrapDoorLearntToGoOnDownThroughItWantsItOpen)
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

TEST(BotNav, DISABLED_AMineCellOpensWhenTheMineIsGone)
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
TEST(BotNav, DISABLED_AWalkToAHoistUpIsOneRunIntoARunningJumpThatCatchesItsLedge)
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
TEST(BotNav, DISABLED_AnAoHopOffALedgeGoesOverAMeatSawUnderIt)
{
    NavInput in;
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
    NavGraph gae;
    gae.Build(ae);
    EXPECT_FALSE(HasEdge(gae, gae.NodeAt(1489, 693, false, 4), gae.NodeAt(1389, 798, false, 4), EdgeKind::eHop));
}

TEST(BotNav, ARunningJumpDoesNotTakeOffIntoAnOpenBirdPortal)
{
    NavInput in;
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

TEST(BotNav, DISABLED_ALowCeilingIsRolledUnder)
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

TEST(BotNav, DISABLED_ARunningJumpClearsFourCells)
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

TEST(BotNav, DISABLED_ARunningJumpCatchesALedgeFiveCellsOff)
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

TEST(BotNav, DISABLED_AStandingHopCatchesALedgeFourCellsOff)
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

TEST(BotNav, DISABLED_ALiftJoinsItsStops)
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

TEST(BotNav, DISABLED_ADoorThatStartsShutWaitsForItsSwitch)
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

TEST(BotNav, DISABLED_InvisibleZonesHideWhoIsWhollyInside)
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

// AO: a hoist up that lands within reach of a bird portal's doves is not taken when another one up to that height doesn't.
// RuptureFarms' return path 15: up from 7508,1175 to 7508,793 by the portal of 7471 scared its doves off, and that portal
// was the only way out; the hoist at 7558 lands 87 off it.
TEST(BotNav, DISABLED_AnAoHoistUpIntoABirdPortalsDovesIsNotTakenWhereAnotherIsNot)
{
    NavInput in;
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
    NavGraph ga;
    ga.Build(ae);
    EXPECT_FALSE(::Bot::Bot::FallScaresPortal(ga, world, *FindEdge(ga, ga.NodeAt(7508, 1175, false), ga.NodeAt(7508, 793, false), EdgeKind::eHoistUp), nullptr));
}

TEST(BotNavGraph, DISABLED_AFallIntoAWellComesOutWhereTheWellThrows)
{
    // A floor that ends over a deep shaft, a well at the bottom under its end, and a ledge the well throws to:
    // it aims at a point in the air just short of the ledge
    NavInput in;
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

// ---- Trap doors, drills overhead, blind Mudokons, lift shafts ----

TEST(BotNav, DISABLED_ATrapDoorIsFloorWhileItIsShut)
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

TEST(BotNav, DISABLED_ATeleporterIsAWayToTheOneItLeadsTo)
{
    // A half size floor with a teleporter that leads to one on the full size floor below (Mines path 10)
    NavInput in;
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

TEST(BotNav, DISABLED_ATeleporterItsPlateSetsOffIsTakenFromThePlate)
{
    // The Mudanchee trial: a teleporter three cells wide with a foot switch in the middle of it that sets it
    // off. Stood beside the plate nothing happens.
    NavInput in;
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

TEST(BotNav, DISABLED_ATeleporterPutsHimOnTheFloorInItsBox)
{
    // The Mudanchee trial: one teleporter right under the floor of the one that leads to it. Where he comes out is
    // the floor in its box, not the floor its top touches.
    NavInput in;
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

TEST(BotNav, DISABLED_RolledOffOverAGapHeComesDownOnTheFloorBeyond)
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

TEST(BotNav, DISABLED_TheWayOutCanBeADropOffTheEndOfAFloor)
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

TEST(BotNav, DISABLED_FromALedgeTheHoistOfTheLedgeAcrossIsCaughtAtARunningJump)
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

TEST(BotNav, DISABLED_AHopThatHangsFromAHalfScaleLedgeCountsTheDropAtHisScale)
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

TEST(BotNav, DISABLED_AHalfScalePortalWithAFullScaleExitInItsPathIsAWayInARunThatSavesMudokons)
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

TEST(BotNav, DISABLED_ABirdPortalToAnotherPathIsAWayOutFromTwoCellsBeforeIt)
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

TEST(BotNav, DISABLED_AWellThatNamesNoPlaceLeavesHimHungFromAHoistInItsRise)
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

TEST(BotNav, DISABLED_LettingGoDownAHoistOntoAWellOnTheFloorBelowGoesWhereTheWellLeads)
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

TEST(BotNav, DISABLED_AnOpenTrapDoorOverAWellItsSwitchTurnsDropsHimWhereTheWellThrowsHimWhileItIsOn)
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

TEST(BotNav, DISABLED_OffTheLastCellOfAFloorARunningJumpCatchesAnEdgeUpToAHundredHigher)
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

TEST(BotNav, DISABLED_ThrownToAPointWellOverAFloorHeComesDownACellAndAHalfOn)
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

TEST(BotNav, DISABLED_AWellThrowsHimThroughAWallOnTheWayUpButNotOneHeComesToOnTheWayDown)
{
    // As Necrum's path 1: well #3000 at 650..675, 1140 throws him at 550,400, up past the wall at 600 that reaches from
    // 220 to 520 and over the top of his flight (some 576): he lands by the slap lock at 512, not past the wall at 612
    NavInput up;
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

TEST(BotNav, DISABLED_ThrownToAPointWithNoFloorUnderItHeDriftsOnlyAsFarAsTheFallLetsHim)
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

TEST(BotNav, DISABLED_AWellThatLeadsOutOfThePathOnlyWithItsSwitchOnIsAnExit)
{
    NavGraph g;
    g.Build(OnlyWithSwitchWellRoom(4));
    ASSERT_FALSE(g.Exits().empty());
    EXPECT_EQ(g.Input().mFeatures[g.Exits()[0].mFeature].mKind, FeatureKind::eWellExpress);
    NavGraph stays;
    stays.Build(OnlyWithSwitchWellRoom(-1));
    EXPECT_TRUE(stays.Exits().empty());
}

TEST(BotNav, DISABLED_TheExitThroughAWellThatIsOpenOnlyWithItsSwitchOnWaitsForTheSwitch)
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

TEST(BotNav, DISABLED_AWellWhoseSwitchIsSetByTheZoneHeStandsInGoesWhereThatSetsItTo)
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

// (the map's points of one lift are a few pixels out of line at times: Scrabania's path 6, 4576 and 4572)
TEST(BotNav, DISABLED_LiftStopsUpToSixPixelsOffEachOtherAreOneLift)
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

TEST(BotNav, DISABLED_LiftStopsSevenPixelsOrMoreOffEachOtherAreNotOneLift)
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

TEST(BotNav, DISABLED_AoWalkedOffALedgeAHundredAndFiftyHighLandsOneCellFurtherOut)
{
    // Not to the cell by the ledge's end as AE's does: he keeps the walk's speed all the way down, short falls too
    // (measured in Scrabania's path 1: 99 down off the end at 3525, he came down at 3562)
    EXPECT_EQ(FallsTo(100, 250, 2000), 340);
    EXPECT_EQ(FallsTo(100, 251, 2000), 340);
    EXPECT_EQ(FallsTo(100, 279, 2000), 340);
}

TEST(BotNav, DISABLED_AoWalkedOffAHighLedgeLandsFurtherOutTheHigherItIs)
{
    // 300 down onto a soft landing: five frames and the rest at 20 pixels a frame, 2.77 pixels each
    EXPECT_EQ(FallsTo(10, 310, 2000, true), 365);
}

TEST(BotNav, AoWalkedOffALedgeAScreenUpLandsFurtherOutForTheChangeOfScreen)
{
    // The same 400 down but over a change of screen (five frames more) and the fall is a little longer
    EXPECT_EQ(FallsTo(400, 800, 2000, true), 365);
}
