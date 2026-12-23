#include "../BotTestsShared.hpp"
#include "../../Bot/Actions/ActionTask.hpp"
#include "../../Bot/Facts/Throws.hpp"
#include "../../Bot/Facts/BirdPortalFacts.hpp"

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

// (AE, saving them: the Mudanchee hub's Secret 13, the drills of 875..975,1240 that Lever#9018 starts and Lever#9005 stops,
// between the Mudokons and their portal: a Mudokon that is led there wants them stopped, as a blind one does)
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

// ---- What Necrum took (measured on its path 2 and 3) ----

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

TEST(BotMines, DISABLED_AHopHangsFromALedgeAcrossAGapAndLetsGoOntoTheFloorUnderIt)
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

    // And only for a run that saves Mudokons: the others' graphs are as they were (tried for every profile 2026-12-23: AE `any` goes into the Mines' Secret 6 by it and is shut in)
    in.mLines[2] = Line(1650, 640, 1850, 640, 0);
    in.mSaves = false;
    g.Build(in);
    EXPECT_FALSE(HasEdge(g, g.NodeAt(1612, 460, false), g.NodeAt(1712, 640, false), EdgeKind::eHop));
}

TEST(BotMines, DISABLED_ARunningJumpWithTwoCellsOfRunUpToTheFloorsEndUnderALowCeiling)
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

// A Fleech that hangs over a lock has to be dead before the lock is slapped; one that hangs over a floor that is
// over the lock does not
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

TEST(BotVault, AScrabChasedOffTheEndOfItsFloorComesDownOnTheOneBelow)
{
    // (a screen of Oddysee: its cells are at 265, 290 ... 615; the upper floor ends after 490)
    NavInput in;
    in.mLines.push_back(Line(260, 200, 625, 200, 0));
    in.mLines.push_back(Line(260, 100, 500, 100, 0));
    NavGraph g;
    g.Build(in);
    const s32 end = g.NodeAt(490, 100, false);
    const s32 middle = g.NodeAt(390, 100, false);
    const s32 below = g.NodeAt(515, 200, false);
    ASSERT_GE(end, 0);
    ASSERT_GE(middle, 0);
    ASSERT_GE(below, 0);
    // From the end of its floor it lands a cell on, on the floor below
    EXPECT_EQ(Domain::LureLanding(g, end), below);
    // Not from the middle of the floor
    EXPECT_EQ(Domain::LureLanding(g, middle), -1);
    // And with floor at its height within three cells it jumps the gap instead
    in.mLines.push_back(Line(535, 100, 625, 100, 0));
    NavGraph gap;
    gap.Build(in);
    ASSERT_GE(gap.NodeAt(490, 100, false), 0);
    EXPECT_EQ(Domain::LureLanding(gap, gap.NodeAt(490, 100, false)), -1);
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
