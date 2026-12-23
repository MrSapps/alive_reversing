#include "../BotTestsShared.hpp"
#include "../../Bot/Actions/ActionTask.hpp"
#include "../../Bot/Facts/Throws.hpp"

// The floors and ledges of the Scrabanian Temple's path 8, Secret C as the level has them (cameras 8 and 9): Abe's ledge on the right with
// a hoist down, the Scrab's floor under both screens with a gap each side, the Mudokons' ledge, the worker portal's ledge and Abe's
// refuge on the left (with its hoist up from the floor, unless farLedge is false)
static NavInput TempleSecretCInput(bool farLedge)
{
    NavInput in = AoInput();
    in.mSaves = true;
    in.mLines.push_back(Line(480, 694, 730, 694, 0));
    in.mLines.push_back(Line(1403, 564, 1403, 709, 2));
    in.mLines.push_back(Line(479, 569, 479, 708, 1));
    in.mLines.push_back(Line(1453, 795, 1755, 795, 0));
    if (farLedge)
    {
        in.mLines.push_back(Line(81, 694, 328, 694, 0));
    }
    in.mLines.push_back(Line(506, 794, 804, 794, 0));
    in.mLines.push_back(Line(1125, 795, 1373, 795, 0));
    in.mLines.push_back(Line(1552, 694, 1817, 694, 0));
    in.mLines.push_back(Line(1159, 695, 1424, 695, 0));
    in.mLines.push_back(Line(1628, 572, 1628, 843, 2));
    in.mLines.push_back(Line(278, 569, 278, 827, 1));
    in.mLines.push_back(Line(130, 794, 428, 794, 0));
    // the ledge edges and the hoists up to them from the floor under, as the level has them
    in.mFeatures.push_back(Feature(FeatureKind::eEdge, 503, 800, 527, 824));
    in.mFeatures.push_back(Feature(FeatureKind::eEdge, 404, 800, 428, 824));
    in.mFeatures.push_back(Feature(FeatureKind::eEdge, 1453, 800, 1477, 824));
    in.mFeatures.push_back(Feature(FeatureKind::eEdge, 1351, 800, 1375, 824));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 1553, 702, 1577, 811));
    in.mFeatures.back().mDir = 1;
    if (farLedge)
    {
        in.mFeatures.push_back(Feature(FeatureKind::eHoist, 303, 702, 327, 811));
        in.mFeatures.back().mDir = 0;
    }
    return in;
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

TEST(BotSlogs, DISABLED_ABoneIsNotThrownWhereItWouldRollOffTheScreen)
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

TEST(BotSlogs, DISABLED_ASlogLooseOnAFloorWithNoStretchIsBaitedUnderAThingThatFallsFromClearOfIt)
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

// A running jump asked for within three cells of an open portal of his own ahead is taken into it (Abe::CheckForPortalAndRunJump): the
// Scrabanian Temple's right ledge, his portal at 1603 and the jump asked for at 1532 from a stand at 1514, not at 1514 from a run
TEST(BotScrab, ARunningJumpAskedForWithinThreeCellsOfHisOpenPortalIsTakenIntoIt)
{
    NavInput in = AoInput();
    in.mLines.push_back(Line(1453, 795, 1755, 795, 0));
    in.mFeatures.push_back(Feature(FeatureKind::ePortal, 1603, 740, 1627, 803));
    NavGraph g;
    g.Build(in);
    World world;
    // not open: nothing in the way
    EXPECT_FALSE(GoToTask::OpenPortalWithin(world, g, 1532, 795, false, false, 3));
    RockAt open;
    open.mX = 1603;
    open.mY = 739;
    world.mPortalsOpen.push_back(open);
    EXPECT_TRUE(GoToTask::OpenPortalWithin(world, g, 1532, 795, false, false, 3));
    EXPECT_FALSE(GoToTask::OpenPortalWithin(world, g, 1514, 795, false, false, 3));
    // facing the other way, or past it: not ahead
    EXPECT_FALSE(GoToTask::OpenPortalWithin(world, g, 1532, 795, true, false, 3));
    EXPECT_FALSE(GoToTask::OpenPortalWithin(world, g, 1640, 795, false, false, 3));
}

// AO: a Scrab that walks its beat over the floor ahead of him gives no moment: hung from the ledge over its floor to draw it over to his
// side, pulled up as it runs at him, and then it is waited for from the ledge (ScrabWaryTask's tease). Not hung for with no Scrab ahead.
TEST(BotScrab, ATeaseIsHungForWhenTheScrabIsAheadAndPulledUpFromWhenItRuns)
{
    const NavInput in = TempleSecretCInput(true);
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, in, true, 1564, 694);
    World& world = BotTestAccess::TheWorld(bot);
    world.mEntities.push_back(MakeEntity(EntityKind::eScrab, 8011, 1236, 771, 1260, 795));
    ScrabAt scrab;
    scrab.mId = 8011;
    scrab.mX = 1314;
    scrab.mY = 795;
    scrab.mFacesLeft = false;
    scrab.mMotion = 0;
    world.mScrabs.push_back(scrab);
    BotTestAccess::FaceLeft(bot, true);
    const s32 goal = NodeNear(bot.Nav(), 315, 694);
    ASSERT_GE(goal, 0);
    ScrabWaryTask task("over its floor", goal, 0, 0);
    const auto pressed = [](const TaskStep& step, u32 bit)
    {
        return step.mKind == TaskStep::Kind::ePrim && step.mPrim.mKind == Prim::Kind::ePress && (step.mPrim.mBits & bit) != 0;
    };
    // standing still ahead of him all the while: he waits, then hangs
    bool hung = false;
    bool left = true;
    s32 calls = 0;
    for (; calls < 600 && !hung; calls++)
    {
        BotTestAccess::Put(bot, 1564, 694);
        BotTestAccess::FaceLeft(bot, left);
        const TaskStep step = task.Next(bot, "");
        left = step.mKind == TaskStep::Kind::ePrim && step.mPrim.mKind == Prim::Kind::eFace ? step.mPrim.mFaceLeft : left;
        hung = pressed(step, Btn::eDown);
    }
    ASSERT_TRUE(hung);
    EXPECT_GT(calls, 40);
    // hung and it still stands: no pull up
    BotTestAccess::Hang(bot, true);
    for (s32 i = 0; i < 30; i++)
    {
        BotTestAccess::TheWorld(bot).mScrabs[0].mMotion = 0;
        BotTestAccess::Hang(bot, true);
        const TaskStep step = task.Next(bot, "");
        EXPECT_FALSE(pressed(step, Btn::eUp));
    }
    // it runs at him: up within a few frames
    bool up = false;
    for (s32 i = 0; i < 12 && !up; i++)
    {
        BotTestAccess::TheWorld(bot).mScrabs[0].mMotion = 103;
        BotTestAccess::TheWorld(bot).mScrabs[0].mX = 1400 + i * 8;
        BotTestAccess::TheWorld(bot).mScrabs[0].mFacesLeft = false;
        BotTestAccess::Hang(bot, true);
        up = pressed(task.Next(bot, ""), Btn::eUp);
    }
    EXPECT_TRUE(up);
}

// AO, Scrabania temple 8 (c141, seed 4): another Scrab on no floor cell at all (5785,798, a screen over, for the 486 frames he waited) ended
// the pick of the one to tease for all of them, and #8009, #8010 and #8000 were left: it is left out, the one on the other line of the floor
// ahead is the pick. One on the landing's own line still ends it: it kills on reach as it runs.
TEST(BotScrab, AScrabOnNoFloorCellDoesNotEndThePickOfTheOneToTeaseOver)
{
    const NavInput in = TempleSecretCInput(true);
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, in, true, 1564, 694);
    World& world = BotTestAccess::TheWorld(bot);
    const auto scrab = [](u32 id, s32 x, s32 y)
    {
        ScrabAt s;
        s.mId = id;
        s.mX = x;
        s.mY = y;
        return s;
    };
    const s32 landing = NodeNear(bot.Nav(), 1564, 795);
    ASSERT_GE(landing, 0);
    const NavNode& land = bot.Nav().Nodes()[static_cast<std::size_t>(landing)];
    world.mScrabs = {scrab(8012, 5785, 798), scrab(8011, 1314, 795)};
    EXPECT_EQ(ScrabWaryTask::ScrabToTeaseOver(bot.Nav(), world, land, -1, bot.Abe()), 8011u);
    // on the floor under the hang: none, whichever else is about
    world.mScrabs = {scrab(8012, 5785, 798), scrab(8011, 1314, 795), scrab(8013, 1600, 795)};
    EXPECT_EQ(ScrabWaryTask::ScrabToTeaseOver(bot.Nav(), world, land, -1, bot.Abe()), 0u);
}

// Never with the Scrab on the floor under the hang (it kills on reach as it runs), and the pull up is pressed on the first frame of its run
TEST(BotScrab, NoTeaseWithTheScrabOnTheFloorUnderTheHangAndUpOnTheFirstFrameOfItsRun)
{
    const NavInput in = TempleSecretCInput(true);
    {
        ::Bot::Bot bot;
        BotTestAccess::Set(bot, in, true, 1564, 694);
        World& world = BotTestAccess::TheWorld(bot);
        world.mEntities.push_back(MakeEntity(EntityKind::eScrab, 8011, 1468, 771, 1492, 795));
        ScrabAt scrab;
        scrab.mId = 8011;
        scrab.mX = 1480;
        scrab.mY = 795;
        world.mScrabs.push_back(scrab);
        ScrabWaryTask task("over its floor", NodeNear(bot.Nav(), 315, 694), 0, 0);
        bool left = true;
        for (s32 i = 0; i < 150; i++)
        {
            BotTestAccess::Put(bot, 1564, 694);
            BotTestAccess::FaceLeft(bot, left);
            const TaskStep step = task.Next(bot, "");
            left = step.mKind == TaskStep::Kind::ePrim && step.mPrim.mKind == Prim::Kind::eFace ? step.mPrim.mFaceLeft : left;
            EXPECT_FALSE(step.mKind == TaskStep::Kind::ePrim && step.mPrim.mKind == Prim::Kind::ePress && (step.mPrim.mBits & Btn::eDown) != 0);
        }
    }
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, in, true, 1564, 694);
    World& world = BotTestAccess::TheWorld(bot);
    world.mEntities.push_back(MakeEntity(EntityKind::eScrab, 8011, 1302, 771, 1326, 795));
    ScrabAt scrab;
    scrab.mId = 8011;
    scrab.mX = 1314;
    scrab.mY = 795;
    world.mScrabs.push_back(scrab);
    ScrabWaryTask task("over its floor", NodeNear(bot.Nav(), 315, 694), 0, 0);
    bool left = true;
    bool hung = false;
    for (s32 i = 0; i < 300 && !hung; i++)
    {
        BotTestAccess::Put(bot, 1564, 694);
        BotTestAccess::FaceLeft(bot, left);
        const TaskStep step = task.Next(bot, "");
        left = step.mKind == TaskStep::Kind::ePrim && step.mPrim.mKind == Prim::Kind::eFace ? step.mPrim.mFaceLeft : left;
        hung = step.mKind == TaskStep::Kind::ePrim && step.mPrim.mKind == Prim::Kind::ePress && (step.mPrim.mBits & Btn::eDown) != 0;
    }
    ASSERT_TRUE(hung);
    const auto up = [&](s32 motion)
    {
        BotTestAccess::TheWorld(bot).mScrabs[0].mMotion = motion;
        BotTestAccess::Hang(bot, true);
        const TaskStep step = task.Next(bot, "");
        return step.mKind == TaskStep::Kind::ePrim && step.mPrim.mKind == Prim::Kind::ePress && (step.mPrim.mBits & Btn::eUp) != 0;
    };
    for (const s32 motion : {0, 104, 0, 0})
    {
        EXPECT_FALSE(up(motion)) << motion;
    }
    EXPECT_TRUE(up(111));
}

// And not with no Scrab ahead of him on the floor: it is waited for from the ledge as before
TEST(BotScrab, NoTeaseWithTheScrabBehindHim)
{
    const NavInput in = TempleSecretCInput(true);
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, in, true, 1564, 694);
    World& world = BotTestAccess::TheWorld(bot);
    world.mEntities.push_back(MakeEntity(EntityKind::eScrab, 8011, 1566, 771, 1590, 795));
    ScrabAt scrab;
    scrab.mId = 8011;
    scrab.mX = 1578;
    scrab.mY = 795;
    scrab.mMotion = 0;
    world.mScrabs.push_back(scrab);
    BotTestAccess::FaceLeft(bot, true);
    const s32 goal = NodeNear(bot.Nav(), 315, 694);
    ASSERT_GE(goal, 0);
    ScrabWaryTask task("over its floor", goal, 0, 0);
    for (s32 i = 0; i < 200; i++)
    {
        BotTestAccess::Put(bot, 1564, 694);
        BotTestAccess::FaceLeft(bot, true);
        const TaskStep step = task.Next(bot, "");
        EXPECT_FALSE(step.mKind == TaskStep::Kind::ePrim && step.mPrim.mKind == Prim::Kind::ePress && (step.mPrim.mBits & Btn::eDown) != 0);
    }
}

// AO: a Scrab behind him that walks away to the end of its floor: he sets off when it will be just short of the end as he lands, not
// with it far from it or past it, not with it standing, nor facing him
TEST(BotScrab, TheGoMomentIsTheScrabBehindHimWalkingAwayJustShortOfItsFloorsEnd)
{
    const auto goes = [](s32 scrabX, s32 motion, bool facesLeft)
    {
        const NavInput in = TempleSecretCInput(true);
        ::Bot::Bot bot;
        BotTestAccess::Set(bot, in, true, 1564, 694);
        World& world = BotTestAccess::TheWorld(bot);
        world.mEntities.push_back(MakeEntity(EntityKind::eScrab, 8011, 1566, 771, 1590, 795));
        ScrabAt scrab;
        scrab.mId = 8011;
        scrab.mX = scrabX;
        scrab.mY = 795;
        scrab.mMotion = motion;
        scrab.mFacesLeft = facesLeft;
        world.mScrabs.push_back(scrab);
        const s32 goal = NodeNear(bot.Nav(), 315, 694);
        ScrabWaryTask task("over its floor", goal, 0, 0);
        bool left = true;
        for (s32 i = 0; i < 6; i++)
        {
            BotTestAccess::Put(bot, 1564, 694);
            BotTestAccess::FaceLeft(bot, left);
            const TaskStep step = task.Next(bot, "");
            if (step.mKind == TaskStep::Kind::ePrim && step.mPrim.mKind == Prim::Kind::eFace)
            {
                left = step.mPrim.mFaceLeft;
                continue;
            }
            return step.mKind == TaskStep::Kind::ePrim && step.mPrim.mKind != Prim::Kind::eWait;
        }
        return false;
    };
    EXPECT_TRUE(goes(1550, 102, false));
    // too late: it is at the wall by the time he lands and turns on him
    EXPECT_FALSE(goes(1565, 102, false));
    // not behind where he lands
    EXPECT_FALSE(goes(1503, 102, false));
    EXPECT_FALSE(goes(1614, 104, false));
    EXPECT_FALSE(goes(1550, 0, false));
    EXPECT_FALSE(goes(1550, 102, true));
}
