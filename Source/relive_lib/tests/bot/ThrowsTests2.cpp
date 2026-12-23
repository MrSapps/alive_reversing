#include "../BotTestsShared.hpp"
#include "../../Bot/Facts/Throws.hpp"
#include "../../Grid.hpp"

// AO, saving them: the bottom row of RuptureFarms' return path 7 as its map has it. The floor of 3312..3687,1275 with Slig#6008
// walking 3451..3551 and three mines at its east end, the next screen's floor from 4336 past them, the screen before's to 2663. `shade` puts a shadow over
// x1..x2 of that floor (0: none).
static Domain AoBeatFloorDomain(bool slig, bool asleep, s32 shadeX1 = 0, s32 shadeX2 = 0, NavGraph* graph = nullptr, bool pair = false)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(2526, 1276, 2812, 1276, 0));
    in.mLines.push_back(Line(3211, 1275, 3840, 1275, 0));
    in.mLines.push_back(Line(4060, 1274, 4867, 1274, 0));
    World world;
    const u32 mines[] = {6005, 6004, 6003};
    for (s32 i = 0; i < 3; i++)
    {
        NavFeature mine = Feature(FeatureKind::eHazard, 3626 + i * 25, 1253, 3650 + i * 25, 1277);
        mine.mSwitch = World::HazardSwitch(mines[i]);
        in.mFeatures.push_back(mine);
        Entity m = MakeEntity(EntityKind::eMine, mines[i], 3626 + i * 25, 1253, 3650 + i * 25, 1277);
        m.mSwitch = mine.mSwitch;
        world.mEntities.push_back(m);
    }
    if (shadeX2 > shadeX1)
    {
        in.mFeatures.push_back(Feature(FeatureKind::eInvisibleZone, shadeX1, 1180, shadeX2, 1279));
    }
    if (slig)
    {
        Entity s = MakeEntity(EntityKind::eSlig, 6008, 3475, 1235, 3499, 1275);
        s.mBeatMin = 3451;
        s.mBeatMax = 3551;
        s.mState = asleep ? 1 : 0;
        world.mEntities.push_back(s);
        if (pair)
        {
            s.mId = 6009;
            s.mX1 = 3525;
            s.mX2 = 3549;
            world.mEntities.push_back(s);
        }
    }
    NavGraph local;
    NavGraph& g = graph ? *graph : local;
    g.Build(in);
    return Domain::Build(g, world, g.NodeAt(3337, 1275, false), nullptr, false, true);
}

// AO, the Rupture Farms return's path 15, camera column 5: the floor of 792 with Slig#17008 on it and the hole at its right end,
// the ledge of 690 over it with the boom machine, and under them the floor of 1175 with the zone of switch 60 at the hole's foot,
// which lets out the four Sligs of the spawners over that floor (two that keep to 5549..5623, two to 5648..5722).
static NavInput SpawnTrapInput()
{
    NavInput in = AoInput();
    in.mSaves = true;
    in.mLines.push_back(Line(5249, 690, 5523, 690, 0));
    in.mLines.push_back(Line(5598, 690, 5872, 690, 0));
    in.mLines.push_back(Line(5219, 792, 5623, 792, 0));
    in.mLines.push_back(Line(5224, 1175, 5970, 1175, 0));
    in.mLines.push_back(Line(5224, 1274, 5952, 1274, 0));
    in.mLines.push_back(Line(5399, 574, 5399, 889, 1));
    in.mLines.push_back(Line(5398, 1053, 5398, 1317, 1));
    in.mLines.push_back(Line(5724, 526, 5724, 1354, 2));
    // (the hoists as the map has them: up to the ledges from the floor of 792, and the one at its end over the hole)
    NavFeature up = Feature(FeatureKind::eHoist, 5599, 698, 5623, 800);
    up.mDir = 1;
    in.mFeatures.push_back(up);
    NavFeature upLeft = Feature(FeatureKind::eHoist, 5497, 696, 5521, 798);
    upLeft.mDir = 0;
    in.mFeatures.push_back(upLeft);
    NavFeature hole = Feature(FeatureKind::eHoist, 5599, 793, 5623, 895);
    hole.mDir = 0;
    in.mFeatures.push_back(hole);
    // (the hole's foot is a soft landing)
    in.mFeatures.push_back(Feature(FeatureKind::eSoftLanding, 5573, 1150, 5745, 1182));
    NavFeature zone = Feature(FeatureKind::eSwitchZone, 5573, 1129, 5745, 1181);
    zone.mSwitch = 60;
    zone.mA = 0;
    zone.mAnyScale = true;
    in.mFeatures.push_back(zone);
    return in;
}

static World SpawnTrapWorld(bool chasers = false)
{
    static relive::Path_TLV none;
    static relive::Path_SligSpawner spawnerTlv;
    spawnerTlv.mTlvType = ReliveTypes::eSligSpawner;
    World world;
    // (the boom machine on the ledge)
    world.mEntities.push_back(MakeEntity(EntityKind::eRockSack, 17013, 5473, 663, 5498, 696));
    world.mEntities.back().mInputs[1] = 2;
    world.mTlvs.push_back(&none);
    Entity guard = MakeEntity(EntityKind::eSlig, 17008, 5474, 775, 5498, 799);
    guard.mBeatMin = 5425;
    guard.mBeatMax = 5573;
    world.mEntities.push_back(guard);
    world.mTlvs.push_back(&none);
    // (the one that stands on the floor of 1175, left of the zone)
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 18002, 5449, 1156, 5473, 1180));
    world.mTlvs.push_back(&none);
    const s32 xs[4] = {5599, 5574, 5699, 5674};
    for (s32 k = 0; k < 4; k++)
    {
        Entity spawner = MakeEntity(EntityKind::eSlig, 18009 + static_cast<u32>(k), xs[k], 1058, xs[k] + 24, 1082);
        spawner.mSwitch = 60;
        spawner.mInputs[0] = chasers ? 1 : 0;
        spawner.mBeatMin = k < 2 ? 5549 : 5648;
        spawner.mBeatMax = k < 2 ? 5623 : 5722;
        world.mEntities.push_back(spawner);
        world.mTlvs.push_back(&spawnerTlv);
    }
    world.mRocks = 1;
    return world;
}

// The Scrabanian Temple's path 1, #8003 at 340,215 and #8007 at 390,214 on the ledge of 86..404 with the worker portal 8000 of 279..303,218:
// Abe can get up there, and a Mudokon on its portal's floor runs in by itself when that opens (Mudokon::FindBirdPortal), so the rescue is
// a chant alone from the floor below (out of the doves' reach), cheaper than the hello, follow and lead.
static NavInput PortalLedgeAbove()
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(86, 215, 404, 215, 0));
    in.mLines.push_back(Line(240, 319, 615, 319, 0));
    return in;
}

static World PortalLedgeWorld(bool portalGone)
{
    World world;
    Entity a = MakeEntity(EntityKind::eMudokon, 8003, 328, 175, 352, 215);
    a.mLive = true;
    a.mLiveX = 340;
    a.mLiveY = 215;
    Entity b = MakeEntity(EntityKind::eMudokon, 8007, 378, 175, 402, 214);
    b.mLive = true;
    b.mLiveX = 390;
    b.mLiveY = 214;
    Entity portal = MakeEntity(EntityKind::eBirdPortal, 8000, 279, 178, 303, 218);
    portal.mRescuePortal = true;
    portal.mGone = portalGone;
    world.mEntities = {a, b, portal};
    return world;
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
    EXPECT_FALSE(GrenadeSligTask::WaitsForItToCome(true));
    EXPECT_TRUE(GrenadeSligTask::WaitsForItToCome(false));
}

TEST(BotGrenadeTargets, AnAoGrenadeForASligIsHeldToGoOffAsItLands)
{
    // RF 16: Slig#9009 some 100 off where it lands as it lands
    EXPECT_TRUE(GrenadeSligTask::HeldToGoOffAsItLands(false, false, 100));
    // near there as it lands, or walking away from it then (0): the Rupture Farms return's path 3, Slig#5004
    EXPECT_FALSE(GrenadeSligTask::HeldToGoOffAsItLands(false, false, 20));
    EXPECT_FALSE(GrenadeSligTask::HeldToGoOffAsItLands(false, false, 0));
    // asleep: always
    EXPECT_TRUE(GrenadeSligTask::HeldToGoOffAsItLands(false, true, 0));
    EXPECT_FALSE(GrenadeSligTask::HeldToGoOffAsItLands(true, false, 100));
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
    EXPECT_TRUE(GrenadeSligTask::StandsAboutPastItsBeat(false, slig));
    slig.mMotion = 0;
    EXPECT_TRUE(GrenadeSligTask::StandsAboutPastItsBeat(false, slig));
    // walking: not
    slig.mMotion = 2;
    EXPECT_FALSE(GrenadeSligTask::StandsAboutPastItsBeat(false, slig));
    // in its beat (a pause at its end): not
    slig.mMotion = 5;
    slig.mX = 2480;
    EXPECT_FALSE(GrenadeSligTask::StandsAboutPastItsBeat(false, slig));
    // AE, a locker's, one asleep, one with no beat known: not
    slig.mX = 2563;
    EXPECT_FALSE(GrenadeSligTask::StandsAboutPastItsBeat(true, slig));
    slig.mAsleep = true;
    EXPECT_FALSE(GrenadeSligTask::StandsAboutPastItsBeat(false, slig));
    slig.mAsleep = false;
    slig.mBeatMin = slig.mBeatMax = 0;
    EXPECT_FALSE(GrenadeSligTask::StandsAboutPastItsBeat(false, slig));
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

TEST(BotThrowArc, AKeptGrenadeFlightIsTheOneWorkedOut)
{
    for (const bool ae : {true, false})
    {
        NavInput in = BoomRooms();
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

TEST(BotGrenadeTargets, DISABLED_AnAoSpawnersSligThatIsOutIsOneForAGrenadeDownOntoTheFloorItDropsTo)
{
    SpawnedSligWorld w;
    MakeSpawnedSligWorld(w, true, false);
    EXPECT_TRUE(Domain::SpawnerOut(w.in, w.world, 1));
    EXPECT_FALSE(Domain::SpawnerOut(w.in, w.world, 0));
    EXPECT_EQ(Domain::SpawnerFloorY(w.in, w.world.mEntities[1]), 1174);
    const std::vector<Domain::GrenadeTarget> targets = Domain::GrenadeTargets(w.in, w.world);
    ASSERT_EQ(targets.size(), 1u);
    EXPECT_EQ(targets[0].mSlig, 18010u);
    EXPECT_EQ(targets[0].mFloorY, 1174);
    ASSERT_FALSE(targets[0].mShots.empty());
    for (const Domain::GrenadeShot& shot : targets[0].mShots)
    {
        // (from the screen above, and in after it)
        EXPECT_TRUE(shot.mOffScreen);
        EXPECT_EQ(shot.mY, 791);
        EXPECT_LE(std::abs(shot.mLandX - 6511), Domain::kGrenadeSure - 15);
    }
    // (with the nav graph: only from where there is a way in after it, out of its blast)
    NavGraph g;
    g.Build(w.in);
    const std::vector<Domain::GrenadeTarget> walked = Domain::GrenadeTargets(w.in, w.world, &g);
    ASSERT_EQ(walked.size(), 1u);
    ASSERT_FALSE(walked[0].mShots.empty());
    for (const Domain::GrenadeShot& shot : walked[0].mShots)
    {
        const s32 from = g.NodeAt(shot.mX, shot.mY, false, 12);
        ASSERT_GE(from, 0);
        EXPECT_GE(Domain::WayOntoScreen(g, from, g.CameraOf(6511, 1169), false, shot.mLandX), 0);
    }
    // Not with its switch off (it never comes out), nor its Slig dead, nor AE's
    SpawnedSligWorld off;
    MakeSpawnedSligWorld(off, false, false);
    EXPECT_FALSE(Domain::SpawnerOut(off.in, off.world, 1));
    EXPECT_TRUE(Domain::GrenadeTargets(off.in, off.world).empty());
    SpawnedSligWorld dead;
    MakeSpawnedSligWorld(dead, true, true);
    EXPECT_TRUE(Domain::GrenadeTargets(dead.in, dead.world).empty());
    SpawnedSligWorld ae;
    MakeSpawnedSligWorld(ae, true, false);
    EXPECT_FALSE(Domain::SpawnerOut(ae.in, ae.world, 1));
}

TEST(BotFartBomb, AFailedWalkToThePerchIsSaidAndEndsTheTaskTheSecondTime)
{
    EXPECT_FALSE(FartBombTask::FailedWalkEnds(1));
    EXPECT_TRUE(FartBombTask::FailedWalkEnds(2));
}

// Such doors are crossed as timed, not as a switch is: the walk onto one has no switch value to wait for (it would never be
// had for all of them), and its cell is timed as a drill's (the tunnel of the Rupture Farms' path 20 to #6001, #6002, #6010).
// One that doesn't take turns is crossed as its switch is, as ever.
// AO: a trap door with floor further under it than the game forgives (240, then 180 more) and no soft landing there is
// no way down: Rupture Farms' path 20, through the doors of switch 15 at 712 to the floor at 1274 he lands dead
// (measured), walked in or run in. Onto a soft landing, or a floor near enough, it is.
// AO: no standing about for the first save with an awake Slig on his screen (Rupture Farms' path 20, come in at
// 1364,1274 under the Slig of 1589,1172: it came down and shot him as he stood). One asleep, possessed, of the other
// scale or on another screen is no reason.
// AO: an awake Slig seen standing at one place for 150 frames is taken to stay there for the grenade, not to walk its beat
// (Rupture Farms' path 20, Slig#3003 woken by the lift stood at 615 for thousands of frames, waited for at 688)
TEST(BotGrenadeTargets, AnAoSligThatHasStoodAWhileIsTakenToStay)
{
    EXPECT_FALSE(GrenadeSligTask::StaysPut(0, 60));
    EXPECT_FALSE(GrenadeSligTask::StaysPut(GrenadeSligTask::kStaysAfter - 1, 60));
    EXPECT_TRUE(GrenadeSligTask::StaysPut(GrenadeSligTask::kStaysAfter, 60));
    // (not while it may still be pausing at an end of its beat: up to 600 frames in AO's data)
    EXPECT_FALSE(GrenadeSligTask::StaysPut(500, 600));
    EXPECT_TRUE(GrenadeSligTask::StaysPut(631, 600));
}

// AO, saving them: a Slig asleep on the screen of a bird portal, a floor off it, is woken by the chant and the hello there
// (Slig::Brain_Sleeping), and is a grenade's from a floor level with its own across a gap. RuptureFarms' path 15, Secret A:
// Slig#16007 asleep at 1589,1174 over the portal of 1591,1280; "Drop down and sneak 1 step to the right, crouch, arm the
// grenade, and throw it to the right".
TEST(BotGrenadeTargets, DISABLED_AnAoSligAsleepOverAPortalIsWokenByItAndAGrenadesFromAFloorLevelWithIt)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(1151, 1174, 1476, 1174, 0));
    in.mLines.push_back(Line(1528, 1174, 1827, 1174, 0));
    in.mLines.push_back(Line(1525, 1278, 1899, 1278, 0));
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eRockSack, 17003, 6500, 650, 6524, 690));
    world.mEntities.back().mInputs[1] = 2;
    Entity slig = MakeEntity(EntityKind::eSlig, 16007, 1577, 1130, 1601, 1174);
    slig.mState = 1;
    slig.mInputs[2] = 9;
    world.mEntities.push_back(slig);
    // (no portal on its screen: left asleep, gone by quietly)
    EXPECT_FALSE(Domain::WokenByPortal(in, world, slig));
    EXPECT_TRUE(Domain::GrenadeTargets(in, world).empty());
    Entity portal = MakeEntity(EntityKind::eBirdPortal, 16001, 1579, 1240, 1603, 1280);
    portal.mRescuePortal = true;
    world.mEntities.push_back(portal);
    EXPECT_TRUE(Domain::WokenByPortal(in, world, slig));
    EXPECT_TRUE(Domain::WokenByPortal(in, world, slig, &world.mEntities.back()));
    // (another portal's rescue: not by this one)
    Entity other = MakeEntity(EntityKind::eBirdPortal, 12000, 5423, 1240, 5447, 1280);
    other.mRescuePortal = true;
    EXPECT_FALSE(Domain::WokenByPortal(in, world, slig, &other));
    const std::vector<Domain::GrenadeTarget> targets = Domain::GrenadeTargets(in, world);
    ASSERT_EQ(targets.size(), 1u);
    EXPECT_EQ(targets[0].mSlig, 16007u);
    ASSERT_FALSE(targets[0].mShots.empty());
    for (const Domain::GrenadeShot& shot : targets[0].mShots)
    {
        // (from the floor across the gap, thrown right at it)
        EXPECT_EQ(shot.mY, 1174);
        EXPECT_LE(shot.mX, 1476);
        EXPECT_FALSE(shot.mFaceLeft);
        EXPECT_FALSE(shot.mOffScreen);
    }
    // (seen awake: no sleeper)
    SligAt awake;
    awake.mId = 16007;
    awake.mSeen = true;
    awake.mAsleep = false;
    world.mSligs.push_back(awake);
    EXPECT_FALSE(Domain::WokenByPortal(in, world, slig));
    world.mSligs.clear();
    // (a portal on another screen, or AE, or not saving them: no)
    world.mEntities.back().mX1 += 1024;
    world.mEntities.back().mX2 += 1024;
    EXPECT_FALSE(Domain::WokenByPortal(in, world, slig));
    world.mEntities.back().mX1 -= 1024;
    world.mEntities.back().mX2 -= 1024;
    NavInput ae = in;
    EXPECT_FALSE(Domain::WokenByPortal(ae, world, slig));
    NavInput any = in;
    any.mSaves = false;
    EXPECT_FALSE(Domain::WokenByPortal(any, world, slig));
}

// AO: where a Slig turns at the end of its beat, and for how long it stands there, is not known (Slig::Brain_Walking stops it
// within two cells of the bound, the walk ends a stride on, then PauseALittle): a grenade is not thrown for one that may turn
// before it goes off. RuptureFarms' path 15, the spawner's Slig of beat 1304..2503 under the ledge of 2563..2663,214: thrown
// for as it walked right at 2357, to turn at 2460, it walked on to 2538 and the blast at 2417 missed; walking left from there,
// the way to 2346 is all walk.
TEST(BotGrenadeTargets, AnAoSligThatMayTurnBeforeTheBlastIsWaitedFor)
{
    SligAt slig;
    slig.mBeatMin = 1304;
    slig.mBeatMax = 2503;
    slig.mMotion = 2;
    slig.mX = 2357;
    slig.mFacingLeft = false;
    EXPECT_TRUE(GrenadeSligTask::MayTurnBeforeTheBlast(false, slig, 1304, 2503, GrenadeSligTask::kAhead));
    // stood at the end, not yet turned: the same
    slig.mX = 2538;
    slig.mMotion = 0;
    EXPECT_TRUE(GrenadeSligTask::MayTurnBeforeTheBlast(false, slig, 1304, 2503, GrenadeSligTask::kAhead));
    // turned and walking left: thrown for
    slig.mFacingLeft = true;
    slig.mMotion = 2;
    EXPECT_FALSE(GrenadeSligTask::MayTurnBeforeTheBlast(false, slig, 1304, 2503, GrenadeSligTask::kAhead));
    // walking right well off the end: thrown for
    slig.mFacingLeft = false;
    slig.mX = 1700;
    EXPECT_FALSE(GrenadeSligTask::MayTurnBeforeTheBlast(false, slig, 1304, 2503, GrenadeSligTask::kAhead));
    // stood in its beat near its end: it stays, thrown for (the Rupture Farms return's path 14, Slig#4003 at 665 of 478..1428)
    slig.mX = 2460;
    slig.mMotion = 0;
    EXPECT_FALSE(GrenadeSligTask::MayTurnBeforeTheBlast(false, slig, 1304, 2503, GrenadeSligTask::kAhead));
    slig.mMotion = 2;
    // a beat too short to walk it without a turn: as before, thrown for
    slig.mX = 650;
    EXPECT_FALSE(GrenadeSligTask::MayTurnBeforeTheBlast(false, slig, 500, 700, GrenadeSligTask::kAhead));
    // AE, a locker's, one asleep: as before
    slig.mX = 2357;
    EXPECT_FALSE(GrenadeSligTask::MayTurnBeforeTheBlast(true, slig, 1304, 2503, GrenadeSligTask::kAhead));
    slig.mAsleep = true;
    EXPECT_FALSE(GrenadeSligTask::MayTurnBeforeTheBlast(false, slig, 1304, 2503, GrenadeSligTask::kAhead));
}

// AO: a grenade for a Slig walking on to where it lands is held to land as the Slig comes there: the landing's noise stops it
// (Brain_Walking, kEventSuspiciousNoise), and the blast follows within the fuse's 15 frames. It walks a cell in 9 frames.
// RuptureFarms' path 15, the spawner's Slig walking left from 2488 under the ledge of 2613: thrown for 2344 for a walk at 2.2 a
// frame, the blast was 60 off it.
TEST(BotGrenadeTargets, AnAoGrenadeIsHeldToLandAsTheSligWalksThere)
{
    EXPECT_EQ(GrenadeSligTask::AoWalkPace(false), 277);
    // from 2530 walking left to 2346: 66 frames, 6 to leave the hand and 25 in the air: held 35
    EXPECT_EQ(GrenadeSligTask::CookToMeet(2530, true, 2346, 25, false), 35);
    // too far off: it lands after the earliest blast
    EXPECT_EQ(GrenadeSligTask::CookToMeet(2600, true, 2346, 25, false), -1);
    // too near: no hold short enough
    EXPECT_EQ(GrenadeSligTask::CookToMeet(2420, true, 2346, 25, false), -1);
    // behind it: none
    EXPECT_EQ(GrenadeSligTask::CookToMeet(2300, true, 2346, 25, false), -1);
    // walking right, the same
    EXPECT_EQ(GrenadeSligTask::CookToMeet(2162, false, 2346, 25, false), 35);
}

// AO, saving them: a spawner's chasing Slig let out already walks its beat across screens for good, and is one for a grenade from
// its screen off its floor as it comes by (as one with an orb on its screen), not from the screen before: it is not put back where
// the map has it as he comes in. Rupture Farms' path 15: spawner #2002's Slig, let out by the zone of switch 2 at the landing of
// 2563,214, walks the floor of 1304..2527,315 under that ledge; the way back up out of Secret A is onto that floor, and was shut for
// good. "Wait for him to leave the screen then toss a grenade to the left to kill him".
TEST(BotGrenadeTargets, AnAoSpawnersChasingSligLetOutIsThrownAtFromItsScreen)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(1304, 315, 2819, 315, 0));
    in.mLines.push_back(Line(2551, 214, 2817, 214, 0));
    World world;
    relive::Path_TLV none;
    relive::Path_Slig spawnerTlv;
    spawnerTlv.mTlvType = ReliveTypes::eSligSpawner;
    world.mEntities.push_back(MakeEntity(EntityKind::eRockSack, 13003, 8746, 660, 8770, 694));
    world.mEntities.back().mInputs[1] = 2;
    world.mTlvs.push_back(&none);
    Entity slig = MakeEntity(EntityKind::eSlig, 2002, 2257, 295, 2281, 319);
    slig.mSwitch = 2;
    slig.mInputs[0] = 1;
    world.mEntities.push_back(slig);
    world.mTlvs.push_back(&spawnerTlv);
    // not let out yet: not one
    EXPECT_TRUE(Domain::GrenadeTargets(in, world).empty());
    // let out: thrown at from the ledge over its floor, on its screen
    world.mSwitches[2] = 1;
    const std::vector<Domain::GrenadeTarget> targets = Domain::GrenadeTargets(in, world);
    ASSERT_EQ(targets.size(), 1u);
    EXPECT_EQ(targets[0].mSlig, 2002u);
    ASSERT_FALSE(targets[0].mShots.empty());
    for (const Domain::GrenadeShot& shot : targets[0].mShots)
    {
        EXPECT_EQ(shot.mY, 214);
        EXPECT_FALSE(shot.mOffScreen);
    }
    // not in a run that saves them, as before
    NavInput any = in;
    any.mSaves = false;
    for (const Domain::GrenadeTarget& t : Domain::GrenadeTargets(any, world))
    {
        for (const Domain::GrenadeShot& shot : t.mShots)
        {
            EXPECT_TRUE(shot.mOffScreen);
        }
    }
}

// AO: a Slig awake walking its floor under a ledge of its own screen is thrown at from a shadow on that ledge, down onto its
// beat, and he stays on the screen (the Rupture Farms return's path 16, Slig#9010 walking 3351..3549,797 under the ledge of 695
// with the shadows of 3537..3587: "Wait for the Slig below you to walk to the left then toss a grenade down"). Not from a cell of
// the ledge out of the shadow, where it and any on the ledge see him.
TEST(BotGrenadeTargets, AnAoSligUnderALedgeOfItsScreenIsThrownAtFromAShadowOnTheLedge)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(3312, 795, 3562, 795, 0));
    in.mLines.push_back(Line(3537, 695, 3687, 695, 0));
    in.mLines.push_back(Line(3312, 1174, 3687, 1174, 0));
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eRockSack, 10004, 3626, 1140, 3650, 1174));
    world.mEntities.back().mInputs[1] = 2;
    Entity slig = MakeEntity(EntityKind::eSlig, 9010, 3438, 755, 3462, 795);
    slig.mBeatMin = 3351;
    slig.mBeatMax = 3549;
    world.mEntities.push_back(slig);
    // no shadow on the ledge: none
    EXPECT_TRUE(Domain::GrenadeTargets(in, world).empty());
    in.mFeatures.push_back(Feature(FeatureKind::eInvisibleZone, 3510, 600, 3615, 700));
    const std::vector<Domain::GrenadeTarget> targets = Domain::GrenadeTargets(in, world);
    ASSERT_EQ(targets.size(), 1u);
    EXPECT_EQ(targets[0].mSlig, 9010u);
    ASSERT_FALSE(targets[0].mShots.empty());
    for (const Domain::GrenadeShot& shot : targets[0].mShots)
    {
        EXPECT_EQ(shot.mY, 695);
        EXPECT_TRUE(shot.mHidden) << shot.mX;
        EXPECT_FALSE(shot.mOffScreen) << shot.mX;
        EXPECT_TRUE(shot.mFromLedge) << shot.mX;
        EXPECT_GE(shot.mLandX, 3351 - 15) << shot.mX;
        EXPECT_LE(shot.mLandX, 3549 + 15) << shot.mX;
    }
}

// AO: the walk in onto a Slig's screen after a grenade thrown at it from the screen before ends two cells past the screen's
// edge cell (the sneak to the cell after it is carried on a step by the screen's change), not where its blast gets him with his
// back to it, and there he turns his back on it where facing it the blast would get him. RuptureFarms' return path 7: thrown at
// Slig#6008 from 2663,1275 to go off at 3452, in from 3312 he stood at 3362 facing it, and the blast killed him and the Slig, six
// times.
TEST(BotGrenadeTargets, AnAoWalkInAfterAGrenadeFromTheScreenBeforeEndsOutOfItsBlast)
{
    NavGraph g;
    AoBeatFloorDomain(false, false, 0, 0, &g);
    const s32 from = g.NodeAt(2663, 1275, false);
    ASSERT_GE(from, 0);
    const s32 sligCam = g.CameraOf(3487, 1270);
    // (no blast to keep out of, or one well on: the walk in)
    EXPECT_GE(Domain::WayOntoScreen(g, from, sligCam, false), 0);
    EXPECT_GE(Domain::WayOntoScreen(g, from, sligCam, false, 3452), 0);
    // (one that goes off 78 on from where he stands: none)
    EXPECT_LT(Domain::WayOntoScreen(g, from, sligCam, false, 3440), 0);
    // (stood at 3362 facing the blast of 3450: his back to it; facing away already, or far enough: as he is)
    EXPECT_TRUE(GrenadeSligTask::TurnsFromBlast(3362, false, 3450, false));
    EXPECT_FALSE(GrenadeSligTask::TurnsFromBlast(3362, true, 3450, false));
    EXPECT_FALSE(GrenadeSligTask::TurnsFromBlast(3337, false, 3450, false));
    EXPECT_TRUE(GrenadeSligTask::TurnsFromBlast(3450, true, 3362, false));
}

// AO, saving them: a spawner's Slig that walks no chase, not out yet, whose switch the zone of an invisible switch sets, is thrown
// at as if it were out, from the screen over its floor only, anywhere it will walk, he staying up there, and with that switch on
// first (GrenadeTarget::mLetOut, mStays). Out and seen on its floor with him on the screen over it, the same with no switch
// wanted. One that comes out chasing is none of these. The Rupture Farms return's path 15, the four of switch 60: "Four other
// Sligs fall from the sky and kill you. Now drop down and stand about in the middle of the ledge and start throwing grenades
// down the hole until the remaining Sligs are dead".
TEST(BotGrenadeTargets, AnAoSpawnersSligAZoneLetsOutIsThrownAtFromTheScreenOverItWithTheZonesSwitchOn)
{
    const NavInput in = SpawnTrapInput();
    World world = SpawnTrapWorld();
    NavGraph g;
    g.Build(in);
    for (std::size_t i = 3; i < 7; i++)
    {
        EXPECT_TRUE(Domain::ZoneLetsOut(in, world, i)) << i;
    }
    EXPECT_FALSE(Domain::ZoneLetsOut(in, world, 1));
    std::vector<Domain::GrenadeTarget> targets = Domain::GrenadeTargets(in, world, &g);
    std::set<u32> thrownAt;
    for (const Domain::GrenadeTarget& t : targets)
    {
        if (t.mSlig < 18009)
        {
            continue;
        }
        thrownAt.insert(t.mSlig);
        EXPECT_EQ(t.mLetOut, 60) << t.mSlig;
        EXPECT_TRUE(t.mStays) << t.mSlig;
        EXPECT_EQ(t.mFloorY, 1175);
        ASSERT_FALSE(t.mShots.empty());
        for (const Domain::GrenadeShot& shot : t.mShots)
        {
            // (from the floor or the ledge over the hole, not gone in after, and it goes off where that one walks or by it)
            EXPECT_TRUE(shot.mY == 792 || shot.mY == 690) << t.mSlig << " " << shot.mY;
            EXPECT_FALSE(shot.mOffScreen) << t.mSlig;
            const bool left = t.mSlig < 18011;
            EXPECT_GE(shot.mLandX, (left ? 5549 : 5648) - 45) << t.mSlig;
            EXPECT_LE(shot.mLandX, (left ? 5623 : 5722) + 45) << t.mSlig;
        }
    }
    EXPECT_EQ(thrownAt, (std::set<u32>{18009, 18010, 18011, 18012}));
    // out, and seen on their floor from the screen over it: the same throws, no switch wanted
    world.mSwitches[60] = 1;
    world.mAbeX = 5560;
    world.mAbeY = 792;
    SligAt out;
    out.mX = 5686;
    out.mY = 1174;
    world.mSligs.push_back(out);
    targets = Domain::GrenadeTargets(in, world, &g);
    s32 stay = 0;
    for (const Domain::GrenadeTarget& t : targets)
    {
        if (t.mSlig >= 18009)
        {
            stay++;
            EXPECT_EQ(t.mLetOut, 0);
            EXPECT_TRUE(t.mStays);
            for (const Domain::GrenadeShot& shot : t.mShots)
            {
                EXPECT_FALSE(shot.mOffScreen);
            }
        }
    }
    EXPECT_EQ(stay, 4);
    // he on their own screen: not thrown at as ones that stay under him
    world.mAbeY = 1175;
    for (const Domain::GrenadeTarget& t : Domain::GrenadeTargets(in, world, &g))
    {
        EXPECT_FALSE(t.mStays) << t.mSlig;
    }
    // ones that come out chasing, or a run that saves none: none of these
    World chasers = SpawnTrapWorld(true);
    EXPECT_FALSE(Domain::ZoneLetsOut(in, chasers, 3));
    for (const Domain::GrenadeTarget& t : Domain::GrenadeTargets(in, chasers, &g))
    {
        EXPECT_LT(t.mSlig, 18009u);
    }
    NavInput kills = in;
    kills.mSaves = false;
    world = SpawnTrapWorld();
    EXPECT_FALSE(Domain::ZoneLetsOut(kills, world, 3));
}

TEST(BotGrenade, PickShot_NearestLandingAsToday)
{
    const std::vector<GrenadeSligTask::ShotChoice> shots = {{ThrowSpot::eLob, 579, 668}, {ThrowSpot::eForward, 675, 668}};
    EXPECT_EQ(GrenadeSligTask::PickShot(shots, {}), 1);
}

TEST(BotGrenade, PickShot_AMissedKindIsLeftOutWhileAnotherIsThere)
{
    const std::vector<ThrowSpot::Kind> bad = {ThrowSpot::eForward};
    // the Slig is to be at 668: the lob lands 89 off, wait for it to come
    EXPECT_EQ(GrenadeSligTask::PickShot({{ThrowSpot::eLob, 579, 668}, {ThrowSpot::eForward, 675, 668}}, bad), -1);
    // at 585 the lob is the one
    EXPECT_EQ(GrenadeSligTask::PickShot({{ThrowSpot::eLob, 579, 585}, {ThrowSpot::eForward, 675, 585}}, bad), 0);
}

TEST(BotGrenade, PickShot_AllKindsMissedStartsAgain)
{
    const std::vector<ThrowSpot::Kind> bad = {ThrowSpot::eForward, ThrowSpot::eLob};
    EXPECT_EQ(GrenadeSligTask::PickShot({{ThrowSpot::eLob, 579, 668}, {ThrowSpot::eForward, 675, 668}}, bad), 1);
}

// A grenade that missed a Slig is remembered by the bot, past a rewind that puts its memory back
TEST(BotGrenade, GrenadeSligTask_AMissIsRemembered)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 375;
    in.mCamH = 260;
    in.mLines.push_back(Line(0, 1240, 400, 1240, 0));
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, in, true, 200, 1240);
    EXPECT_TRUE(GrenadeSligTask::NotesMiss(3));
    EXPECT_FALSE(GrenadeSligTask::NotesMiss(-1));
    EXPECT_FALSE(BotTestAccess::SligThrowBad(bot, 12007, 3, ThrowSpot::eForward));
    EXPECT_TRUE(BotTestAccess::SligThrowBadAfterPutBack(bot, 12007, 3, ThrowSpot::eForward));
    EXPECT_FALSE(BotTestAccess::SligThrowBad(bot, 12007, 3, ThrowSpot::eLob));
}

// ---- AE Slig Barracks path 1, round 2 (aeb1): Rule K, a save only in cover, rule S for the other Slig ----

// From the hidden cell 62 the up throw lands at 143 and its blast gets a Slig anywhere on 87..187 (58..228), 81 off him; from 112 it
// lands at 193 and misses one at 87; from 87 itself it reaches him.
TEST(BotGrenadeTargets, CoversBeat_TheUpThrowFromTheFarShadow)
{
    EXPECT_TRUE(Domain::CoversBeat(143, 87, 187, 62, false));
    EXPECT_FALSE(Domain::CoversBeat(193, 87, 187, 112, false));
    EXPECT_FALSE(Domain::CoversBeat(143, 87, 187, 87, false));
}

// A Slig the map gives no beat, seen to walk 137..237: one for the grenade from the shadow all the same (Bot hands the beat as walked
// on in SligAt::mLearnedMin/Max)
TEST(BotGrenadeTargets, DISABLED_GrenadeTargets_ABeatAsWalkedDoesWhereTheMapGivesNone)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 368;
    in.mCamH = 240;
    in.mLines.push_back(Line(0, 1240, 367, 1240, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eInvisibleZone, 25, 1100, 139, 1245));
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eRockSack, 13001, 138, 1200, 162, 1240));
    world.mEntities.back().mInputs[1] = 2;
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 13005, 112, 1200, 162, 1240));
    world.mEntities.push_back(MakeEntity(EntityKind::eSecurityOrb, 13015, 330, 1210, 340, 1220));
    EXPECT_TRUE(Domain::GrenadeTargets(in, world).empty());
    SligAt seen;
    seen.mId = 13005;
    seen.mSeen = true;
    seen.mX = 137;
    seen.mY = 1240;
    seen.mLearnedMin = 137;
    seen.mLearnedMax = 237;
    world.mSligs.push_back(seen);
    const std::vector<Domain::GrenadeTarget> targets = Domain::GrenadeTargets(in, world);
    ASSERT_EQ(targets.size(), 1u);
    EXPECT_TRUE(targets[0].mFromShadow);
}

// AO, saving them: a grenade comes back off a claw as it does off an orb (SecurityClaw sets CanExplode: Grenade::OnCollision_BounceOff),
// off the box of all it covers as it swings, so a shot at it is one by where the flight has it after that. The Rupture Farms return's
// path 16, SecurityOrb#10010 at 3537,1137: "from 3462,1173 ... to go off at 3570,1154" came back off the claw's corner at 3548,1105,
// fell down the gap to the floor under, and went off by the Mudokon there and him (4 of 4).
TEST(BotGrenadeTargets, AnAoClawIsOneAGrenadeComesBackOffLikeAnOrb)
{
    NavInput in;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(300, 100, 700, 100, 0));
    relive::Path_BoomMachine machine;
    machine.mTlvType = ReliveTypes::eBoomMachine;
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eRockSack, 13002, 675, 68, 699, 104));
    world.mTlvs.push_back(&machine);
    world.mEntities.push_back(MakeEntity(EntityKind::eSecurityOrb, 12020, 450, 40, 474, 64));
    relive::Path_TLV claw;
    claw.mTlvType = ReliveTypes::eSecurityClaw;
    world.mTlvs.push_back(&claw);
    const std::vector<Domain::OrbTarget> targets = Domain::OrbTargets(in, world);
    ASSERT_EQ(targets.size(), 1u);
    ASSERT_FALSE(targets[0].mShots.empty());
    const std::vector<ThrowArc::Box> off{ThrowArc::BoxOf(450, 40, false, world.mClawBox)};
    s32 bounced = 0;
    for (const Domain::OrbShot& shot : targets[0].mShots)
    {
        const ThrowArc::Flight flight = ThrowArc::Grenade(in, shot.mX, shot.mY, false, shot.mFaceLeft, shot.mKind, ThrowArc::kFuse - shot.mHold, &off);
        const ThrowArc::Flight straight = ThrowArc::Grenade(in, shot.mX, shot.mY, false, shot.mFaceLeft, shot.mKind, ThrowArc::kFuse - shot.mHold);
        EXPECT_EQ(flight.mPoints.back().mX, shot.mAtX) << shot.mX;
        EXPECT_EQ(flight.mPoints.back().mY, shot.mAtY) << shot.mX;
        bounced += flight.mPoints.back().mX != straight.mPoints.back().mX || flight.mPoints.back().mY != straight.mPoints.back().mY ? 1 : 0;
        EXPECT_TRUE(Domain::BlastGetsOrb(shot.mAtX, shot.mAtY, 450, 40, false, true)) << shot.mX;
    }
    // (some of the throws offered do come back off it: the test is of those)
    EXPECT_GT(bounced, 0);
}

TEST(BotAoPortal, AChantFromAfarNeedsTheMineOnThePortalsFloorGone)
{
    for (const s32 mineX : {365, 600})
    {
        NavGraph g;
        g.Build(PortalLedgeAbove());
        World world = PortalLedgeWorld(false);
        // (#8003 at the portal's side of the floor, #8007 further off, the mine at 365 between them or at 600 past the lot)
        Entity mine = MakeEntity(EntityKind::eMine, 8100, mineX - 12, 200, mineX + 12, 215);
        mine.mSwitch = World::HazardSwitch(8100);
        world.mEntities.push_back(mine);
        const s32 abe = g.NodeAt(265, 215, false);
        ASSERT_GE(abe, 0);
        const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
        s32 rescues = 0;
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.find("Rescue Mudokon#8007") != 0)
            {
                continue;
            }
            rescues++;
            const bool needs = std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Switch(World::HazardSwitch(8100)), 1}) != a.mPre.end();
            EXPECT_EQ(needs, mineX == 365) << a.mName;
        }
        EXPECT_GE(rescues, 1) << d.Text();
    }
}

// The Brewery's path 17 (Zulag 9, the executive offices; AE `any`, 3 of 6 left): a stand in the open on the floor a Slig walks, on its screen, is no place to fly a fart at it
// from: the flight takes some 330 frames and it shoots on the way (1337,980 to the Slig of 1412..1562). A fact of the game, the same for every profile.
TEST(BotFart, NoStandOnTheTargetsFloorInItsSightWhateverIsBeingDone)
{
    NavGraph g;
    g.Build(BrewCorridor(false));
    World world = BrewWorld(false);
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 3500, 250, 276, 274, 300));
    world.mEntities.back().mCamera = 1;
    const Domain domain = Domain::Build(g, world, g.NodeAt(12, 300, false), nullptr);
    s32 flown = 0;
    for (const Goap::Action& a : domain.mActions)
    {
        const DomainStep& s = domain.mSteps[a.mTag];
        // (from a stand on the Slig's own screen, 0..374: none)
        flown += s.mKind == StepKind::eFartBomb && s.mEntity == 3500 && s.mOther == 0xFFFFFFFFu && g.Nodes()[s.mEdge].mX < 375 ? 1 : 0;
    }
    EXPECT_EQ(flown, 0) << domain.Text();
}

// The speed out of Abe's hand is the game's own table (kThrowVelocities, which both games' Abe read), by the game's throw direction of each kind of throw (up 1,
// back 0, forward 2, down 3, crouched 4); the second frame of a flight is the first and one step on, pulled down by the game's gravity of that game's thrown thing.
TEST(BotThrowArc, TheSpeedsOutOfTheHandAreTheGamesOwnForEveryKind)
{
    const s32 direction[] = {1, 0, 2, 3, 4};
    for (const bool ae : {true, false})
    {
        for (s32 kind = 0; kind < 5; kind++)
        {
            NavInput in;
            const ThrowArc::Flight right = ThrowArc::Throw(in, 100, 460, false, false, static_cast<ThrowSpot::Kind>(kind));
            const ThrowArc::Flight left = ThrowArc::Throw(in, 100, 460, false, true, static_cast<ThrowSpot::Kind>(kind));
            ASSERT_GE(right.mPoints.size(), 2u) << kind;
            ASSERT_GE(left.mPoints.size(), 2u) << kind;
            const ThrowVelocity& game = kThrowVelocities[direction[kind]];
            EXPECT_EQ(right.mPoints[1].mX - right.mPoints[0].mX, game.mX) << "ae " << ae << " kind " << kind;
            EXPECT_EQ(left.mPoints[0].mX - left.mPoints[1].mX, game.mX) << "ae " << ae << " kind " << kind;
            // (the pull down of a rock in AE is 1.01 a frame, whole pixels: the same one more)
            EXPECT_EQ(right.mPoints[1].mY - right.mPoints[0].mY, game.mY + kThrowableGravity) << "ae " << ae << " kind " << kind;
        }
    }
}

// A grenade counts down from the game's own number, from the first press of throw
TEST(BotThrowArc, AGrenadesFuseIsTheGamesCountdownLessTheTimeItIsHeld)
{
    EXPECT_EQ(ThrowArc::kFuse + ThrowArc::kThrowBeginToRelease, ::Grenade::kExplodeCountdown);
}
