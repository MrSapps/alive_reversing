#include "../BotTestsShared.hpp"
#include "../../Bot/Facts/Throws.hpp"
#include "../../Bot/Facts/BirdPortalFacts.hpp"
#include "../../Grid.hpp"

// AO, saving them: a Slig asleep by a lift stop that wakes it, with no orb on its screen, is one for a grenade from its own
// screen (asleep, it sees nothing). RuptureFarms' path 15: Slig#7004 asleep at 9781,313 by the lift's top stop; with Slig#4009
// spent on Slig#13005, nothing had it dead for the ride back up after #5004, and #4002 was lost. One asleep with no lift stop by
// it is not (sneaked by): grenades for those lost four in RuptureFarms' path 16.
TEST(BotGrenadeTargets, AnAoSligAsleepIsOneForAGrenadeWhenSavingThem)
{
    NavInput in;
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

// The flight of a rock as it was measured in the Mines (path 4, thrown from 962,460 to the right, a wall at 1100)
TEST(BotThrowArc, DISABLED_ARockFliesAsItWasMeasured)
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
TEST(BotThrowArc, DISABLED_ARockSetsOffTheMineItComesDownOnAndFliesOverTheNearOnes)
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

// AO: a blast on the screen of a claw whose alarm lets out Sligs sets the alarm off (AirExplosion broadcasts kEventShooting,
// which the claw answers before the blast gets it). Such a claw is not burst with a grenade, and a grenade at a Slig there is
// dear. The Rupture Farms return's path 9: the claw of 1348 burst to stock up, and the three Sligs of its alarm shot him.
TEST(BotGrenade, DISABLED_AnAoBlastOnTheScreenOfAClawWithAnAlarmIsNotPlanned)
{
    NavInput in;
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
    EXPECT_FALSE(Domain::GrenadeGetsMud(ae, world, target, shot, false));
    shot.mLandX = 3290;
    EXPECT_TRUE(Domain::GrenadeGetsMud(ae, world, target, shot, false));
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
    EXPECT_EQ(crouched(Domain::GrenadeTargets(ae, world)), 0);
}

TEST(BotGrenadeTargets, AnAoSligSeenAwakeIsNotThrownAtAsOneAsleep)
{
    NavInput in;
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
