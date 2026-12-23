#include "BotTestsShared.hpp"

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

TEST(BotParamite, DISABLED_AWebLeadsFromTheFloorAtItsFootToTheOneByItsTop)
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

TEST(BotParamite, DISABLED_AParamiteThatCanGetUnderARingIsHadToPullIt)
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

TEST(BotParamite, DISABLED_ALoneParamiteWithLessThanEightCellsBehindItHasHimCornered)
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

TEST(BotParamite, DISABLED_AWallBetweenAParamiteAndHimTakesItsCornerAway)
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

TEST(BotParamite, DISABLED_TwoSeenParamitesOnHisFloorMakeAPackButOneDoesNot)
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

TEST(BotParamite, DISABLED_AWayOutPastTwoParamitesOnItsLevelWantsMeatThrownFirst)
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

TEST(BotParamite, DISABLED_ADoorWhereALoneParamiteCornersHimIsGoneThroughUnseen)
{
    EXPECT_TRUE(CorneredExitWantsUnseen(175, true, false));
    // (room behind it to back off into)
    EXPECT_FALSE(CorneredExitWantsUnseen(400, true, false));
    // (not saving them all: as before)
    EXPECT_FALSE(CorneredExitWantsUnseen(175, false, false));
    // (one he is in is no threat)
    EXPECT_FALSE(CorneredExitWantsUnseen(175, true, true));
}

TEST(BotParamite, DISABLED_ALandingWhereALoneParamiteCornersHimIsCrossedOntoUnseen)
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

TEST(BotParamite, DISABLED_ParamitesOnAnotherFloorOfTheScreenAreNotOnTheWaysLevel)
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

TEST(BotParamite, DISABLED_AWalkAlongOneFloorIsOneLeg)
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

TEST(BotParamite, DISABLED_AWebIsClimbedDownFromTheLedgeAndUpFromTheFloor)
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

TEST(BotParamite, DISABLED_AWebAFewCellsOffTheEndOfAFloorIsHoppedInto)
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

TEST(BotParamite, DISABLED_TheOtherParamitesOfAScreenAreHadToPullTheirRingsByGameSpeak)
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

TEST(BotParamite, DISABLED_AGapOfThreeCellsIsHoppedToTheFourthAndOneOfFourIsNot)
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

TEST(BotParamite, DISABLED_ADropOffTheEndOfAFloorIsAFallOnlyUnderOneHundredAndSeventy)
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

TEST(BotParamite, DISABLED_ABlockThatStopsShortOfItsWallHeightIsWalkedUnderAndAWallToTheFloorIsNot)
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

TEST(BotParamite, DISABLED_ALiftsStopIsFloorForAParamiteOnlyWhileTheLiftIsAtIt)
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

TEST(BotParamite, DISABLED_ACellInsideAShutGateIsNoFloorForAParamite)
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

TEST(BotParamite, DISABLED_RingsComeNearestFirstEachFromTheOneBefore)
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

TEST(BotParamite, DISABLED_ARingWhoseSwitchIsOnOrBehindAShutGateIsLeftOutOfTheTour)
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
    up.mIsAe = false;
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
    down.mIsAe = false;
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

TEST(BotFlierSight, ATasksDoorWithLeversForHubsSetsItsOwnSwitchWhenTheyAreAllOn)
{
    // The Barracks' path 14: a tasks door (its "all hubs on" a switch of the bot's own, 256 and up) whose own
    // switch is 218 and whose hubs are 208 and 210, each a lever's
    NavInput in;
    in.mIsAe = false;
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

TEST(BotThrowArc, DISABLED_AThrowIsAGrenadeInAoAndARockInAe)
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
    in.mIsAe = false;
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
    EXPECT_EQ(FallsTo(true, 100, 251, 2000), 312);
    EXPECT_EQ(FallsTo(false, 100, 250, 2000), 340);
    EXPECT_EQ(FallsTo(false, 100, 251, 2000), 340);
    EXPECT_EQ(FallsTo(false, 100, 279, 2000), 340);
}

TEST(BotNav, DISABLED_AoWalkedOffAHighLedgeLandsFurtherOutTheHigherItIs)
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

TEST(BotNav, DISABLED_AoWalkedOffALedgeThereIsNoWayDownWhereThereIsNoFloorOutThere)
{
    // The floor below ends at 345, which a fall of 160 reaches (340) and at 330 it does not
    EXPECT_EQ(FallsTo(false, 100, 260, 345), 340);
    EXPECT_EQ(FallsTo(false, 100, 260, 330), -1);
    // AE comes down by the ledge's end, where there is floor
    EXPECT_EQ(FallsTo(true, 100, 260, 330), 312);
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

// AO, saving them: the Rupture Farms return's path 11 on seed 3 (aosa/bn3). Its way out of the level, to path 6 of level 2024,
// planned on coming in, wanted the Slig taken over to pull the kennel levers of 114 and 113 and shoot their Slogs; a Slog got it,
// both levers pulled, the Slogs loose: no way to the end. Shut, the level went "on through its other paths" into path 14, whose
// other ways were all shut, and it was STUCK there for good. Now: back to the last save before the visit, a stuck, to try it again
// (the visit's own first save was after the take-over: none is made till he stands, and he walked straight to it).
TEST(BotLevel, TheLevelsWayOutShutOnAVisitThatPlannedItGoesBackToBeforeTheVisit)
{
    std::vector<PathSummary> paths(4);
    paths[0].mPath = 11;
    paths[0].mExits = {{2025, 14}, {2024, 6}};
    paths[1].mPath = 14;
    paths[1].mExits = {{2025, 4}, {2025, 11}, {2025, 13}};
    paths[2].mPath = 4;
    paths[2].mExits = {{2025, 14}, {2025, 8}};
    paths[3].mPath = 13;
    paths[3].mExits = {{2025, 14}};
    LevelGraph level;
    level.Build(2025, paths);
    ASSERT_EQ(level.Distance(11), 0);
    ASSERT_EQ(level.Distance(14), 1);
    const s32 k11 = 2025011;
    const s32 k14 = 2025014;
    // (path 14's save, then path 11's first on coming in and one after the Slig was lost)
    const std::vector<s32> saves{k14, k14, k11, k11};
    EXPECT_TRUE(::Bot::Bot::ShutGoesBack(false, true, level, 11, true, saves, k11, 0));
    EXPECT_TRUE(::Bot::Bot::ShutGoesBack(false, true, level, 11, true, saves, k11, 1));
    // (twice is enough: then on through the other paths, as before)
    EXPECT_FALSE(::Bot::Bot::ShutGoesBack(false, true, level, 11, true, saves, k11, 2));
    // (not planned on this visit: a hub's way out shut from the start, gone into first for its other ways; the Stock Yards')
    EXPECT_FALSE(::Bot::Bot::ShutGoesBack(false, true, level, 11, false, saves, k11, 0));
    // (one save of the visit only, the one after the Slig was lost, as on seed 3: the one before it is gone back to)
    EXPECT_TRUE(::Bot::Bot::ShutGoesBack(false, true, level, 11, true, {k14, k14, k11}, k11, 0));
    // (no save from before the visit: nothing to go back to)
    EXPECT_FALSE(::Bot::Bot::ShutGoesBack(false, true, level, 11, true, {k11, k11}, k11, 0));
    EXPECT_FALSE(::Bot::Bot::ShutGoesBack(false, true, level, 11, true, {}, k11, 0));
    // (a path not the level's way out: path 14)
    EXPECT_FALSE(::Bot::Bot::ShutGoesBack(false, true, level, 14, true, {k11, k14, k14}, k14, 0));
    // (AE, and not saving them: as before)
    EXPECT_FALSE(::Bot::Bot::ShutGoesBack(true, true, level, 11, true, saves, k11, 0));
    EXPECT_FALSE(::Bot::Bot::ShutGoesBack(false, false, level, 11, true, saves, k11, 0));
    // (the level graph itself not changed by the look)
    EXPECT_EQ(level.Distance(11), 0);
    // (the only way out, with no path that leads back into it: Shut has nothing to go round by, so nor is there a going back)
    std::vector<PathSummary> lone(2);
    lone[0].mPath = 5;
    lone[0].mExits = {{9, 16}, {5, 3}};
    lone[1].mPath = 3;
    LevelGraph alone;
    alone.Build(5, lone);
    EXPECT_FALSE(::Bot::Bot::ShutGoesBack(false, true, alone, 5, true, {5003, 5005, 5005}, 5005, 0));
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

TEST(BotReflex, DISABLED_AWiredMudokonHeHasNoWayToIsNotGoneFor)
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

TEST(BotSligLock, DISABLED_ASligsWayGoesAlongFloorsAndOffTheirEndsAndSaysWhichGatesItNeeds)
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

TEST(BotSligLock, DISABLED_AsThingsStandOnlyAnOpenGateIsGoneThrough)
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

TEST(BotSligLock, DISABLED_ALockIsOpenedWithTheSligItsLeverCalls)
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
TEST(BotSligLock, DISABLED_AnAoSligIsWalkedToALockSeveralScreensOff)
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

    in.mIsAe = false;
    NavGraph ae;
    ae.Build(in);
    EXPECT_EQ(SligLockAction(Domain::Build(ae, world, ae.NodeAt(600, 300, false), nullptr), 2), nullptr);
}

// AO, saving them, Zulag 3's path 9: "you can do anything BUT kill this Slig. A team of Commando Sligs is hiding in the
// ceiling". A Slig that doesn't shoot a Slig taken over, on the screen of a claw whose alarm lets Sligs out, is walked
// past, not met and shot: a shot there sets the alarm off.
TEST(BotSligLock, DISABLED_AnAoSligUnderAnAlarmClawIsWalkedPastNotShot)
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
    in.mIsAe = false;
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
TEST(BotGrenade, DISABLED_AnAoBlastOnTheScreenOfAClawWithAnAlarmIsNotPlanned)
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
    ae.mIsAe = false;
    NavGraph gae;
    gae.Build(ae);
    EXPECT_FALSE(Domain::OnAlarmCam(gae, world, 1162, 194));
}

// Saving them: a grenade throw is no good while its blast gets a Mudokon still to be saved. The blast is the box the game's
// AirExplosion deals its last damage over: 60 either side of where it goes off, 60 up and 30 down at full scale, half that at
// half scale, and in AO widened by 656 past a screen's edge. Both games.
TEST(BotGrenade, DISABLED_AThrowWhoseBlastGetsAMudokonToBeSavedIsNoGood)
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
    ae.mIsAe = false;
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

TEST(BotSligWatch, DISABLED_AFloorASligWatchesWithNoShadowOnItIsAPlaceToBeOnlyUnseen)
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

TEST(BotSligWatch, DISABLED_TheWayOntoSuchAFloorIsPlannedUnseenOrWithItsSligsDead)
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

TEST(BotNav, DISABLED_AHopCatchesALedgeHighOverHisFloorWithFloorStillUnderHim)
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

TEST(BotNav, DISABLED_ACellIsCoverFromTheBackgroundOnlyWithAllOfHimInside)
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

TEST(BotNav, DISABLED_ACoverOfTheNextScreenThatReachesOverIsNone)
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

TEST(BotNav, DISABLED_APullUpOntoALedgeBesideAnElectricWallWaitsForItToBeOff)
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

TEST(BotSligWatch, DISABLED_AWayOntoAFloorASligWalksIsDearerThanOneThatKeepsOffIt)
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

TEST(BotSligWatch, DISABLED_ASligOffTheScreenAndWalkingAwayIsNothingToASortie)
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

TEST(BotNav, DISABLED_AFallALedgeCatchesEndsHungHoweverHeWentOff)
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

TEST(BotSligGuard, DISABLED_HungUnderAGuardHeComesUpAsItTurnsAwayWithNoOtherSligAboutToSee)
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

TEST(BotSligGuard, DISABLED_PastAGuardTheHoistThreeCellsOnIsCaughtAtARunningJumpFromAStand)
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

// AE, saving them, the Brewery: on a path where a flying Slig is had (to bomb Sligs, to pull a lever), the healing ring
// is got only once all of that is done: its spawner's lever lets it out, and it shoots him on his way to the giver.
// Zulag 11: Lever#1004 pulled, then "Get the healing ring from Mudokon#2001" died 8 times and was given up.
// AE, saving them, the Brewery's path 15, Secret 27: the healing ring of Mudokon#3006 only once the Glukkon has said "Do it"
// to the voice lock of switch 113 that drops the sick ones ("Return to the tear extractor machine and talk to the Glukkon
// Voice Lock ... Get Abe to run back to the Mudokons, picking up the yellow chant ring"); not on another path
// AE, saving them, the Brewery's path 15, Secret 27: the floor of 460's Slig furthest right is taken over from the lock's
// floor of 340 once the lock is answered, to shoot the others, and the ring is got only once it is gone ("Get a Slig and
// have him shoot all the others"). Not in another path, nor once it is gone.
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

TEST(BotGrenadeTargets, DISABLED_ASligOnAFloorWithNoShadowUnderAnOrbIsOneForAGrenadeFromWhereItComesToLieOnItsFloor)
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
TEST(BotGrenadeTargets, DISABLED_AnAoSligAwakeOnAShadowedFloorUnderAnOrbIsOneForAGrenade)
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
TEST(BotGrenadeTargets, DISABLED_AnAoSligUnderALedgeIsOneForAGrenadeRolledCrouchedOffTheLedgesEnd)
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
    ae.mIsAe = false;
    EXPECT_EQ(crouched(Domain::GrenadeTargets(ae, world)), 0);
}

// AO: a Slig asleep with no orb is thrown at only from the screen over its own (where it has to be dead, as by where he lands,
// which wakes it: Domain::LandsBySlig). Rupture Farms' path 20: from the lift's top at 212, "toss a grenade down to the right
// to kill the Slig" asleep on the floor of 553..746 at 715, a screen down.
// AO: a Slig the map starts asleep but seen up and walking is not one asleep: no throw at it from the screen over its own
// as at a sleeper (GrenadeTarget::mAsleepAo). Numbers from the Rupture Farms return's path 5, Slig#3005 (map: asleep at
// 2477..2501,797, beat 1627..2527), here without the security claw of its screen.
// AO: past the Sligs' beats, stretches on that end where an earlier one began go back the way he came: the Rupture Farms
// return's path 5, from 2338,693 to 2538,694 and back for 40000 frames (zb19 seed 3). Some are let be, then it fails.
TEST(BotBeatWay, StretchesOnThatGoBackAndForthAreGivenUp)
{
    const std::vector<s32> starts = {12, 20};
    EXPECT_TRUE(BeatWayTask::GoesBack(starts, 12));
    EXPECT_TRUE(BeatWayTask::GoesBack(starts, 20));
    EXPECT_FALSE(BeatWayTask::GoesBack(starts, 21));
    EXPECT_FALSE(BeatWayTask::GoesBack({}, 12));
    EXPECT_GE(BeatWayTask::kMaxBacks, 1);
    EXPECT_LE(BeatWayTask::kMaxBacks, 5);
}

TEST(BotGrenadeTargets, AnAoSligSeenAwakeIsNotThrownAtAsOneAsleep)
{
    NavInput in;
    in.mIsAe = false;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mFallForgive = 240;
    in.mLines.push_back(Line(1600, 794, 2600, 794, 0));
    in.mLines.push_back(Line(2388, 294, 2600, 294, 0));
    in.mLines.push_back(Line(2213, 693, 2363, 693, 0));
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 3005, 2477, 773, 2501, 797));
    world.mEntities.back().mState = 1;
    NavGraph g;
    g.Build(in);
    const auto fromAbove = [&]()
    {
        s32 n = 0;
        for (const Domain::GrenadeTarget& t : Domain::GrenadeTargets(in, world, &g))
        {
            for (const Domain::GrenadeShot& shot : t.mShots)
            {
                n += t.mSlig == 3005u && shot.mY == 294 ? 1 : 0;
            }
            EXPECT_FALSE(t.mSlig == 3005u && t.mAsleepAo && !world.mSligs.empty() && !world.mSligs[0].mAsleep);
        }
        return n;
    };
    SligAt live;
    live.mId = 3005;
    live.mX = 2488;
    live.mY = 794;
    live.mAsleep = false;
    live.mBeatMin = 1627;
    live.mBeatMax = 2527;
    world.mSligs.push_back(live);
    EXPECT_EQ(fromAbove(), 0);
    // (asleep as seen: as before)
    world.mSligs[0].mAsleep = true;
    const s32 asleep = fromAbove();
    world.mSligs.clear();
    EXPECT_EQ(fromAbove(), asleep);
}

// The Rupture Farms return's path 5: Abe at 2338,692 on the ledge under the claw at 2349,640 lobbed for Slig#3005 asleep at
// 2488,794 ("to go off at 2495, held 31 frames"). The grenade left his hand at 2349,637, inside the claw's box, came back down
// off it (2352,637, 2352,644, 2350,653 ... 2344,692) and lay at 2334,693 by his feet till it went off: dead 39 times.
TEST(BotGrenadeTargets, AnAoClawTurnsAGrenadeBack)
{
    NavInput in;
    in.mIsAe = false;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mFallForgive = 240;
    in.mLines.push_back(Line(2149, 794, 2577, 794, 0));
    in.mLines.push_back(Line(2453, 694, 2552, 694, 0));
    in.mLines.push_back(Line(2325, 693, 2401, 693, 0));
    in.mLines.push_back(Line(1264, 694, 1389, 694, 0));
    in.mLines.push_back(Line(1264, 794, 1700, 794, 0));
    World world;
    const ThrowArc::Box claw = ThrowArc::BoxOf(2349, 640, false, world.mClawBox);
    // (the lob from under it meets it as it leaves the hand)
    EXPECT_TRUE(ThrowArc::Meets(ThrowArc::Grenade(in, 2338, 693, false, false, ThrowSpot::eLob), claw, false));
    // (from 1314,693 for Slig#2006 the lob came back off the edge of the claw at 1430,649 on its way down, and went off by him)
    EXPECT_TRUE(ThrowArc::Meets(ThrowArc::Grenade(in, 1314, 693, false, false, ThrowSpot::eLob), ThrowArc::BoxOf(1430, 649, false, world.mClawBox), false));
    // (a throw on along the floor under it misses it)
    EXPECT_FALSE(ThrowArc::Meets(ThrowArc::Grenade(in, 2200, 794, false, false, ThrowSpot::eCrouched), claw, false));
    // and the claw, there, makes no shot at the Slig asleep from under it
    world.mEntities.push_back(MakeEntity(EntityKind::eSecurityOrb, 3012, 2349, 640, 2373, 664));
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 3005, 2477, 773, 2501, 797));
    world.mEntities.back().mState = 1;
    NavGraph g;
    g.Build(in);
    for (const Domain::GrenadeTarget& t : Domain::GrenadeTargets(in, world, &g))
    {
        for (const Domain::GrenadeShot& shot : t.mShots)
        {
            EXPECT_FALSE(shot.mY == 693 && shot.mX >= 2327 && shot.mX <= 2368 && shot.mKind == ThrowSpot::eLob) << shot.mX << " lands at " << shot.mLandX;
            EXPECT_FALSE(ThrowArc::Meets(ThrowArc::Grenade(in, shot.mX, shot.mY, false, shot.mFaceLeft, shot.mKind), claw, false)) << shot.mX << "," << shot.mY << " kind " << shot.mKind;
        }
    }
}

TEST(BotGrenadeTargets, AnAoSligAsleepIsThrownAtFromTheScreenOverItsOwn)
{
    NavInput in;
    in.mIsAe = false;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mFallForgive = 240;
    in.mLines.push_back(Line(303, 212, 455, 212, 0));
    in.mLines.push_back(Line(459, 212, 526, 212, 0));
    in.mLines.push_back(Line(553, 715, 746, 715, 0));
    in.mLines.push_back(Line(623, 21, 623, 690, 2));
    in.mLines.push_back(Line(154, 1272, 455, 1272, 0));
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eRockSack, 2004, 300, 1240, 324, 1264));
    world.mEntities.back().mInputs[1] = 2;
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 3003, 598, 694, 622, 718));
    world.mEntities.back().mState = 1;
    NavGraph g;
    g.Build(in);
    const std::vector<Domain::GrenadeTarget> targets = Domain::GrenadeTargets(in, world, &g);
    std::string ends;
    for (s32 x : {462, 487, 512})
    {
        for (s32 way = 0; way < 8; way++)
        {
            const ThrowArc::Flight& f = ThrowArc::Grenade(g, x, 212, false, way % 2 == 1, static_cast<ThrowSpot::Kind>(way / 2 == 0 ? ThrowSpot::eLob : way / 2 == 1 ? ThrowSpot::eUp : way / 2 == 2 ? ThrowSpot::eForward : ThrowSpot::eDown));
            ends += " " + std::to_string(x) + "/" + std::to_string(way) + ":" + std::to_string(f.mPoints.back().mX) + "," + std::to_string(f.mPoints.back().mY) + (f.mUnder ? "u" : "");
        }
    }
    ASSERT_EQ(targets.size(), 1u) << ends;
    EXPECT_EQ(targets[0].mSlig, 3003u);
    ASSERT_FALSE(targets[0].mShots.empty()) << ends;
    for (const Domain::GrenadeShot& shot : targets[0].mShots)
    {
        EXPECT_EQ(shot.mY, 212);
        EXPECT_FALSE(shot.mOffScreen);
        // (by where it lies, not anywhere on its beat: Rupture Farms' return path 3, Slig#5004 asleep at 3462, the grenades
        // went off at 3560..3588)
        EXPECT_LE(std::abs(shot.mLandX - 610), Domain::kGrenadeSure - 15) << shot.mX;
    }
    // (none from its own screen: one asleep is gone by quietly there, or taken over)
    in.mLines.push_back(Line(240, 715, 379, 715, 0));
    g.Build(in);
    for (const Domain::GrenadeTarget& t : Domain::GrenadeTargets(in, world, &g))
    {
        for (const Domain::GrenadeShot& shot : t.mShots)
        {
            EXPECT_EQ(shot.mY, 212);
        }
    }
    // (and awake it is not thrown at from up there: Abe takes it over)
    world.mEntities[1].mState = 0;
    for (const Domain::GrenadeTarget& t : Domain::GrenadeTargets(in, world, &g))
    {
        EXPECT_NE(t.mSlig, 3003u) << "awake";
    }
}

// AO: a hop that comes down within a sleeping Slig's noise wake-up distance on its screen wakes it (Abe::Motion_30_HopMid's noise):
// it is a landing by a Slig, as by one awake that faces it. A walk off (a fall's landing makes no noise) and one further off than
// its distance do not. Rupture Farms' path 20, the hop off the lift's top onto 615,715 by Slig#3003 asleep at 590.
TEST(BotDomain, AnAoHopDownBySleepingSligWakesIt)
{
    NavInput in;
    in.mIsAe = false;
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

TEST(BotGrenadeTargets, DISABLED_AnOrbIsGotByAGrenadeHeldUntilItGoesOffInTheAirByIt)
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

TEST(BotGrenadeTargets, DISABLED_ASligWhoseFloorGoesOnUnderAnOrbsScreenAndTheOnesFromALockerAreOnesForAGrenade)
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

TEST(BotGrenadeTargets, DISABLED_AGrenadeOfAesLiesWhereItComesDownIfItIsPutOnTheFloorToTheLastBit)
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

TEST(BotGrenadeTargets, DISABLED_AGrenadeComesBackOffASecurityOrbAndOneThrownFlatGoesUnderIt)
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

TEST(BotGrenadeTargets, DISABLED_AGrenadeOfAesComesBackDownOffAFloorItFliesUpUnder)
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

// AO, RuptureFarms' path 16: Slig#9009 walking right from 3492 up to Mudokon#9008 (its box about 3587) stopped by it at 3512 in one
// try and at 3562 in another, by the roll of Brain_Walking: the grenade waits for that
// AO, RuptureFarms' path 16: the grenade for Slig#9009, awake, landed ahead of it at 3376; it turned at the noise and walked off
// its floor the other way before the fuse was out
// The Rupture Farms return's path 5: from 1364,693 for Slig#2006 asleep at 1364 below, a grenade from there going off at 1448,
// "waiting" 800 frames for it to come there; it never did, and he woke it going on and was shot 6 times
TEST(BotGrenadeTargets, AnAoSligAsleepIsNotWaitedForToComeToTheBlast)
{
    EXPECT_FALSE(GrenadeSligTask::WaitsForItToCome(false, true));
    EXPECT_TRUE(GrenadeSligTask::WaitsForItToCome(false, false));
    EXPECT_TRUE(GrenadeSligTask::WaitsForItToCome(true, true));
    EXPECT_TRUE(GrenadeSligTask::WaitsForItToCome(true, false));
}

TEST(BotGrenadeTargets, AnAoGrenadeForASligIsHeldToGoOffAsItLands)
{
    // RF 16: Slig#9009 some 100 off where it lands as it lands
    EXPECT_TRUE(GrenadeSligTask::HeldToGoOffAsItLands(false, false, false, 100));
    // near there as it lands, or walking away from it then (0): the Rupture Farms return's path 3, Slig#5004
    EXPECT_FALSE(GrenadeSligTask::HeldToGoOffAsItLands(false, false, false, 20));
    EXPECT_FALSE(GrenadeSligTask::HeldToGoOffAsItLands(false, false, false, 0));
    // asleep: always
    EXPECT_TRUE(GrenadeSligTask::HeldToGoOffAsItLands(false, false, true, 0));
    EXPECT_FALSE(GrenadeSligTask::HeldToGoOffAsItLands(false, true, false, 100));
    EXPECT_FALSE(GrenadeSligTask::HeldToGoOffAsItLands(true, false, false, 100));
}

TEST(BotGrenadeTargets, AnAoSligStoodTurningPastItsBeatIsWaitedForUntilItWalks)
{
    // RuptureFarms' path 15: the spawner's Slig, beat 1304..2503, ran after Abe to under the ledge he stood on and turned about at
    // 2563 for 180 frames; the grenade, thrown for it walking on from there, missed
    SligAt slig;
    slig.mX = 2563;
    slig.mBeatMin = 1304;
    slig.mBeatMax = 2503;
    slig.mMotion = 5;
    EXPECT_TRUE(GrenadeSligTask::StandsAboutPastItsBeat(false, false, slig));
    slig.mMotion = 0;
    EXPECT_TRUE(GrenadeSligTask::StandsAboutPastItsBeat(false, false, slig));
    // walking: not
    slig.mMotion = 2;
    EXPECT_FALSE(GrenadeSligTask::StandsAboutPastItsBeat(false, false, slig));
    // in its beat (a pause at its end): not
    slig.mMotion = 5;
    slig.mX = 2480;
    EXPECT_FALSE(GrenadeSligTask::StandsAboutPastItsBeat(false, false, slig));
    // AE, a locker's, one asleep, one with no beat known: not
    slig.mX = 2563;
    EXPECT_FALSE(GrenadeSligTask::StandsAboutPastItsBeat(true, false, slig));
    EXPECT_FALSE(GrenadeSligTask::StandsAboutPastItsBeat(false, true, slig));
    slig.mAsleep = true;
    EXPECT_FALSE(GrenadeSligTask::StandsAboutPastItsBeat(false, false, slig));
    slig.mAsleep = false;
    slig.mBeatMin = slig.mBeatMax = 0;
    EXPECT_FALSE(GrenadeSligTask::StandsAboutPastItsBeat(false, false, slig));
}

TEST(BotGrenadeTargets, AnAoSligWalkingUpToAMudokonMayStopByItToBeatIt)
{
    EXPECT_TRUE(GrenadeSligTask::MayStopByMudokon(3492, false, 3587, 86, false));
    // walking away from it
    EXPECT_FALSE(GrenadeSligTask::MayStopByMudokon(3492, true, 3587, 86, false));
    // too far on to come to it before the grenade goes off
    EXPECT_FALSE(GrenadeSligTask::MayStopByMudokon(3000, false, 3587, 86, false));
    // stood by it, two grid cells off: stays there; one far ahead of where it stands is not by it
    EXPECT_TRUE(GrenadeSligTask::MayStopByMudokon(3512, false, 3570, 0, false));
    EXPECT_TRUE(GrenadeSligTask::MayStopByMudokon(3562, false, 3562, 0, false));
    EXPECT_FALSE(GrenadeSligTask::MayStopByMudokon(3412, false, 3587, 0, false));
    // half scale: cells half as wide
    EXPECT_TRUE(GrenadeSligTask::MayStopByMudokon(1000, true, 974, 0, true));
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

TEST(BotGrenadeTargets, DISABLED_NotThrownFromWhereItComesUpUnderAFloorNorFromWhereItsBlastReachesHim)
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

TEST(BotGrenadeTargets, DISABLED_ASligOnTheScreenUnderALedgeIsThrownAtOffTheLedgesEndAndGoneInAfter)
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
    ae.mIsAe = false;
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

// AO, the Rupture Farms return's path 15 with no grenade: Slog#7006 asleep on the floor of 313 that the zone of switch 180 wakes
// it from, and on the screen before, the ledge of 214 whose zone of 181 lets out Slig#5008 onto the floor under it. He runs
// from the Slog through its zone to the running jump up onto that ledge, takes over the Slig and has it shoot the Slog (and
// Slig#4003 on the screen past). One action, with the Slog dead among what it gives. Not where the Slog sleeps so near the
// zone that it is under the ledge before he is up.
TEST(BotAoSlogs, AZoneSlogIsRunThroughToASpawnZonesLedgeWithNoGrenade)
{
    const auto build = [](s32 slogX, Domain* out, s32* fromX)
    {
        NavInput in = AoInput();
        in.mSaves = true;
        in.mLines.push_back(Line(5165, 313, 5895, 313, 0));
        in.mLines.push_back(Line(6179, 313, 6909, 313, 0));
        in.mLines.push_back(Line(6264, 214, 6522, 214, 0));
        in.mLines.push_back(Line(7203, 313, 7933, 313, 0));
        // (the ledge's hoist, as the map has it)
        NavFeature hoist = Feature(FeatureKind::eHoist, 6498, 217, 6522, 322);
        hoist.mDir = 0;
        in.mFeatures.push_back(hoist);
        NavFeature spawnZone = Feature(FeatureKind::eSwitchZone, 6428, 209, 6521, 233);
        spawnZone.mSwitch = 181;
        spawnZone.mA = 0;
        in.mFeatures.push_back(spawnZone);
        NavFeature slogZone = Feature(FeatureKind::eSwitchZone, 7424, 290, 7523, 330);
        slogZone.mSwitch = 180;
        slogZone.mA = 0;
        in.mFeatures.push_back(slogZone);
        NavGraph g;
        g.Build(in);
        static relive::Path_SligSpawner tlv;
        World world;
        world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 5008, 6351, 291, 6375, 315));
        world.mEntities.back().mSwitch = 181;
        world.mEntities.back().mInputs[0] = 1;
        world.mTlvs.push_back(&tlv);
        world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 4003, 5588, 290, 5612, 314));
        world.mTlvs.push_back(nullptr);
        Entity slog = MakeEntity(EntityKind::eSlog, 7006, slogX - 12, 295, slogX + 12, 315);
        slog.mInputs[5] = 180;
        world.mAoSlogsAsleep.push_back(slog);
        const Domain d = Domain::Build(g, world, g.NodeAt(7558, 313, false), nullptr, false, true);
        EXPECT_FALSE(d.mStart.Has({Key::kRocks, 1}));
        const Goap::Plan plan = Goap::Planner::Find(d.mStart, {{Key::Switch(World::HazardSwitch(7006)), 1}}, d.mActions);
        *out = d;
        for (const DomainStep& st : d.mSteps)
        {
            *fromX = st.mRunFrom > 0 ? g.Nodes()[static_cast<std::size_t>(st.mRunFrom - 1)].mX : *fromX;
        }
        return plan;
    };
    Domain d;
    s32 fromX = -1;
    const Goap::Plan plan = build(7758, &d, &fromX);
    ASSERT_TRUE(plan.mFound) << d.Text();
    ASSERT_EQ(plan.mSteps.size(), 1u) << d.Text();
    const Goap::Action& run = d.mActions[static_cast<std::size_t>(plan.mSteps[0])];
    const DomainStep& step = d.mSteps[static_cast<std::size_t>(run.mTag)];
    EXPECT_EQ(step.mKind, StepKind::eZone) << run.mName;
    EXPECT_EQ(step.mOther, 181u);
    EXPECT_EQ(step.mRunSlog, 7006u);
    // (from the last cell short of the zone, 7533)
    ASSERT_GT(step.mRunFrom, 0);
    EXPECT_EQ(fromX, 7533);
    EXPECT_EQ(step.mTarget, 4004u);
    ASSERT_GT(step.mRunIn, 0);
    EXPECT_TRUE(HasFact(run.mEffects, Key::Mud(5008), 2));
    EXPECT_TRUE(HasFact(run.mEffects, Key::Mud(4003), 2));
    EXPECT_TRUE(HasFact(run.mEffects, Key::Switch(181), 1));
    // (a way one way: not for a hedge, Bot's stocking up before leaving)
    EXPECT_TRUE(Domain::PlanRunsFromSlog(d, d.mActions, plan));
    EXPECT_FALSE(Domain::PlanRunsFromSlog(d, d.mActions, Goap::Plan{}));
    // (the Slog woken 3 cells off the zone: no lead, no plan)
    Domain near;
    s32 nearFrom = -1;
    EXPECT_FALSE(build(7633, &near, &nearFrom).mFound) << near.Text();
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
