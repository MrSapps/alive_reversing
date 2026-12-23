#include "../BotTestsShared.hpp"
#include "../../Bot/Actions/ActionTask.hpp"
#include "../../Bot/Facts/Throws.hpp"

static NavInput MinesFiveInput()
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 375;
    in.mCamH = 260;
    in.mLines.push_back(Line(2200, 620, 2330, 620, 0));
    in.mLines.push_back(Line(2100, 720, 3200, 720, 0));
    NavFeature hoist = Feature(FeatureKind::eHoist, 2300, 620, 2324, 715);
    hoist.mDir = 2;
    in.mFeatures.push_back(hoist);
    return in;
}

// AO, saving them: a Slig is not taken over to shoot another of its floor with a Mudokon between them: the gunfire takes it (the
// Rupture Farms return's path 16, Slig#10002 asleep at 3412,1276 taken over to shoot Slig#10016 at 3587, #10005 at 3462 shot)
static bool ShootsAcross(bool mud, bool anyTakeOver = false)
{
    NavInput in = AoInput();
    in.mSaves = true;
    in.mLines.push_back(Line(3312, 1276, 3687, 1276, 0));
    in.mLines.push_back(Line(3312, 1174, 3462, 1174, 0));
    NavGraph g;
    g.Build(in);
    World world;
    Entity a = MakeEntity(EntityKind::eSlig, 10002, 3400, 1236, 3424, 1276);
    a.mState = 1;
    world.mEntities.push_back(a);
    Entity b = MakeEntity(EntityKind::eSlig, 10016, 3575, 1236, 3599, 1276);
    b.mState = 1;
    b.mInputs[3] = 60;
    world.mEntities.push_back(b);
    if (mud)
    {
        world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 10005, 3450, 1236, 3474, 1276));
    }
    const Domain d = Domain::Build(g, world, g.NodeAt(3362, 1174, false), nullptr, false, true);
    for (const Goap::Action& act : d.mActions)
    {
        const DomainStep& step = d.mSteps[act.mTag];
        if (step.mKind == StepKind::eBurstSlig && step.mEntity == 10002 && (step.mTarget == 10016 + 1 || anyTakeOver))
        {
            return true;
        }
    }
    return false;
}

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

// AE, the Mines' path 1: the Slig a raid came for, seen alive, that walks out of the raider's reach is away, not gone (ClearSligTask::AwayCheck).
// The raider stands at the end of its stretch nearest it, facing its way, until it is back, for kAwayBudget frames. The target's place and
// the stretch are the real ones: Slig#33009 at 3139..3053,1399, the raider on 3123..3563,1361 (half scale).
static SligAt AwayRaider(s32 x, bool facingLeft)
{
    SligAt me;
    me.mX = x;
    me.mY = 1361;
    me.mHalf = true;
    me.mFacingLeft = facingLeft;
    return me;
}

static SligAt AwayTargetAt(s32 x)
{
    SligAt s;
    s.mX = x;
    s.mY = 1399;
    return s;
}

// AE, Barracks' first path: hung from the ledge of 2087,1739 under the Slig at 2137 that waits for a noise (Brain_33_Paused: no timer, it never
// turns by itself), he waited 3,000 frames for it to turn its back and came up blind. It is never waited for: with its back to him the
// answer is the other Sligs' part, facing him the hang fails at once.
static SligAt NoiseGuardAt(s32 x, bool facingLeft)
{
    SligAt slig = GuardAt(x, 200, facingLeft, 0);
    slig.mWaitsForNoise = true;
    return slig;
}

// Section 16: a beam hold never splits a button act that has begun. Held back in the last frames of a timed Wait and let go 26 frames later,
// the Pilot played the owed frame: a second slap, in the beam, on a UXB the first had turned off
static void BeamOnAbe(::Bot::Bot& bot)
{
    World& world = BotTestAccess::TheWorld(bot);
    BeamAt beam;
    beam.mX1 = 2850;
    beam.mX2 = 2864;
    beam.mY1 = 660;
    beam.mY2 = 722;
    beam.mMinX = 2823;
    beam.mMaxX = 2925;
    beam.mVel256 = 512;
    world.mBeams.push_back(beam);
}

// The AE slap is a Press, as AO's: held till it begins, never a timed hold with a tail
// Section 16.3: the slap and the stand-up are motions the beam sees: crouched he waits for it to be away for their length
static void DisarmAt2887(::Bot::Bot& bot, bool off)
{
    NavInput in = MinesFiveInput();
    in.mLines.push_back(Line(2100, 720, 3400, 720, 0));
    BotTestAccess::Set(bot, in, true, 2862, 719);
    BotTestAccess::Crouch(bot, true);
    BotTestAccess::FaceLeft(bot, false);
    UxbAt uxb;
    uxb.mX = 2887;
    uxb.mY = 719;
    uxb.mOff = off;
    BotTestAccess::TheWorld(bot).mUxbs.push_back(uxb);
}

static void BeamAtX(::Bot::Bot& bot, s32 x1)
{
    BeamAt beam;
    beam.mX1 = x1;
    beam.mX2 = x1 + 14;
    beam.mY1 = 660;
    beam.mY2 = 722;
    beam.mMinX = 2823;
    beam.mMaxX = 2925;
    beam.mVel256 = 512;
    BotTestAccess::TheWorld(bot).mBeams.push_back(beam);
}

// The Scrabanian Temple's path 1, Secret Area A: UXB#7005 at 1340 at the end of Slig#7000's beat of 1389..1539, with the shadow of
// 1364..1440 beside it (hidden cells 1389 and 1414). The slap from 1364 is done from the shadow at 1389 only in the frames the Slig's
// back is turned for the whole job: out, crouched, the slap, up and back (BeatWayTask::SlapPoses, Unshot).
static NavInput UxbBeatFloor()
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(1264, 319, 1639, 319, 0));
    NavFeature zone = Feature(FeatureKind::eInvisibleZone, 1364, 200, 1440, 319);
    in.mFeatures.push_back(zone);
    return in;
}

static SligAt UxbBeatSlig(s32 x, bool left, s32 motion, s32 pause)
{
    SligAt s = GuardAt(x, 319, left, motion);
    s.mBeatMin = 1389;
    s.mBeatMax = 1539;
    s.mPauseLeft = pause;
    s.mPauseRight = pause;
    return s;
}

static World KennelsAt279And622()
{
    World world;
    world.mSlogSpawners.push_back({279, 319, 51, 10});
    world.mSlogSpawners.push_back({622, 319, 52, 10});
    world.mSlogSpawnAt.push_back({279, 0, 0});
    world.mSlogSpawnAt.push_back({622, 1, 0});
    world.mSlogSpawnersSpent = {false, false};
    return world;
}

TEST(BotAoSligHang, AJumpOntoAnAwakeSligsFloorIsDearWhereAHopCatchesItsLedge)
{
    NavGraph g;
    g.Build(AoSligPit());
    const s32 far = g.NodeAt(2388, 800, false);
    const s32 near = g.NodeAt(2413, 800, false);
    const s32 ledge = g.NodeAt(2513, 800, false);
    ASSERT_GE(far, 0);
    ASSERT_GE(near, 0);
    ASSERT_GE(ledge, 0);
    const NavEdge* hop = FindEdge(g, near, ledge, EdgeKind::eHop);
    ASSERT_NE(hop, nullptr);
    EXPECT_TRUE(GoToTask::CatchesLedge(g, *hop));
    const NavEdge* jump = FindEdge(g, far, ledge, EdgeKind::eRunJump);
    ASSERT_NE(jump, nullptr);
    EXPECT_FALSE(GoToTask::CatchesLedge(g, *jump));
    World world;
    // No Slig: the jump is as good as any
    EXPECT_FALSE(GoToTask::LandsBySligWithCatch(g, world, *jump));
    // One awake on that floor, facing the landing: not the jump
    world.mSligs.push_back(GuardAt(2700, 800, true, 0));
    EXPECT_TRUE(GoToTask::LandsBySligWithCatch(g, world, *jump));
    EXPECT_FALSE(GoToTask::LandsBySligWithCatch(g, world, *hop));
    // Walking away from it: the jump (it is off the screen before he would be up from the hang)
    world.mSligs[0].mFacingLeft = false;
    EXPECT_FALSE(GoToTask::LandsBySligWithCatch(g, world, *jump));
    // Asleep and out of reach of the landing's noise, or on another screen: the jump
    world.mSligs[0].mAsleep = true;
    world.mSligs[0].mWake = 150;
    EXPECT_FALSE(GoToTask::LandsBySligWithCatch(g, world, *jump));
    world.mSligs[0].mX = 2538;
    EXPECT_TRUE(GoToTask::LandsBySligWithCatch(g, world, *jump));
    // On another floor of that screen: the jump
    world.mSligs[0].mAsleep = false;
    world.mSligs[0].mFacingLeft = true;
    world.mSligs[0].mY = 600;
    EXPECT_FALSE(GoToTask::LandsBySligWithCatch(g, world, *jump));
}

TEST(BotAoSligHang, HungFromACaughtLedgeHeWaitsWhileASligIsAwakeOnThatFloorsScreen)
{
    NavGraph g;
    g.Build(AoSligPit());
    const s32 ledge = g.NodeAt(2513, 800, false);
    ASSERT_GE(ledge, 0);
    World world;
    const SligAt* why = nullptr;
    EXPECT_FALSE(GoToTask::SligOnLedgeScreen(g, world, ledge, &why));
    // Awake on that screen, at the far end and walking away: still there (it turns and comes back in sight of the top)
    world.mSligs.push_back(GuardAt(2700, 800, false, 2));
    EXPECT_TRUE(GoToTask::SligOnLedgeScreen(g, world, ledge, &why));
    ASSERT_NE(why, nullptr);
    EXPECT_EQ(why->mX, 2700);
    // Gone off the screen, asleep, or on another floor: up
    world.mSligs[0].mX = 3315;
    EXPECT_FALSE(GoToTask::SligOnLedgeScreen(g, world, ledge, &why));
    world.mSligs[0].mX = 2700;
    world.mSligs[0].mAsleep = true;
    EXPECT_FALSE(GoToTask::SligOnLedgeScreen(g, world, ledge, &why));
    world.mSligs[0].mAsleep = false;
    world.mSligs[0].mY = 600;
    EXPECT_FALSE(GoToTask::SligOnLedgeScreen(g, world, ledge, &why));
}

// AO, saving them: hung after a hop or a running jump he waits for the pull up's window (no Slig of that floor on its screen for the climb),
// but not on a way he runs as chased: the Slig the lever makes comes to him and is chanted at (RuptureFarms return's path 7: held at 465 for
// it, it went by, "Slig#9008 was never his", and the Mudokon after it were lost)
TEST(BotAoSligHang, HungAsChasedHeIsNotHeldForThePullUpWindow)
{
    NavGraph g;
    g.Build(AoSligPit());
    const s32 ledge = g.NodeAt(2513, 800, false);
    ASSERT_GE(ledge, 0);
    s32 jump = -1;
    for (std::size_t k = 0; k < g.Edges().size(); k++)
    {
        if (g.Edges()[k].mTo == ledge && (g.Edges()[k].mKind == EdgeKind::eHop || g.Edges()[k].mKind == EdgeKind::eRunJump))
        {
            jump = static_cast<s32>(k);
        }
    }
    ASSERT_GE(jump, 0);
    World world;
    world.mSligs.push_back(GuardAt(2700, 800, false, 2));
    world.mSligs[0].mSeen = true;
    ASSERT_FALSE(BeatWayTask::PullUpWindowOpen(g, world, ledge));
    EXPECT_TRUE(GoToTask::HangsForPullUpWindow(g, world, ledge, jump, false));
    EXPECT_FALSE(GoToTask::HangsForPullUpWindow(g, world, ledge, jump, true));
    EXPECT_FALSE(GoToTask::HangsForPullUpWindow(g, world, ledge, -1, false));
}

// AO: hung from a ledge caught across a gap with a Slig awake on that floor's screen, he stays hung on an ordinary way, but not on one
// he runs as chased: the Slig a lever makes that he runs ahead of, to a ledge to chant at it from as it comes (RuptureFarms return's
// path 7: hung for it at 465, he let it walk off his screen, "Slig#9008 was never his")
TEST(BotAoSligHang, HungAsChasedHeComesUpAtOnceForASligOnThatFloorsScreen)
{
    NavGraph g;
    g.Build(AoSligPit());
    const s32 ledge = g.NodeAt(2513, 800, false);
    ASSERT_GE(ledge, 0);
    s32 catchEdge = -1;
    for (std::size_t k = 0; k < g.Edges().size(); k++)
    {
        if (g.Edges()[k].mTo == ledge && GoToTask::CatchesLedge(g, g.Edges()[k]))
        {
            catchEdge = static_cast<s32>(k);
        }
    }
    ASSERT_GE(catchEdge, 0);
    World world;
    world.mSligs.push_back(GuardAt(2700, 800, false, 2));
    const SligAt* why = nullptr;
    EXPECT_TRUE(GoToTask::HangsForLedgeSlig(g, world, ledge, catchEdge, false, &why));
    EXPECT_FALSE(GoToTask::HangsForLedgeSlig(g, world, ledge, catchEdge, true, &why));
    // (and not after an edge that catches no ledge)
    EXPECT_FALSE(GoToTask::HangsForLedgeSlig(g, world, ledge, -1, false, &why));
}

TEST(BotSligs, AoInOverTheEdgeInFrontOfASligToADoorInsideItsWaitIsAWay)
{
    EXPECT_TRUE(HasRunPastDoor(BuildRunPastDoor(60, 4674)));
    // (its wait too short for the stop and the way in)
    EXPECT_FALSE(HasRunPastDoor(BuildRunPastDoor(30, 4674)));
    // (the door too far in along its floor)
    EXPECT_FALSE(HasRunPastDoor(BuildRunPastDoor(60, 4424)));
}

// AO: the run to a door gone into is let go of from far enough on to be walking at it: held until the door, a run slides
// on up to 50 px before its step ends and then 9 px, and the floor of RuptureFarms' path 15 ends 42 px past the door (4686,
// the edge at 4644): he ran off it and fell to his death six times.
TEST(BotSligs, TheRunToADoorIsLetGoOfEarlyEnoughNotToRunPastIt)
{
    EXPECT_FALSE(Domain::EasesRunForDoor(Domain::kDoorEaseDistance + 1));
    EXPECT_TRUE(Domain::EasesRunForDoor(Domain::kDoorEaseDistance));
    EXPECT_TRUE(Domain::EasesRunForDoor(0));
    // (and its latest step's end still leaves him past the door, short of the floor's end, from the first cell of its way in)
    EXPECT_GE(Domain::kDoorEaseDistance - 50 - 9, -0);
    EXPECT_LT(Domain::kDoorEaseDistance, 6 * 12);
}

// AO, saving them: the rescue past Slig that can be killed is planned with the kill, over a trip for a second grenade
// (RuptureFarms' path 15, Secret A: 8979 for it), not with the plain rescue that the Slig shoots him at.
TEST(BotSligs, ThePlainRescueByAKillableSligCostsMoreThanATripForTheKill)
{
    EXPECT_GT(Domain::kPlainRescueSurcharge, 8979);
}

// AO, saving them: a Slig on a ledge, with its screen's other Slig awake on the floor under the ledge: taken over from that floor
// with the floor's Slig dead first, and walked down to shoot Sligs asleep further down (the Rupture Farms return's path 16,
// Slig#9018 on the ledge of 695 over Slig#9010's floor of 797: "Now you can chant to take over the Slig up top. Have him drop
// down then drop down again until he is on the floor with two other Sligs"). It was refused as the second of a pair.
TEST(BotAoSligs, ASligOnALedgeIsTakenOverFromTheFloorBelowWithThatFloorsSligDeadFirst)
{
    NavInput in = AoInput();
    in.mSaves = true;
    in.mFallForgive = 240;
    in.mLines.push_back(Line(3312, 795, 3562, 795, 0));
    in.mLines.push_back(Line(3537, 695, 3687, 695, 0));
    in.mLines.push_back(Line(3312, 1276, 3687, 1276, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 3525, 701, 3549, 808));
    in.mFeatures.back().mDir = 1;
    NavGraph g;
    g.Build(in);
    World world;
    Entity ledge = MakeEntity(EntityKind::eSlig, 9018, 3600, 655, 3624, 695);
    ledge.mBeatMin = 3547;
    ledge.mBeatMax = 3675;
    world.mEntities.push_back(ledge);
    Entity floor = MakeEntity(EntityKind::eSlig, 9010, 3438, 755, 3462, 795);
    floor.mBeatMin = 3351;
    floor.mBeatMax = 3549;
    world.mEntities.push_back(floor);
    const Domain d = Domain::Build(g, world, g.NodeAt(3337, 795, false), nullptr, false, true);
    bool taken = false;
    for (const Goap::Action& a : d.mActions)
    {
        const DomainStep& step = d.mSteps[a.mTag];
        if (step.mKind == StepKind::eBurstSlig && step.mEntity == 9018)
        {
            taken = true;
            EXPECT_NE(std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Mud(9010), 2}), a.mPre.end()) << a.mName;
            EXPECT_NE(g.Nodes()[step.mEdge].mY, 695) << a.mName;
        }
    }
    EXPECT_TRUE(taken) << ActionNames(d);
}

TEST(BotAoSligs, ASligIsNotTakenOverWithAnotherOfItsFloorAndAMudokonBetween)
{
    // (between where they stand, not their beats)
    World world;
    Entity a = MakeEntity(EntityKind::eSlig, 10002, 3400, 1236, 3424, 1276);
    Entity b = MakeEntity(EntityKind::eSlig, 10016, 3575, 1236, 3599, 1276);
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 10005, 3450, 1236, 3474, 1276));
    EXPECT_TRUE(Domain::AoMudBetween(world, a, b));
    world.mEntities.back() = MakeEntity(EntityKind::eMudokon, 10006, 3375, 1236, 3399, 1276);
    EXPECT_FALSE(Domain::AoMudBetween(world, a, b));
    // (and none of it is built across one: neither the shot nor the take-over to burst it, as the chant wakes the other)
    EXPECT_FALSE(ShootsAcross(true));
    EXPECT_FALSE(ShootsAcross(true, true));
}

// AO: up a hoist onto a floor where a Slig awake faces where he comes up: it shoots him as he stands (the Rupture Farms return's
// path 16, up from 3562,1174 onto 3562,795 with Slig#9010 at 3462 facing it). Its back turned, or in a shadow, he goes.
TEST(BotAoSligs, AHoistUpFromAnotherScreenInFrontOfASligTheMapHasFaceItNeedsItDead)
{
    // (as there: the floor of 795 on the screen of 480..960, the one of 1174 on the screen under it, the hoist at its top over
    // the gap between the screens)
    NavInput in = AoInput();
    in.mSaves = true;
    in.mLines.push_back(Line(3312, 795, 3562, 795, 0));
    in.mLines.push_back(Line(3562, 1174, 3687, 1174, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 3549, 1073, 3575, 1180));
    in.mFeatures.back().mDir = 0;
    NavGraph g;
    g.Build(in);
    const s32 below = g.NodeAt(3562, 1174, false);
    const s32 above = g.NodeAt(3562, 795, false);
    ASSERT_GE(below, 0);
    ASSERT_GE(above, 0);
    const NavEdge* up = nullptr;
    for (const NavEdge& e : g.Edges())
    {
        up = e.mFrom == below && e.mTo == above && e.mKind == EdgeKind::eHoistUp ? &e : up;
    }
    ASSERT_NE(up, nullptr) << g.Text();
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 9010, 3450, 755, 3474, 795));
    std::vector<u32> ids;
    EXPECT_TRUE(Domain::HoistsUpBySlig(g, world, *up, &ids));
    ASSERT_EQ(ids.size(), 1u);
    EXPECT_EQ(ids[0], 9010u);
    const Domain d = Domain::Build(g, world, below, nullptr, false, true);
    bool plain = false;
    for (const Goap::Action& a : d.mActions)
    {
        if (d.mSteps[a.mTag].mKind == StepKind::eCross && d.mSteps[a.mTag].mEdge == static_cast<s32>(up - g.Edges().data()))
        {
            plain = plain || (std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Mud(9010), 2}) == a.mPre.end() &&
                              std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::kInvisNow, 1}) == a.mPre.end());
        }
    }
    EXPECT_FALSE(plain);
    // (its back to him, or asleep, he goes)
    world.mEntities[0].mOp = 1;
    EXPECT_FALSE(Domain::HoistsUpBySlig(g, world, *up));
    world.mEntities[0].mOp = 0;
    world.mEntities[0].mState = 1;
    EXPECT_FALSE(Domain::HoistsUpBySlig(g, world, *up));
}

// AO, saving them: a running jump whose run-up goes over the beat of a Slig awake on its floor and screen, out of the shadows, is
// only with that Slig dead. RuptureFarms' return path 7: "Cross runjump 3312,1275->4336,1274" over the mines, run along the beat of
// Slig#6008 (3451..3551) with nothing in its needs, shot at 3575 three times on every seed, then given up; the grenade at it from the
// screen before was in the domain all along.
TEST(BotAoSligs, ARunJumpWhoseRunUpCrossesAnAwakeSligsBeatNeedsItDead)
{
    const auto jumpNeeds = [](const Domain& d, bool* found)
    {
        bool needs = false;
        *found = false;
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.rfind("Cross runjump 33", 0) == 0 && a.mName.find("->43") != std::string::npos)
            {
                *found = true;
                needs = needs || Wants(a, Key::Mud(6008), 2);
            }
        }
        return needs;
    };
    bool found = false;
    EXPECT_TRUE(jumpNeeds(AoBeatFloorDomain(true, false), &found));
    EXPECT_TRUE(found);
    // (no Slig, or one asleep: as it was)
    EXPECT_FALSE(jumpNeeds(AoBeatFloorDomain(false, false), &found));
    EXPECT_TRUE(found);
    EXPECT_FALSE(jumpNeeds(AoBeatFloorDomain(true, true), &found));
    EXPECT_TRUE(found);
    // (a shadow over all of the beat the run goes by: not seen there)
    EXPECT_FALSE(jumpNeeds(AoBeatFloorDomain(true, false, 3400, 3610), &found));
    EXPECT_TRUE(found);
    // (one of a pair on that floor and screen, walked by dearly as they are: RuptureFarms' return path 9, the pair of 315..565,796)
    EXPECT_FALSE(jumpNeeds(AoBeatFloorDomain(true, false, 0, 0, nullptr, true), &found));
    EXPECT_TRUE(found);
}

// AO, saving them: a mine thrown at from a cell of the beat of a Slig awake on that floor and screen, out of the shadows, is
// thrown at with that Slig dead. RuptureFarms' return path 7: "Blow up Mine#6005 from 3512,1275" needed the region only and was
// planned before the grenade at Slig#6008; he was shot at 3550 three times on every seed. One from a shadow needs nothing more.
TEST(BotAoSligs, AMinesThrowSpotOnAnAwakeSligsBeatNeedsItDead)
{
    const auto spots = [](bool slig, s32 shadeX1, s32 shadeX2, s32* dead, s32* plainOnBeat, s32* hiddenDead)
    {
        NavGraph g;
        const Domain d = AoBeatFloorDomain(slig, false, shadeX1, shadeX2, &g);
        *dead = 0;
        *plainOnBeat = 0;
        *hiddenDead = 0;
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.rfind("Blow up Mine#", 0) != 0)
            {
                continue;
            }
            const NavNode& at = g.Nodes()[d.mSteps[a.mTag].mEdge];
            const bool needs = Wants(a, Key::Mud(6008), 2);
            *dead += needs ? 1 : 0;
            *plainOnBeat += !needs && !at.mHidden && at.mY == 1275 && at.mX >= 3451 && at.mX <= 3551 ? 1 : 0;
            *hiddenDead += needs && at.mHidden ? 1 : 0;
        }
    };
    s32 dead = 0;
    s32 plain = 0;
    s32 hidden = 0;
    spots(true, 0, 0, &dead, &plain, &hidden);
    EXPECT_GT(dead, 0);
    EXPECT_EQ(plain, 0);
    // (no Slig: none)
    spots(false, 0, 0, &dead, &plain, &hidden);
    EXPECT_EQ(dead, 0);
    // (in a shadow: nothing more)
    spots(true, 3400, 3610, &dead, &plain, &hidden);
    EXPECT_EQ(hidden, 0);
}

// RFR9: a Slog to set on another Slig is about while one lives near the Slig he is in, awake or asleep; with none, the one it was
// to set is dead and the Slig goes for the other itself
TEST(BotAoSligs, ASlogToSetIsAboutOnlyWhileOneLivesNearTheSlig)
{
    World world;
    SligAt me;
    me.mX = 1589;
    me.mY = 774;
    EXPECT_FALSE(::Bot::ClearSligTask::SlogAbout(world, me));
    SlogAt slog;
    slog.mX = 2602;
    slog.mY = 755;
    slog.mAsleep = true;
    world.mSlogs.push_back(slog);
    EXPECT_TRUE(::Bot::ClearSligTask::SlogAbout(world, me));
    world.mSlogs[0].mAsleep = false;
    world.mSlogs[0].mX = 1661;
    EXPECT_TRUE(::Bot::ClearSligTask::SlogAbout(world, me));
    // (far off along the level, or on another floor far above: not about)
    world.mSlogs[0].mX = 3200;
    EXPECT_FALSE(::Bot::ClearSligTask::SlogAbout(world, me));
    world.mSlogs[0].mX = 1661;
    world.mSlogs[0].mY = 314;
    EXPECT_FALSE(::Bot::ClearSligTask::SlogAbout(world, me));
    // (a half-scale one for a full-size Slig: not about)
    world.mSlogs[0].mY = 774;
    world.mSlogs[0].mHalf = true;
    EXPECT_FALSE(::Bot::ClearSligTask::SlogAbout(world, me));
    EXPECT_GE(::Bot::ClearSligTask::kNoSlogFrames, 30);
}

// SY1: a place to chant at a Slig from is not one on the level of another Slig awake on that screen: that one shoots him as he
// chants (the Stock Yards' path 1, 5722,1276 under the Slig of 1174, in the sight of the one of 1276 across the pit)
TEST(BotAoSligs, AChantSpotOnTheLevelOfAnotherAwakeSligOfThatScreenIsSeen)
{
    NavGraph g;
    g.Build(AoSligPit());
    const s32 at = g.NodeAt(2513, 800, false);
    ASSERT_GE(at, 0);
    std::vector<SligAt> sligs;
    EXPECT_FALSE(GoToTask::ChantSeenBy(g, sligs, g.Nodes()[at]));
    sligs.push_back(GuardAt(2400, 800, true, 0));
    EXPECT_TRUE(GoToTask::ChantSeenBy(g, sligs, g.Nodes()[at]));
    // (asleep, on another level, or on another screen: not)
    sligs[0].mAsleep = true;
    EXPECT_FALSE(GoToTask::ChantSeenBy(g, sligs, g.Nodes()[at]));
    sligs[0].mAsleep = false;
    sligs[0].mY = 700;
    EXPECT_FALSE(GoToTask::ChantSeenBy(g, sligs, g.Nodes()[at]));
    sligs[0].mY = 800;
    sligs[0].mX = 3200;
    EXPECT_FALSE(GoToTask::ChantSeenBy(g, sligs, g.Nodes()[at]));
}

// AO: a Slig taken over walks on over a trap door that is shut; it is not sent down through it (Domain::SligWays). The Rupture
// Farms return's path 15: the Slig at 7555,315 sent down through the shut trap door of 7619..7643 to the lever under it.
TEST(BotSligs, DISABLED_ATakenOverSligsWayDoesNotFallThroughAShutTrapDoor)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(3312, 314, 3512, 314, 0));
    in.mLines.push_back(Line(3562, 314, 3687, 314, 0));
    in.mLines.push_back(Line(3462, 695, 3687, 695, 0));
    NavFeature trap = Feature(FeatureKind::eTrapDoor, 3525, 314, 3549, 334);
    trap.mSwitch = 161;
    trap.mStartClosed = true;
    trap.mB = 20;
    in.mFeatures.push_back(trap);
    NavGraph g;
    g.Build(in);
    s32 down = -1;
    for (const NavEdge& e : g.Edges())
    {
        down = down < 0 && e.mKind == EdgeKind::eFall && e.mFeature >= 0 && in.mFeatures[static_cast<std::size_t>(e.mFeature)].mKind == FeatureKind::eTrapDoor ? static_cast<s32>(&e - g.Edges().data()) : down;
    }
    ASSERT_GE(down, 0);
    s32 sw = 0;
    s32 open = 0;
    ASSERT_TRUE(g.Condition(g.Edges()[down], &sw, &open));
    World world;
    world.mSwitches[sw] = open == 0 ? 1 : 0;
    EXPECT_LT(Domain::SligWays(g, world, false)(g.Edges()[down]), 0);
    EXPECT_LT(Domain::SligWays(g, world, true)(g.Edges()[down]), 0);
    // open: down through it, as before
    world.mSwitches[sw] = open;
    EXPECT_GE(Domain::SligWays(g, world, false)(g.Edges()[down]), 0);
    // AE: as before
    NavGraph ae;
    ae.Build(in);
    s32 downAe = -1;
    for (const NavEdge& e : ae.Edges())
    {
        downAe = downAe < 0 && e.mKind == EdgeKind::eFall && e.mFeature >= 0 && in.mFeatures[static_cast<std::size_t>(e.mFeature)].mKind == FeatureKind::eTrapDoor ? static_cast<s32>(&e - ae.Edges().data()) : downAe;
    }
    ASSERT_GE(downAe, 0);
    world.mSwitches[sw] = open == 0 ? 1 : 0;
    EXPECT_GE(Domain::SligWays(ae, world, false)(ae.Edges()[downAe]), 0);
}

// AO save_all: a Slig that comes after him, on a ledge it walks off the end of onto a floor it can't come back up from, is
// not taken over from a floor it comes down on (the chant brings it down onto it long before it takes), but from the end of
// its ledge, floors swapped with it first: one action, the swap and the take-over. The Rupture Farms return's path 15: "Take
// over Slig#11006 from 4386,795", dead 66 frames into the chant each time.
TEST(BotSligs, AChasersTakeOverIsNotFromAFloorItDropsTo)
{
    struct Seen final
    {
        s32 mFromBelow = 0;
        s32 mFromLedge = 0;
        s32 mSwapFirst = 0;
        bool mDead = false;
        std::string mAll;
    };
    const auto build = [](bool chases, bool down)
    {
        const NavInput in = SwapLedge();
        NavGraph g;
        g.Build(in);
        World world;
        world.mEntities.push_back(SwapLedgeSlig(chases));
        if (down)
        {
            world.mEntities.back().mLive = true;
            world.mEntities.back().mLiveX = 4511;
            world.mEntities.back().mLiveY = 795;
            world.mSligs.push_back(SwapSligAt(4511, 795));
        }
        const s32 abe = g.NodeAt(down ? 4586 : 4386, down ? 694 : 795, false);
        EXPECT_GE(abe, 0);
        const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
        Seen seen;
        seen.mDead = d.mStart.Get(Key::Mud(11006)) == 2;
        for (const Goap::Action& a : d.mActions)
        {
            seen.mAll += a.mName + "; ";
            const DomainStep& step = d.mSteps[static_cast<std::size_t>(a.mTag)];
            if (step.mKind != StepKind::eBurstSlig || step.mEntity != 11006)
            {
                continue;
            }
            const NavNode& at = g.Nodes()[static_cast<std::size_t>(step.mEdge)];
            if (at.mY == 795)
            {
                seen.mFromBelow++;
                EXPECT_EQ(step.mSwap, 0) << a.mName;
            }
            else if (at.mY == 694)
            {
                seen.mFromLedge++;
                EXPECT_EQ(at.mX, 4586) << a.mName;
                seen.mSwapFirst += step.mSwap != 0 ? 1 : 0;
                // (the swap's jump is one at the hoist under that cell)
                if (step.mSwap != 0)
                {
                    const NavEdge& jump = g.Edges()[static_cast<std::size_t>(step.mSwap - 1)];
                    EXPECT_EQ(jump.mKind, EdgeKind::eRunJump);
                    EXPECT_EQ(jump.mTo, step.mEdge);
                }
            }
        }
        return seen;
    };
    // (it comes after him: only from its ledge's end, floors swapped first)
    const Seen chaser = build(true, false);
    EXPECT_EQ(chaser.mFromBelow, 0) << chaser.mAll;
    EXPECT_GT(chaser.mFromLedge, 0) << chaser.mAll;
    EXPECT_EQ(chaser.mFromLedge, chaser.mSwapFirst);
    // (one that doesn't: from below, as ever, and nothing to swap)
    const Seen stays = build(false, false);
    EXPECT_GT(stays.mFromBelow, 0);
    EXPECT_EQ(stays.mFromLedge, 0);
    // (seen down on the floor under its ledge: alive, not one let down a trap door, and taken over from the ledge)
    const Seen swapped = build(true, true);
    EXPECT_FALSE(swapped.mDead);
    EXPECT_EQ(swapped.mFromBelow, 0) << swapped.mAll;
    EXPECT_GT(swapped.mFromLedge, 0) << swapped.mAll;
}

// ... where floors are swapped: the last cell of its ledge, the floor it comes down on two cells out from it, and a running
// jump that catches the hoist under that end with a run before its take-off
TEST(BotSligs, TheSwapSpotOfAChaserOnALedgeIsItsEndOverAHoist)
{
    const NavInput in = SwapLedge();
    NavGraph g;
    g.Build(in);
    World world;
    world.mEntities.push_back(SwapLedgeSlig(true));
    Domain::SwapSpot spot;
    ASSERT_TRUE(Domain::SwapSpotOf(g, world, world.mEntities[0], spot));
    EXPECT_EQ(g.Nodes()[static_cast<std::size_t>(spot.mTop)].mX, 4586);
    EXPECT_EQ(g.Nodes()[static_cast<std::size_t>(spot.mTop)].mY, 694);
    EXPECT_EQ(g.Nodes()[static_cast<std::size_t>(spot.mLand)].mX, 4536);
    EXPECT_EQ(g.Nodes()[static_cast<std::size_t>(spot.mLand)].mY, 795);
    const NavEdge& jump = g.Edges()[static_cast<std::size_t>(spot.mEdge)];
    EXPECT_EQ(jump.mKind, EdgeKind::eRunJump);
    EXPECT_FALSE(jump.mLeft);
    EXPECT_TRUE(jump.mX == 4511 || jump.mX == 4536) << jump.mX;
    EXPECT_GE(jump.mX - g.Nodes()[static_cast<std::size_t>(jump.mFrom)].mX, 25);
    // (both floors it can come down on: under either end, cells there or not)
    EXPECT_EQ(spot.mDrops.size(), 2u);
    // (and what is done from either waits on it: it comes down there after him; not from its ledge, nor once it is seen down)
    EXPECT_EQ(Domain::ChasersOver(g, world, g.NodeAt(4511, 795, false)), std::vector<u32>{11006});
    EXPECT_EQ(Domain::ChasersOver(g, world, g.NodeAt(4636, 795, false)), std::vector<u32>{11006});
    EXPECT_TRUE(Domain::ChasersOver(g, world, g.NodeAt(4636, 694, false)).empty());
    world.mSligs.push_back(SwapSligAt(4511, 795));
    EXPECT_TRUE(Domain::ChasersOver(g, world, g.NodeAt(4511, 795, false)).empty());
    world.mSligs.clear();
    // (asleep, or with a beat to walk, or not one that comes after him: none)
    world.mEntities[0].mState = 1;
    EXPECT_FALSE(Domain::SwapSpotOf(g, world, world.mEntities[0], spot));
    world.mEntities[0].mState = 0;
    world.mEntities[0].mBeatMin = 4600;
    world.mEntities[0].mBeatMax = 4800;
    EXPECT_FALSE(Domain::SwapSpotOf(g, world, world.mEntities[0], spot));
    // (no hoist under the ledge's end to hang from: none)
    world.mEntities[0].mBeatMin = 0;
    world.mEntities[0].mBeatMax = 0;
    NavInput bare = SwapLedge();
    bare.mFeatures.clear();
    NavGraph noHoist;
    noHoist.Build(bare);
    EXPECT_FALSE(Domain::SwapSpotOf(noHoist, world, world.mEntities[0], spot));
}

// The swap itself: hung under the ledge's end he stays hung while the Slig is seen up on its ledge, is up the moment it is
// seen lower than the ledge, and is done stood on the ledge with it down; up there with it still on the ledge is a failure
TEST(BotSligs, HungUnderAChasersLedgeHeComesUpOnceItHasWalkedOffIt)
{
    const NavInput in = SwapLedge();
    const auto task = [&in](::Bot::Bot& bot, s32& edge)
    {
        BotTestAccess::Set(bot, in, true, 4586, 694);
        World& world = BotTestAccess::TheWorld(bot);
        world.mEntities.push_back(SwapLedgeSlig(true));
        world.mSligs.push_back(SwapSligAt(4661, 694));
        Domain::SwapSpot spot;
        EXPECT_TRUE(Domain::SwapSpotOf(bot.Nav(), world, world.mEntities[0], spot));
        edge = spot.mEdge;
    };
    {
        ::Bot::Bot bot;
        s32 edge = -1;
        task(bot, edge);
        World& world = BotTestAccess::TheWorld(bot);
        SwapFloorsTask swap(11006, edge);
        // (hung, the Slig up on its ledge: kept hung, nothing pressed, for as long as it is there)
        BotTestAccess::Hang(bot, true);
        for (s32 k = 0; k < 300; k++)
        {
            const TaskStep step = swap.Next(bot, "");
            ASSERT_EQ(step.mKind, TaskStep::Kind::ePrim);
            ASSERT_EQ(step.mPrim.mKind, Prim::Kind::eWait);
            ASSERT_EQ(step.mPrim.mBits, 0u);
        }
        // (walked along it towards the end: still hung)
        world.mSligs[0].mX = 4600;
        EXPECT_EQ(swap.Next(bot, "").mPrim.mKind, Prim::Kind::eWait);
        // (off the end and falling: up at once)
        world.mSligs[0].mX = 4560;
        world.mSligs[0].mY = 730;
        const TaskStep up = swap.Next(bot, "");
        ASSERT_EQ(up.mKind, TaskStep::Kind::ePrim);
        EXPECT_EQ(up.mPrim.mKind, Prim::Kind::ePress);
        EXPECT_EQ(up.mPrim.mBits, static_cast<u32>(Btn::eUp));
        // (stood on the ledge, the Slig down: done)
        world.mSligs[0].mX = 4511;
        world.mSligs[0].mY = 795;
        BotTestAccess::Put(bot, 4586, 694);
        BotTestAccess::Hang(bot, false);
        EXPECT_EQ(swap.Next(bot, "").mKind, TaskStep::Kind::eDone);
    }
    {
        // (up on the ledge after the hang with the Slig still on it: failed)
        ::Bot::Bot bot;
        s32 edge = -1;
        task(bot, edge);
        SwapFloorsTask swap(11006, edge);
        BotTestAccess::Hang(bot, true);
        EXPECT_EQ(swap.Next(bot, "").mKind, TaskStep::Kind::ePrim);
        BotTestAccess::Put(bot, 4586, 694);
        BotTestAccess::Hang(bot, false);
        EXPECT_EQ(swap.Next(bot, "").mKind, TaskStep::Kind::eFailed);
    }
    {
        // (the Slig down already: nothing to swap, and the take-over goes on to the ledge its own way)
        ::Bot::Bot bot;
        s32 edge = -1;
        task(bot, edge);
        World& world = BotTestAccess::TheWorld(bot);
        world.mSligs[0].mX = 4511;
        world.mSligs[0].mY = 795;
        SwapFloorsTask swap(11006, edge);
        BotTestAccess::Put(bot, 4386, 795);
        EXPECT_EQ(swap.Next(bot, "").mKind, TaskStep::Kind::eDone);
    }
    {
        // (hung from a hoist somewhere else on the way: that is no hang under the ledge, and he goes on)
        ::Bot::Bot bot;
        s32 edge = -1;
        task(bot, edge);
        SwapFloorsTask swap(11006, edge);
        BotTestAccess::Put(bot, 4200, 795);
        BotTestAccess::Hang(bot, true);
        const TaskStep step = swap.Next(bot, "");
        EXPECT_FALSE(step.mKind == TaskStep::Kind::ePrim && step.mPrim.mKind == Prim::Kind::eWait && step.mPrim.mFrames == 1 && step.mPrim.mBits == 0) << "waits hung at the wrong place";
    }
    {
        // (stood at the run's start facing the hoist: the running jump from the take-off of the swap's edge)
        ::Bot::Bot bot;
        s32 edge = -1;
        task(bot, edge);
        const NavEdge& jump = bot.Nav().Edges()[static_cast<std::size_t>(edge)];
        SwapFloorsTask swap(11006, edge);
        BotTestAccess::Put(bot, jump.mX - 75, 795);
        BotTestAccess::FaceLeft(bot, false);
        const TaskStep step = swap.Next(bot, "");
        ASSERT_EQ(step.mKind, TaskStep::Kind::ePrim);
        EXPECT_EQ(step.mPrim.mKind, Prim::Kind::eRunJump);
        EXPECT_EQ(step.mPrim.mX, jump.mX);
        EXPECT_FALSE(step.mPrim.mFaceLeft);
    }
}

// AO save_all: a Slig taken over is walked to a lever whose switch nothing known reads (no feature of the path, no entity,
// no door of the level) only as a last resort, at twice the cost. The Rupture Farms return's path 15, Lever#12011 of switch 61: "Take over Slig#11006 ... and pull
// Lever#12011 sw61 with it, then shoot Slig#12013" (890) outbid every take-over that shoots at once (900).
TEST(BotSligs, NoLeverPulledThatNothingReads)
{
    enum class Reader
    {
        eNone,
        eFeature,
        eEntity,
        eLevelDoor,
    };
    const auto pulls = [](Reader reader)
    {
        NavInput in;
        in.mSaves = true;
        in.mSligsPullLevers = true;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(240, 315, 615, 315, 0));
        in.mLines.push_back(Line(240, 200, 340, 200, 0));
        if (reader == Reader::eFeature)
        {
            NavFeature door = Feature(FeatureKind::eTrapDoor, 800, 315, 850, 320);
            door.mSwitch = 61;
            in.mFeatures.push_back(door);
        }
        NavGraph g;
        g.Build(in);
        relive::Path_TLV none;
        World world;
        world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 1, 288, 275, 312, 315));
        world.mTlvs.push_back(&none);
        Entity lever = MakeEntity(EntityKind::eLever, 2, 415, 285, 490, 315);
        lever.mSwitch = 61;
        world.mEntities.push_back(lever);
        world.mTlvs.push_back(&none);
        if (reader == Reader::eEntity)
        {
            Entity drill = MakeEntity(EntityKind::eDrill, 3, 900, 100, 950, 200);
            drill.mSwitch = 61;
            world.mEntities.push_back(drill);
            world.mTlvs.push_back(&none);
        }
        if (reader == Reader::eLevelDoor)
        {
            world.mLevelWants.insert(61);
        }
        EXPECT_EQ(Domain::SwitchIsRead(g, world, 61), reader != Reader::eNone);
        const s32 abe = g.NodeAt(290, 200, false);
        EXPECT_GE(abe, 0);
        const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
        s32 with = 0;
        s32 plain = 0;
        for (const Goap::Action& a : d.mActions)
        {
            const DomainStep& step = d.mSteps[static_cast<std::size_t>(a.mTag)];
            if (step.mKind == StepKind::eBurstSlig && step.mEntity == 1)
            {
                with = step.mOther != 0 ? std::max(with, a.mCost) : with;
                plain = step.mOther == 0 ? std::max(plain, a.mCost) : plain;
            }
        }
        EXPECT_GT(plain, 0);
        EXPECT_GT(with, 0);
        return with;
    };
    // (unread: twice what it costs read)
    const s32 read = pulls(Reader::eFeature);
    EXPECT_EQ(pulls(Reader::eNone), 2 * read);
    EXPECT_EQ(pulls(Reader::eEntity), read);
    EXPECT_EQ(pulls(Reader::eLevelDoor), read);
}

// AO save_all: a way that starts on the floor a spawner's Slig stands awake on, out after him, or on one level with it on its
// screen with nothing between, waits on it dead: there is no getting by it there, and it shoots across. The Rupture Farms
// return's path 15, the walk west from 4336,213 over the platform of Slig#3009.
TEST(BotSligs, AWayFromTheFloorOfASpawnersSligOutAfterHimWaitsOnItDead)
{
    enum class Kind
    {
        eSpawnedAwake,
        eSpawnedAsleep,
        eNotSeen,
        ePlaced,
    };
    const auto guarded = [](Kind kind)
    {
        NavInput in;
        in.mSaves = true;
        in.mCamW = 1024;
        in.mCamH = 480;
        // (a floor, and a ledge over it he falls off the end of onto it: the way)
        in.mLines.push_back(Line(1264, 315, 1440, 315, 0));
        in.mLines.push_back(Line(1264, 200, 1364, 200, 0));
        NavGraph g;
        g.Build(in);
        relive::Path_TLV none;
        World world;
        Entity slig = MakeEntity(EntityKind::eSlig, 2, 1302, 160, 1326, 200);
        if (kind != Kind::ePlaced)
        {
            slig.mSwitch = 60;
            slig.mInputs[0] = 1;
            world.mSwitches[60] = 1;
        }
        else
        {
            slig.mInputs[1] = 1;
        }
        world.mEntities.push_back(slig);
        world.mTlvs.push_back(&none);
        if (kind != Kind::eNotSeen)
        {
            SligAt at;
            at.mId = 2;
            at.mX = 1314;
            at.mY = 200;
            at.mAsleep = kind == Kind::eSpawnedAsleep;
            world.mSligs.push_back(at);
        }
        const s32 abe = g.NodeAt(1414, 315, false);
        EXPECT_GE(abe, 0) << g.Text();
        const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
        s32 falls = 0;
        s32 wait = 0;
        for (const Goap::Action& a : d.mActions)
        {
            const DomainStep& step = d.mSteps[static_cast<std::size_t>(a.mTag)];
            if (step.mKind == StepKind::eCross && g.Edges()[static_cast<std::size_t>(step.mEdge)].mKind == EdgeKind::eFall && g.Nodes()[static_cast<std::size_t>(g.Edges()[static_cast<std::size_t>(step.mEdge)].mFrom)].mY == 200)
            {
                falls++;
                // (or unseen, the crossing guards' other way)
                wait += Wants(a, Key::Mud(2), 2) || Wants(a, Key::kInvisNow, 1) ? 1 : 0;
            }
        }
        EXPECT_GT(falls, 0) << d.Text();
        return falls > 0 && wait == falls;
    };
    EXPECT_TRUE(guarded(Kind::eSpawnedAwake));
    // (asleep, not seen, or one the map put there: as before)
    EXPECT_FALSE(guarded(Kind::eSpawnedAsleep));
    EXPECT_FALSE(guarded(Kind::eNotSeen));
    EXPECT_FALSE(guarded(Kind::ePlaced));
}

TEST(BotRaid, ATargetSeenAliveThatWalkedOutOfReachIsAwayNotGone)
{
    using Kind = ClearSligTask::Away::Kind;
    const std::vector<SligAt> sligs{AwayTargetAt(3053)};
    // (the raider 39 from its end: walks to it, left)
    ClearSligTask::Away a = ClearSligTask::AwayCheck(sligs, true, 3139, 1399, AwayRaider(3162, true), 3123, 3563, 0);
    EXPECT_EQ(a.mKind, Kind::eWalk);
    EXPECT_TRUE(a.mLeft);
    EXPECT_EQ(a.mX, 3053);
    // (at the end, facing the other way: turns; facing it: watches)
    EXPECT_EQ(ClearSligTask::AwayCheck(sligs, true, 3139, 1399, AwayRaider(3123, false), 3123, 3563, 0).mKind, Kind::eTurn);
    EXPECT_EQ(ClearSligTask::AwayCheck(sligs, true, 3139, 1399, AwayRaider(3123, true), 3123, 3563, 0).mKind, Kind::eWait);
}

TEST(BotRaid, ATargetBackInReachIsNotAway)
{
    const std::vector<SligAt> sligs{AwayTargetAt(3187)};
    EXPECT_EQ(ClearSligTask::AwayCheck(sligs, true, 3053, 1399, AwayRaider(3123, true), 3123, 3563, 40).mKind, ClearSligTask::Away::Kind::eNo);
}

TEST(BotRaid, ATargetGoneOrNeverSeenIsNotAway)
{
    using Kind = ClearSligTask::Away::Kind;
    const SligAt me = AwayRaider(3123, true);
    // (dead, or not in the world)
    EXPECT_EQ(ClearSligTask::AwayCheck({}, true, 3139, 1399, me, 3123, 3563, 0).mKind, Kind::eNo);
    // (hit: shaking, falling to bits)
    SligAt hit = AwayTargetAt(3053);
    hit.mMotion = 37;
    EXPECT_EQ(ClearSligTask::AwayCheck({hit}, true, 3139, 1399, me, 3123, 3563, 0).mKind, Kind::eNo);
    hit.mMotion = 44;
    EXPECT_EQ(ClearSligTask::AwayCheck({hit}, true, 3139, 1399, me, 3123, 3563, 0).mKind, Kind::eNo);
    // (one taken over is not a target)
    SligAt taken = AwayTargetAt(3053);
    taken.mPossessed = true;
    EXPECT_EQ(ClearSligTask::AwayCheck({taken}, true, 3139, 1399, me, 3123, 3563, 0).mKind, Kind::eNo);
    // (a raid with no target seen alive: as before)
    EXPECT_EQ(ClearSligTask::AwayCheck({AwayTargetAt(3053)}, false, 0, 0, me, 3123, 3563, 0).mKind, Kind::eNo);
    // (a Slig that is not the one seen: another floor, or far from where it was)
    SligAt other = AwayTargetAt(3053);
    other.mY = 1500;
    EXPECT_EQ(ClearSligTask::AwayCheck({other}, true, 3139, 1399, me, 3123, 3563, 0).mKind, Kind::eNo);
    EXPECT_EQ(ClearSligTask::AwayCheck({AwayTargetAt(2600)}, true, 3139, 1399, me, 3123, 3563, 0).mKind, Kind::eNo);
}

TEST(BotRaid, TheWaitForAnAwayTargetEndsAfterItsBudget)
{
    const std::vector<SligAt> sligs{AwayTargetAt(3053)};
    const SligAt me = AwayRaider(3123, true);
    EXPECT_EQ(ClearSligTask::AwayCheck(sligs, true, 3053, 1399, me, 3123, 3563, ClearSligTask::kAwayBudget - 4).mKind, ClearSligTask::Away::Kind::eWait);
    EXPECT_EQ(ClearSligTask::AwayCheck(sligs, true, 3053, 1399, me, 3123, 3563, ClearSligTask::kAwayBudget).mKind, ClearSligTask::Away::Kind::eNo);
}

// the least stand seen of a Slig: the frames in motion 0 from the stand's first frame to the turn that ends it; a stand not ended by a turn (a burst) is none
TEST(BotZWindow, TheLeastStandIsTheLeastOneSeenToEndInATurn)
{
    std::pair<s32, s32> t{0, 0};
    const auto stand = [&t](s32 frames, s32 endMotion)
    {
        for (s32 f = 0; f < frames; f++)
        {
            Bot::Bot::NoteStand(t, 0);
        }
        Bot::Bot::NoteStand(t, endMotion);
    };
    EXPECT_EQ(t.second, 0);
    stand(22, 5);
    EXPECT_EQ(t.second, 22);
    stand(30, 42);
    EXPECT_EQ(t.second, 22);
    stand(13, 5);
    EXPECT_EQ(t.second, 13);
    stand(25, 5);
    EXPECT_EQ(t.second, 13);
}

TEST(BotSligGuard, UpBehind_ASligThatWaitsForANoiseIsNotWaitedFor)
{
    NavGraph g;
    g.Build(GuardedLedge(1));
    const s32 ledge = g.NodeAt(262, 200, false);
    ASSERT_GE(ledge, 0);
    World world;
    const SligAt* why = nullptr;
    // (at 312, facing right: its back to him at 262; no other Slig: up at once)
    world.mSligs.push_back(NoiseGuardAt(312, false));
    EXPECT_TRUE(GoToTask::UpBehind(g, world, ledge, &why));
    // (the same Slig on a timer is waited for, as ever)
    world.mSligs[0].mWaitsForNoise = false;
    EXPECT_FALSE(GoToTask::UpBehind(g, world, ledge, &why));
}

TEST(BotSligGuard, DISABLED_UpBehind_NoiseWaiter_TheOthersWindowIsTheWholePiece)
{
    NavGraph g;
    g.Build(GuardedLedge(1));
    const s32 ledge = g.NodeAt(262, 200, false);
    ASSERT_GE(ledge, 0);
    World world;
    world.mSligs.push_back(NoiseGuardAt(312, false));
    // A walker on the floor a step lower that has just turned away at the far end of its beat: 170 pixels out and back is 70 frames
    SligAt walker = GuardAt(170, 221, true, 2);
    walker.mBeatMin = 0;
    walker.mBeatMax = 170;
    world.mSligs.push_back(walker);
    const SligAt* why = nullptr;
    EXPECT_TRUE(GoToTask::UpBehind(g, world, ledge, &why));
    // ... and 40 pixels on its way back it is nearly where it sees him: not now, and not the guard's turn
    world.mSligs[1].mX = 130;
    EXPECT_FALSE(GoToTask::UpBehind(g, world, ledge, &why));
    ASSERT_NE(why, nullptr);
    EXPECT_EQ(why->mX, 130);
    // Facing the ledge as it comes, at the same place: no better, and one that comes is not let by even with the frames to spare
    world.mSligs[1].mFacingLeft = false;
    EXPECT_FALSE(GoToTask::UpBehind(g, world, ledge, &why));
    world.mSligs[1].mX = 20;
    EXPECT_FALSE(GoToTask::UpBehind(g, world, ledge, &why));
    EXPECT_FALSE(GoToTask::WalksAwayFrom(world.mSligs[1], 262));
    world.mSligs[1].mFacingLeft = true;
    EXPECT_TRUE(GoToTask::WalksAwayFrom(world.mSligs[1], 262));
}

TEST(BotSligGuard, UpBehind_NoiseWaiterFacingTheLedgeFailsAtOnce)
{
    NavGraph g;
    g.Build(GuardedLedge(1));
    const s32 ledge = g.NodeAt(262, 200, false);
    ASSERT_GE(ledge, 0);
    // Facing the ledge (left, from 312): the moment never comes
    EXPECT_TRUE(GoToTask::NeverTurns(NoiseGuardAt(312, true), 262));
    EXPECT_FALSE(GoToTask::NeverTurns(NoiseGuardAt(312, false), 262));
    // (one on a timer turns in its time; one that is turning, or walks, is none)
    SligAt timer = NoiseGuardAt(312, true);
    timer.mWaitsForNoise = false;
    EXPECT_FALSE(GoToTask::NeverTurns(timer, 262));
    World world;
    world.mSligs.push_back(NoiseGuardAt(312, true));
    const SligAt* why = nullptr;
    EXPECT_FALSE(GoToTask::UpBehind(g, world, ledge, &why));
    ASSERT_NE(why, nullptr);
    EXPECT_EQ(why->mX, 312);
}

TEST(BotSligGuard, GoTo_AHangWaitThatRunsOutFailsAndIsNeverAPullUp)
{
    using Move = GoToTask::HangMove;
    // Nothing to wait for: up
    EXPECT_EQ(GoToTask::HangMoveFor(false, 0, GoToTask::kHangWaitsMax), Move::eUp);
    // Waiting: it waits within its limit, and at it the wait is given up, never turned into a pull up
    EXPECT_EQ(GoToTask::HangMoveFor(true, 0, GoToTask::kHangWaitsMax), Move::eWait);
    EXPECT_EQ(GoToTask::HangMoveFor(true, GoToTask::kHangWaitsMax - 1, GoToTask::kHangWaitsMax), Move::eWait);
    EXPECT_EQ(GoToTask::HangMoveFor(true, GoToTask::kHangWaitsMax, GoToTask::kHangWaitsMax), Move::eGiveUp);
    // Under a Slig that waits for a noise it is two rounds of a beat
    EXPECT_EQ(GoToTask::HangMoveFor(true, GoToTask::kNoiseHangWaitsMax, GoToTask::kNoiseHangWaitsMax), Move::eGiveUp);
    EXPECT_LT(GoToTask::kNoiseHangWaitsMax, GoToTask::kHangWaitsMax);
}

TEST(BotSligGuard, GoTo_TheRunPastASligThatHearsItIsOnlyAtFullHealthAndItsHitIsNoFailedTry)
{
    EXPECT_TRUE(GoToTask::WholeForTheHit(0x10000));
    EXPECT_FALSE(GoToTask::WholeForTheHit(0x10000 - 0x5700));
    // The hit expected within its window is no failed try, once; a second is, and so is one with none expected
    u32 until = 100 + GoToTask::kHitExpectedFrames;
    EXPECT_TRUE(::Bot::Bot::HitExpected(150, until));
    EXPECT_FALSE(::Bot::Bot::HitExpected(160, until));
    until = 100;
    EXPECT_FALSE(::Bot::Bot::HitExpected(101, until));
    until = 0;
    EXPECT_FALSE(::Bot::Bot::HitExpected(1, until));
}

TEST(BotSligGuard, PullUpSeen_ASligThatWaitsForANoiseWalksNoBeat)
{
    NavGraph g;
    g.Build(GuardedLedge(1));
    const s32 ledge = g.NodeAt(262, 200, false);
    ASSERT_GE(ledge, 0);
    World world;
    // (a beat from its bounds, but it stands: it is no walker to be seen by on the pull up)
    SligAt guard = BeatSligAt(360, 200, true, 0);
    world.mSligs.push_back(guard);
    const SligAt* why = nullptr;
    EXPECT_TRUE(GoToTask::PullUpSeen(g, world, ledge, &why));
    world.mSligs[0].mWaitsForNoise = true;
    EXPECT_FALSE(GoToTask::PullUpSeen(g, world, ledge, &why));
}

TEST(BotBeamHolds, DISABLED_NotInsideABegunMove)
{
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, MinesFiveInput(), true, 2862, 719);
    BotTestAccess::Crouch(bot, true);
    BeamOnAbe(bot);
    u32 bits = 0;
    for (const Prim& prim : {Prim::Wait(14, Btn::eAction), Prim::Press(Btn::eAction)})
    {
        BotTestAccess::StartPilot(bot, prim);
        // before its first frame: held for the beam
        EXPECT_TRUE(BotTestAccess::BeamHoldsNow(bot));
        EXPECT_EQ(BotTestAccess::StepPilot(bot, bits), PilotStatus::eRunning);
        EXPECT_EQ(bits, static_cast<u32>(Btn::eAction));
        // begun: let play out, whatever the beam does
        for (s32 i = 0; i < 3; i++)
        {
            EXPECT_FALSE(BotTestAccess::BeamHoldsNow(bot)) << i;
            BotTestAccess::StepPilot(bot, bits);
        }
    }
}

TEST(BotBeamAct, DISABLED_StandUpWaitsCrouchedForTheBeam)
{
    for (const bool beamNear : {true, false})
    {
        ::Bot::Bot bot;
        DisarmAt2887(bot, true);
        BeamAtX(bot, beamNear ? 2850 : 2790);
        DisarmTask task(2887, 719, false, bot.Nav().NodeAt(2862, 719, false, 30));
        const TaskStep step = task.Next(bot, "");
        EXPECT_EQ(PressesBtn(step, Btn::eUp), !beamNear) << beamNear;
    }
}

// Section 16.3: a walk in its loop is let go of only at a footfall and then stops: held for a beam that is due in the next 13 frames only, he
// walked on 45 px into it. A beam behind him gaining 1.3 px a frame is on him in 24 frames: he stops now
TEST(BotBeamHolds, DISABLED_AWalkInItsLoopStopsForABeamComingUpBehind)
{
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, MinesFiveInput(), true, 2359, 720);
    BotTestAccess::Walking(bot, true);
    BeamAt beam;
    beam.mX1 = 2397;
    beam.mX2 = 2411;
    beam.mY1 = 660;
    beam.mY2 = 722;
    beam.mMinX = 2300;
    beam.mMaxX = 2527;
    beam.mVel256 = -1024;
    BotTestAccess::TheWorld(bot).mBeams.push_back(beam);
    BotTestAccess::StartPilot(bot, Prim::MoveTo(2312));
    EXPECT_TRUE(BotTestAccess::BeamHoldsNow(bot));
    // (far enough behind that the walk is over before it comes)
    BotTestAccess::TheWorld(bot).mBeams[0].mX1 = 2430;
    BotTestAccess::TheWorld(bot).mBeams[0].mX2 = 2444;
    EXPECT_FALSE(BotTestAccess::BeamHoldsNow(bot));
}

TEST(BotDisarm, AUxbOnASligsBeatIsSlappedWhileItsBackIsTurned)
{
    NavGraph g;
    g.Build(UxbBeatFloor());
    const s32 wait = g.NodeAt(1389, 319, false);
    const s32 stand = g.NodeAt(1364, 319, false);
    ASSERT_GE(wait, 0) << g.Text();
    ASSERT_GE(stand, 0);
    ASSERT_TRUE(g.Nodes()[wait].mHidden) << g.Text();
    ASSERT_FALSE(g.Nodes()[stand].mHidden);
    const std::vector<BeatWayTask::Pose> job = BeatWayTask::SlapPoses(g, 1389, true, wait, stand, BeatWayTask::kGreenWait, false);
    World world;
    // Just set off from the left end of its beat to the right: its back to the bomb for the walk, its stop and its pause
    world.mSligs = {UxbBeatSlig(1400, false, 2, 56)};
    EXPECT_TRUE(BeatWayTask::Guarded(g, world, false, 1364, 319));
    EXPECT_TRUE(BeatWayTask::Unshot(g, world, false, job));
    // Walking left, at it: not
    world.mSligs = {UxbBeatSlig(1480, true, 2, 56)};
    EXPECT_FALSE(BeatWayTask::Unshot(g, world, false, job));
    // Set off from the left end, but with no pause at the far end: back at the bomb's side too soon for the job; with its pause of
    // 56 there, in time
    world.mSligs = {UxbBeatSlig(1400, false, 2, 0)};
    EXPECT_FALSE(BeatWayTask::Unshot(g, world, false, job));
    // Near the right end already: its pause is over before the job is
    world.mSligs = {UxbBeatSlig(1500, false, 2, 56)};
    EXPECT_FALSE(BeatWayTask::Unshot(g, world, false, job));
    // Asleep, or none on the floor: nothing guards the cell and any time will do
    world.mSligs[0].mAsleep = true;
    EXPECT_FALSE(BeatWayTask::Guarded(g, world, false, 1364, 319));
    world.mSligs.clear();
    EXPECT_FALSE(BeatWayTask::Guarded(g, world, false, 1364, 319));
    // The way back alone (the abort): from the stand to the shadow
    world.mSligs = {UxbBeatSlig(1400, false, 2, 56)};
    EXPECT_TRUE(BeatWayTask::Unshot(g, world, false, BeatWayTask::SlapPoses(g, 1364, false, wait, stand, 0, true)));
}

// R3: a task out in a window it timed against a Slig's beat (DisarmTask's slap from the shadow) holds the reflex off a Slig's floor
// down for the steps it takes (Bot::HoldWindow): the reflex turned him back at 1364 with the Slig walking away from him at 1444.
TEST(BotDisarm, TheReflexOffASligsFloorStandsDownInATimedWindow)
{
    ::Bot::Bot bot;
    EXPECT_FALSE(bot.InWindow());
    bot.HoldWindow();
    EXPECT_TRUE(bot.InWindow());
}

// With a Slig's beat over the bomb only the stand on the shadow's side is offered: from the far side he runs past the bomb into the open
// (the Scrabanian Temple's path 1: "Turn off UXB#7005 from 1314" planned from far away, the shadow of 1389 across the bomb of 1340).
TEST(BotDisarm, AUxbUnderASligsBeatIsTurnedOffOnlyFromTheShadowsSide)
{
    NavGraph g;
    g.Build(UxbBeatFloor());
    World world;
    world.mSligs = {UxbBeatSlig(1400, false, 2, 56)};
    Entity uxb = MakeEntity(EntityKind::eUxb, 7005, 1328, 300, 1352, 319);
    uxb.mSwitch = 8005;
    world.mEntities.push_back(uxb);
    const s32 near = g.NodeAt(1264, 319, false);
    ASSERT_GE(near, 0) << g.Text();
    const auto stands = [&](const World& w, s32 abe)
    {
        const Domain d = Domain::Build(g, w, abe, nullptr, false, true);
        std::set<std::string> from;
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.find("Turn off Uxb") == 0 || a.mName.find("Turn off UXB") == 0)
            {
                from.insert(a.mName);
            }
        }
        return from;
    };
    const std::set<std::string> got = stands(world, near);
    ASSERT_EQ(got.size(), 1u);
    EXPECT_NE(got.begin()->find("from 1364,"), std::string::npos) << *got.begin();
    // no Slig awake: both sides
    world.mSligs.clear();
    EXPECT_EQ(stands(world, near).size(), 2u);
}

// The Scrabanian Temple's path 1: the Slig walked into the kennels' zone was bitten by the first two Slogs, and its take-over was
// taken for done: the way across the kennels' floor lacked their switches for good. Gone before the kennels were empty is not done.
TEST(BotClearSlig, ASligWalkedIntoAKennelsZoneIsNotDoneUntilTheKennelsAreEmpty)
{
    World world;
    world.mSlogSpawners.push_back({279, 319, 51, 3});
    world.mSlogSpawners.push_back({622, 319, 52, 3});
    world.mSlogSpawnersSpent = {false, false};
    std::unique_ptr<ClearSligTask> task = ClearSligTask::Ambush();
    task->WalkInto(5, {0, 1});
    EXPECT_NE(task->Undone(world, true), "");
    world.mSlogSpawnersSpent = {true, false};
    EXPECT_NE(task->Undone(world, true), "");
    world.mSlogSpawnersSpent = {true, true};
    EXPECT_EQ(task->Undone(world, true), "");
    // (not walked into one: nothing to wait for)
    std::unique_ptr<ClearSligTask> plain = ClearSligTask::Ambush();
    world.mSlogSpawnersSpent = {false, false};
    EXPECT_EQ(plain->Undone(world, true), "");
}

// The Scrabanian Temple's path 1, the host between the kennels of 279 and 622: the key for the turn to the other kennel is held from the shot
// on, through the shot and the Slig's coming up from it, not pressed once it stands again. Two frames a turn, and the losses seen were by one.
TEST(BotSlig, TheTurnForTheOtherKennelIsHeldFromTheShot)
{
    SligAt me;
    me.mFacingLeft = false;
    // shooting (6), coming up (14): the key held, no gap
    me.mMotion = 6;
    EXPECT_EQ(BotTestAccess::TurnPressOf(me, true).mBits, static_cast<u32>(Btn::eLeft));
    me.mMotion = 14;
    EXPECT_EQ(BotTestAccess::TurnPressOf(me, true).mBits, static_cast<u32>(Btn::eLeft));
    // standing: pressed; turning (5) or anything else: let go
    me.mMotion = 0;
    EXPECT_EQ(BotTestAccess::TurnPressOf(me, true).mBits, static_cast<u32>(Btn::eLeft));
    me.mMotion = 5;
    EXPECT_EQ(BotTestAccess::TurnPressOf(me, true).mBits, 0u);
}

// SY1: a bird portal's crossing is done where it lets him out, and where the plan's next crossing starts on that floor, from a cell of
// it or from which another edge (not a walk) goes where it goes, at that cell: the walk to the landing cell and on is time stood in
// the open. The Stock Yards' path 1, Secret B: out at 4436,1278 for 4386 (the next crossing the running jump from 4386 to 4536, the
// hop from 4436 there too) with the Slig of 4711 facing him, shot as he walked back.
TEST(BotAoSligHang, DISABLED_APortalsLandingIsGoneOnWhereTheNextCrossingStartsOnThatFloor)
{
    // (a gap too wide to jump with a portal at its near side and its exit on the far floor, which ends in a pit with ledges)
    NavInput in;
    in.mLines.push_back(Line(275, 460, 525, 460, 0));
    in.mLines.push_back(Line(650, 460, 800, 460, 0));
    in.mLines.push_back(Line(877, 460, 1150, 460, 0));
    NavFeature portal = Feature(FeatureKind::ePortal, 500, 440, 524, 464);
    portal.mDir = 0;
    portal.mSwitch = 198;
    portal.mCamera = 11;
    portal.mDestCamera = 11;
    in.mFeatures.push_back(portal);
    NavFeature out = Feature(FeatureKind::ePortalExit, 650, 440, 674, 464);
    out.mCamera = 11;
    in.mFeatures.push_back(out);
    NavFeature left = Feature(FeatureKind::eEdge, 776, 461, 800, 485);
    left.mA = 1;
    left.mDir = 0;
    in.mFeatures.push_back(left);
    NavFeature right = Feature(FeatureKind::eEdge, 877, 461, 901, 485);
    right.mA = 1;
    right.mDir = 1;
    in.mFeatures.push_back(right);
    NavGraph g;
    g.Build(in);
    const s32 land = g.NodeAt(662, 460, false);
    ASSERT_GE(land, 0);
    s32 edge = -1;
    s32 next = -1;
    s32 hopFrom = -1;
    for (s32 i = 0; i < static_cast<s32>(g.Edges().size()); i++)
    {
        const NavEdge& e = g.Edges()[i];
        edge = e.mKind == EdgeKind::ePortal && e.mTo == land ? i : edge;
        if (e.mKind == EdgeKind::eHop && g.Nodes()[e.mFrom].mX >= 700 && g.Nodes()[e.mTo].mX >= 877)
        {
            next = i;
            hopFrom = e.mFrom;
        }
    }
    ASSERT_GE(edge, 0);
    ASSERT_GE(next, 0);
    const std::function<bool(s32)> goal = GoToTask::PortalLandingGoal(g, edge, next, [land](s32 n)
                                                                      { return n == land; });
    EXPECT_TRUE(goal(land));
    EXPECT_TRUE(goal(hopFrom));
    // (not the floor it was hopped into from)
    EXPECT_FALSE(goal(g.NodeAt(412, 460, false)));
    // (a crossing that is no portal: as it was)
    s32 walk = -1;
    for (s32 i = 0; i < static_cast<s32>(g.Edges().size()); i++)
    {
        walk = g.Edges()[i].mKind == EdgeKind::eWalk && g.Edges()[i].mTo == land ? i : walk;
    }
    ASSERT_GE(walk, 0);
    EXPECT_FALSE(GoToTask::PortalLandingGoal(g, walk, next, [land](s32 n)
                                             { return n == land; })(hopFrom));
}

// A Slig across a gap on the landing's own level, facing it, shoots a jump that lands there: the hop that catches the rim is the way
TEST(BotAoSligHang, LandsBySligAcrossAGapCounts)
{
    NavInput in = AoSligPit();
    in.mLines[0] = Line(2076, 800, 2425, 800, 0);
    NavGraph g;
    g.Build(in);
    const NavEdge* jump = FindEdge(g, g.NodeAt(2388, 800, false), g.NodeAt(2513, 800, false), EdgeKind::eRunJump);
    ASSERT_NE(jump, nullptr) << g.Text();
    World world;
    EXPECT_FALSE(GoToTask::LandsBySligWithCatch(g, world, *jump));
    // West of the gap, facing the landing, level with it, on its screen
    world.mSligs.push_back(GuardAt(2300, 800, false, 0));
    EXPECT_TRUE(GoToTask::LandsBySligWithCatch(g, world, *jump));
    // Facing away from it
    world.mSligs[0].mFacingLeft = true;
    EXPECT_FALSE(GoToTask::LandsBySligWithCatch(g, world, *jump));
}

// AO: the retry's delay is moved to a hang only where a hop that catches a ledge is on the way (WayHangs); a way with none keeps it as a wait on the cell.
TEST(BotAoSligHang, AWayHangsOnlyWhereAHopOnItCatchesALedge)
{
    NavGraph g;
    g.Build(AoSligPit());
    const s32 far = g.NodeAt(2388, 800, false);
    const s32 near = g.NodeAt(2413, 800, false);
    const s32 ledge = g.NodeAt(2513, 800, false);
    ASSERT_GE(far, 0);
    ASSERT_GE(near, 0);
    ASSERT_GE(ledge, 0);
    const NavEdge* hop = FindEdge(g, near, ledge, EdgeKind::eHop);
    const NavEdge* jump = FindEdge(g, far, ledge, EdgeKind::eRunJump);
    ASSERT_NE(hop, nullptr);
    ASSERT_NE(jump, nullptr);
    EXPECT_TRUE(GoToTask::WayHangs(g, {static_cast<s32>(hop - g.Edges().data())}));
    EXPECT_FALSE(GoToTask::WayHangs(g, {static_cast<s32>(jump - g.Edges().data())}));
    EXPECT_FALSE(GoToTask::WayHangs(g, {}));
}

// At the mouth of the right kennel (615, 7 px in front of 622) facing the left kennel, the Slog behind runs past (23 frames) and the left one's is
// 336 px off (45): both leave 12 frames for a shot. Nowhere in the middle (465): never turning leaves too few.
TEST(BotSlig, AtAKennelsMouthItShootsTheSlogBehindItWithoutTurning)
{
    const World world = KennelsAt279And622();
    bool left = false;
    EXPECT_TRUE(Domain::AoKennelFixedFacing(world, {0, 1}, 615, &left));
    EXPECT_TRUE(left);
    EXPECT_FALSE(Domain::AoKennelFixedFacing(world, {0, 1}, 465, &left));
    // 590, 32 px in front of the spawn point: the Slog behind leaps at once (5 frames), the worst cell
    EXPECT_FALSE(Domain::AoKennelFixedFacing(world, {0, 1}, 590, &left));
    // one kennel only: as before
    EXPECT_FALSE(Domain::AoKennelFixedFacing(world, {1}, 615, &left));
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 319, 615, 319, 0));
    for (const s32 slogX : {622, 613, 606})
    {
        ::Bot::Bot bot;
        BotTestAccess::Set(bot, in, true, 615, 319);
        World& w = BotTestAccess::TheWorld(bot);
        const World k = KennelsAt279And622();
        w.mSlogSpawners = k.mSlogSpawners;
        w.mSlogSpawnAt = k.mSlogSpawnAt;
        w.mSlogSpawnersSpent = k.mSlogSpawnersSpent;
        SligAt me;
        me.mX = 615;
        me.mY = 319;
        me.mPossessed = true;
        me.mFacingLeft = true;
        BotTestAccess::SetSligs(bot, {me});
        SlogAt slog;
        slog.mX = slogX;
        slog.mY = 319;
        w.mSlogs.push_back(slog);
        std::unique_ptr<ClearSligTask> task = ClearSligTask::Ambush();
        task->WalkInto(1, {0, 1});
        bool tapped = false;
        bool turned = false;
        for (s32 i = 0; i < 15; i++)
        {
            BotTestAccess::Put(bot, 615, 319);
            const TaskStep step = task->Next(bot, "");
            ASSERT_EQ(step.mKind, TaskStep::Kind::ePrim);
            turned = turned || (step.mPrim.mBits & (static_cast<u32>(Btn::eLeft) | static_cast<u32>(Btn::eRight))) != 0;
            tapped = tapped || (step.mPrim.mBits & static_cast<u32>(Btn::eThrow)) != 0;
        }
        EXPECT_FALSE(turned) << slogX;
        EXPECT_TRUE(tapped) << slogX;
    }
}
